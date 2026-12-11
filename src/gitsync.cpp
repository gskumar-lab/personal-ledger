#include "gitsync.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSaveFile>
#include <QStandardPaths>
#include <QVariantMap>

#include <memory>

#include "merge.h"

namespace {

QProcessEnvironment gitEnvironment()
{
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("GIT_TERMINAL_PROMPT"), QStringLiteral("0"));
    environment.insert(QStringLiteral("GIT_MERGE_AUTOEDIT"), QStringLiteral("no"));
    environment.insert(QStringLiteral("GIT_EDITOR"), QStringLiteral("true"));
    return environment;
}

} // namespace

GitSync::GitSync(const QString &repository, QObject *parent)
    : QObject(parent), m_repository(repository)
{
    refresh();
}

GitSync::Result GitSync::run(const QStringList &arguments, int timeout) const
{
    Result result;
    QProcess process;
    process.setWorkingDirectory(m_repository);
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.setProcessEnvironment(gitEnvironment());
    process.start(QStringLiteral("git"), arguments);
    if (!process.waitForFinished(timeout)) {
        process.kill();
        process.waitForFinished(1000);
        result.output = tr("Git did not answer in time.");
        return result;
    }
    result.ok = process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    result.output = QString::fromUtf8(process.readAll()).trimmed();
    return result;
}

void GitSync::exec(const QStringList &arguments, std::function<void(bool, const QString &)> done)
{
    auto *process = new QProcess(this);
    process->setWorkingDirectory(m_repository);
    process->setProcessChannelMode(QProcess::MergedChannels);
    process->setProcessEnvironment(gitEnvironment());
    auto handled = std::make_shared<bool>(false);
    auto complete = [process, done, handled](bool ok, const QString &output) {
        if (*handled)
            return;
        *handled = true;
        process->deleteLater();
        done(ok, output);
    };
    connect(process, &QProcess::errorOccurred, this, [complete](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            complete(false, tr("Could not start Git."));
    });
    connect(process, &QProcess::finished, this,
            [process, complete](int code, QProcess::ExitStatus status) {
                const QString output = QString::fromUtf8(process->readAll()).trimmed();
                complete(status == QProcess::NormalExit && code == 0, output);
            });
    process->start(QStringLiteral("git"), arguments);
}

void GitSync::refresh()
{
    const Result remoteResult = run({QStringLiteral("remote"), QStringLiteral("get-url"),
                                     QStringLiteral("origin")}, 3000);
    const QString remote = remoteResult.ok ? remoteResult.output : QString();

    Result branchResult = run({QStringLiteral("rev-parse"), QStringLiteral("--abbrev-ref"),
                               QStringLiteral("HEAD")}, 3000);
    if (!branchResult.ok || branchResult.output.isEmpty()
        || branchResult.output == QLatin1String("HEAD")) {
        branchResult = run({QStringLiteral("symbolic-ref"), QStringLiteral("--short"),
                            QStringLiteral("HEAD")}, 3000);
    }
    QString branch = branchResult.ok ? branchResult.output : QString();
    if (branch.isEmpty())
        branch = QStringLiteral("main");

    const bool changed = remote != m_remoteUrl || branch != m_branch;
    m_remoteUrl = remote;
    m_branch = branch;
    if (changed)
        emit stateChanged();
}

bool GitSync::prepareRepository(QString *error)
{
    if (m_repository.isEmpty() || !QFileInfo(m_repository).isDir()) {
        *error = tr("The data folder does not exist.");
        return false;
    }
    if (QStandardPaths::findExecutable(QStringLiteral("git")).isEmpty()) {
        *error = tr("Git is not installed.");
        return false;
    }

    const Result inside = run({QStringLiteral("rev-parse"), QStringLiteral("--is-inside-work-tree")});
    if (!inside.ok || inside.output.trimmed() != QLatin1String("true")) {
        const Result init = run({QStringLiteral("init")});
        if (!init.ok) {
            *error = tr("Could not initialize Git: %1").arg(init.output);
            return false;
        }
    }

    if (!run({QStringLiteral("rev-parse"), QStringLiteral("--verify"), QStringLiteral("HEAD")}).ok) {
        run({QStringLiteral("add"), QStringLiteral("data.json")});
        const Result commit = run({QStringLiteral("commit"), QStringLiteral("-m"),
                                   QStringLiteral("Initial commit")});
        if (!commit.ok) {
            *error = tr("Could not create the first commit. Set git user.name and user.email.");
            return false;
        }
    }
    return true;
}

