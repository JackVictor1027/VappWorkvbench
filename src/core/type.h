#ifndef TYPE_H
#define TYPE_H

#include<QString>
#include<QVector>
namespace vpp {

// 任务状态：状态决定按钮是否可用（文档第 6 章）
enum class TaskState {
    Empty,
    Loading,
    Ready,
    Confirmed,
    Saved,
    Error
};

QString taskStateToString(TaskState ts);

enum class Scene{ // 场景
    NormalDay,      // 正常日
    EveningPeak,    // 晚高峰
    DataError,      // 数据异常
};
Scene stringToScene(QString s);
QString sceneToString(Scene s);

enum class Strategy{ // 策略
    NoAdjust,       // 不调节
    Storage,        // 储能样例
    Combine,        // 储能与负荷样例
};
Strategy stringToStrategy(QString s);
QString strategyToString(Strategy s);

// 一个时段的样例数据
// price / power 缺失表示为NaN，不能用0代替
struct SamplePoint
{
    SamplePoint(int h,double p,double bp) {hour=h;price=p;baselinePower=bp;};
    SamplePoint(){};
    int hour;
    double price; // 每MWh需多少钱,NaN表示缺失
    double baselinePower; // 基线净购电功率,MW

};

// 一个场景下的全部案例数据
struct SceneData{
    // SceneData(const Scene& s,const QString& d,const QVector<SamplePoint>& ps){scene=s;date=d;points=ps;}
    Scene scene;
    QString date = QStringLiteral("2026-10-08");
    QVector<SamplePoint> points;
};

// 完整的方案
struct PlanData
{
    PlanData() {}
    Scene scene = Scene::NormalDay;
    Strategy strategy = Strategy::NoAdjust;
    QString sampleDate;
    QVector<SamplePoint> points;
    QVector<double> currentPower;   // 应用策略后的购电功率(MW)，与points对齐，缺失为NaN

    double baselineCost = 0.0;      // 样例基线（元）
    double currentCost = 0.0;       // 样例购电费用（元）—— 基准购电+特殊策略购电总和
    // 差额等于不调节费用减去当前费用，不含损耗、折旧和其他费用
    double saving = 0.0;            // 差额 = 基线 - 当前 （元）

    bool confirmed = false;     // 当前方案是否已确认，默认为不确认
    bool saved = false; // 当前方案是否已保存，默认为未保存
    QString savedAt = {};// 当且仅当saved为true的时候，savedAt不为空
    bool samplePlanLoaded = true;     // 演示方案是否已载入
};

// 历史记录：写入 JSON 的最小完整字段集
struct HistoryRecord {
    QString error = QString(); // 历史记录文件是否已损坏，这个状态信息只放在内存，不放入磁盘
    int version = 1;
    QString fileName;       // 文件名称
    QString recordId;      // 唯一记录编号
    QString savedAt;       // 保存时间
    QString scene = sceneToString(Scene::NormalDay);
    QString strategy = strategyToString(Strategy::NoAdjust);
    QString sampleDate;
    double currentCost = 0.0;
    bool confirmed = false;
    bool saved = false;
    QVector<SamplePoint> points;  // 完整曲线
};

struct LoadResult {
    bool ok = false;
    QString error;              // 文件损坏时给出读取失败原因
    QVector<HistoryRecord> records;
};

}

#endif // TYPE_H
