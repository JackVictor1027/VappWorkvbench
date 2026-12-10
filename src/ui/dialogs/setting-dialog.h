#ifndef SETTINGDIALOG_H
#define SETTINGDIALOG_H

#include <QWidget>
#include <QString>
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSettings>
#include <QPushButton>
#include <QMessageBox>
#include "../../io/history-store.h"
#include "../../core/appstate.h"

namespace vpp
{

class SettingDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SettingDialog(QWidget *parent = nullptr);
    void refresh();

    // 显示名称的读写统一走这里：顶栏启动时要读、设置对话框要读、退出时要写。
    // 集中一处避免 "ui/displayName" 这个 key 散落在多个 cpp 里。
    static QString savedDisplayName();
    static void saveDisplayName(const QString& name);

signals:
    void displayNameSaved(const QString& name);
    void refreshHistory();
private slots:
    void onSave();
    void onClearRecords();
    void applyState();
private:
    AppState *m_app = AppState::getInstance();
    QString m_displayName;
    QLineEdit *m_nameLineEdit = nullptr;
    QLabel *m_dataDir = nullptr;

    QPushButton *m_clearBtn = nullptr;
    QPushButton *m_saveBtn = nullptr;
    QPushButton *m_closeBtn = nullptr;
    QPushButton *m_cancelBtn = nullptr;

    void buildUI();
};

}

#endif // SETTINGDIALOG_H
