#include "InferenceWidget.h"
#include "PythonBridge.h"
#include "DatabaseManager.h"
#include "ImageCanvas.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QDir>
#include <QTimer>
#include <QDateTime>
#include <QSplitter>

// 辅助：往日志面板追加一行
#define LOG(msg) do { \
    if (m_logEdit) { \
        QString t = QDateTime::currentDateTime().toString("HH:mm:ss.zzz"); \
        m_logEdit->append(QString("[%1] %2").arg(t).arg(msg)); \
        m_logEdit->verticalScrollBar()->setValue(m_logEdit->verticalScrollBar()->maximum()); \
    } \
} while(0)

InferenceWidget::InferenceWidget(QWidget* parent) : QWidget(parent)
{
    m_vm = new InferenceViewModel(this);
    setupUi();
    bindViewModel();
    onRefreshModels();
}

void InferenceWidget::setupUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16,16,16,16);
    root->setSpacing(10);

    auto* title = new QLabel("🔍  推理", this);
    title->setObjectName("sectionTitle");

    // ── 图片选择 ──────────────────────────────────────────
    auto* fileBox = new QGroupBox("输入图片", this);
    auto* fileLay = new QVBoxLayout(fileBox);

    auto* dsRow = new QHBoxLayout;
    m_datasetCombo = new QComboBox(this);
    m_datasetCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_datasetCombo->setToolTip("选择数据集后，从其 test 目录选图片");
    m_btnRefreshDs = new QPushButton("🔄", this);
    m_btnRefreshDs->setFixedWidth(32);
    m_btnRefreshDs->setToolTip("刷新数据集列表");
    dsRow->addWidget(new QLabel("数据集:"));
    dsRow->addWidget(m_datasetCombo, 1);
    dsRow->addWidget(m_btnRefreshDs);

    m_btnSelImg  = new QPushButton("📂  从数据集选文件夹", this);
    m_imgPathLbl = new QLabel("未选择", this);
    m_imgPathLbl->setObjectName("infoLabel");
    m_imgPathLbl->setWordWrap(true);

    auto* navRow = new QHBoxLayout;
    m_btnPrev = new QPushButton("◀ 上一张", this);
    m_btnNext = new QPushButton("下一张 ▶", this);
    m_btnPrev->setEnabled(false);
    m_btnNext->setEnabled(false);
    navRow->addWidget(m_btnPrev);
    navRow->addWidget(m_btnNext);

    fileLay->addLayout(dsRow);
    fileLay->addWidget(m_btnSelImg);
    fileLay->addWidget(m_imgPathLbl);
    fileLay->addLayout(navRow);

    // ── 模型选择 ─────────────────────────────────────────
    auto* modelBox = new QGroupBox("推理模型", this);
    auto* modelLay = new QVBoxLayout(modelBox);

    auto* comboRow = new QHBoxLayout;
    m_modelCombo = new QComboBox(this);
    m_modelCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_modelCombo->setToolTip("从模型注册表中选择");
    m_btnRefreshModels = new QPushButton("🔄", this);
    m_btnRefreshModels->setFixedWidth(32);
    m_btnRefreshModels->setToolTip("刷新注册表");
    comboRow->addWidget(m_modelCombo);
    comboRow->addWidget(m_btnRefreshModels);

    m_btnBrowseModel = new QPushButton("📂  手动选择文件…", this);

    m_modelLbl = new QLabel("未选择", this);
    m_modelLbl->setObjectName("infoLabel");
    m_modelLbl->setWordWrap(true);

    modelLay->addLayout(comboRow);
    modelLay->addWidget(m_btnBrowseModel);
    modelLay->addWidget(m_modelLbl);

    // ── 推理操作 ─────────────────────────────────────────
    auto* inferBox = new QGroupBox("推理", this);
    auto* inferLay = new QVBoxLayout(inferBox);

    m_inferProgressBar = new QProgressBar(this);
    m_inferProgressBar->setRange(0, 100);
    m_inferProgressBar->setValue(0);
    m_inferProgressBar->setTextVisible(true);
    m_inferProgressBar->setFixedHeight(20);
    m_inferProgressBar->setVisible(false);
    m_inferProgressBar->setFormat("%p%");

    m_inferStepLbl = new QLabel("", this);
    m_inferStepLbl->setObjectName("infoLabel");
    m_inferStepLbl->setVisible(false);

    m_logEdit = new QTextEdit(this);
    m_logEdit->setReadOnly(true);
    m_logEdit->setMaximumHeight(120);
    m_logEdit->setPlaceholderText("推理日志会显示在这里...");
    m_logEdit->setStyleSheet("QTextEdit { background: #1e1e2e; color: #cdd6f4; font-family: Consolas, monospace; font-size: 12px; }");

    m_btnInfer = new QPushButton("▶  推理当前图片", this);
    m_btnInfer->setObjectName("primaryBtn");

    m_btnBatch = new QPushButton("📦  批量推理（整个文件夹）", this);
    m_btnBatch->setToolTip("对当前文件夹内所有图片逐张推理，结果自动存入数据库");

    m_timeLbl    = new QLabel("耗时: --", this);
    m_timeLbl->setObjectName("infoLabel");
    m_resultLbl  = new QLabel("检测框: --", this);
    m_resultLbl->setObjectName("infoLabel");

    inferLay->addWidget(m_inferProgressBar);
    inferLay->addWidget(m_inferStepLbl);
    inferLay->addWidget(m_btnInfer);
    inferLay->addWidget(m_btnBatch);
    inferLay->addWidget(m_timeLbl);
    inferLay->addWidget(m_resultLbl);
    inferLay->addWidget(m_logEdit);

    // 排列：上面一行放数据集+模型，下面放推理操作
    auto* topRow = new QHBoxLayout;
    topRow->addWidget(fileBox, 1);
    topRow->addWidget(modelBox, 1);

    // 左侧控制面板
    auto* leftPanel = new QWidget(this);
    auto* leftLay = new QVBoxLayout(leftPanel);
    leftLay->setContentsMargins(0, 0, 0, 0);
    leftLay->addWidget(title);
    leftLay->addLayout(topRow);
    leftLay->addWidget(inferBox);
    leftLay->addStretch();

    // 右侧：推理结果画布 + 日志
    auto* rightPanel = new QWidget(this);
    auto* rightLay = new QVBoxLayout(rightPanel);
    rightLay->setContentsMargins(0, 0, 0, 0);
    rightLay->setSpacing(8);

    auto* canvasTitle = new QLabel("🖼️  推理结果", this);
    canvasTitle->setObjectName("sectionTitle");
    rightLay->addWidget(canvasTitle);

    // 画布
    m_canvas = new ImageCanvas(this);
    m_canvas->setMode(ImageCanvas::View);
    rightLay->addWidget(m_canvas, 1);

    // 日志
    auto* logBox = new QGroupBox("推理日志", this);
    auto* logLay = new QVBoxLayout(logBox);
    logLay->addWidget(m_logEdit);
    rightLay->addWidget(logBox);

    // 主布局：左右分栏
    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->addWidget(leftPanel);
    splitter->addWidget(rightPanel);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 2);

    root->addWidget(splitter, 1);
}

