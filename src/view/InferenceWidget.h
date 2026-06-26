#pragma once
#include <QWidget>
#include <QLabel>
#include <QPushButton>
#include <QComboBox>
#include <QProgressBar>
#include "InferenceViewModel.h"
class PythonBridge;  // 前向声明

#include <QTextEdit>
#include <QScrollBar>

class ImageCanvas;
class QSplitter;

class InferenceWidget : public QWidget
{
    Q_OBJECT
public:
    explicit InferenceWidget(QWidget* parent = nullptr);

private slots:
    void onBoxesChanged();
    void onInferDone(double ms);
    void onInferError(const QString& msg);
    void onRefreshModels();
    void onRefreshDatasets();
    void onInferProgress(double progress, const QString& step, const QString& msg);
    void onPrevImage();
    void onNextImage();

private:
    void setupUi();
    void bindViewModel();
    void switchToCurrentImage();
    void onBatchImageDone(const QString& imagePath, double ms, int boxCount);

    // 分批推理
    static constexpr int BATCH_SIZE = 50;
    void startNextBatch();
    void onBatchChunkFinished(double ms);

    InferenceViewModel* m_vm      = nullptr;
    QLabel*             m_imgPathLbl  = nullptr;
    QLabel*             m_modelLbl    = nullptr;
    QLabel*             m_timeLbl     = nullptr;
    QLabel*             m_resultLbl   = nullptr;
    QPushButton*        m_btnSelImg   = nullptr;
    QComboBox*          m_datasetCombo = nullptr;
    QPushButton*        m_btnRefreshDs = nullptr;
    QComboBox*          m_modelCombo  = nullptr;
    QPushButton*        m_btnBrowseModel = nullptr;
    QPushButton*        m_btnRefreshModels = nullptr;
    QPushButton*        m_btnInfer    = nullptr;
    QPushButton*        m_btnBatch   = nullptr;
    QPushButton*        m_btnPrev     = nullptr;
    QPushButton*        m_btnNext     = nullptr;
    QProgressBar*       m_inferProgressBar = nullptr;
    QLabel*             m_inferStepLbl    = nullptr;
    QTextEdit*          m_logEdit         = nullptr;
    QStringList         m_imageList;
    int                 m_imageIndex = 0;
    QString             m_folderPath;
    bool                m_inDialog   = false;   // 对话框打开中，禁止触发推理相关回调
    bool                m_batchMode  = false;
    int                 m_batchDone  = 0;
    int                 m_batchStart = 0;       // 当前批次起始索引
    QString             m_batchTempDir;           // 当前批次的临时子文件夹
    double              m_batchTotalMs = 0;       // 累计推理耗时
    int                 m_batchTotalBoxes = 0;    // 累计检测框数

    // 推理结果可视化画布
    ImageCanvas*        m_canvas      = nullptr;
};
