#include "ledger.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QProcess>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTextDocument>
#include <QUrl>

#include <algorithm>

#include "filepicker.h"
#include "settings.h"

namespace {

QString defaultDataDirectory()
{
    const QString genericData = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!genericData.isEmpty())
        return QDir(genericData).filePath(QStringLiteral("ledger-app"));
    return QDir::homePath() + QStringLiteral("/.local/share/ledger-app");
}

QString normaliseSortMode(const QString &mode)
{
    if (mode == QLatin1String("remaining") || mode == QLatin1String("name")
        || mode == QLatin1String("newest")) {
        return mode;
    }
    return QStringLiteral("due");
}

QString normaliseFilterMode(const QString &mode)
{
    if (mode == QLatin1String("receive") || mode == QLatin1String("give")
        || mode == QLatin1String("paid") || mode == QLatin1String("pending")
        || mode == QLatin1String("overdue") || mode == QLatin1String("due_soon")) {
        return mode;
    }
    return QStringLiteral("all");
}

QString resolveExportTarget(const QString &path, const QString &emptyPrompt, QString *error)
{
    if (path.trimmed().isEmpty()) {
        if (error)
            *error = emptyPrompt;
        return {};
    }

    QString target = path.trimmed();
    if (target.startsWith(QLatin1Char('~')))
        target = QDir::homePath() + target.mid(1);

    const QFileInfo info(target);
    if (!info.absoluteDir().exists()) {
        if (error)
            *error = QObject::tr("The folder %1 does not exist.").arg(info.absolutePath());
        return {};
    }
    return target;
}

QString sanitizeFileSlug(const QString &name)
{
    QString out = name.trimmed().toLower();
    out.replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), QStringLiteral("_"));
    out.remove(QRegularExpression(QStringLiteral("^_+|_+$")));
    return out.isEmpty() ? QStringLiteral("contact") : out.left(32);
}

void sortEntriesByDate(QVector<Entry> &entries)
{
    std::stable_sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
        return a.date < b.date;
    });
}

} // namespace

Ledger::Ledger(const QString &dataDirectory, Settings *settings, QObject *parent)
    : QObject(parent),
      m_directory(dataDirectory.isEmpty() ? defaultDataDirectory() : dataDirectory),
      m_settings(settings),
      m_model(new AccountsModel(this))
{
    m_file = QDir(m_directory).filePath(QStringLiteral("data.json"));

    QSettings ini(QSettings::IniFormat, QSettings::UserScope,
                  QStringLiteral("ledger-app"), QStringLiteral("ledger-app"));
    m_autoSync = ini.value(QStringLiteral("sync/automatic"), true).toBool();
    m_model->setSort(normaliseSortMode(ini.value(QStringLiteral("ui/sortMode")).toString()));

    if (m_settings) {
        m_currency = m_settings->currency();
        m_reminderDays = m_settings->reminderDays();
        connect(m_settings, &Settings::currencyChanged, this, [this] {
            if (m_currency != m_settings->currency()) {
                m_currency = m_settings->currency();
                emit currencyChanged();
                emit selectionChanged();
            }
        });
        connect(m_settings, &Settings::reminderDaysChanged, this, [this] {
            if (m_reminderDays != m_settings->reminderDays()) {
                m_reminderDays = m_settings->reminderDays();
                m_model->setReminderDays(m_reminderDays);
                recomputeTotals();
                emit selectionChanged();
            }
        });
    } else {
        const QString savedCurrency = ini.value(QStringLiteral("ledger/currency"),
                                                QStringLiteral("₹")).toString().trimmed();
        if (!savedCurrency.isEmpty())
            m_currency = savedCurrency.left(4);
        bool ok = false;
        const int savedDays = ini.value(QStringLiteral("ledger/reminderDays"), 7).toInt(&ok);
        m_reminderDays = ok ? qBound(1, savedDays, 90) : 7;
    }
    m_model->setReminderDays(m_reminderDays);

    m_watchDebounce.setSingleShot(true);
    m_watchDebounce.setInterval(150);
    connect(&m_watchDebounce, &QTimer::timeout, this, [this] {
        if (m_saving)
            return;
        QFile file(m_file);
        if (!file.open(QIODevice::ReadOnly))
            return;
        const QByteArray contents = file.readAll();
        file.close();
        if (contents == m_lastWritten)
            return;
        load();
        if (!m_dataError)
            setNotice(tr("Updated from disk."));
    });
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_watchDebounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_watchDebounce.start(); });

    load();
}

void Ledger::setCurrency(const QString &symbol)
{
    const QString cleaned = symbol.trimmed().left(4);
    if (cleaned.isEmpty() || cleaned == m_currency)
        return;
    m_currency = cleaned;
    if (m_settings) {
        m_settings->setCurrency(cleaned);
    } else {
        QSettings ini(QSettings::IniFormat, QSettings::UserScope,
                      QStringLiteral("ledger-app"), QStringLiteral("ledger-app"));
        ini.setValue(QStringLiteral("ledger/currency"), m_currency);
    }
    emit currencyChanged();
    emit selectionChanged();
}

void Ledger::setReminderDays(int days)
{
    const int clamped = qBound(1, days, 90);
    if (clamped == m_reminderDays)
        return;
    m_reminderDays = clamped;
    if (m_settings) {
        m_settings->setReminderDays(clamped);
    } else {
        QSettings ini(QSettings::IniFormat, QSettings::UserScope,
                      QStringLiteral("ledger-app"), QStringLiteral("ledger-app"));
        ini.setValue(QStringLiteral("ledger/reminderDays"), m_reminderDays);
    }
    m_model->setReminderDays(m_reminderDays);
    recomputeTotals();
    emit selectionChanged();
}

