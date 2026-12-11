#include "cli.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>

#include "ledger.h"
#include "settings.h"

namespace {

QTextStream &out()
{
    static QTextStream stream(stdout);
    return stream;
}

QTextStream &err()
{
    static QTextStream stream(stderr);
    return stream;
}

QString optionValue(const QStringList &arguments, const QString &flag)
{
    const int idx = arguments.indexOf(flag);
    if (idx >= 0 && idx + 1 < arguments.size())
        return arguments.at(idx + 1);
    return {};
}

void printUsage()
{
    out() << "Usage: ledger-app [command]\n\n"
             "  ledger-app                 open the window\n"
             "  ledger-app open            open the window\n"
             "  ledger-app check [--data-dir DIR] [--json]\n"
             "                             validate the data file and print totals\n"
             "  ledger-app list [--filter MODE] [--tag TAG] [--search TEXT] [--data-dir DIR] [--json]\n"
             "                             list accounts matching filter/search\n"
             "  ledger-app daybook [--type gave|got] [--range all|today|7d|30d|month]\n"
             "                     [--tag TAG] [--search TEXT] [--data-dir DIR] [--json]\n"
             "                             list chronological entries across all contacts\n"
             "  ledger-app reminders [--data-dir DIR] [--json]\n"
             "                             list overdue and upcoming due accounts\n"
             "  ledger-app add --name NAME --amount AMOUNT [--due YYYY-MM-DD] [--phone PHONE]\n"
             "                 [--tags t1,t2] [--notes NOTES] [--data-dir DIR] [--json]\n"
             "                             add a new account\n"
             "  ledger-app pay --id ID --type gave|got --amount AMOUNT\n"
             "                 [--date YYYY-MM-DD] [--desc DESC] [--data-dir DIR] [--json]\n"
             "                             log a You Gave or You Got entry against an account\n"
             "  ledger-app export [--csv PATH | --payments-csv PATH | --pdf PATH] [--account ID]\n"
             "                    [--data-dir DIR] [--json]\n"
             "                             write the ledger (or one contact statement) to CSV or PDF\n"
             "  ledger-app skill install [--json]\n"
             "                             install the agent skill\n"
             "  ledger-app --version       print the version\n"
             "  ledger-app --help          print this help\n";
    out().flush();
}

void writeJson(const QJsonObject &object)
{
    out() << QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Indented));
    out().flush();
}

QJsonObject summaryObject(Ledger &ledger)
{
    QJsonObject object;
    object.insert(QStringLiteral("ok"), !ledger.dataError());
    object.insert(QStringLiteral("data_file"), ledger.dataFile());
    object.insert(QStringLiteral("currency"), ledger.currency());
    object.insert(QStringLiteral("reminder_days"), ledger.reminderDays());
    object.insert(QStringLiteral("accounts"), ledger.pendingCount() + ledger.paidCount());
    object.insert(QStringLiteral("pending"), ledger.pendingCount());
    object.insert(QStringLiteral("paid"), ledger.paidCount());
    object.insert(QStringLiteral("to_receive"), ledger.toReceive());
    object.insert(QStringLiteral("to_pay"), ledger.toPay());
    object.insert(QStringLiteral("net_balance"), ledger.netBalance());
    object.insert(QStringLiteral("overdue"), ledger.overdueCount());
    object.insert(QStringLiteral("due_soon"), ledger.dueSoonCount());
    object.insert(QStringLiteral("reminders"), QJsonArray::fromVariantList(ledger.reminders()));
    if (ledger.dataError())
        object.insert(QStringLiteral("error"), ledger.notice());
    return object;
}

int check(const QStringList &arguments)
{
    const bool json = arguments.contains(QStringLiteral("--json"));
    const QString dataDir = optionValue(arguments, QStringLiteral("--data-dir"));
    Settings settings;
    Ledger ledger(dataDir, &settings);
    const QJsonObject object = summaryObject(ledger);

    if (ledger.dataError()) {
        err() << ledger.notice() << "\n";
        err().flush();
        if (json)
            writeJson(object);
        return 1;
    }

    if (json) {
        writeJson(object);
        return 0;
    }

    out() << "Data file: " << ledger.dataFile() << "\n"
          << "Accounts: " << object.value(QStringLiteral("accounts")).toInt() << " ("
          << ledger.pendingCount() << " pending, " << ledger.paidCount() << " settled)\n"
          << "To receive: " << ledger.currency() << ledger.toReceive() << "\n"
          << "To pay: " << ledger.currency() << ledger.toPay() << "\n"
          << "Net balance: " << ledger.currency() << ledger.netBalance() << "\n"
          << "Overdue: " << ledger.overdueCount() << "\n"
          << "Due within " << ledger.reminderDays() << " days: " << ledger.dueSoonCount() << "\n";
    out().flush();
    return 0;
}

