#include "mainwindow.h"

#include <QFrame>

namespace {

// 左侧导航按钮：选中态、悬停态全部交给 QSS 的 [nav="true"] 规则渲染
QPushButton *makeNavButton(const QString &text, int pageIndex, QWidget *parent)
{
    auto *btn = new QPushButton(text, parent);
    btn->setProperty("nav", true);
    btn->setProperty("pageIndex", pageIndex);
    btn->setCheckable(true);
    btn->setCursor(Qt::PointingHandCursor);
    return btn;
}

QFrame *makeDivider(QWidget *parent, int w = 1, int h = 24)
{
    auto *line = new QFrame(parent);
    line->setProperty("divider", true);
    line->setFixedSize(w, h);
    return line;
}

} // namespace

namespace vpp{

    MainWindow::MainWindow(QWidget *parent)
        : QMainWindow(parent)
    {
        //设置窗口大小
        setWindowTitle(QStringLiteral("虚拟电厂工作台 Demo"));
        resize(1280,800);
        setMinimumSize(1100,700);

        // 初始化
        // // 外观界面元素
        initUI();
        // // 获取上次数据
        initData();

        // 初始化信号与槽
        // //左侧边栏控制页面跳转
        connect(m_overviewBtn,&QPushButton::clicked,this,&MainWindow::onNavClicked);
        connect(m_planViewBtn,&QPushButton::clicked,this,&MainWindow::onNavClicked);
        connect(m_historyBtn,&QPushButton::clicked,this,&MainWindow::onNavClicked);
        // //右侧设置弹出Dialog
        connect(m_settingBtn,&QPushButton::clicked,this,&MainWindow::onOpenSetting);
        // // 不同页面间的跳转请求
        /*方案预览页 -> 总览页*/
        connect(m_planViewPage,&PlanViewpage::jumpToOverview,this,[=](){
            m_stackWidget->setCurrentIndex(0);
        });
        /*方案预览页 -> 历史记录页*/
        connect(m_planViewPage,&PlanViewpage::jumpToHistory,this,[=](){
            m_stackWidget->setCurrentIndex(2);
        });
        /*历史记录页 -> 总览页*/
        connect(m_historyPage,&HistoryPage::jumpToOverview,this,[=](){
            m_stackWidget->setCurrentIndex(0);
        });
        /*总览页 -> 方案预览页*/
        connect(m_overviewPage,&OverviewPage::jumpToPlanView,this,[=](){
            m_stackWidget->setCurrentIndex(1);
        });
        // // 场景(scene)选择框的选取会影响到全局状态中的场景(scene)
        connect(m_overviewPage,&OverviewPage::disableSceneCombox,this,[=](){
            m_sceneCombox->setEnabled(false);
        });
        connect(m_overviewPage,&OverviewPage::enableSceneCombox,this,[=](){
            m_sceneCombox->setEnabled(true);
        });
        connect(m_planViewPage,&PlanViewpage::disableSceneCombox,this,[=](){
            m_sceneCombox->setEnabled(false);
        });
        connect(m_planViewPage,&PlanViewpage::enableSceneCombox,this,[=](){
            m_sceneCombox->setEnabled(true);
        });
        connect(m_sceneCombox,&QComboBox::currentIndexChanged,this,&MainWindow::changeGlobalScene);
        connect(m_overviewPage,&OverviewPage::loadSamplePlan,m_planViewPage,&PlanViewpage::changePlanData);
        connect(m_historyPage,&HistoryPage::onOpenRecord,this,[=](){
            m_stackWidget->setCurrentIndex(1);
        });
        connect(m_historyPage,&HistoryPage::onOpenRecord,m_planViewPage,&PlanViewpage::loadRecordToCurrentPlan);
        connect(m_settingDialog,&SettingDialog::refreshHistory,m_historyPage,&HistoryPage::refreshList);
        // 订阅全局状态变化，同步到底部状态栏
        connect(m_app,&AppState::onTaskStateChanged,this,[=](){
            m_statusBar->showMessage(QStringLiteral("场景：%1      状态：%2       当前工作区方案ID：%3")
                                     .arg(sceneToString(m_app->m_currentState),
                                              taskStateToString(m_app->m_taskState),
                                              m_app->m_recordID.isEmpty()?"暂未加载方案":m_app->m_recordID));
        });
        connect(m_app,&AppState::onPlanDataChanged,this,[=](){
            m_statusBar->showMessage(QStringLiteral("场景：%1      状态：%2       当前工作区方案ID：%3")
                                         .arg(sceneToString(m_app->m_currentState),
                                              taskStateToString(m_app->m_taskState),
                                              m_app->m_recordID.isEmpty()?"暂未加载方案":m_app->m_recordID));
        });
        // 处理每一次页面跳转的全局动作
        connect(m_stackWidget,&QStackedWidget::currentChanged,this,&MainWindow::onPageChanged);

        // 恢复上次退出时保存的工作区：方案数据 + 任务状态 + 只读标记。
        // 必须放在所有 connect 之后，页面才能收到信号完成首屏渲染。
        if (m_app->restoreSession()) {
            QSignalBlocker blocker(m_sceneCombox);   // 仅同步显示，不触发场景切换与确认框
            m_sceneCombox->setCurrentIndex(int(m_app->m_currentState));
        }
    }

