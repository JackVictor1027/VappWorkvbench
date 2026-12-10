#include "history-store.h"

#include <algorithm>
#include <QSet>

namespace vpp
{

HistoryStore::HistoryStore()
{

}

LoadResult HistoryStore::loadAll()
{
    LoadResult loadResult;
    const QString dirPath = dataDirectory();
    QDir dir(dirPath);
    if (!dir.exists()){
        loadResult.error = "文件路径错误";
        loadResult.ok = false;
        return loadResult;
    }
    QStringList jsonFiles = dir.entryList(QStringList() << "*.json",
                                          QDir::Files | QDir::NoDotAndDotDot);
    // 在实际文件夹里，每一个文件夹默认有.(当前目录）和..(上级目录)这两个特殊条目

    for (const QString &fileName : jsonFiles) {
        HistoryRecord historyRecord;
        QFile file(dir.filePath(fileName));

        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)){
            // 历史记录仅为可读
            historyRecord.error = "文件无法打开";
            loadResult.records.append(historyRecord);
            continue;
        }
        QJsonParseError parseError;
        QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
        if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
            historyRecord.error = "历史文件已损坏，无法读取。可通过设置中的「清空演示记录」恢复。";
            qWarning() << fileName << "读取失败：" << parseError.errorString();
            loadResult.records.append(historyRecord);
            continue;
        }

        if (doc.isObject()) {
            const QJsonObject item = doc.object();
            // 文件名以磁盘上的真实文件为准：JSON 里的 fileName 是写入时记下的，
            // 文件被复制/改名后它会指向别的文件，删除时就会删错。
            historyRecord.fileName = fileName;
            historyRecord.recordId = item.value(QStringLiteral("recordId")).toString();
            historyRecord.confirmed = item.value(QStringLiteral("confirmed")).toBool();
            historyRecord.currentCost = item.value(QStringLiteral("currentCost")).toDouble();
            historyRecord.error = QString(); // 给予空串，表示读取正常
            parsePointsFromJson(item.value(QStringLiteral("points")).toArray(),historyRecord);
            historyRecord.sampleDate = item.value(QStringLiteral("sampleDate")).toString();

            historyRecord.savedAt = item.value(QStringLiteral("savedAt")).toString();
            historyRecord.saved = item.value(QStringLiteral("saved")).toString()=="true"?true:false;

            historyRecord.scene = item.value(QStringLiteral("scene")).toString();
            historyRecord.strategy = item.value(QStringLiteral("strategy")).toString();
            historyRecord.version = item.value(QStringLiteral("version")).toInt();
            // 载入到loadResult内存中
            loadResult.records.append(historyRecord);
        }
    }
    // 保存顺序倒序：最新的记录在最前面
    // savedAt 为 "yyyy-MM-dd HH:mm:ss" 零填充格式，字符串比较等价于时间比较
    std::stable_sort(loadResult.records.begin(), loadResult.records.end(),
                     [](const HistoryRecord &a, const HistoryRecord &b){
                         if (a.savedAt.isEmpty() != b.savedAt.isEmpty())
                             return b.savedAt.isEmpty();   // 有保存时间的排在前面
                         return a.savedAt > b.savedAt;     // 同一类内按时间降序
                     });

    // 同一个方案可能被另存/复制成多个文件（文件名不同、recordId 相同），
    // 列表里只保留一条，否则历史页会出现重复记录。
    // 上面已按 savedAt 降序排好，因此先出现的就是最新的那条。
    QVector<HistoryRecord> deduped;
    deduped.reserve(loadResult.records.size());
    QSet<QString> seenIds;
    for (const HistoryRecord &r : loadResult.records) {
        if (r.recordId.isEmpty()) {     // 损坏记录没有 id，不能按 id 互相合并
            deduped.append(r);
            continue;
        }
        if (seenIds.contains(r.recordId)) continue;
        seenIds.insert(r.recordId);
        deduped.append(r);
    }
    loadResult.records = deduped;

    loadResult.error = QString();
    loadResult.ok = true;
    return loadResult;
}