void Ledger::load()
{
    QDir directory(m_directory);
    const bool created = !directory.exists();
    if (!directory.exists() && !directory.mkpath(QStringLiteral("."))) {
        setDataError(tr("Could not create %1.").arg(m_directory));
        return;
    }

    QFileInfo info(m_file);
    if (!info.exists()) {
        m_accounts.clear();
        m_lastWritten.clear();
        if (!writeDocument())
            return;
        if (created || !QFileInfo(m_directory + QStringLiteral("/.git")).exists())
            initializeRepository();
    }

    QFile file(m_file);
    if (!file.open(QIODevice::ReadOnly)) {
        setDataError(tr("Could not read %1.").arg(m_file));
        return;
    }
    const QByteArray raw = file.readAll();
    file.close();
    m_lastWritten = raw;

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(raw, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        setDataError(tr("Data file is not valid JSON: %1").arg(parseError.errorString()));
        armWatcher();
        return;
    }

    const QJsonObject root = document.object();
    const int version = root.value(QStringLiteral("version")).toInt(0);
    if (version != kLedgerSchemaVersion) {
        setDataError(tr("Unsupported data schema version %1 (expected %2).")
                         .arg(version)
                         .arg(kLedgerSchemaVersion));
        armWatcher();
        return;
    }

    const QJsonValue accountsVal = root.value(QStringLiteral("accounts"));
    if (!accountsVal.isArray()) {
        setDataError(tr("Data file has no accounts list."));
        armWatcher();
        return;
    }

    QVector<Account> parsed;
    const QJsonArray arr = accountsVal.toArray();
    parsed.reserve(arr.size());
    for (const auto &value : arr) {
        if (!value.isObject()) {
            setDataError(tr("Data file contains an invalid account record."));
            armWatcher();
            return;
        }
        bool ok = false;
        const Account account = Account::fromJson(value.toObject(), &ok);
        if (!ok) {
            setDataError(tr("Data file contains a malformed account or entry."));
            armWatcher();
            return;
        }
        parsed.append(account);
    }

    m_accounts = std::move(parsed);
    setDataError(QString());
    refresh();
    armWatcher();
}

void Ledger::armWatcher()
{
    const auto paths = m_watcher.files() + m_watcher.directories();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);
    if (QFileInfo::exists(m_file))
        m_watcher.addPath(m_file);
    if (QFileInfo::exists(m_directory))
        m_watcher.addPath(m_directory);
}

bool Ledger::writeDocument(QString *error)
{
    QJsonArray arr;
    for (const auto &account : m_accounts)
        arr.append(account.toJson());

    QJsonObject root;
    root.insert(QStringLiteral("version"), kLedgerSchemaVersion);
    root.insert(QStringLiteral("accounts"), arr);

    QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (!data.endsWith('\n'))
        data.append('\n');

    m_saving = true;
    QSaveFile file(m_file);
    bool ok = file.open(QIODevice::WriteOnly);
    if (ok)
        ok = file.write(data) == data.size();
    if (ok)
        ok = file.commit();
    m_saving = false;

    if (!ok) {
        const QString message = tr("Could not save %1.").arg(m_file);
        if (error)
            *error = message;
        setNotice(message, QStringLiteral("error"));
        return false;
    }

    m_lastWritten = data;
    armWatcher();
    return true;
}

void Ledger::initializeRepository()
{
    const QString git = QStandardPaths::findExecutable(QStringLiteral("git"));
    if (git.isEmpty()) {
        setNotice(tr("Git is not installed, so cloud sync is unavailable."), QStringLiteral("error"));
        return;
    }

    auto run = [this, git](const QStringList &arguments) {
        QProcess process;
        process.setWorkingDirectory(m_directory);
        process.setProcessChannelMode(QProcess::MergedChannels);
        process.setProcessEnvironment([] {
            auto environment = QProcessEnvironment::systemEnvironment();
            environment.insert(QStringLiteral("GIT_TERMINAL_PROMPT"), QStringLiteral("0"));
            environment.insert(QStringLiteral("GIT_MERGE_AUTOEDIT"), QStringLiteral("no"));
            environment.insert(QStringLiteral("GIT_EDITOR"), QStringLiteral("true"));
            return environment;
        }());
        process.start(git, arguments);
        if (!process.waitForFinished(5000))
            return false;
        return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    };

    if (!run({QStringLiteral("init")})) {
        setNotice(tr("Could not initialize the data repository."), QStringLiteral("error"));
        return;
    }
    run({QStringLiteral("add"), QStringLiteral("data.json")});
    run({QStringLiteral("commit"), QStringLiteral("-m"), QStringLiteral("Initial commit")});
}

void Ledger::setDataError(const QString &message)
{
    const bool error = !message.isEmpty();
    if (m_dataError == error && m_dataErrorMessage == message)
        return;
    m_dataError = error;
    m_dataErrorMessage = message;
    if (error)
        setNotice(message, QStringLiteral("error"));
    emit dataErrorChanged();
}

int Ledger::indexOf(const QString &id) const
{
    for (int index = 0; index < m_accounts.size(); ++index) {
        if (m_accounts.at(index).id == id)
            return index;
    }
    return -1;
}

int Ledger::entryIndexOf(const Account &account, const QString &entryId) const
{
    for (int index = 0; index < account.entries.size(); ++index) {
        if (account.entries.at(index).id == entryId)
            return index;
    }
    return -1;
}

void Ledger::refresh()
{
    recomputeTotals();
    m_model->setAccounts(m_accounts);
    ensureSelection();
    emit selectionChanged();
}

void Ledger::ensureSelection()
{
    if (!m_selectedId.isEmpty() && m_model->rowOf(m_selectedId) >= 0)
        return;
    const QString next = m_model->idAt(0);
    if (next != m_selectedId) {
        m_selectedId = next;
        emit selectionChanged();
    }
}

void Ledger::recomputeTotals()
{
    const QDate today = QDate::currentDate();
    m_toReceiveMinor = 0;
    m_toPayMinor = 0;
    m_pendingCount = 0;
    m_receiveCount = 0;
    m_giveCount = 0;
    m_paidCount = 0;
    m_overdueCount = 0;
    m_dueSoonCount = 0;

    QStringList tags;
    for (const auto &account : m_accounts) {
        tags.append(account.tags);

        const qint64 rem = account.remainingMinor();
        if (rem == 0) {
            ++m_paidCount;
            continue;
        }
        ++m_pendingCount;
        if (rem > 0) {
            m_toReceiveMinor += rem;
            ++m_receiveCount;
        } else {
            m_toPayMinor += -rem;
            ++m_giveCount;
        }

        const int days = account.daysUntil(today);
        if (days == INT_MAX)
            continue;
        if (days < 0)
            ++m_overdueCount;
        else if (days <= m_reminderDays)
            ++m_dueSoonCount;
    }

    m_availableTags = normaliseTags(tags);
    std::sort(m_availableTags.begin(), m_availableTags.end(),
              [](const QString &a, const QString &b) {
                  return QString::localeAwareCompare(a, b) < 0;
              });

    if (!m_model->tagFilter().isEmpty()) {
        bool stillExists = false;
        for (const QString &t : m_availableTags) {
            if (t.compare(m_model->tagFilter(), Qt::CaseInsensitive) == 0) {
                stillExists = true;
                break;
            }
        }
        if (!stillExists) {
            m_model->setTagFilter(QString());
            emit tagFilterChanged();
        }
    }

    emit totalsChanged();
}