    void MainWindow::initUI(){
        // 整体容器
        QWidget *central = new QWidget();
        central->setObjectName(QStringLiteral("appRoot"));
        QHBoxLayout *rootLayout = new QHBoxLayout(central);
        rootLayout->setContentsMargins(0,0,0,0);
        rootLayout->setSpacing(0);

        // ===== 左侧 侧边栏 =====
        QWidget *leftTabWidget = new QWidget(central);
        leftTabWidget->setObjectName(QStringLiteral("sideBar"));
        leftTabWidget->setFixedWidth(208);
        QVBoxLayout *leftTabVL = new QVBoxLayout(leftTabWidget);
        leftTabVL->setContentsMargins(14,18,14,16);
        leftTabVL->setSpacing(6);

        // 品牌区：色块 Logo + 名称 + 英文副标
        QHBoxLayout *brandHL = new QHBoxLayout();
        brandHL->setSpacing(10);
        QLabel *brandMark = new QLabel(QStringLiteral("VP"), leftTabWidget);
        brandMark->setObjectName(QStringLiteral("brandMark"));
        brandMark->setFixedSize(36,36);
        brandMark->setAlignment(Qt::AlignCenter);
        QVBoxLayout *brandTextVL = new QVBoxLayout();
        brandTextVL->setContentsMargins(0,0,0,0);
        brandTextVL->setSpacing(1);
        QLabel *brandName = new QLabel(QStringLiteral("虚拟电厂"), leftTabWidget);
        brandName->setProperty("role","brand");
        QLabel *brandSub = new QLabel(QStringLiteral("ENERGY WORKBENCH"), leftTabWidget);
        brandSub->setProperty("role","brandSub");
        brandTextVL->addWidget(brandName);
        brandTextVL->addWidget(brandSub);
        brandHL->addWidget(brandMark);
        brandHL->addLayout(brandTextVL);
        brandHL->addStretch(1);
        leftTabVL->addLayout(brandHL);
        leftTabVL->addSpacing(22);

        // 导航
        QLabel *navCaption = new QLabel(QStringLiteral("工作台"), leftTabWidget);
        navCaption->setProperty("role","caption");
        leftTabVL->addWidget(navCaption);
        leftTabVL->addSpacing(2);

        m_overviewBtn = makeNavButton(QStringLiteral("总览"), 0, leftTabWidget);
        m_planViewBtn = makeNavButton(QStringLiteral("方案预览"), 1, leftTabWidget);
        m_historyBtn  = makeNavButton(QStringLiteral("历史记录"), 2, leftTabWidget);
        m_overviewBtn->setChecked(true);
        leftTabVL->addWidget(m_overviewBtn);
        leftTabVL->addWidget(m_planViewBtn);
        leftTabVL->addWidget(m_historyBtn);
        leftTabVL->addStretch(1);

        // 侧栏底部说明
        QLabel *sideFoot = new QLabel(QStringLiteral("演示数据均保存在本机\n本地模拟 · v0.1"), leftTabWidget);
        sideFoot->setProperty("role","caption");
        sideFoot->setWordWrap(true);
        leftTabVL->addWidget(sideFoot);

        // ===== 右侧 展示栏 =====
        QWidget *rightDisplayWidget = new QWidget(central);
        QVBoxLayout *rightDisplayVL = new QVBoxLayout(rightDisplayWidget);
        rightDisplayVL->setContentsMargins(0,0,0,0);
        rightDisplayVL->setSpacing(0);

        // // 展示栏TopBar
        QWidget *topBarWidget = new QWidget(rightDisplayWidget);
        topBarWidget->setObjectName(QStringLiteral("topBar"));
        topBarWidget->setFixedHeight(76);
        QHBoxLayout *topBarHL = new QHBoxLayout(topBarWidget);
        topBarHL->setContentsMargins(24,0,24,0);
        topBarHL->setSpacing(12);

        // 当前页标题
        QVBoxLayout *titleVL = new QVBoxLayout();
        titleVL->setContentsMargins(0,0,0,0);
        titleVL->setSpacing(2);
        m_pageTitle = new QLabel(QStringLiteral("总览"), topBarWidget);
        m_pageTitle->setProperty("role","h1");
        m_pageSub = new QLabel(QStringLiteral("资源与电价概况"), topBarWidget);
        m_pageSub->setProperty("role","sub");
        titleVL->addWidget(m_pageTitle);
        titleVL->addWidget(m_pageSub);
        topBarHL->addLayout(titleVL);
        topBarHL->addSpacing(20);

        QLabel *sceneCaption = new QLabel(QStringLiteral("场景"), topBarWidget);
        sceneCaption->setProperty("role","caption");
        m_sceneCombox = new QComboBox(topBarWidget);
        m_sceneCombox->addItem(QStringLiteral("正常日")); // 0
        m_sceneCombox->addItem(QStringLiteral("晚高峰")); // 1
        m_sceneCombox->addItem(QStringLiteral("数据异常"));// 2
        m_sceneCombox->setFixedWidth(132);
        m_sceneCombox->setCursor(Qt::PointingHandCursor);

        // 标签与下拉框捆绑：历史记录页整组隐藏，避免只留下一个孤立的“场景”字样
        m_sceneGroup = new QWidget(topBarWidget);
        QHBoxLayout *sceneHL = new QHBoxLayout(m_sceneGroup);
        sceneHL->setContentsMargins(0,0,0,0);
        sceneHL->setSpacing(8);
        sceneHL->addWidget(sceneCaption);
        sceneHL->addWidget(m_sceneCombox);
        topBarHL->addWidget(m_sceneGroup);
        topBarHL->addStretch(1);

        QLabel *dateLabel = new QLabel(QDate::currentDate().toString(QStringLiteral("yyyy.MM.dd")), topBarWidget);
        dateLabel->setProperty("role","sub");
        topBarHL->addWidget(dateLabel, 0, Qt::AlignVCenter);
        topBarHL->addWidget(makeDivider(topBarWidget), 0, Qt::AlignVCenter);

        m_modeLabel = new QLabel(QStringLiteral("本地模拟"), topBarWidget);
        m_modeLabel->setProperty("role","chipAccent");
        // 顶栏名称取上次保存的设置，重启后与设置里保持一致
        m_userLabel = new QLabel(SettingDialog::savedDisplayName(), topBarWidget);
        m_userLabel->setProperty("role","chip");
        m_settingBtn = new QPushButton(QStringLiteral("设置"), topBarWidget);
        m_settingBtn->setCursor(Qt::PointingHandCursor);
        // 胶囊类标签按内容高度垂直居中，避免被 QHBoxLayout 拉伸成整条顶栏高
        topBarHL->addWidget(m_modeLabel, 0, Qt::AlignVCenter);
        topBarHL->addWidget(m_userLabel, 0, Qt::AlignVCenter);
        topBarHL->addWidget(m_settingBtn, 0, Qt::AlignVCenter);
        rightDisplayVL->addWidget(topBarWidget);

        // // 展示不同方案的页面栈（资源+曲线+电功率+操作）
        m_stackWidget = new QStackedWidget(rightDisplayWidget);
        m_overviewPage = new OverviewPage(m_stackWidget);
        m_planViewPage = new PlanViewpage(m_stackWidget);
        m_historyPage = new HistoryPage(m_stackWidget);
        m_stackWidget->addWidget(m_overviewPage);
        m_stackWidget->addWidget(m_planViewPage);
        m_stackWidget->addWidget(m_historyPage);
        rightDisplayVL->addWidget(m_stackWidget,1);

        m_statusBar = statusBar();
        m_statusBar->setSizeGripEnabled(false);
        m_statusBar->showMessage(QStringLiteral("场景：正常日        状态：空        当前工作区方案ID：空"));

        rootLayout->addWidget(leftTabWidget);
        rootLayout->addWidget(rightDisplayWidget,1);
        setCentralWidget(central);
    }

