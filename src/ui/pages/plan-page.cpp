#include "plan-page.h"

#include <QFrame>
#include <QStyle>

namespace {

// 切换 QSS 语义角色，用于给"差额"这类指标上色
void setMetricTone(QLabel *label, const char *role)
{
    if(!label) return;
    const QString target = QString::fromLatin1(role);
    if(label->property("role").toString() == target) return;
    label->setProperty("role", target);
    label->style()->unpolish(label);
    label->style()->polish(label);
    label->update();
}

QLabel *makeCardTitle(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setProperty("role", "cardTitle");
    return label;
}

QWidget *makeLegendItem(const QString &color, const QString &text, QWidget *parent)
{
    auto *box = new QWidget(parent);
    auto *hl = new QHBoxLayout(box);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(6);

    auto *line = new QFrame(box);
    line->setFixedSize(12, 3);
    line->setStyleSheet(QStringLiteral("background:%1;border-radius:2px;").arg(color));

    auto *cap = new QLabel(text, box);
    cap->setProperty("role", "caption");

    hl->addWidget(line);
    hl->addWidget(cap);
    return box;
}

QFrame *makeHLine(QWidget *parent)
{
    auto *line = new QFrame(parent);
    line->setProperty("divider", true);
    line->setFixedHeight(1);
    return line;
}

} // namespace

