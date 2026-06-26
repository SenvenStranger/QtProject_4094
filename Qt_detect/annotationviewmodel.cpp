#include "annotationviewmodel.h"

AnnotationViewModel::AnnotationViewModel(AnnotationModel *model, QObject *parent)
    : QObject(parent), model(model) {}

// 绘制矩形框时的处理
void AnnotationViewModel::onDrawRect(const QRectF &rect) {
    model->addAnnotation(rect);  // 更新 Model 中的标注框
}

// 上传图像时的处理
void AnnotationViewModel::onUploadImage(const QString &filePath) {
    model->loadImage(filePath);  // 更新 Model 中的图像
}