void InferenceWidget::bindViewModel()
{
    connect(m_vm, &InferenceViewModel::boxesChanged,        this, &InferenceWidget::onBoxesChanged);
    connect(m_vm, &InferenceViewModel::inferProgress,        this, &InferenceWidget::onInferProgress);
    connect(m_vm, &InferenceViewModel::inferDone,           this, &InferenceWidget::onInferDone);
    connect(m_vm, &InferenceViewModel::batchImageDone,      this, &InferenceWidget::onBatchImageDone);

    // 推理错误处理：只监听 ViewModel 转发的推理专属错误，不再直接绑定 PythonBridge 全局信号
    // （PythonBridge::errorOccurred 是全局信号，量化/训练错误也会触发它，会污染推理 UI）
    connect(m_vm, &InferenceViewModel::inferError,
            this, &InferenceWidget::onInferError);

    connect(m_btnRefreshDs, &QPushButton::clicked, this, &InferenceWidget::onRefreshDatasets);

    // 选择文件夹
    // 选择文件夹
    connect(m_btnSelImg, &QPushButton::clicked, this, [this]{
        if (m_inDialog) return;
        m_inDialog = true;

        QString startDir;
        int idx = m_datasetCombo->currentIndex();
        if (idx >= 0) {
            QString data = m_datasetCombo->itemData(idx).toString();
            if (!data.isEmpty()) {
                if (QDir(data + "/images").exists())
                    startDir = data + "/images";
                else
                    startDir = data;
            }
        }
        if (startDir.isEmpty()) startDir = QDir::homePath();

        LOG("[InferenceWidget] btnSelImg: opening dialog...");
        // 使用 Qt 内置对话框并设为模态，窗口置顶避免被遮挡
        QFileDialog dlg(this, "选择图片文件夹", startDir);
        dlg.setOption(QFileDialog::DontUseNativeDialog, true);
        dlg.setFileMode(QFileDialog::Directory);
        dlg.setViewMode(QFileDialog::List);
        dlg.setWindowFlags(dlg.windowFlags() | Qt::WindowStaysOnTopHint);
        dlg.setModal(true);

        if (!dlg.exec()) {
            LOG("[InferenceWidget] dialog cancelled");
            m_inDialog = false;
            return;
        }

        QStringList folders = dlg.selectedFiles();
        if (folders.isEmpty()) {
            LOG("[InferenceWidget] no folder selected");
            m_inDialog = false;
            return;
        }
        QString folder = folders.first();
        LOG("[InferenceWidget] btnSelImg: dialog closed, folder=" + folder);
        m_inDialog = false;

        LOG("[InferenceWidget] btnSelImg: processing folder...");
        m_folderPath = folder;
        m_imageList.clear();
        m_imageIndex = 0;
        QDir dir(folder);
        QStringList exts = {"*.jpg", "*.jpeg", "*.png", "*.bmp"};
        for (const auto& ext : exts)
            m_imageList << dir.entryList({ext}, QDir::Files);
        if (m_imageList.isEmpty()) { LOG("[InferenceWidget] btnSelImg: no images"); return; }

        QString firstPath = folder + "/" + m_imageList.first();
        m_vm->selectImageCmd()->execute(firstPath);
        m_imgPathLbl->setText(QString("1 / %1  %2").arg(m_imageList.size()).arg(m_imageList.first()));
        if (m_btnPrev)  m_btnPrev->setEnabled(m_imageList.size() > 1);
        if (m_btnNext)  m_btnNext->setEnabled(m_imageList.size() > 1);
        if (m_btnBatch)  m_btnBatch->setEnabled(m_imageList.size() > 1);
        LOG("[InferenceWidget] btnSelImg: done");
    });

    // 注册表下拉切换
    connect(m_modelCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx){
        if (idx < 0) return;
        QString path = m_modelCombo->itemData(idx).toString();
        if (!path.isEmpty()) {
            m_vm->selectModelCmd()->execute(path);
            m_modelLbl->setText(QFileInfo(path).fileName()
                + QString("  [%1]").arg(m_modelCombo->itemText(idx).split("|").value(1).trimmed()));
        }
    });

    connect(m_btnRefreshModels, &QPushButton::clicked, this, &InferenceWidget::onRefreshModels);

    connect(m_btnBrowseModel, &QPushButton::clicked, this, [this]{
        QString f = QFileDialog::getOpenFileName(this, "选择模型文件",
            "", "模型 (*.pt *.onnx *.engine)");
        if (!f.isEmpty()) {
            m_vm->selectModelCmd()->execute(f);
            m_modelLbl->setText(QFileInfo(f).fileName() + "  [手动]");
            QString label = QFileInfo(f).fileName() + " | 手动";
            int existing = m_modelCombo->findData(f);
            if (existing < 0) {
                m_modelCombo->blockSignals(true);
                m_modelCombo->addItem(label, f);
                m_modelCombo->setCurrentIndex(m_modelCombo->count() - 1);
                m_modelCombo->blockSignals(false);
            } else {
                m_modelCombo->blockSignals(true);
                m_modelCombo->setCurrentIndex(existing);
                m_modelCombo->blockSignals(false);
            }
        }
    });

    // 单张推理
    connect(m_btnInfer, &QPushButton::clicked, this, [this]{
        if (m_modelLbl->text().contains("未选择")) {
            m_inferStepLbl->setVisible(true);
            m_inferStepLbl->setText("⚠ 请先选择模型");
            QTimer::singleShot(2000, this, [this]{ m_inferStepLbl->setVisible(false); });
            return;
        }
        if (m_imgPathLbl->text().contains("未选择")) {
            m_inferStepLbl->setVisible(true);
            m_inferStepLbl->setText("⚠ 请先选择图片");
            QTimer::singleShot(2000, this, [this]{ m_inferStepLbl->setVisible(false); });
            return;
        }
        m_batchMode = false;
        m_vm->setBatchMode(false);
        m_btnInfer->setEnabled(false);
        m_btnBatch->setEnabled(false);
        m_btnPrev->setEnabled(false);
        m_btnNext->setEnabled(false);
        m_inferProgressBar->setVisible(true);
        m_inferProgressBar->setValue(0);
        m_inferProgressBar->setFormat("%p%");
        m_inferStepLbl->setVisible(true);
        m_inferStepLbl->setText("准备推理...");
        m_logEdit->clear();
        LOG("▶ 开始单张推理");
        LOG("  图片: " + m_vm->currentImagePath());
        m_vm->inferOfflineCmd()->execute();
    });

    // 批量推理 —— 分批执行，每批 BATCH_SIZE 张
    connect(m_btnBatch, &QPushButton::clicked, this, [this]{
        if (m_modelLbl->text().contains("未选择")) {
            m_inferStepLbl->setVisible(true);
            m_inferStepLbl->setText("⚠ 请先选择模型");
            QTimer::singleShot(2000, this, [this]{ m_inferStepLbl->setVisible(false); });
            return;
        }
        if (m_folderPath.isEmpty()) {
            m_inferStepLbl->setVisible(true);
            m_inferStepLbl->setText("⚠ 请先选择图片文件夹");
            QTimer::singleShot(2000, this, [this]{ m_inferStepLbl->setVisible(false); });
            return;
        }
        m_batchMode = true;
        m_vm->setBatchMode(true);
        m_batchDone = 0;
        m_batchStart = 0;       // ← 必须重置，否则第二次批量推理直接跳过所有图片
        m_batchTotalMs = 0;
        m_batchTotalBoxes = 0;
        m_btnInfer->setEnabled(false);
        m_btnBatch->setEnabled(false);
        m_btnPrev->setEnabled(false);
        m_btnNext->setEnabled(false);
        m_inferProgressBar->setVisible(true);
        m_inferProgressBar->setValue(0);
        m_inferProgressBar->setFormat("%v / %m  (%p%)");
        m_inferProgressBar->setMaximum(m_imageList.size());
        m_inferStepLbl->setVisible(true);
        m_inferStepLbl->setText(QString("批量推理 0 / %1 ...").arg(m_imageList.size()));
        startNextBatch();
    });

    onRefreshDatasets();

    connect(m_btnPrev, &QPushButton::clicked, this, &InferenceWidget::onPrevImage);
    connect(m_btnNext, &QPushButton::clicked, this, &InferenceWidget::onNextImage);
}