QVariantList Ledger::reminders() const
{
    const QDate today = QDate::currentDate();
    QVector<QPair<QDate, Account>> due;
    for (const auto &account : m_accounts) {
        if (account.settled())
            continue;
        const QDate date = account.due();
        if (!date.isValid())
            continue;
        const int days = account.daysUntil(today);
        if (days <= m_reminderDays)
            due.append({date, account});
    }
    std::stable_sort(due.begin(), due.end(), [](const auto &a, const auto &b) {
        return a.first < b.first;
    });

    QVariantList list;
    list.reserve(due.size());
    for (const auto &entry : due)
        list.append(entry.second.toMap(today, m_reminderDays));
    return list;
}

QVariantMap Ledger::selected() const
{
    const int index = indexOf(m_selectedId);
    if (index < 0)
        return {};
    return m_accounts.at(index).toMap(QDate::currentDate(), m_reminderDays);
}

QVariantMap Ledger::account(const QString &id) const
{
    const int index = indexOf(id);
    if (index < 0)
        return {};
    return m_accounts.at(index).toMap(QDate::currentDate(), m_reminderDays);
}

QVariantMap Ledger::daybook(const QString &typeFilter, const QString &rangeFilter,
                            const QString &tagFilter, const QString &search) const
{
    const QDate today = QDate::currentDate();
    const QString typeClean = typeFilter.trimmed().toLower();
    const QString rangeClean = rangeFilter.trimmed().toLower();
    const QString tagNeedle = tagFilter.trimmed().toLower();
    const QString searchNeedle = search.trimmed().toLower();

    struct Row {
        QString accountId;
        QString accountName;
        QStringList tags;
        qint64 accountRemainingMinor = 0;
        bool accountSettled = false;
        Entry entry;
        qint64 runningBalanceMinor = 0;
        int seq = 0;
    };

    QVector<Row> rows;
    int seqCounter = 0;
    for (const auto &account : m_accounts) {
        if (!tagNeedle.isEmpty()) {
            bool hasTag = false;
            for (const QString &tag : account.tags) {
                if (tag.toLower() == tagNeedle) {
                    hasTag = true;
                    break;
                }
            }
            if (!hasTag)
                continue;
        }

        const qint64 accRem = account.remainingMinor();
        const bool accSettled = (accRem == 0);
        qint64 running = 0;

        for (const auto &entry : account.entries) {
            running += entry.signedDeltaMinor();
            const int seq = seqCounter++;

            if (typeClean == QLatin1String("gave") && entry.type != QLatin1String("gave"))
                continue;
            if (typeClean == QLatin1String("got") && entry.type != QLatin1String("got"))
                continue;

            const QDate d = ledgerDate(entry.date);
            if (rangeClean == QLatin1String("today")) {
                if (d != today)
                    continue;
            } else if (rangeClean == QLatin1String("7d")) {
                if (!d.isValid() || d < today.addDays(-6) || d > today)
                    continue;
            } else if (rangeClean == QLatin1String("30d")) {
                if (!d.isValid() || d < today.addDays(-29) || d > today)
                    continue;
            } else if (rangeClean == QLatin1String("month")) {
                if (!d.isValid() || d.year() != today.year() || d.month() != today.month())
                    continue;
            }

            if (!searchNeedle.isEmpty()) {
                const QString haystack = (account.name + QLatin1Char('\n') + entry.desc
                                          + QLatin1Char('\n') + entry.date + QLatin1Char('\n')
                                          + account.tags.join(QLatin1Char(' ')) + QLatin1Char('\n')
                                          + account.info)
                                             .toLower();
                if (!haystack.contains(searchNeedle))
                    continue;
            }

            rows.append({account.id, account.name, account.tags, accRem, accSettled,
                         entry, running, seq});
        }
    }

    std::stable_sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) {
        if (a.entry.date != b.entry.date)
            return a.entry.date > b.entry.date;
        if (a.entry.updatedAt != b.entry.updatedAt)
            return a.entry.updatedAt > b.entry.updatedAt;
        return a.seq > b.seq;
    });

    qint64 totalGaveMinor = 0;
    qint64 totalGotMinor = 0;
    QVariantList entryList;
    entryList.reserve(rows.size());

    for (const auto &row : rows) {
        if (row.entry.type == QLatin1String("gave"))
            totalGaveMinor += row.entry.amountMinor;
        else
            totalGotMinor += row.entry.amountMinor;

        const QDate d = ledgerDate(row.entry.date);
        QString dateLabel = row.entry.date;
        if (d == today)
            dateLabel = tr("Today");
        else if (d == today.addDays(-1))
            dateLabel = tr("Yesterday");

        QVariantMap map;
        map.insert(QStringLiteral("accountId"), row.accountId);
        map.insert(QStringLiteral("accountName"), row.accountName);
        map.insert(QStringLiteral("tags"), row.tags);
        map.insert(QStringLiteral("tagsText"), row.tags.join(QStringLiteral(", ")));
        map.insert(QStringLiteral("accountRemaining"), minorToDouble(row.accountRemainingMinor));
        map.insert(QStringLiteral("accountPaid"), row.accountSettled);
        map.insert(QStringLiteral("entryId"), row.entry.id);
        map.insert(QStringLiteral("date"), row.entry.date);
        map.insert(QStringLiteral("dateLabel"), dateLabel);
        map.insert(QStringLiteral("type"), row.entry.type);
        map.insert(QStringLiteral("amount"), minorToDouble(row.entry.amountMinor));
        map.insert(QStringLiteral("runningBalance"), minorToDouble(row.runningBalanceMinor));
        map.insert(QStringLiteral("desc"), row.entry.desc);
        map.insert(QStringLiteral("entry"), row.entry.toMap(row.runningBalanceMinor));
        entryList.append(map);
    }

    QVariantMap result;
    result.insert(QStringLiteral("entries"), entryList);
    result.insert(QStringLiteral("count"), entryList.size());
    result.insert(QStringLiteral("totalGave"), minorToDouble(totalGaveMinor));
    result.insert(QStringLiteral("totalGot"), minorToDouble(totalGotMinor));
    result.insert(QStringLiteral("net"), minorToDouble(totalGaveMinor - totalGotMinor));
    return result;
}