void GitSync::sync(const QString &commitMessage, const QString &remoteUrl)
{
    if (m_syncing) {
        emit finished(false, tr("A sync is already running."));
        return;
    }
    begin(false, commitMessage, remoteUrl);
}

void GitSync::autoSync()
{
    refresh();
    if (!hasRemote())
        return;
    if (m_syncing) {
        m_autoPending = true;
        return;
    }
    begin(true, autoMessage(), {});
}

void GitSync::begin(bool automatic, const QString &commitMessage, const QString &remoteUrl)
{
    m_syncing = true;
    m_conflict = false;
    m_syncError = false;
    m_automatic = automatic;
    m_commitMessage = commitMessage;
    m_pendingRemote = remoteUrl.trimmed();
    m_log.clear();
    append(tr("Starting sync…"));
    setStatus(tr("Preparing repository…"));
    emit stateChanged();

    QString error;
    if (!prepareRepository(&error)) {
        finish(false, error);
        return;
    }
    refresh();

    if (!m_pendingRemote.isEmpty() && m_pendingRemote != m_remoteUrl) {
        append(tr("Using remote %1").arg(m_pendingRemote));
        const Result add = run({QStringLiteral("remote"), QStringLiteral("add"),
                                QStringLiteral("origin"), m_pendingRemote});
        if (!add.ok) {
            run({QStringLiteral("remote"), QStringLiteral("set-url"), QStringLiteral("origin"),
                 m_pendingRemote});
        }
        refresh();
    }

    if (m_remoteUrl.isEmpty()) {
        finish(false, tr("No remote repository configured."));
        return;
    }

    setStatus(tr("Committing local changes…"));
    exec({QStringLiteral("status"), QStringLiteral("--porcelain"), QStringLiteral("data.json")},
         [this](bool ok, const QString &output) {
             if (!ok) {
                 finish(false, tr("Could not read the repository status."));
                 return;
             }
             if (output.trimmed().isEmpty()) {
                 append(tr("No local changes to commit."));
                 continueAfterCommit();
                 return;
             }
             exec({QStringLiteral("add"), QStringLiteral("data.json")},
                  [this](bool added, const QString &addOutput) {
                      if (!added) {
                          finish(false, tr("Could not stage data.json: %1").arg(addOutput));
                          return;
                      }
                      const QString message = m_commitMessage.trimmed().isEmpty()
                                                  ? autoMessage()
                                                  : m_commitMessage.trimmed();
                      exec({QStringLiteral("commit"), QStringLiteral("-m"), message},
                           [this](bool committed, const QString &commitOutput) {
                               if (!committed) {
                                   finish(false, tr("Could not commit: %1").arg(commitOutput));
                                   return;
                               }
                               append(tr("Committed local changes."));
                               continueAfterCommit();
                           });
                  });
         });
}

void GitSync::continueAfterCommit()
{
    pull();
}

