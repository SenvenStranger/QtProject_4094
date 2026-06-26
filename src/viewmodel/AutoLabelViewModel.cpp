#include "AutoLabelViewModel.h"
#include "PythonBridge.h"
#include "DatabaseManager.h"
#include "Logger.h"
#include <QFileInfo>
#include <QtSql/QSqlQuery>

AutoLabelViewModel::AutoLabelViewModel(QObject* parent) : BaseViewModel(parent),
    m_annoModel(new AnnotationModel(this))
{
    m_importImagesCmd = new Command([this](QVariant v){
        importImages(v.toStringList());
    }, nullptr, this);

    m_autoLabelAllCmd = new Command([this](QVariant){
        autoLabelAll();
    }, [this](){ return !m_running && !m_imageModel.images().isEmpty(); }, this);

    m_autoLabelOneCmd = new Command([this](QVariant v){
        autoLabelOne(v.toInt());
    }, [this](){ return !m_running && m_currentIndex >= 0; }, this);

    m_stopCmd = new Command([this](QVariant){
        stopAutoLabel();
    }, [this](){ return m_running; }, this);

    m_exportYOLOCmd = new Command([this](QVariant v){
        exportYOLO(v.toString());
    }, nullptr, this);

    m_exportCOCOCmd = new Command([this](QVariant v){
        exportCOCO(v.toString());
    }, nullptr, this);

    m_selectImageCmd = new Command([this](QVariant v){
        selectImage(v.toInt());
    }, nullptr, this);

    m_addLabelCmd = new Command([this](QVariant v){
        addLabel(v.toString());
    }, nullptr, this);

    m_deleteAnnotationsCmd = new Command([this](QVariant){
        deleteAnnotations();
    }, [this](){ return m_currentIndex >= 0; }, this);

    m_deleteAllAnnotationsCmd = new Command([this](QVariant){
        deleteAllAnnotations();
    }, [this](){ return !m_imageModel.images().isEmpty(); }, this);

    m_deleteImageCmd = new Command([this](QVariant v){
        deleteImage(v.toInt());
    }, [this](){ return m_currentIndex >= 0 && !m_running; }, this);

    // 默认标签（电子设备类别）
    m_annoModel->setLabels({"PCB", "chip", "resistor", "capacitor",
                            "connector", "LED", "transistor", "IC",
                            "battery", "switch"});

    connect(&m_imageModel, &ImageDataModel::imagesChanged,
            this, &AutoLabelViewModel::imagesChanged);

    // 加载已有数据集列表
    refreshDatasets();
    // 加载默认数据集图片
    m_imageModel.loadImages(m_datasetName);
}

void AutoLabelViewModel::setDatasetName(const QString& name)
{
    if (m_datasetName == name) return;
    m_datasetName = name;
    m_currentIndex = -1;
    m_imageModel.loadImages(name);
    emit imagesChanged();
}

void AutoLabelViewModel::setModelPath(const QString& path) { m_modelPath = path; }

void AutoLabelViewModel::refreshDatasets()
{
    m_datasets.clear();
    // 从 images 表获取已有图片的数据集名
    QSqlQuery q(QSqlDatabase::database("main_conn"));
    q.exec("SELECT DISTINCT dataset_name FROM images");
    while (q.next()) {
        QString ds = q.value(0).toString();
        if (!ds.isEmpty() && !m_datasets.contains(ds))
            m_datasets << ds;
    }
    // 从 dataset_registry 表获取已注册的数据集名（确保注册但未导入图片的数据集也能显示）
    auto rows = DatabaseManager::instance()->queryDatasetRegistry();
    for (const auto& row : rows) {
        QString ds = row["dataset_name"].toString();
        if (!ds.isEmpty() && !m_datasets.contains(ds))
            m_datasets << ds;
    }
    emit datasetsChanged();
}

void AutoLabelViewModel::importImages(const QStringList& paths)
{
    m_imageModel.importImages(paths, m_datasetName);
    refreshDatasets();
    emit statusMessage(QString("已导入 %1 张图片").arg(paths.size()));
}

