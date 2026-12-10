#include "ledger.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTextDocument>
#include <QUrl>

#include <algorithm>

#include "filepicker.h"

namespace {

QString normaliseSortMode(const QString &mode)
{
    if (mode == QLatin1String("remaining") || mode == QLatin1String("name")
        || mode == QLatin1String("newest")) {
        return mode;
    }
    return QStringLiteral("due");
}

} // namespace

Ledger::Ledger(const QString &dataDirectory, QObject *parent)
    : QObject(parent),
      m_directory(dataDirectory.isEmpty() ? QDir::homePath() + QStringLiteral("/.fintui")
                                          : dataDirectory),
      m_model(new AccountsModel(this))
{
    m_file = QDir(m_directory).filePath(QStringLiteral("data.json"));

    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                       QStringLiteral("ledger-app"), QStringLiteral("ledger-app"));
    m_autoSync = settings.value(QStringLiteral("sync/automatic"), true).toBool();
    m_model->setSort(normaliseSortMode(settings.value(QStringLiteral("ui/sortMode")).toString()));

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
        m_accounts = QJsonArray();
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
    if (!root.value(QStringLiteral("accounts")).isArray()
        && !root.value(QStringLiteral("accounts")).isUndefined()) {
        setDataError(tr("Data file has no accounts list."));
        armWatcher();
        return;
    }

    m_accounts = root.value(QStringLiteral("accounts")).toArray();
    setDataError(QString());

    bool migrated = false;
    migrate(m_accounts, &migrated);
    if (migrated)
        writeDocument();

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

// Mirrors the TUI's jq migration: drop the old account-level type and give
// every payment its own type, defaulting to "accept" as the script does.
void Ledger::migrate(QJsonArray &accounts, bool *changed) const
{
    for (int index = 0; index < accounts.size(); ++index) {
        QJsonObject account = accounts.at(index).toObject();
        if (account.contains(QStringLiteral("type"))) {
            account.remove(QStringLiteral("type"));
            *changed = true;
        }
        if (account.value(QStringLiteral("payments")).isArray()) {
            QJsonArray payments = account.value(QStringLiteral("payments")).toArray();
            bool paymentsChanged = false;
            for (int p = 0; p < payments.size(); ++p) {
                QJsonObject payment = payments.at(p).toObject();
                if (!payment.contains(QStringLiteral("type"))) {
                    payment.insert(QStringLiteral("type"), QStringLiteral("accept"));
                    payments.replace(p, payment);
                    paymentsChanged = true;
                }
            }
            if (paymentsChanged) {
                account.insert(QStringLiteral("payments"), payments);
                *changed = true;
            }
        }
        if (account.value(QStringLiteral("status")).toString().isEmpty()) {
            account.insert(QStringLiteral("status"), QStringLiteral("pending"));
            *changed = true;
        }
        accounts.replace(index, account);
    }
}

bool Ledger::writeDocument(QString *error)
{
    QJsonObject root;
    root.insert(QStringLiteral("accounts"), m_accounts);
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
    for (int index = 0; index < m_accounts.size(); ++index)
        if (m_accounts.at(index).toObject().value(QStringLiteral("id")).toVariant().toString() == id)
            return index;
    return -1;
}

void Ledger::refresh()
{
    m_model->setAccounts(m_accounts);
    ensureSelection();
    recomputeTotals();
    // The selected row may hold new numbers even when its id did not change.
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
    m_toReceive = 0;
    m_toPay = 0;
    m_pendingCount = 0;
    m_receiveCount = 0;
    m_giveCount = 0;
    m_paidCount = 0;
    m_overdueCount = 0;
    m_dueSoonCount = 0;

    for (const auto &value : m_accounts) {
        const Account account = accountFromJson(value.toObject());
        if (account.settled()) {
            ++m_paidCount;
            continue;
        }
        ++m_pendingCount;
        if (account.remaining() > 0) {
            m_toReceive += account.remaining();
            ++m_receiveCount;
        } else {
            m_toPay += -account.remaining();
            ++m_giveCount;
        }

        const int days = account.daysUntil(today);
        if (days == INT_MAX)
            continue;
        if (days < 0)
            ++m_overdueCount;
        else if (days <= 7)
            ++m_dueSoonCount;
    }
    emit totalsChanged();
}