namespace vpp {

PlanViewpage::PlanViewpage(QWidget *parent)
    : QWidget{parent}
{
    // UI
    buildUI();

    // 信号与槽
    connect(m_returnBtn,&QPushButton::clicked,this,&PlanViewpage::jumpToOverview);
    connect(m_historyBtn,&QPushButton::clicked,this,&PlanViewpage::jumpToHistory);
    connect(m_strategySelectCombo,&QComboBox::currentIndexChanged,this,&PlanViewpage::changeStrategy);
    connect(m_exportBtn,&QPushButton::clicked,this,&PlanViewpage::onExport);
    connect(m_confirmBtn,&QPushButton::clicked,this,&PlanViewpage::confirmPlan);
    connect(m_reloadBtn,&QPushButton::clicked,this,[this](){
        //重新载入：清除临时方案并重新载入当前场景（不覆盖原记录）
        m_app->updateSamplePlanData();
        m_app->setTaskState(TaskState::Loading);
        m_app->m_planData.samplePlanLoaded = true;
        changePlanData();
        // 渲染是异步的（600ms），渲染完成后再落地为就绪/异常；
        // 期间状态若被别的动作改掉，就不覆盖
        QTimer::singleShot(700, this, [this](){
            if(m_app->m_taskState != TaskState::Loading) return;
            m_app->setTaskState(m_app->m_planData.scene == Scene::DataError
                                    ? TaskState::Error : TaskState::Ready);
        });
    });

    // 接收全局状态变化通知
    connect(m_app,&AppState::onPlanDataChanged,this,&PlanViewpage::changePlanData);
    connect(m_app,&AppState::onTaskStateChanged,this,&PlanViewpage::changeTaskState);
    // connect(m_app,&AppState::readOnlyCurrentPlan,this,&PlanViewpage::readOnly);
    // 开局动作事件
    init();
    applyStates();
}

void PlanViewpage::changeStrategy(int index)
{
    switch (index) {
    case 0:
        m_app->setStrategy(Strategy::NoAdjust);
        break;
    case 1:
        m_app->setStrategy(Strategy::Storage);
        break;
    case 2:
        m_app->setStrategy(Strategy::Combine);
        break;
    default:
        break;
    }
}

void PlanViewpage::changePlanData()
{
    // 只负责渲染。状态推进交给「载入演示方案」「重新载入」「恢复会话」这些显式动作，
    // 否则启动恢复出来的"已确认"会被这里改回"就绪"。

    // 下拉框必须跟着共享状态走：恢复会话、打开历史快照时都要对齐，
    // 否则数据是储能策略，控件却显示"不调节"。用 blocker 避免反向触发 changeStrategy。
    {
        QSignalBlocker blocker(m_strategySelectCombo);
        m_strategySelectCombo->setCurrentIndex(int(m_app->m_currentStrategy));
    }

    applyStates();

    QTimer::singleShot(600,this,[this](){
        // 数据由 AppState 的 setter 重建，页面只负责读取渲染，不得重建（会冲掉 confirmed 等非派生字段）

        // 修改曲线图：展示"基线与选中策略的购电功率"
        m_lineChart->setType(LineChartWidget::LineChartType::POWER);
        QVector<double> baseline,current;
        for(int i=0;i<m_app->m_planData.points.size();++i){
            baseline.append(m_app->m_planData.points[i].baselinePower);
            current.append(m_app->m_planData.currentPower.value(i));
        }
        m_lineChart->setData(m_app->m_planData.points);
        m_lineChart->setBaseLine(baseline);
        m_lineChart->setCurrents(current);
        m_lineChart->setyUnit(QStringLiteral("MW"));

        if(m_app->m_planData.scene == Scene::DataError)
        {
            m_baselineLabel->setText(QStringLiteral("基线样例购电费用：%1")
                                         .arg("数据异常"));
            m_currentLabel->setText(QStringLiteral("当前样例购电费用：%1")
                                        .arg("数据异常"));
            m_savingLabel->setText(QStringLiteral("差额：%1").arg("数据异常"));
            setMetricTone(m_savingLabel, "metricMuted");
        }else{
            m_baselineLabel->setText(QStringLiteral("基线样例购电费用：%1 元")
                                         .arg(m_app->m_planData.baselineCost, 0, 'f', 0));
            m_currentLabel->setText(QStringLiteral("当前样例购电费用：%1 元")
                                        .arg(m_app->m_planData.currentCost, 0, 'f', 0));
            m_savingLabel->setText(QStringLiteral("差额：%1 元").arg(m_app->m_planData.saving, 0, 'f', 0));
            // 差额语义色：省钱绿、多花钱红、持平灰
            if(m_app->m_planData.saving > 0.5)        setMetricTone(m_savingLabel, "metricOk");
            else if(m_app->m_planData.saving < -0.5)  setMetricTone(m_savingLabel, "metricDanger");
            else                                      setMetricTone(m_savingLabel, "metricMuted");
        }

        fillPlanTable();
        applyStates();   // 让顶部文案与按钮可用性回到真实状态（已确认/只读/就绪）
    });
}

void PlanViewpage::changeTaskState()
{
    applyStates();
    // if(m_app->m_taskState == TaskState::Ready || m_app->m_taskState == TaskState::Confirmed) changePlanData();
}

void PlanViewpage::loadRecordToCurrentPlan()
{
    // 只读状态由 AppState::m_readOnlyPlan 驱动，applyStates() 会统一锁定
    // 策略框、确认按钮和表格编辑；这里只需触发一次渲染
    changePlanData();
}

void PlanViewpage::onExport()
{
   if (m_app->m_planData.scene == Scene::DataError) {
        QMessageBox::warning(this,QStringLiteral("导出失败"),QStringLiteral("数据异常，导出失败"));
       return;
    }
   if(m_app->m_planData.confirmed == false){
        QMessageBox::information(this,QStringLiteral("是否导出"),QStringLiteral("方案尚未确认，文件已标记为[未确认]"));
   }
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出当前方案"), QString(),
        QStringLiteral("JSON 文件 (*.json)"));
    if (path.isEmpty()) {
        return;  // 取消文件选择时不弹成功提示
    }

