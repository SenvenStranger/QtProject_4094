#include "TrainWidget.h"
#include "DatabaseManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QFileDialog>
#include <QHeaderView>
#include <QSplitter>
#include <QFormLayout>
#include <QTableWidget>
#include <QMessageBox>
#include <QScrollBar>
#include <QRegularExpression>
#include <QDir>

TrainWidget::TrainWidget(QWidget* parent) : QWidget(parent)
{
    m_vm = new TrainViewModel(this);
    setupUi();
    bindViewModel();
}

void TrainWidget::setupUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12,12,12,12);
    root->setSpacing(8);

    auto* title = new QLabel("🧠  模型训练", this);
    title->setObjectName("sectionTitle");
    root->addWidget(title);

    auto* splitter = new QSplitter(Qt::Horizontal, this);

    // 左侧：配置面板
    auto* cfgBox = new QGroupBox("训练配置", this);
    auto* form = new QFormLayout(cfgBox);
    m_taskNameEdit = new QLineEdit("task_001", this);
    m_modelCb = new QComboBox(this);
    m_modelCb->addItems(m_vm->availableModels());

    // 数据集行：下拉 + 刷新 + 手动浏览
    auto* dsRow = new QHBoxLayout;
    m_datasetCombo = new QComboBox(this);
    m_datasetCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_datasetCombo->setMinimumWidth(180);
    m_btnRefreshDs = new QPushButton("🔄", this);
    m_btnRefreshDs->setFixedWidth(32);
    m_btnRefreshDs->setToolTip("刷新数据集列表");
    m_btnBrowseDs = new QPushButton("📂 浏览...", this);
    m_btnBrowseDs->setFixedWidth(80);
    m_btnBrowseDs->setToolTip("手动选择 data.yaml 文件或数据集目录");
    dsRow->addWidget(m_datasetCombo, 1);
    dsRow->addWidget(m_btnRefreshDs);
    dsRow->addWidget(m_btnBrowseDs);

    // 训练集路径行
    auto* trainDirRow = new QHBoxLayout;
    m_trainDirEdit = new QLineEdit(this);
    m_trainDirEdit->setPlaceholderText("训练集目录路径（如 data/train/images）");
    m_btnBrowseTrainDir = new QPushButton("📂", this);
    m_btnBrowseTrainDir->setFixedWidth(32);
    m_btnBrowseTrainDir->setToolTip("选择训练集目录");
    trainDirRow->addWidget(m_trainDirEdit, 1);
    trainDirRow->addWidget(m_btnBrowseTrainDir);

    // 验证集路径行
    auto* valDirRow = new QHBoxLayout;
    m_valDirEdit = new QLineEdit(this);
    m_valDirEdit->setPlaceholderText("验证集目录路径（如 data/valid/images）");
    m_btnBrowseValDir = new QPushButton("📂", this);
    m_btnBrowseValDir->setFixedWidth(32);
    m_btnBrowseValDir->setToolTip("选择验证集目录");
    valDirRow->addWidget(m_valDirEdit, 1);
    valDirRow->addWidget(m_btnBrowseValDir);

    m_configEdit = new QTextEdit(this);
    m_configEdit->setMaximumHeight(120);
    m_configEdit->setFont(QFont("Consolas", 10));
    m_configEdit->setPlainText(
        "{\n"
        "  \"epochs\": 100,\n"
        "  \"imgsz\": 640,\n"
        "  \"batch\": 16,\n"
        "  \"device\": \"0\",\n"
        "  \"lr0\": 0.01,\n"
        "  \"patience\": 20,\n"
        "  \"workers\": 4\n"
        "}");

    auto* btnRow = new QHBoxLayout;
    m_btnStart = new QPushButton("▶  开始训练", this);
    m_btnStart->setObjectName("primaryBtn");
    m_btnStop  = new QPushButton("⏹  停止", this);
    m_btnStop->setObjectName("dangerBtn");
    m_btnStop->setEnabled(false);
    btnRow->addWidget(m_btnStart);
    btnRow->addWidget(m_btnStop);

    m_progress = new QProgressBar(this);
    m_statusLbl = new QLabel("就绪", this);
    m_statusLbl->setObjectName("infoLabel");

    form->addRow("任务名称:", m_taskNameEdit);
    form->addRow("基础模型:", m_modelCb);
    form->addRow("数据集:", dsRow);
    form->addRow("训练集路径:", trainDirRow);
    form->addRow("验证集路径:", valDirRow);
    form->addRow("训练配置 (JSON):", m_configEdit);
    form->addRow(new QWidget); // spacer
    form->addRow(btnRow);
    form->addRow("进度:", m_progress);
    form->addRow(m_statusLbl);

    // 右侧：图表 + 日志 + 任务列表（用垂直 splitter）
    auto* rightWidget = new QWidget(this);
    auto* rightLay = new QVBoxLayout(rightWidget);
    rightLay->setContentsMargins(0,0,0,0);

    // 训练曲线图表（自定义 QPainter 组件）
    m_chart = new TrainingChartWidget(this);
    m_chart->setTitle("训练曲线（实时）");
    m_chart->addSeries("box_loss", QColor(255, 99, 99));
    m_chart->addSeries("cls_loss", QColor(99, 200, 99));
    m_chart->addSeries("dfl_loss", QColor(99, 150, 255));
    m_chart->addSeries("mAP50",   QColor(255, 200, 60));

    auto* chartBox = new QGroupBox("训练曲线", this);
    auto* chartLay = new QVBoxLayout(chartBox);
    chartLay->addWidget(m_chart);

    // 日志
    auto* logBox = new QGroupBox("训练日志", this);
    auto* logLay = new QVBoxLayout(logBox);
    m_logEdit = new QTextEdit(this);
    m_logEdit->setReadOnly(true);
    m_logEdit->setFont(QFont("Consolas", 10));
    m_logEdit->setMaximumHeight(200);
    logLay->addWidget(m_logEdit);

    // 历史任务
    auto* histBox = new QGroupBox("历史任务", this);
    auto* histLay = new QVBoxLayout(histBox);
    m_taskTable = new QTableWidget(this);
    m_taskTable->setColumnCount(5);
    m_taskTable->setHorizontalHeaderLabels({"ID","任务名","模型","状态","进度"});
    m_taskTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_taskTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_taskTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    histLay->addWidget(m_taskTable);

    rightLay->addWidget(chartBox);
    rightLay->addWidget(logBox);
    rightLay->addWidget(histBox, 1);

    splitter->addWidget(cfgBox);
    splitter->addWidget(rightWidget);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 2);
    root->addWidget(splitter, 1);
}

