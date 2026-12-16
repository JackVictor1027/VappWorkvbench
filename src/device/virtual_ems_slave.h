#ifndef VIRTUAL_EMS_SLAVE_H
#define VIRTUAL_EMS_SLAVE_H

#include "protocol/transport_channel.h"
#include"register_map.h"
#include<QTimer>
#include<QMap>

namespace vpp{

// 故障注入配置：由UI复选框控制，用于测试上位机健壮性
struct FaultInjection {
    bool dropResponse = false;   // 模拟通信丢包/超时
    bool corruptCrc = false;     // 模拟电磁干扰破坏 CRC 校验位
    bool splitFrames = false;    // 模拟串口断帧（1帧拆成3段发送）
    bool overTempFault = false;  // 模拟 BMS 过温保护跳闸
    bool pcsHardwareFault = false;// PCS硬件故障锁死
    bool deviceBusy = false; // 从站忙,写操作返回异常码0x06
};

// 模拟电线与储能单片机
class VirtualEmsSlave : public ITransportChannel
{
    Q_OBJECT
public:
    explicit VirtualEmsSlave(uint8_t slaveAddr,QObject *parent = nullptr);
    bool open(QString* errMsg = nullptr)override;
    bool close()override;
    bool isOpen()const override{return m_opened;}
    bool sendBytes(const QByteArray& req)override;

public slots:
    void setFaultInjection(const vpp::FaultInjection& cfg);
    void setSimSpeedFactor(double factor) { m_simSpeed = factor; } // 默认 60.0 (1秒=1分钟)

private slots:
    void onPhysicsTick(); // 每 100ms 刷新一次电池 SOC、电流、温度物理状态

private:
    QByteArray handleModbusRequest(const QByteArray& req);
    QByteArray handleReadHolding(const QByteArray& req);
    QByteArray handleWriteSingle(const QByteArray& req, bool isBroadcast);
    QByteArray handleWriteMultiple(const QByteArray& req,bool isBroadcast);

    uint8_t validateWriteRegister(uint16_t addr,uint16_t rawVal) const;
    void applyWriteRegister(uint16_t addr,uint16_t rawVal);
    bool isHardwareLocked()const;

    QByteArray buildExceptionFrame(uint8_t func, uint8_t excCode) const;
    void emitResponseWithFaults(QByteArray resp);
    void syncPhysicsToRegisters();

    uint8_t m_slaveAddr = 0x01;
    bool m_opened = false;
    FaultInjection m_faults;
    QTimer* m_physicsTimer = nullptr;

    // 内部寄存器表（模拟单片机 RAM）
    QMap<uint16_t, uint16_t> m_regs;

    // 物理与运行状态
    double m_soc = 52.0;          // 初始 SOC 52.0%
    double m_soh = 98.5;          // 电池健康度 SOH 98.5%
    double m_tempC = 28.5;        // 最高电芯温度 28.5℃
    double m_actualKw = 0.0;      // 实时有功功率 (kW)
    double m_targetKw = 0.0;      // 设定目标功率 (kW)
    double m_simSpeed = 60.0;     // 时间加速倍率 (默认 1秒=1分钟)

    bool m_running = true;        // Bit0: PCS 运行
    bool m_gridTied = true;       // Bit1: 已并网
    bool m_overTempLatched = false; // Bit3: 过温锁存告警（需故障复位清除）
    bool m_pcsFaultLatched = false; // Bit6: PCS 硬件故障锁存
    bool m_epoActive = false;       // Bit7: 急停已拍下

    uint16_t m_lastCmd = static_cast<uint16_t>(ControlCmd::Idle);       // 0x00C8
    uint16_t m_workMode = static_cast<uint16_t>(WorkMode::VppSchedule); // 0x012D
};

}
Q_DECLARE_METATYPE(vpp::FaultInjection);
#endif // VIRTUAL_EMS_SLAVE_H