QVariantList Ledger::reminders() const
{
    const QDate today = QDate::currentDate();
    QVector<QPair<QDate, Account>> due;
    for (const auto &value : m_accounts) {
        const Account account = accountFromJson(value.toObject());
        if (account.settled())
            continue;
        const QDate date = account.due();
        if (!date.isValid())
            continue;
        const int days = account.daysUntil(today);
        if (days <= 7)
            due.append({date, account});
    }
    std::stable_sort(due.begin(), due.end(), [](const auto &a, const auto &b) {
        return a.first < b.first;
    });

    QVariantList list;
    for (const auto &entry : due) {
        const Account &account = entry.second;
        QVariantMap map = account.toMap(today);
        map.insert(QStringLiteral("overdue"), account.daysUntil(today) < 0);
        list.append(map);
    }
    return list;
}

QVariantMap Ledger::selected() const
{
    const int index = indexOf(m_selectedId);
    if (index < 0)
        return {};
    return accountFromJson(m_accounts.at(index).toObject()).toMap();
}

QVariantMap Ledger::account(const QString &id) const
{
    const int index = indexOf(id);
    if (index < 0)
        return {};
    return accountFromJson(m_accounts.at(index).toObject()).toMap();
}

void Ledger::setFilterMode(const QString &mode)
{
    if (mode == m_model->filter())
        return;
    m_model->setFilter(mode);
    ensureSelection();
    emit filterChanged();
    emit selectionChanged();
}

void Ledger::setSortMode(const QString &mode)
{
    const QString cleaned = normaliseSortMode(mode);
    if (cleaned == m_model->sortMode())
        return;
    m_model->setSort(cleaned);
    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                       QStringLiteral("ledger-app"), QStringLiteral("ledger-app"));
    settings.setValue(QStringLiteral("ui/sortMode"), cleaned);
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
    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                       QStringLiteral("ledger-app"), QStringLiteral("ledger-app"));
    settings.setValue(QStringLiteral("sync/automatic"), enabled);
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

QString Ledger::addAccount(const QString &name, const QString &amount, const QString &dueDate,
                           const QString &info)
{
    if (m_dataError)
        return tr("The data file could not be read. Fix it before making changes.");

    const QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty())
        return tr("Enter a name.");

    double value = 0;
    if (!parseAmountText(amount, &value))
        return tr("Enter a valid amount, for example 500 or -500.");
    if (qFuzzyIsNull(value))
        return tr("Enter an amount other than zero.");

    const QString trimmedDue = dueDate.trimmed();
    if (!trimmedDue.isEmpty() && !ledgerDate(trimmedDue).isValid())
        return tr("Use a due date like 2026-11-30.");

    QString id = QString::number(QDateTime::currentSecsSinceEpoch());
    while (indexOf(id) >= 0)
        id = QString::number(id.toLongLong() + 1);

    QJsonObject initialPayment;
    initialPayment.insert(QStringLiteral("date"),
                          QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")));
    initialPayment.insert(QStringLiteral("amount"), std::abs(value));
    initialPayment.insert(QStringLiteral("type"),
                          value > 0 ? QStringLiteral("give") : QStringLiteral("accept"));
    initialPayment.insert(QStringLiteral("desc"),
                          info.trimmed().isEmpty() ? tr("Initial balance") : info.trimmed());
    initialPayment.insert(QStringLiteral("initial"), true);

    QJsonArray payments;
    payments.append(initialPayment);

    QJsonObject object;
    object.insert(QStringLiteral("id"), id);
    object.insert(QStringLiteral("name"), trimmedName);
    object.insert(QStringLiteral("amount"), amountToText(value));
    object.insert(QStringLiteral("amount_paid"), 0);
    object.insert(QStringLiteral("payments"), payments);
    object.insert(QStringLiteral("due_date"), trimmedDue);
    object.insert(QStringLiteral("info"), info);
    object.insert(QStringLiteral("status"), QStringLiteral("pending"));

    const QJsonArray before = m_accounts;
    m_accounts.append(object);
    QString saveError;
    if (!writeDocument(&saveError)) {
        m_accounts = before;
        return saveError;
    }
    m_undo.append(before);
    if (m_undo.size() > 100)
        m_undo.removeFirst();
    m_redo.clear();
    emit historyChanged();

    m_selectedId = id;
    refresh();
    emit dataEdited();
    setNotice(tr("Added %1.").arg(trimmedName), QStringLiteral("success"));
    return {};
}

