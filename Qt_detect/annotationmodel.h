#ifndef ANNOTATIONMODEL_H
#define ANNOTATIONMODEL_H

#include <QObject>
#include <QPixmap>
#include <QRectF>
#include <QList>

class AnnotationModel : public QObject {
    Q_OBJECT
public:
    AnnotationModel(QObject *parent = nullptr) : QObject(parent) {}

    void loadImage(const QString &filePath) {
        image = QPixmap(filePath);
        emit imageLoaded();
    }

    void addAnnotation(const QRectF &rect) {
        annotations.append(rect);
        emit annotationsUpdated();
    }

    QList<QRectF> getAnnotations() const { return annotations; }

    QPixmap getImage() const { return image; }

signals:
    void imageLoaded();
    void annotationsUpdated();

private:
    QPixmap image;
    QList<QRectF> annotations;
};

#endif // ANNOTATIONMODEL_H