#include "ManualLabelWidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QFileDialog>
#include <QMessageBox>
#include <QInputDialog>
#include <QHeaderView>
#include <QSplitter>
#include <QScrollBar>
#include <QLabel>
#include <QFileInfo>
#include <QButtonGroup>
#include <QToolBar>
#include <QComboBox>
#include <QMenu>
#include <QAction>
#include <QPushButton>
#include <QShortcut>

ManualLabelWidget::ManualLabelWidget(QWidget* parent)
    : QWidget(parent)
{
    m_vm = new ManualLabelViewModel(this);
    setupUi();
    bindViewModel();
}

// ─────────────────────────── setupUi ───────────────────────────
void ManualLabelWidget::setupUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(4, 4, 4, 4);
    root->setSpacing(4);

    // ── 顶部工具栏 ────────────────────────────────────────────
    auto* toolbar = new QHBoxLayout();

    m_btnLoadDir = new QPushButton("📂  载入图片目录", this);
    m_btnLoadDir->setObjectName("primaryBtn");
    toolbar->addWidget(m_btnLoadDir);

    toolbar->addSpacing(12);

    // 绘制模式按钮组
    m_btnDraw = new QToolButton(this);
    m_btnDraw->setText("✏️ 绘制");
    m_btnDraw->setCheckable(true);
    m_btnDraw->setChecked(true);

    m_btnEdit = new QToolButton(this);
    m_btnEdit->setText("🖱️ 编辑");
    m_btnEdit->setCheckable(true);

    m_btnView = new QToolButton(this);
    m_btnView->setText("👁 查看");
    m_btnView->setCheckable(true);

    auto* modeGroup = new QButtonGroup(this);
    modeGroup->setExclusive(true);
    modeGroup->addButton(m_btnDraw);
    modeGroup->addButton(m_btnEdit);
    modeGroup->addButton(m_btnView);

    toolbar->addWidget(new QLabel("模式:", this));
    toolbar->addWidget(m_btnDraw);
    toolbar->addWidget(m_btnEdit);
    toolbar->addWidget(m_btnView);

    toolbar->addStretch();

    m_btnPrev = new QPushButton("◀  上一张", this);
    m_btnNext = new QPushButton("下一张  ▶", this);
    m_btnPrev->setEnabled(false);
    m_btnNext->setEnabled(false);
    m_navLbl  = new QLabel("0 / 0", this);
    m_navLbl->setAlignment(Qt::AlignCenter);
    m_navLbl->setMinimumWidth(80);
    toolbar->addWidget(m_btnPrev);
    toolbar->addWidget(m_navLbl);
    toolbar->addWidget(m_btnNext);

    toolbar->addSpacing(12);

    // 旋转按钮
    m_btnRotateL = new QPushButton("⟲ 左旋", this);
    m_btnRotateL->setToolTip("逆时针旋转 90°");
    m_btnRotateL->setFixedWidth(64);
    toolbar->addWidget(m_btnRotateL);

    m_btnRotateR = new QPushButton("右旋 ⟳", this);
    m_btnRotateR->setToolTip("顺时针旋转 90°");
    m_btnRotateR->setFixedWidth(64);
    toolbar->addWidget(m_btnRotateR);

    toolbar->addSpacing(12);
    m_btnSave = new QPushButton("💾  保存标注", this);
    m_btnSave->setObjectName("primaryBtn");
    toolbar->addWidget(m_btnSave);

    m_btnExport = new QPushButton("📤  导出 YOLO", this);
    toolbar->addWidget(m_btnExport);

    root->addLayout(toolbar);

    // ── 主体三栏 Splitter ─────────────────────────────────────
    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setHandleWidth(4);
    root->addWidget(splitter, 1);

    // 左栏：图片列表
    auto* leftPanel = new QWidget(splitter);
    auto* leftLay   = new QVBoxLayout(leftPanel);
    leftLay->setContentsMargins(0,0,0,0);
    leftLay->addWidget(new QLabel("🖼️  图片列表", leftPanel));
    m_imageList = new QListWidget(leftPanel);
    m_imageList->setIconSize(QSize(48, 48));
    leftLay->addWidget(m_imageList, 1);
    m_infoLbl = new QLabel("", leftPanel);
    m_infoLbl->setWordWrap(true);
    m_infoLbl->setStyleSheet("color:#888; font-size:11px;");
    leftLay->addWidget(m_infoLbl);
    splitter->addWidget(leftPanel);

    // 中栏：画布
    m_canvas = new ImageCanvas(this);
    m_canvas->setMode(ImageCanvas::Draw);
    splitter->addWidget(m_canvas);

    // 右栏：标签 + 标注列表
    auto* rightPanel = new QWidget(splitter);
    auto* rightLay   = new QVBoxLayout(rightPanel);
    rightLay->setContentsMargins(4,0,0,0);
    rightLay->setSpacing(6);

    // 标签管理
    auto* labelGroup = new QGroupBox("🏷️  标签管理", rightPanel);
    auto* labelLay   = new QVBoxLayout(labelGroup);
    m_labelList = new QListWidget(labelGroup);
    m_labelList->setMaximumHeight(160);
    m_labelList->setSelectionMode(QAbstractItemView::SingleSelection);
    labelLay->addWidget(m_labelList);

    auto* labelEditRow = new QHBoxLayout();
    m_labelEdit = new QLineEdit(labelGroup);
    m_labelEdit->setPlaceholderText("新标签名称...");
    m_btnAddLabel = new QPushButton("+", labelGroup);
    m_btnAddLabel->setFixedWidth(30);
    m_btnDelLabel = new QPushButton("-", labelGroup);
    m_btnDelLabel->setFixedWidth(30);
    labelEditRow->addWidget(m_labelEdit);
    labelEditRow->addWidget(m_btnAddLabel);
    labelEditRow->addWidget(m_btnDelLabel);
    labelLay->addLayout(labelEditRow);
    rightLay->addWidget(labelGroup);

    // 标注框列表
    auto* boxGroup = new QGroupBox("📐  当前标注框", rightPanel);
    auto* boxLay   = new QVBoxLayout(boxGroup);
    m_boxTable = new QTableWidget(rightPanel);
    m_boxTable->setColumnCount(7);
    m_boxTable->setHorizontalHeaderLabels({"#", "标签", "X", "Y", "W", "H", "操作"});
    m_boxTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_boxTable->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Fixed);
    m_boxTable->setColumnWidth(6, 60);
    m_boxTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_boxTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_boxTable->setContextMenuPolicy(Qt::CustomContextMenu);
    m_boxTable->setMaximumHeight(250);
    boxLay->addWidget(m_boxTable);

    // 快捷操作提示
    auto* boxHint = new QLabel("💡 双击标签可修改 | 右键或 Del 删除 | Ctrl+Z 撤销 | R 旋转", rightPanel);
    boxHint->setStyleSheet("color:#888;font-size:10px;");
    boxLay->addWidget(boxHint);

    rightLay->addWidget(boxGroup);
    rightLay->addStretch();

    splitter->addWidget(rightPanel);
    splitter->setSizes({200, 800, 220});

    // ── 信号连接 ──────────────────────────────────────────────
    connect(m_btnLoadDir, &QPushButton::clicked, this, &ManualLabelWidget::onLoadDirectory);
    connect(m_btnSave,    &QPushButton::clicked, this, &ManualLabelWidget::onSave);
    connect(m_btnPrev,    &QPushButton::clicked, this, &ManualLabelWidget::onPrev);
    connect(m_btnNext,    &QPushButton::clicked, this, &ManualLabelWidget::onNext);
    connect(m_btnExport,  &QPushButton::clicked, this, &ManualLabelWidget::onExportYolo);
    connect(m_btnAddLabel,&QPushButton::clicked, this, &ManualLabelWidget::onAddLabel);
    connect(m_btnDelLabel,&QPushButton::clicked, this, &ManualLabelWidget::onRemoveLabel);

    connect(m_imageList, &QListWidget::currentRowChanged,
            this, &ManualLabelWidget::onImageSelected);
    connect(m_labelList, &QListWidget::currentRowChanged,
            this, &ManualLabelWidget::onLabelSelected);

    // 表格右键菜单
    connect(m_boxTable, &QTableWidget::customContextMenuRequested,
            this, &ManualLabelWidget::onBoxTableContextMenu);

    // 双击标签列 → 弹出下拉修改标签
    connect(m_boxTable, &QTableWidget::cellDoubleClicked,
            this, [this](int row, int col){
        if (col == 1) onEditBoxLabel(row);
    });

    // 画布信号
    connect(m_canvas, &ImageCanvas::boxAdded,
            this, &ManualLabelWidget::onBoxAdded);
    connect(m_canvas, &ImageCanvas::boxDeleted,
            this, &ManualLabelWidget::onBoxDeleted);
    connect(m_canvas, &ImageCanvas::boxMoved,
            this, &ManualLabelWidget::onBoxMoved);
    connect(m_canvas, &ImageCanvas::boxSelected,
            this, &ManualLabelWidget::onBoxSelected);

    // 模式切换（不再强制重置旋转，标注框已支持旋转坐标变换）
    connect(m_btnDraw, &QToolButton::toggled, this, [this](bool on){
        if (on) m_canvas->setMode(ImageCanvas::Draw);
    });
    connect(m_btnEdit, &QToolButton::toggled, this, [this](bool on){
        if (on) m_canvas->setMode(ImageCanvas::Edit);
    });
    connect(m_btnView, &QToolButton::toggled, this, [this](bool on){
        if (on) m_canvas->setMode(ImageCanvas::View);
    });

    // 旋转按钮
    connect(m_btnRotateL, &QPushButton::clicked, this, [this]{
        m_canvas->rotate(m_canvas->rotation() - 90);
    });
    connect(m_btnRotateR, &QPushButton::clicked, this, [this]{
        m_canvas->rotate(m_canvas->rotation() + 90);
    });

    // Ctrl+Z 撤销快捷键
    auto* undoShortcut = new QShortcut(QKeySequence("Ctrl+Z"), this);
    connect(undoShortcut, &QShortcut::activated, this, &ManualLabelWidget::onUndo);
}