QString Ledger::updateAccount(const QString &id, const QString &name, const QString &amount,
                              const QString &dueDate, const QString &info)
{
    if (m_dataError)
        return tr("The data file could not be read. Fix it before making changes.");

    const int index = indexOf(id);
    if (index < 0)
        return tr("That record no longer exists.");

    const QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty())
        return tr("Enter a name.");

    double value = 0;
    if (!parseAmountText(amount, &value))
        return tr("Enter a valid amount, for example 500 or -500.");
    if (qFuzzyIsNull(value))
        return tr("Enter an amount other than zero.");

    const QString trimmedDue = dueDate.trimmed();
    if (!trimmedDue.isEmpty() && !ledgerDate(trimmedDue).isValid())
        return tr("Use a due date like 2026-11-30.");

    const QJsonArray before = m_accounts;
    QJsonObject object = m_accounts.at(index).toObject();
    object.insert(QStringLiteral("name"), trimmedName);
    object.insert(QStringLiteral("amount"), amountToText(value));
    object.insert(QStringLiteral("due_date"), trimmedDue);
    object.insert(QStringLiteral("info"), info);

    QJsonArray payments = object.value(QStringLiteral("payments")).toArray();
    if (!payments.isEmpty() && payments.at(0).toObject().value(QStringLiteral("initial")).toBool(false)) {
        QJsonObject first = payments.at(0).toObject();
        first.insert(QStringLiteral("amount"), std::abs(value));
        first.insert(QStringLiteral("type"),
                     value > 0 ? QStringLiteral("give") : QStringLiteral("accept"));
        first.insert(QStringLiteral("desc"),
                     info.trimmed().isEmpty() ? tr("Initial balance") : info.trimmed());
        payments.replace(0, first);
        object.insert(QStringLiteral("payments"), payments);
    }

    const double paid = ledgerNumber(object.value(QStringLiteral("amount_paid")));
    const bool settled = std::abs(value - paid) < 0.005;
    object.insert(QStringLiteral("status"), settled ? QStringLiteral("paid")
                                                    : QStringLiteral("pending"));
    m_accounts.replace(index, object);

    QString saveError;
    if (!writeDocument(&saveError)) {
        m_accounts = before;
        return saveError;
    }
    m_undo.append(before);
    if (m_undo.size() > 100)
        m_undo.removeFirst();
    m_redo.clear();
    emit historyChanged();

    refresh();
    emit dataEdited();
    setNotice(tr("Updated %1.").arg(trimmedName), QStringLiteral("success"));
    return {};
}

QString Ledger::deleteAccount(const QString &id)
{
    if (m_dataError)
        return tr("The data file could not be read. Fix it before making changes.");

    const int index = indexOf(id);
    if (index < 0)
        return tr("That record no longer exists.");

    const QJsonArray before = m_accounts;
    const QString name = m_accounts.at(index).toObject().value(QStringLiteral("name")).toString();
    m_accounts.removeAt(index);

    QString saveError;
    if (!writeDocument(&saveError)) {
        m_accounts = before;
        return saveError;
    }
    m_undo.append(before);
    if (m_undo.size() > 100)
        m_undo.removeFirst();
    m_redo.clear();
    emit historyChanged();

    if (m_selectedId == id)
        m_selectedId.clear();
    refresh();
    emit dataEdited();
    setNotice(tr("Deleted %1.").arg(name), QStringLiteral("success"));
    return {};
}