void TrainWidget::bindViewModel()
{
    connect(m_vm, &TrainViewModel::progressChanged, this, &TrainWidget::onProgressChanged);
    connect(m_vm, &TrainViewModel::logAppended,     this, &TrainWidget::onLogAppended);
    connect(m_vm, &TrainViewModel::trainFinished,   this, &TrainWidget::onTrainFinished);
    connect(m_vm, &TrainViewModel::tasksChanged,    this, [this]{
        const auto& tasks = m_vm->tasks();
        m_taskTable->setRowCount(tasks.size());
        for (int i = 0; i < tasks.size(); ++i) {
            const auto& t = tasks[i];
            m_taskTable->setItem(i,0, new QTableWidgetItem(QString::number(t.id)));
            m_taskTable->setItem(i,1, new QTableWidgetItem(t.taskName));
            m_taskTable->setItem(i,2, new QTableWidgetItem(t.modelType));
            m_taskTable->setItem(i,3, new QTableWidgetItem(t.status));
            auto* prog = new QTableWidgetItem(QString("%1%").arg((int)(t.progress*100)));
            m_taskTable->setItem(i,4, prog);
        }
    });
    connect(m_btnRefreshDs, &QPushButton::clicked, this, &TrainWidget::refreshDatasetCombo);
    connect(m_btnBrowseDs, &QPushButton::clicked, this, [this]{
        // 优先选 yaml 文件，没有再选目录
        QString yaml = QFileDialog::getOpenFileName(this, "选择数据集 yaml", QString(),
                                                    "YAML 文件 (*.yaml *.yml);;所有文件 (*)");
        if (yaml.isEmpty())
            yaml = QFileDialog::getExistingDirectory(this, "选择数据集目录");
        if (!yaml.isEmpty()) {
            // 临时插入下拉
            m_datasetCombo->insertItem(0, "📂 " + yaml, yaml);
            m_datasetCombo->setCurrentIndex(0);
        }
    });

    // 数据集下拉选择变化 → 自动填充训练集/验证集路径
    connect(m_datasetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx){
        if (idx < 0 || idx >= m_datasetRows.size()) {
            m_trainDirEdit->clear();
            m_valDirEdit->clear();
            return;
        }
        const auto& row = m_datasetRows[idx];
        QString basePath = row["dataset_path"].toString();
        QString trainDir = row["train_dir"].toString();
        QString validDir = row["valid_dir"].toString();
        // 拼完整路径：若 trainDir 是相对路径则拼接 basePath
        if (!trainDir.isEmpty()) {
            m_trainDirEdit->setText(QDir(basePath).filePath(trainDir));
        } else if (QDir(basePath + "/train/images").exists()) {
            m_trainDirEdit->setText(basePath + "/train/images");
        } else if (QDir(basePath + "/train").exists()) {
            m_trainDirEdit->setText(basePath + "/train");
        } else {
            m_trainDirEdit->clear();
        }
        if (!validDir.isEmpty()) {
            m_valDirEdit->setText(QDir(basePath).filePath(validDir));
        } else if (QDir(basePath + "/valid/images").exists()) {
            m_valDirEdit->setText(basePath + "/valid/images");
        } else if (QDir(basePath + "/val/images").exists()) {
            m_valDirEdit->setText(basePath + "/val/images");
        } else if (QDir(basePath + "/valid").exists()) {
            m_valDirEdit->setText(basePath + "/valid");
        } else {
            m_valDirEdit->clear();
        }
    });

    // 训练集/验证集浏览按钮
    connect(m_btnBrowseTrainDir, &QPushButton::clicked, this, [this]{
        QString dir = QFileDialog::getExistingDirectory(this, "选择训练集目录");
        if (!dir.isEmpty()) m_trainDirEdit->setText(dir);
    });
    connect(m_btnBrowseValDir, &QPushButton::clicked, this, [this]{
        QString dir = QFileDialog::getExistingDirectory(this, "选择验证集目录");
        if (!dir.isEmpty()) m_valDirEdit->setText(dir);
    });

    connect(m_btnStart, &QPushButton::clicked, this, &TrainWidget::onStartTrain);
    connect(m_btnStop,  &QPushButton::clicked, this, [this]{ m_vm->stopTrainCmd()->execute(); });

    // 初始化加载数据集下拉
    refreshDatasetCombo();
}

