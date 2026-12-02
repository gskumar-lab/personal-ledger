// ledger-app — the FinTUI ledger as a keyboard-driven Omarchy desktop app.

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QUrl>

#include "cli.h"
#include "gitsync.h"
#include "ledger.h"
#include "portalfilepicker.h"
#include "settings.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[])
{
    QStringList arguments;
    arguments.reserve(argc);
    for (int index = 0; index < argc; ++index)
        arguments.append(QString::fromLocal8Bit(argv[index]));

    const QString command = arguments.value(1);
    const bool graphical = arguments.size() == 1 || command == QLatin1String("open");

    if (!graphical) {
        // Commands never need a display, and setting this before the
        // application object means they also work over SSH.
        qputenv("QT_QPA_PLATFORM", "offscreen");
        if (command == QLatin1String("export") && arguments.contains(QLatin1String("--pdf"))) {
            QGuiApplication app(argc, argv);
            app.setApplicationName(QStringLiteral("ledger-app"));
            app.setApplicationVersion(QStringLiteral("0.4.2"));
            return runCli(arguments);
        }
        QCoreApplication app(argc, argv);
        app.setApplicationName(QStringLiteral("ledger-app"));
        app.setApplicationVersion(QStringLiteral("0.4.2"));
        return runCli(arguments);
    }

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("ledger-app"));
    app.setApplicationDisplayName(QStringLiteral("Ledger"));
    app.setApplicationVersion(QStringLiteral("0.4.2"));

    // Matches the window to ledger-app.desktop, so the compositor (Wayland
    // app_id) and the launcher pick up the installed icon.
    app.setDesktopFileName(QStringLiteral("ledger-app"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("ledger-app"),
                                       QIcon(QStringLiteral(":/ledger-app.svg"))));

    QQuickStyle::setStyle(QStringLiteral("Material"));

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Settings settings;
    Ledger ledger;
    GitSync sync(ledger.dataDirectory());
    PortalFilePicker picker;
    ledger.setFilePicker(&picker);

    QObject::connect(&ledger, &Ledger::dataEdited, &sync, [&ledger, &sync] {
        if (ledger.autoSync())
            sync.autoSync();
    });
    QObject::connect(&sync, &GitSync::dataReloaded, &ledger, &Ledger::reload);

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty(QStringLiteral("translator"), &translator);
    engine.rootContext()->setContextProperty(QStringLiteral("theme"), &theme);
    engine.rootContext()->setContextProperty(QStringLiteral("settings"), &settings);
    engine.rootContext()->setContextProperty(QStringLiteral("ledger"), &ledger);
    engine.rootContext()->setContextProperty(QStringLiteral("sync"), &sync);
    engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    return app.exec();
}
