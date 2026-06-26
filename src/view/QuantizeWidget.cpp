#include "QuantizeWidget.h"
#include "DatabaseManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QHeaderView>
#include <QDateTime>
#include <QSplitter>
#include <QScrollBar>

QuantizeWidget::QuantizeWidget(QWidget* parent)
    : QWidget(parent)
{
    m_vm = new QuantizeViewModel(this);
    setupUi();
    bindViewModel();
    refreshTables();
    refreshModelCombo();   // 初始加载注册表下拉
}

// ─────────────────────────── setupUi ───────────────────────────
void QuantizeWidget::setupUi()
{
    auto* root = new QVBoxLayout(this);
    root->setSpacing(8);
    root->setContentsMargins(12, 12, 12, 12);

    // ── 配置区 ──────────────────────────────────────────────────
    auto* cfgGroup = new QGroupBox("⚙️  量化配置", this);
    auto* grid     = new QGridLayout(cfgGroup);
    grid->setVerticalSpacing(8);
    grid->setHorizontalSpacing(8);

    // 任务名
    grid->addWidget(new QLabel("任务名称:"), 0, 0);
    m_taskNameEdit = new QLineEdit(this);
    m_taskNameEdit->setPlaceholderText("例：pcb_quant_fp16");
    grid->addWidget(m_taskNameEdit, 0, 1, 1, 3);

    // 原始模型 —— 注册表下拉 + 刷新 + 手动浏览兜底
    grid->addWidget(new QLabel("原始模型(.pt):"), 1, 0);
    m_modelCombo = new QComboBox(this);
    m_modelCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_modelCombo->setToolTip("从模型注册表中选择，仅显示 fp32 训练模型");
    m_btnRefreshModels = new QPushButton("🔄", this);
    m_btnRefreshModels->setFixedWidth(32);
    m_btnRefreshModels->setToolTip("刷新注册表");
    m_btnBrowseModel = new QPushButton("📂 浏览...", this);
    m_btnBrowseModel->setFixedWidth(80);
    m_btnBrowseModel->setToolTip("手动从文件夹选择 .pt 文件");
    auto* modelRow = new QHBoxLayout();
    modelRow->addWidget(m_modelCombo, 1);
    modelRow->addWidget(m_btnRefreshModels);
    modelRow->addWidget(m_btnBrowseModel);
    grid->addLayout(modelRow, 1, 1, 1, 3);

    // 当前选中路径提示（row 2）
    m_modelPathLbl = new QLabel(this);
    m_modelPathLbl->setStyleSheet("color:#888; font-size:11px;");
    m_modelPathLbl->setWordWrap(true);
    grid->addWidget(m_modelPathLbl, 2, 1, 1, 3);

    // 量化方式（row 3）
    grid->addWidget(new QLabel("量化方式:"), 3, 0);
    m_methodCb = new QComboBox(this);
    m_methodCb->addItems({"ptq_fp16 - FP16半精度", "ptq_int8 - PTQ INT8", "srt_int8 - SRT静态INT8"});
    grid->addWidget(m_methodCb, 3, 1);
    m_methodDesc = new QLabel(this);
    m_methodDesc->setWordWrap(true);
    m_methodDesc->setStyleSheet("color:#aaa; font-size:11px;");
    grid->addWidget(m_methodDesc, 3, 2, 1, 2);

    // 数据集（INT8 时启用）（row 4）
    grid->addWidget(new QLabel("校准数据集:"), 4, 0);
    m_datasetCombo = new QComboBox(this);
    m_datasetCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_datasetCombo->setToolTip("INT8量化必填：从数据集注册表选择");
    m_btnRefreshDs = new QPushButton("🔄", this);
    m_btnRefreshDs->setFixedWidth(30);
    m_btnRefreshDs->setToolTip("刷新数据集列表");
    m_btnBrowseData = new QPushButton("📂", this);
    m_btnBrowseData->setFixedWidth(30);
    m_btnBrowseData->setToolTip("手动选择数据集 yaml 或目录");
    auto* dataRow = new QHBoxLayout;
    dataRow->setContentsMargins(0,0,0,0);
    dataRow->addWidget(m_datasetCombo, 1);
    dataRow->addWidget(m_btnRefreshDs);
    dataRow->addWidget(m_btnBrowseData);
    auto* dataRowWidget = new QWidget(this);
    dataRowWidget->setLayout(dataRow);
    grid->addWidget(dataRowWidget, 4, 1, 1, 3);

    // 图像尺寸 + Batch（row 5）
    grid->addWidget(new QLabel("图像尺寸:"), 5, 0);
    m_imgszeEdit = new QLineEdit("640", this);
    m_imgszeEdit->setFixedWidth(80);
    grid->addWidget(m_imgszeEdit, 5, 1);

    grid->addWidget(new QLabel("Batch:"), 5, 2);
    m_batchEdit = new QLineEdit("32", this);
    m_batchEdit->setFixedWidth(80);
    grid->addWidget(m_batchEdit, 5, 3);

    // 输出目录（row 6）
    grid->addWidget(new QLabel("输出目录:"), 6, 0);
    m_outputEdit = new QLineEdit("runs/quantize", this);
    m_btnBrowseOut = new QPushButton("浏览...", this);
    m_btnBrowseOut->setFixedWidth(72);
    grid->addWidget(m_outputEdit, 6, 1, 1, 2);
    grid->addWidget(m_btnBrowseOut, 6, 3);

    root->addWidget(cfgGroup);

    // ── 按钮栏 ─────────────────────────────────────────────────
    auto* btnBar = new QHBoxLayout();
    m_btnStart = new QPushButton("▶  开始量化", this);
    m_btnStart->setObjectName("primaryBtn");
    m_btnStop  = new QPushButton("⏹  停止", this);
    m_btnStop->setEnabled(false);
    btnBar->addWidget(m_btnStart);
    btnBar->addWidget(m_btnStop);
    btnBar->addStretch();
    m_statusLbl = new QLabel("就绪", this);
    m_statusLbl->setStyleSheet("color:#888;");
    btnBar->addWidget(m_statusLbl);
    root->addLayout(btnBar);

    // ── 进度 + 日志 ────────────────────────────────────────────
    m_progress = new QProgressBar(this);
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    m_progress->setTextVisible(true);
    m_progress->setFormat("%p%  量化进度");
    root->addWidget(m_progress);

    m_logEdit = new QTextEdit(this);
    m_logEdit->setReadOnly(true);
    m_logEdit->setMaximumHeight(140);
    m_logEdit->setPlaceholderText("量化日志将在此输出...");
    root->addWidget(m_logEdit);

    // ── 下方：任务历史 + 模型注册表 ────────────────────────────
    m_tabs = new QTabWidget(this);
    m_tabs->setStyleSheet(R"(
        QTabWidget::pane {
            border: 1px solid #444;
            border-top: none;
        }
        QTabBar::tab {
            background: #2d2d3a;
            color: #aaaaaa;
            padding: 5px 16px;
            margin-right: 2px;
            border: 1px solid #444;
            border-bottom: none;
            border-radius: 4px 4px 0 0;
            font-size: 12px;
        }
        QTabBar::tab:selected {
            background: #4a4aff;
            color: #ffffff;
            font-weight: bold;
            border-color: #4a4aff;
        }
        QTabBar::tab:hover:!selected {
            background: #3a3a50;
            color: #dddddd;
        }
    )");

    // Tab 1: 量化任务历史
    auto* taskTab = new QWidget();
    auto* taskLay = new QVBoxLayout(taskTab);
    m_taskTable = new QTableWidget(this);
    m_taskTable->setColumnCount(8);
    m_taskTable->setHorizontalHeaderLabels({
        "ID", "任务名", "方法", "状态", "进度(%)", "量化模型路径", "大小(MB)", "创建时间"});
    m_taskTable->horizontalHeader()->setStretchLastSection(true);
    m_taskTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_taskTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    taskLay->addWidget(m_taskTable);
    m_tabs->addTab(taskTab, "📋  量化任务历史");

    // Tab 2: 模型注册表
    auto* regTab = new QWidget();
    auto* regLay = new QVBoxLayout(regTab);
    m_registryTable = new QTableWidget(this);
    m_registryTable->setColumnCount(6);
    m_registryTable->setHorizontalHeaderLabels({
        "ID", "模型名称", "量化方式", "大小(MB)", "模型路径", "注册时间"});
    m_registryTable->horizontalHeader()->setStretchLastSection(true);
    m_registryTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_registryTable->setEditTriggers(QAbstractItemView::NoEditTriggers);

    auto* regBtnBar = new QHBoxLayout();
    m_btnRegister = new QPushButton("📌  手动注册选中模型", this);
    regBtnBar->addWidget(m_btnRegister);
    regBtnBar->addStretch();
    regLay->addLayout(regBtnBar);
    regLay->addWidget(m_registryTable);
    m_tabs->addTab(regTab, "🗂️  模型注册表");

    root->addWidget(m_tabs, 1);

    // ── 信号连接 ──────────────────────────────────────────────
    connect(m_btnRefreshModels, &QPushButton::clicked, this, &QuantizeWidget::refreshModelCombo);
    connect(m_modelCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx){
        if (idx >= 0) {
            m_manualModelPath.clear();
            QString path = m_modelCombo->itemData(idx).toString();
            m_modelPathLbl->setText(path.isEmpty() ? "" : "📄 " + path);
        }
    });
    connect(m_btnBrowseModel, &QPushButton::clicked, this, [this]{
        QString p = QFileDialog::getOpenFileName(this, "选择模型文件",
            QString(), "PyTorch Models (*.pt)");
        if (!p.isEmpty()) {
            m_manualModelPath = p;
            m_modelPathLbl->setText("📂 手动选择：" + p);
            // 同时在下拉末尾插入临时项，方便用户看到
            int tmpIdx = m_modelCombo->findText("📂 " + QFileInfo(p).fileName());
            if (tmpIdx == -1) {
                m_modelCombo->addItem("📂 " + QFileInfo(p).fileName(), p);
                tmpIdx = m_modelCombo->count() - 1;
            }
            m_modelCombo->setCurrentIndex(tmpIdx);
        }
    });
    connect(m_btnRefreshDs, &QPushButton::clicked, this, &QuantizeWidget::refreshDatasetCombo);
    connect(m_btnBrowseData, &QPushButton::clicked, this, [this]{
        QString yaml = QFileDialog::getOpenFileName(this, "选择数据集 yaml", QString(),
                                                    "YAML 文件 (*.yaml *.yml);;所有文件 (*)");
        if (yaml.isEmpty())
            yaml = QFileDialog::getExistingDirectory(this, "选择校准数据集目录");
        if (!yaml.isEmpty()) {
            // 临时插入下拉
            QString label = "📂 " + QFileInfo(yaml).fileName();
            int tmpIdx = m_datasetCombo->findText(label);
            if (tmpIdx == -1) {
                m_datasetCombo->addItem(label, yaml);
                tmpIdx = m_datasetCombo->count() - 1;
            }
            m_datasetCombo->setCurrentIndex(tmpIdx);
        }
    });
    connect(m_btnBrowseOut, &QPushButton::clicked, this, [this]{
        QString p = QFileDialog::getExistingDirectory(this, "选择输出目录");
        if (!p.isEmpty()) m_outputEdit->setText(p);
    });
    connect(m_btnStart, &QPushButton::clicked, this, &QuantizeWidget::onStartQuant);
    connect(m_btnStop,  &QPushButton::clicked, this, [this]{ m_vm->stopQuantize(); });
    connect(m_methodCb, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &QuantizeWidget::onMethodChanged);
    connect(m_btnRegister, &QPushButton::clicked,
            this, &QuantizeWidget::onRegisterSelected);

    // 初始化方法说明
    onMethodChanged(0);

    // 初始加载数据集下拉
    refreshDatasetCombo();
}