    auto &plan = m_app->m_planData;
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("recordId"),HistoryStore::makeRecordId());
    root.insert(QStringLiteral("savedAt"),QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    root.insert(QStringLiteral("scene"),sceneToString(plan.scene));
    root.insert(QStringLiteral("strategy"), strategyToString(plan.strategy));
    root.insert(QStringLiteral("sampleDate"), plan.sampleDate);
    root.insert(QStringLiteral("currentCost"), plan.currentCost);
    // 未确认方案也可导出，但文件必须标记[未确认]
    root.insert(QStringLiteral("confirmed"), plan.confirmed);
    root.insert(QStringLiteral("saved"),"true");

    QJsonArray points;
    for (const SamplePoint &p : plan.points) {
        QJsonObject item;
        item.insert(QStringLiteral("hour"), p.hour);
        item.insert(QStringLiteral("price"), std::isnan(p.price) ? QJsonValue() : QJsonValue(p.price));
        item.insert(QStringLiteral("power"), MockDataService::getStrategyPower(plan.strategy, p));
        points.append(item);
    }
    root.insert(QStringLiteral("points"), points);

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        QMessageBox::warning(this, QStringLiteral("导出失败"),
                             QStringLiteral("无法写入文件：%1").arg(file.errorString()));
        return;
    }
    root.insert(QStringLiteral("fileName"),file.fileName());
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.close();
    m_app->m_planData.saved = true;
    m_app->m_taskState = TaskState::Saved;
    QMessageBox::information(this, QStringLiteral("导出完成"),
                                 QStringLiteral("已导出，文件已标记为%1")
                                    .arg(plan.confirmed?"已确认":"未确认"));
}

void PlanViewpage::confirmPlan()
{
    auto &plan = m_app->m_planData;
    const QString text = QStringLiteral(
                             "场景：%1\n策略：%2\n基线样例购电费用：%3 元\n"
                             "当前样例购电费用：%4 元\n差额：%5 元\n\n"
                             "此确认仅保存本地选择，没有市场审批含义。")
                             .arg(sceneToString(plan.scene),strategyToString(plan.strategy))
                             .arg(plan.baselineCost, 0, 'f', 0)
                             .arg(plan.currentCost, 0, 'f', 0)
                             .arg(plan.saving, 0, 'f', 0);

    const auto answer = QMessageBox::question(
        this, QStringLiteral("确认方案"), text,
        QMessageBox::Save | QMessageBox::Cancel, QMessageBox::Cancel);
    if (answer != QMessageBox::Save) {
        return;  // 取消仅关闭弹窗
    }

    // 写入历史文件；成功后关闭并标记已确认，失败则留在原状态并提示原因
    const QString error = m_app->confirmAndPlan(true);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("保存失败"), error);
        return;
    }else{
        QMessageBox::information(this,QStringLiteral("导出成功"),QStringLiteral("方案已确认"));
    }
    applyStates();
}

