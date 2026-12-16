HEADERS += \
    $$PWD/modbus_master.h \
    $$PWD/register_map.h \
    $$PWD/register_map.h \
    $$PWD/serial_transport.h \
    $$PWD/virtual_ems_slave.h

SOURCES += \
    $$PWD/modbus_master.cpp \
    $$PWD/serial_transport.cpp \
    $$PWD/virtual_ems_slave.cpp

INCLUDEPATH += $$PWD/src