// ─────────────────────────── bindViewModel ─────────────────────
void QuantizeWidget::bindViewModel()
{
    connect(m_vm, &QuantizeViewModel::progressChanged,
            this, &QuantizeWidget::onProgressChanged);
    connect(m_vm, &QuantizeViewModel::logAppended,
            this, &QuantizeWidget::onLogAppended);
    connect(m_vm, &QuantizeViewModel::quantFinished,
            this, &QuantizeWidget::onQuantFinished);
    connect(m_vm, &QuantizeViewModel::quantTasksChanged,
            this, &QuantizeWidget::refreshTables);
    connect(m_vm, &QuantizeViewModel::errorOccurred,
            this, [this](const QString& msg){
                QMessageBox::critical(this, "量化错误", msg);
            });
}

// ─────────────────────────── Slots ─────────────────────────────
void QuantizeWidget::onStartQuant()
{
    QString taskName = m_taskNameEdit->text().trimmed();
    if (taskName.isEmpty()) {
        taskName = "quant_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    }
    QString method = (m_methodCb->currentIndex() == 0) ? "ptq_fp16"
                   : (m_methodCb->currentIndex() == 1) ? "ptq_int8"
                   : "srt_int8";

    m_vm->startQuantize(
        taskName,
        currentModelPath(),
        method,
        m_datasetCombo->currentData().toString(),   // yaml/目录路径
        m_imgszeEdit->text().toInt(),
        m_batchEdit->text().toInt(),
        m_outputEdit->text().trimmed()
    );
    m_btnStart->setEnabled(false);
    m_btnStop->setEnabled(true);
    m_statusLbl->setText("量化中...");
}

void QuantizeWidget::onProgressChanged(double p)
{
    m_progress->setValue(qRound(p * 100));
}

void QuantizeWidget::onLogAppended(const QString& text)
{
    m_logEdit->append(text);
    m_logEdit->verticalScrollBar()->setValue(
        m_logEdit->verticalScrollBar()->maximum());
}

void QuantizeWidget::onQuantFinished(bool success)
{
    m_btnStart->setEnabled(true);
    m_btnStop->setEnabled(false);
    m_statusLbl->setText(success ? "✅ 量化完成" : "❌ 量化失败");
    if (success) m_progress->setValue(100);
    refreshTables();
}

void QuantizeWidget::onMethodChanged(int idx)
{
    static const QStringList descs = {
        "FP16 半精度：权重精度减半，速度提升约 1.5-2×，精度损失极小，无需数据集。",
        "PTQ INT8 动态量化：导出FP32 ONNX后用onnxruntime做动态INT8量化，无需校准数据集，速度快。",
        "SRT INT8 静态量化：用校准数据集精确统计激活值范围后做静态INT8量化，精度比动态量化更好，需数据集。"
    };
    m_methodDesc->setText(idx < descs.size() ? descs[idx] : "");
    bool needData = (idx == 2);  // 只有 SRT INT8 需要校准数据集
    m_datasetCombo->setEnabled(needData);
    m_btnRefreshDs->setEnabled(needData);
    m_btnBrowseData->setEnabled(needData);
}

void QuantizeWidget::onRegisterSelected()
{
    // 从量化历史表中找 done 状态的行，让用户注册
    int row = m_taskTable->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "提示", "请先在量化任务历史中选择一条完成的任务");
        return;
    }
    QString status    = m_taskTable->item(row, 3)->text();
    QString modelPath = m_taskTable->item(row, 5)->text();
    QString method    = m_taskTable->item(row, 2)->text();
    double  sizeMb    = m_taskTable->item(row, 6)->text().toDouble();

    if (status != "done") {
        QMessageBox::warning(this, "提示", "只能注册状态为 done 的量化模型");
        return;
    }
    if (modelPath.isEmpty()) {
        QMessageBox::warning(this, "提示", "该任务没有可用的量化模型路径");
        return;
    }
    QString name = QFileInfo(modelPath).baseName() + "_" + method;
    m_vm->registerModel(name, modelPath, method, sizeMb);
}

