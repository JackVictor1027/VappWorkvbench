#ifndef TRANSPORT_CHANNEL_H
#define TRANSPORT_CHANNEL_H

#include<QObject>

namespace vpp {

// 传输通道抽象基类：无论是真串口还是虚拟通信口，对外暴露的接口都是一样的
class ITransportChannel : public QObject{
    Q_OBJECT
public:
    explicit ITransportChannel(QObject* parent=nullptr):QObject(parent){}
    ~ITransportChannel() override = default;

    // 必须实现
    virtual bool open(QString* errMsg=nullptr)=0;
    virtual bool close() = 0;
    virtual bool isOpen() const = 0;
    virtual bool sendBytes(const QByteArray& data) = 0;// 异步发送一帧原始字节（非阻塞）
signals:
    // 只要对端发送字节，就通过这个信号吐给主站（可能一次只来半帧，正好喂给RingBuffer）
    void bytesReceived(const QByteArray& chunk);
    void channelError(const QString& message);
};
}

#endif // TRANSPORT_CHANNEL_H