void InferenceWidget::onBatchImageDone(const QString& imagePath, double ms, int boxCount)
{
    m_batchDone++;
    m_batchTotalMs += ms;
    m_batchTotalBoxes += boxCount;

    if (m_inferProgressBar->maximum() > 0)
        m_inferProgressBar->setValue(qMin(m_batchDone, m_inferProgressBar->maximum()));

    m_inferStepLbl->setText(QString("批量推理 %1 / %2").arg(m_batchDone).arg(m_imageList.size()));

    QString fileName = QFileInfo(imagePath).fileName();
    m_imgPathLbl->setText(QString("批量 %1/%2  %3  %4ms  %5框")
        .arg(m_batchDone).arg(m_imageList.size()).arg(fileName)
        .arg(ms, 0, 'f', 0).arg(boxCount));
}

void InferenceWidget::onInferError(const QString& msg)
{
    LOG("❌ 错误: " + msg);
    // 批量模式下推理失败，终止批量循环
    if (m_batchMode) {
        m_batchMode = false;
        m_vm->setBatchMode(false);   // ← 同步重置 ViewModel，防止后续 inferenceFinished 再走批量路径
        // 清理临时文件夹
        if (!m_batchTempDir.isEmpty()) {
            QDir(m_batchTempDir).removeRecursively();
            m_batchTempDir.clear();
        }
        m_inferStepLbl->setText("❌ 批量推理出错: " + msg.left(80));
        m_inferStepLbl->setStyleSheet("color: #ff6666;");
        QTimer::singleShot(5000, this, [this]{
            m_inferStepLbl->setStyleSheet("");
        });
    } else {
        m_inferStepLbl->setText("❌ " + msg.left(60));
        m_inferStepLbl->setStyleSheet("color: #ff6666;");
        QTimer::singleShot(3000, this, [this]{
            m_inferStepLbl->setStyleSheet("");
            m_inferStepLbl->setVisible(false);
        });
    }
    m_btnInfer->setEnabled(true);
    m_btnBatch->setEnabled(m_imageList.size() > 1);
    m_btnPrev->setEnabled(m_imageIndex > 0);
    m_btnNext->setEnabled(m_imageIndex < m_imageList.size() - 1);
}