int listAccounts(const QStringList &arguments)
{
    const bool json = arguments.contains(QStringLiteral("--json"));
    const QString dataDir = optionValue(arguments, QStringLiteral("--data-dir"));
    const QString filter = optionValue(arguments, QStringLiteral("--filter"));
    const QString tag = optionValue(arguments, QStringLiteral("--tag"));
    const QString search = optionValue(arguments, QStringLiteral("--search"));

    Settings settings;
    Ledger ledger(dataDir, &settings);
    if (ledger.dataError()) {
        err() << ledger.notice() << "\n";
        err().flush();
        return 1;
    }

    if (!filter.isEmpty())
        ledger.setFilterMode(filter);
    if (!tag.isEmpty())
        ledger.setTagFilter(tag);
    if (!search.isEmpty())
        ledger.setSearch(search);

    QJsonArray list;
    for (int row = 0; row < ledger.accounts()->rowCount(); ++row)
        list.append(QJsonObject::fromVariantMap(ledger.accounts()->get(row)));

    if (json) {
        QJsonObject obj;
        obj.insert(QStringLiteral("ok"), true);
        obj.insert(QStringLiteral("count"), list.size());
        obj.insert(QStringLiteral("accounts"), list);
        writeJson(obj);
        return 0;
    }

    if (list.isEmpty()) {
        out() << "No accounts match.\n";
        out().flush();
        return 0;
    }
    for (const auto &item : list) {
        const QJsonObject obj = item.toObject();
        out() << obj.value(QStringLiteral("id")).toString() << " | "
              << obj.value(QStringLiteral("name")).toString() << " | "
              << ledger.currency() << obj.value(QStringLiteral("remaining")).toDouble() << " | "
              << obj.value(QStringLiteral("status")).toString()
              << (obj.value(QStringLiteral("dueDate")).toString().isEmpty()
                      ? QString()
                      : QStringLiteral(" | due ") + obj.value(QStringLiteral("dueDate")).toString())
              << "\n";
    }
    out().flush();
    return 0;
}

int daybookCommand(const QStringList &arguments)
{
    const bool json = arguments.contains(QStringLiteral("--json"));
    const QString dataDir = optionValue(arguments, QStringLiteral("--data-dir"));
    const QString type = optionValue(arguments, QStringLiteral("--type"));
    const QString range = optionValue(arguments, QStringLiteral("--range"));
    const QString tag = optionValue(arguments, QStringLiteral("--tag"));
    const QString search = optionValue(arguments, QStringLiteral("--search"));

    Settings settings;
    Ledger ledger(dataDir, &settings);
    if (ledger.dataError()) {
        err() << ledger.notice() << "\n";
        err().flush();
        return 1;
    }

    const QVariantMap result = ledger.daybook(type.isEmpty() ? QStringLiteral("all") : type,
                                              range.isEmpty() ? QStringLiteral("all") : range,
                                              tag, search);
    if (json) {
        QJsonObject obj = QJsonObject::fromVariantMap(result);
        obj.insert(QStringLiteral("ok"), true);
        writeJson(obj);
        return 0;
    }

    const QVariantList entries = result.value(QStringLiteral("entries")).toList();
    if (entries.isEmpty()) {
        out() << "No daybook entries match.\n";
        out().flush();
        return 0;
    }
    for (const auto &v : entries) {
        const QVariantMap m = v.toMap();
        const QString dir = m.value(QStringLiteral("type")).toString() == QLatin1String("gave")
                                ? QStringLiteral("YOU GAVE")
                                : QStringLiteral("YOU GOT");
        out() << m.value(QStringLiteral("date")).toString() << " | "
              << m.value(QStringLiteral("accountName")).toString() << " | "
              << dir << " " << ledger.currency() << m.value(QStringLiteral("amount")).toDouble()
              << (m.value(QStringLiteral("desc")).toString().isEmpty()
                      ? QString()
                      : QStringLiteral(" | ") + m.value(QStringLiteral("desc")).toString())
              << "\n";
    }
    out().flush();
    return 0;
}

