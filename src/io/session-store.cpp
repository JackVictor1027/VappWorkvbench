#include "session-store.h"
#include "history-store.h"

#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDateTime>
#include <limits>
#include <cmath>

namespace vpp {

namespace {

constexpr int kSessionVersion = 1;

// 落盘用英文键，避免将来调整界面文案导致旧会话读不回来
QString stateKey(TaskState ts)
{
    switch (ts) {
    case TaskState::Empty:     return QStringLiteral("Empty");
    case TaskState::Loading:   return QStringLiteral("Ready");   // 瞬态状态不落盘
    case TaskState::Ready:     return QStringLiteral("Ready");
    case TaskState::Confirmed: return QStringLiteral("Confirmed");
    case TaskState::Saved:     return QStringLiteral("Saved");
    case TaskState::Error:     return QStringLiteral("Error");
    }
    return QStringLiteral("Empty");
}

TaskState keyState(const QString &key)
{
    if (key == QLatin1String("Ready"))     return TaskState::Ready;
    if (key == QLatin1String("Confirmed")) return TaskState::Confirmed;
    if (key == QLatin1String("Saved"))     return TaskState::Saved;
    if (key == QLatin1String("Error"))     return TaskState::Error;
    return TaskState::Empty;
}

// NaN 必须落成 null，不能用 0 冒充缺失值
QJsonValue numberOrNull(double v)
{
    return std::isnan(v) ? QJsonValue() : QJsonValue(v);
}

double nullToNan(const QJsonValue &v)
{
    return (v.isNull() || v.isUndefined())
               ? std::numeric_limits<double>::quiet_NaN()
               : v.toDouble();
}

} // namespace

QString SessionStore::sessionPath()
{
    return QDir(HistoryStore::dataDirectory()).filePath(QStringLiteral("session.state"));
}

QString SessionStore::save(const PlanData &plan, TaskState state,
                           const QString &recordId, bool readOnly)
{
    QJsonObject planObj;
    planObj.insert(QStringLiteral("scene"), sceneToString(plan.scene));
    planObj.insert(QStringLiteral("strategy"), strategyToString(plan.strategy));
    planObj.insert(QStringLiteral("sampleDate"), plan.sampleDate);
    planObj.insert(QStringLiteral("baselineCost"), plan.baselineCost);
    planObj.insert(QStringLiteral("currentCost"), plan.currentCost);
    planObj.insert(QStringLiteral("saving"), plan.saving);
    planObj.insert(QStringLiteral("confirmed"), plan.confirmed);
    planObj.insert(QStringLiteral("saved"), plan.saved);
    planObj.insert(QStringLiteral("savedAt"), plan.savedAt);
    planObj.insert(QStringLiteral("samplePlanLoaded"), plan.samplePlanLoaded);

    // 同时保存“基线功率”（存在 points 里）与“策略购电功率”（currentPower），
    // 恢复时直接复用，不再重算，避免浮点差异让费用数字对不上。
    QJsonArray points;
    for (const SamplePoint &p : plan.points) {
        QJsonObject item;
        item.insert(QStringLiteral("hour"), p.hour);
        item.insert(QStringLiteral("price"), numberOrNull(p.price));
        item.insert(QStringLiteral("baselinePower"), p.baselinePower);
        points.append(item);
    }
    planObj.insert(QStringLiteral("points"), points);

    QJsonArray currentPower;
    for (double v : plan.currentPower) {
        currentPower.append(numberOrNull(v));
    }
    planObj.insert(QStringLiteral("currentPower"), currentPower);

    QJsonObject root;
    root.insert(QStringLiteral("version"), kSessionVersion);
    root.insert(QStringLiteral("savedAt"),
                QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    root.insert(QStringLiteral("taskState"), stateKey(state));
    root.insert(QStringLiteral("recordId"), recordId);
    root.insert(QStringLiteral("readOnly"), readOnly);
    root.insert(QStringLiteral("plan"), planObj);

    QDir().mkpath(HistoryStore::dataDirectory());

    QSaveFile file(sessionPath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return QStringLiteral("无法创建会话文件：%1").arg(file.errorString());
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        return QStringLiteral("无法写入会话文件：%1").arg(file.errorString());
    }
    return QString();
}

SessionSnapshot SessionStore::load()
{
    SessionSnapshot snap;

    QFile file(sessionPath());
    if (!file.exists()) {
        snap.error = QStringLiteral("没有上次会话记录");
        return snap;
    }
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        snap.error = QStringLiteral("会话文件无法打开：%1").arg(file.errorString());
        return snap;
    }

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        snap.error = QStringLiteral("会话文件已损坏");
        return snap;
    }

    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("version")).toInt() != kSessionVersion) {
        snap.error = QStringLiteral("会话文件版本不支持");
        return snap;
    }

    const QJsonObject planObj = root.value(QStringLiteral("plan")).toObject();
    PlanData plan;
    plan.scene            = stringToScene(planObj.value(QStringLiteral("scene")).toString());
    plan.strategy         = stringToStrategy(planObj.value(QStringLiteral("strategy")).toString());
    plan.sampleDate       = planObj.value(QStringLiteral("sampleDate")).toString();
    plan.baselineCost     = planObj.value(QStringLiteral("baselineCost")).toDouble();
    plan.currentCost      = planObj.value(QStringLiteral("currentCost")).toDouble();
    plan.saving           = planObj.value(QStringLiteral("saving")).toDouble();
    plan.confirmed        = planObj.value(QStringLiteral("confirmed")).toBool();
    plan.saved            = planObj.value(QStringLiteral("saved")).toBool();
    plan.savedAt          = planObj.value(QStringLiteral("savedAt")).toString();
    plan.samplePlanLoaded = planObj.value(QStringLiteral("samplePlanLoaded")).toBool(true);

    const QJsonArray pointArray = planObj.value(QStringLiteral("points")).toArray();
    plan.points.reserve(pointArray.size());
    for (const auto &v : pointArray) {
        const QJsonObject item = v.toObject();
        SamplePoint p;
        p.hour          = item.value(QStringLiteral("hour")).toInt();
        p.price         = nullToNan(item.value(QStringLiteral("price")));
        p.baselinePower = item.value(QStringLiteral("baselinePower")).toDouble();
        plan.points.append(p);
    }

    const QJsonArray powerArray = planObj.value(QStringLiteral("currentPower")).toArray();
    plan.currentPower.reserve(powerArray.size());
    for (const auto &v : powerArray) {
        plan.currentPower.append(nullToNan(v));
    }

    snap.valid     = true;
    snap.plan      = plan;
    snap.taskState = keyState(root.value(QStringLiteral("taskState")).toString());
    snap.recordId  = root.value(QStringLiteral("recordId")).toString();
    snap.readOnly  = root.value(QStringLiteral("readOnly")).toBool();
    snap.savedAt   = root.value(QStringLiteral("savedAt")).toString();
    return snap;
}

QString SessionStore::clear()
{
    const QString path = sessionPath();
    if (QFile::exists(path) && !QFile::remove(path)) {
        return QStringLiteral("无法删除会话文件：%1").arg(path);
    }
    return QString();
}

}
