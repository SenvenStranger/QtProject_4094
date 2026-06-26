#include "InferenceHistoryWidget.h"
#include "ImageCanvas.h"
#include "DatabaseManager.h"
#include "AnnotationModel.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QGroupBox>
#include <QPushButton>
#include <QHeaderView>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QFileInfo>
#include <QDateTime>
#include <QMessageBox>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QTimer>
#include <QImage>

InferenceHistoryWidget::InferenceHistoryWidget(QWidget* parent) : QWidget(parent)
{
    setupUi();
    // 启动时不加载缩略图，避免阻塞启动；等用户切换到该页面时再加载
}

void InferenceHistoryWidget::setupUi()
{
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(8);

    m_splitter = new QSplitter(Qt::Horizontal, this);

    // ===== 左侧面板：记录列表 =====
    auto* leftPanel = new QWidget(this);
    auto* leftLay = new QVBoxLayout(leftPanel);
    leftLay->setContentsMargins(0, 0, 0, 0);
    leftLay->setSpacing(8);

    auto* title = new QLabel("📋  推理历史", this);
    title->setObjectName("sectionTitle");

    // 按钮行
    auto* btnRow = new QHBoxLayout;
    m_btnRefresh = new QPushButton("🔄 刷新", this);
    m_btnDelete  = new QPushButton("🗑️ 删除选中", this);
    m_btnDelete->setObjectName("dangerBtn");
    btnRow->addWidget(m_btnRefresh);
    btnRow->addWidget(m_btnDelete);
    btnRow->addStretch();

    m_listWidget = new QListWidget(this);
    m_listWidget->setIconSize(QSize(48, 48));

    leftLay->addWidget(title);
    leftLay->addLayout(btnRow);
    leftLay->addWidget(m_listWidget);

    // ===== 右侧面板：画布 + 统计 =====
    auto* rightPanel = new QWidget(this);
    auto* rightLay = new QVBoxLayout(rightPanel);
    rightLay->setContentsMargins(0, 0, 0, 0);
    rightLay->setSpacing(8);

    // 信息栏
    m_infoLbl = new QLabel("选择左侧记录查看详情", this);
    m_infoLbl->setObjectName("infoLabel");

    // 画布
    m_canvas = new ImageCanvas(this);
    m_canvas->setMode(ImageCanvas::View);

    // 统计表格
    auto* statsBox = new QGroupBox("检测统计", this);
    auto* statsLay = new QVBoxLayout(statsBox);

    m_statsTable = new QTableWidget(this);
    m_statsTable->setColumnCount(4);
    m_statsTable->setHorizontalHeaderLabels({"类别", "数量", "平均置信度", "占比"});
    m_statsTable->horizontalHeader()->setStretchLastSection(true);
    m_statsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_statsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_statsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_statsTable->setAlternatingRowColors(true);
    m_statsTable->setFixedHeight(180);
    statsLay->addWidget(m_statsTable);

    rightLay->addWidget(m_infoLbl);
    rightLay->addWidget(m_canvas, 1);
    rightLay->addWidget(statsBox);

    m_splitter->addWidget(leftPanel);
    m_splitter->addWidget(rightPanel);
    m_splitter->setSizes({260, 700});

    root->addWidget(m_splitter);

    // ---- 信号连接 ----
    connect(m_btnRefresh, &QPushButton::clicked, this, &InferenceHistoryWidget::refreshHistory);
    connect(m_btnDelete,  &QPushButton::clicked, this, &InferenceHistoryWidget::onDeleteRecord);
    connect(m_listWidget, &QListWidget::currentRowChanged, this, &InferenceHistoryWidget::onRecordClicked);
}

void InferenceHistoryWidget::refreshHistory()
{
    auto rows = DatabaseManager::instance()->queryAllInferResults();
    m_listWidget->blockSignals(true);
    m_listWidget->clear();
    for (const auto& row : rows) {
        int id = row["id"].toInt();
        QString imagePath = row["image_path"].toString();
        QString modelPath = row["model_path"].toString();
        QString mode = row["mode"].toString();
        double timeMs = row["infer_time_ms"].toDouble();
        QString createdAt = row["created_at"].toString();

        // 解析 results_json 获取 box 数量
        QString json = row["results_json"].toString();
        int boxCount = 0;
        QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
        if (doc.isObject()) {
            boxCount = doc.object()["boxes"].toArray().size();
        }

        QString imgName = imagePath.isEmpty() ? "未知" : QFileInfo(imagePath).fileName();
        QString modelName = modelPath.isEmpty() ? "" : QFileInfo(modelPath).fileName();
        QString modeIcon = (mode == "online") ? "🌐" : "💻";

        QString text = QString("%1 %2\n  %3 | ⏱ %4ms | 📦 %5个框")
                           .arg(modeIcon)
                           .arg(imgName)
                           .arg(modelName)
                           .arg(timeMs, 0, 'f', 1)
                           .arg(boxCount);

        auto* item = new QListWidgetItem(text, m_listWidget);
        item->setData(Qt::UserRole, id);
        item->setData(Qt::UserRole + 1, imagePath);
        item->setData(Qt::UserRole + 2, createdAt);
        item->setToolTip(QString("ID: %1\n%2").arg(id).arg(createdAt));

        // 缩略图延迟加载，不在构造函数中同步加载大图
        item->setData(Qt::UserRole + 3, imagePath);  // 存储路径，需要时再加载
    }
    m_listWidget->blockSignals(false);

    m_infoLbl->setText(QString("共 %1 条推理记录").arg(rows.size()));

    // 异步加载缩略图（限制并发数，避免卡顿）
    loadThumbnails();
}

