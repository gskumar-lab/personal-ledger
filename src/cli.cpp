#include "cli.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>

#include "ledger.h"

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

void printUsage()
{
    out() << "Usage: ledger-app [command]\n\n"
             "  ledger-app                 open the window\n"
             "  ledger-app open            open the window\n"
             "  ledger-app check [--json]  validate the data file and print totals\n"
             "  ledger-app export [--csv PATH | --payments-csv PATH | --pdf PATH] [--json]\n"
             "                             write the ledger to CSV or PDF\n"
             "  ledger-app skill install [--json]\n"
             "                             install the agent skill\n"
             "  ledger-app --version       print the version\n"
             "  ledger-app --help          print this help\n\n"
             "The ledger lives in ~/.fintui/data.json, the same file the TUI uses.\n";
    out().flush();
}

QJsonObject summaryObject(Ledger &ledger, int accountCount)
{
    QJsonObject object;
    object.insert(QStringLiteral("ok"), !ledger.dataError());
    object.insert(QStringLiteral("data_file"), ledger.dataFile());
    object.insert(QStringLiteral("accounts"), accountCount);
    object.insert(QStringLiteral("pending"), ledger.pendingCount());
    object.insert(QStringLiteral("paid"), ledger.paidCount());
    object.insert(QStringLiteral("to_receive"), ledger.toReceive());
    object.insert(QStringLiteral("to_pay"), ledger.toPay());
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
    Ledger ledger;
    const QJsonObject object = summaryObject(ledger, ledger.pendingCount() + ledger.paidCount());

    if (ledger.dataError()) {
        err() << ledger.notice() << "\n";
        err().flush();
        if (json) {
            out() << QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Indented));
            out().flush();
        }
        return 1;
    }

    if (json) {
        out() << QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Indented));
        out().flush();
        return 0;
    }

    out() << "Data file: " << ledger.dataFile() << "\n"
          << "Accounts: " << object.value(QStringLiteral("accounts")).toInt() << " ("
          << ledger.pendingCount() << " pending, " << ledger.paidCount() << " settled)\n"
          << "To receive: " << ledger.currency() << ledger.toReceive() << "\n"
          << "To pay: " << ledger.currency() << ledger.toPay() << "\n"
          << "Overdue: " << ledger.overdueCount() << "\n"
          << "Due within 7 days: " << ledger.dueSoonCount() << "\n";
    out().flush();
    return 0;
}

int exportFile(const QStringList &arguments)
{
    const bool json = arguments.contains(QStringLiteral("--json"));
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

    Ledger ledger;
    if (ledger.dataError()) {
        err() << ledger.notice() << "\n";
        err().flush();
        return 1;
    }

    const QString error = format == QLatin1String("pdf") ? ledger.exportPdf(path)
                        : format == QLatin1String("payments") ? ledger.exportPaymentsCsv(path)
                                                              : ledger.exportCsv(path);
    if (!error.isEmpty()) {
        err() << error << "\n";
        err().flush();
        if (json) {
            QJsonObject object;
            object.insert(QStringLiteral("ok"), false);
            object.insert(QStringLiteral("error"), error);
            out() << QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Indented));
            out().flush();
        }
        return 1;
    }

    if (json) {
        QJsonObject object;
        object.insert(QStringLiteral("ok"), true);
        object.insert(QStringLiteral("format"), format);
        object.insert(QStringLiteral("path"), path);
        object.insert(QStringLiteral("accounts"), ledger.pendingCount() + ledger.paidCount());
        out() << QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Indented));
        out().flush();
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
        out() << QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Indented));
        out().flush();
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
