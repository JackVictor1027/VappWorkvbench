#include "./src/mainwindow.h"
#include "./src/protocol/modbus_codec.h"

#include <QApplication>
#include <QDebug>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("虚拟电厂工作台Demo"));

    QFile file("./src/ui/styles/style.qss");

    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        app.setStyleSheet(
            QString::fromUtf8(file.readAll())
            );
    } else {
        qWarning() << "无法加载样式文件:"
                   << file.errorString();
    }

    vpp::MainWindow w;
    w.show();
    return QApplication::exec();
}
