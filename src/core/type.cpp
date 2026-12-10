#include "Type.h"

namespace vpp{

QString taskStateToString(TaskState ts)
{
    QString taskState;
    switch (ts) {
    case TaskState::Empty:     taskState = "空";break;
    case TaskState::Loading:   taskState = "载入中";break;
    case TaskState::Ready:     taskState = "就绪";break;
    case TaskState::Confirmed: taskState = "已确认";break;
    case TaskState::Saved:     taskState = "已保存";break;
    case TaskState::Error:     taskState = "错误";break;
    }
    return taskState;
}

QString sceneToString(Scene s)
{
    QString scene;
    switch (s) {
    case Scene::NormalDay:
        scene = "正常日";
        break;
    case Scene::EveningPeak:
        scene = "晚高峰";
        break;
    case Scene::DataError:
        scene = "数据异常";
    default:
        break;
    }
    return scene;
}

Scene stringToScene(QString s)
{
    if (s == "晚高峰") {
        return Scene::EveningPeak;
    }
    if (s == "数据异常") {
        return Scene::DataError;
    }
    return Scene::NormalDay;
}

QString strategyToString(Strategy s)
{
    QString strategy;
    switch (s) {
    case Strategy::NoAdjust:
        strategy = "不调节";
        break;
    case Strategy::Storage:
        strategy = "储能样例";
        break;
    case Strategy::Combine:
        strategy = "联合样例";
    default:
        break;
    }
    return strategy;
}

Strategy stringToStrategy(QString s)
{
    if(s == "不调节"){
        return Strategy::NoAdjust;
    }else if(s == "储能样例"){
        return Strategy::Storage;
    } return Strategy::Combine;//联合样例
}
}