// ─────────────────────────── bindViewModel ─────────────────────
void ManualLabelWidget::bindViewModel()
{
    connect(m_vm, &ManualLabelViewModel::imageListChanged, this, [this]{
        m_updating = true;
        m_imageList->clear();
        for (const auto& row : m_vm->imageList()) {
            QString name = QFileInfo(row["file_path"].toString()).fileName();
            m_imageList->addItem(name);
        }
        m_updating = false;
        updateNavButtons();
    });

    connect(m_vm, &ManualLabelViewModel::currentImageChanged,
            this, &ManualLabelWidget::onCurrentImageChanged);

    connect(m_vm, &ManualLabelViewModel::boxesChanged,
            this, &ManualLabelWidget::refreshBoxTable);

    connect(m_vm, &ManualLabelViewModel::labelsChanged, this, [this]{
        m_labelList->clear();
        for (const QString& lb : m_vm->labels())
            m_labelList->addItem(lb);
        // 同步画布标签
        m_canvas->setBoxes(m_vm->currentBoxes(), m_vm->labels());
    });

    connect(m_vm, &ManualLabelViewModel::saveSuccess, this, [this]{
        m_infoLbl->setText("✅ 标注已保存");
    });

    connect(m_vm, &ManualLabelViewModel::errorOccurred, this, [this](const QString& msg){
        QMessageBox::critical(this, "标注错误", msg);
    });

    // 初始化标签列表
    m_labelList->clear();
    for (const QString& lb : m_vm->labels())
        m_labelList->addItem(lb);
    if (m_labelList->count() > 0) m_labelList->setCurrentRow(0);
}

