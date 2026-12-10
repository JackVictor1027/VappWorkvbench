QT += core testlib
QT -= gui
CONFIG += c++17 console testcase
CONFIG -= app_bundle

TEMPLATE = app
TARGET = tst_protocol

INCLUDEPATH += $$PWD/../../
include($$PWD/../../protocol/protocol.pri)

HEADERS += $$PWD/testProtocol.h
SOURCES += $$PWD/test_uint.cpp