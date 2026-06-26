#pragma once
#include <QWidget>
#include <QProgressBar>
#include <QTextEdit>
#include <QPushButton>
#include <QComboBox>
#include <QLineEdit>
#include <QLabel>
#include <QTableWidget>

#include "TrainViewModel.h"
#include "TrainTaskTableWidget.h"
#include "TrainingChartWidget.h"

class TrainWidget : public QWidget
{
    Q_OBJECT
public:
    explicit TrainWidget(QWidget* parent = nullptr);

private slots:
    void onStartTrain();
    void onProgressChanged(double p);
    void onLogAppended(const QString& text);
    void onTrainFinished(bool success);
    void refreshDatasetCombo();    // 从数据集注册表刷新下拉

private:
    void setupUi();
    void bindViewModel();

    TrainViewModel* m_vm           = nullptr;
    QComboBox*      m_modelCb      = nullptr;
    QComboBox*      m_datasetCombo = nullptr;   // 从数据集注册表选
    QPushButton*    m_btnRefreshDs = nullptr;   // 刷新下拉
    QPushButton*    m_btnBrowseDs  = nullptr;   // 手动浏览兜底
    QLineEdit*      m_trainDirEdit = nullptr;   // 训练集路径
    QPushButton*    m_btnBrowseTrainDir = nullptr;  // 浏览训练集
    QLineEdit*      m_valDirEdit   = nullptr;   // 验证集路径
    QPushButton*    m_btnBrowseValDir   = nullptr;  // 浏览验证集
    QLineEdit*      m_taskNameEdit = nullptr;
    QTextEdit*      m_configEdit   = nullptr;
    QPushButton*    m_btnStart     = nullptr;
    QPushButton*    m_btnStop      = nullptr;
    QProgressBar*   m_progress     = nullptr;
    QTextEdit*      m_logEdit      = nullptr;
    QLabel*         m_statusLbl    = nullptr;
    QTableWidget*   m_taskTable    = nullptr;

    QList<QVariantMap> m_datasetRows;  // 缓存注册表行，取路径用

    // 训练曲线图表（自定义 QPainter 组件，无 Qt Charts 依赖）
    TrainingChartWidget* m_chart = nullptr;
    static constexpr int IDX_BOX_LOSS = 0;
    static constexpr int IDX_CLS_LOSS = 1;
    static constexpr int IDX_DFL_LOSS = 2;
    static constexpr int IDX_MAP50    = 3;
};
