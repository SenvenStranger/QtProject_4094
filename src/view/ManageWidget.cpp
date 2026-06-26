#include "ManageWidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QMessageBox>

ManageWidget::ManageWidget(QWidget* parent) : QWidget(parent)
{
    m_vm = new ManageViewModel(this);
    setupUi();
    bindViewModel();
}

void ManageWidget::setupUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12,12,12,12);
    root->setSpacing(8);

    // 顶部标题
    auto* titleLbl = new QLabel("📂  数据集管理", this);
    titleLbl->setObjectName("sectionTitle");

    // 工具栏
    auto* toolbar = new QHBoxLayout;
    toolbar->addWidget(new QLabel("数据集:"));
    m_dsCb = new QComboBox(this);
    m_dsCb->setMinimumWidth(120);
    m_btnImport  = new QPushButton("导入图片", this);
    m_btnImport->setObjectName("primaryBtn");
    m_btnDelete  = new QPushButton("删除选中", this);
    m_btnDelete->setObjectName("dangerBtn");
    m_btnRefresh = new QPushButton("刷新", this);
    toolbar->addWidget(m_dsCb);
    toolbar->addWidget(m_btnImport);
    toolbar->addWidget(m_btnDelete);
    toolbar->addWidget(m_btnRefresh);
    toolbar->addStretch();

    // 统计信息
    m_statsLbl = new QLabel("总计: 0 张 | 已标注: 0 张", this);
    m_statsLbl->setObjectName("infoLabel");

    // 表格
    m_table = new QTableWidget(this);
    m_table->setColumnCount(4);
    m_table->setHorizontalHeaderLabels({"ID", "文件名", "数据集", "导入时间"});
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);

    root->addWidget(titleLbl);
    root->addLayout(toolbar);
    root->addWidget(m_statsLbl);
    root->addWidget(m_table, 1);
}

void ManageWidget::bindViewModel()
{
    connect(m_vm, &ManageViewModel::dataChanged, this, &ManageWidget::onDataChanged);

    connect(m_dsCb, &QComboBox::currentTextChanged, this, [this](const QString& ds){
        m_vm->switchDatasetCmd()->execute(ds);
    });
    connect(m_btnImport, &QPushButton::clicked, this, [this]{
        auto files = QFileDialog::getOpenFileNames(this, "选择图片",
            "", "图片 (*.jpg *.jpeg *.png *.bmp *.tif)");
        if (!files.isEmpty()) m_vm->importCmd()->execute(files);
    });
    connect(m_btnDelete, &QPushButton::clicked, this, [this]{
        auto sel = m_table->selectedItems();
        if (sel.isEmpty()) return;
        int row = m_table->currentRow();
        int id = m_table->item(row, 0)->text().toInt();
        if (QMessageBox::question(this, "确认", "确认删除该图片及其标注？") == QMessageBox::Yes)
            m_vm->deleteImageCmd()->execute(id);
    });
    connect(m_btnRefresh, &QPushButton::clicked, this, [this]{
        m_vm->refreshCmd()->execute();
    });
}

void ManageWidget::refresh() { m_vm->refreshCmd()->execute(); }

void ManageWidget::onDataChanged()
{
    // 更新数据集下拉
    m_dsCb->blockSignals(true);
    m_dsCb->clear();
    m_dsCb->addItem("全部");
    m_dsCb->addItems(m_vm->datasets());
    m_dsCb->blockSignals(false);

    // 更新统计
    m_statsLbl->setText(QString("总计: %1 张  |  已标注: %2 张  |  未标注: %3 张")
        .arg(m_vm->totalImages())
        .arg(m_vm->labeledCount())
        .arg(m_vm->totalImages() - m_vm->labeledCount()));

    // 更新表格
    const auto& imgs = m_vm->images();
    m_table->setRowCount(imgs.size());
    for (int i = 0; i < imgs.size(); ++i) {
        const auto& img = imgs[i];
        m_table->setItem(i, 0, new QTableWidgetItem(QString::number(img.id)));
        m_table->setItem(i, 1, new QTableWidgetItem(QFileInfo(img.filePath).fileName()));
        m_table->setItem(i, 2, new QTableWidgetItem(img.datasetName));
        m_table->setItem(i, 3, new QTableWidgetItem(img.createdAt));
    }
}
