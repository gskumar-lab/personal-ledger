#include "portalfilepicker.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QTimer>
#include <QUrl>

namespace {
const auto service = QStringLiteral("org.freedesktop.portal.Desktop");
const auto desktopPath = QStringLiteral("/org/freedesktop/portal/desktop");
const auto chooserInterface = QStringLiteral("org.freedesktop.portal.FileChooser");
const auto requestInterface = QStringLiteral("org.freedesktop.portal.Request");
} // namespace

PortalFilePicker::PortalFilePicker(QObject *parent) : FilePicker(parent)
{
    m_timeout = new QTimer(this);
    m_timeout->setSingleShot(true);
    m_timeout->setInterval(180000);
    connect(m_timeout, &QTimer::timeout, this,
            [this] { fail(tr("The file dialog timed out.")); });
}

PortalFilePicker::~PortalFilePicker()
{
    if (m_pending)
        cleanup();
}

void PortalFilePicker::saveFile(const QString &title, const QString &suggestedName,
                                Callback callback)
{
    if (m_pending) {
        callback(false, {}, tr("A file dialog is already open."));
        return;
    }

    m_callback = std::move(callback);
    m_pending = true;
    m_timeout->start();

    const QString token = QStringLiteral("ledger%1").arg(++m_counter);
    QString sender = QDBusConnection::sessionBus().baseService();
    if (sender.startsWith(QLatin1Char(':')))
        sender.remove(0, 1);
    sender.replace(QLatin1Char('.'), QLatin1Char('_'));
    m_requestPath = desktopPath + QStringLiteral("/request/") + sender + QLatin1Char('/') + token;

    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.connect(service, m_requestPath, requestInterface, QStringLiteral("Response"), this,
                SLOT(onResponse(uint, QVariantMap)));

    QVariantMap options;
    options.insert(QStringLiteral("handle_token"), token);
    options.insert(QStringLiteral("current_name"), suggestedName);
    options.insert(QStringLiteral("accept_label"), tr("Save"));
    options.insert(QStringLiteral("modal"), true);

    QDBusMessage call =
        QDBusMessage::createMethodCall(service, desktopPath, chooserInterface,
                                       QStringLiteral("SaveFile"));
    call << QString() << title << options;
    const QDBusMessage reply = bus.call(call, QDBus::Block, 5000);

    if (reply.type() == QDBusMessage::ErrorMessage) {
        fail(reply.errorMessage());
        return;
    }

    const QString returned = reply.arguments().value(0).toString();
    if (!returned.isEmpty() && returned != m_requestPath) {
        bus.disconnect(service, m_requestPath, requestInterface, QStringLiteral("Response"), this,
                       SLOT(onResponse(uint, QVariantMap)));
        m_requestPath = returned;
        bus.connect(service, m_requestPath, requestInterface, QStringLiteral("Response"), this,
                    SLOT(onResponse(uint, QVariantMap)));
    }
}

void PortalFilePicker::onResponse(uint response, const QVariantMap &results)
{
    if (!m_pending)
        return;

    if (response != 0) {
        const bool cancelled = response == 1;
        const QString error = cancelled ? QString() : tr("The file dialog failed.");
        const Callback callback = std::move(m_callback);
        cleanup();
        if (callback)
            callback(false, {}, error);
        return;
    }

    const QStringList uris = results.value(QStringLiteral("uris")).toStringList();
    const QString path = uris.isEmpty() ? QString() : QUrl(uris.first()).toLocalFile();
    const Callback callback = std::move(m_callback);
    cleanup();
    if (callback)
        callback(!path.isEmpty(), path, path.isEmpty() ? tr("No file was chosen.") : QString());
}

void PortalFilePicker::fail(const QString &error)
{
    if (!m_pending)
        return;
    const Callback callback = std::move(m_callback);
    cleanup();
    if (callback)
        callback(false, {}, error);
}

void PortalFilePicker::cleanup()
{
    m_pending = false;
    m_timeout->stop();
    if (!m_requestPath.isEmpty()) {
        QDBusConnection::sessionBus().disconnect(service, m_requestPath, requestInterface,
                                                 QStringLiteral("Response"), this,
                                                 SLOT(onResponse(uint, QVariantMap)));
        m_requestPath.clear();
    }
}
