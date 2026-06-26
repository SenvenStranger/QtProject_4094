#pragma once
#include <QMainWindow>
#include <QListWidget>
#include <QStackedWidget>
#include <QLabel>
#include <QStatusBar>
#include "MainViewModel.h"

class AutoLabelWidget;
class TrainWidget;
class InferenceWidget;
class QuantizeWidget;
class ManualLabelWidget;
class StatusBarWidget;
class InferenceHistoryWidget;
class TrainResultWidget;

/**
 * @brief MainWindow - 主窗口
 *
 * 左侧导航栏 + 右侧堆叠页面，遵循 MVVM 绑定。
 */
class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private slots:
    void onNavChanged(int row);
    void onPageChanged(int page);
    void onProjectInit();
    void onError(const QString& msg);
    void onStatusMessage(const QString& msg);
    void openProject();

private:
    void setupUi();
    void setupNav();
    void bindViewModel();
    void applyStyle();

    MainViewModel*    m_vm       = nullptr;
    QListWidget*      m_navBar   = nullptr;
    QStackedWidget*   m_stack    = nullptr;
    StatusBarWidget*  m_statusW  = nullptr;

    AutoLabelWidget*    m_autoLabelPage  = nullptr;
    TrainWidget*        m_trainPage      = nullptr;
    InferenceWidget*    m_inferPage      = nullptr;
    QuantizeWidget*     m_quantizePage   = nullptr;
    ManualLabelWidget*       m_manualLabelPage   = nullptr;
    InferenceHistoryWidget*  m_historyPage       = nullptr;
    TrainResultWidget*       m_resultPage        = nullptr;
};
