#include "appstate.h"

#include "../io/session-store.h"

namespace vpp {


AppState* AppState::getInstance()
{
    static AppState inst;
    return &inst;
}

AppState::AppState(QObject *parent)
    : QObject(parent){}

void AppState::loadSamplePlanData()
{
    m_planData = MockDataService::buildPlan(Scene::NormalDay,Strategy::NoAdjust);
    emit onPlanDataChanged();

}

void AppState::updateSamplePlanData()
{
    m_planData = MockDataService::buildPlan(m_currentState,m_currentStrategy);
    // 重新生成数据即离开"历史快照只读查看"
    m_readOnlyPlan = false;
}

void AppState::setScene(Scene s)
{
    m_currentState = s;
    updateSamplePlanData();
    // 切场景即清空工作区，回到"未载入"：旧方案的费用、确认状态、记录编号都不再有效，
    // 需要用户重新点「载入演示方案」才会进入就绪。
    m_taskState = TaskState::Empty;
    m_recordID.clear();
    m_readOnlyPlan = false;
    emit onPlanDataChanged();
    emit onTaskStateChanged();
}

void AppState::setStrategy(Strategy s)
{
    m_currentStrategy = s;
    updateSamplePlanData();
    emit onPlanDataChanged();
}

void AppState::setTaskState(TaskState ts)
{
    m_taskState = ts;
    emit onTaskStateChanged();
}

bool AppState::restoreSession()
{
    const SessionSnapshot snap = SessionStore::load();
    if (!snap.valid) {
        return false;
    }

    m_planData       = snap.plan;
    m_currentState   = snap.plan.scene;
    m_currentStrategy = snap.plan.strategy;
    m_recordID       = snap.recordId;
    m_readOnlyPlan   = snap.readOnly;
    m_taskState      = snap.taskState;
    m_isFisrtDisplay = !snap.plan.points.isEmpty();
    m_sessionRestored = true;

    // 没有点位就没有可恢复的工作区，退回"未载入"，避免出现空曲线配已确认状态
    if (m_planData.points.isEmpty()) {
        m_taskState = TaskState::Empty;
        m_recordID.clear();
        m_readOnlyPlan = false;
        m_planData.confirmed = false;
    }

    // 页面在构造时已连接好槽，这里直接广播即可完成首屏渲染
    emit onPlanDataChanged();
    emit onTaskStateChanged();
    return true;
}

QString AppState::saveSession()
{
    return SessionStore::save(m_planData, m_taskState, m_recordID, m_readOnlyPlan);
}

void AppState::clearWorkSpace()
{
    m_planData.points.clear();
    m_currentStrategy = Strategy::NoAdjust;
    m_taskState = TaskState::Empty;
    m_recordID = QString();
    m_taskState = TaskState::Empty;
    m_readOnlyPlan = false;
    emit onTaskStateChanged();
    emit onPlanDataChanged();
}

QString AppState::confirmAndPlan(bool is_confirmed)
{
    // 只改确认标志：重建会生成新对象、把 confirmed 冲回 false
    m_planData.confirmed=is_confirmed;
    m_taskState = TaskState::Confirmed;
    // emit onPlanDataChanged();
    emit onTaskStateChanged();
    // 错误原因先留白
    // 写入历史文件
    const auto &plan = m_planData;

    HistoryRecord record;
    record.version = 1;
    record.recordId = HistoryStore::makeRecordId();
    record.savedAt = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    record.scene = sceneToString(plan.scene);
    record.strategy = strategyToString(plan.strategy);
    record.sampleDate = plan.sampleDate;
    record.currentCost = plan.currentCost;
    record.saved = true;
    m_planData.savedAt = record.savedAt;
    record.confirmed = true;
    record.points = plan.points;

    // 先写入历史文件，成功后才关闭弹窗并标记已确认
    const QString error = HistoryStore::makeRecord(record);
    if (!error.isEmpty()) {
        return error;  // 失败时留在原状态并提示原因
    }

    m_recordID= record.recordId;
    markConfirmed();
    return QString();
}

void AppState::markConfirmed()
{
    m_taskState = TaskState::Confirmed;
    emit onTaskStateChanged();
    // emit onPlanDataChanged();
}

void AppState::loadRecordToWorkSpace(const HistoryRecord& record)
{
    clearWorkSpace();
    m_recordID = record.recordId;
    m_currentState = stringToScene(record.scene);
    m_currentStrategy = stringToStrategy(record.strategy);
    m_planData.scene = stringToScene(record.scene);
    m_planData.strategy = stringToStrategy(record.strategy);

    // resize 而不是 reserve：reserve 不改变 size，下面按下标写入会越界
    const int n = record.points.size();
    m_planData.currentPower.resize(n);
    QVector<double> baselinePower(n);
    for (int i = 0; i < n; ++i) {
        const auto &p = record.points[i];
        m_planData.currentPower[i] = MockDataService::getStrategyPower(m_currentStrategy, p);
        baselinePower[i] = MockDataService::getStrategyPower(Strategy::NoAdjust, p);
    }
    m_planData.currentCost  = record.currentCost;                                  // 以记录保存值为准
    m_planData.baselineCost = MockDataService::computeCost(record.points, baselinePower);
    m_planData.saving       = m_planData.baselineCost - m_planData.currentCost;    // 差额 = 基线 - 当前

    m_planData.confirmed = record.confirmed;
    m_planData.currentCost = record.currentCost;
    m_planData.points = record.points;
    m_planData.sampleDate = record.sampleDate;
    m_planData.saved = record.saved;

    m_planData.samplePlanLoaded = true;
    m_taskState = TaskState::Ready; // 就绪，但配合 m_readOnlyPlan 锁定编辑
    m_readOnlyPlan = true;          // 历史快照：只读查看
    emit readOnlyCurrentPlan();
    emit onTaskStateChanged();
    emit onPlanDataChanged();
}

}
