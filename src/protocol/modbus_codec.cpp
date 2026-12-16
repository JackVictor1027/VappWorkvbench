#include "modbus_codec.h"

namespace {
void appendBigEndianU16(QByteArray& frame, uint16_t val){
    // 大端法：高位在前，低位在后
    frame.append(static_cast<char>((val >> 8)& 0xFF));
    frame.append(static_cast<char>(val & 0xFF));
}

void appendCrc16Tail(QByteArray& frame){
    // 小端法：低位在前，高位在后
    const uint16_t crc = vpp::calcModbusCrc16(reinterpret_cast<const uint8_t*>(frame.constData()),
                                              static_cast<std::size_t>(frame.size()));
    frame.append(static_cast<char>(crc & 0xFF));
    frame.append(static_cast<char>((crc>>8) & 0xFF));
}

// 辅助函数：从大端字节数组指定偏移读出 1 个 uint16_t
uint16_t readBigEndianU16(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}
}

namespace vpp
{
    QByteArray ModbusCodec::buildReadHolding(uint8_t slaveAddr,uint16_t startAddr,uint16_t count){
        QByteArray frame;
        frame.reserve(8);
        frame.append(static_cast<char>(slaveAddr));
        frame.append(static_cast<char>(0x03));
        appendBigEndianU16(frame,startAddr);
        appendBigEndianU16(frame,count);
        appendCrc16Tail(frame);
        return frame;
    }

    QByteArray ModbusCodec::buildWriteSingle(uint8_t slaveAddr, uint16_t regAddr, uint16_t value) {
        QByteArray frame;
        frame.reserve(8);
        frame.append(static_cast<char>(slaveAddr)); // 字节0：从站地址
        frame.append(static_cast<char>(0x06));      // 字节1：功能码 0x06 (写单个寄存器)
        appendBigEndianU16(frame, regAddr);         // 字节2~3：目标寄存器地址
        appendBigEndianU16(frame, value);           // 字节4~5：要写入的 16 位值
        appendCrc16Tail(frame);                     // 字节6~7：CRC-16 小端尾
        return frame;
    }

    QByteArray ModbusCodec::buildWriteMultiple(uint8_t slaveAddr, uint16_t startAddr, const QVector<uint16_t> &values)
    {
        if(values.isEmpty() || values.size()>123) return {};

        const auto count = static_cast<uint16_t>(values.size());
        const auto byteCount = static_cast<uint8_t>(count * 2);

        QByteArray frame;
        frame.reserve(9 + byteCount);
        frame.append(static_cast<char>(slaveAddr)); // 字节0：从站地址
        frame.append(static_cast<char>(0x10));      // 字节1：功能码 0x06 (写单个寄存器)
        appendBigEndianU16(frame, startAddr);         // 字节2~3：目标寄存器地址
        for(const auto value:values)
            appendBigEndianU16(frame, value);           // 字节4~5：要写入的 16 位值
        appendCrc16Tail(frame);                     // 字节6~7：CRC-16 小端尾
        return frame;
    }


    ParseResult ModbusCodec::tryParseResponse(RingBuffer<uint8_t, 4096>& rxBuf, uint8_t expectedAddr) {
        // 1. 滑窗过滤帧头前的垃圾字节：如果队头不是我们要等的从站地址，直接丢掉1字节继续找
        while (rxBuf.getSize() > 0 && rxBuf.peek(0) != expectedAddr) {
            rxBuf.consume(1);
        }

        // 2. 任何合法响应最短也有 5 字节（异常帧：Addr + Func|0x80 + ExcCode + CRC_L + CRC_H）
        if (rxBuf.getSize() < 5) {
            return ParseError::NeedMoreData;
        }

        const uint8_t addr = rxBuf.peek(0);
        const uint8_t func = rxBuf.peek(1);

        // 3. 根据功能码决定这一帧“应该有多长”
        std::size_t expectedLen = 0;
        if (func & 0x80) {
            // 异常响应帧固定 5 字节
            expectedLen = 5;
        } else if (func == 0x03 || func == 0x04) {
            // 读寄存器响应：[0]Addr [1]Func [2]ByteCount [3..3+ByteCount-1]Data [最后2字节]CRC
            const uint8_t byteCount = rxBuf.peek(2);
            // 寄存器都是 2 字节对齐的，所以 byteCount 必须是偶数且 > 0（最多 250 字节）
            if (byteCount == 0 || (byteCount % 2) != 0 || byteCount > 250) {
                rxBuf.consume(1); // 明显是假帧头（刚好撞了地址字节），丢弃首字节重同步
                return ParseError::InvalidLength;
            }
            expectedLen = 3 + static_cast<std::size_t>(byteCount) + 2;
        } else if (func == 0x06 || func == 0x10) {
            // 写单/多寄存器确认帧固定 8 字节
            expectedLen = 8;
        } else {
            // 不认识的功能码，说明字节[0]只是噪声凑巧等于 expectedAddr，滑窗丢1字节
            rxBuf.consume(1);
            return ParseError::InvalidLength;
        }

        // 4. 长度还不够（典型串口断帧），啥也不删，等下次 readyRead() 数据到了再进这里
        if (rxBuf.getSize() < expectedLen) {
            return ParseError::NeedMoreData;
        }

        // 5. 长度够了！先拷贝出来（此时还没 consume），验证 CRC-16
        std::array<uint8_t, 260> raw{}; // Modbus RTU 单帧最大不超过 256 字节
        rxBuf.peekCopy(raw.data(), expectedLen);

        if (!verifyModbusCrc16(raw.data(), expectedLen)) {
            // CRC 没过！只丢掉第 0 字节，防止“假帧头吃掉后面的真报文”
            rxBuf.consume(1);
            return ParseError::CrcMismatch;
        }

        // 6. CRC 完全通过！正式把这 expectedLen 字节从蓄水池中移除，并拆包成结构体
        rxBuf.consume(expectedLen);

        if (func & 0x80) {
            return ModbusException{addr, func, raw[2]};
        }

        if (func == 0x03 || func == 0x04) {
            ReadHoldingResp resp;
            resp.slaveAddr = addr;
            resp.funcCode = func;
            const std::size_t regCount = raw[2] / 2;
            resp.registers.reserve(static_cast<int>(regCount));
            for (std::size_t i = 0; i < regCount; ++i) {
                resp.registers.append(readBigEndianU16(&raw[3 + i * 2]));
            }
            return resp;
        }

        // func == 0x06 || func == 0x10
        WriteAckResp ack;
        ack.slaveAddr = addr;
        ack.funcCode = func;
        ack.regAddr = readBigEndianU16(&raw[2]);
        ack.valueOrCount = readBigEndianU16(&raw[4]);
        return ack;
    }
}