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
#include "gitsync.h"
#include "ledger.h"
#include "settings.h"
#include "theme.h"

class LedgerAppTests : public QObject {
    Q_OBJECT

private slots:
    void startsEmpty()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.filterMode(), QString("all"));
        QCOMPARE(ledger.sortMode(), QString("due"));
        QCOMPARE(ledger.pendingCount(), 0);
        QCOMPARE(ledger.toReceive(), 0.0);
        QVERIFY(QFile::exists(ledger.dataFile()));
        QCOMPARE(readJson(ledger.dataFile()).value("accounts").toArray().size(), 0);
    }

    void textSizeStepsAndPersists()
    {
        Settings settings;
        QCOMPARE(settings.textSize(), 100);
        QCOMPARE(settings.textSizes().size(), 5);
        QCOMPARE(settings.textScale(), 1.0);
        settings.increaseTextSize();
        QCOMPARE(settings.textSize(), 115);
        settings.setTextSize(500);
        QCOMPARE(settings.textSize(), 150);
        settings.increaseTextSize();
        QCOMPARE(settings.textSize(), 150);
        settings.decreaseTextSize();
        QCOMPARE(settings.textSize(), 130);
        settings.resetTextSize();
        QCOMPARE(settings.textSize(), 100);
        settings.setTextSize(85);
        QCOMPARE(settings.textSize(), 85);

        Settings reloaded;
        QCOMPARE(reloaded.textSize(), 85);
    }

    void migratesLegacyAccounts()
    {
        QTemporaryDir dir;
        write(dir.path() + "/data.json", R"({"accounts":[
            {"id":"1","name":"Old","type":"debt","amount":"500","amount_paid":0,
             "payments":[{"date":"2026-01-01","amount":100,"desc":"cash"}],
             "due_date":"2026-01-10","info":"note","status":"pending"}]})");

        Ledger ledger(dir.path());
        const QJsonObject account = readJson(ledger.dataFile()).value("accounts").toArray().at(0).toObject();
        QVERIFY(!account.contains("type"));
        QCOMPARE(account.value("payments").toArray().at(0).toObject().value("type").toString(),
                 QString("accept"));
        QCOMPARE(ledger.pendingCount(), 1);
        QCOMPARE(ledger.selectedId(), QString("1"));
    }

    void addsAndNormalisesAmount()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        const QString error = ledger.addAccount("Asha", "1,500.50", "2026-12-01", "line one\nline two");
        QCOMPARE(error, QString());
        QCOMPARE(ledger.pendingCount(), 1);
        QCOMPARE(ledger.toReceive(), 1500.50);
        QCOMPARE(ledger.selected().value("name").toString(), QString("Asha"));

        const QJsonObject account = readJson(ledger.dataFile()).value("accounts").toArray().at(0).toObject();
        QCOMPARE(account.value("amount").toString(), QString("1500.50"));
        QCOMPARE(account.value("status").toString(), QString("pending"));
        QCOMPARE(account.value("info").toString(), QString("line one\nline two"));

        const QVariantList payments = ledger.selected().value("payments").toList();
        QCOMPARE(payments.size(), 1);
        const QVariantMap first = payments.first().toMap();
        QCOMPARE(first.value("amount").toDouble(), 1500.50);
        QCOMPARE(first.value("type").toString(), QString("give"));
        QCOMPARE(first.value("desc").toString(), QString("line one\nline two"));
        QCOMPARE(first.value("initial").toBool(), true);
    }

    void rejectsBadInput()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QVERIFY(!ledger.addAccount("", "100", "", "").isEmpty());
        QVERIFY(!ledger.addAccount("Asha", "abc", "", "").isEmpty());
        QVERIFY(!ledger.addAccount("Asha", "0", "", "").isEmpty());
        QVERIFY(!ledger.addAccount("Asha", "100", "01-01-2026", "").isEmpty());
        QCOMPARE(ledger.pendingCount(), 0);

        QCOMPARE(ledger.addAccount("Asha", "100", "", ""), QString());
        const QString id = ledger.selectedId();
        QVERIFY(!ledger.updateAccount(id, "Asha", "100", "not-a-date", "").isEmpty());
        QVERIFY(!ledger.logPayment(id, "accept", "0", "2026-01-01", "").isEmpty());
        QVERIFY(!ledger.logPayment(id, "sideways", "10", "2026-01-01", "").isEmpty());
        QVERIFY(!ledger.logPayment(id, "accept", "10", "01/01/2026", "").isEmpty());
    }

    void paymentSettlesExactlyAtZero()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Asha", "1000", "2026-12-01", ""), QString());
        const QString id = ledger.selectedId();

        QCOMPARE(ledger.logPayment(id, "accept", "400", "2026-11-01", "UPI"), QString());
        QCOMPARE(ledger.account(id).value("remaining").toDouble(), 600.0);
        QCOMPARE(ledger.account(id).value("status").toString(), QString("pending"));
        QCOMPARE(ledger.pendingCount(), 1);
        QCOMPARE(ledger.paidCount(), 0);

        QCOMPARE(ledger.logPayment(id, "accept", "600", "2026-11-02", "cash"), QString());
        const QVariantMap account = ledger.account(id);
        QCOMPARE(account.value("remaining").toDouble(), 0.0);
        QCOMPARE(account.value("status").toString(), QString("paid"));
        QCOMPARE(account.value("payments").toList().size(), 3);
        QCOMPARE(ledger.pendingCount(), 0);
        QCOMPARE(ledger.paidCount(), 1);
        QCOMPARE(ledger.toReceive(), 0.0);
    }

    void givingMoneyReducesDebt()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Landlord", "-1000", "2026-12-01", ""), QString());
        const QString id = ledger.selectedId();
        QCOMPARE(ledger.logPayment(id, "give", "400", "2026-11-01", "bank"), QString());
        const QVariantMap account = ledger.account(id);
        QCOMPARE(account.value("amountPaid").toDouble(), -400.0);
        QCOMPARE(account.value("remaining").toDouble(), -600.0);
        QCOMPARE(ledger.toPay(), 600.0);
        QCOMPARE(ledger.toReceive(), 0.0);
        QCOMPARE(ledger.pendingCount(), 1);
    }

    void overpaymentDoesNotSettle()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Asha", "500", "", ""), QString());
        const QString id = ledger.selectedId();
        QCOMPARE(ledger.logPayment(id, "accept", "600", "2026-11-01", ""), QString());
        QCOMPARE(ledger.account(id).value("status").toString(), QString("pending"));
        QCOMPARE(ledger.account(id).value("remaining").toDouble(), -100.0);
    }

    void removesOnePaymentAndReopensTheRecord()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Asha", "100", "", ""), QString());
        const QString id = ledger.selectedId();
        QCOMPARE(ledger.logPayment(id, "accept", "40", "2026-11-01", "UPI"), QString());
        QCOMPARE(ledger.logPayment(id, "accept", "60", "2026-11-02", "cash"), QString());
        QCOMPARE(ledger.paidCount(), 1);

        // Removing the newer payment leaves the earlier one intact and puts
        // the account back among the pending records.
        QCOMPARE(ledger.removePayment(id, 2), QString());
        QVariantMap account = ledger.account(id);
        QCOMPARE(account.value("amountPaid").toDouble(), 40.0);
        QCOMPARE(account.value("remaining").toDouble(), 60.0);
        QCOMPARE(account.value("status").toString(), QString("pending"));
        QCOMPARE(account.value("payments").toList().size(), 2);
        QCOMPARE(ledger.pendingCount(), 1);
        QCOMPARE(ledger.paidCount(), 0);

        QVERIFY(!ledger.removePayment(id, 4).isEmpty());
        QCOMPARE(ledger.account(id).value("payments").toList().size(), 2);

        QCOMPARE(ledger.removePayment(id, 1), QString());
        account = ledger.account(id);
        QCOMPARE(account.value("amountPaid").toDouble(), 0.0);
        QCOMPARE(account.value("remaining").toDouble(), 100.0);
        QCOMPARE(account.value("payments").toList().size(), 1);

        // The opening payment from addAccount cannot be removed individually.
        QVERIFY(!ledger.removePayment(id, 0).isEmpty());
        QCOMPARE(ledger.account(id).value("payments").toList().size(), 1);

        QCOMPARE(ledger.deleteAccount(id), QString());
        QCOMPARE(ledger.pendingCount() + ledger.paidCount(), 0);
        QVERIFY(!ledger.hasSelection());
    }

    void removesAGivenPayment()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Landlord", "-1000", "", ""), QString());
        const QString id = ledger.selectedId();
        const QVariantMap first = ledger.account(id).value("payments").toList().first().toMap();
        QCOMPARE(first.value("type").toString(), QString("accept"));
        QCOMPARE(first.value("amount").toDouble(), 1000.0);
        QCOMPARE(first.value("initial").toBool(), true);

        QCOMPARE(ledger.logPayment(id, "give", "400", "2026-11-01", "bank"), QString());
        QCOMPARE(ledger.account(id).value("amountPaid").toDouble(), -400.0);

        QCOMPARE(ledger.removePayment(id, 1), QString());
        QCOMPARE(ledger.account(id).value("amountPaid").toDouble(), 0.0);
        QCOMPARE(ledger.account(id).value("remaining").toDouble(), -1000.0);
        QCOMPARE(ledger.toPay(), 1000.0);
    }

    void settledRecordsAskForAPaymentRemoval()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Asha", "100", "", ""), QString());
        const QString id = ledger.selectedId();
        QCOMPARE(ledger.logPayment(id, "accept", "100", "2026-11-01", ""), QString());
        QCOMPARE(ledger.paidCount(), 1);

        const QString error = ledger.logPayment(id, "accept", "10", "2026-11-02", "");
        QVERIFY(error.contains("Remove a payment"));
        QCOMPARE(ledger.paidCount(), 1);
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

        QCOMPARE(ledger.updateAccount(id, "Asha Rao", "250", "", "edited"), QString());
        QCOMPARE(ledger.account(id).value("name").toString(), QString("Asha Rao"));
        const QVariantMap updatedFirst = ledger.account(id).value("payments").toList().first().toMap();
        QCOMPARE(updatedFirst.value("amount").toDouble(), 250.0);
        QCOMPARE(updatedFirst.value("desc").toString(), QString("edited"));
        ledger.undo();
        QCOMPARE(ledger.account(id).value("name").toString(), QString("Asha"));
        ledger.undo();
        QCOMPARE(ledger.pendingCount(), 0);
    }

    void exportsTheTuiCsv()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Asha, the \"first\"", "1,000", "2026-12-01", "line one\nline two"),
                 QString());
        QCOMPARE(ledger.addAccount("Ravi", "-500", "", ""), QString());
        const QString path = dir.path() + "/out.csv";
        QCOMPARE(ledger.exportCsv(path), QString());

        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QString contents = QString::fromUtf8(file.readAll());
        const QStringList lines = contents.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        QCOMPARE(lines.first(),
                 QString("\"ID\",\"Name\",\"Total Amount\",\"Amount Paid\",\"Remaining\",\"Due Date\",\"Status\",\"Info\""));
        QVERIFY(contents.contains("\"Asha, the \"\"first\"\"\""));
        QVERIFY(contents.contains("\"1000\""));
        QVERIFY(contents.contains("\"line one\nline two\""));
        QVERIFY(lines.last().contains("\"Ravi\""));
        QVERIFY(lines.last().contains("-500"));
    }

    void exportsPaymentsCsvAndPdfStatement()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Asha", "1000", "2026-12-01", "rent"), QString());
        const QString ashaId = ledger.selectedId();
        QCOMPARE(ledger.logPayment(ashaId, "accept", "400", "2026-11-20", "part 1"), QString());
        QCOMPARE(ledger.logPayment(ashaId, "give", "100", "2026-11-22", "refund"), QString());

        const QString paymentsPath = dir.path() + "/payments.csv";
        QCOMPARE(ledger.exportPaymentsCsv(paymentsPath), QString());
        QFile csvFile(paymentsPath);
        QVERIFY(csvFile.open(QIODevice::ReadOnly));
        const QString csv = QString::fromUtf8(csvFile.readAll());
        const QStringList lines = csv.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        QCOMPARE(lines.size(), 4);
        QCOMPARE(lines.first(),
                 QString("\"Account ID\",\"Name\",\"Payment Date\",\"Type\",\"Amount\",\"Description\",\"Account Remaining\",\"Account Status\""));
        QVERIFY(lines.at(1).contains("\"Asha\""));
        QVERIFY(lines.at(1).contains("\"give\""));
        QVERIFY(lines.at(1).contains("1000"));
        QVERIFY(lines.at(1).contains("\"rent\""));
        QVERIFY(lines.at(2).contains("\"accept\""));
        QVERIFY(lines.at(2).contains("400"));
        QVERIFY(lines.at(2).contains("\"part 1\""));
        QVERIFY(lines.at(3).contains("\"give\""));
        QVERIFY(lines.at(3).contains("100"));
        QVERIFY(lines.at(3).contains("700"));

        const QString pdfPath = dir.path() + "/statement.pdf";
        QCOMPARE(ledger.exportPdf(pdfPath), QString());
        QFile pdfFile(pdfPath);
        QVERIFY(pdfFile.open(QIODevice::ReadOnly));
        const QByteArray pdfBytes = pdfFile.readAll();
        QVERIFY(pdfBytes.startsWith("%PDF-"));
        QVERIFY(pdfBytes.size() > 500);
    }

    void remindersCoverOverdueAndSoon()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        const QString today = QDate::currentDate().toString("yyyy-MM-dd");
        const QString yesterday = QDate::currentDate().addDays(-1).toString("yyyy-MM-dd");
        const QString soon = QDate::currentDate().addDays(3).toString("yyyy-MM-dd");
        const QString later = QDate::currentDate().addDays(20).toString("yyyy-MM-dd");

        QCOMPARE(ledger.addAccount("Yesterday", "100", yesterday, ""), QString());
        const QString overdueId = ledger.selectedId();
        QCOMPARE(ledger.addAccount("Soon", "200", soon, ""), QString());
        const QString soonId = ledger.selectedId();
        QCOMPARE(ledger.addAccount("Later", "300", later, ""), QString());
        QCOMPARE(ledger.addAccount("Settled", "50", yesterday, ""), QString());
        const QString settledId = ledger.selectedId();
        QCOMPARE(ledger.logPayment(settledId, "accept", "50", today, ""), QString());

        QCOMPARE(ledger.overdueCount(), 1);
        QCOMPARE(ledger.dueSoonCount(), 1);
        const QVariantList reminders = ledger.reminders();
        QCOMPARE(reminders.size(), 2);
        QCOMPARE(reminders.first().toMap().value("id").toString(), overdueId);
        QVERIFY(reminders.first().toMap().value("overdue").toBool());
        QCOMPARE(reminders.last().toMap().value("id").toString(), soonId);
    }

    void extractsPhoneAndDraftsMessage()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Asha", "1200", "2026-12-01",
                                   "Call +919876543210 after 6pm"),
                 QString());
        const QString id = ledger.selectedId();
        QCOMPARE(ledger.account(id).value("phone").toString(), QString("919876543210"));
        // Notes without a usable number leave the field empty, exactly like
        // the TUI's grep.
        QCOMPARE(ledger.addAccount("Ravi", "80", "", "owes me for chai"), QString());
        QCOMPARE(ledger.account(ledger.selectedId()).value("phone").toString(), QString());
        const QString message = ledger.whatsappMessage(id);
        QVERIFY(message.contains("Asha"));
        QVERIFY(message.contains("1,200") || message.contains("1200"));
        QVERIFY(message.contains("2026-12-01"));
    }

    void filtersSortsAndSearches()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Ravi", "100", "2026-12-03", "lunch"), QString());
        const QString ravi = ledger.selectedId();
        QCOMPARE(ledger.addAccount("Asha", "900", "2026-12-01", "rent"), QString());
        const QString asha = ledger.selectedId();
        QCOMPARE(ledger.addAccount("Meera", "500", "2026-12-02", "tickets"), QString());
        const QString meera = ledger.selectedId();
        QCOMPARE(ledger.addAccount("Landlord", "-400", "2026-12-04", "utilities"), QString());
        const QString landlord = ledger.selectedId();

        QCOMPARE(ledger.filterMode(), QString("all"));
        QCOMPARE(ledger.sortMode(), QString("due"));
        QCOMPARE(ledger.receiveCount(), 3);
        QCOMPARE(ledger.giveCount(), 1);
        QCOMPARE(ledger.pendingCount(), 4);
        QCOMPARE(ledger.accounts()->rowCount(), 4);
        QCOMPARE(ledger.accounts()->idAt(0), asha); // due date, closest first

        ledger.setSortMode("remaining");
        QCOMPARE(ledger.accounts()->idAt(0), asha);
        QCOMPARE(ledger.accounts()->idAt(2), ravi);
        QCOMPARE(ledger.accounts()->idAt(3), landlord);

        ledger.setSearch("tickets");
        QCOMPARE(ledger.accounts()->rowCount(), 1);
        QCOMPARE(ledger.accounts()->idAt(0), meera);

        ledger.setSearch("");
        QCOMPARE(ledger.logPayment(asha, "accept", "900", "2026-11-18", ""), QString());
        QCOMPARE(ledger.receiveCount(), 2);
        QCOMPARE(ledger.giveCount(), 1);
        QCOMPARE(ledger.accounts()->rowCount(), 4); // default "all" keeps settled records visible
        QCOMPARE(ledger.accounts()->idAt(0), meera); // remaining sort stays active after payment
        QCOMPARE(ledger.accounts()->idAt(2), asha);
        QCOMPARE(ledger.accounts()->idAt(3), landlord);

        ledger.setFilterMode("receive");
        QCOMPARE(ledger.accounts()->rowCount(), 2);
        QCOMPARE(ledger.accounts()->idAt(0), meera);
        QCOMPARE(ledger.accounts()->idAt(1), ravi);
        ledger.setFilterMode("give");
        QCOMPARE(ledger.accounts()->rowCount(), 1);
        QCOMPARE(ledger.accounts()->idAt(0), landlord);
        ledger.setFilterMode("pending");
        QCOMPARE(ledger.accounts()->rowCount(), 3);
        ledger.setFilterMode("paid");
        QCOMPARE(ledger.accounts()->rowCount(), 1);
        QCOMPARE(ledger.accounts()->idAt(0), asha);
        ledger.setFilterMode("all");
        QCOMPARE(ledger.accounts()->rowCount(), 4);

        ledger.setSortMode("name");
        QCOMPARE(ledger.accounts()->idAt(0), asha);
        QCOMPARE(ledger.accounts()->idAt(1), landlord);
        QCOMPARE(ledger.accounts()->idAt(2), meera);
        QCOMPARE(ledger.accounts()->idAt(3), ravi);

        // Selected sort order persists across restarts while filter defaults back to "all".
        Ledger reopened(dir.path());
        QCOMPARE(reopened.filterMode(), QString("all"));
        QCOMPARE(reopened.sortMode(), QString("name"));
        QCOMPARE(reopened.accounts()->idAt(0), asha);
        QCOMPARE(reopened.accounts()->idAt(1), landlord);
        QCOMPARE(reopened.accounts()->idAt(2), meera);
        QCOMPARE(reopened.accounts()->idAt(3), ravi);

        reopened.setSortMode("due");
    }

    void reloadsExternalChanges()
    {
        QTemporaryDir dir;
        Ledger ledger(dir.path());
        QCOMPARE(ledger.addAccount("Asha", "100", "", ""), QString());

        QJsonObject root = readJson(ledger.dataFile());
        QJsonArray accounts = root.value("accounts").toArray();
        QJsonObject account = accounts.at(0).toObject();
        account.insert("name", "Asha from the TUI");
        accounts.replace(0, account);
        root.insert("accounts", accounts);
        write(ledger.dataFile(), QJsonDocument(root).toJson(QJsonDocument::Indented));

        QTRY_COMPARE_WITH_TIMEOUT(ledger.account(ledger.selectedId()).value("name").toString(),
                                  QString("Asha from the TUI"), 3000);
    }

    void themeFallsBack()
    {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor(Qt::black));
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsAccentAndColors()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("theme");
        write(dir.path() + "/theme/colors.toml",
              "accent = \"#112233\"\nbackground = \"#101010\"\nforeground = \"#eeeeee\"\n"
              "green = \"#00ff00\"\n");

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor(Qt::white));
        QCOMPARE(theme.background(), QColor("#101010"));
        QCOMPARE(theme.foreground(), QColor("#eeeeee"));
        QCOMPARE(theme.green(), QColor("#00ff00"));
    }

    void themeFollowsHyprlandRounding()
    {
        QTemporaryDir dir;
        const QString response = dir.filePath("response.json"), command = dir.filePath("hyprctl");
        QVERIFY(write(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n"));
        QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner
                                                  | QFile::ExeOwner));
        QVERIFY(write(response, "{\"int\":0}"));

        Theme theme(dir.path(), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        QVERIFY(write(response, "{\"int\":6}"));
        QTRY_COMPARE_WITH_TIMEOUT(theme.radius(), 6, 3000);
    }

    void gitSyncPushesAndPulls()
    {
        QTemporaryDir remote;
        QVERIFY(runGit(remote.path(), {"init", "--bare"}));

        QTemporaryDir work;
        write(work.path() + "/data.json", "{\"accounts\": []}\n");
        QVERIFY(runGit(work.path(), {"init"}));
        configureUser(work.path());
        QVERIFY(runGit(work.path(), {"add", "data.json"}));
        QVERIFY(runGit(work.path(), {"commit", "-m", "Initial"}));

        GitSync sync(work.path());
        QSignalSpy finished(&sync, &GitSync::finished);
        sync.sync("Sync from the app", remote.path());
        QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 15000);
        QVERIFY(finished.first().at(0).toBool());

        const QString branch = gitOutput(work.path(), {"symbolic-ref", "--short", "HEAD"});
        const QString remoteFile = gitOutput(remote.path(), {"show", branch + ":data.json"});
        QVERIFY(remoteFile.contains("accounts"));
    }

    void gitSyncChangesRemoteUrl()
    {
        QTemporaryDir firstRemote;
        QTemporaryDir secondRemote;
        QVERIFY(runGit(firstRemote.path(), {"init", "--bare"}));
        QVERIFY(runGit(secondRemote.path(), {"init", "--bare"}));

        QTemporaryDir work;
        write(work.path() + "/data.json", "{\"accounts\": []}\n");
        QVERIFY(runGit(work.path(), {"init"}));
        configureUser(work.path());
        QVERIFY(runGit(work.path(), {"add", "data.json"}));
        QVERIFY(runGit(work.path(), {"commit", "-m", "Initial"}));

        GitSync sync(work.path());
        sync.addRemote(firstRemote.path());
        QVERIFY(sync.hasRemote());
        QCOMPARE(sync.remoteUrl(), firstRemote.path());

        sync.addRemote(secondRemote.path());
        QCOMPARE(sync.remoteUrl(), secondRemote.path());
        QCOMPARE(gitOutput(work.path(), {"remote", "get-url", "origin"}), secondRemote.path());

        QSignalSpy finished(&sync, &GitSync::finished);
        sync.sync("Sync to the new remote", {});
        QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 15000);
        QVERIFY(finished.first().at(0).toBool());

        const QString branch = gitOutput(work.path(), {"symbolic-ref", "--short", "HEAD"});
        QVERIFY(gitOutput(secondRemote.path(), {"show", branch + ":data.json"})
                    .contains("accounts"));
        QVERIFY(gitOutput(firstRemote.path(), {"branch", "--list"}).isEmpty());
    }

    void gitSyncRemovesRemote()
    {
        QTemporaryDir remote;
        QVERIFY(runGit(remote.path(), {"init", "--bare"}));

        QTemporaryDir work;
        write(work.path() + "/data.json", "{\"accounts\": []}\n");
        QVERIFY(runGit(work.path(), {"init"}));
        configureUser(work.path());
        QVERIFY(runGit(work.path(), {"add", "data.json"}));
        QVERIFY(runGit(work.path(), {"commit", "-m", "Initial"}));

        GitSync sync(work.path());
        sync.addRemote(remote.path());
        QVERIFY(sync.hasRemote());

        sync.removeRemote();
        QVERIFY(!sync.hasRemote());
        QCOMPARE(sync.remoteUrl(), QString());
        QVERIFY(gitOutput(work.path(), {"remote"}).isEmpty());

        // Without an origin, auto-sync stays idle and manual sync reports it.
        QSignalSpy finished(&sync, &GitSync::finished);
        sync.autoSync();
        QCOMPARE(finished.count(), 0);
        sync.sync("No remote", {});
        QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 15000);
        QVERIFY(!finished.first().at(0).toBool());
        QCOMPARE(finished.first().at(1).toString(), QString("No remote repository configured."));
    }

    void gitSyncUsesRemoteDataWithUnrelatedHistory()
    {
        QTemporaryDir remote;
        QTemporaryDir seed;
        QTemporaryDir work;
        QVERIFY(runGit(remote.path(), {"init", "--bare"}));
        QVERIFY(runGit(remote.path(), {"symbolic-ref", "HEAD", "refs/heads/main"}));

        QVERIFY(runGit(seed.path(), {"init", "-b", "main"}));
        configureUser(seed.path());
        write(seed.path() + "/data.json", "{\"accounts\": [{\"id\":\"remote\"}]}\n");
        QVERIFY(runGit(seed.path(), {"add", "data.json"}));
        QVERIFY(runGit(seed.path(), {"commit", "-m", "Old remote data"}));
        QVERIFY(runGit(seed.path(), {"push", remote.path(), "HEAD:main"}));

        QVERIFY(runGit(work.path(), {"init", "-b", "local"}));
        configureUser(work.path());
        write(work.path() + "/data.json", "{\"accounts\": [{\"id\":\"local\"}]}\n");
        QVERIFY(runGit(work.path(), {"add", "data.json"}));
        QVERIFY(runGit(work.path(), {"commit", "-m", "Local data"}));

        GitSync sync(work.path());
        sync.addRemote(remote.path());
        QSignalSpy reloaded(&sync, &GitSync::dataReloaded);
        sync.useRemoteData();

        QCOMPARE(reloaded.count(), 1);
        QCOMPARE(sync.branch(), QString("main"));
        QCOMPARE(readJson(work.path() + "/data.json").value("accounts").toArray().first()
                     .toObject().value("id"), QString("remote"));

        const QStringList backups = QDir(work.path()).entryList(
            QStringList() << "data.json.local-*", QDir::Files);
        QCOMPARE(backups.size(), 1);
        QCOMPARE(readJson(work.path() + "/" + backups.first()).value("accounts").toArray().first()
                     .toObject().value("id"), QString("local"));

        // The adopted branch is the one later syncs push to.
        write(work.path() + "/data.json", "{\"accounts\": [{\"id\":\"after\"}]}\n");
        QSignalSpy finished(&sync, &GitSync::finished);
        sync.sync("After adoption", {});
        QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 15000);
        QVERIFY(finished.first().at(0).toBool());
        QCOMPARE(gitOutput(work.path(), {"symbolic-ref", "--short", "HEAD"}), QString("main"));
        QVERIFY(gitOutput(remote.path(), {"show", "main:data.json"}).contains("after"));
    }

    void gitSyncResolvesConflicts()
    {
        QTemporaryDir remote;
        QVERIFY(runGit(remote.path(), {"init", "--bare"}));

        QTemporaryDir work;
        write(work.path() + "/data.json", "{\"accounts\": [{\"id\":\"1\",\"name\":\"First\"}]}\n");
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
        write(otherClone + "/data.json", "{\"accounts\": [{\"id\":\"1\",\"name\":\"Remote\"}]}\n");
        QVERIFY(runGit(otherClone, {"add", "data.json"}));
        QVERIFY(runGit(otherClone, {"commit", "-m", "Remote change"}));
        QVERIFY(runGit(otherClone, {"push", "origin", branch}));

        write(work.path() + "/data.json", "{\"accounts\": [{\"id\":\"1\",\"name\":\"Local\"}]}\n");

        GitSync sync(work.path());
        QSignalSpy finished(&sync, &GitSync::finished);
        sync.sync("Local change", {});
        QTRY_VERIFY_WITH_TIMEOUT(sync.conflict(), 15000);
        QVERIFY(finished.isEmpty());

        sync.resolveConflict(0);
        QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 15000);
        QVERIFY(finished.last().at(0).toBool());

        const QString remoteFile = gitOutput(remote.path(), {"show", branch + ":data.json"});
        QVERIFY(remoteFile.contains("Local"));
    }

    void qmlLoadsCleanly()
    {
        QTemporaryDir dir;
        QQuickStyle::setStyle(QStringLiteral("Material"));

        Theme theme(dir.path());
        Settings settings;
        Ledger ledger(dir.path());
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

        QQmlComponent moneyComponent(&engine, QUrl(QStringLiteral("qrc:/Money.qml")));
        QVERIFY2(moneyComponent.isReady(), qPrintable(moneyComponent.errorString()));
        std::unique_ptr<QObject> money(moneyComponent.createWithInitialProperties(
            {{QStringLiteral("amount"), 1500.5}}));
        QVERIFY(money);
        const QString formatted = money->property("text").toString();
        QVERIFY2(!formatted.contains(QStringLiteral("object"), Qt::CaseInsensitive), qPrintable(formatted));
        QVERIFY2(formatted.contains(QStringLiteral("500")), qPrintable(formatted));

        QQmlComponent dueComponent(&engine, QUrl(QStringLiteral("qrc:/DueLine.qml")));
        QVERIFY2(dueComponent.isReady(), qPrintable(dueComponent.errorString()));
        std::unique_ptr<QObject> dueOne(dueComponent.createWithInitialProperties(
            {{QStringLiteral("dueDate"), QStringLiteral("2026-12-11")},
             {QStringLiteral("days"), 1},
             {QStringLiteral("paid"), false}}));
        QVERIFY(dueOne);
        auto hasText = [](QObject *root, const QString &needle) {
            for (QObject *child : root->findChildren<QObject *>()) {
                const QVariant prop = child->property("text");
                if (prop.isValid() && prop.toString() == needle)
                    return true;
            }
            return false;
        };
        QVERIFY(hasText(dueOne.get(), QStringLiteral("Due 2026-12-11 · 1 day left")));

        std::unique_ptr<QObject> dueOverdue(dueComponent.createWithInitialProperties(
            {{QStringLiteral("dueDate"), QStringLiteral("2026-12-08")},
             {QStringLiteral("days"), -2},
             {QStringLiteral("paid"), false}}));
        QVERIFY(dueOverdue);
        QVERIFY(hasText(dueOverdue.get(), QStringLiteral("Due 2026-12-08 · 2 days overdue")));

        QCOMPARE(ledger.addAccount("Asha", "1000", "2026-12-20", ""), QString());
        QCOMPARE(ledger.addAccount("Landlord", "-500", "2026-12-22", ""), QString());
        QCoreApplication::processEvents();

        QQuickItem *detailPane = engine.rootObjects().first()->findChild<QQuickItem *>(
            QStringLiteral("detailPane"));
        QVERIFY(detailPane);
        QVERIFY(hasText(detailPane, QStringLiteral("INITIAL")));
        QVERIFY(hasText(detailPane, QStringLiteral("PAID")));

        auto findByText = [](QObject *root, const QString &needle) -> QQuickItem * {
            for (QObject *child : root->findChildren<QObject *>()) {
                const QVariant prop = child->property("text");
                if (prop.isValid() && prop.toString() == needle)
                    return qobject_cast<QQuickItem *>(child);
            }
            return nullptr;
        };
        QQuickItem *editLabel = findByText(detailPane, QStringLiteral("Edit"));
        QQuickItem *historyLabel = findByText(detailPane, QStringLiteral("HISTORY"));
        QVERIFY(editLabel && historyLabel);
        QVERIFY(editLabel->mapToItem(detailPane, QPointF(0, 0)).y()
                < historyLabel->mapToItem(detailPane, QPointF(0, 0)).y());

        ledger.select(ledger.accounts()->idAt(0)); // Asha (+1000)
        QCoreApplication::processEvents();
        QVERIFY(hasText(detailPane, QStringLiteral("RECEIVED")));
        QVERIFY(hasText(detailPane, QStringLiteral("1 payment")));

        QObject *accountDialog = engine.rootObjects().first()->findChild<QObject *>(
            QStringLiteral("accountDialog"));
        QVERIFY(accountDialog);
        QSignalSpy submittedSpy(accountDialog, SIGNAL(submitted(QString, QString, QString, QString)));

        QVERIFY(QMetaObject::invokeMethod(accountDialog, "openAdd"));
        QCOMPARE(accountDialog->property("direction").toString(), QString("receive"));
        QObject *amountField = accountDialog->findChild<QObject *>(QString());
        Q_UNUSED(amountField);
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

        accountDialog->setProperty("direction", QStringLiteral("receive"));
        QVERIFY(QMetaObject::invokeMethod(accountDialog, "trySubmit"));
        QCOMPARE(submittedSpy.count(), 2);
        QCOMPARE(submittedSpy.last().at(1).toString(), QString("750"));

        QVERIFY(QMetaObject::invokeMethod(accountDialog, "openEdit",
                                          Q_ARG(QVariant, QVariant::fromValue(ledger.selected()))));
        QCOMPARE(accountDialog->property("direction").toString(), QString("receive"));

        QQuickItem *remindersButton = engine.rootObjects().first()->findChild<QQuickItem *>(
            QStringLiteral("remindersButton"));
        QQuickItem *exportButton = engine.rootObjects().first()->findChild<QQuickItem *>(
            QStringLiteral("exportButton"));
        QQuickItem *syncButton = engine.rootObjects().first()->findChild<QQuickItem *>(
            QStringLiteral("syncButton"));
        QVERIFY(remindersButton && exportButton && syncButton);
        QVERIFY(remindersButton->mapToItem(nullptr, QPointF(0, 0)).x()
                < exportButton->mapToItem(nullptr, QPointF(0, 0)).x());
        QVERIFY(exportButton->mapToItem(nullptr, QPointF(0, 0)).x()
                < syncButton->mapToItem(nullptr, QPointF(0, 0)).x());

        QObject *paymentDialog = engine.rootObjects().first()->findChild<QObject *>(
            QStringLiteral("paymentDialog"));
        QVERIFY(paymentDialog);
        QVERIFY(QMetaObject::invokeMethod(paymentDialog, "openFor",
                                          Q_ARG(QVariant, QVariant::fromValue(ledger.selected()))));
        QCOMPARE(paymentDialog->property("payType").toString(), QString("accept"));
        QVERIFY(QMetaObject::invokeMethod(paymentDialog, "close"));

        QQuickItem *remindBtn = findByText(detailPane, QStringLiteral("Remind"));
        QVERIFY(remindBtn && remindBtn->isVisible());

        ledger.select(ledger.accounts()->idAt(1)); // Landlord (-500)
        QCoreApplication::processEvents();
        QVERIFY(!remindBtn->isVisible());
        QVERIFY(QMetaObject::invokeMethod(paymentDialog, "openFor",
                                          Q_ARG(QVariant, QVariant::fromValue(ledger.selected()))));
        QCOMPARE(paymentDialog->property("payType").toString(), QString("give"));
        QVERIFY(QMetaObject::invokeMethod(paymentDialog, "close"));

        QVERIFY(QMetaObject::invokeMethod(accountDialog, "openEdit",
                                          Q_ARG(QVariant, QVariant::fromValue(ledger.selected()))));
        QCOMPARE(accountDialog->property("direction").toString(), QString("give"));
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

// Keep the suite away from the user's real ledger-app.ini. QSettings remembers
// the config location after its first use, so this has to run before any
// Ledger or Settings object is constructed.
int main(int argc, char *argv[])
{
    QTemporaryDir config;
    qputenv("XDG_CONFIG_HOME", config.path().toUtf8());

    QGuiApplication app(argc, argv);
    LedgerAppTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "ledger-app_tests.moc"
