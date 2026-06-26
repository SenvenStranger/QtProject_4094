#pragma once
#include <QWidget>
#include <QLabel>
#include <QTableWidget>
#include <QProgressBar>
#include <QPushButton>
#include <QComboBox>
#include <QSplitter>
#include <QThread>
#include <QMutex>
#include <QPixmap>
#include "AutoLabelViewModel.h"
#include "ImageCanvas.h"

/**
 * @brief AutoLabelWidget - 自动打标页面
 *
 * 左：标注结果查看器 | 中：图像画布（带标注框）| 右：控制面板
 */
class AutoLabelWidget : public QWidget
{
    Q_OBJECT
public:
    explicit AutoLabelWidget(QWidget* parent = nullptr);
    ~AutoLabelWidget();

private slots:
    void onImagesChanged();
    void onCurrentImageChanged(int index);
    void onBoxesChanged();
    void onProgressChanged(double p, const QString& status);
    void onImportClicked();
    void onAutoLabelAllClicked();
    void onStopClicked();
    void onExportYOLOClicked();
    void onExportCOCOClicked();
    void onModelComboChanged(int index);
    void onDeleteAnnotationsClicked();
    void onDeleteAllAnnotationsClicked();
    void onAutoLabelOneClicked();   // 当前图片单独打标
    void onResultItemClicked(int row, int col);
    void onDatasetComboChanged(int index);  // 数据集切换
    void onDeleteImageClicked();            // 删除已导入图片

private:
    void setupUi();
    void bindViewModel();
    void refreshResultList();        // 刷新标注结果列表
    void refreshCanvas();
    void updateButtonStates();      // 统一更新按钮使能状态
    void refreshDatasetCombo();     // 刷新数据集下拉框

    AutoLabelViewModel* m_vm        = nullptr;
    QTableWidget*       m_resultList = nullptr;  // 标注结果列表
    QLabel*             m_statsLbl  = nullptr;   // 统计标签
    ImageCanvas*        m_canvasRaw  = nullptr;   // 原图画布
    ImageCanvas*        m_canvasLabeled = nullptr; // 标注画布
    QProgressBar*       m_progress  = nullptr;
    QLabel*             m_statusLbl = nullptr;
    QPushButton*       m_btnImport = nullptr;
    QPushButton*        m_btnAuto   = nullptr;
    QPushButton*        m_btnStop   = nullptr;
    QPushButton*        m_btnExpYOLO= nullptr;
    QPushButton*        m_btnExpCOCO= nullptr;
    QPushButton*        m_btnDelete = nullptr;
    QPushButton*        m_btnDeleteAll = nullptr;
    QPushButton*        m_btnAutoOne = nullptr;   // 当前图片打标
    QPushButton*        m_btnDeleteImage = nullptr;  // 删除已导入图片
    QComboBox*          m_modelCombo = nullptr;
    QLabel*             m_modelLbl   = nullptr;
    QComboBox*          m_datasetCb  = nullptr;
};
