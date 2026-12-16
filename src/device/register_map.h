#ifndef REGISTER_MAP_H
#define REGISTER_MAP_H

#include<QMetaType>
#include<QString>
#include<cstdint>

namespace vpp{

// 协议偏移地址表（注意：文档常写40001-40302，实际Modbus报文填0x0000~0x012D）
namespace RegAddr{
    // 遥测（YC）(只读,连续6个:0x0000 ~ 0x0005)
    constexpr uint16_t TELEMETRY_START = 0X0000;
    constexpr uint16_t TELEMETRY_COUNT = 6;
    // 都是寄存器的地址
    constexpr uint16_t BATTERY_VOLTAGE = 0x0000; // 40001: UINT16, ×0.1 V  (如 7524 -> 752.4V)
    constexpr uint16_t BATTERY_CURRENT = 0x0001; // 40002: INT16,  ×0.1 A  (正放电/负充电)
    constexpr uint16_t SOC_PERMILLE    = 0x0002; // 40003: UINT16, ×0.1 %  (如 500 -> 50.0%)
    constexpr uint16_t MAX_TEMP_TENTH  = 0x0003; // 40004: UINT16, ×0.1 ℃  (如 285 -> 28.5℃)
    constexpr uint16_t PCS_ACTIVE_KW   = 0x0004; // 40005: INT16,  ×1 kW   (正放电/负充电, ±2000)
    constexpr uint16_t SOH_PERMILLE      = 0x0005; // 40006: UINT16, ×1 kW   (当前允许最大功率限值)

    // 遥信YX(只读,1一个状态字)
    constexpr uint16_t STATUS_WORD     = 0x0064; //40101:UINT16,8位掩码状态字

    // 遥控（YK）与遥调（YT）写入地址
    constexpr uint16_t CTRL_COMMAND   = 0X00C8; // 40257:1=启动并网，2=正常停机，3=故障复位
    constexpr uint16_t TARGET_POWER_KW= 0x012C; // 40301:INT16，遥调有功功率设定值
    constexpr uint16_t WORK_MODE     = 0x012D; // 0-本地待机 1-恒功率PQ模式 2-VPP计划跟踪模式
}

    // 0x0064 (40101) 遥信状态字逐 Bit 定义（Bit8~15 固定为 0）
namespace StatusBit {
constexpr uint16_t RUNNING       = (1u << 0); // 0x0001: PCS 运行中
constexpr uint16_t GRID_TIED     = (1u << 1); // 0x0002: 并网断路器闭合
constexpr uint16_t REMOTE_MODE   = (1u << 2); // 0x0004: 0=本地控制, 1=远方/VPP调度
constexpr uint16_t OVER_TEMP_ALM = (1u << 3); // 0x0008: BMS 过温告警（保护闭锁）
constexpr uint16_t SOC_HIGH_ALM  = (1u << 4); // 0x0010: SOC≥90% 过充告警（禁充）
constexpr uint16_t SOC_LOW_ALM   = (1u << 5); // 0x0020: SOC≤10% 过放告警（禁放）
constexpr uint16_t PCS_FAULT     = (1u << 6); // 0x0040: PCS 硬件故障（锁死停机）
constexpr uint16_t EPO_ACTIVE    = (1u << 7); // 0x0080: 现场急停 EPO 已拍下
}

// 0x00C8 (40201) 遥控动作枚举
enum class ControlCmd : uint16_t {
    Idle          = 0,
    StartGrid     = 1,
    Stop          = 2,
    ResetFault    = 3,
    EmergencyStop = 4
};

// 0x012D (40302) 遥调工作模式枚举
enum class WorkMode : uint16_t {
    LocalStandby = 0,
    ConstPowerPQ = 1,
    VppSchedule  = 2
};

// Modbus标准异常码
namespace ExceptionCode{
constexpr uint8_t ILLEGAL_FUNCTION = 0x01;
constexpr uint8_t ILLEGAL_ADDRESS  = 0x02;
constexpr uint8_t ILLEGAL_VALUE    = 0x03;
constexpr uint8_t DEVICE_FAILURE   = 0x04;
constexpr uint8_t DEVICE_BUSY      = 0x06;
}

struct DeviceTelemetry {
    // 0000 ~ 0005都是电池本身状态
    bool valid = false;
    double voltageV = 0.0;
    double currentA = 0.0;
    double socPercent = 50.0;
    double maxTempC = 25.0;
    double activePowerKw = 0.0;
    double sohPercent = 98.5;

    // 0064时PCS/BMS状态字
    bool isRunning = false;
    bool isGridTied = false;
    bool isRemoteMode = true;
    bool hasOverTempAlarm = false;
    bool hasSocHighAlarm = false;
    bool hasSocLowAlarm = false;
    bool hasPcsFault = false;
    bool isEpoActive = false;
};

// 链路健康统计
struct LinkStats{
    quint64 txFrames = 0;
    quint64 rxFrames = 0;
    quint64 crcErrors = 0;
    quint64 timeouts = 0;
    double lastRttMs = 0.0;
    bool online = false;
};
}

Q_DECLARE_METATYPE(vpp::DeviceTelemetry)
Q_DECLARE_METATYPE(vpp::LinkStats)

#endif // REGISTER_MAP_H
