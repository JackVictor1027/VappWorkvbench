#ifndef OVERVIEW_PAGE_H
#define OVERVIEW_PAGE_H

#include <QWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QString>
#include <QFormLayout>
#include <QLabel>
#include <QTableWidget>
#include <QHeaderView>
#include <QTimer>
#include <QMessageBox>
#include "../custom-widgets/linechart-widget.h"
#include "../../core/appstate.h"
// 总览页

namespace vpp {

class OverviewPage : public QWidget
{
    Q_OBJECT
public:
    explicit OverviewPage(QWidget *parent = nullptr);

private:
    AppState* m_app = AppState::getInstance();
    // 标题栏

    // 资源栏

    // 电价曲线栏
    LineChartWidget* m_lineChartWidget = nullptr;
    QLabel* m_labelAnomaly = nullptr;
    // 数据表
    QGroupBox *m_dataTableBox = nullptr;
    QTableWidget *m_dataTable = nullptr;

    // 操作区
    QPushButton *m_lookTableBtn;
    QPushButton *m_resetViewBtn;
    QPushButton *m_loadPlanBtn;

    // 私有方法
    void buildUI();
    void fillPlanTable();
    void applyStates();

public slots:

private slots:
    void onLoadSamplePlan();
    void onToggleTable();
    void changePlanData(); // 修改页面上有关方案的所有数据信息
    void resetDataTable();
signals:
    void loadSamplePlan();
    void jumpToPlanView();
    void disableSceneCombox();
    void enableSceneCombox();
};
}

#endif // OVERVIEW_PAGE_H
