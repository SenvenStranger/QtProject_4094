#include "ImageDataModel.h"
#include "DatabaseManager.h"
#include <QFileInfo>
#include <QDir>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QTextStream>
#include <QFile>
#include <QDebug>

ImageDataModel::ImageDataModel(QObject* parent) : QObject(parent) {}

void ImageDataModel::loadImages(const QString& dataset)
{
    m_images.clear();
    auto rows = DatabaseManager::instance()->queryImages(dataset);
    for (const auto& row : rows) {
        ImageRecord r;
        r.id          = row["id"].toInt();
        r.filePath    = row["file_path"].toString();
        r.datasetName = row["dataset_name"].toString();
        r.createdAt   = row["created_at"].toString();
        m_images.append(r);
    }
    emit imagesChanged();
}

QList<int> ImageDataModel::importImages(const QStringList& filePaths, const QString& dataset)
{
    QList<int> ids;
    auto* db = DatabaseManager::instance();
    for (const auto& fp : filePaths) {
        if (!QFileInfo::exists(fp)) continue;
        int id = db->insertImage(fp, dataset);
        if (id > 0) ids.append(id);
    }
    loadImages(dataset);
    return ids;
}

bool ImageDataModel::removeImage(int imageId)
{
    auto* db = DatabaseManager::instance();
    db->deleteAnnotationsByImage(imageId);
    bool ok = db->deleteImage(imageId);
    if (ok) {
        m_images.removeIf([imageId](const ImageRecord& r){ return r.id == imageId; });
        emit imagesChanged();
    }
    return ok;
}

QPixmap ImageDataModel::loadPixmap(const QString& filePath) const
{
    return QPixmap(filePath);
}

QList<AnnotationRecord> ImageDataModel::loadAnnotations(int imageId) const
{
    QList<AnnotationRecord> list;
    auto rows = DatabaseManager::instance()->queryAnnotations(imageId);
    for (const auto& row : rows) {
        AnnotationRecord a;
        a.id         = row["id"].toInt();
        a.imageId    = row["image_id"].toInt();
        a.label      = row["label"].toString();
        a.x          = row["x"].toDouble();
        a.y          = row["y"].toDouble();
        a.w          = row["w"].toDouble();
        a.h          = row["h"].toDouble();
        a.confidence = row["confidence"].toDouble();
        list.append(a);
    }
    return list;
}

bool ImageDataModel::saveAnnotations(int imageId, const QList<AnnotationRecord>& annotations)
{
    auto* db = DatabaseManager::instance();
    db->deleteAnnotationsByImage(imageId);
    for (const auto& a : annotations) {
        int id = db->insertAnnotation(imageId, a.label, a.x, a.y, a.w, a.h, a.confidence);
        if (id < 0) return false;
    }
    return true;
}

bool ImageDataModel::deleteAllAnnotations()
{
    auto* db = DatabaseManager::instance();
    for (const auto& img : m_images) {
        db->deleteAnnotationsByImage(img.id);
    }
    return true;
}

bool ImageDataModel::exportYOLO(const QString& outputDir, const QStringList& labels) const
{
    QDir().mkpath(outputDir);
    for (const auto& img : m_images) {
        auto annos = loadAnnotations(img.id);
        QFileInfo fi(img.filePath);
        QString txtPath = outputDir + "/" + fi.baseName() + ".txt";
        QFile f(txtPath);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) continue;
        QTextStream ts(&f);
        for (const auto& a : annos) {
            int cls = labels.indexOf(a.label);
            if (cls < 0) cls = 0;
            double cx = a.x + a.w / 2.0;
            double cy = a.y + a.h / 2.0;
            ts << cls << " " << cx << " " << cy << " " << a.w << " " << a.h << "\n";
        }
    }
    return true;
}

bool ImageDataModel::exportCOCO(const QString& outputFile, const QStringList& labels) const
{
    QJsonObject root;
    QJsonArray categories, images, annotations;

    for (int i = 0; i < labels.size(); ++i) {
        QJsonObject cat;
        cat["id"] = i + 1;
        cat["name"] = labels[i];
        cat["supercategory"] = "object";
        categories.append(cat);
    }

    int annoId = 1;
    for (int imgIdx = 0; imgIdx < m_images.size(); ++imgIdx) {
        const auto& img = m_images[imgIdx];
        QPixmap pix(img.filePath);
        QJsonObject imgObj;
        imgObj["id"] = img.id;
        imgObj["file_name"] = QFileInfo(img.filePath).fileName();
        imgObj["width"]  = pix.width();
        imgObj["height"] = pix.height();
        images.append(imgObj);

        auto annos = loadAnnotations(img.id);
        for (const auto& a : annos) {
            int cls = labels.indexOf(a.label);
            double imgW = pix.width(), imgH = pix.height();
            double bx = a.x * imgW, by = a.y * imgH;
            double bw = a.w * imgW, bh = a.h * imgH;
            QJsonObject ao;
            ao["id"] = annoId++;
            ao["image_id"] = img.id;
            ao["category_id"] = cls + 1;
            ao["bbox"] = QJsonArray{bx, by, bw, bh};
            ao["area"] = bw * bh;
            ao["iscrowd"] = 0;
            annotations.append(ao);
        }
    }

    root["categories"] = categories;
    root["images"] = images;
    root["annotations"] = annotations;

    QFile f(outputFile);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(root).toJson());
    return true;
}