    void MainWindow::initData()
    {

    }

    void MainWindow::onNavClicked()
    {
        // 获取发送信号的对象的指针,尝试将其转换为QPushButton类型
        QPushButton *button = qobject_cast<QPushButton *>(sender());
        // 0.是否正确接收到了按钮对象
        if(!button || !m_stackWidget)return ;

        // 规格：切页保留当前方案、不清空当前任务，也不需要确认框
        const int page = button->property("pageIndex").toInt();
        m_stackWidget->setCurrentIndex(page);
        // 场景选择框的显隐统一由 onPageChanged 处理（整组联动）
        // 切到历史页时刷新记录列表（静默，不弹提示）
        if (page == 2) m_historyPage->refreshList();

        // 按钮状态
        const int cur = m_stackWidget->currentIndex();
        m_overviewBtn->setChecked(cur == 0);
        m_planViewBtn->setChecked(cur == 1);
        m_historyBtn->setChecked(cur == 2);

    }

    void MainWindow::onOpenSetting()
    {
        if(!m_settingDialog){
            m_settingDialog = new SettingDialog(this);
            connect(m_settingDialog,&SettingDialog::displayNameSaved,
                    this,&MainWindow::onDisplayNameChanged);
        }
        m_settingDialog->refresh();
        m_settingDialog->exec();
    }

