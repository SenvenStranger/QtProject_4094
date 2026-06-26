#ifndef ANNOTATIONVIEWMODEL_H
#define ANNOTATIONVIEWMODEL_H

#include <QObject>
#include "annotationmodel.h"

class AnnotationViewModel : public QObject {
    Q_OBJECT
public:
    AnnotationViewModel(AnnotationModel *model, QObject *parent = nullptr)
        : QObject(parent), model(model) {}

    void onDrawRect(const QRectF &rect) {
        model->addAnnotation(rect);
    }

    void onUploadImage(const QString &filePath) {
        model->loadImage(filePath);
    }
    void setModel(AnnotationModel *m) { model = m; }
    void setViewModel(AnnotationViewModel *vm) { viewModel = vm; }
    void updateAnnotations(const QList<QRectF> &annotations) {
        // 清空当前场景中的所有矩形
        for (auto item : scene()->items()) {
            delete item;
        }

        // 重新绘制标注框
        for (const QRectF &rect : annotations) {
            QPen pen(Qt::red, 2);
            scene()->addRect(rect, pen);
        }
    }
private:
    AnnotationModel *model;
};

#endif // ANNOTATIONVIEWMODEL_H