#ifndef SESSIONSTORE_H
#define SESSIONSTORE_H

#include <QString>
#include "../core/Type.h"

namespace vpp {

// 上次退出时的工作区快照：只服务“下次启动恢复”，不属于历史记录，
// 因此不放进 loadAll() 扫描的 *.json 里，单独用 .state 扩展名。
struct SessionSnapshot
{
    bool valid = false;
    QString error;                          // 无文件 / 文件损坏 / 版本不支持
    QString savedAt;
    TaskState taskState = TaskState::Empty;
    QString recordId;
    bool readOnly = false;
    PlanData plan;
};

class SessionStore
{
public:
    // 与会话文件同目录的规范位置
    static QString sessionPath();

    // 原子写入当前工作区；返回空串表示成功
    static QString save(const PlanData& plan, TaskState state,
                        const QString& recordId, bool readOnly);

    static SessionSnapshot load();

    static QString clear();
};

}
#endif // SESSIONSTORE_H
