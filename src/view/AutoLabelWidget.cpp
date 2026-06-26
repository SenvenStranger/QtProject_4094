#include "AutoLabelWidget.h"
#include "PythonBridge.h"
#include "ImageDataModel.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QFileDialog>
#include <QMessageBox>
#include <QFileInfo>
#include <QHeaderView>

AutoLabelWidget::AutoLabelWidget(QWidget* parent) : QWidget(parent)
{
    m_vm = new AutoLabelViewModel(this);
    setupUi();
    bindViewModel();
    // 默认自动应用第一个预设模型
    onModelComboChanged(0);
}

AutoLabelWidget::~AutoLabelWidget() = default;

void AutoLabelWidget::setupUi()
{
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 8);
    root->setSpacing(8);

    // 左侧标注结果查看器
    auto* leftBox = new QGroupBox("标注结果", this);
    auto* leftLay = new QVBoxLayout(leftBox);

    // 统计信息标签
    m_statsLbl = new QLabel("共 0 张图片，标注 0 个目标", this);
    m_statsLbl->setObjectName("infoLabel");

    // 标注结果表格
    m_resultList = new QTableWidget(this);
    m_resultList->setColumnCount(4);
    m_resultList->setHorizontalHeaderLabels({"文件名", "标注数", "类别", "平均置信度"});
    m_resultList->horizontalHeader()->setStretchLastSection(true);
    m_resultList->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_resultList->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_resultList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_resultList->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_resultList->verticalHeader()->setVisible(false);
    m_resultList->setAlternatingRowColors(true);

    leftLay->addWidget(m_statsLbl);
    leftLay->addWidget(m_resultList, 1);
    leftBox->setFixedWidth(320);

    // 中央区域：原图和标注图对比
    auto* centerWidget = new QWidget(this);
    auto* centerLay = new QVBoxLayout(centerWidget);
    centerLay->setContentsMargins(0, 0, 0, 0);
    centerLay->setSpacing(4);

    auto* canvasContainer = new QWidget(this);
    auto* canvasLay = new QHBoxLayout(canvasContainer);
    canvasLay->setContentsMargins(0, 0, 0, 0);
    canvasLay->setSpacing(4);

    m_canvasRaw = new ImageCanvas(this);
    m_canvasRaw->setObjectName("rawCanvas");
    m_canvasLabeled = new ImageCanvas(this);
    m_canvasLabeled->setObjectName("labeledCanvas");

    canvasLay->addWidget(m_canvasRaw, 1);
    canvasLay->addWidget(m_canvasLabeled, 1);

    // 标签
    auto* labelLay = new QHBoxLayout();
    labelLay->addStretch();
    auto* rawLbl = new QLabel("原图", this);
    rawLbl->setAlignment(Qt::AlignCenter);
    labelLay->addWidget(rawLbl);
    labelLay->addStretch();
    auto* labeledLbl = new QLabel("标注图", this);
    labeledLbl->setAlignment(Qt::AlignCenter);
    labelLay->addWidget(labeledLbl);
    labelLay->addStretch();

    centerLay->addWidget(canvasContainer, 1);
    centerLay->addLayout(labelLay);

    // 右侧控制面板
    auto* rightBox = new QGroupBox("操作面板", this);
    auto* rightLay = new QVBoxLayout(rightBox);
    rightBox->setFixedWidth(220);

    // 模型选择下拉框
    auto* modelSelectLbl = new QLabel("推理模型:", this);
    m_modelCombo = new QComboBox(this);
    // 预设模型（显示名 → 完整路径存入 UserData）
    m_modelCombo->addItem("yolov8n.pth",
        QString("F:/Qt_20260403/build/Desktop_Qt_6_10_3_MSVC2022_64bit-Debug/yolov8n.pth"));
    m_modelCombo->addItem("best.pt (task_15)",
        QString("F:/Qt_20260403/build/Desktop_Qt_6_10_3_MSVC2022_64bit-Debug/runs/detect/runs/detect/task_15/weights/best.pt"));
    m_modelCombo->addItem("选择其他...", QString(""));

    m_modelLbl = new QLabel("", this);
    m_modelLbl->setWordWrap(true);
    m_modelLbl->setObjectName("infoLabel");

    // 数据集下拉框 + 导入按钮 + 删除图片按钮
    auto* dsLbl = new QLabel("数据集:", this);
    m_datasetCb = new QComboBox(this);
    m_datasetCb->setMinimumWidth(140);
    m_datasetCb->addItem("default");
    m_btnImport = new QPushButton("导入图片", this);
    m_btnImport->setObjectName("primaryBtn");
    m_btnDeleteImage = new QPushButton("删除当前图片", this);
    m_btnDeleteImage->setObjectName("dangerBtn");

    m_btnAuto   = new QPushButton("全部自动打标", this);
    m_btnAuto->setObjectName("primaryBtn");
    m_btnAutoOne = new QPushButton("当前图片打标", this);
    m_btnAutoOne->setObjectName("primaryBtn");
    m_btnStop   = new QPushButton("停止", this);
    m_btnStop->setObjectName("dangerBtn");
    m_btnStop->setEnabled(false);

    m_progress  = new QProgressBar(this);
    m_progress->setRange(0, 100);
    m_progress->setValue(0);

    m_statusLbl = new QLabel("就绪", this);
    m_statusLbl->setObjectName("infoLabel");
    m_statusLbl->setWordWrap(true);

    auto* exportBox = new QGroupBox("导出标注", this);
    auto* expLay = new QVBoxLayout(exportBox);
    m_btnExpYOLO = new QPushButton("导出 YOLO 格式", this);
    m_btnExpCOCO = new QPushButton("导出 COCO JSON", this);
    m_btnDelete = new QPushButton("删除当前标注", this);
    m_btnDeleteAll = new QPushButton("删除全部标注", this);
    m_btnDelete->setObjectName("dangerBtn");
    m_btnDeleteAll->setObjectName("dangerBtn");
    expLay->addWidget(m_btnExpYOLO);
    expLay->addWidget(m_btnExpCOCO);
    expLay->addWidget(m_btnDelete);
    expLay->addWidget(m_btnDeleteAll);

    rightLay->addWidget(modelSelectLbl);
    rightLay->addWidget(m_modelCombo);
    rightLay->addWidget(m_modelLbl);
    rightLay->addSpacing(8);
    rightLay->addWidget(dsLbl);
    rightLay->addWidget(m_datasetCb);
    rightLay->addWidget(m_btnImport);
    rightLay->addWidget(m_btnDeleteImage);
    rightLay->addSpacing(8);
    rightLay->addWidget(m_btnAuto);
    rightLay->addWidget(m_btnAutoOne);
    rightLay->addWidget(m_btnStop);
    rightLay->addSpacing(8);
    rightLay->addWidget(new QLabel("进度:"));
    rightLay->addWidget(m_progress);
    rightLay->addWidget(m_statusLbl);
    rightLay->addStretch();
    rightLay->addWidget(exportBox);

    root->addWidget(leftBox);
    root->addWidget(centerWidget, 1);
    root->addWidget(rightBox);
}

