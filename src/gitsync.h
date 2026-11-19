#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

// Commits the data file and syncs it with origin, the same sequence the TUI
// runs: commit before pull, resolve data.json conflicts by choosing a side,
// then push. Network commands run asynchronously so the window keeps drawing
// and the sync dialog can show progress.
class GitSync : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool syncing READ syncing NOTIFY stateChanged)
    Q_PROPERTY(bool hasRemote READ hasRemote NOTIFY stateChanged)
    Q_PROPERTY(QString remoteUrl READ remoteUrl NOTIFY stateChanged)
    Q_PROPERTY(QString branch READ branch NOTIFY stateChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY stateChanged)
    Q_PROPERTY(QString logText READ logText NOTIFY stateChanged)
    Q_PROPERTY(bool conflict READ conflict NOTIFY stateChanged)

public:
    explicit GitSync(const QString &repository = {}, QObject *parent = nullptr);

    bool syncing() const { return m_syncing; }
    bool hasRemote() const { return !m_remoteUrl.isEmpty(); }
    QString remoteUrl() const { return m_remoteUrl; }
    QString branch() const { return m_branch; }
    QString statusText() const { return m_statusText; }
    QString logText() const { return m_log; }
    bool conflict() const { return m_conflict; }

    Q_INVOKABLE void sync(const QString &commitMessage = {}, const QString &remoteUrl = {});
    Q_INVOKABLE void autoSync();
    Q_INVOKABLE void resolveConflict(int choice);
    Q_INVOKABLE void refresh();
    // Sets the origin URL, adding it when missing or updating it when present.
    Q_INVOKABLE void addRemote(const QString &url);
    // Drops origin so the repository stays local and auto-sync stays idle.
    Q_INVOKABLE void removeRemote();
    // Replaces the local ledger and history with the remote branch, keeping a
    // backup of data.json. Used when the two histories are unrelated.
    Q_INVOKABLE void useRemoteData();

signals:
    void stateChanged();
    void conflictDetected();
    void finished(bool ok, const QString &message);
    // The file changed under us (conflict resolution checked out a side).
    void dataReloaded();

private:
    struct Result {
        bool ok = false;
        QString output;
    };

    Result run(const QStringList &arguments, int timeout = 15000) const;
    void exec(const QStringList &arguments, std::function<void(bool, const QString &)> done);
    bool prepareRepository(QString *error);
    void begin(bool automatic, const QString &commitMessage, const QString &remoteUrl);
    void continueAfterCommit();
    void pull();
    void push();
    void finish(bool ok, const QString &message);
    void append(const QString &line);
    void setStatus(const QString &text);
    void setConflict(bool conflict);
    void notify(const QString &title, const QString &body, bool critical = false) const;
    QString autoMessage() const;

    QString m_repository;
    bool m_syncing = false;
    bool m_conflict = false;
    bool m_automatic = false;
    bool m_autoPending = false;
    QString m_remoteUrl;
    QString m_branch = QStringLiteral("main");
    QString m_statusText;
    QString m_log;
    QString m_commitMessage;
    QString m_pendingRemote;
};
