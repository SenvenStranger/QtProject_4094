#include "annotationmodel.h"

AnnotationModel::AnnotationModel(QObject *parent) : QObject(parent) {}

// 图像加载
void AnnotationModel::loadImage(const QString &filePath) {
    image = QPixmap(filePath);
    emit imageLoaded();
}

// 添加标注框
void AnnotationModel::addAnnotation(const QRectF &rect) {
    annotations.append(rect);
    emit annotationsUpdated();
}