bool GitSync::tryAutoMergeConflict(QString *errorMessage)
{
    auto readStage = [this](const QString &spec, QJsonObject *objOut) -> bool {
        const Result res = run({QStringLiteral("show"), spec}, 5000);
        if (!res.ok)
            return false;
        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(res.output.toUtf8(), &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject())
            return false;
        *objOut = doc.object();
        return true;
    };

    QJsonObject baseDoc, oursDoc, theirsDoc;
    if (!readStage(QStringLiteral(":1:data.json"), &baseDoc)
        || !readStage(QStringLiteral(":2:data.json"), &oursDoc)
        || !readStage(QStringLiteral(":3:data.json"), &theirsDoc)) {
        if (errorMessage)
            *errorMessage = tr("Could not read all merge stages for smart merge.");
        return false;
    }

    QJsonObject mergedDoc;
    if (!LedgerMerge::mergeDocuments(baseDoc, oursDoc, theirsDoc, &mergedDoc)) {
        if (errorMessage)
            *errorMessage = tr("Schema mismatch during smart merge.");
        return false;
    }

    QByteArray bytes = QJsonDocument(mergedDoc).toJson(QJsonDocument::Indented);
    if (!bytes.endsWith('\n'))
        bytes.append('\n');

    QSaveFile file(QDir(m_repository).filePath(QStringLiteral("data.json")));
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        if (errorMessage)
            *errorMessage = tr("Could not write merged data.json.");
        return false;
    }

    const Result staged = run({QStringLiteral("add"), QStringLiteral("data.json")});
    if (!staged.ok) {
        if (errorMessage)
            *errorMessage = staged.output;
        return false;
    }
    const Result committed = run({QStringLiteral("commit"), QStringLiteral("-m"),
                                  tr("Auto-merged remote and local ledger changes")});
    if (!committed.ok) {
        if (errorMessage)
            *errorMessage = committed.output;
        return false;
    }
    return true;
}

void GitSync::pull()
{
    setStatus(tr("Pulling from %1…").arg(m_branch));
    exec({QStringLiteral("-c"), QStringLiteral("pull.rebase=false"),
          QStringLiteral("-c"), QStringLiteral("pull.ff=true"),
          QStringLiteral("-c"), QStringLiteral("core.editor=true"), QStringLiteral("pull"),
          QStringLiteral("origin"), m_branch, QStringLiteral("--no-rebase"),
          QStringLiteral("--no-edit")},
         [this](bool ok, const QString &output) {
             if (ok) {
                 if (!output.isEmpty())
                     append(output);
                 if (!output.contains(QStringLiteral("Already up to date"), Qt::CaseInsensitive))
                     emit dataReloaded();
                 push();
                 return;
             }

             const Result conflicts = run({QStringLiteral("ls-files"), QStringLiteral("-u")});
             if (conflicts.output.contains(QStringLiteral("data.json"))) {
                 QString mergeNote;
                 if (tryAutoMergeConflict(&mergeNote)) {
                     append(tr("Smart 3-way merge resolved concurrent edits in data.json."));
                     emit dataReloaded();
                     refresh();
                     push();
                     return;
                 }

                 if (!mergeNote.isEmpty())
                     append(mergeNote);
                 setConflict(true);
                 m_syncError = true;
                 setStatus(tr("Merge conflict in data.json. Choose which side to keep."));
                 append(tr("A merge conflict needs a decision."));
                 m_syncing = false;
                 emit stateChanged();
                 emit conflictDetected();
                 if (m_automatic)
                     notify(tr("Ledger"), tr("Merge conflict detected. Open Sync to resolve."),
                            true);
                 return;
             }

             append(tr("Pull failed; trying to push anyway."));
             if (!output.isEmpty())
                 append(output);
             push();
         });
}

void GitSync::push()
{
    setStatus(tr("Pushing to %1…").arg(m_branch));
    exec({QStringLiteral("push"), QStringLiteral("-u"), QStringLiteral("origin"), m_branch},
         [this](bool ok, const QString &output) {
             if (ok) {
                 if (!output.isEmpty())
                     append(output);
                 finish(true, tr("Sync complete."));
             } else {
                 if (!output.isEmpty())
                     append(output);
                 finish(false, tr("Push failed. Check your network or credentials."));
             }
         });
}

