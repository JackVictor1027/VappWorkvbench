#ifndef MODBUS_CODEC_H
#define MODBUS_CODEC_H

#include <cstdint>
#include<QVector>
#include<variant>
#include<QByteArray>
#include "ring_buffer.h"
#include "modbus_crc.h"
namespace vpp{

// 处理一帧可能会有几种响应？
// “遥测/遥信”
// “遥控/遥调”
// 协议异常回执
// 解析错误（字还没传完、Crc校验错误、帧格式错误）

struct ReadHoldingResp{
    uint8_t slaveAddr = 0;
    uint8_t funcCode = 0x03;
    QVector<uint16_t> registers;// 按顺序存放读到的每个16位寄存器原始值
};

// 结果2：写寄存器确认响应（功能码 0x06 单写 / 0x10 多写）
struct WriteAckResp {
    uint8_t slaveAddr = 0;
    uint8_t funcCode = 0x06;
    uint16_t regAddr = 0;        // 写入的起始寄存器地址
    uint16_t valueOrCount = 0;   // 0x06时为写入的值；0x10时为写入的寄存器数量
};

// 结果3：从站返回的协议级异常（例如地址越界）
struct ModbusException {
    uint8_t slaveAddr = 0;
    uint8_t funcCode = 0;        // 原始功能码 | 0x80（如 0x03 异常返回 0x83）
    uint8_t exceptionCode = 0;   // 0x01非法功能, 0x02非法地址, 0x03非法数据值
};

enum class ParseError{
    NeedMoreData,       // 正常断帧，等待后续字节
    CrcMismatch,        // 检验失败，内部已丢弃1字节尝试重同步
    InvalidLength       // 帧格式非法，内部已丢弃1字节尝试重同步
};

// 解析函数统一返回这四种结果之一
using ParseResult = std::variant<ReadHoldingResp, WriteAckResp, ModbusException, ParseError>;

class ModbusCodec {
public:
    // 【编码器 1】打包 0x03 读保持寄存器请求帧（固定 8 字节）
    static QByteArray buildReadHolding(uint8_t slaveAddr, uint16_t startAddr, uint16_t count);

    // 【编码器 2】打包 0x06 写单个保持寄存器请求帧（固定 8 字节，用于遥控启停/遥调功率）
    static QByteArray buildWriteSingle(uint8_t slaveAddr, uint16_t regAddr, uint16_t value);

    // 【编码器 3】打包 0x10写多个保持寄存器请求帧(9+2*N字节，用于批量遥调功率+模式）
    static QByteArray buildWriteMultiple(uint8_t slaveAddr,uint16_t startAddr,const QVector<uint16_t>& values);

    // 【解码器】从环形缓冲区尝试拆出一帧属于 expectedAddr 的响应
    static ParseResult tryParseResponse(RingBuffer<uint8_t, 4096>& rxBuf, uint8_t expectedAddr);

    // 工具函数：把 16 位无符号原始值按二进制补码转成有符号整数（比如电流、可正可负的功率）
    static int16_t toInt16(uint16_t raw) {
        return static_cast<int16_t>(raw);
    }
};
}


#endif // MODBUS_CODEC_H
