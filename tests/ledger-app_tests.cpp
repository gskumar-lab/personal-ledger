#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QSignalSpy>
#include <QStringList>
#include <QTemporaryDir>
#include <QtTest>

#include "account.h"
#include "accountsmodel.h"
#include "cli.h"
#include "gitsync.h"
#include "ledger.h"
#include "merge.h"
#include "settings.h"
#include "theme.h"

class LedgerAppTests : public QObject {
    Q_OBJECT

private slots:
    void startsEmptyWithSchemaV2()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.filterMode(), QString("all"));
        QCOMPARE(ledger.sortMode(), QString("due"));
        QCOMPARE(ledger.pendingCount(), 0);
        QCOMPARE(ledger.toReceive(), 0.0);
        QCOMPARE(ledger.netBalance(), 0.0);
        QVERIFY(QFile::exists(ledger.dataFile()));

        const QJsonObject root = readJson(ledger.dataFile());
        QCOMPARE(root.value("version").toInt(), 2);
        QCOMPARE(root.value("accounts").toArray().size(), 0);
    }

    void rejectsUnsupportedSchemaVersion()
    {
        QTemporaryDir dir;
        write(dir.path() + "/data.json", R"({"version":1,"accounts":[]})");
        Ledger ledger(dir.path());
        QVERIFY(ledger.dataError());
        QVERIFY(!ledger.addAccount("Asha", "100", "", "").isEmpty());
    }

    void settingsPersistTextSizeCurrencyAndReminders()
    {
        Settings settings;
        QCOMPARE(settings.textSize(), 100);
        QCOMPARE(settings.currency(), QString("₹"));
        QCOMPARE(settings.reminderDays(), 7);

        settings.increaseTextSize();
        QCOMPARE(settings.textSize(), 115);
        settings.setTextSize(500);
        QCOMPARE(settings.textSize(), 150);
        settings.decreaseTextSize();
        QCOMPARE(settings.textSize(), 130);
        settings.resetTextSize();
        QCOMPARE(settings.textSize(), 100);
        settings.setTextSize(85);
        settings.setCurrency("$");
        settings.setReminderDays(14);

        Settings reloaded;
        QCOMPARE(reloaded.textSize(), 85);
        QCOMPARE(reloaded.currency(), QString("$"));
        QCOMPARE(reloaded.reminderDays(), 14);

        // Reset defaults for subsequent tests.
        reloaded.resetTextSize();
        reloaded.setCurrency(QStringLiteral("₹"));
        reloaded.setReminderDays(7);
    }

    void addsNormalisesAmountPhoneAndTags()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        const QString error = ledger.addAccount("Asha", "1,500.50", "2026-12-01",
                                                "line one\nline two", "+91 98765-43210",
                                                "rent, family, Rent");
        QCOMPARE(error, QString());
        QCOMPARE(ledger.pendingCount(), 1);
        QCOMPARE(ledger.toReceive(), 1500.50);
        QCOMPARE(ledger.selected().value("name").toString(), QString("Asha"));
        QCOMPARE(ledger.selected().value("phone").toString(), QString("919876543210"));
        QCOMPARE(ledger.selected().value("tags").toStringList(), QStringList({"rent", "family"}));

        const QJsonObject account = readJson(ledger.dataFile()).value("accounts").toArray().at(0).toObject();
        QCOMPARE(account.value("phone").toString(), QString("919876543210"));
        QVERIFY(account.contains("created_at"));
        QVERIFY(account.contains("updated_at"));
        QCOMPARE(account.value("entries").toArray().size(), 1);
        const QJsonObject first = account.value("entries").toArray().first().toObject();
        QCOMPARE(first.value("amount").toDouble(), 1500.50);
        QCOMPARE(first.value("type").toString(), QString("gave"));
        QCOMPARE(first.value("desc").toString(), QString("line one\nline two"));
    }

    void rejectsBadInput()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QVERIFY(!ledger.addAccount("", "100", "", "").isEmpty());
        QVERIFY(!ledger.addAccount("Asha", "abc", "", "").isEmpty());
        QVERIFY(!ledger.addAccount("Asha", "0", "", "").isEmpty());
        QVERIFY(!ledger.addAccount("Asha", "100", "01-01-2026", "").isEmpty());
        QVERIFY(!ledger.addAccount("Asha", "100", "", "", "123").isEmpty());
        QCOMPARE(ledger.pendingCount(), 0);

        QCOMPARE(ledger.addAccount("Asha", "100", "", ""), QString());
        const QString id = ledger.selectedId();
        QVERIFY(!ledger.updateAccount(id, "Asha", "100", "not-a-date", "").isEmpty());
        QVERIFY(!ledger.logEntry(id, "got", "0", "2026-01-01", "").isEmpty());
        QVERIFY(!ledger.logEntry(id, "sideways", "10", "2026-01-01", "").isEmpty());
        QVERIFY(!ledger.logEntry(id, "got", "10", "01/01/2026", "").isEmpty());
    }

    void entriesSupportMultipleChargesSettlementAndRunningBalance()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Asha", "1000.10", "2026-12-01", ""), QString());
        const QString id = ledger.selectedId();

        // Backdated entry sorts chronologically and updates running balance on every row.
        QCOMPARE(ledger.logEntry(id, "gave", "200.20", "2026-11-01", "tickets"), QString());
        QCOMPARE(ledger.account(id).value("totalGave").toDouble(), 1200.30);
        QCOMPARE(ledger.account(id).value("remaining").toDouble(), 1200.30);

        QCOMPARE(ledger.logEntry(id, "got", "400.10", "2026-11-02", "UPI"), QString());
        QCOMPARE(ledger.account(id).value("totalGot").toDouble(), 400.10);
        QCOMPARE(ledger.account(id).value("remaining").toDouble(), 800.20);
        QCOMPARE(ledger.account(id).value("status").toString(), QString("pending"));

        QCOMPARE(ledger.logEntry(id, "got", "800.20", "2026-11-03", "cash"), QString());
        const QVariantMap account = ledger.account(id);
        QCOMPARE(account.value("remaining").toDouble(), 0.0);
        QCOMPARE(account.value("status").toString(), QString("paid"));
        const QVariantList entries = account.value("entries").toList();
        QCOMPARE(entries.size(), 4);
        QCOMPARE(entries.at(0).toMap().value("runningBalance").toDouble(), 200.20);
        QCOMPARE(entries.at(1).toMap().value("runningBalance").toDouble(), -199.90);
        QCOMPARE(entries.at(2).toMap().value("runningBalance").toDouble(), -1000.10);
        QCOMPARE(entries.at(3).toMap().value("runningBalance").toDouble(), 0.0);
        QCOMPARE(ledger.pendingCount(), 0);
        QCOMPARE(ledger.paidCount(), 1);
        QCOMPARE(ledger.toReceive(), 0.0);

        // Logging a new gave entry reopens the settled account.
        QCOMPARE(ledger.logEntry(id, "gave", "50", "2026-11-04", "coffee"), QString());
        QCOMPARE(ledger.account(id).value("status").toString(), QString("pending"));
        QCOMPARE(ledger.account(id).value("remaining").toDouble(), 50.0);
    }

    void givingMoneyAndOverpaymentFlipDirection()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Landlord", "-1000", "2026-12-01", ""), QString());
        const QString id = ledger.selectedId();
        QCOMPARE(ledger.logEntry(id, "gave", "400", "2026-11-01", "bank"), QString());
        QVariantMap account = ledger.account(id);
        QCOMPARE(account.value("remaining").toDouble(), -600.0);
        QCOMPARE(ledger.toPay(), 600.0);
        QCOMPARE(ledger.netBalance(), -600.0);

        // Overpaying flips direction to receivable.
        QCOMPARE(ledger.logEntry(id, "gave", "700", "2026-11-02", "extra"), QString());
        account = ledger.account(id);
        QCOMPARE(account.value("remaining").toDouble(), 100.0);
        QCOMPARE(ledger.toReceive(), 100.0);
        QCOMPARE(ledger.toPay(), 0.0);
    }

    void editsAndRemovesEntriesButProtectsLastEntry()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Asha", "100", "", ""), QString());
        const QString id = ledger.selectedId();
        QCOMPARE(ledger.logEntry(id, "got", "40", "2026-11-01", "UPI"), QString());
        QCOMPARE(ledger.logEntry(id, "got", "60", "2026-11-02", "cash"), QString());
        QCOMPARE(ledger.paidCount(), 1);

        // Chronological order: 2026-11-01 (40), 2026-11-02 (60), today (100).
        const QVariantList entries = ledger.account(id).value("entries").toList();
        const QString firstId = entries.at(0).toMap().value("id").toString();
        const QString secondId = entries.at(1).toMap().value("id").toString();
        const QString thirdId = entries.at(2).toMap().value("id").toString();

        // Edit the 2026-11-01 entry amount from 40 -> 30.
        QCOMPARE(ledger.updateEntry(id, firstId, "got", "30", "2026-11-01", "UPI edited"), QString());
        QCOMPARE(ledger.account(id).value("remaining").toDouble(), 10.0);
        QCOMPARE(ledger.account(id).value("status").toString(), QString("pending"));

        // Remove second entry (60).
        QCOMPARE(ledger.removeEntry(id, secondId), QString());
        QCOMPARE(ledger.account(id).value("remaining").toDouble(), 70.0);
        QCOMPARE(ledger.account(id).value("entries").toList().size(), 2);

        // Remove first entry (30).
        QCOMPARE(ledger.removeEntry(id, firstId), QString());
        QCOMPARE(ledger.account(id).value("remaining").toDouble(), 100.0);
        QCOMPARE(ledger.account(id).value("entries").toList().size(), 1);

        // Last remaining entry cannot be removed.
        QVERIFY(!ledger.removeEntry(id, thirdId).isEmpty());
        QCOMPARE(ledger.account(id).value("entries").toList().size(), 1);

        QCOMPARE(ledger.deleteAccount(id), QString());
        QCOMPARE(ledger.pendingCount() + ledger.paidCount(), 0);
        QVERIFY(!ledger.hasSelection());
    }

    void undoAndRedo()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Asha", "100", "", ""), QString());
        const QString id = ledger.selectedId();
        QVERIFY(ledger.canUndo());

        ledger.undo();
        QCOMPARE(ledger.pendingCount(), 0);
        QVERIFY(ledger.canRedo());

        ledger.redo();
        QCOMPARE(ledger.pendingCount(), 1);
        QCOMPARE(ledger.account(id).value("name").toString(), QString("Asha"));

        QCOMPARE(ledger.updateAccount(id, "Asha Rao", "250", "", "edited", "9876543210", "rent"), QString());
        QCOMPARE(ledger.account(id).value("name").toString(), QString("Asha Rao"));
        QCOMPARE(ledger.account(id).value("remaining").toDouble(), 250.0);
        QCOMPARE(ledger.account(id).value("tags").toStringList(), QStringList({"rent"}));

        ledger.undo();
        QCOMPARE(ledger.account(id).value("name").toString(), QString("Asha"));
        QCOMPARE(ledger.account(id).value("remaining").toDouble(), 100.0);
    }

    void exportsSummaryCsvPaymentsCsvAndPdf()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Asha, the \"first\"", "1000", "2026-12-01", "rent",
                                   "919876543210", "home"),
                 QString());
        const QString ashaId = ledger.selectedId();
        QCOMPARE(ledger.logEntry(ashaId, "got", "400", "2026-11-20", "part 1"), QString());
        QCOMPARE(ledger.addAccount("Ravi", "-500", "", ""), QString());

        const QString summaryPath = dir.path() + "/summary.csv";
        QCOMPARE(ledger.exportCsv(summaryPath), QString());
        QFile summaryFile(summaryPath);
        QVERIFY(summaryFile.open(QIODevice::ReadOnly));
        const QString summaryCsv = QString::fromUtf8(summaryFile.readAll());
        QVERIFY(summaryCsv.contains("\"Asha, the \"\"first\"\"\""));
        QVERIFY(summaryCsv.contains("\"919876543210\""));
        QVERIFY(summaryCsv.contains("600"));
        QVERIFY(summaryCsv.contains("-500"));

        const QString entriesPath = dir.path() + "/entries.csv";
        QCOMPARE(ledger.exportPaymentsCsv(entriesPath), QString());
        QFile entriesFile(entriesPath);
        QVERIFY(entriesFile.open(QIODevice::ReadOnly));
        const QStringList lines = QString::fromUtf8(entriesFile.readAll())
                                      .split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        QCOMPARE(lines.size(), 4);
        QVERIFY(lines.at(1).contains("\"got\""));
        QVERIFY(lines.at(2).contains("\"gave\""));

        const QString pdfPath = dir.path() + "/statement.pdf";
        QCOMPARE(ledger.exportPdf(pdfPath), QString());
        QFile pdfFile(pdfPath);
        QVERIFY(pdfFile.open(QIODevice::ReadOnly));
        const QByteArray pdfBytes = pdfFile.readAll();
        QVERIFY(pdfBytes.startsWith("%PDF-"));
        QVERIFY(pdfBytes.size() > 500);

        const QString singlePdfPath = dir.path() + "/asha_statement.pdf";
        QCOMPARE(ledger.exportAccountPdf(ashaId, singlePdfPath), QString());
        QFile singlePdfFile(singlePdfPath);
        QVERIFY(singlePdfFile.open(QIODevice::ReadOnly));
        const QByteArray singleBytes = singlePdfFile.readAll();
        QVERIFY(singleBytes.startsWith("%PDF-"));
        QVERIFY(singleBytes.size() > 500);
    }

    void remindersRespectConfiguredWindow()
    {
        QTemporaryDir dir;
        Settings settings;
        settings.setReminderDays(7);
        Ledger ledger(dir.path(), &settings);
        const QString today = QDate::currentDate().toString("yyyy-MM-dd");
        const QString yesterday = QDate::currentDate().addDays(-1).toString("yyyy-MM-dd");
        const QString soon = QDate::currentDate().addDays(3).toString("yyyy-MM-dd");
        const QString tenDays = QDate::currentDate().addDays(10).toString("yyyy-MM-dd");

        QCOMPARE(ledger.addAccount("Yesterday", "100", yesterday, ""), QString());
        const QString overdueId = ledger.selectedId();
        QCOMPARE(ledger.addAccount("Soon", "200", soon, ""), QString());
        const QString soonId = ledger.selectedId();
        QCOMPARE(ledger.addAccount("TenDays", "300", tenDays, ""), QString());
        QCOMPARE(ledger.addAccount("Settled", "50", yesterday, ""), QString());
        const QString settledId = ledger.selectedId();
        QCOMPARE(ledger.logEntry(settledId, "got", "50", today, ""), QString());

        QCOMPARE(ledger.overdueCount(), 1);
        QCOMPARE(ledger.dueSoonCount(), 1);
        QCOMPARE(ledger.reminders().size(), 2);
        QCOMPARE(ledger.reminders().first().toMap().value("id").toString(), overdueId);
        QCOMPARE(ledger.reminders().last().toMap().value("id").toString(), soonId);

        settings.setReminderDays(14);
        QCOMPARE(ledger.dueSoonCount(), 2);
        QCOMPARE(ledger.reminders().size(), 3);
        settings.setReminderDays(7);
    }

    void extractsPhoneAndHandlesEmptyDueDateInWhatsappMessage()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Asha", "1200", "2026-12-01", "rent", "+919876543210"), QString());
        const QString ashaId = ledger.selectedId();
        QCOMPARE(ledger.account(ashaId).value("phone").toString(), QString("919876543210"));
        const QString withDue = ledger.whatsappMessage(ashaId);
        QVERIFY(withDue.contains("Asha"));
        QVERIFY(withDue.contains("2026-12-01"));

        QCOMPARE(ledger.addAccount("Ravi", "80", "", "Call +919123456789"), QString());
        const QString raviId = ledger.selectedId();
        QCOMPARE(ledger.account(raviId).value("phone").toString(), QString("919123456789"));
        const QString withoutDue = ledger.whatsappMessage(raviId);
        QVERIFY(!withoutDue.contains("due on"));
        QVERIFY(!withoutDue.contains("()"));
    }

    void filtersTagsSortsAndSearches()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        const QDate today = QDate::currentDate();
        QCOMPARE(ledger.addAccount("Ravi", "100", today.addDays(3).toString("yyyy-MM-dd"), "lunch", "", "food"), QString());
        const QString ravi = ledger.selectedId();
        QCOMPARE(ledger.addAccount("Asha", "900", today.addDays(-1).toString("yyyy-MM-dd"), "rent", "", "home, monthly"), QString());
        const QString asha = ledger.selectedId();
        QCOMPARE(ledger.addAccount("Meera", "500", today.addDays(2).toString("yyyy-MM-dd"), "tickets", "", "travel"), QString());
        const QString meera = ledger.selectedId();
        QCOMPARE(ledger.addAccount("Landlord", "-400", today.addDays(4).toString("yyyy-MM-dd"), "utilities", "", "home"), QString());
        const QString landlord = ledger.selectedId();

        QCOMPARE(ledger.availableTags(), QStringList({"food", "home", "monthly", "travel"}));
        ledger.setTagFilter("travel");
        QCOMPARE(ledger.accounts()->rowCount(), 1);
        QCOMPARE(ledger.accounts()->idAt(0), meera);
        QCOMPARE(ledger.deleteAccount(meera), QString());
        // Deleting the last record with the active tag clears tagFilter and selects the next row.
        QCOMPARE(ledger.tagFilter(), QString());
        QCOMPARE(ledger.accounts()->rowCount(), 3);
        QVERIFY(ledger.hasSelection());
        ledger.undo();
        QCOMPARE(ledger.accounts()->rowCount(), 4);

        ledger.setTagFilter("home");
        QCOMPARE(ledger.accounts()->rowCount(), 2);
        ledger.setTagFilter("");

        ledger.setFilterMode("overdue");
        QCOMPARE(ledger.accounts()->rowCount(), 1);
        QCOMPARE(ledger.accounts()->idAt(0), asha);
        ledger.setFilterMode("all");

        ledger.setSortMode("remaining");
        QCOMPARE(ledger.accounts()->idAt(0), asha);
        QCOMPARE(ledger.accounts()->idAt(1), meera);
        QCOMPARE(ledger.accounts()->idAt(2), ravi);
        QCOMPARE(ledger.accounts()->idAt(3), landlord);

        ledger.setSearch("tickets");
        QCOMPARE(ledger.accounts()->rowCount(), 1);
        QCOMPARE(ledger.accounts()->idAt(0), meera);
        ledger.setSearch("");

        ledger.setSortMode("name");
        QCOMPARE(ledger.accounts()->idAt(0), asha);
        QCOMPARE(ledger.accounts()->idAt(1), landlord);
        QCOMPARE(ledger.accounts()->idAt(2), meera);
        QCOMPARE(ledger.accounts()->idAt(3), ravi);

        ledger.setSortMode("due");
    }

    void reloadsExternalChanges()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Asha", "100", "", ""), QString());

        QJsonObject root = readJson(ledger.dataFile());
        QJsonArray accounts = root.value("accounts").toArray();
        QJsonObject account = accounts.at(0).toObject();
        account.insert("name", "Asha external");
        accounts.replace(0, account);
        root.insert("accounts", accounts);
        write(ledger.dataFile(), QJsonDocument(root).toJson(QJsonDocument::Indented));

        QTRY_COMPARE_WITH_TIMEOUT(ledger.account(ledger.selectedId()).value("name").toString(),
                                  QString("Asha external"), 3000);
    }

    void themeDetectsDarkAndLightAndFollowsHyprlandRounding()
    {
        QTemporaryDir dir;
        Theme fallback(dir.path());
        QCOMPARE(fallback.accent(), QColor("#FFD60A"));
        QCOMPARE(fallback.accentForeground(), QColor(Qt::black));
        QVERIFY(fallback.isDark());

        QDir(dir.path()).mkpath("theme");
        write(dir.path() + "/theme/colors.toml",
              "accent = \"#112233\"\nbackground = \"#f5f5f7\"\nforeground = \"#1d1d1f\"\n");
        Theme lightTheme(dir.path());
        QCOMPARE(lightTheme.accent(), QColor("#112233"));
        QCOMPARE(lightTheme.accentForeground(), QColor(Qt::white));
        QVERIFY(!lightTheme.isDark());

        const QString response = dir.filePath("response.json"), command = dir.filePath("hyprctl");
        QVERIFY(write(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n"));
        QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        QVERIFY(write(response, "{\"int\":0}"));

        Theme rounded(dir.path(), nullptr, command);
        QCOMPARE(rounded.radius(), 0);
        QVERIFY(write(response, "{\"int\":6}"));
        QTRY_COMPARE_WITH_TIMEOUT(rounded.radius(), 6, 3000);
    }

    void threeWayMergeCombinesConcurrentEdits()
    {
        Account baseAcc;
        baseAcc.id = "acc-1";
        baseAcc.name = "Asha";
        baseAcc.createdAt = "2026-12-01T10:00:00Z";
        baseAcc.updatedAt = "2026-12-01T10:00:00Z";
        Entry e1{"e-1", "2026-12-01", "gave", 100000, "initial", "2026-12-01T10:00:00Z"};
        baseAcc.entries.append(e1);

        Account oursAcc = baseAcc;
        oursAcc.updatedAt = "2026-12-02T10:00:00Z";
        oursAcc.entries.append(Entry{"e-2", "2026-12-02", "got", 25000, "cash", "2026-12-02T10:00:00Z"});

        Account theirsAcc = baseAcc;
        theirsAcc.dueDate = "2026-12-15";
        theirsAcc.updatedAt = "2026-12-02T11:00:00Z";
        theirsAcc.entries.append(Entry{"e-3", "2026-12-02", "got", 15000, "UPI", "2026-12-02T11:00:00Z"});

        Account ravi;
        ravi.id = "acc-2";
        ravi.name = "Ravi";
        ravi.createdAt = "2026-12-02T11:00:00Z";
        ravi.updatedAt = "2026-12-02T11:00:00Z";
        ravi.entries.append(Entry{"e-4", "2026-12-02", "got", 50000, "dinner", "2026-12-02T11:00:00Z"});

        auto makeDoc = [](const QVector<Account> &accs) {
            QJsonArray arr;
            for (const auto &a : accs)
                arr.append(a.toJson());
            QJsonObject doc;
            doc.insert("version", 2);
            doc.insert("accounts", arr);
            return doc;
        };

        QJsonObject mergedDoc;
        QVERIFY(LedgerMerge::mergeDocuments(makeDoc({baseAcc}), makeDoc({oursAcc}),
                                            makeDoc({theirsAcc, ravi}), &mergedDoc));
        QVector<Account> merged;
        QVERIFY(LedgerMerge::parseAccounts(mergedDoc, &merged));
        QCOMPARE(merged.size(), 2);
        QCOMPARE(merged.at(0).dueDate, QString("2026-12-15"));
        QCOMPARE(merged.at(0).entries.size(), 3);
        QCOMPARE(merged.at(0).remainingMinor(), 60000); // 1000 - 250 - 150
        QCOMPARE(merged.at(1).name, QString("Ravi"));
    }

    void gitSyncAutoMergesConcurrentV2Changes()
    {
        QTemporaryDir remote;
        QVERIFY(runGit(remote.path(), {"init", "--bare"}));

        QTemporaryDir work;
        Account baseAcc;
        baseAcc.id = "acc-1";
        baseAcc.name = "Asha";
        baseAcc.createdAt = "2026-12-01T10:00:00Z";
        baseAcc.updatedAt = "2026-12-01T10:00:00Z";
        baseAcc.entries.append(Entry{"e-1", "2026-12-01", "gave", 50000, "loan", "2026-12-01T10:00:00Z"});

        QJsonObject baseDoc;
        baseDoc.insert("version", 2);
        baseDoc.insert("accounts", QJsonArray{baseAcc.toJson()});
        write(work.path() + "/data.json", QJsonDocument(baseDoc).toJson(QJsonDocument::Indented));

        QVERIFY(runGit(work.path(), {"init"}));
        configureUser(work.path());
        QVERIFY(runGit(work.path(), {"add", "data.json"}));
        QVERIFY(runGit(work.path(), {"commit", "-m", "Initial"}));
        const QString branch = gitOutput(work.path(), {"symbolic-ref", "--short", "HEAD"});
        QVERIFY(runGit(work.path(), {"remote", "add", "origin", remote.path()}));
        QVERIFY(runGit(work.path(), {"push", "-u", "origin", branch}));

        QTemporaryDir other;
        QVERIFY(runGit(other.path(), {"clone", remote.path(), "clone"}));
        const QString otherClone = other.path() + "/clone";
        configureUser(otherClone);
        Account remoteAcc = baseAcc;
        remoteAcc.entries.append(Entry{"e-remote", "2026-12-02", "got", 10000, "UPI", "2026-12-02T09:00:00Z"});
        QJsonObject remoteDoc;
        remoteDoc.insert("version", 2);
        remoteDoc.insert("accounts", QJsonArray{remoteAcc.toJson()});
        write(otherClone + "/data.json", QJsonDocument(remoteDoc).toJson(QJsonDocument::Indented));
        QVERIFY(runGit(otherClone, {"add", "data.json"}));
        QVERIFY(runGit(otherClone, {"commit", "-m", "Remote payment"}));
        QVERIFY(runGit(otherClone, {"push", "origin", branch}));

        Account localAcc = baseAcc;
        localAcc.entries.append(Entry{"e-local", "2026-12-02", "got", 15000, "cash", "2026-12-02T10:00:00Z"});
        QJsonObject localDoc;
        localDoc.insert("version", 2);
        localDoc.insert("accounts", QJsonArray{localAcc.toJson()});
        write(work.path() + "/data.json", QJsonDocument(localDoc).toJson(QJsonDocument::Indented));

        GitSync sync(work.path());
        QSignalSpy finished(&sync, &GitSync::finished);
        sync.sync("Local payment", {});
        QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 15000);
        QVERIFY(finished.last().at(0).toBool());
        QVERIFY(!sync.conflict());

        const QJsonObject merged = readJson(work.path() + "/data.json");
        QCOMPARE(merged.value("accounts").toArray().at(0).toObject()
                     .value("entries").toArray().size(), 3);
    }

    void gitSyncManualConflictFallbackForUnparseableData()
    {
        QTemporaryDir remote;
        QVERIFY(runGit(remote.path(), {"init", "--bare"}));

        QTemporaryDir work;
        write(work.path() + "/data.json", "{\"version\": 2, \"accounts\": [{\"id\":\"1\",\"name\":\"First\"}]}\n");
        QVERIFY(runGit(work.path(), {"init"}));
        configureUser(work.path());
        QVERIFY(runGit(work.path(), {"add", "data.json"}));
        QVERIFY(runGit(work.path(), {"commit", "-m", "Initial"}));
        const QString branch = gitOutput(work.path(), {"symbolic-ref", "--short", "HEAD"});
        QVERIFY(runGit(work.path(), {"remote", "add", "origin", remote.path()}));
        QVERIFY(runGit(work.path(), {"push", "-u", "origin", branch}));

        QTemporaryDir other;
        QVERIFY(runGit(other.path(), {"clone", remote.path(), "clone"}));
        const QString otherClone = other.path() + "/clone";
        configureUser(otherClone);
        write(otherClone + "/data.json", "{\"version\": 99, \"accounts\": []}\n");
        QVERIFY(runGit(otherClone, {"add", "data.json"}));
        QVERIFY(runGit(otherClone, {"commit", "-m", "Incompatible schema"}));
        QVERIFY(runGit(otherClone, {"push", "origin", branch}));

        write(work.path() + "/data.json", "{\"version\": 2, \"accounts\": [{\"id\":\"1\",\"name\":\"Local\"}]}\n");

        GitSync sync(work.path());
        QSignalSpy finished(&sync, &GitSync::finished);
        sync.sync("Local change", {});
        QTRY_VERIFY_WITH_TIMEOUT(sync.conflict(), 15000);
        QVERIFY(finished.isEmpty());

        sync.resolveConflict(0);
        QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 15000);
        QVERIFY(finished.last().at(0).toBool());
        QVERIFY(gitOutput(remote.path(), {"show", branch + ":data.json"}).contains("Local"));
    }

    void gitSyncUsesRemoteDataAsynchronously()
    {
        QTemporaryDir remote;
        QTemporaryDir seed;
        QTemporaryDir work;
        QVERIFY(runGit(remote.path(), {"init", "--bare"}));
        QVERIFY(runGit(remote.path(), {"symbolic-ref", "HEAD", "refs/heads/main"}));

        QVERIFY(runGit(seed.path(), {"init", "-b", "main"}));
        configureUser(seed.path());
        write(seed.path() + "/data.json", "{\"version\": 2, \"accounts\": [{\"id\":\"remote\",\"name\":\"R\"}]}\n");
        QVERIFY(runGit(seed.path(), {"add", "data.json"}));
        QVERIFY(runGit(seed.path(), {"commit", "-m", "Old remote data"}));
        QVERIFY(runGit(seed.path(), {"push", remote.path(), "HEAD:main"}));

        QVERIFY(runGit(work.path(), {"init", "-b", "local"}));
        configureUser(work.path());
        write(work.path() + "/data.json", "{\"version\": 2, \"accounts\": [{\"id\":\"local\",\"name\":\"L\"}]}\n");
        QVERIFY(runGit(work.path(), {"add", "data.json"}));
        QVERIFY(runGit(work.path(), {"commit", "-m", "Local data"}));

        GitSync sync(work.path());
        sync.addRemote(remote.path());
        QSignalSpy reloaded(&sync, &GitSync::dataReloaded);
        QSignalSpy finished(&sync, &GitSync::finished);
        sync.useRemoteData();

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 15000);
        QVERIFY(finished.first().at(0).toBool());
        QCOMPARE(reloaded.count(), 1);
        QCOMPARE(sync.branch(), QString("main"));
        QCOMPARE(readJson(work.path() + "/data.json").value("accounts").toArray().first()
                     .toObject().value("id"), QString("remote"));
    }

    void cliCommandsWorkEndToEnd()
    {
        QTemporaryDir dir;
        QCOMPARE(runCli({"ledger-app", "add", "--data-dir", dir.path(), "--name", "Asha",
                         "--amount", "500", "--due", "2026-12-20", "--tags", "rent"}),
                 0);

        Ledger checkLedger(dir.path());
        QCOMPARE(checkLedger.pendingCount(), 1);
        const QString id = checkLedger.selectedId();
        QCOMPARE(checkLedger.toReceive(), 500.0);

        QCOMPARE(runCli({"ledger-app", "pay", "--data-dir", dir.path(), "--id", id,
                         "--type", "got", "--amount", "200", "--desc", "UPI"}),
                 0);
        const QString contactPdf = dir.path() + "/asha.pdf";
        QCOMPARE(runCli({"ledger-app", "export", "--data-dir", dir.path(), "--account", id,
                         "--pdf", contactPdf, "--json"}),
                 0);
        QVERIFY(QFile::exists(contactPdf));
        QCOMPARE(runCli({"ledger-app", "list", "--data-dir", dir.path(), "--json"}), 0);
        QCOMPARE(runCli({"ledger-app", "daybook", "--data-dir", dir.path(), "--json"}), 0);
        QCOMPARE(runCli({"ledger-app", "check", "--data-dir", dir.path(), "--json"}), 0);
        QCOMPARE(runCli({"ledger-app", "reminders", "--data-dir", dir.path(), "--json"}), 0);

        Ledger reloaded(dir.path());
        QCOMPARE(reloaded.toReceive(), 300.0);
    }

    void daybookFiltersByTypeRangeTagAndSearch()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        const QDate today = QDate::currentDate();
        const QString todayStr = today.toString("yyyy-MM-dd");
        const QString oldStr = today.addDays(-40).toString("yyyy-MM-dd");

        QCOMPARE(ledger.addAccount("Asha", "1000", "", "rent", "", "home"), QString());
        const QString ashaId = ledger.selectedId();
        QCOMPARE(ledger.logEntry(ashaId, "got", "250", oldStr, "old cash"), QString());

        QCOMPARE(ledger.addAccount("Ravi", "-400", "", "lunch", "", "food"), QString());
        const QString raviId = ledger.selectedId();
        QCOMPARE(ledger.logEntry(raviId, "gave", "100", todayStr, "UPI"), QString());

        const QVariantMap all = ledger.daybook();
        QCOMPARE(all.value("count").toInt(), 4);
        QCOMPARE(all.value("totalGave").toDouble(), 1100.0);
        QCOMPARE(all.value("totalGot").toDouble(), 650.0);
        QCOMPARE(all.value("net").toDouble(), 450.0);
        // Newest date appears first.
        QCOMPARE(all.value("entries").toList().last().toMap().value("date").toString(), oldStr);

        const QVariantMap onlyGave = ledger.daybook("gave");
        QCOMPARE(onlyGave.value("count").toInt(), 2);
        QCOMPARE(onlyGave.value("totalGave").toDouble(), 1100.0);
        QCOMPARE(onlyGave.value("totalGot").toDouble(), 0.0);

        const QVariantMap onlyToday = ledger.daybook("all", "today");
        QCOMPARE(onlyToday.value("count").toInt(), 3);

        const QVariantMap onlyHome = ledger.daybook("all", "all", "home");
        QCOMPARE(onlyHome.value("count").toInt(), 2);

        const QVariantMap searched = ledger.daybook("all", "all", "", "old cash");
        QCOMPARE(searched.value("count").toInt(), 1);
    }

    void qmlLoadsCleanly()
    {
        QTemporaryDir dir;
        QQuickStyle::setStyle(QStringLiteral("Material"));

        Theme theme(dir.path());
        Settings settings;
        Ledger ledger(dir.path(), &settings);
        GitSync sync(ledger.dataDirectory());

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("theme"), &theme);
        engine.rootContext()->setContextProperty(QStringLiteral("settings"), &settings);
        engine.rootContext()->setContextProperty(QStringLiteral("ledger"), &ledger);
        engine.rootContext()->setContextProperty(QStringLiteral("sync"), &sync);
        engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
        QVERIFY2(!engine.rootObjects().isEmpty(), "Main.qml failed to load");
        QObject *win = engine.rootObjects().first();
        QVERIFY(win->property("width").toInt() <= win->property("maxInitialWidth").toInt());
        QVERIFY(win->property("height").toInt() <= win->property("maxInitialHeight").toInt());

        QCOMPARE(ledger.addAccount("Asha", "1000", "2026-12-20", "rent", "919876543210", "home"),
                 QString());
        QCOMPARE(ledger.addAccount("Landlord", "-500", "2026-12-22", ""), QString());
        QCoreApplication::processEvents();

        auto hasText = [](QObject *root, const QString &needle) {
            QSet<const QObject *> visited;
            std::function<bool(QObject *)> walk = [&](QObject *obj) -> bool {
                if (!obj || visited.contains(obj))
                    return false;
                visited.insert(obj);
                const QVariant prop = obj->property("text");
                if (prop.isValid() && prop.toString() == needle)
                    return true;
                if (auto *item = qobject_cast<QQuickItem *>(obj)) {
                    for (QQuickItem *child : item->childItems()) {
                        if (walk(child))
                            return true;
                    }
                }
                for (QObject *child : obj->children()) {
                    if (walk(child))
                        return true;
                }
                return false;
            };
            return walk(root);
        };

        QQuickItem *detailPane = win->findChild<QQuickItem *>(QStringLiteral("detailPane"));
        QVERIFY(detailPane);
        QVERIFY(hasText(detailPane, QStringLiteral("TOTAL YOU GAVE")));
        QVERIFY(hasText(detailPane, QStringLiteral("TOTAL YOU GOT")));

        // Verify 50-50 split width on desktop window size.
        QQuickItem *listPane = win->findChild<QQuickItem *>(QStringLiteral("listPane"));
        QVERIFY(listPane && listPane != detailPane);
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(listPane->width() - detailPane->width()) <= 2.0, 2000);

        // Switch to Daybook view and back.
        QQuickItem *daybookView = win->findChild<QQuickItem *>(QStringLiteral("daybookView"));
        QVERIFY(daybookView);
        QVERIFY(!daybookView->isVisible());
        QVERIFY(QMetaObject::invokeMethod(win, "setViewMode", Q_ARG(QVariant, QStringLiteral("daybook"))));
        QCoreApplication::processEvents();
        QVERIFY(daybookView->isVisible());
        QVERIFY(hasText(daybookView, QStringLiteral("All activity")));
        QVERIFY(QMetaObject::invokeMethod(win, "setViewMode", Q_ARG(QVariant, QStringLiteral("contacts"))));
        QCoreApplication::processEvents();
        QVERIFY(!daybookView->isVisible());

        ledger.select(ledger.accounts()->idAt(0)); // Asha (+1000)
        QTRY_VERIFY_WITH_TIMEOUT(hasText(detailPane, QStringLiteral("YOU GAVE")), 3000);
        QVERIFY(hasText(detailPane, QStringLiteral("1 entry")));

        QObject *accountDialog = win->findChild<QObject *>(QStringLiteral("accountDialog"));
        QVERIFY(accountDialog);
        QSignalSpy submittedSpy(accountDialog,
                                SIGNAL(submitted(QString, QString, QString, QString, QString, QString)));

        QVERIFY(QMetaObject::invokeMethod(accountDialog, "openAdd"));
        QCOMPARE(accountDialog->property("direction").toString(), QString("receive"));
        for (QObject *child : accountDialog->findChildren<QObject *>()) {
            if (child->property("placeholderText").toString() == QStringLiteral("500")) {
                child->setProperty("text", QStringLiteral("750"));
                break;
            }
        }
        accountDialog->setProperty("direction", QStringLiteral("give"));
        QVERIFY(QMetaObject::invokeMethod(accountDialog, "trySubmit"));
        QCOMPARE(submittedSpy.count(), 1);
        QCOMPARE(submittedSpy.last().at(1).toString(), QString("-750"));

        QObject *paymentDialog = win->findChild<QObject *>(QStringLiteral("paymentDialog"));
        QVERIFY(paymentDialog);
        QSignalSpy paySubmittedSpy(paymentDialog,
                                   SIGNAL(submitted(QString, QString, QString, QString, QString, QString, QString)));
        QVERIFY(QMetaObject::invokeMethod(paymentDialog, "openFor",
                                          Q_ARG(QVariant, QVariant::fromValue(ledger.selected())),
                                          Q_ARG(QVariant, QVariant())));
        QCOMPARE(paymentDialog->property("payType").toString(), QString("got"));

        // Negative numbers in PaymentDialog are rejected with a clear message before submit.
        for (QObject *child : paymentDialog->findChildren<QObject *>()) {
            if (child->property("placeholderText").toString() == QStringLiteral("500")) {
                child->setProperty("text", QStringLiteral("-100"));
                break;
            }
        }
        QVERIFY(QMetaObject::invokeMethod(paymentDialog, "trySubmit"));
        QCOMPARE(paySubmittedSpy.count(), 0);
        QVERIFY(!paymentDialog->property("errorText").toString().isEmpty());

        QVERIFY(QMetaObject::invokeMethod(paymentDialog, "openFor",
                                          Q_ARG(QVariant, QVariant::fromValue(ledger.selected())),
                                          Q_ARG(QVariant, QStringLiteral("gave"))));
        QCOMPARE(paymentDialog->property("payType").toString(), QString("gave"));
        QVERIFY(QMetaObject::invokeMethod(paymentDialog, "close"));

        for (const char *name : {"exportDialog", "syncDialog", "settingsDialog"}) {
            QObject *dlg = win->findChild<QObject *>(QLatin1String(name));
            QVERIFY2(dlg, name);
            QVERIFY(QMetaObject::invokeMethod(dlg, "openDialog"));
            QVERIFY(QMetaObject::invokeMethod(dlg, "close"));
        }
        QObject *whatsappDialog = win->findChild<QObject *>(QStringLiteral("whatsappDialog"));
        QVERIFY(whatsappDialog);
        QVERIFY(QMetaObject::invokeMethod(whatsappDialog, "openFor",
                                          Q_ARG(QVariant, QVariant::fromValue(ledger.selected()))));
        QVERIFY(QMetaObject::invokeMethod(whatsappDialog, "close"));
        QObject *remindersDialog = win->findChild<QObject *>(QStringLiteral("remindersDialog"));
        QVERIFY(remindersDialog);
        QVERIFY(QMetaObject::invokeMethod(remindersDialog, "open"));
        QVERIFY(QMetaObject::invokeMethod(remindersDialog, "close"));
    }