QString Ledger::logPayment(const QString &id, const QString &type, const QString &amount,
                           const QString &date, const QString &desc)
{
    if (m_dataError)
        return tr("The data file could not be read. Fix it before making changes.");

    const int index = indexOf(id);
    if (index < 0)
        return tr("That record no longer exists.");

    const QString direction = type == QLatin1String("give") ? QStringLiteral("give")
                                                             : QStringLiteral("accept");
    if (type != QLatin1String("accept") && type != QLatin1String("give"))
        return tr("Choose whether money was received or given.");

    double value = 0;
    if (!parseAmountText(amount, &value))
        return tr("Enter a valid amount, for example 500.");
    if (value <= 0)
        return tr("Enter an amount greater than zero.");

    const QString paymentDate = date.trimmed().isEmpty()
                                    ? QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"))
                                    : date.trimmed();
    if (!ledgerDate(paymentDate).isValid())
        return tr("Use a date like 2026-11-30.");

    QJsonObject object = m_accounts.at(index).toObject();
    const QString status = object.value(QStringLiteral("status")).toString();
    if (status == QLatin1String("paid"))
        return tr("This account is settled. Remove a payment from its history to reopen it.");

    const double total = ledgerNumber(object.value(QStringLiteral("amount")));
    const double paid = ledgerNumber(object.value(QStringLiteral("amount_paid")));
    const double newPaid = direction == QLatin1String("accept") ? paid + value : paid - value;
    const double balance = total - newPaid;
    const bool settled = std::abs(balance) < 0.005;

    QJsonArray payments = object.value(QStringLiteral("payments")).toArray();
    QJsonObject payment;
    payment.insert(QStringLiteral("date"), paymentDate);
    payment.insert(QStringLiteral("amount"), value);
    payment.insert(QStringLiteral("type"), direction);
    payment.insert(QStringLiteral("desc"), desc.trimmed().isEmpty() ? QStringLiteral("None")
                                                                    : desc.trimmed());
    payments.append(payment);

    const QJsonArray before = m_accounts;
    object.insert(QStringLiteral("amount_paid"), newPaid);
    object.insert(QStringLiteral("status"), settled ? QStringLiteral("paid")
                                                    : QStringLiteral("pending"));
    object.insert(QStringLiteral("payments"), payments);
    m_accounts.replace(index, object);

    QString saveError;
    if (!writeDocument(&saveError)) {
        m_accounts = before;
        return saveError;
    }
    m_undo.append(before);
    if (m_undo.size() > 100)
        m_undo.removeFirst();
    m_redo.clear();
    emit historyChanged();

    refresh();
    emit dataEdited();
    if (settled)
        setNotice(tr("Payment logged. Balance settled to zero."), QStringLiteral("success"));
    else
        setNotice(tr("Payment logged. New balance %1%2.")
                      .arg(currency(), amountToText(balance)),
                  QStringLiteral("success"));
    return {};
}

