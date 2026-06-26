#pragma once
#include <QWidget>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QProgressBar>
#include <QTextEdit>
#include <QLabel>
#include <QTableWidget>
#include <QTabWidget>
#include "QuantizeViewModel.h"

/**
 * @brief QuantizeWidget - 模型量化页面
 *
 * 布局：
 *   上：配置区（模型选择、量化方式、数据集、参数）
 *   中：进度 + 日志
 *   下：TabWidget（量化任务历史 | 模型注册表）
 */
class QuantizeWidget : public QWidget
{
    Q_OBJECT
public:
    explicit QuantizeWidget(QWidget* parent = nullptr);

private slots:
    void onStartQuant();
    void onProgressChanged(double p);
    void onLogAppended(const QString& text);
    void onQuantFinished(bool success);
    void onMethodChanged(int idx);
    void onRegisterSelected();
    void refreshTables();
    void refreshModelCombo();       // 刷新模型注册表下拉
    void refreshDatasetCombo();     // 刷新数据集注册表下拉

private:
    void setupUi();
    void bindViewModel();
    QString methodDescription(const QString& method) const;
    QString currentModelPath() const;

    QuantizeViewModel* m_vm                 = nullptr;
    QComboBox*         m_modelCombo         = nullptr;  // 注册表下拉
    QPushButton*       m_btnRefreshModels   = nullptr;
    QPushButton*       m_btnBrowseModel     = nullptr;
    QLabel*            m_modelPathLbl       = nullptr;
    QComboBox*         m_methodCb           = nullptr;
    QLabel*            m_methodDesc         = nullptr;
    QComboBox*         m_datasetCombo       = nullptr;  // 数据集注册表下拉
    QPushButton*       m_btnRefreshDs       = nullptr;
    QPushButton*       m_btnBrowseData      = nullptr;  // 兜底手动选择
    QLineEdit*         m_taskNameEdit       = nullptr;
    QLineEdit*         m_imgszeEdit         = nullptr;
    QLineEdit*         m_batchEdit          = nullptr;
    QLineEdit*         m_outputEdit         = nullptr;
    QPushButton*       m_btnBrowseOut       = nullptr;
    QPushButton*       m_btnStart           = nullptr;
    QPushButton*       m_btnStop            = nullptr;
    QProgressBar*      m_progress           = nullptr;
    QTextEdit*         m_logEdit            = nullptr;
    QLabel*            m_statusLbl          = nullptr;
    QTabWidget*        m_tabs               = nullptr;
    QTableWidget*      m_taskTable          = nullptr;
    QTableWidget*      m_registryTable      = nullptr;
    QPushButton*       m_btnRegister        = nullptr;

    QString            m_manualModelPath;
    QList<QVariantMap> m_datasetRows;  // 缓存数据集注册表行
};