void PlanViewpage::buildUI()
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24,20,24,20);
    layout->setSpacing(16);

    // ===== 顶部状态提示条 =====
    QFrame *noticeBar = new QFrame(this);
    noticeBar->setProperty("panel","inset");
    QHBoxLayout *noticeHL = new QHBoxLayout(noticeBar);
    noticeHL->setContentsMargins(16,11,16,11);
    noticeHL->setSpacing(10);

    QLabel *noticeDot = new QLabel(noticeBar);
    noticeDot->setFixedSize(6,6);
    noticeDot->setStyleSheet(QStringLiteral("background:#2563EB;border-radius:3px;"));

    m_topLabel = new QLabel(noticeBar);
    m_topLabel->setProperty("role","sub");
    m_topLabel->setWordWrap(true); // 当文本过于长时，自动换行

    noticeHL->addWidget(noticeDot);
    noticeHL->addWidget(m_topLabel,1);
    layout->addWidget(noticeBar);

    // ===== 中部：左侧策略选择 + 费用摘要，右侧24点购电曲线 =====
    QHBoxLayout *middleHL = new QHBoxLayout();
    middleHL->setSpacing(16);

    QGroupBox *leftMidBox = new QGroupBox(this);
    leftMidBox->setMinimumWidth(272);
    QVBoxLayout *leftMidVL = new QVBoxLayout(leftMidBox);
    leftMidVL->setContentsMargins(18,16,18,18);
    leftMidVL->setSpacing(12);
    leftMidVL->addWidget(makeCardTitle(QStringLiteral("策略与费用"), leftMidBox));

    QLabel *strategyCap = new QLabel(QStringLiteral("运行策略"), leftMidBox);
    strategyCap->setProperty("role","caption");
    leftMidVL->addWidget(strategyCap);
    m_strategySelectCombo = new QComboBox(leftMidBox);
    m_strategySelectCombo->addItem(QStringLiteral("不调节"));
    m_strategySelectCombo->addItem(QStringLiteral("储能样例"));
    m_strategySelectCombo->addItem(QStringLiteral("联合样例"));
    m_strategySelectCombo->setCursor(Qt::PointingHandCursor);
    leftMidVL->addWidget(m_strategySelectCombo);

    leftMidVL->addWidget(makeHLine(leftMidBox));

    // 费用摘要（只改数值，不动文案逻辑）
    QFrame *feePanel = new QFrame(leftMidBox);
    feePanel->setProperty("panel","inset");
    QVBoxLayout *feeVL = new QVBoxLayout(feePanel);
    feeVL->setContentsMargins(14,13,14,13);
    feeVL->setSpacing(10);

    m_baselineLabel = new QLabel(QStringLiteral("基线费用：—"), feePanel);
    m_baselineLabel->setProperty("role","metricMuted");
    m_currentLabel = new QLabel(QStringLiteral("当前费用：—"), feePanel);
    m_currentLabel->setProperty("role","metric");
    m_savingLabel = new QLabel(QStringLiteral("差额：—"), feePanel);
    m_savingLabel->setProperty("role","metric");
    feeVL->addWidget(m_baselineLabel);
    feeVL->addWidget(m_currentLabel);
    feeVL->addWidget(m_savingLabel);

    leftMidVL->addWidget(feePanel);
    leftMidVL->addStretch(1);
    middleHL->addWidget(leftMidBox,2);

    // 中部右侧放24点购电曲线
    QGroupBox *rightMidBox = new QGroupBox(this);
    QVBoxLayout *rightMidVL = new QVBoxLayout(rightMidBox);
    rightMidVL->setContentsMargins(18,16,18,14);
    rightMidVL->setSpacing(12);

    QHBoxLayout *chartHeadHL = new QHBoxLayout();
    chartHeadHL->setSpacing(14);
    chartHeadHL->addWidget(makeCardTitle(QStringLiteral("24 点购电功率"), rightMidBox));
    chartHeadHL->addWidget(makeLegendItem(QStringLiteral("#94A3B8"),
                                          QStringLiteral("基线净购电"), rightMidBox));
    chartHeadHL->addWidget(makeLegendItem(QStringLiteral("#2563EB"),
                                          QStringLiteral("方案购电"), rightMidBox));
    chartHeadHL->addStretch(1);
    rightMidVL->addLayout(chartHeadHL);

    m_lineChart = new LineChartWidget(rightMidBox);
    rightMidVL->addWidget(m_lineChart,1);
    middleHL->addWidget(rightMidBox,5);

    layout->addLayout(middleHL,3);

    // 下方放计划表
    QGroupBox *downBox = new QGroupBox(this);
    QVBoxLayout *downVL = new QVBoxLayout(downBox);
    downVL->setContentsMargins(18,16,18,16);
    downVL->setSpacing(12);

    QHBoxLayout *downHeadHL = new QHBoxLayout();
    downHeadHL->setSpacing(10);
    downHeadHL->addWidget(makeCardTitle(QStringLiteral("计划表"), downBox));
    downHeadHL->addStretch(1);
    QLabel *tableHint = new QLabel(QStringLiteral("载入后可按需编辑 · 24 个时点"), downBox);
    tableHint->setProperty("role","caption");
    downHeadHL->addWidget(tableHint);
    downVL->addLayout(downHeadHL);

    m_planTableWidget = new QTableWidget(downBox);
    m_planTableWidget->setColumnCount(4);
    QStringList headers;
    headers<<QStringLiteral("时段")
            <<QStringLiteral("电价")
            <<QStringLiteral("基线购买")
            <<QStringLiteral("方案购电");
    m_planTableWidget->setHorizontalHeaderLabels(headers);
    m_planTableWidget->horizontalHeader()->setStretchLastSection(true);
    m_planTableWidget->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    m_planTableWidget->verticalHeader()->setVisible(false);
    m_planTableWidget->setShowGrid(false);
    m_planTableWidget->setAlternatingRowColors(false);
    m_planTableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_planTableWidget->setColumnWidth(0, 90);
    downVL->addWidget(m_planTableWidget);
    layout->addWidget(downBox,4);

    // ===== 底部放操作按钮 =====
    QHBoxLayout *bottomHL = new QHBoxLayout();
    bottomHL->setSpacing(10);
    m_returnBtn = new QPushButton(QStringLiteral("返回总览"),this);
    m_reloadBtn = new QPushButton(QStringLiteral("重新载入"),this);
    m_confirmBtn = new QPushButton(QStringLiteral("确认方案"),this);
    m_exportBtn = new QPushButton(QStringLiteral("导出当前方案"),this);
    m_historyBtn = new QPushButton(QStringLiteral("查看历史"),this);

    m_confirmBtn->setProperty("variant","primary");
    m_confirmBtn->setCursor(Qt::PointingHandCursor);
    m_exportBtn->setCursor(Qt::PointingHandCursor);
    m_historyBtn->setCursor(Qt::PointingHandCursor);
    m_returnBtn->setCursor(Qt::PointingHandCursor);
    m_reloadBtn->setCursor(Qt::PointingHandCursor);

    bottomHL->addWidget(m_returnBtn);
    bottomHL->addWidget(m_reloadBtn);
    bottomHL->addStretch(1);
    bottomHL->addWidget(m_exportBtn);
    bottomHL->addWidget(m_historyBtn);
    bottomHL->addWidget(m_confirmBtn);
    layout->addLayout(bottomHL);
}

