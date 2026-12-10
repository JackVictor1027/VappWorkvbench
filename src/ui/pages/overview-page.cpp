#include "overview-page.h"

#include <QFrame>

namespace {

QLabel *makeCardTitle(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setProperty("role", "cardTitle");
    return label;
}

// 图例：小圆点 + 说明文字
QWidget *makeLegendItem(const QString &color, const QString &text, QWidget *parent)
{
    auto *box = new QWidget(parent);
    auto *hl = new QHBoxLayout(box);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(6);

    auto *dot = new QLabel(box);
    dot->setFixedSize(8, 8);
    dot->setStyleSheet(QStringLiteral("background:%1;border-radius:4px;").arg(color));

    auto *cap = new QLabel(text, box);
    cap->setProperty("role", "caption");

    hl->addWidget(dot);
    hl->addWidget(cap);
    return box;
}

// 资源指标卡：色点 + 名称 + 大号数值 + 单位
QWidget *makeKpiCard(const QString &name, const QString &value, const QString &unit,
                     const QString &accent, QWidget *parent)
{
    auto *card = new QFrame(parent);
    card->setProperty("card", true);
    card->setMinimumHeight(80);

    auto *vl = new QVBoxLayout(card);
    vl->setContentsMargins(16, 14, 16, 14);
    vl->setSpacing(6);

    auto *capHL = new QHBoxLayout();
    capHL->setSpacing(6);
    auto *dot = new QLabel(card);
    dot->setFixedSize(6, 6);
    dot->setStyleSheet(QStringLiteral("background:%1;border-radius:3px;").arg(accent));
    auto *cap = new QLabel(name, card);
    cap->setProperty("role", "kpiLabel");
    capHL->addWidget(dot);
    capHL->addWidget(cap);
    capHL->addStretch(1);

    auto *valHL = new QHBoxLayout();
    valHL->setSpacing(5);
    auto *val = new QLabel(value, card);
    val->setProperty("role", "kpiValue");
    auto *unitLabel = new QLabel(unit, card);
    unitLabel->setProperty("role", "kpiUnit");
    valHL->addWidget(val);
    valHL->addWidget(unitLabel, 0, Qt::AlignBottom);
    valHL->addStretch(1);

    vl->addLayout(capHL);
    vl->addLayout(valHL);
    return card;
}

} // namespace

namespace vpp{

OverviewPage::OverviewPage(QWidget *parent)
    : QWidget{parent}
{
    // UI
    buildUI();

    // 信号与槽
    connect(m_loadPlanBtn,&QPushButton::clicked,this,&OverviewPage::onLoadSamplePlan);
    connect(m_resetViewBtn,&QPushButton::clicked,this,&OverviewPage::resetDataTable);
    // connect(this,&OverviewPage::loadSamplePlan,
    connect(m_lookTableBtn,&QPushButton::clicked,this,&OverviewPage::onToggleTable);
    connect(m_app,&AppState::onPlanDataChanged,this,&OverviewPage::changePlanData);

    // 开局动作
    // onLoadSanmplePlan();
}

void OverviewPage::buildUI()
{
    // 整体布局
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24,20,24,20);
    layout->setSpacing(16);

    // ===== 资源信息（只读指标卡） =====
    QHBoxLayout *kpiHL = new QHBoxLayout();
    kpiHL->setSpacing(14);
    kpiHL->addWidget(makeKpiCard(QStringLiteral("光伏"), QStringLiteral("4"),
                                 QStringLiteral("MW"), QStringLiteral("#F59E0B"), this));
    kpiHL->addWidget(makeKpiCard(QStringLiteral("风电"), QStringLiteral("2"),
                                 QStringLiteral("MW"), QStringLiteral("#0EA5E9"), this));
    kpiHL->addWidget(makeKpiCard(QStringLiteral("储能"), QStringLiteral("2"),
                                 QStringLiteral("MW / 4 MWh"), QStringLiteral("#10B981"), this));
    kpiHL->addWidget(makeKpiCard(QStringLiteral("可调负荷"), QStringLiteral("1"),
                                 QStringLiteral("MW"), QStringLiteral("#6366F1"), this));
    layout->addLayout(kpiHL);