private:
    static QJsonObject readJson(const QString &path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            return {};
        return QJsonDocument::fromJson(file.readAll()).object();
    }

    static bool write(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return false;
        return file.write(contents) == contents.size();
    }

    static void configureUser(const QString &repo)
    {
        runGit(repo, {"config", "user.email", "tests@example.com"});
        runGit(repo, {"config", "user.name", "Ledger Tests"});
    }

    static bool runGit(const QString &directory, const QStringList &arguments)
    {
        QProcess process;
        process.setWorkingDirectory(directory);
        process.setProcessChannelMode(QProcess::MergedChannels);
        process.start("git", arguments);
        if (!process.waitForFinished(15000))
            return false;
        return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    }

    static QString gitOutput(const QString &directory, const QStringList &arguments)
    {
        QProcess process;
        process.setWorkingDirectory(directory);
        process.start("git", arguments);
        if (!process.waitForFinished(15000))
            return {};
        return QString::fromUtf8(process.readAllStandardOutput()).trimmed();
    }
};

int main(int argc, char *argv[])
{
    QTemporaryDir config;
    qputenv("XDG_CONFIG_HOME", config.path().toUtf8());
    qputenv("XDG_DATA_HOME", config.path().toUtf8());

    QGuiApplication app(argc, argv);
    LedgerAppTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "ledger-app_tests.moc"