    void MainWindow::onDisplayNameChanged(const QString& name)
    {
        m_userLabel->setText(name);
    }

    void MainWindow::loadRecordToCurrentPlan()
    {
        m_planViewBtn->setChecked(true);
        m_stackWidget->setCurrentIndex(1);
        emit readOnlyCurrentPlan();
    }

    void MainWindow::changeGlobalScene(int index)
    {
        // 旧场景以共享状态为准，不依赖控件上额外的属性（之前依赖未赋值的 lastIndex，取到 0）
        const int oldIndex = int(m_app->m_currentState);

        if(m_app->m_taskState == TaskState::Ready)// 有未确认方案
        {
            const auto ans = QMessageBox::question(this,"切换场景",
                                    "切换场景将清除当前未保存的方案，是否继续?",
                                                   QMessageBox::Yes|QMessageBox::No,QMessageBox::No);
            if(ans == QMessageBox::No){
                // 取消：下拉框恢复原场景，工作区保持不动
                QSignalBlocker blocker(m_sceneCombox); // 防止递归无限触发
                m_sceneCombox->setCurrentIndex(oldIndex);
                return ;
            }
        }

        Scene target = Scene::NormalDay;
        switch (index)
        {
            case 0: target = Scene::NormalDay;   break;
            case 1: target = Scene::EveningPeak; break;
            case 2: target = Scene::DataError;   break;
            default: return;
        }

        // 继续：按新场景重建数据，并把工作区清空（任务状态回到 Empty）
        m_app->setScene(target);

        // 保证下拉框与共享状态一致
        QSignalBlocker blocker(m_sceneCombox);
        m_sceneCombox->setCurrentIndex(index);
    }

    void MainWindow::onPageChanged(int index)
    {
        // 顶栏标题跟随页面切换
        if(m_pageTitle && m_pageSub){
            switch(index){
            case 0:
                m_pageTitle->setText(QStringLiteral("总览"));
                m_pageSub->setText(QStringLiteral("资源与电价概况"));
                break;
            case 1:
                m_pageTitle->setText(QStringLiteral("方案预览"));
                m_pageSub->setText(QStringLiteral("策略对比与方案确认"));
                break;
            case 2:
                m_pageTitle->setText(QStringLiteral("历史记录"));
                m_pageSub->setText(QStringLiteral("已保存的方案快照"));
                break;
            default:
                break;
            }
        }

        // 左侧导航栏 按钮的选中状态
        m_overviewBtn->setChecked(index == 0);
        m_planViewBtn->setChecked(index == 1);
        m_historyBtn->setChecked(index ==2);

        // 场景选择框的显隐（标签与下拉框作为一个整体）
        if(m_sceneGroup) m_sceneGroup->setVisible(index != 2);
    }

    MainWindow::~MainWindow() = default;

    void MainWindow::closeEvent(QCloseEvent *event)
    {
        // 退出时把顶栏当前名称写回设置，保证下次启动读到的是最新值。
        // 设置对话框里点"保存"时也写过一次，这里是兜底（例如改了名字后未走保存流程）。
        if (m_userLabel) {
            SettingDialog::saveDisplayName(m_userLabel->text());
        }

        // 每次退出都把当前方案与任务状态写入会话文件，供下次启动恢复。
        // 写失败不能阻塞退出，只在状态栏提示原因。
        const QString error = m_app->saveSession();
        if (!error.isEmpty()) {
            qWarning() << "会话保存失败：" << error;
            if (m_statusBar) {
                m_statusBar->showMessage(QStringLiteral("会话保存失败：%1").arg(error), 5000);
            }
        }
        QMainWindow::closeEvent(event);
    }
}