void AutoLabelWidget::bindViewModel()
{
    connect(m_vm, &AutoLabelViewModel::imagesChanged,       this, &AutoLabelWidget::onImagesChanged);
    connect(m_vm, &AutoLabelViewModel::currentImageChanged, this, &AutoLabelWidget::onCurrentImageChanged);
    connect(m_vm, &AutoLabelViewModel::boxesChanged,        this, &AutoLabelWidget::onBoxesChanged);
    connect(m_vm, &AutoLabelViewModel::progressChanged,     this, &AutoLabelWidget::onProgressChanged);

    connect(m_resultList, &QTableWidget::cellClicked, this, &AutoLabelWidget::onResultItemClicked);
    connect(m_btnImport,   &QPushButton::clicked, this, &AutoLabelWidget::onImportClicked);
    connect(m_btnDeleteImage, &QPushButton::clicked, this, &AutoLabelWidget::onDeleteImageClicked);
    connect(m_btnAuto,     &QPushButton::clicked, this, &AutoLabelWidget::onAutoLabelAllClicked);
    connect(m_btnAutoOne,  &QPushButton::clicked, this, &AutoLabelWidget::onAutoLabelOneClicked);
    connect(m_btnStop,     &QPushButton::clicked, this, &AutoLabelWidget::onStopClicked);
    connect(m_btnExpYOLO,  &QPushButton::clicked, this, &AutoLabelWidget::onExportYOLOClicked);
    connect(m_btnExpCOCO,  &QPushButton::clicked, this, &AutoLabelWidget::onExportCOCOClicked);
    connect(m_btnDelete,   &QPushButton::clicked, this, &AutoLabelWidget::onDeleteAnnotationsClicked);
    connect(m_btnDeleteAll,&QPushButton::clicked, this, &AutoLabelWidget::onDeleteAllAnnotationsClicked);
    connect(m_modelCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &AutoLabelWidget::onModelComboChanged);
    connect(m_datasetCb, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &AutoLabelWidget::onDatasetComboChanged);
    connect(m_vm, &AutoLabelViewModel::datasetsChanged, this, &AutoLabelWidget::refreshDatasetCombo);

    // 推理结果回调
    connect(PythonBridge::instance(), &PythonBridge::inferenceResult,
            this, [this](int imageId, const InferenceResult& r){
                m_vm->onInferenceResult(imageId, r);
            });
}