    // ===== 电价曲线图 =====
    QGroupBox *lineChartBox = new QGroupBox(this);
    QVBoxLayout *chartVL = new QVBoxLayout(lineChartBox);
    chartVL->setContentsMargins(18,16,18,14);
    chartVL->setSpacing(12);

    // 卡片头：标题 + 图例 + 异常徽标
    QHBoxLayout *chartHeadHL = new QHBoxLayout();
    chartHeadHL->setSpacing(14);
    chartHeadHL->addWidget(makeCardTitle(QStringLiteral("电价曲线"), lineChartBox));
    chartHeadHL->addWidget(makeLegendItem(QStringLiteral("#2563EB"),
                                          QStringLiteral("日前电价 · 24 小时（元/MWh）"), lineChartBox));
    chartHeadHL->addStretch(1);
    m_labelAnomaly = new QLabel(lineChartBox);
    m_labelAnomaly->setProperty("role", "pillWarn");
    m_labelAnomaly->hide();
    chartHeadHL->addWidget(m_labelAnomaly);
    chartVL->addLayout(chartHeadHL);

    m_lineChartWidget = new LineChartWidget(lineChartBox);
    m_lineChartWidget->setyUnit(QStringLiteral("元/MWh"));
    // 允许图表在竖直方向吃掉多余空间（数据表隐藏时自动变高）
    m_lineChartWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    chartVL->addWidget(m_lineChartWidget, 1);
    layout->addWidget(lineChartBox,1);

    // ===== 数据表 =====
    m_dataTableBox = new QGroupBox(this);
    QVBoxLayout *dataTableVL = new QVBoxLayout(m_dataTableBox);
    dataTableVL->setContentsMargins(18,16,18,16);
    dataTableVL->setSpacing(12);

    QHBoxLayout *tableHeadHL = new QHBoxLayout();
    tableHeadHL->setSpacing(10);
    tableHeadHL->addWidget(makeCardTitle(QStringLiteral("数据表"), m_dataTableBox));
    tableHeadHL->addStretch(1);
    QLabel *tableHint = new QLabel(QStringLiteral("24 个时点 · 缺失值按「缺失」标注，不以 0 冒充"), m_dataTableBox);
    tableHint->setProperty("role", "caption");
    tableHeadHL->addWidget(tableHint);
    dataTableVL->addLayout(tableHeadHL);

    m_dataTable = new QTableWidget(m_dataTableBox);
    m_dataTable->setColumnCount(3);
    QStringList headers;
    headers<<QStringLiteral("时段")<<QStringLiteral("电价")<<QStringLiteral("基线净购电功率");
    m_dataTable->setHorizontalHeaderLabels(headers);
    m_dataTable->horizontalHeader()->setStretchLastSection(true);
    m_dataTable->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    m_dataTable->verticalHeader()->setVisible(false);
    m_dataTable->setShowGrid(false);
    m_dataTable->setAlternatingRowColors(false);
    m_dataTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_dataTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_dataTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_dataTable->setColumnWidth(0, 90);
    m_dataTable->setColumnWidth(1, 120);
    dataTableVL->addWidget(m_dataTable);
    layout->addWidget(m_dataTableBox,1);

    // ===== 操作区 =====
    QHBoxLayout *actionsHL = new QHBoxLayout();
    actionsHL->setSpacing(10);
    m_lookTableBtn = new QPushButton(QStringLiteral("隐藏数据表"),this);
    m_resetViewBtn = new QPushButton(QStringLiteral("重置视图"),this);
    m_loadPlanBtn = new QPushButton(QStringLiteral("载入演示方案"),this);
    m_loadPlanBtn->setProperty("variant","primary");
    m_loadPlanBtn->setCursor(Qt::PointingHandCursor);
    m_lookTableBtn->setCursor(Qt::PointingHandCursor);
    m_resetViewBtn->setCursor(Qt::PointingHandCursor);
    actionsHL->addWidget(m_lookTableBtn);
    actionsHL->addWidget(m_resetViewBtn);
    actionsHL->addStretch(1);
    actionsHL->addWidget(m_loadPlanBtn);
    layout->addLayout(actionsHL);
}

