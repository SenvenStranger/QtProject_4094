#ifndef IMAGEVIEWER_H
#define IMAGEVIEWER_H

#include <QGraphicsView>
#include <QGraphicsScene>
#include <QGraphicsPixmapItem>
#include <QGraphicsRectItem>
#include <QMouseEvent>
#include <QVector>
#include "annotations.h"

class ImageViewer : public QGraphicsView
{
    Q_OBJECT

public:
    explicit ImageViewer(QWidget *parent = nullptr);
    void loadImage(const QString &imagePath);  // 加载图像
    void loadAnnotations(const QVector<BoundingBox> &annotations);  // 加载标注数据

protected:
    void mousePressEvent(QMouseEvent *event) override;  // 处理鼠标点击事件
    void mouseMoveEvent(QMouseEvent *event) override;   // 处理鼠标移动事件
    void mouseReleaseEvent(QMouseEvent *event) override;  // 处理鼠标释放事件

private:
    bool isDrawing;  // 是否正在绘制
    QPointF startPos, endPos;  // 标注框的起始和结束位置
    QGraphicsRectItem *rectItem;  // 当前绘制的矩形框
    QGraphicsScene *scene;  // 用于显示图像和标注框的场景
    QVector<BoundingBox> annotations;  // 保存标注数据
};

#endif // IMAGEVIEWER_H