void AutoLabelWidget::onImagesChanged()
{
    refreshResultList();
    updateButtonStates();
}

void AutoLabelWidget::onCurrentImageChanged(int) { refreshCanvas(); updateButtonStates(); }
void AutoLabelWidget::onBoxesChanged()   {
    refreshCanvas();
    // 刷新结果列表中的当前行
    int curRow = m_vm->currentIndex();
    if (curRow >= 0 && curRow < m_resultList->rowCount()) {
        const auto& img = m_vm->images().at(curRow);
        auto annos = m_vm->imageModel()->loadAnnotations(img.id);
        int count = annos.size();
        m_resultList->item(curRow, 1)->setText(QString::number(count));

        // 统计类别
        QStringList cats;
        float totalConf = 0;
        for (const auto& a : annos) {
            if (!cats.contains(a.label)) cats.append(a.label);
            totalConf += a.confidence;
        }
        m_resultList->item(curRow, 2)->setText(cats.join(", "));
        m_resultList->item(curRow, 3)->setText(count > 0 ? QString::number(totalConf/count, 'f', 2) : "-");
    }
}

void AutoLabelWidget::onProgressChanged(double p, const QString& status)
{
    m_progress->setValue((int)(p * 100));
    m_statusLbl->setText(status);
    updateButtonStates();

    // 打标完成后刷新结果列表
    if (p >= 1.0) {
        refreshResultList();
    }
}