void TrainWidget::onStartTrain()
{
    // 优先取 combo 的 UserRole 数据（完整路径），否则取显示文本
    QString datasetPath = m_datasetCombo->currentData().toString();
    if (datasetPath.isEmpty())
        datasetPath = m_datasetCombo->currentText();

    if (datasetPath.isEmpty()) {
        QMessageBox::warning(this, "提示", "请选择或添加数据集");
        return;
    }
    QString trainDir = m_trainDirEdit->text().trimmed();
    QString valDir   = m_valDirEdit->text().trimmed();

    QVariantMap params;
    params["taskName"]    = m_taskNameEdit->text();
    params["modelType"]   = m_modelCb->currentText();
    params["datasetPath"] = datasetPath;
    params["configJson"]  = m_configEdit->toPlainText();
    params["trainDir"]    = trainDir;
    params["valDir"]      = valDir;
    m_vm->startTrainCmd()->execute(params);
    m_btnStart->setEnabled(false);
    m_btnStop->setEnabled(true);
    m_logEdit->clear();

    // 清空图表
    m_chart->clearAll();
}

void TrainWidget::onProgressChanged(double p)
{
    m_progress->setValue((int)(p * 100));
    m_statusLbl->setText(QString("训练中... %1%").arg((int)(p*100)));
}

