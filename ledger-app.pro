QT += core gui qml quick quickcontrols2 dbus

CONFIG += c++17 release
TARGET = ledger-app
TEMPLATE = app

HEADERS += \
    src/account.h \
    src/accountsmodel.h \
    src/cli.h \
    src/filepicker.h \
    src/gitsync.h \
    src/ledger.h \
    src/portalfilepicker.h \
    src/settings.h \
    src/theme.h \
    src/translator.h

SOURCES += \
    src/main.cpp \
    src/accountsmodel.cpp \
    src/cli.cpp \
    src/gitsync.cpp \
    src/ledger.cpp \
    src/portalfilepicker.cpp \
    src/settings.cpp \
    src/theme.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc
