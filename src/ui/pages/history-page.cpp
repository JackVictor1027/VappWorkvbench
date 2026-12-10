#include "history-page.h"

#include <QFrame>
#include <QLabel>
#include <QGroupBox>
#include <QAbstractItemView>

namespace {

QLabel *makeCardTitle(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setProperty("role", "cardTitle");
    return label;
}

} // namespace

namespace vpp {

HistoryPage::HistoryPage(QWidget *parent)
    : QWidget{parent}
{
    // UI
    buildUI();

    // 信号与槽
    connect(m_returnBtn,&QPushButton::clicked,this,&HistoryPage::jumpToOverview);
    connect(m_app,&AppState::onPlanDataChanged,this,&HistoryPage::changePlanData);
    connect(m_refreshBtn,&QPushButton::clicked,this,&HistoryPage::reloadAllHistory);
    connect(m_recordsTable,&QTableWidget::itemClicked,this,&HistoryPage::isWidgetForbidden);
    connect(m_recordsTable,&QTableWidget::itemDoubleClicked,this,&HistoryPage::openRecord);
    connect(m_filterCombo,&QComboBox::currentIndexChanged,this,&HistoryPage::changeFilter);
    connect(m_exportBtn,&QPushButton::clicked,this,&HistoryPage::exportRecord);
    connect(m_deleteBtn,&QPushButton::clicked,this,&HistoryPage::deleteRecord);
    connect(m_openBtn,&QPushButton::clicked,this,&HistoryPage::openRecord);
    // 开局动作事件
    loadAllHistory();
}

void HistoryPage::changePlanData()
{

}

void HistoryPage::changeFilter()
{
    // 始终基于"全部记录"m_all 过滤，结果只写 m_filtered
    const int target = m_filterCombo->currentData().toInt();
    m_filtered.clear();
    m_filtered.reserve(m_all.size());
    for(const HistoryRecord& record : m_all){
        // 必须先判定 -2，否则会被 target < 0 这个"全部"分支抢先吃掉
        bool keep = false;
        if(target == -1){                 // 全部
            keep = true;
        }else if(target == -2){           // 按已保存快照：只保留带完整快照（saved=true）的记录
            keep = record.saved;
        }else{                            // 具体场景
            keep = (stringToScene(record.scene) == static_cast<Scene>(target));
        }
        if(keep) m_filtered.append(record);
    }
    fillRecordsTable(m_filtered);
}

void HistoryPage::buildUI()
{
    // 整体布局
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24,20,24,20);
    layout->setSpacing(16);

    // ===== 顶部筛选区（工具条卡片） =====
    QFrame *topFilter = new QFrame(this);
    topFilter->setProperty("card", true);
    QHBoxLayout *topFilterHL = new QHBoxLayout(topFilter);
    topFilterHL->setContentsMargins(16,12,16,12);
    topFilterHL->setSpacing(10);

    QLabel *filterCap = new QLabel(QStringLiteral("筛选"), topFilter);
    filterCap->setProperty("role","caption");

    m_filterCombo = new QComboBox(topFilter);
    // itemData 直接携带目标场景，避免"全部"占位导致索引与枚举错位
    m_filterCombo->addItem(QStringLiteral("全部"), -1);
    m_filterCombo->addItem(QStringLiteral("正常日"), int(Scene::NormalDay));
    m_filterCombo->addItem(QStringLiteral("晚高峰"), int(Scene::EveningPeak));
    m_filterCombo->addItem(QStringLiteral("按已保存快照筛选"), -2);
    m_filterCombo->setMinimumWidth(168);
    m_filterCombo->setCursor(Qt::PointingHandCursor);

    m_refreshBtn = new QPushButton(QStringLiteral("刷新列表"),topFilter);
    m_refreshBtn->setCursor(Qt::PointingHandCursor);

    topFilterHL->addWidget(filterCap);
    topFilterHL->addWidget(m_filterCombo);
    topFilterHL->addStretch(1);
    topFilterHL->addWidget(m_refreshBtn);
    layout->addWidget(topFilter);

    // ===== 中部记录表格（卡片） =====
    QGroupBox *tableBox = new QGroupBox(this);
    QVBoxLayout *tableVL = new QVBoxLayout(tableBox);
    tableVL->setContentsMargins(18,16,18,16);
    tableVL->setSpacing(12);

    QHBoxLayout *tableHeadHL = new QHBoxLayout();
    tableHeadHL->setSpacing(10);
    tableHeadHL->addWidget(makeCardTitle(QStringLiteral("历史记录快照"), tableBox));
    tableHeadHL->addStretch(1);
    m_listHint = new QLabel(QStringLiteral("共 0 条记录 · 双击可打开"), tableBox);
    m_listHint->setProperty("role","caption");
    tableHeadHL->addWidget(m_listHint);
    tableVL->addLayout(tableHeadHL);

    m_recordsTable = new QTableWidget(tableBox);
    m_recordsTable->setColumnCount(6);
    QStringList headers;
    headers<<QStringLiteral("记录编号")<<QStringLiteral("保存时间")
            <<QStringLiteral("场景")<<QStringLiteral("策略")
            <<QStringLiteral("样例费用")<<QStringLiteral("状态");
    m_recordsTable->setHorizontalHeaderLabels(headers);
    m_recordsTable->horizontalHeader()->setStretchLastSection(true);
    m_recordsTable->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    m_recordsTable->verticalHeader()->setVisible(false);
    m_recordsTable->setShowGrid(false);
    m_recordsTable->setAlternatingRowColors(false);
    m_recordsTable->setSelectionBehavior(QAbstractItemView::SelectionBehavior::SelectRows); // 选中整行
    m_recordsTable->setSelectionMode(QAbstractItemView::SelectionMode::SingleSelection); // 单选
    m_recordsTable->setEditTriggers(QAbstractItemView::NoEditTriggers); // 每条记录不可编辑
    m_recordsTable->setColumnWidth(0, 90);
    m_recordsTable->setColumnWidth(1, 160);
    tableVL->addWidget(m_recordsTable);
    layout->addWidget(tableBox,1);

    // ===== 底部操作区 =====
    QHBoxLayout *bottomActionHL = new QHBoxLayout();
    bottomActionHL->setSpacing(10);
    m_returnBtn = new QPushButton(QStringLiteral("返回总览"),this);
    m_openBtn = new QPushButton(QStringLiteral("打开选中"),this);
    m_exportBtn = new QPushButton(QStringLiteral("导出选中"),this);
    m_deleteBtn = new QPushButton(QStringLiteral("删除选中"),this);

    m_openBtn->setProperty("variant","primary");
    m_deleteBtn->setProperty("variant","danger");
    m_returnBtn->setCursor(Qt::PointingHandCursor);
    m_openBtn->setCursor(Qt::PointingHandCursor);
    m_exportBtn->setCursor(Qt::PointingHandCursor);
    m_deleteBtn->setCursor(Qt::PointingHandCursor);

    bottomActionHL->addWidget(m_returnBtn);
    bottomActionHL->addStretch(1);
    bottomActionHL->addWidget(m_exportBtn);
    bottomActionHL->addWidget(m_deleteBtn);
    bottomActionHL->addWidget(m_openBtn);
    layout->addLayout(bottomActionHL);
}

void HistoryPage::reloadAllHistory()
{
    QMessageBox::information(this,"刷新记录","刷新完成");
    loadAllHistory();
}

void HistoryPage::refreshList()
{
    // 导航进入历史页时调用：只重读列表，保持筛选条件，不打扰用户
    loadAllHistory();
}

void HistoryPage::loadAllHistory()
{
    LoadResult loadRecords  = HistoryStore::loadAll();
    std::sort(loadRecords.records.begin(),loadRecords.records.end(),
              [](const HistoryRecord& a,const HistoryRecord& b){
        if (a.savedAt.isEmpty() != b.savedAt.isEmpty())
            return b.savedAt.isEmpty();   // 有保存时间的排在前面
        return a.savedAt>b.savedAt;
    });
    m_all = loadRecords.records;
    // 刷新后按当前筛选条件重建视图，避免下拉框显示"正常日"却列出全部
    changeFilter();
}