void InferenceWidget::onRefreshModels()
{
    auto models = DatabaseManager::instance()->queryModelRegistry();
    qDebug() << "[InferenceWidget] queryModelRegistry returned" << models.size() << "rows";
    m_modelCombo->blockSignals(true);
    m_modelCombo->clear();
    if (models.isEmpty()) {
        m_modelCombo->addItem("（注册表为空，请先训练或量化模型）", "");
    } else {
        for (const auto& m : models) {
            QString name   = m["model_name"].toString();
            QString method = m["quant_method"].toString();
            QString path   = m["model_path"].toString();
            double  size   = m["size_mb"].toDouble();
            QString label  = QString("%1 | %2 | %3 MB | %4")
                                 .arg(name).arg(method).arg(size, 0, 'f', 1).arg(path);
            m_modelCombo->addItem(label, path);
        }
    }
    // 将 setCurrentIndex 放在 blockSignals(true) 范围内，避免触发 currentIndexChanged 信号
    if (!models.isEmpty()) {
        m_modelCombo->setCurrentIndex(0);
    }
    m_modelCombo->blockSignals(false);

    if (!models.isEmpty()) {
        QString path = m_modelCombo->itemData(0).toString();
        if (!path.isEmpty()) {
            m_vm->selectModelCmd()->execute(path);
            m_modelLbl->setText(QFileInfo(path).fileName());
        }
    }
}

