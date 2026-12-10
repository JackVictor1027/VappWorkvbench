#ifndef MODBUS_CRC_H
#define MODBUS_CRC_H
#include <cstddef>
#include <cstdint>
namespace vpp
{
// 初值 0xFFFF，多项式 0xA001（0x8005 反转）
// 工业级实现建议用 256 项静态查表法加速
inline uint16_t calcModbusCrc16(const uint8_t* data, std::size_t len) {
    uint16_t crc = 0xFFFF;
    for (std::size_t i = 0; i < len; ++i) {
        crc ^= static_cast<uint16_t>(data[i]);
        for (int bit = 0; bit < 8; ++bit) {
            if (crc & 0x0001) {
                crc = (crc >> 1) ^ 0xA001;
            } else {
                crc >>= 1;
            }
        }
    }
    return crc; // 写入报文时：低字节 crc & 0xFF 在前，高字节 (crc >> 8) & 0xFF 在后
}

// 验证一整帧（最后2字节为小端CRC）：重复前(totalLen-2)字节并与末尾比对
inline bool verifyModbusCrc16(const uint8_t* frame,std::size_t totalLen){
    if(!frame || totalLen < 4) return false;
    const uint16_t expected = calcModbusCrc16(frame,totalLen-2);
    const uint16_t actual = frame[totalLen-2] | (frame[totalLen - 1] << 8);
    return expected == actual;
}
}
#endif // MODBUS_CRC_H
