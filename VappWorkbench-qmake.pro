QT += core gui widgets serialport network concurrent

CONFIG += c++17
CONFIG += windows

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

TEMPLATE = app
TARGET = Workbench

INCLUDEPATH += $$PWD/src
include($$PWD/src/core/core.pri)
include($$PWD/src/ui/ui.pri)
include($$PWD/src/services/services.pri)
include($$PWD/src/io/io.pri)
include($$PWD/src/protocol/protocol.pri)

SOURCES += \
    $$PWD/main.cpp \
    $$PWD/src/mainwindow.cpp
HEADERS += \
    $$PWD/src/mainwindow.h

FORMS +=

# DEFINE PATH
DEFINES += WORKBENCH_TEST_DIR=\\\"$$PWD/test\\\"
DEFINES += HISTORY_RECORD_DIR=\\\"$$PWD/history\\\"

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

SUBDIRS += \
    src/tests/uint/test_uint.pro
