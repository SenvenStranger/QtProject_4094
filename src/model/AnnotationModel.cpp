#include "AnnotationModel.h"
#include "InferenceResult.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

// ---- InferenceResult ----
InferenceResult InferenceResult::fromJson(const QString& json)
{
    InferenceResult r;
    r.rawJson = json;
    QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isObject()) return r;
    auto obj = doc.object();
    r.imagePath   = obj["image_path"].toString();
    r.imageId     = obj["image_id"].toInt();
    r.mode        = obj["mode"].toString();
    r.modelPath   = obj["model_path"].toString();
    r.inferTimeMs = obj["infer_time_ms"].toDouble();
    for (const auto& bv : obj["boxes"].toArray()) {
        auto bo = bv.toObject();
        DetectionBox b;
        b.label      = bo["label"].toString();
        b.confidence = (float)bo["confidence"].toDouble();
        b.x = (float)bo["x"].toDouble();
        b.y = (float)bo["y"].toDouble();
        b.w = (float)bo["w"].toDouble();
        b.h = (float)bo["h"].toDouble();
        r.boxes.append(b);
    }
    return r;
}

QString InferenceResult::toJson() const
{
    QJsonObject obj;
    obj["image_path"]   = imagePath;
    obj["image_id"]     = imageId;
    obj["mode"]         = mode;
    obj["model_path"]   = modelPath;
    obj["infer_time_ms"]= inferTimeMs;
    QJsonArray arr;
    for (const auto& b : boxes) {
        QJsonObject bo;
        bo["label"]      = b.label;
        bo["confidence"] = b.confidence;
        bo["x"] = b.x; bo["y"] = b.y;
        bo["w"] = b.w; bo["h"] = b.h;
        arr.append(bo);
    }
    obj["boxes"] = arr;
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

// ---- AnnotationModel ----
AnnotationModel::AnnotationModel(QObject* parent) : QObject(parent) {}

void AnnotationModel::setBoxes(const QList<DetectionBox>& boxes)
{
    m_boxes = boxes;
    m_dirty = true;
    emit boxesChanged();
}

void AnnotationModel::addBox(const DetectionBox& box)
{
    m_boxes.append(box);
    m_dirty = true;
    emit boxesChanged();
}

void AnnotationModel::updateBox(int index, const DetectionBox& box)
{
    if (index < 0 || index >= m_boxes.size()) return;
    m_boxes[index] = box;
    m_dirty = true;
    emit boxesChanged();
}

void AnnotationModel::removeBox(int index)
{
    if (index < 0 || index >= m_boxes.size()) return;
    m_boxes.removeAt(index);
    m_dirty = true;
    emit boxesChanged();
}

void AnnotationModel::clear()
{
    m_boxes.clear();
    m_dirty = true;
    emit boxesChanged();
}

void AnnotationModel::setLabels(const QStringList& labels)
{
    m_labels = labels;
    emit labelsChanged();
}

void AnnotationModel::addLabel(const QString& label)
{
    if (!m_labels.contains(label)) {
        m_labels.append(label);
        emit labelsChanged();
    }
}
