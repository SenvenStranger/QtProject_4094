#include "mainwindow.h"
#include "annotationmodel.h"
#include "annotationviewmodel.h"
#include <QApplication>
#include <QMouseEvent>
#include <QFileDialog>
#include <QToolBar>
#include <QPushButton>
#include <QVBoxLayout>
#include <QDebug>

// =========================================================
// --- AnnotationView 实现 (处理鼠标交互) ---
// =========================================================

AnnotationView::AnnotationView(QWidget *parent)
    : QGraphicsView(parent), currentDrawingRect(nullptr), model(nullptr), viewModel(nullptr) {
    setMouseTracking(true);
    setDragMode(QGraphicsView::NoDrag);
}

void AnnotationView::setScene(QGraphicsScene *scene) {
    QGraphicsView::setScene(scene);
}

void AnnotationView::setModel(AnnotationModel *m) {
    model = m;
}

void AnnotationView::setViewModel(AnnotationViewModel *vm) {
    viewModel = vm;
}

void AnnotationView::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        startScenePos = mapToScene(event->pos());
        QPen pen(Qt::red, 2);
        currentDrawingRect = scene()->addRect(QRectF(startScenePos, startScenePos), pen);
    }
}

void AnnotationView::mouseMoveEvent(QMouseEvent *event) {
    if (currentDrawingRect) {
        QPointF currentScenePos = mapToScene(event->pos());
        QRectF rect(startScenePos, currentScenePos);
        currentDrawingRect->setRect(rect.normalized());
    }
}

void AnnotationView::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton && currentDrawingRect) {
        QRectF finalRect = currentDrawingRect->rect();
        qDebug() << "标注完成 -> x:" << finalRect.x()
                 << " y:" << finalRect.y()
                 << " w:" << finalRect.width()
                 << " h:" << finalRect.height();

        if (viewModel) {
            viewModel->onDrawRect(finalRect);  // 更新 ViewModel
        }

        currentDrawingRect = nullptr;
    }
}

void AnnotationView::updateAnnotations(const QList<QRectF> &annotations) {
    for (auto item : scene()->items()) {
        delete item;
    }

    for (const QRectF &rect : annotations) {
        QPen pen(Qt::red, 2);
        scene()->addRect(rect, pen);
    }
}

// =========================================================
// --- MainWindow 实现 (处理UI和文件) ---
// =========================================================

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), imageItem(nullptr) {
    setupUi();

    model = new AnnotationModel(this);
    viewModel = new AnnotationViewModel(model, this);

    connect(model, &AnnotationModel::imageLoaded, this, &MainWindow::on_imageLoaded);
    connect(model, &AnnotationModel::annotationsUpdated, this, &MainWindow::on_annotationUpdated);
}

MainWindow::~MainWindow() {}

void MainWindow::setupUi() {
    this->setWindowTitle("人工图像标注工具");
    this->resize(1000, 800);

    QWidget *centralWidget = new QWidget(this);
    setCentralWidget(centralWidget);
    QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);

    QToolBar *toolBar = new QToolBar(this);
    addToolBar(Qt::TopToolBarArea, toolBar);

    QPushButton *uploadBtn = new QPushButton("上传图像", this);
    toolBar->addWidget(uploadBtn);
    connect(uploadBtn, &QPushButton::clicked, this, &MainWindow::on_uploadButton_clicked);

    graphicsScene = new QGraphicsScene(this);
    annotationView = new AnnotationView(this);
    annotationView->setScene(graphicsScene);

    annotationView->setModel(model);  // 设置 Model
    annotationView->setViewModel(viewModel);  // 设置 ViewModel

    mainLayout->addWidget(annotationView);
}

void MainWindow::on_uploadButton_clicked() {
    QString filePath = QFileDialog::getOpenFileName(this, "选择标注图像", "", "Images (*.png *.jpg *.jpeg)");

    if (!filePath.isEmpty()) {
        qDebug() << "加载图像:" << filePath;

        QPixmap pixmap(filePath);
        if (pixmap.isNull()) {
            qDebug() << "图像加载失败！";
            return;
        }

        graphicsScene->clear();

        imageItem = graphicsScene->addPixmap(pixmap);
        graphicsScene->setSceneRect(pixmap.rect());

        annotationView->fitInView(graphicsScene->sceneRect(), Qt::KeepAspectRatio);
    }
}

void MainWindow::on_imageLoaded() {
    qDebug() << "图像加载完成！";
}

void MainWindow::on_annotationUpdated() {
    annotationView->updateAnnotations(model->getAnnotations());
}