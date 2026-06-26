#include "TrainResultWidget.h"
#include "DatabaseManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QHeaderView>
#include <QMessageBox>
#include <QFileDialog>
#include <QDir>
#include <QProcess>

TrainResultWidget::TrainResultWidget(QWidget* parent) : QWidget(parent)
{
    setupUi();
    loadTaskList();
}

void TrainResultWidget::setupUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(8);

    auto* title = new QLabel("📋  训练结果", this);
    title->setObjectName("sectionTitle");
    root->addWidget(title);

    auto* splitter = new QSplitter(Qt::Horizontal, this);

    // ---- 左侧：任务列表 ----
    auto* leftBox = new QGroupBox("训练任务列表", this);
    auto* leftLay = new QVBoxLayout(leftBox);

    auto* topRow = new QHBoxLayout;
    m_btnRefresh = new QPushButton("🔄 刷新", this);
    topRow->addWidget(m_btnRefresh);
    topRow->addStretch();
    leftLay->addLayout(topRow);

    m_taskTable = new QTableWidget(this);
    m_taskTable->setColumnCount(5);
    m_taskTable->setHorizontalHeaderLabels({"ID", "任务名", "模型", "状态", "创建时间"});
    m_taskTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_taskTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_taskTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_taskTable->setSelectionMode(QAbstractItemView::SingleSelection);
    leftLay->addWidget(m_taskTable);

    // ---- 右侧：任务详情 ----
    auto* rightWidget = new QWidget(this);
    auto* rightLay = new QVBoxLayout(rightWidget);
    rightLay->setContentsMargins(0, 0, 0, 0);

    // 基本信息
    auto* infoBox = new QGroupBox("基本信息", this);
    auto* infoForm = new QFormLayout(infoBox);
    m_lblTaskName   = new QLabel("-", this);
    m_lblModelType  = new QLabel("-", this);
    m_lblDataset    = new QLabel("-", this);
    m_lblStatus     = new QLabel("-", this);
    m_lblProgress   = new QLabel("-", this);
    m_lblCreateTime = new QLabel("-", this);
    m_lblModelPath  = new QLabel("-", this);
    m_lblModelPath->setWordWrap(true);

    infoForm->addRow("任务名称:", m_lblTaskName);
    infoForm->addRow("基础模型:", m_lblModelType);
    infoForm->addRow("数据集路径:", m_lblDataset);
    infoForm->addRow("状态:", m_lblStatus);
    infoForm->addRow("进度:", m_lblProgress);
    infoForm->addRow("创建时间:", m_lblCreateTime);
    infoForm->addRow("模型路径:", m_lblModelPath);

    auto* dirRow = new QHBoxLayout;
    m_btnOpenDir = new QPushButton("📂 打开模型目录", this);
    dirRow->addWidget(m_btnOpenDir);
    dirRow->addStretch();
    infoForm->addRow(dirRow);

    // 性能指标
    auto* metricBox = new QGroupBox("性能指标", this);
    auto* metricForm = new QFormLayout(metricBox);
    m_lblBestMap50     = new QLabel("-", this);
    m_lblFinalBoxLoss  = new QLabel("-", this);
    m_lblFinalClsLoss  = new QLabel("-", this);
    m_lblFinalDflLoss  = new QLabel("-", this);

    // 给指标 label 加大字号和颜色
    auto makeMetricStyle = [](const QString& color) {
        return QString("font-size:16px; font-weight:bold; color:%1;").arg(color);
    };
    m_lblBestMap50->setStyleSheet(makeMetricStyle("#4CAF50"));     // 绿色
    m_lblFinalBoxLoss->setStyleSheet(makeMetricStyle("#FF6363"));  // 红色
    m_lblFinalClsLoss->setStyleSheet(makeMetricStyle("#63C863"));  // 绿色偏淡
    m_lblFinalDflLoss->setStyleSheet(makeMetricStyle("#6396FF"));  // 蓝色

    metricForm->addRow("最佳 mAP50:", m_lblBestMap50);
    metricForm->addRow("最终 box_loss:", m_lblFinalBoxLoss);
    metricForm->addRow("最终 cls_loss:", m_lblFinalClsLoss);
    metricForm->addRow("最终 dfl_loss:", m_lblFinalDflLoss);

    // 训练配置
    auto* cfgBox = new QGroupBox("训练配置 (JSON)", this);
    auto* cfgLay = new QVBoxLayout(cfgBox);
    m_txtConfig = new QTextEdit(this);
    m_txtConfig->setReadOnly(true);
    m_txtConfig->setFont(QFont("Consolas", 10));
    m_txtConfig->setMaximumHeight(180);
    cfgLay->addWidget(m_txtConfig);

    rightLay->addWidget(infoBox);
    rightLay->addWidget(metricBox);
    rightLay->addWidget(cfgBox, 1);

    splitter->addWidget(leftBox);
    splitter->addWidget(rightWidget);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 2);
    root->addWidget(splitter, 1);

    // ---- 信号绑定 ----
    connect(m_taskTable, &QTableWidget::cellClicked, this, &TrainResultWidget::onTaskSelected);
    connect(m_btnRefresh, &QPushButton::clicked, this, &TrainResultWidget::onRefresh);
    connect(m_btnOpenDir, &QPushButton::clicked, this, &TrainResultWidget::onOpenModelDir);
}