void AutoLabelViewModel::selectImage(int index)
{
    if (index < 0 || index >= m_imageModel.images().size()) return;
    saveCurrentAnnotations();
    m_currentIndex = index;
    const auto& img = m_imageModel.images().at(index);
    auto annos = m_imageModel.loadAnnotations(img.id);
    QList<DetectionBox> boxes;
    for (const auto& a : annos) {
        DetectionBox b;
        b.label = a.label; b.confidence = (float)a.confidence;
        b.x = (float)a.x; b.y = (float)a.y;
        b.w = (float)a.w; b.h = (float)a.h;
        boxes.append(b);
    }
    m_annoModel->setBoxes(boxes);
    m_annoModel->setClean();
    emit currentImageChanged(index);
    emit boxesChanged();
}

void AutoLabelViewModel::saveCurrentAnnotations()
{
    if (m_currentIndex < 0 || !m_annoModel->isDirty()) return;
    const auto& img = m_imageModel.images().at(m_currentIndex);
    QList<AnnotationRecord> records;
    for (const auto& b : m_annoModel->currentBoxes()) {
        AnnotationRecord r;
        r.imageId = img.id; r.label = b.label;
        r.x = b.x; r.y = b.y; r.w = b.w; r.h = b.h;
        r.confidence = b.confidence;
        records.append(r);
    }
    m_imageModel.saveAnnotations(img.id, records);
    m_annoModel->setClean();
}

void AutoLabelViewModel::autoLabelAll()
{
    if (m_running || m_imageModel.images().isEmpty()) return;
    m_running = true;
    m_stopRequested = false;
    m_autoLabelIndex = 0;
    m_progress = 0.0;
    m_stopCmd->canExecuteChanged();
    m_autoLabelAllCmd->canExecuteChanged();
    processNextImage();
}

void AutoLabelViewModel::processNextImage()
{
    if (m_stopRequested || m_autoLabelIndex >= m_imageModel.images().size()) {
        m_running = false;
        m_progress = 1.0;
        m_statusText = m_stopRequested ? "已停止" : "全部打标完成";
        emit progressChanged(m_progress, m_statusText);
        emit autoLabelFinished();
        m_stopCmd->canExecuteChanged();
        m_autoLabelAllCmd->canExecuteChanged();
        return;
    }

    const auto& img = m_imageModel.images().at(m_autoLabelIndex);
    m_statusText = QString("正在处理 [%1/%2]: %3")
                       .arg(m_autoLabelIndex + 1)
                       .arg(m_imageModel.images().size())
                       .arg(QFileInfo(img.filePath).fileName());
    // 开始时显示当前进度（0表示第一张正在处理，0/n）
    m_progress = (double)m_autoLabelIndex / m_imageModel.images().size();
    emit progressChanged(m_progress, m_statusText);

    PythonBridge::instance()->inferImage(img.filePath, m_modelPath, img.id);
}

void AutoLabelViewModel::autoLabelOne(int index)
{
    if (index < 0 || index >= m_imageModel.images().size() || m_running) return;
    m_running = true;
    m_singleRunning = true;
    m_progress = 0.0;
    m_statusText = "正在打标当前图片...";
    emit progressChanged(0.0, m_statusText);
    m_stopCmd->canExecuteChanged();
    m_autoLabelAllCmd->canExecuteChanged();
    m_autoLabelOneCmd->canExecuteChanged();

    const auto& img = m_imageModel.images().at(index);
    PythonBridge::instance()->inferImage(img.filePath, m_modelPath, img.id);
}

void AutoLabelViewModel::stopAutoLabel()
{
    m_stopRequested = true;
    if (m_singleRunning) {
        m_running = false;
        m_singleRunning = false;
        m_progress = 0.0;
        m_statusText = "已停止";
        emit progressChanged(m_progress, m_statusText);
        m_stopCmd->canExecuteChanged();
        m_autoLabelAllCmd->canExecuteChanged();
        m_autoLabelOneCmd->canExecuteChanged();
    }
}