void AutoLabelWidget::refreshResultList()
{
    const auto& images = m_vm->images();
    m_resultList->setRowCount(images.size());

    // 获取 ImageDataModel 指针来加载标注
    auto* imgModel = m_vm->imageModel();
    int totalAnnos = 0;
    for (int i = 0; i < images.size(); ++i) {
        const auto& img = images.at(i);
        QFileInfo fi(img.filePath);

        // 文件名
        m_resultList->setItem(i, 0, new QTableWidgetItem(fi.fileName()));
        m_resultList->item(i, 0)->setToolTip(img.filePath);

        // 从数据库加载标注
        auto annos = imgModel ? imgModel->loadAnnotations(img.id) : QList<AnnotationRecord>();
        int count = annos.size();
        totalAnnos += count;
        m_resultList->setItem(i, 1, new QTableWidgetItem(QString::number(count)));

        // 类别统计
        QStringList cats;
        float totalConf = 0;
        for (const auto& a : annos) {
            if (!cats.contains(a.label)) cats.append(a.label);
            totalConf += a.confidence;
        }
        m_resultList->setItem(i, 2, new QTableWidgetItem(cats.join(", ")));
        m_resultList->setItem(i, 3, new QTableWidgetItem(count > 0 ? QString::number(totalConf/count, 'f', 2) : "-"));
    }

    // 更新统计标签
    m_statsLbl->setText(QString("共 %1 张图片，标注 %2 个目标")
                            .arg(images.size()).arg(totalAnnos));

    // 选中当前行
    int curIdx = m_vm->currentIndex();
    if (curIdx >= 0 && curIdx < m_resultList->rowCount()) {
        m_resultList->selectRow(curIdx);
    }
}

void AutoLabelWidget::refreshCanvas()
{
    int idx = m_vm->currentIndex();
    if (idx < 0 || idx >= m_vm->images().size()) return;
    const auto& img = m_vm->images().at(idx);

    // 左侧显示原图（无标注）
    m_canvasRaw->setImage(img.filePath);
    m_canvasRaw->setBoxes(QList<DetectionBox>(), QStringList());

    // 右侧显示标注图
    m_canvasLabeled->setImage(img.filePath);
    m_canvasLabeled->setBoxes(m_vm->currentBoxes(), m_vm->labels());
}

void AutoLabelWidget::onResultItemClicked(int row, int)
{
    m_vm->selectImageCmd()->execute(row);
}

void AutoLabelWidget::onImportClicked()
{
    auto files = QFileDialog::getOpenFileNames(this, "选择图片",
        "", "图片文件 (*.jpg *.jpeg *.png *.bmp *.tif *.tiff)");
    if (!files.isEmpty())
        m_vm->importImagesCmd()->execute(files);
}

void AutoLabelWidget::onAutoLabelAllClicked()
{
    if (m_vm->modelPath().isEmpty()) {
        QMessageBox::warning(this, "提示", "请先选择推理模型（.pt 或 .onnx）");
        return;
    }
    m_vm->autoLabelAllCmd()->execute();
}

void AutoLabelWidget::onStopClicked()  { m_vm->stopCmd()->execute(); }

void AutoLabelWidget::onExportYOLOClicked()
{
    QString dir = QFileDialog::getExistingDirectory(this, "选择导出目录");
    if (!dir.isEmpty()) m_vm->exportYOLOCmd()->execute(dir);
}

void AutoLabelWidget::onExportCOCOClicked()
{
    QString file = QFileDialog::getSaveFileName(this, "保存 COCO JSON",
        "", "JSON 文件 (*.json)");
    if (!file.isEmpty()) m_vm->exportCOCOCmd()->execute(file);
}

void AutoLabelWidget::onDeleteAnnotationsClicked()
{
    if (m_vm->currentIndex() < 0) {
        QMessageBox::information(this, "提示", "请先选择要删除标注的图片");
        return;
    }

    auto reply = QMessageBox::question(this, "确认删除",
        "确定要删除当前图片的所有标注吗？",
        QMessageBox::Yes | QMessageBox::No);
    if (reply == QMessageBox::Yes) {
        m_vm->deleteAnnotationsCmd()->execute();
    }
}

void AutoLabelWidget::onDeleteAllAnnotationsClicked()
{
    if (m_vm->images().isEmpty()) {
        QMessageBox::information(this, "提示", "没有可删除的标注");
        return;
    }

    auto reply = QMessageBox::question(this, "确认删除全部",
        QString("确定要删除所有 %1 张图片的标注吗？此操作不可恢复！").arg(m_vm->images().size()),
        QMessageBox::Yes | QMessageBox::No);
    if (reply == QMessageBox::Yes) {
        m_vm->deleteAllAnnotationsCmd()->execute();
        refreshResultList();
    }
}