void Ledger::setFilterMode(const QString &mode)
{
    const QString cleaned = normaliseFilterMode(mode);
    if (cleaned == m_model->filter())
        return;
    m_model->setFilter(cleaned);
    ensureSelection();
    emit filterChanged();
    emit selectionChanged();
}

void Ledger::setTagFilter(const QString &tag)
{
    const QString cleaned = tag.trimmed();
    if (cleaned == m_model->tagFilter())
        return;
    m_model->setTagFilter(cleaned);
    ensureSelection();
    emit tagFilterChanged();
    emit selectionChanged();
}

void Ledger::setSortMode(const QString &mode)
{
    const QString cleaned = normaliseSortMode(mode);
    if (cleaned == m_model->sortMode())
        return;
    m_model->setSort(cleaned);
    QSettings ini(QSettings::IniFormat, QSettings::UserScope,
                  QStringLiteral("ledger-app"), QStringLiteral("ledger-app"));
    ini.setValue(QStringLiteral("ui/sortMode"), cleaned);
    ensureSelection();
    emit sortChanged();
    emit selectionChanged();
}

void Ledger::setSearch(const QString &text)
{
    if (text == m_model->search())
        return;
    m_model->setSearch(text);
    ensureSelection();
    emit searchChanged();
    emit selectionChanged();
}

void Ledger::select(const QString &id)
{
    if (id == m_selectedId)
        return;
    m_selectedId = id;
    emit selectionChanged();
}

void Ledger::selectRelative(int delta)
{
    const int count = m_model->rowCount();
    if (count == 0)
        return;
    int row = m_model->rowOf(m_selectedId);
    if (row < 0)
        row = delta >= 0 ? 0 : count - 1;
    else
        row = qBound(0, row + delta, count - 1);
    select(m_model->idAt(row));
}

void Ledger::setAutoSync(bool enabled)
{
    if (enabled == m_autoSync)
        return;
    m_autoSync = enabled;
    QSettings ini(QSettings::IniFormat, QSettings::UserScope,
                  QStringLiteral("ledger-app"), QStringLiteral("ledger-app"));
    ini.setValue(QStringLiteral("sync/automatic"), enabled);
    emit autoSyncChanged();
}

void Ledger::setNotice(const QString &text, const QString &kind)
{
    const QString cleaned = kind == QLatin1String("error") || kind == QLatin1String("success")
                                ? kind
                                : QStringLiteral("info");
    m_notice = text;
    m_noticeKind = cleaned;
    emit noticeChanged();
}

template <typename Mutator>
QString Ledger::applyMutation(const QString &successNotice, Mutator &&mutator)
{
    if (m_dataError)
        return tr("The data file could not be read. Fix it before making changes.");

    const QVector<Account> before = m_accounts;
    const QString prevSelectedId = m_selectedId;
    const QString error = mutator(m_accounts);
    if (!error.isEmpty()) {
        m_accounts = before;
        m_selectedId = prevSelectedId;
        return error;
    }

    QString saveError;
    if (!writeDocument(&saveError)) {
        m_accounts = before;
        m_selectedId = prevSelectedId;
        return saveError;
    }

    m_undo.append(before);
    if (m_undo.size() > 100)
        m_undo.removeFirst();
    m_redo.clear();
    emit historyChanged();

    refresh();
    emit dataEdited();
    if (!successNotice.isEmpty())
        setNotice(successNotice, QStringLiteral("success"));
    return {};
}

QString Ledger::addAccount(const QString &name, const QString &amount, const QString &dueDate,
                           const QString &info, const QString &phone, const QString &tagsText)
{
    const QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty())
        return tr("Enter a name.");

    qint64 minor = 0;
    if (!parseAmountText(amount, &minor))
        return tr("Enter a valid amount, for example 500 or -500.");
    if (minor == 0)
        return tr("Enter an amount other than zero.");

    const QString trimmedDue = dueDate.trimmed();
    if (!trimmedDue.isEmpty() && !ledgerDate(trimmedDue).isValid())
        return tr("Use a due date like 2026-11-30.");

    const QString trimmedPhone = phone.trimmed();
    if (!trimmedPhone.isEmpty()) {
        const QString digits = normalisePhone(trimmedPhone);
        if (digits.size() < 7 || digits.size() > 15)
            return tr("Enter a phone number with 7 to 15 digits, or leave it blank.");
    }

    const QString now = nowIsoUtc();
    const QString id = newUuid();

    Entry initial;
    initial.id = newUuid();
    initial.date = QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"));
    initial.type = minor > 0 ? QStringLiteral("gave") : QStringLiteral("got");
    initial.amountMinor = std::llabs(minor);
    initial.desc = info.trimmed().isEmpty() ? tr("Opening balance") : info.trimmed();
    initial.updatedAt = now;

    Account account;
    account.id = id;
    account.name = trimmedName;
    account.phone = normalisePhone(trimmedPhone);
    account.dueDate = trimmedDue;
    account.info = info.trimmed();
    account.tags = parseTagsText(tagsText);
    account.createdAt = now;
    account.updatedAt = now;
    account.entries.append(initial);

    const QString err = applyMutation(tr("Added %1.").arg(trimmedName), [&](QVector<Account> &list) -> QString {
        list.append(account);
        m_selectedId = id;
        return {};
    });
    return err;
}

