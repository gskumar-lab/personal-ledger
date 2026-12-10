#pragma once

#include <QFileSystemWatcher>
#include <QJsonArray>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include "accountsmodel.h"

class FilePicker;

// Reads and writes ~/.fintui/data.json, the file the TUI already owns, and
// exposes it to QML. All money rules live here: a payment in one direction
// raises amount_paid, the other lowers it, and a balance that reaches zero
// settles the account exactly like the shell script did.
class Ledger : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString dataDirectory READ dataDirectory CONSTANT)
    Q_PROPERTY(QString dataFile READ dataFile CONSTANT)
    Q_PROPERTY(QString currency READ currency CONSTANT)
    Q_PROPERTY(AccountsModel *accounts READ accounts CONSTANT)
    Q_PROPERTY(QString filterMode READ filterMode WRITE setFilterMode NOTIFY filterChanged)
    Q_PROPERTY(QString sortMode READ sortMode WRITE setSortMode NOTIFY sortChanged)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY searchChanged)
    Q_PROPERTY(QString selectedId READ selectedId NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap selected READ selected NOTIFY selectionChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectionChanged)
    Q_PROPERTY(double toReceive READ toReceive NOTIFY totalsChanged)
    Q_PROPERTY(double toPay READ toPay NOTIFY totalsChanged)
    Q_PROPERTY(int pendingCount READ pendingCount NOTIFY totalsChanged)
    Q_PROPERTY(int receiveCount READ receiveCount NOTIFY totalsChanged)
    Q_PROPERTY(int giveCount READ giveCount NOTIFY totalsChanged)
    Q_PROPERTY(int paidCount READ paidCount NOTIFY totalsChanged)
    Q_PROPERTY(int overdueCount READ overdueCount NOTIFY totalsChanged)
    Q_PROPERTY(int dueSoonCount READ dueSoonCount NOTIFY totalsChanged)
    Q_PROPERTY(QVariantList reminders READ reminders NOTIFY totalsChanged)
    Q_PROPERTY(QString notice READ notice NOTIFY noticeChanged)
    Q_PROPERTY(QString noticeKind READ noticeKind NOTIFY noticeChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    Q_PROPERTY(bool autoSync READ autoSync WRITE setAutoSync NOTIFY autoSyncChanged)
    Q_PROPERTY(bool dataError READ dataError NOTIFY dataErrorChanged)

public:
    explicit Ledger(const QString &dataDirectory = {}, QObject *parent = nullptr);

    QString dataDirectory() const { return m_directory; }
    QString dataFile() const { return m_file; }
    QString currency() const { return QStringLiteral("₹"); }
    AccountsModel *accounts() { return m_model; }

    QString filterMode() const { return m_model->filter(); }
    void setFilterMode(const QString &mode);
    QString sortMode() const { return m_model->sortMode(); }
    void setSortMode(const QString &mode);
    QString search() const { return m_model->search(); }
    void setSearch(const QString &text);

    QString selectedId() const { return m_selectedId; }
    QVariantMap selected() const;
    bool hasSelection() const { return !m_selectedId.isEmpty(); }

    double toReceive() const { return m_toReceive; }
    double toPay() const { return m_toPay; }
    int pendingCount() const { return m_pendingCount; }
    int receiveCount() const { return m_receiveCount; }
    int giveCount() const { return m_giveCount; }
    int paidCount() const { return m_paidCount; }
    int overdueCount() const { return m_overdueCount; }
    int dueSoonCount() const { return m_dueSoonCount; }
    QVariantList reminders() const;

    QString notice() const { return m_notice; }
    QString noticeKind() const { return m_noticeKind; }
    bool canUndo() const { return !m_undo.isEmpty(); }
    bool canRedo() const { return !m_redo.isEmpty(); }
    bool autoSync() const { return m_autoSync; }
    void setAutoSync(bool enabled);
    bool dataError() const { return m_dataError; }

    void setFilePicker(FilePicker *picker) { m_picker = picker; }

    Q_INVOKABLE QString addAccount(const QString &name, const QString &amount, const QString &dueDate,
                                   const QString &info);
    Q_INVOKABLE QString updateAccount(const QString &id, const QString &name, const QString &amount,
                                      const QString &dueDate, const QString &info);
    Q_INVOKABLE QString deleteAccount(const QString &id);
    Q_INVOKABLE QString logPayment(const QString &id, const QString &type, const QString &amount,
                                   const QString &date, const QString &desc);
    Q_INVOKABLE QString removePayment(const QString &id, int paymentIndex);

    Q_INVOKABLE void select(const QString &id);
    Q_INVOKABLE void selectRelative(int delta);
    Q_INVOKABLE QVariantMap account(const QString &id) const;

    Q_INVOKABLE void reload();
    Q_INVOKABLE QString exportCsv(const QString &path) const;
    Q_INVOKABLE QString exportPaymentsCsv(const QString &path) const;
    Q_INVOKABLE QString exportPdf(const QString &path) const;
    Q_INVOKABLE QString defaultExportPath(const QString &format = QStringLiteral("csv")) const;
    Q_INVOKABLE void chooseExportPath(const QString &format = QStringLiteral("csv"));
    Q_INVOKABLE QString whatsappMessage(const QString &id) const;
    Q_INVOKABLE QString openWhatsapp(const QString &id, const QString &phone);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void setNotice(const QString &text, const QString &kind = QStringLiteral("info"));

signals:
    void totalsChanged();
    void selectionChanged();
    void filterChanged();
    void sortChanged();
    void searchChanged();
    void noticeChanged();
    void historyChanged();
    void autoSyncChanged();
    void dataErrorChanged();
    void exportPathChosen(const QString &path);
    // A real change, so the git layer may commit and push it.
    void dataEdited();

private:
    void load();
    void refresh();
    QString removePayment(const QString &id, int paymentIndex, const QString &doneMessage);
    void armWatcher();
    void recomputeTotals();
    void ensureSelection();
    void migrate(QJsonArray &accounts, bool *changed) const;
    bool writeDocument(QString *error = nullptr);
    void pushUndo();
    void applySnapshot(const QJsonArray &snapshot);
    int indexOf(const QString &id) const;
    void initializeRepository();
    void setDataError(const QString &message);

    QString m_directory;
    QString m_file;
    QJsonArray m_accounts;
    QByteArray m_lastWritten;
    AccountsModel *m_model = nullptr;

    QString m_selectedId;
    double m_toReceive = 0;
    double m_toPay = 0;
    int m_pendingCount = 0;
    int m_receiveCount = 0;
    int m_giveCount = 0;
    int m_paidCount = 0;
    int m_overdueCount = 0;
    int m_dueSoonCount = 0;

    QString m_notice;
    QString m_noticeKind = QStringLiteral("info");
    bool m_autoSync = true;
    bool m_dataError = false;
    QString m_dataErrorMessage;

    QVector<QJsonArray> m_undo;
    QVector<QJsonArray> m_redo;

    QFileSystemWatcher m_watcher;
    QTimer m_watchDebounce;
    bool m_saving = false;
    FilePicker *m_picker = nullptr;
};