int remindersCommand(const QStringList &arguments)
{
    const bool json = arguments.contains(QStringLiteral("--json"));
    const QString dataDir = optionValue(arguments, QStringLiteral("--data-dir"));
    Settings settings;
    Ledger ledger(dataDir, &settings);
    if (ledger.dataError()) {
        err() << ledger.notice() << "\n";
        err().flush();
        return 1;
    }

    const QVariantList items = ledger.reminders();
    if (json) {
        QJsonObject obj;
        obj.insert(QStringLiteral("ok"), true);
        obj.insert(QStringLiteral("reminder_days"), ledger.reminderDays());
        obj.insert(QStringLiteral("reminders"), QJsonArray::fromVariantList(items));
        writeJson(obj);
        return 0;
    }

    if (items.isEmpty()) {
        out() << "Nothing is overdue or due within " << ledger.reminderDays() << " days.\n";
        out().flush();
        return 0;
    }
    for (const auto &v : items) {
        const QVariantMap m = v.toMap();
        out() << m.value(QStringLiteral("name")).toString() << " | "
              << ledger.currency() << m.value(QStringLiteral("remaining")).toDouble() << " | "
              << m.value(QStringLiteral("dueDate")).toString()
              << (m.value(QStringLiteral("overdue")).toBool() ? " (OVERDUE)" : " (DUE SOON)")
              << "\n";
    }
    out().flush();
    return 0;
}

int addCommand(const QStringList &arguments)
{
    const bool json = arguments.contains(QStringLiteral("--json"));
    const QString dataDir = optionValue(arguments, QStringLiteral("--data-dir"));
    const QString name = optionValue(arguments, QStringLiteral("--name"));
    const QString amount = optionValue(arguments, QStringLiteral("--amount"));
    const QString due = optionValue(arguments, QStringLiteral("--due"));
    const QString phone = optionValue(arguments, QStringLiteral("--phone"));
    const QString tags = optionValue(arguments, QStringLiteral("--tags"));
    const QString notes = optionValue(arguments, QStringLiteral("--notes"));

    Settings settings;
    Ledger ledger(dataDir, &settings);
    const QString error = ledger.addAccount(name, amount, due, notes, phone, tags);
    if (!error.isEmpty()) {
        err() << error << "\n";
        err().flush();
        if (json) {
            QJsonObject obj;
            obj.insert(QStringLiteral("ok"), false);
            obj.insert(QStringLiteral("error"), error);
            writeJson(obj);
        }
        return 1;
    }

    const QJsonObject account = QJsonObject::fromVariantMap(ledger.selected());
    if (json) {
        QJsonObject obj;
        obj.insert(QStringLiteral("ok"), true);
        obj.insert(QStringLiteral("account"), account);
        writeJson(obj);
    } else {
        out() << "Added " << account.value(QStringLiteral("name")).toString()
              << " (" << account.value(QStringLiteral("id")).toString() << ")\n";
        out().flush();
    }
    return 0;
}

int payCommand(const QStringList &arguments)
{
    const bool json = arguments.contains(QStringLiteral("--json"));
    const QString dataDir = optionValue(arguments, QStringLiteral("--data-dir"));
    const QString id = optionValue(arguments, QStringLiteral("--id"));
    const QString type = optionValue(arguments, QStringLiteral("--type"));
    const QString amount = optionValue(arguments, QStringLiteral("--amount"));
    const QString date = optionValue(arguments, QStringLiteral("--date"));
    const QString desc = optionValue(arguments, QStringLiteral("--desc"));

    if (id.trimmed().isEmpty()) {
        const QString msg = QStringLiteral("Provide --id ACCOUNT_ID.");
        err() << msg << "\n";
        err().flush();
        if (json) {
            QJsonObject obj;
            obj.insert(QStringLiteral("ok"), false);
            obj.insert(QStringLiteral("error"), msg);
            writeJson(obj);
        }
        return 2;
    }

    Settings settings;
    Ledger ledger(dataDir, &settings);
    const QString error = ledger.logEntry(id, type, amount, date, desc);
    if (!error.isEmpty()) {
        err() << error << "\n";
        err().flush();
        if (json) {
            QJsonObject obj;
            obj.insert(QStringLiteral("ok"), false);
            obj.insert(QStringLiteral("error"), error);
            writeJson(obj);
        }
        return 1;
    }

    const QJsonObject account = QJsonObject::fromVariantMap(ledger.account(id));
    if (json) {
        QJsonObject obj;
        obj.insert(QStringLiteral("ok"), true);
        obj.insert(QStringLiteral("account"), account);
        writeJson(obj);
    } else {
        out() << "Updated " << account.value(QStringLiteral("name")).toString()
              << ": remaining " << ledger.currency()
              << account.value(QStringLiteral("remaining")).toDouble() << "\n";
        out().flush();
    }
    return 0;
}