QString Ledger::updateAccount(const QString &id, const QString &name, const QString &amount,
                              const QString &dueDate, const QString &info, const QString &phone,
                              const QString &tagsText)
{
    const QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty())
        return tr("Enter a name.");

    const QString trimmedDue = dueDate.trimmed();
    if (!trimmedDue.isEmpty() && !ledgerDate(trimmedDue).isValid())
        return tr("Use a due date like 2026-11-30.");

    const QString trimmedPhone = phone.trimmed();
    if (!trimmedPhone.isEmpty()) {
        const QString digits = normalisePhone(trimmedPhone);
        if (digits.size() < 7 || digits.size() > 15)
            return tr("Enter a phone number with 7 to 15 digits, or leave it blank.");
    }

    qint64 minor = 0;
    const bool hasAmount = !amount.trimmed().isEmpty();
    if (hasAmount) {
        if (!parseAmountText(amount, &minor))
            return tr("Enter a valid amount, for example 500 or -500.");
        if (minor == 0)
            return tr("Enter an amount other than zero.");
    }

    return applyMutation(tr("Updated %1.").arg(trimmedName), [&](QVector<Account> &list) -> QString {
        const int idx = indexOf(id);
        if (idx < 0)
            return tr("That record no longer exists.");

        const QString now = nowIsoUtc();
        Account &account = list[idx];
        account.name = trimmedName;
        account.phone = normalisePhone(trimmedPhone);
        account.dueDate = trimmedDue;
        account.info = info.trimmed();
        account.tags = parseTagsText(tagsText);
        account.updatedAt = now;

        if (hasAmount && account.entries.size() == 1) {
            Entry &first = account.entries[0];
            first.type = minor > 0 ? QStringLiteral("gave") : QStringLiteral("got");
            first.amountMinor = std::llabs(minor);
            if (!account.info.isEmpty())
                first.desc = account.info;
            first.updatedAt = now;
        }
        return {};
    });
}

QString Ledger::deleteAccount(const QString &id)
{
    QString deletedName;
    const QString err = applyMutation({}, [&](QVector<Account> &list) -> QString {
        const int idx = indexOf(id);
        if (idx < 0)
            return tr("That record no longer exists.");
        deletedName = list.at(idx).name;
        list.removeAt(idx);
        if (m_selectedId == id)
            m_selectedId.clear();
        return {};
    });
    if (err.isEmpty())
        setNotice(tr("Deleted %1.").arg(deletedName), QStringLiteral("success"));
    return err;
}

QString Ledger::logEntry(const QString &id, const QString &type, const QString &amount,
                         const QString &date, const QString &desc)
{
    if (!Entry::isValidType(type))
        return tr("Choose either You Gave or You Got.");

    qint64 minor = 0;
    if (!parseAmountText(amount, &minor))
        return tr("Enter a valid amount, for example 500.");
    if (minor <= 0)
        return tr("Enter an amount greater than zero.");

    const QString entryDate = date.trimmed().isEmpty()
                                  ? QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"))
                                  : date.trimmed();
    if (!ledgerDate(entryDate).isValid())
        return tr("Use a date like 2026-11-30.");

    qint64 resultingMinor = 0;
    const QString err = applyMutation({}, [&](QVector<Account> &list) -> QString {
        const int idx = indexOf(id);
        if (idx < 0)
            return tr("That record no longer exists.");

        const QString now = nowIsoUtc();
        Entry entry;
        entry.id = newUuid();
        entry.date = entryDate;
        entry.type = type;
        entry.amountMinor = minor;
        entry.desc = desc.trimmed();
        entry.updatedAt = now;

        Account &account = list[idx];
        account.entries.append(entry);
        sortEntriesByDate(account.entries);
        account.updatedAt = now;
        resultingMinor = account.remainingMinor();
        return {};
    });

    if (err.isEmpty()) {
        if (resultingMinor == 0) {
            setNotice(tr("Entry logged. Balance settled to zero."), QStringLiteral("success"));
        } else {
            setNotice(tr("Entry logged. Balance: %1.")
                          .arg(formatMinor(resultingMinor, m_currency, true)),
                      QStringLiteral("success"));
        }
    }
    return err;
}

QString Ledger::updateEntry(const QString &id, const QString &entryId, const QString &type,
                            const QString &amount, const QString &date, const QString &desc)
{
    if (!Entry::isValidType(type))
        return tr("Choose either You Gave or You Got.");

    qint64 minor = 0;
    if (!parseAmountText(amount, &minor))
        return tr("Enter a valid amount, for example 500.");
    if (minor <= 0)
        return tr("Enter an amount greater than zero.");

    const QString entryDate = date.trimmed().isEmpty()
                                  ? QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"))
                                  : date.trimmed();
    if (!ledgerDate(entryDate).isValid())
        return tr("Use a date like 2026-11-30.");

    qint64 resultingMinor = 0;
    const QString err = applyMutation({}, [&](QVector<Account> &list) -> QString {
        const int idx = indexOf(id);
        if (idx < 0)
            return tr("That record no longer exists.");
        Account &account = list[idx];
        const int eIdx = entryIndexOf(account, entryId);
        if (eIdx < 0)
            return tr("That entry no longer exists.");

        const QString now = nowIsoUtc();
        Entry &entry = account.entries[eIdx];
        entry.type = type;
        entry.amountMinor = minor;
        entry.date = entryDate;
        entry.desc = desc.trimmed();
        entry.updatedAt = now;
        sortEntriesByDate(account.entries);
        account.updatedAt = now;
        resultingMinor = account.remainingMinor();
        return {};
    });

    if (err.isEmpty()) {
        setNotice(tr("Entry updated. Balance: %1.")
                      .arg(formatMinor(resultingMinor, m_currency, true)),
                  QStringLiteral("success"));
    }
    return err;
}

QString Ledger::removeEntry(const QString &id, const QString &entryId)
{
    qint64 resultingMinor = 0;
    const QString err = applyMutation({}, [&](QVector<Account> &list) -> QString {
        const int idx = indexOf(id);
        if (idx < 0)
            return tr("That record no longer exists.");

        Account &account = list[idx];
        const int eIdx = entryIndexOf(account, entryId);
        if (eIdx < 0)
            return tr("That entry no longer exists.");
        if (account.entries.size() <= 1)
            return tr("The last remaining entry cannot be removed. Edit it or delete the account instead.");

        account.entries.removeAt(eIdx);
        account.updatedAt = nowIsoUtc();
        resultingMinor = account.remainingMinor();
        return {};
    });

    if (err.isEmpty()) {
        setNotice(tr("Entry removed. New balance %1.")
                      .arg(formatMinor(resultingMinor, m_currency, true)),
                  QStringLiteral("success"));
    }
    return err;
}

void Ledger::reload()
{
    load();
    if (!m_dataError)
        setNotice(tr("Reloaded from disk."));
}

void Ledger::undo()
{
    if (m_undo.isEmpty())
        return;
    const QVector<Account> current = m_accounts;
    const QVector<Account> snapshot = m_undo.takeLast();
    m_accounts = snapshot;
    if (!writeDocument()) {
        m_accounts = current;
        m_undo.append(snapshot);
        return;
    }
    m_redo.append(current);
    emit historyChanged();
    refresh();
    emit dataEdited();
    setNotice(tr("Undone."), QStringLiteral("info"));
}

