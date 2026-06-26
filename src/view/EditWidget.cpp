#include "EditWidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QInputDialog>
#include <QFileInfo>

EditWidget::EditWidget(QWidget* parent) : QWidget(parent)
{
    m_vm = new EditViewModel(this);
    setupUi();
    bindViewModel();
}

void EditWidget::setupUi()
{
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(8,8,8,8);
    root->setSpacing(6);

    // 左：图片列表
    auto* leftBox = new QGroupBox("图片", this);
    auto* leftLay = new QVBoxLayout(leftBox);
    m_imgList = new QListWidget(this);
    m_imgList->setIconSize(QSize(48,48));
    auto* btnLoad = new QPushButton("加载图片", this);
    leftLay->addWidget(btnLoad);
    leftLay->addWidget(m_imgList, 1);
    leftBox->setFixedWidth(190);
    connect(btnLoad, &QPushButton::clicked, this, [this]{
        m_vm->loadImagesCmd()->execute();
    });

    // 中：画布
    m_canvas = new ImageCanvas(this);
    m_canvas->setMode(ImageCanvas::View);

    // 右：标注控制
    auto* rightBox = new QGroupBox("标注控制", this);
    auto* rightLay = new QVBoxLayout(rightBox);
    rightBox->setFixedWidth(200);

    // 模式切换
    auto* modeLay = new QHBoxLayout;
    m_btnView = new QPushButton("查看", this);
    m_btnDraw = new QPushButton("绘制", this);
    m_btnView->setCheckable(true); m_btnView->setChecked(true);
    m_btnDraw->setCheckable(true);
    modeLay->addWidget(m_btnView);
    modeLay->addWidget(m_btnDraw);

    // 标签
    m_labelCb = new QComboBox(this);
    m_labelCb->addItems(m_vm->labels());
    m_btnAddLbl = new QPushButton("添加标签", this);

    // 标注列表
    auto* boxGroup = new QGroupBox("标注框", this);
    auto* boxLay = new QVBoxLayout(boxGroup);
    m_boxList = new QListWidget(this);
    boxLay->addWidget(m_boxList);

    // 操作按钮
    auto* actLay = new QHBoxLayout;
    m_btnUndo = new QPushButton("↩ 撤销", this);
    m_btnRedo = new QPushButton("↪ 重做", this);
    actLay->addWidget(m_btnUndo);
    actLay->addWidget(m_btnRedo);

    m_btnSave = new QPushButton("💾 保存", this);
    m_btnSave->setObjectName("primaryBtn");

    m_infoLbl = new QLabel("点击图片选择，绘制模式拖动新增框", this);
    m_infoLbl->setObjectName("infoLabel");
    m_infoLbl->setWordWrap(true);

    rightLay->addLayout(modeLay);
    rightLay->addWidget(new QLabel("当前标签:"));
    rightLay->addWidget(m_labelCb);
    rightLay->addWidget(m_btnAddLbl);
    rightLay->addWidget(boxGroup, 1);
    rightLay->addLayout(actLay);
    rightLay->addWidget(m_btnSave);
    rightLay->addWidget(m_infoLbl);

    root->addWidget(leftBox);
    root->addWidget(m_canvas, 1);
    root->addWidget(rightBox);
}

void EditWidget::bindViewModel()
{
    connect(m_vm, &EditViewModel::imagesChanged,      this, &EditWidget::onImagesChanged);
    connect(m_vm, &EditViewModel::currentImageChanged,this, &EditWidget::onCurrentImageChanged);
    connect(m_vm, &EditViewModel::boxesChanged,       this, &EditWidget::onBoxesChanged);

    connect(m_imgList, &QListWidget::currentRowChanged, this, [this](int row){
        m_vm->selectImageCmd()->execute(row);
    });

    connect(m_btnView, &QPushButton::clicked, this, [this]{
        m_canvas->setMode(ImageCanvas::View);
        m_btnView->setChecked(true); m_btnDraw->setChecked(false);
    });
    connect(m_btnDraw, &QPushButton::clicked, this, [this]{
        m_canvas->setMode(ImageCanvas::Draw);
        m_btnDraw->setChecked(true); m_btnView->setChecked(false);
    });

    connect(m_labelCb, &QComboBox::currentTextChanged, this, [this](const QString& lbl){
        m_vm->setCurrentLabel(lbl);
    });

    connect(m_btnAddLbl, &QPushButton::clicked, this, [this]{
        bool ok;
        QString lbl = QInputDialog::getText(this, "添加标签", "标签名:", QLineEdit::Normal, "", &ok);
        if (ok && !lbl.isEmpty()) {
            m_vm->addLabel(lbl);
            m_labelCb->addItem(lbl);
            m_labelCb->setCurrentText(lbl);
        }
    });

    connect(m_btnSave, &QPushButton::clicked, this, [this]{ m_vm->saveCmd()->execute(); });
    connect(m_btnUndo, &QPushButton::clicked, this, [this]{ m_vm->undoCmd()->execute(); });
    connect(m_btnRedo, &QPushButton::clicked, this, [this]{ m_vm->redoCmd()->execute(); });

    connect(m_canvas, &ImageCanvas::boxAdded,   this, &EditWidget::onBoxAdded);
    connect(m_canvas, &ImageCanvas::boxSelected,this, &EditWidget::onBoxSelected);
    connect(m_canvas, &ImageCanvas::boxDeleted, this, &EditWidget::onBoxDeleted);
    connect(m_boxList, &QListWidget::currentRowChanged, this, [this](int row){
        // 选中同步到画布（暂未实现高亮回传，可扩展）
        Q_UNUSED(row)
    });
}

void EditWidget::onImagesChanged()
{
    m_imgList->clear();
    for (const auto& img : m_vm->images()) {
        QFileInfo fi(img.filePath);
        auto* item = new QListWidgetItem(fi.fileName(), m_imgList);
        QPixmap px(img.filePath);
        if (!px.isNull())
            item->setIcon(QIcon(px.scaled(48,48, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    }
}

void EditWidget::onCurrentImageChanged(int index)
{
    if (index < 0 || index >= m_vm->images().size()) return;
    m_canvas->setImage(m_vm->images().at(index).filePath);
    onBoxesChanged();
}

void EditWidget::onBoxesChanged()
{
    m_canvas->setBoxes(m_vm->boxes(), m_vm->labels());
    refreshBoxList();
}

void EditWidget::refreshBoxList()
{
    m_boxList->clear();
    for (const auto& b : m_vm->boxes()) {
        m_boxList->addItem(QString("%1  (%.2f)").arg(b.label).arg(b.confidence));
    }
}

void EditWidget::onBoxAdded(const DetectionBox& box)
{
    DetectionBox b = box;
    b.label = m_vm->currentLabel();
    m_vm->addBox(b);
}

void EditWidget::onBoxSelected(int index) { m_boxList->setCurrentRow(index); }

void EditWidget::onBoxDeleted(int index) { m_vm->deleteBoxCmd()->execute(index); }