void InferenceWidget::onBoxesChanged()
{
    const auto& boxes = m_vm->boxes();
    m_resultLbl->setText(QString("检测框: %1 个").arg(boxes.size()));

    // 在画布上显示图片 + 检测框
    QString imgPath = m_vm->currentImagePath();
    if (!imgPath.isEmpty() && QFile::exists(imgPath)) {
        m_canvas->setImage(imgPath);
    }
    // 收集标签列表
    QStringList labels;
    for (const auto& b : boxes)
        if (!labels.contains(b.label)) labels.append(b.label);
    m_canvas->setBoxes(boxes, labels);
}

void InferenceWidget::onInferDone(double ms)
{
    LOG("✅ 推理完成: " + QString::number(ms, 'f', 1) + " ms  检测框: " + QString::number(m_vm->boxes().size()));
    qDebug() << "[InferenceWidget] onInferDone batchMode:" << m_batchMode << "ms:" << ms;
    if (m_batchMode) {
        onBatchChunkFinished(ms);
    } else {
        m_timeLbl->setText(QString("耗时: %1 ms").arg(ms, 0, 'f', 1));
        m_btnInfer->setEnabled(true);
        m_btnBatch->setEnabled(m_imageList.size() > 1);
        m_btnPrev->setEnabled(m_imageIndex > 0);
        m_btnNext->setEnabled(m_imageIndex < m_imageList.size() - 1);
        m_inferProgressBar->setValue(100);
        m_inferProgressBar->setFormat("%p%");
        m_inferStepLbl->setText("推理完成");
        qDebug() << "[InferenceWidget] single infer done, buttons restored";
        QTimer::singleShot(2000, this, [this]{
            m_inferProgressBar->setVisible(false);
            m_inferStepLbl->setVisible(false);
        });
    }
}

