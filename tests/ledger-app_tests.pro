QT += core gui qml quick quickcontrols2 testlib dbus
CONFIG += c++17 testcase
TARGET = ledger-app_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += ../src/account.h ../src/accountsmodel.h ../src/cli.h ../src/filepicker.h \
           ../src/gitsync.h ../src/ledger.h ../src/merge.h ../src/settings.h ../src/theme.h
SOURCES += ledger-app_tests.cpp ../src/accountsmodel.cpp ../src/cli.cpp ../src/gitsync.cpp \
           ../src/ledger.cpp ../src/settings.cpp ../src/theme.cpp
RESOURCES += ../src/resources.qrc
