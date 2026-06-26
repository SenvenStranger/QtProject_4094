#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QGraphicsRectItem>
#include <QList>
#include "annotationmodel.h"
#include "annotationviewmodel.h"

// --- 自定义视图类：专门处理鼠标绘图逻辑 ---
class AnnotationView : public QGraphicsView {
    Q_OBJECT
public:
    AnnotationView(QWidget *parent = nullptr);
    void setScene(QGraphicsScene *scene);
    void setModel(AnnotationModel *m);          // 添加 setter
    void setViewModel(AnnotationViewModel *vm); // 添加 setter

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

public slots:
    void updateAnnotations(const QList<QRectF> &annotations); // 添加 updateAnnotations

private:
    QPointF startScenePos;
    QGraphicsRectItem *currentDrawingRect;
    AnnotationModel *model;
    AnnotationViewModel *viewModel;
};

// --- 主窗口类：处理界面布局和文件上传 ---
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void on_uploadButton_clicked();
    void on_imageLoaded();  // 图像加载完成时的槽函数
    void on_annotationUpdated();  // 标注框更新时的响应

private:
    void setupUi();

    AnnotationView *annotationView;
    QGraphicsScene *graphicsScene;
    QGraphicsPixmapItem *imageItem;
    AnnotationModel *model;
    AnnotationViewModel *viewModel;
};

#endif // MAINWINDOW_H