void InferenceWidget::onPrevImage()
{
    if (!m_btnPrev || !m_btnNext) return;
    if (m_imageList.isEmpty() || m_imageIndex <= 0) return;
    m_imageIndex--;
    switchToCurrentImage();
}

void InferenceWidget::onNextImage()
{
    if (!m_btnPrev || !m_btnNext) return;
    if (m_imageList.isEmpty() || m_imageIndex >= m_imageList.size() - 1) return;
    m_imageIndex++;
    switchToCurrentImage();
}

void InferenceWidget::switchToCurrentImage()
{
    // 防御：所有按钮操作前检查指针有效性
    if (!m_btnPrev || !m_btnNext) { LOG("[InferenceWidget] switchToCurrentImage: button null!"); return; }
    if (m_imageList.isEmpty() || m_imageIndex < 0 || m_imageIndex >= m_imageList.size()) return;
    // 直接用 m_folderPath 拼路径，避免从 ViewModel currentImagePath() 截目录
    // （Windows 下反斜杠路径 lastIndexOf('/') 会返回 -1，导致目录截取错误）
    QString path = m_folderPath + "/" + m_imageList[m_imageIndex];
    m_vm->selectImageCmd()->execute(path);
    m_imgPathLbl->setText(QString("%1 / %2  %3").arg(m_imageIndex + 1).arg(m_imageList.size()).arg(m_imageList[m_imageIndex]));
    m_timeLbl->setText("耗时: --");
    m_resultLbl->setText("检测框: --");

    // 切换图片时显示新图片到画布，清空旧检测框
    if (QFile::exists(path)) {
        m_canvas->setImage(path);
        m_canvas->setBoxes({}, {});
    }

    m_btnPrev->setEnabled(m_imageIndex > 0);
    m_btnNext->setEnabled(m_imageIndex < m_imageList.size() - 1);
}

void InferenceWidget::onRefreshDatasets()
{
    auto rows = DatabaseManager::instance()->queryDatasetRegistry();
    m_datasetCombo->blockSignals(true);
    m_datasetCombo->clear();
    if (rows.isEmpty()) {
        m_datasetCombo->addItem("（暂无数据集）", "");
    } else {
        for (const auto& row : rows) {
            QString name    = row["dataset_name"].toString();
            QString testDir = row["test_dir"].toString();
            QString displayName = testDir.isEmpty() ? name : (name + "/test");
            int     nc    = row["num_classes"].toInt();
            int     total = row["total_images"].toInt();
            QString label = QString("%1  [%2类 / %3张]").arg(displayName).arg(nc).arg(total);
            m_datasetCombo->addItem(label, testDir.isEmpty() ? row["dataset_path"].toString() : testDir);
        }
    }
    m_datasetCombo->blockSignals(false);
}

void InferenceWidget::onInferProgress(double progress, const QString& step, const QString& msg)
{
    if (m_batchMode && m_inferProgressBar->maximum() > 0) {
        // 批量模式：映射到当前批次范围内的全局进度
        int globalVal = m_batchDone + qRound(progress * qMin(BATCH_SIZE, m_imageList.size() - m_batchStart));
        m_inferProgressBar->setValue(qMin(globalVal, m_inferProgressBar->maximum()));
    } else if (!m_batchMode) {
        m_inferProgressBar->setValue(qRound(progress * 100));
        m_inferProgressBar->setFormat("%p%");
    }
    m_inferStepLbl->setText(msg);
    LOG("进度: " + QString::number(progress * 100, 'f', 1) + "%  " + msg);
}