void GitSync::resolveConflict(int choice)
{
    if (!m_conflict) {
        emit finished(false, tr("There is no conflict to resolve."));
        return;
    }

    setConflict(false);
    m_syncing = true;
    emit stateChanged();

    if (choice == 2) {
        Result abort = run({QStringLiteral("merge"), QStringLiteral("--abort")});
        if (!abort.ok) {
            const Result rebaseAbort = run({QStringLiteral("rebase"), QStringLiteral("--abort")});
            if (rebaseAbort.ok)
                abort = rebaseAbort;
        }
        if (!abort.ok)
            append(abort.output);
        finish(false, tr("Sync aborted. Data is safe but out of sync."));
        return;
    }

    const QString side = choice == 1 ? QStringLiteral("--theirs") : QStringLiteral("--ours");
    const QString message = choice == 1 ? tr("Conflict resolved: kept remote data")
                                        : tr("Conflict resolved: kept local data");
    setStatus(tr("Resolving conflict…"));
    exec({QStringLiteral("checkout"), side, QStringLiteral("data.json")},
         [this, message](bool ok, const QString &output) {
             if (!ok) {
                 finish(false, tr("Could not take the chosen side: %1").arg(output));
                 return;
             }
             exec({QStringLiteral("add"), QStringLiteral("data.json")},
                  [this, message](bool added, const QString &addOutput) {
                      if (!added) {
                          finish(false, tr("Could not stage the resolved file: %1").arg(addOutput));
                          return;
                      }
                      exec({QStringLiteral("commit"), QStringLiteral("-m"), message},
                           [this](bool committed, const QString &commitOutput) {
                               if (!committed) {
                                   finish(false,
                                          tr("Could not commit the resolution: %1")
                                              .arg(commitOutput));
                                   return;
                               }
                               emit dataReloaded();
                               refresh();
                               push();
                           });
                  });
         });
}

void GitSync::finish(bool ok, const QString &message)
{
    m_syncing = false;
    m_conflict = false;
    m_syncError = !ok;
    setStatus(message);
    append(message);
    emit finished(ok, message);
    emit stateChanged();

    if (m_automatic)
        notify(tr("Ledger"), ok ? tr("Cloud sync complete.") : message, !ok);

    if (m_autoPending && !m_conflict) {
        m_autoPending = false;
        autoSync();
    }
}

void GitSync::append(const QString &line)
{
    if (line.isEmpty())
        return;
    if (!m_log.isEmpty())
        m_log.append(QLatin1Char('\n'));
    m_log.append(line);
    emit stateChanged();
}

void GitSync::setStatus(const QString &text)
{
    m_statusText = text;
    emit stateChanged();
}

void GitSync::setConflict(bool conflict)
{
    if (m_conflict == conflict)
        return;
    m_conflict = conflict;
    emit stateChanged();
}

void GitSync::addRemote(const QString &url)
{
    const QString trimmed = url.trimmed();
    if (trimmed.isEmpty()) {
        setStatus(tr("Enter a remote URL first."));
        return;
    }
    const bool exists = !m_remoteUrl.isEmpty();
    QStringList arguments{QStringLiteral("remote"),
                          exists ? QStringLiteral("set-url") : QStringLiteral("add"),
                          QStringLiteral("origin"), trimmed};
    Result result = run(arguments);
    if (!result.ok) {
        arguments[1] = exists ? QStringLiteral("add") : QStringLiteral("set-url");
        result = run(arguments);
    }
    if (result.ok) {
        refresh();
        setStatus(tr("Remote set to %1.").arg(m_remoteUrl));
        append(tr("Remote set to %1.").arg(m_remoteUrl));
    } else {
        setStatus(tr("Could not set the remote: %1").arg(result.output));
    }
}

void GitSync::removeRemote()
{
    if (!hasRemote()) {
        setStatus(tr("No remote repository configured."));
        return;
    }
    if (m_syncing) {
        setStatus(tr("Wait for the current sync to finish."));
        return;
    }
    if (m_conflict) {
        setStatus(tr("Resolve the conflict before removing the remote."));
        return;
    }

    const Result result = run({QStringLiteral("remote"), QStringLiteral("remove"),
                               QStringLiteral("origin")});
    if (!result.ok) {
        setStatus(tr("Could not remove the remote: %1").arg(result.output));
        return;
    }
    refresh();
    const QString message = tr("Remote removed. Auto sync is paused.");
    setStatus(message);
    append(message);
}