void TrainResultWidget::loadTaskList()
{
    m_taskRows = DatabaseManager::instance()->queryTrainTasks();
    m_taskTable->setRowCount(m_taskRows.size());
    for (int i = 0; i < m_taskRows.size(); ++i) {
        const auto& row = m_taskRows[i];
        m_taskTable->setItem(i, 0, new QTableWidgetItem(QString::number(row["id"].toInt())));
        m_taskTable->setItem(i, 1, new QTableWidgetItem(row["task_name"].toString()));
        m_taskTable->setItem(i, 2, new QTableWidgetItem(row["model_type"].toString()));
        QString status = row["status"].toString();
        // 状态显示加图标
        QString statusIcon;
        if (status == "done")    statusIcon = "✅ ";
        else if (status == "failed") statusIcon = "❌ ";
        else if (status == "running") statusIcon = "⏳ ";
        else statusIcon = "⏸ ";
        m_taskTable->setItem(i, 3, new QTableWidgetItem(statusIcon + status));
        m_taskTable->setItem(i, 4, new QTableWidgetItem(row["created_at"].toString()));
    }

    // 默认选中第一行
    if (!m_taskRows.isEmpty()) {
        m_taskTable->selectRow(0);
        showTaskDetail(m_taskRows[0]["id"].toInt());
    } else {
        // 无数据时清空详情区
        m_lblTaskName->setText("-");
        m_lblModelType->setText("-");
        m_lblDataset->setText("-");
        m_lblStatus->setText("-");
        m_lblProgress->setText("-");
        m_lblCreateTime->setText("-");
        m_lblModelPath->setText("-");
        m_lblBestMap50->setText("-");
        m_lblFinalBoxLoss->setText("-");
        m_lblFinalClsLoss->setText("-");
        m_lblFinalDflLoss->setText("-");
        m_txtConfig->clear();
    }
}

void TrainResultWidget::onTaskSelected(int row, int col)
{
    Q_UNUSED(col);
    if (row < 0 || row >= m_taskRows.size()) return;
    int taskId = m_taskRows[row]["id"].toInt();
    showTaskDetail(taskId);
}

void TrainResultWidget::showTaskDetail(int taskId)
{
    auto details = DatabaseManager::instance()->queryTrainTaskById(taskId);
    if (details.isEmpty()) return;
    const auto& d = details[0];

    m_lblTaskName->setText(d["task_name"].toString());
    m_lblModelType->setText(d["model_type"].toString());
    m_lblDataset->setText(d["dataset_path"].toString());

    QString status = d["status"].toString();
    QString statusIcon;
    if (status == "done")    statusIcon = "✅ 完成";
    else if (status == "failed") statusIcon = "❌ 失败";
    else if (status == "running") statusIcon = "⏳ 运行中";
    else statusIcon = "⏸ 等待";
    m_lblStatus->setText(statusIcon);

    double progress = d["progress"].toDouble();
    m_lblProgress->setText(QString("%1%").arg((int)(progress * 100)));
    m_lblCreateTime->setText(d["created_at"].toString());

    QString modelPath = d["model_path"].toString();
    m_lblModelPath->setText(modelPath.isEmpty() ? "（未生成）" : modelPath);

    // 性能指标
    double bestMap50    = d["best_map50"].toDouble();
    double finalBoxLoss = d["final_box_loss"].toDouble();
    double finalClsLoss = d["final_cls_loss"].toDouble();
    double finalDflLoss = d["final_dfl_loss"].toDouble();

    m_lblBestMap50->setText(bestMap50 > 0 ? QString::number(bestMap50, 'f', 4) : "—");
    m_lblFinalBoxLoss->setText(finalBoxLoss > 0 ? QString::number(finalBoxLoss, 'f', 4) : "—");
    m_lblFinalClsLoss->setText(finalClsLoss > 0 ? QString::number(finalClsLoss, 'f', 4) : "—");
    m_lblFinalDflLoss->setText(finalDflLoss > 0 ? QString::number(finalDflLoss, 'f', 4) : "—");

    // 训练配置 JSON
    m_txtConfig->setPlainText(d["config_json"].toString());

    // 打开模型目录按钮：只在有模型路径时启用
    m_btnOpenDir->setEnabled(!modelPath.isEmpty());
}

void TrainResultWidget::onRefresh()
{
    loadTaskList();
}

void TrainResultWidget::onOpenModelDir()
{
    QString modelPath = m_lblModelPath->text();
    if (modelPath.isEmpty() || modelPath == "（未生成）") return;
    // 打开模型文件所在目录
    QFileInfo fi(modelPath);
    QString dir = fi.absolutePath();
    if (QDir(dir).exists()) {
        // 使用系统资源管理器打开目录
#ifdef Q_OS_WIN
        QProcess::startDetached("explorer", QStringList{dir});
#else
        QProcess::startDetached("xdg-open", QStringList{dir});
#endif
    } else {
        QMessageBox::warning(this, "提示", "模型目录不存在: " + dir);
    }
}