void QuantizeWidget::refreshTables()
{
    // 刷新量化任务表
    const auto& tasks = m_vm->quantTasks();
    m_taskTable->setRowCount(tasks.size());
    for (int i = 0; i < tasks.size(); ++i) {
        const auto& t = tasks[i];
        auto setCell = [&](int col, const QString& val){
            auto* item = new QTableWidgetItem(val);
            item->setTextAlignment(Qt::AlignCenter);
            m_taskTable->setItem(i, col, item);
        };
        setCell(0, t["id"].toString());
        setCell(1, t["task_name"].toString());
        setCell(2, t["method"].toString());
        setCell(3, t["status"].toString());
        setCell(4, QString::number(t["progress"].toDouble() * 100, 'f', 1));
        setCell(5, t["quant_model_path"].toString());
        setCell(6, QString::number(t["size_mb"].toDouble(), 'f', 2));
        setCell(7, t["created_at"].toString());

        // 状态颜色
        QString st = t["status"].toString();
        QColor rowColor = (st == "done") ? QColor(40,80,40)
                        : (st == "failed" || st == "stopped") ? QColor(80,40,40)
                        : (st == "running") ? QColor(40,60,80)
                        : QColor();
        if (rowColor.isValid()) {
            for (int c = 0; c < 8; ++c) {
                if (auto* it = m_taskTable->item(i, c))
                    it->setBackground(rowColor);
            }
        }
    }

    // 刷新模型注册表
    const auto& reg = m_vm->modelRegistry();
    m_registryTable->setRowCount(reg.size());
    for (int i = 0; i < reg.size(); ++i) {
        const auto& r = reg[i];
        auto setCell = [&](int col, const QString& val){
            auto* item = new QTableWidgetItem(val);
            item->setTextAlignment(Qt::AlignCenter);
            m_registryTable->setItem(i, col, item);
        };
        setCell(0, r["id"].toString());
        setCell(1, r["model_name"].toString());
        setCell(2, r["quant_method"].toString());
        setCell(3, QString::number(r["size_mb"].toDouble(), 'f', 2));
        setCell(4, r["model_path"].toString());
        setCell(5, r["registered_at"].toString());
    }
}

