#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QStackedWidget>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QComboBox>
#include <QLabel>
#include <QDate>
#include <QCloseEvent>
#include <QFileDialog>
#include <QStatusBar>
#include <QSignalBlocker>
#include "./ui/pages/history-page.h"
#include "./ui/pages/overview-page.h"
#include "./ui/pages/plan-page.h"
#include "./ui/dialogs/setting-dialog.h"
#include "./core/Type.h"

namespace vpp{

class HistoryPage;
class OverviewPage;
class PlanViewpage;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent* event)override;

private:
    // 共享全局状态
    AppState *m_app = AppState::getInstance();
    // 顶栏固定文字
    // 已在main.cpp 启动时设定死

    // 左侧导航栏
    OverviewPage *m_overviewPage;
    PlanViewpage *m_planViewPage;
    HistoryPage *m_historyPage;
    QPushButton *m_overviewBtn;
    QPushButton *m_planViewBtn;
    QPushButton *m_historyBtn;

    // 右侧展示区
    QLabel *m_pageTitle = nullptr;
    QLabel *m_pageSub = nullptr;
    QLabel *m_modeLabel;
    QLabel *m_errorLabel;
    QLabel *m_userLabel;
    QWidget *m_sceneGroup = nullptr;   // 场景标签 + 下拉框整体显隐
    QComboBox *m_sceneCombox;
    QPushButton *m_settingBtn;
    SettingDialog *m_settingDialog = nullptr;
    QStackedWidget *m_stackWidget;

    // 底部状态栏 - 只读，用户不可以手动修改
    QStatusBar *m_statusBar = nullptr;

    void initUI();
    void initData();

private slots:
    void onNavClicked();
    void onOpenSetting();
    void onDisplayNameChanged(const QString& name);
    void loadRecordToCurrentPlan();
    void changeGlobalScene(int index);
    void onPageChanged(int index);
signals:
    void readOnlyCurrentPlan();
};
}
#endif // MAINWINDOW_H