void Ledger::redo()
{
    if (m_redo.isEmpty())
        return;
    const QVector<Account> current = m_accounts;
    const QVector<Account> snapshot = m_redo.takeLast();
    m_accounts = snapshot;
    if (!writeDocument()) {
        m_accounts = current;
        m_redo.append(snapshot);
        return;
    }
    m_undo.append(current);
    emit historyChanged();
    refresh();
    emit dataEdited();
    setNotice(tr("Redone."), QStringLiteral("info"));
}

QString Ledger::defaultExportPath(const QString &format, const QString &accountId) const
{
    QString folder = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (folder.isEmpty())
        folder = QDir::homePath();
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"));
    if (format == QLatin1String("account_pdf")) {
        const int idx = indexOf(accountId);
        const QString slug = idx >= 0 ? sanitizeFileSlug(m_accounts.at(idx).name)
                                      : QStringLiteral("contact");
        return QDir(folder).filePath(QStringLiteral("ledger_") + slug + QStringLiteral("_")
                                     + stamp + QStringLiteral(".pdf"));
    }
    if (format == QLatin1String("payments"))
        return QDir(folder).filePath(QStringLiteral("ledger_entries_") + stamp + QStringLiteral(".csv"));
    if (format == QLatin1String("pdf"))
        return QDir(folder).filePath(QStringLiteral("ledger_statement_") + stamp + QStringLiteral(".pdf"));
    return QDir(folder).filePath(QStringLiteral("ledger_summary_") + stamp + QStringLiteral(".csv"));
}

QString Ledger::exportCsv(const QString &path) const
{
    QString error;
    const QString target = resolveExportTarget(path, tr("Choose where to save the CSV file."), &error);
    if (target.isEmpty())
        return error;

    QSaveFile file(target);
    if (!file.open(QIODevice::WriteOnly))
        return tr("Could not write %1.").arg(target);

    QByteArray out;
    out += "\"ID\",\"Name\",\"Phone\",\"You Gave\",\"You Got\",\"Remaining\",\"Due Date\",\"Status\",\"Tags\",\"Notes\"\n";
    for (const auto &account : m_accounts) {
        const QStringList fields{
            csvField(account.id),
            csvField(account.name),
            csvField(account.effectivePhone()),
            csvField(QVariant(minorToDouble(account.totalGaveMinor()))),
            csvField(QVariant(minorToDouble(account.totalGotMinor()))),
            csvField(QVariant(minorToDouble(account.remainingMinor()))),
            csvField(account.dueDate),
            csvField(account.status()),
            csvField(account.tags.join(QStringLiteral("; "))),
            csvField(account.info),
        };
        out += fields.join(QLatin1Char(',')).toUtf8() + '\n';
    }

    if (file.write(out) != out.size() || !file.commit())
        return tr("Could not write %1.").arg(target);
    return {};
}

QString Ledger::exportPaymentsCsv(const QString &path) const
{
    QString error;
    const QString target = resolveExportTarget(path, tr("Choose where to save the CSV file."), &error);
    if (target.isEmpty())
        return error;

    QSaveFile file(target);
    if (!file.open(QIODevice::WriteOnly))
        return tr("Could not write %1.").arg(target);

    QByteArray out;
    out += "\"Account ID\",\"Name\",\"Entry ID\",\"Date\",\"Type\",\"Amount\",\"Running Balance\",\"Description\",\"Account Remaining\",\"Account Status\"\n";
    for (const auto &account : m_accounts) {
        const double rem = minorToDouble(account.remainingMinor());
        const QString status = account.status();
        qint64 running = 0;
        for (const auto &entry : account.entries) {
            running += entry.signedDeltaMinor();
            const QStringList fields{
                csvField(account.id),
                csvField(account.name),
                csvField(entry.id),
                csvField(entry.date),
                csvField(entry.type),
                csvField(QVariant(minorToDouble(entry.amountMinor))),
                csvField(QVariant(minorToDouble(running))),
                csvField(entry.desc),
                csvField(QVariant(rem)),
                csvField(status),
            };
            out += fields.join(QLatin1Char(',')).toUtf8() + '\n';
        }
    }

    if (file.write(out) != out.size() || !file.commit())
        return tr("Could not write %1.").arg(target);
    return {};
}

