QT += core gui testlib sql

CONFIG += console c++17 testcase
TEMPLATE = app
TARGET = aigpart_argus_tests

INCLUDEPATH += ../src

HEADERS += \
    ../src/historystore.h \
    ../src/procparse.h \
    ../src/theme.h \
    ../src/translator.h

SOURCES += \
    aigpart_argus_tests.cpp \
    ../src/fileusage.cpp \
    ../src/historystore.cpp \
    ../src/procparse.cpp \
    ../src/theme.cpp \
    ../src/translator.cpp
