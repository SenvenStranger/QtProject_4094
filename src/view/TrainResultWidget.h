#pragma once
#include <QWidget>
#include <QTableWidget>
#include <QLabel>
#include <QGroupBox>
#include <QFormLayout>
#include <QPushButton>
#include <QLineEdit>
#include <QTextEdit>

/**
 * @brief TrainResultWidget - 训练结果查看页面
 *
 * 左侧：训练任务列表（可点击选择某一任务）
 * 右侧：选中任务的详细信息（配置、指标、模型路径）
 */
class TrainResultWidget : public QWidget
{
    Q_OBJECT
public:
    explicit TrainResultWidget(QWidget* parent = nullptr);

private slots:
    void onTaskSelected(int row, int col);
    void onRefresh();
    void onOpenModelDir();

private:
    void setupUi();
    void loadTaskList();
    void showTaskDetail(int taskId);

    QTableWidget*   m_taskTable   = nullptr;
    QPushButton*    m_btnRefresh  = nullptr;

    // 详情区控件
    QLabel*  m_lblTaskName   = nullptr;
    QLabel*  m_lblModelType  = nullptr;
    QLabel*  m_lblDataset    = nullptr;
    QLabel*  m_lblStatus     = nullptr;
    QLabel*  m_lblProgress   = nullptr;
    QLabel*  m_lblCreateTime = nullptr;
    QLabel*  m_lblModelPath  = nullptr;

    // 性能指标
    QLabel*  m_lblBestMap50     = nullptr;
    QLabel*  m_lblFinalBoxLoss  = nullptr;
    QLabel*  m_lblFinalClsLoss  = nullptr;
    QLabel*  m_lblFinalDflLoss  = nullptr;

    QTextEdit* m_txtConfig      = nullptr;

    QPushButton* m_btnOpenDir    = nullptr;

    QList<QVariantMap> m_taskRows;  // 缓存任务列表数据
};
