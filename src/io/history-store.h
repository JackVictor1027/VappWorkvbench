#ifndef HISTORYSTORE_H
#define HISTORYSTORE_H

#include <QString>
#include <QStandardPaths>
#include <QDir>
#include <QUuid>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include<QCoreApplication>
#include <QSaveFile>
#include "../services/mockdata-service.h"
#include "../core/Type.h"
namespace vpp
{
class HistoryStore
{
public:
    HistoryStore();

    static void parsePointsFromJson(const QJsonArray& item,HistoryRecord& record);

    static QJsonArray pointsToJson(QVector<SamplePoint> points,Strategy strategy);

    // 读取历史。文件不存在按空列表处理（ok=true, records 空）；
    // 文件损坏则 ok=false，绝不当作空列表覆盖旧文件。
    static LoadResult loadAll();// 从磁盘加载所有历史方案文件

    static QString makeRecord(const HistoryRecord& record);

    static QString removeRecord(QVector<HistoryRecord>& records,const HistoryRecord& r);

    static QString dataDirectory();

    static QString historyDirectory();

    static QString makeRecordId();

    static QString exportToJson(const HistoryRecord& record);

    static HistoryRecord maekRecordBaseOnPlanData(const PlanData& planData);
};

}

#endif // HISTORYSTORE_H