QString HistoryStore::exportToJson(const HistoryRecord &record)
{
    QJsonObject item;
    auto r = record;
    if (r.recordId.isEmpty()) r.recordId = makeRecordId();
    item.insert(QStringLiteral("fileName"),r.fileName);
    item.insert(QStringLiteral("recordId"),r.recordId);
    item.insert(QStringLiteral("confirmed"),r.confirmed);
    item.insert(QStringLiteral("currentCost"),r.currentCost);
    item.insert(QStringLiteral("points"),pointsToJson(r.points,stringToStrategy(r.strategy)));
    item.insert(QStringLiteral("sampleDate"),r.sampleDate);
    item.insert(QStringLiteral("scene"),r.scene);
    item.insert(QStringLiteral("strategy"),r.strategy);
    item.insert(QStringLiteral("version"),r.version);

    if(r.saved){
        item.insert(QStringLiteral("savedAt"),r.savedAt);
        item.insert(QStringLiteral("saved"),"true");
    }else{
        item.insert(QStringLiteral("savedAt"),"");
        item.insert(QStringLiteral("saved"),"false");
    }

    return QString::fromUtf8(QJsonDocument(item).toJson(QJsonDocument::Indented));
}

QString HistoryStore::makeRecord(const HistoryRecord &record)
{
    // LoadResult loadResult = load();
    // if(!loadResult.ok){
    //     return loadResult.error; // 返回错误信息
    // }

    // 写入历史文件，保持最新记录在当前所有记录的前面——倒序排列
    // 日志文件形式，每份历史记录单独保存为文件
    // QVector<HistoryRecord> records = loadResult.records;
    // records.prepend(record);
    // auto &snapshot = PlanSnapShot.points;

    // QJsonArray array;
    // for(const auto& r:records){
    QJsonObject item;
    auto r = record;
    if (r.recordId.isEmpty()) r.recordId = makeRecordId();
    item.insert(QStringLiteral("recordId"),r.recordId);
    item.insert(QStringLiteral("fileName"),r.recordId+".json");
    item.insert(QStringLiteral("confirmed"),r.confirmed);
    item.insert(QStringLiteral("currentCost"),r.currentCost);
    item.insert(QStringLiteral("points"),pointsToJson(r.points,stringToStrategy(r.strategy)));
    item.insert(QStringLiteral("sampleDate"),r.sampleDate);
    item.insert(QStringLiteral("scene"),r.scene);
    item.insert(QStringLiteral("strategy"),r.strategy);
    item.insert(QStringLiteral("version"),r.version);

    if(r.saved){
        item.insert(QStringLiteral("savedAt"),r.savedAt);
        item.insert(QStringLiteral("saved"),"true");
    }else{
        item.insert(QStringLiteral("savedAt"),"");
        item.insert(QStringLiteral("saved"),"false");
    }

    //
    // 文件名用 recordId：savedAt 含 ':' 和空格，在 Windows 上是非法文件名
    const QString filePath = QDir(dataDirectory())
                                 .filePath(r.recordId + QStringLiteral(".json"));
    QSaveFile file(filePath);
    if(!file.open(QIODeviceBase::WriteOnly)){
        return QStringLiteral("无法打开历史文件,错误原因:\n%1").arg(file.errorString());
    };
    file.write(QJsonDocument(item).toJson(QJsonDocument::Indented));
    if(!file.commit()){
        return QStringLiteral("无法写入历史文件,错误原因:\n%1").arg(file.errorString());
    }
    return QString();
}