QString QuantizeWidget::methodDescription(const QString& method) const
{
    if (method == "ptq_fp16") return "FP16 半精度";
    if (method == "ptq_int8") return "PTQ INT8";
    if (method == "srt_int8") return "SRT INT8";
    return method;
}

// ── 刷新注册表下拉（只显示 fp32 原始训练模型） ──────────────────
void QuantizeWidget::refreshModelCombo()
{
    m_modelCombo->blockSignals(true);
    m_modelCombo->clear();

    auto rows = DatabaseManager::instance()->queryModelRegistry("fp32");
    for (const auto& r : rows) {
        QString name    = r["model_name"].toString();
        double  sizeMb  = r["size_mb"].toDouble();
        QString display = QString("%1  |  fp32  |  %2 MB")
                            .arg(name).arg(sizeMb, 0, 'f', 1);
        m_modelCombo->addItem(display, r["model_path"].toString());
    }

    if (m_modelCombo->count() == 0)
        m_modelCombo->addItem("（注册表无 fp32 模型，请先训练或手动浏览）", "");

    m_modelCombo->blockSignals(false);

    // 更新路径提示
    QString path = m_modelCombo->currentData().toString();
    m_modelPathLbl->setText(path.isEmpty() ? "" : "📄 " + path);
    m_manualModelPath.clear();
}

// ── 获取当前应使用的模型路径 ────────────────────────────────────
QString QuantizeWidget::currentModelPath() const
{
    if (!m_manualModelPath.isEmpty()) return m_manualModelPath;
    return m_modelCombo->currentData().toString();
}

// ── 刷新数据集下拉 ────────────────────────────────────────────
void QuantizeWidget::refreshDatasetCombo()
{
    m_datasetCombo->blockSignals(true);
    m_datasetCombo->clear();

    m_datasetRows = DatabaseManager::instance()->queryDatasetRegistry();
    for (const auto& row : m_datasetRows) {
        QString name  = row["dataset_name"].toString();
        QString path  = row["yaml_path"].toString();
        if (path.isEmpty()) path = row["dataset_path"].toString();
        int     nc    = row["num_classes"].toInt();
        int     total = row["total_images"].toInt();
        QString label = QString("%1  [%2类 / %3张]").arg(name).arg(nc).arg(total);
        m_datasetCombo->addItem(label, path);
    }

    if (m_datasetCombo->count() == 0)
        m_datasetCombo->addItem("（无数据集，请点📂手动选择）", "");

    m_datasetCombo->blockSignals(false);
}