void OverviewPage::fillPlanTable()
{
    const auto& plan = m_app->m_planData;
    if(m_app->m_planData.scene == Scene::DataError){
        m_dataTable->clearContents();
        return ;
    }
    m_dataTable->setRowCount(plan.points.size());
    for (int i = 0; i < plan.points.size(); ++i) {
        const SamplePoint &p = plan.points[i];
        m_dataTable->setItem(i, 0, new QTableWidgetItem(
                                   QStringLiteral("%1:00").arg(p.hour, 2, 10, QLatin1Char('0'))));
        // 缺失点显示为「缺失」，不用 0 冒充
        const QString priceText = std::isnan(p.price)
                                      ? QStringLiteral("缺失")
                                      : QStringLiteral("%1").arg(p.price, 0, 'f', 0);
        m_dataTable->setItem(i, 1, new QTableWidgetItem(priceText));
        m_dataTable->setItem(i, 2, new QTableWidgetItem(
                                   QStringLiteral("%1").arg(p.baselinePower, 0, 'f', 1)));
    }
}

void OverviewPage::applyStates()
{
    TaskState ts = m_app->m_taskState;
    const bool loading = (ts == TaskState::Loading);
    const bool ready = (ts == TaskState::Ready);
    const bool confirmed = (ts == TaskState::Confirmed);
    const bool error = (ts == TaskState::Error);
    const bool saved = (ts == TaskState::Saved);

    qDebug()<<taskStateToString(m_app->m_taskState);
    m_loadPlanBtn->setDisabled(loading);      // 返回总览始终可用
    if(loading)emit disableSceneCombox();
    else emit enableSceneCombox();
}

void OverviewPage::onLoadSamplePlan()
{
    // 当前工作区不空，且不是异常状态->二次确认是否载入演示用例
    if(m_app->m_taskState!=TaskState::Empty && m_app->m_taskState!=TaskState::Error){
        const auto answer = QMessageBox::question(this,"确认载入",
                                                  "当前工作区已存在方案，继续载入会覆盖当前方案，是否确认继续？",
                            QMessageBox::Yes|QMessageBox::No,QMessageBox::No);
        if(answer == QMessageBox::No) return ;
    }
    // 确认载入演示用例 并 完成跳转
    m_app->updateSamplePlanData();
    // 状态由载入动作直接决定，不再依赖渲染回调来推进
    m_app->setTaskState(m_app->m_planData.scene == Scene::DataError
                            ? TaskState::Error : TaskState::Ready);
    QMessageBox::information(this,"载入成功","已载入演示用例");
    m_app->m_isFisrtDisplay = true;
    m_app->m_planData.samplePlanLoaded =true;
    changePlanData();
    emit loadSamplePlan();
    emit jumpToPlanView();
}

void OverviewPage::onToggleTable()
{
    const bool visible = m_dataTableBox->isVisible();
    m_dataTableBox->setVisible(!visible);
    m_lookTableBtn->setText(!visible?"隐藏数据表":"查看数据表");
    // 隐藏/显示交给布局自动重新分配空间即可；
    // 之前手动 resetHeight()/reshapeSize() 只改了内部 m_plotRect，
    // 而 paintEvent 每次都按控件尺寸重算，改动会被覆盖，属于无效代码。
}

void OverviewPage::changePlanData()
{
    // 只负责渲染，不再推进任务状态：状态由「载入演示方案」「切场景」「恢复会话」
    // 这些显式动作决定。否则启动恢复出来的"已确认"会被渲染流程改回"就绪"。
    applyStates();
    QTimer::singleShot(600,this,[this](){
        QVector<double> prices;
        prices.reserve(m_app->m_planData.points.size());
        for (const SamplePoint &p : m_app->m_planData.points) {
            prices.append(p.price);
        }

        // 1.修改曲线图
        m_lineChartWidget->setType(LineChartWidget::LineChartType::PRICE);
        m_lineChartWidget->setData(m_app->m_planData.points);
        m_lineChartWidget->setBaseLine(prices);
        // m_lineChart->setCurrents(m_app->m_planData.currentPower);

        // 数据异常场景明确提示缺失时段，且不计算总额
        if (m_app->m_currentState == Scene::DataError) {
            m_labelAnomaly->setText(QStringLiteral("12:00电价缺失"));
            m_labelAnomaly->show();
        } else {
            m_labelAnomaly->hide();
        }

        fillPlanTable();
        applyStates();
    });
}

void OverviewPage::resetDataTable()
{
    changePlanData();
}


}