// Removing a payment takes its money back out of the balance and lets the
// record reopen if it is no longer settled.
QString Ledger::removePayment(const QString &id, int paymentIndex)
{
    if (m_dataError)
        return tr("The data file could not be read. Fix it before making changes.");

    const int index = indexOf(id);
    if (index < 0)
        return tr("That record no longer exists.");

    QJsonObject object = m_accounts.at(index).toObject();
    QJsonArray payments = object.value(QStringLiteral("payments")).toArray();
    if (paymentIndex < 0 || paymentIndex >= payments.size())
        return tr("That payment no longer exists.");

    const QJsonObject payment = payments.at(paymentIndex).toObject();
    if (payment.value(QStringLiteral("initial")).toBool(false))
        return tr("The initial payment cannot be removed. Edit or delete the account instead.");
    const double value = ledgerNumber(payment.value(QStringLiteral("amount")));
    const bool received = payment.value(QStringLiteral("type")).toString() != QLatin1String("give");
    const double total = ledgerNumber(object.value(QStringLiteral("amount")));
    const double paid = ledgerNumber(object.value(QStringLiteral("amount_paid")));
    // Undo the payment's own effect on the balance, then round away the dust
    // that adding and subtracting decimals can leave behind.
    double newPaid = received ? paid - value : paid + value;
    newPaid = std::round(newPaid * 100.0) / 100.0;
    const double balance = total - newPaid;
    const bool settled = std::abs(balance) < 0.005;

    payments.removeAt(paymentIndex);

    const QJsonArray before = m_accounts;
    object.insert(QStringLiteral("amount_paid"), newPaid);
    object.insert(QStringLiteral("status"), settled ? QStringLiteral("paid")
                                                    : QStringLiteral("pending"));
    object.insert(QStringLiteral("payments"), payments);
    m_accounts.replace(index, object);

    QString saveError;
    if (!writeDocument(&saveError)) {
        m_accounts = before;
        return saveError;
    }
    m_undo.append(before);
    if (m_undo.size() > 100)
        m_undo.removeFirst();
    m_redo.clear();
    emit historyChanged();

    refresh();
    emit dataEdited();
    setNotice(tr("Payment removed. New balance %1%2.").arg(currency(), amountToText(balance)),
              QStringLiteral("success"));
    return {};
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
    const QJsonArray current = m_accounts;
    const QJsonArray snapshot = m_undo.takeLast();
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
    const QJsonArray current = m_accounts;
    const QJsonArray snapshot = m_redo.takeLast();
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

namespace {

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

QString formatMoneyHtml(const QString &currency, double value)
{
    const double absValue = std::abs(value);
    const int decimals = std::abs(absValue - std::round(absValue)) < 0.005 ? 0 : 2;
    const QString formatted = currency + QLocale().toString(absValue, 'f', decimals);
    return value < 0 ? QStringLiteral("−") + formatted : formatted;
}

} // namespace

QString Ledger::defaultExportPath(const QString &format) const
{
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"));
    if (format == QLatin1String("payments"))
        return QDir::homePath() + QStringLiteral("/fintui_payments_") + stamp + QStringLiteral(".csv");
    if (format == QLatin1String("pdf"))
        return QDir::homePath() + QStringLiteral("/fintui_statement_") + stamp + QStringLiteral(".pdf");
    return QDir::homePath() + QStringLiteral("/fintui_export_") + stamp + QStringLiteral(".csv");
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
    out += "\"ID\",\"Name\",\"Total Amount\",\"Amount Paid\",\"Remaining\",\"Due Date\",\"Status\",\"Info\"\n";
    for (const auto &value : m_accounts) {
        const QJsonObject object = value.toObject();
        const Account account = accountFromJson(object);
        const QVariantList row{
            account.id,
            account.name,
            object.value(QStringLiteral("amount")).toVariant().toString(),
            account.amountPaid,
            account.remaining(),
            account.dueDate,
            account.status,
            account.info,
        };
        QStringList fields;
        for (int column = 0; column < row.size(); ++column) {
            if (column == 3 || column == 4) {
                fields.append(QString::number(row.at(column).toDouble(), 'g', 15));
            } else {
                fields.append(csvField(row.at(column).toString()));
            }
        }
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
    out += "\"Account ID\",\"Name\",\"Payment Date\",\"Type\",\"Amount\",\"Description\",\"Account Remaining\",\"Account Status\"\n";
    for (const auto &value : m_accounts) {
        const Account account = accountFromJson(value.toObject());
        for (const auto &payment : account.payments) {
            const QStringList fields{
                csvField(account.id),
                csvField(account.name),
                csvField(payment.date),
                csvField(payment.type),
                csvField(QVariant(payment.amount)),
                csvField(payment.desc),
                csvField(QVariant(account.remaining())),
                csvField(account.status),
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
        ".summary td { width: 25%; background: #f6f8fa; }"
        "</style></head><body>");

    html += QStringLiteral("<h1>%1</h1>").arg(tr("Ledger Statement").toHtmlEscaped());
    html += QStringLiteral("<div class='meta'>%1</div>")
                .arg(tr("Generated %1").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm")))
                         .toHtmlEscaped());

    html += QStringLiteral(
                "<table class='summary'><tr>"
                "<td><b>%1</b><br/>%2</td>"
                "<td><b>%3</b><br/>%4</td>"
                "<td><b>%5</b><br/>%6</td>"
                "<td><b>%7</b><br/>%8</td>"
                "</tr></table>")
                .arg(tr("To receive").toHtmlEscaped(), formatMoneyHtml(currency(), m_toReceive).toHtmlEscaped(),
                     tr("To pay").toHtmlEscaped(), formatMoneyHtml(currency(), m_toPay).toHtmlEscaped(),
                     tr("Pending").toHtmlEscaped(), QString::number(m_pendingCount),
                     tr("Settled").toHtmlEscaped(), QString::number(m_paidCount));

    html += QStringLiteral("<h2>%1</h2>").arg(tr("Accounts").toHtmlEscaped());
    html += QStringLiteral(
                "<table><thead><tr>"
                "<th>%1</th><th>%2</th><th class='num'>%3</th><th class='num'>%4</th>"
                "<th class='num'>%5</th><th>%6</th><th>%7</th><th>%8</th>"
                "</tr></thead><tbody>")
                .arg(tr("ID").toHtmlEscaped(), tr("Name").toHtmlEscaped(),
                     tr("Initial").toHtmlEscaped(), tr("Net Paid").toHtmlEscaped(),
                     tr("Remaining").toHtmlEscaped(), tr("Due Date").toHtmlEscaped(),
                     tr("Status").toHtmlEscaped(), tr("Notes").toHtmlEscaped());

    int paymentCount = 0;
    for (const auto &value : m_accounts) {
        const Account account = accountFromJson(value.toObject());
        paymentCount += account.payments.size();
        html += QStringLiteral(
                    "<tr><td>%1</td><td>%2</td><td class='num'>%3</td><td class='num'>%4</td>"
                    "<td class='num'>%5</td><td>%6</td><td>%7</td><td>%8</td></tr>")
                    .arg(account.id.toHtmlEscaped(),
                         account.name.toHtmlEscaped(),
                         formatMoneyHtml(currency(), account.amount).toHtmlEscaped(),
                         formatMoneyHtml(currency(), account.amountPaid).toHtmlEscaped(),
                         formatMoneyHtml(currency(), account.remaining()).toHtmlEscaped(),
                         account.dueDate.toHtmlEscaped(),
                         (account.settled() ? tr("Settled") : tr("Pending")).toHtmlEscaped(),
                         account.info.toHtmlEscaped());
    }
    if (m_accounts.isEmpty()) {
        html += QStringLiteral("<tr><td colspan='8'>%1</td></tr>").arg(tr("No accounts recorded.").toHtmlEscaped());
    }
    html += QStringLiteral("</tbody></table>");

    if (paymentCount > 0) {
        html += QStringLiteral("<h2>%1</h2>").arg(tr("Payment History").toHtmlEscaped());
        html += QStringLiteral(
                    "<table><thead><tr>"
                    "<th>%1</th><th>%2</th><th>%3</th><th class='num'>%4</th><th>%5</th>"
                    "</tr></thead><tbody>")
                    .arg(tr("Account").toHtmlEscaped(), tr("Date").toHtmlEscaped(),
                         tr("Type").toHtmlEscaped(), tr("Amount").toHtmlEscaped(),
                         tr("Description").toHtmlEscaped());
        for (const auto &value : m_accounts) {
            const Account account = accountFromJson(value.toObject());
            for (const auto &payment : account.payments) {
                const QString typeLabel = payment.type == QLatin1String("give") ? tr("Given") : tr("Received");
                html += QStringLiteral(
                            "<tr><td>%1</td><td>%2</td><td>%3</td><td class='num'>%4</td><td>%5</td></tr>")
                            .arg(account.name.toHtmlEscaped(),
                                 payment.date.toHtmlEscaped(),
                                 typeLabel.toHtmlEscaped(),
                                 formatMoneyHtml(currency(), payment.amount).toHtmlEscaped(),
                                 payment.desc.toHtmlEscaped());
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

void Ledger::chooseExportPath(const QString &format)
{
    if (!m_picker) {
        setNotice(tr("Could not open a save dialog."), QStringLiteral("error"));
        return;
    }
    const QString suggested = QFileInfo(defaultExportPath(format)).fileName();
    const QString title = format == QLatin1String("pdf") ? tr("Export ledger statement to PDF")
                        : format == QLatin1String("payments") ? tr("Export payments to CSV")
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
    const int index = indexOf(id);
    if (index < 0)
        return {};
    const Account account = accountFromJson(m_accounts.at(index).toObject());
    const QString remaining = currency() + amountToText(account.remaining());
    const QString total = currency() + amountToText(account.amount);
    return tr("Hi %1, this is a gentle reminder regarding the pending amount of %2. "
              "(Total was %3, due on %4). Please let me know when you can process this. Thanks!")
        .arg(account.name, remaining, total, account.dueDate);
}

QString Ledger::openWhatsapp(const QString &id, const QString &phone)
{
    const QString message = whatsappMessage(id);
    if (message.isEmpty())
        return tr("That record no longer exists.");

    QString digits;
    for (const auto character : phone)
        if (character.isDigit())
            digits.append(character);
    if (digits.size() < 7 || digits.size() > 15)
        return tr("Enter a phone number with 7 to 15 digits.");

    const QString url = QStringLiteral("https://wa.me/") + digits + QStringLiteral("?text=")
                        + QString::fromUtf8(QUrl::toPercentEncoding(message));
    if (!QDesktopServices::openUrl(QUrl(url)))
        return tr("Could not open a browser.");
    setNotice(tr("Opened WhatsApp for %1.").arg(account(id).value(QStringLiteral("name")).toString()),
              QStringLiteral("success"));
    return {};
}