void AutoLabelViewModel::onInferenceResult(int imageId, const InferenceResult& result)
{
    // 保存标注到 DB
    QList<AnnotationRecord> records;
    for (const auto& b : result.boxes) {
        AnnotationRecord r;
        r.imageId = imageId; r.label = b.label;
        r.x = b.x; r.y = b.y; r.w = b.w; r.h = b.h;
        r.confidence = b.confidence;
        records.append(r);
    }
    m_imageModel.saveAnnotations(imageId, records);

    // 如果是当前图，刷新显示
    if (m_currentIndex >= 0 && m_imageModel.images().at(m_currentIndex).id == imageId) {
        m_annoModel->setBoxes(result.boxes);
        m_annoModel->setClean();
        emit boxesChanged();
    }

    // 单张推理完成
    if (m_singleRunning) {
        m_running = false;
        m_singleRunning = false;
        m_progress = 1.0;
        m_statusText = "当前图片打标完成";
        emit progressChanged(m_progress, m_statusText);
        m_stopCmd->canExecuteChanged();
        m_autoLabelAllCmd->canExecuteChanged();
        m_autoLabelOneCmd->canExecuteChanged();
        return;
    }

    // 批量打标流程推进：推理完成后立即更新进度
    if (m_running) {
        ++m_autoLabelIndex;
        int total = m_imageModel.images().size();
        m_progress = (double)m_autoLabelIndex / total;
        m_statusText = QString("已完成 %1/%2").arg(m_autoLabelIndex).arg(total);
        emit progressChanged(m_progress, m_statusText);
        processNextImage();
    }
}

void AutoLabelViewModel::exportYOLO(const QString& outDir)
{
    m_imageModel.exportYOLO(outDir, m_annoModel->labels());
    emit statusMessage("YOLO 格式导出完成: " + outDir);
}

void AutoLabelViewModel::exportCOCO(const QString& outFile)
{
    m_imageModel.exportCOCO(outFile, m_annoModel->labels());
    emit statusMessage("COCO 格式导出完成: " + outFile);
}

void AutoLabelViewModel::addLabel(const QString& label)
{
    m_annoModel->addLabel(label);
}

void AutoLabelViewModel::deleteAnnotations()
{
    if (m_currentIndex < 0 || m_currentIndex >= m_imageModel.images().size()) return;

    const auto& img = m_imageModel.images().at(m_currentIndex);
    // 清空数据库中该图片的所有标注
    m_imageModel.saveAnnotations(img.id, QList<AnnotationRecord>());
    // 清空当前显示的标注框
    m_annoModel->setBoxes(QList<DetectionBox>());
    m_annoModel->setClean();

    emit boxesChanged();
    emit statusMessage("已删除图片标注");
}

void AutoLabelViewModel::deleteAllAnnotations()
{
    m_imageModel.deleteAllAnnotations();
    // 清空当前显示的标注框
    m_annoModel->setBoxes(QList<DetectionBox>());
    m_annoModel->setClean();

    emit boxesChanged();
    emit statusMessage("已删除所有标注");
}

void AutoLabelViewModel::deleteImage(int index)
{
    if (index < 0 || index >= m_imageModel.images().size()) return;
    const auto& img = m_imageModel.images().at(index);
    int imageId = img.id;

    m_imageModel.removeImage(imageId);

    // 调整当前选中索引
    int newCount = m_imageModel.images().size();
    if (newCount == 0) {
        m_currentIndex = -1;
        m_annoModel->setBoxes(QList<DetectionBox>());
        m_annoModel->setClean();
    } else if (index <= m_currentIndex) {
        m_currentIndex = qBound(0, m_currentIndex - 1, newCount - 1);
    }

    refreshDatasets();
    emit imagesChanged();
    if (m_currentIndex >= 0)
        emit currentImageChanged(m_currentIndex);
    emit boxesChanged();
    emit statusMessage(QString("已删除图片: %1").arg(QFileInfo(img.filePath).fileName()));
}
