#ifndef APPSTATE_H
#define APPSTATE_H

#include <QObject>
#include <QDateTime>
#include "../services/mockdata-service.h"
#include "../io/history-store.h"

namespace vpp{

class AppState : public QObject
{
    Q_OBJECT
public:
    static AppState* getInstance();
    void loadSamplePlanData();
    void updateSamplePlanData();
    void setScene(Scene s);
    void setStrategy(Strategy s);
    void setTaskState(TaskState ts);
    void clearWorkSpace();
    QString confirmAndPlan(bool is_confirmed);
    void markConfirmed();
    void loadRecordToWorkSpace(const HistoryRecord& record);

    // 会话恢复/保存：程序启动时读回上次退出时的工作区，退出时原子写回
    bool restoreSession();
    QString saveSession();
    bool m_sessionRestored = false;  // 本次启动是否成功恢复了上次会话

    // 是否已经演示了第一次示例数据
    bool m_isFisrtDisplay = false; // 曲线图初次默认为无数据显示
    bool m_readOnlyPlan = false;   // 当前工作区是否为"历史快照只读查看"
    TaskState m_taskState = TaskState::Empty;//当前任务状态
    QString m_recordID = QString();         // 当前已确认/已选中的方案记录，默认为空
    PlanData m_planData;
    // 必须与planData对齐
    Scene m_currentState = Scene::NormalDay; // 默认为正常日
    Strategy m_currentStrategy = Strategy::NoAdjust; // 默认为不调节
    quint64 m_loadToken = 0;

private:
    explicit AppState(QObject *parent = nullptr);
signals:
    void onPlanDataChanged();// 全局状态的每一次更改，都要广播给其他页面
    void onTaskStateChanged();
    void readOnlyCurrentPlan();
};

}

#endif // APPSTATE_H
