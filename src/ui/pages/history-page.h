#ifndef HISTORY_PAGE_H
#define HISTORY_PAGE_H

#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTableWidget>
#include <QHeaderView>
#include <QPushButton>
#include <QComboBox>
#include <QLabel>
#include <QMessageBox>
#include <QString>
#include <QFileDialog>
#include "../../core/appstate.h"
#include "../../io/history-store.h"
#include "../../core/Type.h"

namespace vpp{
class HistoryPage : public QWidget
{
    Q_OBJECT
public:
    explicit HistoryPage(QWidget *parent = nullptr);
    void refreshList();   // 供导航切页时静默刷新，不弹提示

signals:
    void jumpToOverview();
    void onOpenRecord();
private slots:
    void changePlanData();
    void changeFilter();
    void isWidgetForbidden();
    void exportRecord();
    void deleteRecord();
private:
    QVector<HistoryRecord> m_all;      // 全部记录
    QVector<HistoryRecord> m_filtered; // 按筛选后的记录

    QPushButton *m_returnBtn = nullptr;
    QPushButton *m_refreshBtn = nullptr;
    QPushButton *m_openBtn = nullptr;
    QPushButton *m_exportBtn = nullptr;
    QPushButton *m_deleteBtn = nullptr;
    AppState* m_app = AppState::getInstance();
    QComboBox *m_filterCombo = nullptr;
    QTableWidget *m_recordsTable = nullptr;
    QLabel *m_listHint = nullptr;   // 右上角条数提示

    void buildUI();
    void reloadAllHistory();
    void loadAllHistory();
    void fillRecordsTable(QVector<HistoryRecord> records);
    void openRecord();
};

}
#endif // HISTORY_PAGE_H