QString HistoryStore::removeRecord(QVector<HistoryRecord> &records,const HistoryRecord &r)
{
    const QDir dir(HistoryStore::dataDirectory());

    // 待删除文件：先按记录自带的真实文件名，再扫描同 recordId 的其他文件。
    // 只删一个不够——同一方案可能还被复制成别的文件名，删完重启又会冒出来。
    QStringList targets;
    if(!r.fileName.isEmpty()) targets << dir.filePath(r.fileName);

    if(!r.recordId.isEmpty()){
        const QStringList jsonFiles = dir.entryList(QStringList() << "*.json",
                                                    QDir::Files | QDir::NoDotAndDotDot);
        for(const QString &name : jsonFiles){
            if(name == r.fileName) continue;
            QFile probe(dir.filePath(name));
            if(!probe.open(QIODevice::ReadOnly | QIODevice::Text)) continue;
            const QJsonDocument doc = QJsonDocument::fromJson(probe.readAll());
            probe.close();
            if(!doc.isObject()) continue;
            if(doc.object().value(QStringLiteral("recordId")).toString() == r.recordId){
                targets << dir.filePath(name);
            }
        }
    }

    for(const QString &path : targets){
        if(QFile::exists(path) && !QFile::remove(path)){
            return QStringLiteral("无法删除文件:%1").arg(path);
        }
    }

    // 内存列表同步移除（倒序遍历，避免 removeAt 之后索引错位）
    for(int i=records.size()-1;i>=0;--i){
        const HistoryRecord &item = records[i];
        const bool sameId   = !r.recordId.isEmpty() && item.recordId == r.recordId;
        const bool sameFile = !r.fileName.isEmpty() && item.fileName == r.fileName;
        if(sameId || sameFile) records.removeAt(i);
    }
    return QString();
}

QString HistoryStore::dataDirectory()
{
#ifdef WORKBENCH_TEST_DIR
    const QString dir = QString::fromUtf8(WORKBENCH_TEST_DIR);
    QDir().mkpath(dir);              // 目录不存在时自动创建
    return dir;
#else
    // 没有注入时退回系统标准目录，避免写死路径
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
#endif
}

QString HistoryStore::historyDirectory()
{
#ifdef HISTORY_RECORD_DIR
    const QString dir = QString::fromUtf8(HISTORY_RECORD_DIR);
    QDir().mkpath(dir);              // 目录不存在时自动创建
    return dir;
#else
    // 没有注入时退回系统标准目录，避免写死路径
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
#endif
}

QString HistoryStore::makeRecordId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces).left(8).toUpper();
}

HistoryRecord HistoryStore::maekRecordBaseOnPlanData(const PlanData &planData)
{
    HistoryRecord record;
    record.recordId = makeRecordId();
    record.confirmed = planData.confirmed;
    record.currentCost = planData.currentCost;
    record.points = planData.points;
    record.sampleDate = planData.sampleDate;
    record.savedAt = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    record.scene = sceneToString(planData.scene);
    record.strategy = strategyToString(planData.strategy);
    record.version = 1;

    return record;
}

void HistoryStore::parsePointsFromJson(const QJsonArray& items,HistoryRecord& record)
{
    QVector<SamplePoint> points;
    for(const auto& x:items){
        SamplePoint p;
        const auto& item = x.toObject();
        p.hour = item.value(QStringLiteral("hour")).toInt();
        if(item.value(QStringLiteral("price")).isNull()){
            p.price = std::numeric_limits<double>::quiet_NaN();
        }else{
            p.price = item.value(QStringLiteral("price")).toDouble();
        }
        p.baselinePower = item.value(QStringLiteral("power")).toDouble();

        points.append(p);
    }
    record.points = points;
}

QJsonArray HistoryStore::pointsToJson(QVector<SamplePoint> points,Strategy strategy){
    QJsonArray array;
    for(const auto& point:points){
        QJsonObject item;
        item.insert(QStringLiteral("hour"),point.hour);
        item.insert(QStringLiteral("price"),std::isnan(point.price)?QJsonValue():point.price);
        item.insert(QStringLiteral("power"),MockDataService::getStrategyPower(strategy,point));

        array.append(item);
    }
    return array;
}

}

