#ifndef SERIAL_TRANSPORT_H
#define SERIAL_TRANSPORT_H

#include<QObject>
#include<QString>
#include<QSerialPort>
#include "protocol/transport_channel.h"

namespace vpp
{

struct SerialConfig{
    QString portName;   // 如COM3
    qint32 baudRate = QSerialPort::Baud9600;// 常见频率9600 19200 115200
    QSerialPort::DataBits dataBits = QSerialPort::Data8; // 数据位
    QSerialPort::Parity parity = QSerialPort::NoParity; // 校验位None/Odd/Even 奇偶校验
    QSerialPort::StopBits stopBits = QSerialPort::OneStop;
};

class SerialTransport : public ITransportChannel
{
    Q_OBJECT
public:
    explicit SerialTransport(QObject* parent = nullptr);
    ~SerialTransport()override;

    void setConfig(const SerialConfig& cfg);
    SerialConfig config() const {return m_config;}

    // 枚举当前电脑可用串口名（供UI下拉框展示）
    static QStringList availablePortNames();

    // ITransportChannel接口实现
    bool open(QString* errMsg=nullptr)override;
    bool close()override;
    bool isOpen()const override;
    bool sendBytes(const QByteArray& data)override;

private slots:
    void onReadyRead();
    void onErrorOccurred(QSerialPort::SerialPortError error);

private:
    SerialConfig m_config;
    QSerialPort* m_port=nullptr;
};

}

Q_DECLARE_METATYPE(vpp::SerialConfig)

#endif // SERIAL_TRANSPORT_H