// ─────────────────────────── Slots ─────────────────────────────
void ManualLabelWidget::onLoadDirectory()
{
    QString dir = QFileDialog::getExistingDirectory(this, "选择图片目录", "F:/");
    if (dir.isEmpty()) return;
    m_vm->loadDirectory(dir);
}

void ManualLabelWidget::onImageSelected(int row)
{
    if (m_updating || row < 0) return;
    m_vm->gotoImage(row);
}

void ManualLabelWidget::onCurrentImageChanged(const QString& path, int /*imageId*/)
{
    clearUndo();
    m_canvas->setImage(path);
    m_canvas->setBoxes(m_vm->currentBoxes(), m_vm->labels());
    refreshBoxTable();

    // 同步列表高亮
    m_updating = true;
    m_imageList->setCurrentRow(m_vm->currentIndex());
    m_updating = false;

    updateNavButtons();
    m_navLbl->setText(QString("%1 / %2")
        .arg(m_vm->currentIndex() + 1)
        .arg(m_vm->totalImages()));
    m_infoLbl->setText(QFileInfo(path).fileName());
}

void ManualLabelWidget::onBoxAdded(const DetectionBox& box)
{
    pushUndo();
    // 用当前选中标签覆盖 label（画布绘制时 label 可能为空）
    DetectionBox b = box;
    b.label = m_vm->currentLabel().isEmpty() ? "defect" : m_vm->currentLabel();
    b.confidence = 1.0f;
    m_vm->addBox(b);

    // 同步回画布（修正 label）
    m_canvas->setBoxes(m_vm->currentBoxes(), m_vm->labels());
    refreshBoxTable();
}

