#pragma once

#include <QColor>
#include <QFileSystemWatcher>
#include <QObject>
#include <QProcess>
#include <QTimer>

// Follows the Omarchy theme live: the accent, the background and the semantic
// colors come from ~/.local/state/omarchy/current/theme/colors.toml, and the
// window corners from Hyprland's effective rounding. Everything has a
// sensible fallback so the app still looks deliberate on a plain desktop.
class Theme : public QObject {
    Q_OBJECT
    Q_PROPERTY(QColor accent READ accent NOTIFY changed)
    Q_PROPERTY(QColor accentForeground READ accentForeground NOTIFY changed)
    Q_PROPERTY(QColor background READ background NOTIFY changed)
    Q_PROPERTY(QColor darkerBackground READ darkerBackground NOTIFY changed)
    Q_PROPERTY(QColor panel READ panel NOTIFY changed)
    Q_PROPERTY(QColor foreground READ foreground NOTIFY changed)
    Q_PROPERTY(QColor muted READ muted NOTIFY changed)
    Q_PROPERTY(QColor red READ red NOTIFY changed)
    Q_PROPERTY(QColor green READ green NOTIFY changed)
    Q_PROPERTY(QColor yellow READ yellow NOTIFY changed)
    Q_PROPERTY(QColor blue READ blue NOTIFY changed)
    Q_PROPERTY(int radius READ radius NOTIFY changed)
    Q_PROPERTY(bool isDark READ isDark NOTIFY changed)

public:
    explicit Theme(const QString &currentDirectory = {}, QObject *parent = nullptr,
                   const QString &hyprctl = {});
    ~Theme() override;

    QColor accent() const { return m_accent; }
    QColor accentForeground() const;
    QColor background() const { return m_background; }
    QColor darkerBackground() const { return m_darkerBackground; }
    QColor panel() const { return m_panel; }
    QColor foreground() const { return m_foreground; }
    QColor muted() const { return m_muted; }
    QColor red() const { return m_red; }
    QColor green() const { return m_green; }
    QColor yellow() const { return m_yellow; }
    QColor blue() const { return m_blue; }
    int radius() const { return m_radius; }
    bool isDark() const;

    static QColor readColor(const QString &path, const QString &key);

signals:
    void changed();

private:
    void reload();
    void refreshRounding();

    QString m_directory;
    QColor m_accent = QColor(QStringLiteral("#FFD60A"));
    QColor m_background = QColor(QStringLiteral("#0e0e10"));
    QColor m_darkerBackground = QColor(QStringLiteral("#08080a"));
    QColor m_panel = QColor(QStringLiteral("#1a1a1f"));
    QColor m_foreground = QColor(QStringLiteral("#e8e8ea"));
    QColor m_muted = QColor(QStringLiteral("#8a8a90"));
    QColor m_red = QColor(QStringLiteral("#f38ba8"));
    QColor m_green = QColor(QStringLiteral("#a6e3a1"));
    QColor m_yellow = QColor(QStringLiteral("#f9e2af"));
    QColor m_blue = QColor(QStringLiteral("#89b4fa"));
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QString m_hyprctl;
    int m_radius = 0;
    QProcess m_roundingProcess;
    QTimer m_roundingPoll, m_roundingTimeout;
};