void HistoryPage::fillRecordsTable(QVector<HistoryRecord> records)
{
    if(m_listHint){
        m_listHint->setText(records.isEmpty()
                                ? QStringLiteral("暂无记录")
                                : QStringLiteral("共 %1 条记录 · 双击可打开").arg(records.size()));
    }
    m_recordsTable->setRowCount(records.size());
    for(int i=0;i<records.size();i++){
        //records[i];
        m_recordsTable->setItem(i,0,new QTableWidgetItem(QStringLiteral("%1")
                                                               .arg(records[i].recordId,10)));
        m_recordsTable->setItem(i,1,new QTableWidgetItem(QStringLiteral("%1")
                                                               .arg(records[i].savedAt)));
        m_recordsTable->setItem(i,2,new QTableWidgetItem(QStringLiteral("%1")
                                                               .arg(records[i].scene)));
        m_recordsTable->setItem(i,3,new QTableWidgetItem(QStringLiteral("%1")
                                                               .arg(records[i].strategy)));
        m_recordsTable->setItem(i,4,new QTableWidgetItem(QStringLiteral("%1")
                                                               .arg(records[i].currentCost)));

        QString state = records[i].error.isEmpty() ?
                            QStringLiteral("%1").arg(records[i].confirmed?"已确认":"未确认")
                                                   :QStringLiteral("%1").arg(records[i].error);
        m_recordsTable->setItem(i,5,new QTableWidgetItem(state));
    }
    // 注意：这里不能写 m_all = records，否则筛选子集会覆盖"全部记录"
    isWidgetForbidden();
}

void HistoryPage::exportRecord()
{
    const int row = m_recordsTable->currentRow();
    if(row<0 || row>=m_filtered.size()) return ;

    HistoryRecord& record = m_filtered[row];
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出当前记录"), QString(),
        QStringLiteral("JSON 文件 (*.json)"));
    if (path.isEmpty()) {
        return;  // 取消文件选择时不弹成功提示
    }

    QFile file(path);
    if(!file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
        QMessageBox::warning(this,QStringLiteral("导出失败"),
                             QStringLiteral("无法写入文件,错误原因:%1").arg(file.errorString()));
    };
    QString name = file.fileName();
    record.fileName = name;

    file.write(HistoryStore::exportToJson(record).toUtf8());
    file.close();
}

void HistoryPage::deleteRecord()
{
    const int row = m_recordsTable->currentRow();
    if(row<0 || row>=m_filtered.size()) return ;

    const HistoryRecord record = m_filtered[row];
    const auto answer = QMessageBox::question(this,"请确认",QStringLiteral("是否删除记录%1?").arg(record.recordId),
                                              QMessageBox::Yes|QMessageBox::No,QMessageBox::No);
    if(answer!=QMessageBox::Yes)return ;

    // 若删除的是当前已打开记录
    const bool deletingCurrent = (m_app->m_recordID == record.recordId);
    if(deletingCurrent){
        // 清空工作区并提示
        const auto answer = QMessageBox::question(this,"请确认",
                                                  QStringLiteral("您选择的是当前已打开的记录，是否确认删除?删除将清除您现在的工作区"),
                                                  QMessageBox::Yes|QMessageBox::No,QMessageBox::No);
        if(answer!=QMessageBox::Yes)return ;
    }

    QString error = HistoryStore::removeRecord(m_filtered,record);
    if(!error.isEmpty()){
        // 删除失败，保留原列表
        QMessageBox::warning(this,QStringLiteral("删除失败"),QStringLiteral("删除失败，具体原因为:%1").arg(error));
    }
    if(!deletingCurrent){reloadAllHistory();return ;}
    m_app->clearWorkSpace();
    loadAllHistory();
}

void HistoryPage::openRecord()
{
    const int row = m_recordsTable->currentRow();
    if(row<0 || row>=m_filtered.size()) return ;

    const HistoryRecord record = m_filtered[row];
    m_app->loadRecordToWorkSpace(record);
    emit onOpenRecord();
}

void HistoryPage::isWidgetForbidden()
{
    if (m_recordsTable->currentRow() != -1) {
        // 有行被选中（有焦点）
        m_openBtn->setEnabled(true);
        m_exportBtn->setEnabled(true);
        m_deleteBtn->setEnabled(true);
    } else {
        // 没有任何行被选中
        m_openBtn->setEnabled(false);
        m_exportBtn->setEnabled(false);
        m_deleteBtn->setEnabled(false);
    }
}
}