// ── 分批推理 ──────────────────────────────────────────────
void InferenceWidget::startNextBatch()
{
    if (m_batchStart >= m_imageList.size()) {
        // 全部完成
        m_batchMode = false;
        m_timeLbl->setText(QString("批量完成  共 %1 张  平均 %2 ms  共 %3 框")
            .arg(m_batchDone)
            .arg(m_batchDone > 0 ? m_batchTotalMs / m_batchDone : 0, 0, 'f', 0)
            .arg(m_batchTotalBoxes));
        m_btnInfer->setEnabled(true);
        m_btnBatch->setEnabled(m_imageList.size() > 1);
        m_btnPrev->setEnabled(m_imageIndex > 0);
        m_btnNext->setEnabled(m_imageIndex < m_imageList.size() - 1);
        m_inferProgressBar->setFormat("完成");
        QTimer::singleShot(3000, this, [this]{
            m_inferProgressBar->setVisible(false);
            m_inferStepLbl->setVisible(false);
        });
        // 清理临时文件夹
        if (!m_batchTempDir.isEmpty()) {
            QDir(m_batchTempDir).removeRecursively();
            m_batchTempDir.clear();
        }
        return;
    }

    // 计算当前批次的范围
    int end = qMin(m_batchStart + BATCH_SIZE, m_imageList.size());
    int chunkSize = end - m_batchStart;

    // 创建临时子文件夹，放入当前批次的图片（符号链接或复制文件名列表）
    // 注意：Windows 下以 '.' 开头的目录名 mkpath 可能静默失败，因此去掉前缀点号
    m_batchTempDir = m_folderPath + "/batch_temp";
    QDir dir(m_batchTempDir);
    if (!dir.exists()) {
        if (!dir.mkpath(".")) {
            LOG("❌ 无法创建临时目录: " + m_batchTempDir);
            m_batchMode = false;
            m_btnInfer->setEnabled(true);
            m_btnBatch->setEnabled(m_imageList.size() > 1);
            m_btnPrev->setEnabled(m_imageIndex > 0);
            m_btnNext->setEnabled(m_imageIndex < m_imageList.size() - 1);
            m_inferProgressBar->setVisible(false);
            m_inferStepLbl->setVisible(false);
            return;
        }
    }

    // 清空临时文件夹
    for (const auto& f : dir.entryList(QDir::Files))
        dir.remove(f);

    // 在临时文件夹中创建符号链接（Windows 需要 admin 权限，退而用复制）
    for (int i = m_batchStart; i < end; ++i) {
        QString src = m_folderPath + "/" + m_imageList[i];
        QString dst = m_batchTempDir + "/" + m_imageList[i];
        QFile::remove(dst);  // 先删除再复制，防止旧文件残留
        QFile::copy(src, dst);
    }

    int chunkIdx = m_batchStart / BATCH_SIZE + 1;
    int totalChunks = (m_imageList.size() + BATCH_SIZE - 1) / BATCH_SIZE;
    m_inferStepLbl->setText(QString("批次 %1/%2  图片 %3-%4 / %5")
        .arg(chunkIdx).arg(totalChunks)
        .arg(m_batchStart + 1).arg(end).arg(m_imageList.size()));

    // 把临时文件夹传给 ViewModel/PythonBridge
    m_vm->selectImageCmd()->execute(m_batchTempDir);
    m_vm->inferOfflineCmd()->execute();
}

void InferenceWidget::onBatchChunkFinished(double ms)
{
    // 延迟清理上一批次的临时文件夹并启动下一批
    // 延迟 800ms 确保 Windows 上 Python 进程已完全释放文件句柄
    QTimer::singleShot(800, this, [this]{
        // 清理临时文件夹
        if (!m_batchTempDir.isEmpty()) {
            QDir(m_batchTempDir).removeRecursively();
            m_batchTempDir.clear();
        }
        // 推进到下一批
        m_batchStart += BATCH_SIZE;
        startNextBatch();
    });
}
