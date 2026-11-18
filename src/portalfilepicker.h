#pragma once

#include "filepicker.h"

#include <QString>
#include <QVariantMap>

class QTimer;

// Asks xdg-desktop-portal for a save location over D-Bus. This is what the
// compositor expects on Wayland; a QFileDialog would open a second, unthemed
// window of its own.
class PortalFilePicker : public FilePicker {
    Q_OBJECT

public:
    explicit PortalFilePicker(QObject *parent = nullptr);
    ~PortalFilePicker() override;

    void saveFile(const QString &title, const QString &suggestedName, Callback callback) override;

private slots:
    void onResponse(uint response, const QVariantMap &results);

private:
    void cleanup();
    void fail(const QString &error);

    bool m_pending = false;
    QString m_requestPath;
    Callback m_callback;
    QTimer *m_timeout = nullptr;
    int m_counter = 0;
};
