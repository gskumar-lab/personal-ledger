// Theme watching follows Omacut (MIT, David Heinemeier Hansson).
#include "theme.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <cmath>

Theme::Theme(const QString &directory, QObject *parent, const QString &hyprctl)
    : QObject(parent),
      m_directory(directory.isEmpty() ? QDir::homePath() + QStringLiteral("/.local/state/omarchy/current")
                                      : directory)
{
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(80);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_debounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_debounce.start(); });
    connect(&m_debounce, &QTimer::timeout, this, &Theme::reload);

    // Corners follow Hyprland's effective rounding, which themes and personal
    // overrides can both set, so ask hyprctl rather than reading its config.
    m_hyprctl = !hyprctl.isEmpty() ? hyprctl
              : directory.isEmpty() && !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE")
                  ? QStandardPaths::findExecutable(QStringLiteral("hyprctl"))
                  : QString();
    m_roundingTimeout.setSingleShot(true);
    m_roundingTimeout.setInterval(500);
    connect(&m_roundingTimeout, &QTimer::timeout, &m_roundingProcess, &QProcess::kill);
    connect(&m_roundingProcess, &QProcess::errorOccurred, this, [this] { m_roundingTimeout.stop(); });
    connect(&m_roundingProcess, &QProcess::finished, this,
            [this](int code, QProcess::ExitStatus status) {
                m_roundingTimeout.stop();
                const auto value =
                    QJsonDocument::fromJson(m_roundingProcess.readAllStandardOutput())
                        .object()
                        .value(QStringLiteral("int"));
                if (code != 0 || status != QProcess::NormalExit || !value.isDouble()
                    || value.toInt(-1) < 0)
                    return;
                if (value.toInt() != m_radius) {
                    m_radius = value.toInt();
                    emit changed();
                }
            });
    m_roundingPoll.setInterval(1000);
    connect(&m_roundingPoll, &QTimer::timeout, this, &Theme::refreshRounding);
    if (!m_hyprctl.isEmpty())
        m_roundingPoll.start();
    reload();
}

Theme::~Theme()
{
    if (m_roundingProcess.state() != QProcess::NotRunning) {
        m_roundingProcess.kill();
        m_roundingProcess.waitForFinished(1000);
    }
}

void Theme::refreshRounding()
{
    if (m_hyprctl.isEmpty() || m_roundingProcess.state() != QProcess::NotRunning)
        return;
    m_roundingProcess.start(m_hyprctl,
                            {QStringLiteral("-j"), QStringLiteral("getoption"),
                             QStringLiteral("decoration:rounding")});
    m_roundingTimeout.start();
}

QColor Theme::readColor(const QString &path, const QString &key)
{
    QFile file(path);
    if (file.open(QIODevice::ReadOnly)) {
        const QRegularExpression expression(
            QStringLiteral("^\\s*%1\\s*=\\s*[\"'](#[0-9a-fA-F]{6})[\"']")
                .arg(QRegularExpression::escape(key)),
            QRegularExpression::MultilineOption);
        const auto match = expression.match(QString::fromUtf8(file.readAll()));
        if (match.hasMatch())
            return QColor(match.captured(1));
    }
    return {};
}

// Black or white, whichever reads on the accent (WCAG relative luminance).
QColor Theme::accentForeground() const
{
    auto linear = [](double value) {
        return value <= .04045 ? value / 12.92 : std::pow((value + .055) / 1.055, 2.4);
    };
    const double luminance = .2126 * linear(m_accent.redF()) + .7152 * linear(m_accent.greenF())
                             + .0722 * linear(m_accent.blueF());
    return luminance > .179 ? QColor(Qt::black) : QColor(Qt::white);
}

bool Theme::isDark() const
{
    auto linear = [](double value) {
        return value <= .04045 ? value / 12.92 : std::pow((value + .055) / 1.055, 2.4);
    };
    const double luminance = .2126 * linear(m_background.redF())
                             + .7152 * linear(m_background.greenF())
                             + .0722 * linear(m_background.blueF());
    return luminance <= 0.4;
}

void Theme::reload()
{
    refreshRounding();
    const auto paths = m_watcher.files() + m_watcher.directories();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);

    // A theme switch replaces symlinks and files, so watch the parents too and
    // re-arm after every change.
    QString ancestor = m_directory;
    while (!QFileInfo::exists(ancestor) && ancestor != QStringLiteral("/"))
        ancestor = QFileInfo(ancestor).absolutePath();
    QStringList candidates{ancestor, QFileInfo(ancestor).absolutePath(), m_directory,
                           m_directory + QStringLiteral("/theme"),
                           m_directory + QStringLiteral("/theme/colors.toml")};
    candidates.removeDuplicates();
    for (const auto &path : candidates)
        if (QFileInfo::exists(path))
            m_watcher.addPath(path);

    const QString colors = m_directory + QStringLiteral("/theme/colors.toml");
    bool dirty = false;
    auto apply = [&dirty](QColor &target, const QColor &value) {
        if (value.isValid() && target != value) {
            target = value;
            dirty = true;
        }
    };
    apply(m_accent, readColor(colors, QStringLiteral("accent")));
    apply(m_background, readColor(colors, QStringLiteral("background")));
    apply(m_darkerBackground, readColor(colors, QStringLiteral("darker_background")));
    // A panel one step lighter than the window keeps lists readable on themes
    // that do not publish a separate surface color.
    apply(m_panel, readColor(colors, QStringLiteral("lighter_background")));
    apply(m_foreground, readColor(colors, QStringLiteral("foreground")));
    apply(m_muted, readColor(colors, QStringLiteral("muted")));
    apply(m_red, readColor(colors, QStringLiteral("red")));
    apply(m_green, readColor(colors, QStringLiteral("green")));
    apply(m_yellow, readColor(colors, QStringLiteral("yellow")));
    apply(m_blue, readColor(colors, QStringLiteral("blue")));

    if (dirty)
        emit changed();
}