void ManualLabelWidget::onBoxSelected(int index)
{
    if (index >= 0 && index < m_boxTable->rowCount())
        m_boxTable->selectRow(index);
}

void ManualLabelWidget::onBoxDeleted(int index)
{
    pushUndo();
    m_vm->removeBox(index);
    m_canvas->setBoxes(m_vm->currentBoxes(), m_vm->labels());
    refreshBoxTable();
}

void ManualLabelWidget::onBoxMoved(int index, const DetectionBox& box)
{
    pushUndo();
    m_vm->updateBox(index, box);
    refreshBoxTable();
}

void ManualLabelWidget::onSave()
{
    m_vm->saveCurrentAnnotations();
}

void ManualLabelWidget::onPrev()
{
    m_vm->prevImage();
}

void ManualLabelWidget::onNext()
{
    m_vm->nextImage();
}

void ManualLabelWidget::onAddLabel()
{
    QString lbl = m_labelEdit->text().trimmed();
    if (lbl.isEmpty()) {
        bool ok;
        lbl = QInputDialog::getText(this, "添加标签", "标签名称:", QLineEdit::Normal, "", &ok);
        if (!ok || lbl.trimmed().isEmpty()) return;
    }
    m_vm->addLabel(lbl.trimmed());
    m_labelEdit->clear();
}

void ManualLabelWidget::onRemoveLabel()
{
    auto* cur = m_labelList->currentItem();
    if (!cur) return;
    if (QMessageBox::question(this, "确认", "删除标签：" + cur->text() + "？")
        != QMessageBox::Yes) return;
    m_vm->removeLabel(cur->text());
}

void ManualLabelWidget::onLabelSelected(int row)
{
    QStringList lbls = m_vm->labels();
    if (row < 0 || row >= lbls.size()) return;
    m_vm->setCurrentLabel(lbls[row]);
}

void ManualLabelWidget::onExportYolo()
{
    if (m_vm->totalImages() == 0) {
        QMessageBox::information(this, "提示", "请先加载图片目录");
        return;
    }
    QString outDir = QFileDialog::getExistingDirectory(this, "选择 YOLO 导出目录", "F:/");
    if (outDir.isEmpty()) return;
    m_vm->exportYoloFormat(outDir);
    QMessageBox::information(this, "导出完成", "YOLO 标注文件已导出到：\n" + outDir);
}