int exportFile(const QStringList &arguments)
{
    const bool json = arguments.contains(QStringLiteral("--json"));
    const QString dataDir = optionValue(arguments, QStringLiteral("--data-dir"));
    const QString accountId = optionValue(arguments, QStringLiteral("--account"));
    QString format = QStringLiteral("csv");
    QString path;

    auto readFlagPath = [&](const QString &flagName, const QString &mode) {
        const int flag = arguments.indexOf(flagName);
        if (flag >= 0) {
            format = mode;
            if (flag + 1 < arguments.size())
                path = arguments.at(flag + 1);
            return true;
        }
        return false;
    };

    if (!readFlagPath(QStringLiteral("--payments-csv"), QStringLiteral("payments"))
        && !readFlagPath(QStringLiteral("--pdf"), QStringLiteral("pdf"))) {
        readFlagPath(QStringLiteral("--csv"), QStringLiteral("csv"));
    }

    if (path.isEmpty() && arguments.size() > 1 && !arguments.at(1).startsWith(QLatin1Char('-')))
        path = arguments.at(1);
    if (path.isEmpty()) {
        err() << "ledger-app: export needs --csv PATH, --payments-csv PATH, or --pdf PATH\n";
        err().flush();
        return 2;
    }

    Settings settings;
    Ledger ledger(dataDir, &settings);
    if (ledger.dataError()) {
        err() << ledger.notice() << "\n";
        err().flush();
        return 1;
    }

    const QString error = (format == QLatin1String("pdf") && !accountId.isEmpty())
                              ? ledger.exportAccountPdf(accountId, path)
                        : format == QLatin1String("pdf") ? ledger.exportPdf(path)
                        : format == QLatin1String("payments") ? ledger.exportPaymentsCsv(path)
                                                              : ledger.exportCsv(path);
    if (!error.isEmpty()) {
        err() << error << "\n";
        err().flush();
        if (json) {
            QJsonObject object;
            object.insert(QStringLiteral("ok"), false);
            object.insert(QStringLiteral("error"), error);
            writeJson(object);
        }
        return 1;
    }

    if (json) {
        QJsonObject object;
        object.insert(QStringLiteral("ok"), true);
        object.insert(QStringLiteral("format"), format);
        object.insert(QStringLiteral("path"), path);
        object.insert(QStringLiteral("accounts"), ledger.pendingCount() + ledger.paidCount());
        writeJson(object);
    } else {
        out() << "Exported to " << path << "\n";
        out().flush();
    }
    return 0;
}

int installSkill(const QStringList &arguments)
{
    const bool json = arguments.contains(QStringLiteral("--json"));
    const QString directory = QDir::homePath() + QStringLiteral("/.agents/skills/ledger-app");
    const QString target = directory + QStringLiteral("/SKILL.md");

    QDir().mkpath(directory);
    QFile source(QStringLiteral(":/skill/SKILL.md"));
    if (!source.open(QIODevice::ReadOnly) || !QDir().mkpath(directory)) {
        err() << "ledger-app: the bundled skill could not be read.\n";
        err().flush();
        return 1;
    }

    QFile file(target);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)
        || file.write(source.readAll()) < 0) {
        err() << "ledger-app: could not write " << target << "\n";
        err().flush();
        return 1;
    }
    file.close();

    if (json) {
        QJsonObject object;
        object.insert(QStringLiteral("ok"), true);
        object.insert(QStringLiteral("path"), target);
        writeJson(object);
    } else {
        out() << "Installed the ledger-app skill at " << target << "\n";
        out().flush();
    }
    return 0;
}

} // namespace

int runCli(const QStringList &arguments)
{
    if (arguments.isEmpty()) {
        printUsage();
        return 0;
    }

    const QString command = arguments.at(1);
    if (command == QLatin1String("--help") || command == QLatin1String("-h")
        || command == QLatin1String("help")) {
        printUsage();
        return 0;
    }
    if (command == QLatin1String("--version") || command == QLatin1String("version")) {
        out() << "ledger-app " << QCoreApplication::applicationVersion() << "\n";
        out().flush();
        return 0;
    }
    if (command == QLatin1String("check") || command == QLatin1String("summary"))
        return check(arguments.mid(1));
    if (command == QLatin1String("list"))
        return listAccounts(arguments.mid(1));
    if (command == QLatin1String("daybook"))
        return daybookCommand(arguments.mid(1));
    if (command == QLatin1String("reminders"))
        return remindersCommand(arguments.mid(1));
    if (command == QLatin1String("add"))
        return addCommand(arguments.mid(1));
    if (command == QLatin1String("pay"))
        return payCommand(arguments.mid(1));
    if (command == QLatin1String("export"))
        return exportFile(arguments.mid(1));
    if (command == QLatin1String("skill")) {
        if (arguments.size() > 2 && arguments.at(2) == QLatin1String("install"))
            return installSkill(arguments.mid(2));
        err() << "ledger-app: use 'skill install'\n";
        err().flush();
        return 2;
    }

    err() << "ledger-app: unknown command '" << command << "'\n";
    err().flush();
    printUsage();
    return 2;
}
