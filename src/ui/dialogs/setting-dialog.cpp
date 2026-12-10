#include "setting-dialog.h"

#include <QFrame>

namespace vpp {

namespace {
// QSettings 的 key 与默认值只在这里出现
const char *const kDisplayNameKey = "ui/displayName";
QString defaultDisplayName() { return QStringLiteral("演示用户"); }

// 显式指定 ini 文件，不走 QSettings 的无参构造：
// 无参构造依赖 QCoreApplication::organizationName()，而本程序只设了 applicationName，
// 组织名为空时 QSettings 处于无效状态，setValue 会被静默丢弃
// —— 这正是"设置里改了名字却记不住"的根因。
// 放在数据目录下，与历史记录、会话文件同处，便于本地演示时清理。
QString settingsPath()
{
    return QDir(HistoryStore::dataDirectory()).filePath(QStringLiteral("settings.ini"));
}
}

QString SettingDialog::savedDisplayName()
{
    QSettings setting(settingsPath(), QSettings::IniFormat);
    return setting.value(QString::fromLatin1(kDisplayNameKey), defaultDisplayName()).toString();
}

void SettingDialog::saveDisplayName(const QString &name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) return;   // 空名字没有意义，不要把顶栏变成一个空标签
    QSettings setting(settingsPath(), QSettings::IniFormat);
    setting.setValue(QString::fromLatin1(kDisplayNameKey), trimmed);
    setting.sync();
}

SettingDialog::SettingDialog(QWidget *parent)
    : QDialog{parent}
{
    // 1.初始化界面UI
    buildUI();

    // 2.信号与槽
    connect(m_closeBtn,&QPushButton::clicked,this,&QDialog::reject);
    connect(m_cancelBtn,&QPushButton::clicked,this,&QDialog::reject);
    connect(m_clearBtn,&QPushButton::clicked,this,&SettingDialog::onClearRecords);
    connect(m_saveBtn,&QPushButton::clicked,this,&SettingDialog::onSave);

    // 接收全局信息变化
    connect(m_app,&AppState::onTaskStateChanged,this,&SettingDialog::applyState);
}

void SettingDialog::buildUI()
{
    setWindowTitle(QStringLiteral("设置"));
    setMinimumWidth(480);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24,22,24,20);
    layout->setSpacing(14);

    // 标题区
    QLabel *titleLabel = new QLabel(QStringLiteral("设置"), this);
    titleLabel->setProperty("role","h1");
    QLabel *subLabel = new QLabel(QStringLiteral("本地演示配置，仅保存在本机"), this);
    subLabel->setProperty("role","caption");
    layout->addWidget(titleLabel);
    layout->addWidget(subLabel);

    // 表单卡
    QFrame *card = new QFrame(this);
    card->setProperty("panel","inset");
    QVBoxLayout *cardVL = new QVBoxLayout(card);
    cardVL->setContentsMargins(16,14,16,14);
    cardVL->setSpacing(8);

    QLabel *displayNameLabel = new QLabel(QStringLiteral("显示名称"), card);
    displayNameLabel->setProperty("role","caption");
    m_nameLineEdit = new QLineEdit(card);
    m_nameLineEdit->setPlaceholderText(QStringLiteral("演示用户"));
    cardVL->addWidget(displayNameLabel);
    cardVL->addWidget(m_nameLineEdit);

    cardVL->addSpacing(4);

    QLabel *dataDirLabel = new QLabel(QStringLiteral("数据目录"), card);
    dataDirLabel->setProperty("role","caption");
    m_dataDir = new QLabel(HistoryStore::dataDirectory(),card);
    m_dataDir->setProperty("role","sub");
    m_dataDir->setWordWrap(true);
    cardVL->addWidget(dataDirLabel);
    cardVL->addWidget(m_dataDir);

    layout->addWidget(card);
    layout->addStretch(1);

    // 底部操作：危险操作独立在左，确认类按钮在右
    QHBoxLayout *bottomHL = new QHBoxLayout();
    bottomHL->setSpacing(10);

    m_clearBtn = new QPushButton(QStringLiteral("清空演示记录"),this);
    m_clearBtn->setProperty("variant","danger");
    m_closeBtn = new QPushButton(QStringLiteral("关闭"),this);
    m_cancelBtn = new QPushButton(QStringLiteral("取消"),this);
    m_saveBtn = new QPushButton(QStringLiteral("保存设置"),this);
    m_saveBtn->setProperty("variant","primary");

    m_clearBtn->setCursor(Qt::PointingHandCursor);
    m_closeBtn->setCursor(Qt::PointingHandCursor);
    m_cancelBtn->setCursor(Qt::PointingHandCursor);
    m_saveBtn->setCursor(Qt::PointingHandCursor);

    bottomHL->addWidget(m_clearBtn);
    bottomHL->addStretch(1);
    bottomHL->addWidget(m_closeBtn);
    bottomHL->addWidget(m_cancelBtn);
    bottomHL->addWidget(m_saveBtn);
    layout->addLayout(bottomHL);
}

void SettingDialog::refresh()
{
    m_displayName = savedDisplayName();
    m_nameLineEdit->setText(m_displayName);
    // 只更新已有标签的文字；不要再 new QLabel，否则会生成未加入布局的孤儿控件，
    // 默认停在 (0,0)，把路径画在窗口左上角
    m_dataDir->setText(HistoryStore::dataDirectory());
}

void SettingDialog::onSave()
{
    QString name = m_nameLineEdit->text().trimmed();
    if(name.length() < 1 || name.length() > 20){
        QMessageBox::warning(this,"输入无效","输入的名称，长度不能小于1、大于20！");
        return ;
    }

    saveDisplayName(name);
    emit displayNameSaved(name);
    accept();// hide the dialog
}

void SettingDialog::onClearRecords()
{
    const auto answer = QMessageBox::question(
        this, QStringLiteral("确认清空"), "此操作将清空当前工作区，您确认继续吗?",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if(answer == QMessageBox::Yes){
        // 确认清空
        m_app->clearWorkSpace();// 清空工作区
        m_app->setTaskState(TaskState::Loading);
        // 通知历史页刷新
        emit refreshHistory();
    }else{

    }
}

void SettingDialog::applyState()
{
    TaskState ts = m_app->m_taskState;
    m_clearBtn->setDisabled(ts == TaskState::Loading); // 方案还在载入时，禁用清空按钮
}
}