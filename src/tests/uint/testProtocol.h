#ifndef TEST_PROTOCOL_H
#define TEST_PROTOCOL_H

#include<QtTest>
#include<QDebug>
#include"./protocol/modbus_codec.h"
class testProtocol : public QObject{
    Q_OBJECT
private slots:
    void testReadAndWirte(){
        using namespace vpp;

        // 测试1：验证组间编码
        const QByteArray req = ModbusCodec::buildReadHolding(0x01,0x0000,0x0003);
        qDebug()<<"[编码测试] 读请求帧 = "<<req.toHex(' ').toUpper()<<'\n';

        QCOMPARE(req.toHex(' ').toUpper(),QByteArray("01 03 00 00 00 03 05 CB"));

        const QByteArray WriteReq = ModbusCodec::buildWriteSingle(0x01,0x012C,1000);
        qDebug()<<"[编码测试] 写请求帧 = "<<WriteReq.toHex(' ').toUpper()<<'\n';
    }

    // 测试 是否可以正常解析帧
    // 前面有垃圾AA BB + 一段合法响应帧按字节流被劈成3段到达
    // 合法响应代表：电压 电流 SOC（各占两字节）
    void testParseFrame(){
        using namespace vpp;

        const uint8_t chunk1[] = {0xAA,0XBB,0X01,0X03};
        const uint8_t chunk2[] = {0x06,0x1D,0x64,0xFF};
        const uint8_t chunk3[] = {0x9C,0X03,0X39,0X63,0XE8};

        RingBuffer<uint8_t,4096> rx;
        rx.push(chunk1,sizeof(chunk1));
        auto res1 = ModbusCodec::tryParseResponse(rx,0x01);
        qDebug()<<"[第1段到达]是否NeedMoreData = "
                 <<(std::holds_alternative<ParseError>(res1) &&
                     std::get<ParseError>(res1) ==  ParseError::NeedMoreData);

        rx.push(chunk2,sizeof(chunk2));
        auto res2 = ModbusCodec::tryParseResponse(rx,0x01);
        qDebug()<<"[第2段到达]是否NeedMoreData = "
                 <<(std::holds_alternative<ParseError>(res2) &&
                     std::get<ParseError>(res2) == ParseError::NeedMoreData);

        rx.push(chunk3,sizeof(chunk3));
        auto res3 = ModbusCodec::tryParseResponse(rx,0x01);
        QVERIFY(std::holds_alternative<ReadHoldingResp>(res3));
        if(std::holds_alternative<ReadHoldingResp>(res3)){
            // 是ParseError联合体类型
            const auto& resp = std::get<ReadHoldingResp>(res3);
            // 补上真实断言
            QCOMPARE(resp.registers[0],static_cast<uint16_t>(7524));
            qDebug()<<"[第3段到达]解析成功！电压="<<resp.registers[0] * 0.1
                     <<"V,电流="<<ModbusCodec::toInt16(resp.registers[1])*0.1
                     <<"A,Soc="<<resp.registers[2]*0.1<<'%';

            }
    }
};

#endif