void PlanViewpage::fillPlanTable()
{
    if(m_app->m_planData.scene == Scene::DataError) {
        m_planTableWidget->clearContents();
        return ;
    }
    auto& plan = m_app->m_planData;
    m_planTableWidget->setRowCount(plan.points.size());
    for(int i=0;i<plan.points.size();i++){
        const SamplePoint &p = plan.points[i];
        m_planTableWidget->setItem(i,0,new QTableWidgetItem(QStringLiteral("%1:00")
                                                                  .arg(p.hour,2,10,QLatin1Char('0'))));
        m_planTableWidget->setItem(i,1,new QTableWidgetItem(QStringLiteral("%1")
                                                                  .arg(p.price,0,'f',0)));
        m_planTableWidget->setItem(i,2,new QTableWidgetItem(QStringLiteral("%1")
                                                                  .arg(p.baselinePower,0,'f',1)));
        m_planTableWidget->setItem(i,3,new QTableWidgetItem(QStringLiteral("%1")
                                                                  .arg(MockDataService::getStrategyPower(plan.strategy,p), 0, 'f', 1)));
    }
}

void PlanViewpage::applyStates()
{
    TaskState ts = m_app->m_taskState;
    const bool loading = (ts == TaskState::Loading);
    const bool ready = (ts == TaskState::Ready);
    const bool confirmed = (ts == TaskState::Confirmed);
    const bool error = (ts == TaskState::Error);
    const bool saved = (ts == TaskState::Saved);

    qDebug()<<taskStateToString(m_app->m_taskState);
    m_returnBtn->setEnabled(true);      // 返回总览始终可用
    m_historyBtn->setEnabled(true);   // 查看历史始终可用
    const bool readOnly = m_app->m_readOnlyPlan;   // 历史快照只读查看

    m_reloadBtn->setEnabled(!loading && !error);  // 异常时保留重新载入以便重试
    m_strategySelectCombo->setEnabled(ready && !readOnly);   // 只读时锁定策略
    if(loading)emit disableSceneCombox();
    else emit enableSceneCombox();
    m_confirmBtn->setEnabled(ready && !readOnly);  // 只读快照不允许再确认
    m_exportBtn->setEnabled(ready || confirmed);   // 导出不修改数据，只读时仍可用
    if(confirmed || readOnly){
        m_planTableWidget->setEditTriggers(QTableView::NoEditTriggers);// 每条记录不可编辑
    }else{
        m_planTableWidget->setEditTriggers(QTableView::DoubleClicked|QTableView::AnyKeyPressed);
    }

    // 状态提示四种情况都能看懂
    switch (ts) {
    case TaskState::Empty:
        // 场景名称跟随共享状态，费用清空，避免残留上一个方案的金额
        m_topLabel->setText(QStringLiteral("场景: %1 ｜ 未载入，请先在总览点「载入演示方案」")
                                .arg(sceneToString(m_app->m_currentState)));
        m_baselineLabel->setText(QStringLiteral("基线费用：—"));
        m_currentLabel->setText(QStringLiteral("当前费用：—"));
        m_savingLabel->setText(QStringLiteral("差额：—"));
        setMetricTone(m_savingLabel, "metricMuted");
        m_lineChart->clearData();
        m_planTableWidget->setRowCount(0);
        break;
    case TaskState::Loading:
        m_topLabel->setText(QStringLiteral("场景: %1 ｜ 正在载入演示方案…")
                                .arg(sceneToString(m_app->m_currentState)));
        m_baselineLabel->setText(QStringLiteral("基线费用：—"));
        m_currentLabel->setText(QStringLiteral("当前费用：—"));
        m_savingLabel->setText(QStringLiteral("差额：—"));
        setMetricTone(m_savingLabel, "metricMuted");
        m_lineChart->clearData();
        m_planTableWidget->setRowCount(0);
        break;
    case TaskState::Ready:
        if(readOnly){
            m_topLabel->setText(QStringLiteral("场景: %1 ｜ 只读查看（历史快照，不可修改）")
                                    .arg(sceneToString(m_app->m_planData.scene)));
        }else{
            m_topLabel->setText(QStringLiteral("场景: %1 样例日期: %2 预设方案，非算法结果")
                                    .arg(sceneToString(m_app->m_planData.scene),
                                         m_app->m_planData.sampleDate.isEmpty()
                                             ? QStringLiteral("—") : m_app->m_planData.sampleDate));
        }
        break;
    case TaskState::Confirmed:
        m_topLabel->setText(confirmed ? QStringLiteral("方案已确认，策略已锁定")
                                       : QStringLiteral("已载入，可切换策略或确认保存"));
        break;
    case TaskState::Error:
        m_topLabel->setText(QStringLiteral("载入失败：%1").arg("数据异常"));
        // m_lineChart->clearData();
        m_planTableWidget->setRowCount(0);
        m_lineChart->clearData();
        break;
    }

}

void PlanViewpage::init()
{
    if(m_app->m_planData.samplePlanLoaded){
        m_topLabel->setText(QStringLiteral("场景: %1 样例日期: %2 预设方案，非算法结果")
                                .arg(sceneToString(m_app->m_planData.scene),
                                     m_app->m_planData.sampleDate.isEmpty()
                                         ? QStringLiteral("—") : m_app->m_planData.sampleDate));
        changePlanData();
    }else{
        m_topLabel->setText(QStringLiteral("请先到总览页载入演示方案"));
    }
}



}