void GitSync::useRemoteData()
{
    if (!hasRemote()) {
        setStatus(tr("No remote repository configured."));
        return;
    }
    if (m_syncing) {
        setStatus(tr("Wait for the current sync to finish."));
        return;
    }
    if (m_conflict) {
        setStatus(tr("Resolve the conflict before adopting remote data."));
        return;
    }

    const QString dataFile = m_repository + QStringLiteral("/data.json");
    const QString backup = m_repository + QStringLiteral("/data.json.local-")
                           + QDateTime::currentDateTime()
                                 .toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"));
    if (QFileInfo::exists(dataFile) && !QFile::copy(dataFile, backup)) {
        setStatus(tr("Could not back up the local data file."));
        return;
    }

    m_syncing = true;
    m_syncError = false;
    setStatus(tr("Checking remote branch…"));
    append(tr("Fetching remote data…"));
    emit stateChanged();

    exec({QStringLiteral("ls-remote"), QStringLiteral("--symref"),
          QStringLiteral("origin"), QStringLiteral("HEAD")},
         [this](bool headOk, const QString &headOutput) {
             QString branch = m_branch;
             if (headOk) {
                 const QString prefix = QStringLiteral("ref: refs/heads/");
                 for (const QString &line : headOutput.split(QLatin1Char('\n'))) {
                     if (!line.startsWith(prefix) || !line.contains(QStringLiteral("\tHEAD")))
                         continue;
                     const QString candidate =
                         line.mid(prefix.size(), line.indexOf(QLatin1Char('\t')) - prefix.size());
                     if (!candidate.isEmpty())
                         branch = candidate;
                     break;
                 }
             }

             setStatus(tr("Fetching %1…").arg(branch));
             exec({QStringLiteral("fetch"), QStringLiteral("origin"), branch},
                  [this, branch](bool fetchOk, const QString &fetchOutput) {
                      if (!fetchOk) {
                          m_syncing = false;
                          m_syncError = true;
                          const QString msg = tr("Could not fetch %1: %2").arg(branch, fetchOutput);
                          setStatus(msg);
                          append(msg);
                          emit finished(false, msg);
                          emit stateChanged();
                          return;
                      }
                      if (!run({QStringLiteral("cat-file"), QStringLiteral("-e"),
                                QStringLiteral("FETCH_HEAD:data.json")}).ok) {
                          m_syncing = false;
                          m_syncError = true;
                          const QString msg = tr("The remote branch has no data.json.");
                          setStatus(msg);
                          append(msg);
                          emit finished(false, msg);
                          emit stateChanged();
                          return;
                      }

                      run({QStringLiteral("reset"), QStringLiteral("--hard")});
                      const Result adopt = run({QStringLiteral("checkout"), QStringLiteral("-B"),
                                                branch, QStringLiteral("FETCH_HEAD")});
                      if (!adopt.ok) {
                          m_syncing = false;
                          m_syncError = true;
                          const QString msg =
                              tr("Could not adopt the remote branch: %1").arg(adopt.output);
                          setStatus(msg);
                          append(msg);
                          emit finished(false, msg);
                          emit stateChanged();
                          return;
                      }
                      if (m_branch != branch)
                          run({QStringLiteral("branch"), QStringLiteral("-D"), m_branch});

                      m_syncing = false;
                      m_syncError = false;
                      emit dataReloaded();
                      refresh();
                      const QString message =
                          tr("Remote data adopted from %1. A local backup was kept.").arg(branch);
                      setStatus(message);
                      append(message);
                      emit finished(true, message);
                      emit stateChanged();
                  });
         });
}

QString GitSync::autoMessage() const
{
    return tr("Autosync: %1")
        .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
}

void GitSync::notify(const QString &title, const QString &body, bool critical) const
{
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.Notifications"),
        QStringLiteral("/org/freedesktop/Notifications"),
        QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("Notify"));
    QVariantMap hints;
    hints.insert(QStringLiteral("urgency"), static_cast<uchar>(critical ? 2 : 1));
    message << QStringLiteral("ledger-app") << 0u << QStringLiteral("ledger-app") << title << body
            << QStringList() << hints << 4000;
    QDBusConnection::sessionBus().send(message);
}
