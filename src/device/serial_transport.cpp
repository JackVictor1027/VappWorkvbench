#include "serial_transport.h"
#include<QSerialPortInfo>
namespace vpp {


SerialTransport::SerialTransport(QObject* parent)
    :ITransportChannel(parent)
{
    // 涉及系统资源使用的，最好不要跨线程操作
    m_port = new QSerialPort(this);
    connect(m_port,&QSerialPort::readyRead,
            this,&SerialTransport::onReadyRead);
    connect(m_port,&QSerialPort::errorOccurred,
           this,&SerialTransport::onErrorOccurred);

}

SerialTransport::~SerialTransport() {
    close();
}

void SerialTransport::setConfig(const SerialConfig& cfg) {
    m_config = cfg;
}

QStringList SerialTransport::availablePortNames()
{
    QStringList names;
    const auto ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo& info : ports) {
        names.append(info.portName());
    }
    return names;
}



}
