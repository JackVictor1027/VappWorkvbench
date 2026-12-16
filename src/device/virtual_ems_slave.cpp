#include "virtual_ems_slave.h"
#include "protocol/modbus_crc.h"
#include <QPair>
#include <QVector>
#include <QtMath>

namespace vpp {

namespace {

uint16_t readU16BE(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

void appendU16BE(QByteArray& arr, uint16_t v) {
    arr.append(static_cast<char>((v >> 8) & 0xFF));
    arr.append(static_cast<char>(v & 0xFF));
}

void appendCrc(QByteArray& arr) {
    const uint16_t crc = vpp::calcModbusCrc16(
        reinterpret_cast<const uint8_t*>(arr.constData()),
        static_cast<std::size_t>(arr.size()));
    arr.append(static_cast<char>(crc & 0xFF));        // 小端：低字节在前
    arr.append(static_cast<char>((crc >> 8) & 0xFF)); // 高字节在后
}

} // namespace

VirtualEmsSlave::VirtualEmsSlave(uint8_t slaveAddr, QObject* parent)
    : ITransportChannel(parent), m_slaveAddr(slaveAddr)
{
    m_physicsTimer = new QTimer(this);
    m_physicsTimer->setInterval(100); // 100ms 物理步进
    connect(m_physicsTimer, &QTimer::timeout, this, &VirtualEmsSlave::onPhysicsTick);
    syncPhysicsToRegisters();
}

bool VirtualEmsSlave::open(QString*) {
    m_opened = true;
    m_physicsTimer->start();
    return true;
}

bool VirtualEmsSlave::close() {
    m_opened = false;
    m_physicsTimer->stop();
    return true;
}

void VirtualEmsSlave::setFaultInjection(const FaultInjection& cfg) {
    m_faults = cfg;

    if (m_faults.overTempFault) {
        m_tempC = 63.0;
        m_overTempLatched = true;
        m_running = false;
        m_gridTied = false;
        m_targetKw = 0.0;
        m_actualKw = 0.0;
    } else if (m_tempC > 60.0) {
        m_tempC = 30.0; // 故障源解除后降温，但锁存位需由主站发 0x00C8=3 复位
    }

    if (m_faults.pcsHardwareFault) {
        m_pcsFaultLatched = true;
        m_running = false;
        m_gridTied = false;
        m_targetKw = 0.0;
        m_actualKw = 0.0;
    }

    syncPhysicsToRegisters();
}

bool VirtualEmsSlave::sendBytes(const QByteArray& req) {
    if (!m_opened) return false;

    // 故障注入 1：直接丢包模拟超时
    if (m_faults.dropResponse) {
        return true;
    }

    const QByteArray resp = handleModbusRequest(req);
    if (!resp.isEmpty()) {
        emitResponseWithFaults(resp);
    }
    return true;
}

// =========================================================================
// 主请求入口：地址校验(含广播0x00与保留段0xF8~0xFF) → CRC校验 → 功能码分发
// =========================================================================
QByteArray VirtualEmsSlave::handleModbusRequest(const QByteArray& req) {
    if (req.size() < 8) return {};

    const auto* bytes = reinterpret_cast<const uint8_t*>(req.constData());
    const uint8_t addr = bytes[0];

    // 1. 协议字段1：0xF8~0xFF 为官方保留非法地址，直接丢弃
    if (addr >= 0xF8) return {};

    // 2. 判定广播 (0x00) 或本机单播 (m_slaveAddr)
    const bool isBroadcast = (addr == 0x00);
    if (!isBroadcast && addr != m_slaveAddr) {
        return {}; // 发给总线上其他从站的帧，忽略
    }

    // 3. CRC-16 校验（失败必须静默丢弃，不得回异常帧）
    if (!vpp::verifyModbusCrc16(bytes, static_cast<std::size_t>(req.size()))) {
        return {};
    }

    const uint8_t func = bytes[1];
    switch (func) {
    case 0x03: // 读保持寄存器（不允许广播读）
        if (isBroadcast) return {};
        return handleReadHolding(req);

    case 0x06: // 写单个保持寄存器（遥控 YK / 单点遥调 YT）
        return handleWriteSingle(req, isBroadcast);

    case 0x10: // 写多个保持寄存器（批量遥调 YT）
        return handleWriteMultiple(req, isBroadcast);

    default:
        // 包含 0x04(1号储能柜不开放)、0x01/0x02/0x05/0x0F 等：
        // 广播不回包；单播回复 0x01 (Illegal Function)，例如 01 84 01 82 C0
        return isBroadcast ? QByteArray{}
                           : buildExceptionFrame(func, ExceptionCode::ILLEGAL_FUNCTION);
    }
}

// =========================================================================
// 功能码 0x03：读保持寄存器（对齐文档 3.1 节 & 帧 1~3）
// =========================================================================
QByteArray VirtualEmsSlave::handleReadHolding(const QByteArray& req) {
    if (req.size() != 8) return {};

    const auto* bytes = reinterpret_cast<const uint8_t*>(req.constData());
    const uint16_t start = readU16BE(&bytes[2]);
    const uint16_t count = readU16BE(&bytes[4]);

    // 合法数量 1 ~ 125 (0x0001 ~ 0x007D)
    if (count == 0 || count > 125) {
        return buildExceptionFrame(0x03, ExceptionCode::ILLEGAL_VALUE);
    }

    // 检查所有请求地址是否均存在于 10 点点表中（如 0x0999 返回 0x02）
    for (uint16_t i = 0; i < count; ++i) {
        const uint16_t regAddr = static_cast<uint16_t>(start + i);
        if (!m_regs.contains(regAddr)) {
            return buildExceptionFrame(0x03, ExceptionCode::ILLEGAL_ADDRESS);
        }
    }

    QByteArray resp;
    resp.reserve(5 + count * 2);
    resp.append(static_cast<char>(m_slaveAddr));
    resp.append(static_cast<char>(0x03));
    resp.append(static_cast<char>(count * 2));
    for (uint16_t i = 0; i < count; ++i) {
        appendU16BE(resp, m_regs.value(static_cast<uint16_t>(start + i)));
    }
    appendCrc(resp);
    return resp;
}

// =========================================================================
// 功能码 0x06：写单个保持寄存器（对齐文档 3.2 节 & 帧 7~9 & 帧 13 广播急停）
// =========================================================================
QByteArray VirtualEmsSlave::handleWriteSingle(const QByteArray& req, bool isBroadcast) {
    if (req.size() != 8) return {};

    if (m_faults.deviceBusy) {
        return isBroadcast ? QByteArray{}
                           : buildExceptionFrame(0x06, ExceptionCode::DEVICE_BUSY);
    }

    const auto* bytes = reinterpret_cast<const uint8_t*>(req.constData());
    const uint16_t addr   = readU16BE(&bytes[2]);
    const uint16_t rawVal = readU16BE(&bytes[4]);

    const uint8_t err = validateWriteRegister(addr, rawVal);
    if (err != 0) {
        return isBroadcast ? QByteArray{} : buildExceptionFrame(0x06, err);
    }

    applyWriteRegister(addr, rawVal);
    syncPhysicsToRegisters();

    // 广播帧执行但不回复（帧 13）；单播原样回显 8 字节（帧 8）
    return isBroadcast ? QByteArray{} : req;
}

// =========================================================================
// 功能码 0x10：写多个保持寄存器（对齐文档 3.3 节 & 帧 10~12，两阶段原子写入）
// =========================================================================
QByteArray VirtualEmsSlave::handleWriteMultiple(const QByteArray& req, bool isBroadcast) {
    if (req.size() < 9) return {};

    if (m_faults.deviceBusy) {
        // 对齐帧 12：01 90 06 CC 02
        return isBroadcast ? QByteArray{}
                           : buildExceptionFrame(0x10, ExceptionCode::DEVICE_BUSY);
    }

    const auto* bytes = reinterpret_cast<const uint8_t*>(req.constData());
    const uint16_t start     = readU16BE(&bytes[2]);
    const uint16_t count     = readU16BE(&bytes[4]);
    const uint8_t  byteCount = bytes[6];

    // 合法数量 1 ~ 123 (0x0001 ~ 0x007B)，且 ByteCount 恒等于 2 × RegCount
    if (count == 0 || count > 123 || byteCount != count * 2) {
        return isBroadcast ? QByteArray{}
                           : buildExceptionFrame(0x10, ExceptionCode::ILLEGAL_VALUE);
    }
    // 变长总长度必须严格等于 9 + ByteCount
    if (req.size() != 9 + byteCount) {
        return {};
    }

    // 阶段 1：逐项全量校验，任一失败则整体回滚（不污染任何寄存器）
    QVector<QPair<uint16_t, uint16_t>> ops;
    ops.reserve(count);
    for (uint16_t i = 0; i < count; ++i) {
        const uint16_t addr = static_cast<uint16_t>(start + i);
        const uint16_t val  = readU16BE(&bytes[7 + i * 2]);
        const uint8_t err   = validateWriteRegister(addr, val);
        if (err != 0) {
            return isBroadcast ? QByteArray{} : buildExceptionFrame(0x10, err);
        }
        ops.append({addr, val});
    }

    // 阶段 2：全部合法后原子生效
    for (const auto& op : ops) {
        applyWriteRegister(op.first, op.second);
    }
    syncPhysicsToRegisters();

    if (isBroadcast) return {};

    // 正常响应固定 8 字节（帧 11）：Addr + 0x10 + StartAddr + RegCount + CRC
    QByteArray resp;
    resp.reserve(8);
    resp.append(static_cast<char>(m_slaveAddr));
    resp.append(static_cast<char>(0x10));
    appendU16BE(resp, start);
    appendU16BE(resp, count);
    appendCrc(resp);
    return resp;
}

// =========================================================================
// 写入合法性与设备保护闭锁校验（返回 0=通过，否则返回 0x02/0x03/0x04）
// =========================================================================
uint8_t VirtualEmsSlave::validateWriteRegister(uint16_t addr, uint16_t rawVal) const {
    if (addr == RegAddr::CTRL_COMMAND) {
        // 0x00C8 合法命令：0~4，其余返回 0x03
        if (rawVal > static_cast<uint16_t>(ControlCmd::EmergencyStop)) {
            return ExceptionCode::ILLEGAL_VALUE;
        }
        // 启动并网前必须确保无硬件/过温/急停闭锁
        if (rawVal == static_cast<uint16_t>(ControlCmd::StartGrid) && isHardwareLocked()) {
            return ExceptionCode::DEVICE_FAILURE;
        }
        return 0;
    }

    if (addr == RegAddr::TARGET_POWER_KW) {
        const int16_t kw = static_cast<int16_t>(rawVal);
        // 超出 [-2000, +2000] → 0x03 (对齐帧 9: 01 86 03 02 61)
        if (kw < -2000 || kw > 2000) {
            return ExceptionCode::ILLEGAL_VALUE;
        }
        // 0 kW（热备用）在非硬件故障/非急停时允许下发
        if (kw == 0) {
            return isHardwareLocked() ? ExceptionCode::DEVICE_FAILURE : 0;
        }
        // 非零充放电：未运行或硬件闭锁 → 0x04 (对齐帧 9: 01 86 04 43 A3)
        if (!m_running || isHardwareLocked()) {
            return ExceptionCode::DEVICE_FAILURE;
        }
        // 文档 3.2 情况B：放电(+kw)遇 SOC≤10% 禁放，充电(-kw)遇 SOC≥90% 禁充 → 0x04
        if (kw > 0 && m_soc <= 10.0) {
            return ExceptionCode::DEVICE_FAILURE;
        }
        if (kw < 0 && m_soc >= 90.0) {
            return ExceptionCode::DEVICE_FAILURE;
        }
        return 0;
    }

    if (addr == RegAddr::WORK_MODE) {
        // 0x012D 合法模式：0=本地待机, 1=恒功率PQ, 2=VPP计划跟踪
        if (rawVal > static_cast<uint16_t>(WorkMode::VppSchedule)) {
            return ExceptionCode::ILLEGAL_VALUE;
        }
        return 0;
    }

    // 其余地址（包括 0x0000~0x0005 只读遥测、0x0064 只读遥信及不存在地址）→ 0x02
    return ExceptionCode::ILLEGAL_ADDRESS;
}

void VirtualEmsSlave::applyWriteRegister(uint16_t addr, uint16_t rawVal) {
    if (addr == RegAddr::CTRL_COMMAND) {
        m_lastCmd = rawVal;
        switch (static_cast<ControlCmd>(rawVal)) {
        case ControlCmd::Idle:
            break;
        case ControlCmd::StartGrid:
            m_running = true;
            m_gridTied = true;
            break;
        case ControlCmd::Stop:
            m_running = false;
            m_gridTied = false;
            m_targetKw = 0.0;
            break;
        case ControlCmd::ResetFault:
            // 文档 3.2：清除可恢复锁存告警位 (Bit3~Bit6)，若故障源已解除则同步清除
            if (!m_faults.overTempFault) {
                m_overTempLatched = false;
                m_tempC = 29.0;
            }
            if (!m_faults.pcsHardwareFault) {
                m_pcsFaultLatched = false;
            }
            m_epoActive = false;
            break;
        case ControlCmd::EmergencyStop:
            // 立即切断功率与接触器，置位 Bit7 EPO
            m_epoActive = true;
            m_running = false;
            m_gridTied = false;
            m_targetKw = 0.0;
            m_actualKw = 0.0;
            break;
        }
    } else if (addr == RegAddr::TARGET_POWER_KW) {
        m_targetKw = static_cast<double>(static_cast<int16_t>(rawVal));
    } else if (addr == RegAddr::WORK_MODE) {
        m_workMode = rawVal;
        if (m_workMode == static_cast<uint16_t>(WorkMode::LocalStandby)) {
            m_targetKw = 0.0;
        }
    }
}

bool VirtualEmsSlave::isHardwareLocked() const {
    return m_overTempLatched || m_pcsFaultLatched || m_epoActive || m_faults.overTempFault || m_faults.pcsHardwareFault;
}

QByteArray VirtualEmsSlave::buildExceptionFrame(uint8_t func, uint8_t excCode) const {
    QByteArray resp;
    resp.reserve(5);
    resp.append(static_cast<char>(m_slaveAddr));
    resp.append(static_cast<char>(func | 0x80));
    resp.append(static_cast<char>(excCode));
    appendCrc(resp);
    return resp;
}

void VirtualEmsSlave::emitResponseWithFaults(QByteArray resp) {
    // 故障注入 2：篡改最后一个 CRC 字节
    if (m_faults.corruptCrc && !resp.isEmpty()) {
        resp[resp.size() - 1] = resp[resp.size() - 1] ^ static_cast<char>(0x01);
    }

    // 故障注入 3：将一帧拆成 3 段间隔发送，检验 RingBuffer 断帧拼接
    if (m_faults.splitFrames && resp.size() >= 6) {
        const QByteArray p1 = resp.left(3);
        const QByteArray p2 = resp.mid(3, 3);
        const QByteArray p3 = resp.mid(6);
        QTimer::singleShot(10, this, [this, p1]() { if (m_opened) emit bytesReceived(p1); });
        QTimer::singleShot(25, this, [this, p2]() { if (m_opened) emit bytesReceived(p2); });
        QTimer::singleShot(40, this, [this, p3]() { if (m_opened) emit bytesReceived(p3); });
        return;
    }

    // 正常情况：模拟 15ms 串口传输延迟
    QTimer::singleShot(15, this, [this, resp]() {
        if (m_opened) emit bytesReceived(resp);
    });
}

void VirtualEmsSlave::onPhysicsTick() {
    const double cmdKw = (m_running && !isHardwareLocked()) ? m_targetKw : 0.0;
    m_actualKw += (cmdKw - m_actualKw) * 0.4;
    if (qAbs(m_actualKw) < 0.5 && qAbs(cmdKw) < 0.5) m_actualKw = 0.0;

    // SOC 能量积分：额定 4000 kWh，步长 0.1s × 加速倍率
    const double dtHours = (0.1 / 3600.0) * m_simSpeed;
    double nextSoc = m_soc - (m_actualKw * dtHours / 4000.0) * 100.0;

    // SOC 保护边界 [10%, 90%]
    if (nextSoc <= 10.0 && m_actualKw > 0.0) {
        nextSoc = 10.0;
        m_actualKw = 0.0;
        m_targetKw = 0.0;
    } else if (nextSoc >= 90.0 && m_actualKw < 0.0) {
        nextSoc = 90.0;
        m_actualKw = 0.0;
        m_targetKw = 0.0;
    }
    m_soc = nextSoc;

    if (!m_faults.overTempFault) {
        const double targetTemp = 26.0 + (qAbs(m_actualKw) / 2000.0) * 12.0;
        m_tempC += (targetTemp - m_tempC) * 0.05;
    }
    syncPhysicsToRegisters();
}

void VirtualEmsSlave::syncPhysicsToRegisters() {
    // 电池总压随放电轻微压降 (额定 ~750V)
    const double voltage = 750.0 - (m_actualKw / 2000.0) * 20.0;
    const double current = (m_actualKw * 1000.0) / voltage;

    // 1. 遥测 6 点 (0x0000 ~ 0x0005)
    m_regs[RegAddr::BATTERY_VOLTAGE] = static_cast<uint16_t>(qRound(voltage * 10.0));
    m_regs[RegAddr::BATTERY_CURRENT] = static_cast<uint16_t>(static_cast<int16_t>(qRound(current * 10.0)));
    m_regs[RegAddr::SOC_PERMILLE]    = static_cast<uint16_t>(qRound(m_soc * 10.0));
    m_regs[RegAddr::MAX_TEMP_TENTH]  = static_cast<uint16_t>(static_cast<int16_t>(qRound(m_tempC * 10.0)));
    m_regs[RegAddr::PCS_ACTIVE_KW]   = static_cast<uint16_t>(static_cast<int16_t>(qRound(m_actualKw)));
    m_regs[RegAddr::SOH_PERMILLE]    = static_cast<uint16_t>(qRound(m_soh * 10.0));

    // 2. 遥信状态字 (0x0064, Bit0 ~ Bit7)
    uint16_t status = 0;
    if (m_running)  status |= StatusBit::RUNNING;
    if (m_gridTied) status |= StatusBit::GRID_TIED;
    if (m_workMode != static_cast<uint16_t>(WorkMode::LocalStandby)) status |= StatusBit::REMOTE_MODE;
    if (m_overTempLatched || m_faults.overTempFault || m_tempC >= 60.0) status |= StatusBit::OVER_TEMP_ALM;
    if (m_soc >= 90.0) status |= StatusBit::SOC_HIGH_ALM;
    if (m_soc <= 10.0) status |= StatusBit::SOC_LOW_ALM;
    if (m_pcsFaultLatched || m_faults.pcsHardwareFault) status |= StatusBit::PCS_FAULT;
    if (m_epoActive) status |= StatusBit::EPO_ACTIVE;
    m_regs[RegAddr::STATUS_WORD] = status;

    // 3. 遥控 / 遥调可读回寄存器 (0x00C8, 0x012C, 0x012D)
    m_regs[RegAddr::CTRL_COMMAND]    = m_lastCmd;
    m_regs[RegAddr::TARGET_POWER_KW] = static_cast<uint16_t>(static_cast<int16_t>(qRound(m_targetKw)));
    m_regs[RegAddr::WORK_MODE]       = m_workMode;
}

} // namespace vpp