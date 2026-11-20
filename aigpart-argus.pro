QT += core gui qml quick quickcontrols2 network sql concurrent dbus

CONFIG += c++17 release
TARGET = aigpart-argus
TEMPLATE = app

HEADERS += \
    src/backend.h \
    src/fileusage.h \
    src/historystore.h \
    src/portalfilepicker.h \
    src/processmodel.h \
    src/procparse.h \
    src/theme.h \
    src/translator.h

SOURCES += \
    src/backend.cpp \
    src/fileusage.cpp \
    src/historystore.cpp \
    src/main.cpp \
    src/portalfilepicker.cpp \
    src/processmodel.cpp \
    src/procparse.cpp \
    src/theme.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc
