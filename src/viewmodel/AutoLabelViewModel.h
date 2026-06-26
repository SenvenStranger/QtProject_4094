#pragma once
#include "BaseViewModel.h"
#include "ImageDataModel.h"
#include "AnnotationModel.h"
#include <QStringList>
#include <QFutureWatcher>

/**
 * @brief AutoLabelViewModel - 自动打标页面的 ViewModel
 *
 * 负责：
 *  - 图片导入 / 列表管理
 *  - 触发 Python 后端自动推理打标
 *  - 标注结果写入数据库
 *  - 批量导出（YOLO / COCO）
 */
class AutoLabelViewModel : public BaseViewModel
{
    Q_OBJECT
public:
    explicit AutoLabelViewModel(QObject* parent = nullptr);

    // 状态属性
    const QList<ImageRecord>& images()   const { return m_imageModel.images(); }
    ImageDataModel* imageModel()         { return &m_imageModel; }
    QString  datasetName()   const { return m_datasetName; }
    QStringList datasets()   const { return m_datasets; }
    QString  modelPath()     const { return m_modelPath; }
    int      currentIndex()  const { return m_currentIndex; }
    bool     isRunning()     const { return m_running; }
    double   progress()      const { return m_progress; }
    QString  statusText()    const { return m_statusText; }
    QStringList labels()     const { return m_annoModel->labels(); }
    const QList<DetectionBox>& currentBoxes() const { return m_annoModel->currentBoxes(); }

    // 命令
    Command* importImagesCmd()   { return m_importImagesCmd; }
    Command* autoLabelAllCmd()   { return m_autoLabelAllCmd; }
    Command* autoLabelOneCmd()   { return m_autoLabelOneCmd; }
    Command* stopCmd()           { return m_stopCmd; }
    Command* exportYOLOCmd()     { return m_exportYOLOCmd; }
    Command* exportCOCOCmd()     { return m_exportCOCOCmd; }
    Command* selectImageCmd()    { return m_selectImageCmd; }
    Command* addLabelCmd()       { return m_addLabelCmd; }
    Command* deleteAnnotationsCmd() { return m_deleteAnnotationsCmd; }
    Command* deleteAllAnnotationsCmd() { return m_deleteAllAnnotationsCmd; }
    Command* deleteImageCmd()       { return m_deleteImageCmd; }

public slots:
    void importImages(const QStringList& paths);
    void autoLabelAll();
    void autoLabelOne(int index);
    void stopAutoLabel();
    void exportYOLO(const QString& outDir);
    void exportCOCO(const QString& outFile);
    void selectImage(int index);
    void addLabel(const QString& label);
    void deleteAnnotations();
    void deleteAllAnnotations();
    void deleteImage(int index);
    void setDatasetName(const QString& name);
    void setModelPath(const QString& path);

    // 接收推理结果（从 Bridge 回调）
    void onInferenceResult(int imageId, const InferenceResult& result);

signals:
    void imagesChanged();
    void currentImageChanged(int index);
    void boxesChanged();
    void progressChanged(double p, const QString& status);
    void autoLabelFinished();
    void datasetsChanged();

private:
    void processNextImage();
    void saveCurrentAnnotations();
    void refreshDatasets();

    ImageDataModel  m_imageModel;
    AnnotationModel* m_annoModel = nullptr;
    QString         m_datasetName = "default";
    QStringList     m_datasets;
    QString         m_modelPath;
    int             m_currentIndex = -1;
    int             m_autoLabelIndex = -1;
    bool            m_running = false;
    bool            m_singleRunning = false;   // 单张推理进行中
    double          m_progress = 0.0;
    QString         m_statusText;
    bool            m_stopRequested = false;

    Command* m_importImagesCmd  = nullptr;
    Command* m_autoLabelAllCmd  = nullptr;
    Command* m_autoLabelOneCmd  = nullptr;
    Command* m_stopCmd          = nullptr;
    Command* m_exportYOLOCmd    = nullptr;
    Command* m_exportCOCOCmd    = nullptr;
    Command* m_selectImageCmd   = nullptr;
    Command* m_addLabelCmd      = nullptr;
    Command* m_deleteAnnotationsCmd = nullptr;
    Command* m_deleteAllAnnotationsCmd = nullptr;
    Command* m_deleteImageCmd = nullptr;
};