QString Ledger::exportPdf(const QString &path) const
{
    QString error;
    const QString target = resolveExportTarget(path, tr("Choose where to save the PDF file."), &error);
    if (target.isEmpty())
        return error;

    QSaveFile file(target);
    if (!file.open(QIODevice::WriteOnly))
        return tr("Could not write %1.").arg(target);

    QString html;
    html += QStringLiteral(
        "<html><head><style>"
        "body { font-family: sans-serif; font-size: 9pt; color: #1f2328; }"
        "h1 { font-size: 16pt; margin: 0 0 4px 0; }"
        "h2 { font-size: 11pt; margin: 16px 0 6px 0; border-bottom: 1px solid #d0d7de; padding-bottom: 3px; }"
        ".meta { color: #57606a; font-size: 8.5pt; margin-bottom: 12px; }"
        "table { width: 100%; border-collapse: collapse; margin-bottom: 10px; }"
        "th, td { border: 1px solid #d0d7de; padding: 5px 6px; text-align: left; vertical-align: top; }"
        "th { background: #f6f8fa; font-weight: bold; }"
        ".num { text-align: right; white-space: nowrap; }"
        ".gave { color: #cf222e; }"
        ".got { color: #1a7f37; }"
        ".summary td { width: 20%; background: #f6f8fa; }"
        "</style></head><body>");

    html += QStringLiteral("<h1>%1</h1>").arg(tr("Ledger Statement").toHtmlEscaped());
    html += QStringLiteral("<div class='meta'>%1</div>")
                .arg(tr("Generated %1").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm")))
                         .toHtmlEscaped());

    const qint64 netMinor = m_toReceiveMinor - m_toPayMinor;
    html += QStringLiteral(
                "<table class='summary'><tr>"
                "<td><b>%1</b><br/>%2</td>"
                "<td><b>%3</b><br/>%4</td>"
                "<td><b>%5</b><br/>%6</td>"
                "<td><b>%7</b><br/>%8</td>"
                "<td><b>%9</b><br/>%10</td>"
                "</tr></table>")
                .arg(tr("To receive").toHtmlEscaped(), formatMinor(m_toReceiveMinor, m_currency).toHtmlEscaped(),
                     tr("To give").toHtmlEscaped(), formatMinor(m_toPayMinor, m_currency).toHtmlEscaped(),
                     tr("Net balance").toHtmlEscaped(), formatMinor(netMinor, m_currency, true).toHtmlEscaped(),
                     tr("Pending").toHtmlEscaped(), QString::number(m_pendingCount),
                     tr("Settled").toHtmlEscaped(), QString::number(m_paidCount));

    html += QStringLiteral("<h2>%1</h2>").arg(tr("Accounts").toHtmlEscaped());
    html += QStringLiteral(
                "<table><thead><tr>"
                "<th>%1</th><th class='num'>%2</th><th class='num'>%3</th>"
                "<th class='num'>%4</th><th>%5</th><th>%6</th><th>%7</th><th>%8</th>"
                "</tr></thead><tbody>")
                .arg(tr("Name").toHtmlEscaped(), tr("You Gave").toHtmlEscaped(),
                     tr("You Got").toHtmlEscaped(), tr("Remaining").toHtmlEscaped(),
                     tr("Due Date").toHtmlEscaped(), tr("Status").toHtmlEscaped(),
                     tr("Tags").toHtmlEscaped(), tr("Notes").toHtmlEscaped());

    int entryCount = 0;
    for (const auto &account : m_accounts) {
        entryCount += account.entries.size();
        html += QStringLiteral(
                    "<tr><td>%1</td><td class='num gave'>%2</td><td class='num got'>%3</td>"
                    "<td class='num'>%4</td><td>%5</td><td>%6</td><td>%7</td><td>%8</td></tr>")
                    .arg(account.name.toHtmlEscaped(),
                         formatMinor(account.totalGaveMinor(), m_currency).toHtmlEscaped(),
                         formatMinor(account.totalGotMinor(), m_currency).toHtmlEscaped(),
                         formatMinor(account.remainingMinor(), m_currency, true).toHtmlEscaped(),
                         account.dueDate.toHtmlEscaped(),
                         (account.settled() ? tr("Settled") : tr("Pending")).toHtmlEscaped(),
                         account.tags.join(QStringLiteral(", ")).toHtmlEscaped(),
                         account.info.toHtmlEscaped());
    }
    if (m_accounts.isEmpty()) {
        html += QStringLiteral("<tr><td colspan='8'>%1</td></tr>").arg(tr("No accounts recorded.").toHtmlEscaped());
    }
    html += QStringLiteral("</tbody></table>");

    if (entryCount > 0) {
        html += QStringLiteral("<h2>%1</h2>").arg(tr("Transaction History").toHtmlEscaped());
        html += QStringLiteral(
                    "<table><thead><tr>"
                    "<th>%1</th><th>%2</th><th class='num'>%3</th><th class='num'>%4</th>"
                    "<th class='num'>%5</th><th>%6</th>"
                    "</tr></thead><tbody>")
                    .arg(tr("Account").toHtmlEscaped(), tr("Date").toHtmlEscaped(),
                         tr("You Gave").toHtmlEscaped(), tr("You Got").toHtmlEscaped(),
                         tr("Balance").toHtmlEscaped(), tr("Description").toHtmlEscaped());
        for (const auto &account : m_accounts) {
            qint64 running = 0;
            for (const auto &entry : account.entries) {
                running += entry.signedDeltaMinor();
                const bool gave = entry.type == QLatin1String("gave");
                html += QStringLiteral(
                            "<tr><td>%1</td><td>%2</td><td class='num gave'>%3</td>"
                            "<td class='num got'>%4</td><td class='num'>%5</td><td>%6</td></tr>")
                            .arg(account.name.toHtmlEscaped(),
                                 entry.date.toHtmlEscaped(),
                                 gave ? formatMinor(entry.amountMinor, m_currency).toHtmlEscaped() : QString(),
                                 !gave ? formatMinor(entry.amountMinor, m_currency).toHtmlEscaped() : QString(),
                                 formatMinor(running, m_currency, true).toHtmlEscaped(),
                                 entry.desc.toHtmlEscaped());
            }
        }
        html += QStringLiteral("</tbody></table>");
    }

    html += QStringLiteral("</body></html>");

    {
        QPdfWriter writer(&file);
        writer.setTitle(tr("Ledger Statement"));
        writer.setCreator(QStringLiteral("ledger-app"));
        writer.setPageSize(QPageSize(QPageSize::A4));
        writer.setPageMargins(QMarginsF(14, 14, 14, 14), QPageLayout::Millimeter);

        QTextDocument doc;
        doc.setHtml(html);
        doc.print(&writer);
    }

    if (!file.commit())
        return tr("Could not write %1.").arg(target);
    return {};
}