void TrainWidget::onLogAppended(const QString& text)
{
    // text 格式："Epoch 1/100  loss=...  box=...  cls=...  dfl=...  mAP50=...\n{原始JSON}"
    // 拆分：第一行是格式化文本（显示到日志），第二行是原始 JSON（解析到图表）
    QStringList lines = text.split('\n');
    QString displayLine = lines.isEmpty() ? text : lines[0];
    QString jsonLine    = lines.size() >= 2 ? lines[1] : text;

    // 日志面板只显示格式化文本（避免原始JSON占满日志）
    m_logEdit->append(displayLine);
    m_logEdit->verticalScrollBar()->setValue(m_logEdit->verticalScrollBar()->maximum());

    // 用原始 JSON 行解析图表数据点，格式例如：
    //   {"epoch": 1, "box_loss": 0.5, "cls_loss": 0.3, "dfl_loss": 0.434, "mAP50": 0.12}
    QRegularExpression rxEpoch("\"epoch\"\\s*:\\s*(\\d+)");
    QRegularExpression rxBoxLoss("\"box_loss\"\\s*:\\s*([\\d.]+)");
    QRegularExpression rxClsLoss("\"cls_loss\"\\s*:\\s*([\\d.]+)");
    QRegularExpression rxDflLoss("\"dfl_loss\"\\s*:\\s*([\\d.]+)");
    QRegularExpression rxMap50("\"mAP50\"\\s*:\\s*([\\d.]+)");

    auto mEpoch = rxEpoch.match(jsonLine);
    if (mEpoch.hasMatch()) {
        int epoch = mEpoch.captured(1).toInt();

        double boxLoss = -1, clsLoss = -1, dflLoss = -1, map50 = -1;
        auto mBox = rxBoxLoss.match(jsonLine);
        auto mCls = rxClsLoss.match(jsonLine);
        auto mDfl = rxDflLoss.match(jsonLine);
        auto mMap = rxMap50.match(jsonLine);

        if (mBox.hasMatch()) boxLoss = mBox.captured(1).toDouble();
        if (mCls.hasMatch()) clsLoss = mCls.captured(1).toDouble();
        if (mDfl.hasMatch()) dflLoss = mDfl.captured(1).toDouble();
        if (mMap.hasMatch()) map50  = mMap.captured(1).toDouble();

        if (boxLoss >= 0) m_chart->addPoint(IDX_BOX_LOSS, epoch, boxLoss);
        if (clsLoss >= 0) m_chart->addPoint(IDX_CLS_LOSS, epoch, clsLoss);
        if (dflLoss >= 0) m_chart->addPoint(IDX_DFL_LOSS, epoch, dflLoss);
        if (map50  >= 0) m_chart->addPoint(IDX_MAP50,     epoch, map50);
    }
}

void TrainWidget::onTrainFinished(bool success)
{
    m_btnStart->setEnabled(true);
    m_btnStop->setEnabled(false);
    m_statusLbl->setText(success ? "✅ 训练完成" : "❌ 训练失败");
    if (success) m_progress->setValue(100);
}

void TrainWidget::refreshDatasetCombo()
{
    m_datasetRows = DatabaseManager::instance()->queryDatasetRegistry();
    m_datasetCombo->clear();
    if (m_datasetRows.isEmpty()) {
        m_datasetCombo->addItem("（暂无数据集，请先注册）");
        return;
    }
    for (const auto& row : m_datasetRows) {
        QString name     = row["dataset_name"].toString();
        QString trainDir = row["train_dir"].toString();
        // 显示名：DatasetName/train，若无 train_dir 则只显示名称
        QString displayName = trainDir.isEmpty() ? name : (name + "/train");
        QString path  = row["yaml_path"].toString();
        if (path.isEmpty()) path = row["dataset_path"].toString();
        int     nc    = row["num_classes"].toInt();
        int     total = row["total_images"].toInt();
        QString label = QString("%1  [%2类 / %3张]").arg(displayName).arg(nc).arg(total);
        m_datasetCombo->addItem(label, path);
    }
}
