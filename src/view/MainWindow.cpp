#include "MainWindow.h"
#include "AutoLabelWidget.h"
#include "TrainWidget.h"
#include "InferenceWidget.h"
#include "QuantizeWidget.h"
#include "ManualLabelWidget.h"
#include "InferenceHistoryWidget.h"
#include "TrainResultWidget.h"
#include "StatusBarWidget.h"
#include "Settings.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFileDialog>
#include <QMessageBox>
#include <QFile>
#include <QSplitter>
#include <QAction>
#include <QMenuBar>

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
{
    m_vm = new MainViewModel(this);
    setupUi();
    bindViewModel();
    applyStyle();
    setWindowTitle("AutoLabelSystem - 电子设备图像自动标注系统");
    setMinimumSize(1280, 800);
    resize(1440, 900);
}

MainWindow::~MainWindow() {}

void MainWindow::setupUi()
{
    // 菜单栏
    auto* fileMenu = menuBar()->addMenu("文件(&F)");
    auto* actOpen  = fileMenu->addAction("打开项目目录(&O)");
    connect(actOpen, &QAction::triggered, this, &MainWindow::openProject);
    fileMenu->addSeparator();
    fileMenu->addAction("退出(&Q)", this, &QWidget::close);

    auto* helpMenu = menuBar()->addMenu("帮助(&H)");
    helpMenu->addAction("关于", this, [this]{
        QMessageBox::about(this, "关于 AutoLabelSystem",
            "<h3>AutoLabelSystem v1.0</h3>"
            "<p>基于 Qt6 + Python + YOLOv8 的电子设备图像自动标注系统</p>"
            "<p>架构：MVVM | 后端：Python FastAPI | 推理：ONNX/TensorRT</p>");
    });

    // 中心布局
    auto* central = new QWidget(this);
    setCentralWidget(central);
    auto* hbox = new QHBoxLayout(central);
    hbox->setContentsMargins(0, 0, 0, 0);
    hbox->setSpacing(0);

    // 导航栏
    m_navBar = new QListWidget(this);
    m_navBar->setObjectName("navBar");
    m_navBar->setFixedWidth(150);
    setupNav();

    // 堆叠页面
    m_stack = new QStackedWidget(this);
    m_autoLabelPage = new AutoLabelWidget(this);
    m_manualLabelPage = new ManualLabelWidget(this);
    m_trainPage     = new TrainWidget(this);
    m_quantizePage  = new QuantizeWidget(this);
    m_inferPage     = new InferenceWidget(this);
    m_historyPage   = new InferenceHistoryWidget(this);
    m_resultPage    = new TrainResultWidget(this);
    m_stack->addWidget(m_autoLabelPage);    // index 0 - 自动打标
    m_stack->addWidget(m_manualLabelPage);  // index 1 - 手工标注
    m_stack->addWidget(m_trainPage);        // index 2 - 训练模型
    m_stack->addWidget(m_quantizePage);     // index 3 - 量化模型
    m_stack->addWidget(m_inferPage);        // index 4 - 推理结果
    m_stack->addWidget(m_historyPage);      // index 5 - 推理历史
    m_stack->addWidget(m_resultPage);       // index 6 - 训练结果

    hbox->addWidget(m_navBar);
    hbox->addWidget(m_stack, 1);

    // 状态栏
    m_statusW = new StatusBarWidget(this);
    statusBar()->addPermanentWidget(m_statusW, 1);
}

void MainWindow::setupNav()
{
    struct NavItem { QString icon; QString text; };
    QList<NavItem> items = {
        {"🏷️", "自动打标"},
        {"🖊️", "手工标注"},
        {"🧠", "训练模型"},
        {"⚡", "量化模型"},
        {"🔍", "推理结果"},
        {"📊", "推理历史"},
        {"📋", "训练结果"},
    };
    for (const auto& item : items) {
        auto* li = new QListWidgetItem(item.icon + "  " + item.text, m_navBar);
        li->setSizeHint(QSize(150, 48));
    }
    m_navBar->setCurrentRow(0);
    connect(m_navBar, &QListWidget::currentRowChanged, this, &MainWindow::onNavChanged);
}

void MainWindow::bindViewModel()
{
    connect(m_vm, &MainViewModel::pageChanged,      this, &MainWindow::onPageChanged);
    connect(m_vm, &MainViewModel::projectInitialized, this, &MainWindow::onProjectInit);
    connect(m_vm, &MainViewModel::errorOccurred,    this, &MainWindow::onError);
    connect(m_vm, &MainViewModel::statusMessage,    this, &MainWindow::onStatusMessage);
}

void MainWindow::applyStyle()
{
    QFile f(":/qss/dark.qss");
    if (f.open(QIODevice::ReadOnly)) {
        setStyleSheet(f.readAll());
        f.close();
    }
}

void MainWindow::onNavChanged(int row)
{
    m_stack->setCurrentIndex(row);
    m_vm->switchPageCmd()->execute(row);
}

void MainWindow::onPageChanged(int page)
{
    if (m_navBar->currentRow() != page)
        m_navBar->setCurrentRow(page);
    m_stack->setCurrentIndex(page);
}

void MainWindow::onProjectInit()
{
    setWindowTitle(QString("AutoLabelSystem - %1").arg(m_vm->workDir()));
}

void MainWindow::onError(const QString& msg)
{
    QMessageBox::critical(this, "错误", msg);
}

void MainWindow::onStatusMessage(const QString& msg)
{
    statusBar()->showMessage(msg, 4000);
    m_statusW->setMessage(msg);
}

void MainWindow::openProject()
{
    QString dir = QFileDialog::getExistingDirectory(this, "选择项目目录",
                    Settings::instance()->value("workDir", "F:/").toString());
    if (!dir.isEmpty())
        m_vm->initProjectCmd()->execute(dir);
}