QString Ledger::exportAccountPdf(const QString &id, const QString &path) const
{
    const int idx = indexOf(id);
    if (idx < 0)
        return tr("That record no longer exists.");

    QString error;
    const QString target = resolveExportTarget(path, tr("Choose where to save the PDF file."), &error);
    if (target.isEmpty())
        return error;

    QSaveFile file(target);
    if (!file.open(QIODevice::WriteOnly))
        return tr("Could not write %1.").arg(target);

    const Account &account = m_accounts.at(idx);
    const qint64 rem = account.remainingMinor();
    const QString standingText = rem == 0 ? tr("Settled")
                               : rem > 0 ? tr("They owe you %1").arg(formatMinor(rem, m_currency))
                                         : tr("You owe them %1").arg(formatMinor(-rem, m_currency));

    QString html;
    html += QStringLiteral(
        "<html><head><style>"
        "body { font-family: sans-serif; font-size: 9.5pt; color: #1f2328; }"
        "h1 { font-size: 16pt; margin: 0 0 4px 0; }"
        "h2 { font-size: 11pt; margin: 16px 0 6px 0; border-bottom: 1px solid #d0d7de; padding-bottom: 3px; }"
        ".meta { color: #57606a; font-size: 8.5pt; margin-bottom: 12px; }"
        "table { width: 100%; border-collapse: collapse; margin-bottom: 10px; }"
        "th, td { border: 1px solid #d0d7de; padding: 6px 7px; text-align: left; vertical-align: top; }"
        "th { background: #f6f8fa; font-weight: bold; }"
        ".num { text-align: right; white-space: nowrap; }"
        ".gave { color: #cf222e; }"
        ".got { color: #1a7f37; }"
        ".summary td { width: 33.3%; background: #f6f8fa; }"
        "</style></head><body>");

    html += QStringLiteral("<h1>%1 — %2</h1>")
                .arg(tr("Account Statement").toHtmlEscaped(), account.name.toHtmlEscaped());

    QStringList metaParts;
    metaParts.append(tr("Generated %1").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm"))));
    if (!account.effectivePhone().isEmpty())
        metaParts.append(tr("Phone: %1").arg(account.effectivePhone()));
    if (!account.dueDate.isEmpty())
        metaParts.append(tr("Due: %1").arg(account.dueDate));
    html += QStringLiteral("<div class='meta'>%1</div>")
                .arg(metaParts.join(QStringLiteral(" · ")).toHtmlEscaped());

    if (!account.info.isEmpty()) {
        html += QStringLiteral("<div class='meta'>%1</div>")
                    .arg(tr("Notes: %1").arg(account.info).toHtmlEscaped());
    }

    html += QStringLiteral(
                "<table class='summary'><tr>"
                "<td><b>%1</b><br/><span class='gave'>%2</span></td>"
                "<td><b>%3</b><br/><span class='got'>%4</span></td>"
                "<td><b>%5</b><br/>%6</td>"
                "</tr></table>")
                .arg(tr("Total You Gave").toHtmlEscaped(),
                     formatMinor(account.totalGaveMinor(), m_currency).toHtmlEscaped(),
                     tr("Total You Got").toHtmlEscaped(),
                     formatMinor(account.totalGotMinor(), m_currency).toHtmlEscaped(),
                     tr("Net Balance").toHtmlEscaped(),
                     standingText.toHtmlEscaped());

    html += QStringLiteral("<h2>%1</h2>").arg(tr("Passbook Entries").toHtmlEscaped());
    html += QStringLiteral(
                "<table><thead><tr>"
                "<th>%1</th><th>%2</th><th class='num'>%3</th><th class='num'>%4</th><th class='num'>%5</th>"
                "</tr></thead><tbody>")
                .arg(tr("Date").toHtmlEscaped(), tr("Description").toHtmlEscaped(),
                     tr("You Gave").toHtmlEscaped(), tr("You Got").toHtmlEscaped(),
                     tr("Balance").toHtmlEscaped());

    qint64 running = 0;
    for (const auto &entry : account.entries) {
        running += entry.signedDeltaMinor();
        const bool gave = entry.type == QLatin1String("gave");
        html += QStringLiteral(
                    "<tr><td>%1</td><td>%2</td><td class='num gave'>%3</td>"
                    "<td class='num got'>%4</td><td class='num'>%5</td></tr>")
                    .arg(entry.date.toHtmlEscaped(),
                         entry.desc.toHtmlEscaped(),
                         gave ? formatMinor(entry.amountMinor, m_currency).toHtmlEscaped() : QString(),
                         !gave ? formatMinor(entry.amountMinor, m_currency).toHtmlEscaped() : QString(),
                         formatMinor(running, m_currency, true).toHtmlEscaped());
    }
    html += QStringLiteral("</tbody></table></body></html>");

    {
        QPdfWriter writer(&file);
        writer.setTitle(tr("Account Statement - %1").arg(account.name));
        writer.setCreator(QStringLiteral("ledger-app"));
        writer.setPageSize(QPageSize(QPageSize::A4));
        writer.setPageMargins(QMarginsF(14, 14, 14, 14), QPageLayout::Millimeter);

        QTextDocument doc;
        doc.setHtml(html);
        doc.print(&writer);
    }

    if (!file.commit())
        return tr("Could not write %1.").arg(target);
    return {};
}

void Ledger::chooseExportPath(const QString &format, const QString &accountId)
{
    if (!m_picker) {
        setNotice(tr("Could not open a save dialog."), QStringLiteral("error"));
        return;
    }
    const QString suggested = QFileInfo(defaultExportPath(format, accountId)).fileName();
    const QString title = format == QLatin1String("account_pdf") ? tr("Export contact statement to PDF")
                        : format == QLatin1String("pdf") ? tr("Export ledger statement to PDF")
                        : format == QLatin1String("payments") ? tr("Export entries to CSV")
                                                              : tr("Export ledger to CSV");
    m_picker->saveFile(title, suggested,
                       [this](bool accepted, const QString &path, const QString &error) {
                           if (accepted && !path.isEmpty()) {
                               emit exportPathChosen(path);
                           } else if (!error.isEmpty()) {
                               setNotice(tr("Save dialog failed: %1").arg(error),
                                         QStringLiteral("error"));
                           }
                       });
}

QString Ledger::whatsappMessage(const QString &id) const
{
    const int idx = indexOf(id);
    if (idx < 0)
        return {};
    const Account &account = m_accounts.at(idx);
    const QString remaining = formatMinor(account.remainingMinor(), m_currency);
    if (account.dueDate.trimmed().isEmpty()) {
        return tr("Hi %1, this is a gentle reminder regarding the pending balance of %2. "
                  "Please let me know when you can process this. Thanks!")
            .arg(account.name, remaining);
    }
    return tr("Hi %1, this is a gentle reminder regarding the pending balance of %2 "
              "(due on %3). Please let me know when you can process this. Thanks!")
        .arg(account.name, remaining, account.dueDate);
}

QString Ledger::openWhatsapp(const QString &id, const QString &phone, const QString &customMessage)
{
    const int idx = indexOf(id);
    if (idx < 0)
        return tr("That record no longer exists.");

    const QString message = customMessage.trimmed().isEmpty() ? whatsappMessage(id)
                                                              : customMessage.trimmed();
    if (message.isEmpty())
        return tr("Enter a reminder message.");

    const QString digits = normalisePhone(phone);
    if (digits.size() < 7 || digits.size() > 15)
        return tr("Enter a phone number with 7 to 15 digits.");

    const QString url = QStringLiteral("https://wa.me/") + digits + QStringLiteral("?text=")
                        + QString::fromUtf8(QUrl::toPercentEncoding(message));
    if (!QDesktopServices::openUrl(QUrl(url)))
        return tr("Could not open a browser.");
    setNotice(tr("Opened WhatsApp for %1.").arg(m_accounts.at(idx).name),
              QStringLiteral("success"));
    return {};
}