void ManualLabelWidget::refreshBoxTable()
{
    const auto& boxes = m_vm->currentBoxes();
    m_boxTable->setRowCount(0);   // 先清空（避免旧按钮残留）
    m_boxTable->setRowCount(boxes.size());
    for (int i = 0; i < boxes.size(); ++i) {
        const auto& b = boxes[i];
        auto setCell = [&](int col, const QString& val){
            auto* item = new QTableWidgetItem(val);
            item->setTextAlignment(Qt::AlignCenter);
            m_boxTable->setItem(i, col, item);
        };
        setCell(0, QString::number(i + 1));
        setCell(1, b.label);
        setCell(2, QString::number(b.x, 'f', 3));
        setCell(3, QString::number(b.y, 'f', 3));
        setCell(4, QString::number(b.w, 'f', 3));
        setCell(5, QString::number(b.h, 'f', 3));

        // 删除按钮
        auto* delBtn = new QPushButton("删除", m_boxTable);
        delBtn->setStyleSheet("color:red; font-size:11px; padding:2px 4px;");
        int row = i;   // 捕获当前行
        connect(delBtn, &QPushButton::clicked, this, [this, row]{
            onDeleteBox(row);
        });
        m_boxTable->setCellWidget(i, 6, delBtn);
    }
}

// 右键菜单
void ManualLabelWidget::onBoxTableContextMenu(const QPoint& pos)
{
    int row = m_boxTable->rowAt(pos.y());
    if (row < 0) return;

    QMenu menu(this);
    QAction* actEdit   = menu.addAction("✏️ 修改标签");
    QAction* actDelete = menu.addAction("🗑 删除此框");
    actDelete->setShortcut(Qt::Key_Delete);

    QAction* chosen = menu.exec(m_boxTable->viewport()->mapToGlobal(pos));
    if (chosen == actEdit)   onEditBoxLabel(row);
    if (chosen == actDelete) onDeleteBox(row);
}

// 双击标签列修改标签
void ManualLabelWidget::onEditBoxLabel(int row)
{
    const QStringList lbls = m_vm->labels();
    if (lbls.isEmpty()) {
        QMessageBox::information(this, "提示", "请先在「标签管理」中添加标签");
        return;
    }
    bool ok;
    QString cur = m_vm->currentBoxes().value(row).label;
    QString chosen = QInputDialog::getItem(
        this, "修改标签",
        QString("第 %1 个框的标签：").arg(row + 1),
        lbls, qMax(0, lbls.indexOf(cur)),
        false, &ok
    );
    if (!ok || chosen == cur) return;

    pushUndo();
    DetectionBox b = m_vm->currentBoxes().value(row);
    b.label = chosen;
    m_vm->updateBox(row, b);
    m_canvas->setBoxes(m_vm->currentBoxes(), m_vm->labels());
    refreshBoxTable();
    m_boxTable->selectRow(row);
}

// 删除指定行框
void ManualLabelWidget::onDeleteBox(int row)
{
    if (row < 0 || row >= m_vm->currentBoxes().size()) return;
    pushUndo();
    m_vm->removeBox(row);
    m_canvas->setBoxes(m_vm->currentBoxes(), m_vm->labels());
    refreshBoxTable();
}

void ManualLabelWidget::updateNavButtons()
{
    m_btnPrev->setEnabled(m_vm->currentIndex() > 0);
    m_btnNext->setEnabled(m_vm->currentIndex() < m_vm->totalImages() - 1);
    m_navLbl->setText(m_vm->totalImages() == 0 ? "0 / 0"
        : QString("%1 / %2")
          .arg(m_vm->currentIndex() + 1)
          .arg(m_vm->totalImages()));
}

// ─────────────────────────── 撤销 ──────────────────────────────
void ManualLabelWidget::pushUndo()
{
    m_undoStack.push(m_vm->currentBoxes());
    // 限制栈深度，避免内存占用过大
    if (m_undoStack.size() > 50)
        m_undoStack.removeFirst();
}

void ManualLabelWidget::clearUndo()
{
    m_undoStack.clear();
}

void ManualLabelWidget::onUndo()
{
    if (m_undoStack.isEmpty()) return;
    QList<DetectionBox> prev = m_undoStack.pop();
    m_vm->clearBoxes();
    for (const DetectionBox& b : prev)
        m_vm->addBox(b);
    m_canvas->setBoxes(m_vm->currentBoxes(), m_vm->labels());
    refreshBoxTable();
}