void InferenceHistoryWidget::onRecordClicked(int row)
{
    if (row < 0) return;
    auto* item = m_listWidget->item(row);
    if (!item) return;

    int recordId = item->data(Qt::UserRole).toInt();
    loadAndDisplay(recordId);
}

void InferenceHistoryWidget::loadAndDisplay(int recordId)
{
    auto rows = DatabaseManager::instance()->queryInferResultById(recordId);
    if (rows.isEmpty()) return;

    auto& row = rows[0];
    QString imagePath = row["image_path"].toString();
    QString modelPath = row["model_path"].toString();
    QString mode = row["mode"].toString();
    double timeMs = row["infer_time_ms"].toDouble();
    QString createdAt = row["created_at"].toString();
    QString resultsJson = row["results_json"].toString();

    // 解析 boxes
    QList<DetectionBox> boxes;
    QJsonDocument doc = QJsonDocument::fromJson(resultsJson.toUtf8());
    if (doc.isObject()) {
        for (const auto& bv : doc.object()["boxes"].toArray()) {
            auto bo = bv.toObject();
            DetectionBox b;
            b.label      = bo["label"].toString();
            b.confidence = (float)bo["confidence"].toDouble();
            b.x = (float)bo["x"].toDouble();
            b.y = (float)bo["y"].toDouble();
            b.w = (float)bo["w"].toDouble();
            b.h = (float)bo["h"].toDouble();
            boxes.append(b);
        }
    }

    // 显示图片
    if (!imagePath.isEmpty()) {
        m_canvas->setImage(imagePath);
    }

    // 显示检测框
    QStringList labels;
    for (const auto& b : boxes)
        if (!labels.contains(b.label)) labels.append(b.label);
    m_canvas->setBoxes(boxes, labels);

    // 更新信息标签
    QString modeStr = (mode == "online") ? "在线" : "离线";
    m_infoLbl->setText(QString("📷 %1  |  🧠 %2  |  ⏱ %3ms  |  📦 %4 个检测框  |  🕐 %5")
                           .arg(QFileInfo(imagePath).fileName())
                           .arg(QFileInfo(modelPath).fileName())
                           .arg(timeMs, 0, 'f', 1)
                           .arg(boxes.size())
                           .arg(createdAt));

    // 更新统计表格
    // 按类别统计
    QMap<QString, int> labelCount;
    QMap<QString, double> labelConfSum;
    for (const auto& b : boxes) {
        labelCount[b.label]++;
        labelConfSum[b.label] += b.confidence;
    }

    m_statsTable->setRowCount(labelCount.size());
    int r = 0;
    for (auto it = labelCount.constBegin(); it != labelCount.constEnd(); ++it, ++r) {
        const QString& label = it.key();
        int count = it.value();
        double avgConf = labelConfSum[label] / count;
        double pct = boxes.isEmpty() ? 0.0 : (double)count / boxes.size() * 100.0;

        m_statsTable->setItem(r, 0, new QTableWidgetItem(label));
        m_statsTable->setItem(r, 1, new QTableWidgetItem(QString::number(count)));
        m_statsTable->setItem(r, 2, new QTableWidgetItem(QString("%1%").arg(avgConf * 100, 0, 'f', 1)));
        m_statsTable->setItem(r, 3, new QTableWidgetItem(QString("%1%").arg(pct, 0, 'f', 1)));
    }

    // 如果没有检测框
    if (labelCount.isEmpty()) {
        m_statsTable->setRowCount(1);
        m_statsTable->setItem(0, 0, new QTableWidgetItem("无检测结果"));
        m_statsTable->setSpan(0, 0, 1, 4);
    }
}

void InferenceHistoryWidget::onDeleteRecord()
{
    int row = m_listWidget->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "提示", "请先选择要删除的记录");
        return;
    }

    auto* item = m_listWidget->item(row);
    int id = item->data(Qt::UserRole).toInt();

    auto reply = QMessageBox::question(this, "确认删除",
        QString("确定删除第 %1 条推理记录吗？").arg(id),
        QMessageBox::Yes | QMessageBox::No);
    if (reply != QMessageBox::Yes) return;

    if (DatabaseManager::instance()->deleteInferResult(id)) {
        delete m_listWidget->takeItem(row);
        m_infoLbl->setText("记录已删除");
    }
}

// 异步加载缩略图：通过 QTimer 分批加载，最多加载前 50 张
void InferenceHistoryWidget::loadThumbnails()
{
    int count = m_listWidget->count();
    if (count == 0) return;

    int maxLoad = qMin(count, 50);  // 最多加载 50 张缩略图
    int* pending = new int(0);
    QTimer* timer = new QTimer(this);
    timer->setSingleShot(false);
    timer->setInterval(0);

    connect(timer, &QTimer::timeout, this, [this, timer, pending, maxLoad]{
        int idx = *pending;
        if (idx >= maxLoad) {
            timer->stop();
            timer->deleteLater();
            delete pending;
            return;
        }
        (*pending)++;

        auto* item = m_listWidget->item(idx);
        if (!item) return;

        QString imagePath = item->data(Qt::UserRole + 3).toString();
        if (!imagePath.isEmpty() && QFileInfo::exists(imagePath)) {
            QImage img(imagePath);
            if (!img.isNull()) {
                item->setIcon(QPixmap::fromImage(img.scaled(48, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
            }
        }
    });
    timer->start();
}
