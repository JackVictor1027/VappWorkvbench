#!/bin/sh
PATH=/D/Developer/C++/QT/6.11.2/mingw_64/bin:$PATH
export PATH
QT_PLUGIN_PATH=/D/Developer/C++/QT/6.11.2/mingw_64/plugins${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}
export QT_PLUGIN_PATH
exec "$@"
