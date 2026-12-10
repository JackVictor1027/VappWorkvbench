#ifndef PLAN_PAGE_H
#define PLAN_PAGE_H

#include <QWidget>
#include <QVBoxLayout>
#include <QLabel>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QComboBox>
#include <QPushButton>
#include <QTableWidget>
#include <QHeaderView>
#include <QFileDialog>
#include <QJsonObject>
#include <QJsonArray>
#include <QMessageBox>
#include <QDateTime>
#include <QTimer>
#include "../custom-widgets/linechart-widget.h"
#include "../../core/appstate.h"
#include "../../core/Type.h"

namespace vpp {

class PlanViewpage : public QWidget
{
    Q_OBJECT
public:
    explicit PlanViewpage(QWidget *parent = nullptr);

signals:
    void jumpToOverview();
    void jumpToHistory();
    void disableSceneCombox();
    void enableSceneCombox();
public slots:
    void changePlanData();
    void changeTaskState();
    void loadRecordToCurrentPlan();
private slots:
    void changeStrategy(int index);

    void onExport();
    void confirmPlan();
private:
    AppState* m_app = AppState::getInstance();
    QPushButton *m_returnBtn = nullptr;
    QPushButton *m_exportBtn = nullptr;
    QPushButton *m_reloadBtn = nullptr;
    QPushButton *m_historyBtn = nullptr;
    QPushButton *m_confirmBtn = nullptr;
    LineChartWidget *m_lineChart = nullptr;
    QComboBox *m_strategySelectCombo = nullptr;
    QTableWidget *m_planTableWidget = nullptr;

    QLabel *m_topLabel = nullptr;
    QLabel *m_baselineLabel = nullptr;
    QLabel *m_currentLabel = nullptr;
    QLabel *m_savingLabel = nullptr;
    QLabel *m_statusLabel = nullptr;

    void onLoadSanmplePlan();
    void init();
    void buildUI();
    void fillPlanTable();
    void applyStates();

};
}

#endif // PLAN_PAGE_H