void AutoLabelWidget::onModelComboChanged(int index)
{
    QString path = m_modelCombo->itemData(index).toString();

    if (path.isEmpty()) {
        // 用户选了"选择其他..."，弹出文件对话框
        QString file = QFileDialog::getOpenFileName(this, "选择模型文件",
            "F:/Qt_20260403/build/Desktop_Qt_6_10_3_MSVC2022_64bit-Debug",
            "模型文件 (*.pt *.pth *.onnx *.engine)");
        if (!file.isEmpty()) {
            m_vm->setModelPath(file);
            m_modelLbl->setText(QFileInfo(file).fileName());
        } else {
            // 用户取消，回退到第0项（不再触发信号）
            m_modelCombo->blockSignals(true);
            m_modelCombo->setCurrentIndex(0);
            m_modelCombo->blockSignals(false);
            path = m_modelCombo->itemData(0).toString();
            m_vm->setModelPath(path);
            m_modelLbl->setText(QFileInfo(path).fileName());
        }
    } else {
        // 预设模型直接应用
        m_vm->setModelPath(path);
        m_modelLbl->setText(QFileInfo(path).fileName());
    }
    updateButtonStates();
}

void AutoLabelWidget::updateButtonStates()
{
    bool running  = m_vm->isRunning();
    bool hasImage = m_vm->currentIndex() >= 0;
    bool hasModel = !m_vm->modelPath().isEmpty();
    bool hasImages = !m_vm->images().isEmpty();

    m_btnAuto->setEnabled(!running && hasImages && hasModel);
    m_btnAutoOne->setEnabled(!running && hasImage && hasModel);
    m_btnDeleteImage->setEnabled(!running && hasImage);
    m_btnStop->setEnabled(running);
}

void AutoLabelWidget::onAutoLabelOneClicked()
{
    if (m_vm->modelPath().isEmpty()) {
        QMessageBox::warning(this, "提示", "请先选择推理模型（.pt 或 .onnx）");
        return;
    }
    if (m_vm->currentIndex() < 0) {
        QMessageBox::warning(this, "提示", "请先在左侧列表选择一张图片");
        return;
    }
    m_vm->autoLabelOneCmd()->execute(m_vm->currentIndex());
}

void AutoLabelWidget::refreshDatasetCombo()
{
    m_datasetCb->blockSignals(true);
    m_datasetCb->clear();
    // 始终保留 default 选项
    m_datasetCb->addItem("default");
    for (const auto& ds : m_vm->datasets()) {
        if (ds != "default") m_datasetCb->addItem(ds);
    }
    // 选中当前数据集
    int idx = m_datasetCb->findText(m_vm->datasetName());
    if (idx >= 0) m_datasetCb->setCurrentIndex(idx);
    m_datasetCb->blockSignals(false);
}

void AutoLabelWidget::onDatasetComboChanged(int index)
{
    QString ds = m_datasetCb->itemText(index);
    m_vm->setDatasetName(ds);
    updateButtonStates();
}

void AutoLabelWidget::onDeleteImageClicked()
{
    if (m_vm->currentIndex() < 0) {
        QMessageBox::information(this, "提示", "请先在左侧列表选择要删除的图片");
        return;
    }
    const auto& img = m_vm->images().at(m_vm->currentIndex());
    auto reply = QMessageBox::question(this, "确认删除",
        QString("确定要删除图片 \"%1\" 吗？\n该图片的所有标注也将被删除，此操作不可恢复！")
            .arg(QFileInfo(img.filePath).fileName()),
        QMessageBox::Yes | QMessageBox::No);
    if (reply == QMessageBox::Yes) {
        m_vm->deleteImageCmd()->execute(m_vm->currentIndex());
    }
}
