#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include "accountsmodel.h"

class FilePicker;
class Settings;

// Owns the ledger data file (~/.local/share/ledger-app/data.json by default),
// enforces integer minor-unit money rules, maintains undo/redo snapshots, and
// exposes reactive properties to QML and the CLI.
class Ledger : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString dataDirectory READ dataDirectory CONSTANT)
    Q_PROPERTY(QString dataFile READ dataFile CONSTANT)
    Q_PROPERTY(QString currency READ currency WRITE setCurrency NOTIFY currencyChanged)
    Q_PROPERTY(int reminderDays READ reminderDays WRITE setReminderDays NOTIFY totalsChanged)
    Q_PROPERTY(AccountsModel *accounts READ accounts CONSTANT)
    Q_PROPERTY(QString filterMode READ filterMode WRITE setFilterMode NOTIFY filterChanged)
    Q_PROPERTY(QString tagFilter READ tagFilter WRITE setTagFilter NOTIFY tagFilterChanged)
    Q_PROPERTY(QString sortMode READ sortMode WRITE setSortMode NOTIFY sortChanged)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY searchChanged)
    Q_PROPERTY(QStringList availableTags READ availableTags NOTIFY totalsChanged)
    Q_PROPERTY(QString selectedId READ selectedId NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap selected READ selected NOTIFY selectionChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectionChanged)
    Q_PROPERTY(double toReceive READ toReceive NOTIFY totalsChanged)
    Q_PROPERTY(double toPay READ toPay NOTIFY totalsChanged)
    Q_PROPERTY(double netBalance READ netBalance NOTIFY totalsChanged)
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
    explicit Ledger(const QString &dataDirectory = {}, Settings *settings = nullptr,
                    QObject *parent = nullptr);

    QString dataDirectory() const { return m_directory; }
    QString dataFile() const { return m_file; }
    QString currency() const { return m_currency; }
    void setCurrency(const QString &symbol);
    int reminderDays() const { return m_reminderDays; }
    void setReminderDays(int days);

    AccountsModel *accounts() { return m_model; }
    const QVector<Account> &allAccounts() const { return m_accounts; }

    QString filterMode() const { return m_model->filter(); }
    void setFilterMode(const QString &mode);
    QString tagFilter() const { return m_model->tagFilter(); }
    void setTagFilter(const QString &tag);
    QString sortMode() const { return m_model->sortMode(); }
    void setSortMode(const QString &mode);
    QString search() const { return m_model->search(); }
    void setSearch(const QString &text);
    QStringList availableTags() const { return m_availableTags; }

    QString selectedId() const { return m_selectedId; }
    QVariantMap selected() const;
    bool hasSelection() const { return !m_selectedId.isEmpty(); }

    double toReceive() const { return minorToDouble(m_toReceiveMinor); }
    double toPay() const { return minorToDouble(m_toPayMinor); }
    double netBalance() const { return minorToDouble(m_toReceiveMinor - m_toPayMinor); }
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

    Q_INVOKABLE QString addAccount(const QString &name, const QString &amount,
                                   const QString &dueDate, const QString &info,
                                   const QString &phone = {}, const QString &tagsText = {});
    Q_INVOKABLE QString updateAccount(const QString &id, const QString &name, const QString &amount,
                                      const QString &dueDate, const QString &info,
                                      const QString &phone = {}, const QString &tagsText = {});
    Q_INVOKABLE QString deleteAccount(const QString &id);

    Q_INVOKABLE QString logEntry(const QString &id, const QString &type, const QString &amount,
                                 const QString &date, const QString &desc);
    Q_INVOKABLE QString updateEntry(const QString &id, const QString &entryId, const QString &type,
                                    const QString &amount, const QString &date, const QString &desc);
    Q_INVOKABLE QString removeEntry(const QString &id, const QString &entryId);

    Q_INVOKABLE void select(const QString &id);
    Q_INVOKABLE void selectRelative(int delta);
    Q_INVOKABLE QVariantMap account(const QString &id) const;
    Q_INVOKABLE QVariantMap daybook(const QString &typeFilter = QStringLiteral("all"),
                                    const QString &rangeFilter = QStringLiteral("all"),
                                    const QString &tagFilter = {},
                                    const QString &search = {}) const;

    Q_INVOKABLE void reload();
    Q_INVOKABLE QString exportCsv(const QString &path) const;
    Q_INVOKABLE QString exportPaymentsCsv(const QString &path) const;
    Q_INVOKABLE QString exportPdf(const QString &path) const;
    Q_INVOKABLE QString exportAccountPdf(const QString &id, const QString &path) const;
    Q_INVOKABLE QString defaultExportPath(const QString &format = QStringLiteral("csv"),
                                          const QString &accountId = {}) const;
    Q_INVOKABLE void chooseExportPath(const QString &format = QStringLiteral("csv"),
                                      const QString &accountId = {});
    Q_INVOKABLE QString whatsappMessage(const QString &id) const;
    Q_INVOKABLE QString openWhatsapp(const QString &id, const QString &phone,
                                     const QString &customMessage = {});
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void setNotice(const QString &text, const QString &kind = QStringLiteral("info"));

signals:
    void currencyChanged();
    void totalsChanged();
    void selectionChanged();
    void filterChanged();
    void tagFilterChanged();
    void sortChanged();
    void searchChanged();
    void noticeChanged();
    void historyChanged();
    void autoSyncChanged();
    void dataErrorChanged();
    void exportPathChosen(const QString &path);
    void dataEdited();

private:
    template <typename Mutator>
    QString applyMutation(const QString &successNotice, Mutator &&mutator);

    void load();
    void refresh();
    void armWatcher();
    void recomputeTotals();
    void ensureSelection();
    bool writeDocument(QString *error = nullptr);
    int indexOf(const QString &id) const;
    int entryIndexOf(const Account &account, const QString &entryId) const;
    void initializeRepository();
    void setDataError(const QString &message);

    QString m_directory;
    QString m_file;
    Settings *m_settings = nullptr;
    QString m_currency = QStringLiteral("₹");
    int m_reminderDays = 7;

    QVector<Account> m_accounts;
    QByteArray m_lastWritten;
    AccountsModel *m_model = nullptr;

    QString m_selectedId;
    qint64 m_toReceiveMinor = 0;
    qint64 m_toPayMinor = 0;
    int m_pendingCount = 0;
    int m_receiveCount = 0;
    int m_giveCount = 0;
    int m_paidCount = 0;
    int m_overdueCount = 0;
    int m_dueSoonCount = 0;
    QStringList m_availableTags;

    QString m_notice;
    QString m_noticeKind = QStringLiteral("info");
    bool m_autoSync = true;
    bool m_dataError = false;
    QString m_dataErrorMessage;

    QVector<QVector<Account>> m_undo;
    QVector<QVector<Account>> m_redo;

    QFileSystemWatcher m_watcher;
    QTimer m_watchDebounce;
    bool m_saving = false;
    FilePicker *m_picker = nullptr;
};
