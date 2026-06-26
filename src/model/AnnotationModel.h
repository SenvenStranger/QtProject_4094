#pragma once
#include <QObject>
#include <QString>
#include <QList>
#include <QRectF>
#include <QJsonArray>

/**
 * @brief InferenceResult - 单次推理结果的完整数据结构
 */
struct DetectionBox {
    QString label;
    float   confidence = 0.f;
    float   x = 0, y = 0, w = 0, h = 0;  // 归一化
};

struct InferenceResult {
    int              imageId = -1;
    QString          imagePath;      // 推理图片路径
    QString          mode;           // "online" | "offline"
    QString          modelPath;
    double           inferTimeMs = 0;
    QList<DetectionBox> boxes;
    QString          rawJson;

    static InferenceResult fromJson(const QString& json);
    QString toJson() const;
};

class AnnotationModel : public QObject
{
    Q_OBJECT
public:
    explicit AnnotationModel(QObject* parent = nullptr);

    // 当前图片的标注（编辑中）
    const QList<DetectionBox>& currentBoxes() const { return m_boxes; }

    void setBoxes(const QList<DetectionBox>& boxes);
    void addBox(const DetectionBox& box);
    void updateBox(int index, const DetectionBox& box);
    void removeBox(int index);
    void clear();

    // 标签管理
    QStringList labels() const { return m_labels; }
    void setLabels(const QStringList& labels);
    void addLabel(const QString& label);

    bool isDirty() const { return m_dirty; }
    void setClean() { m_dirty = false; }

signals:
    void boxesChanged();
    void labelsChanged();

private:
    QList<DetectionBox> m_boxes;
    QStringList         m_labels;
    bool                m_dirty = false;
};
