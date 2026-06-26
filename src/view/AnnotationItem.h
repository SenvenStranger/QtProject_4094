// AnnotationItem.h - 标注框 QGraphicsItem（扩展用）
#pragma once
#include <QGraphicsRectItem>
#include <QString>

class AnnotationItem : public QGraphicsRectItem
{
public:
    explicit AnnotationItem(const QRectF& rect, const QString& label,
                             float confidence, QGraphicsItem* parent = nullptr);
    QString label()      const { return m_label; }
    float   confidence() const { return m_confidence; }

protected:
    void paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) override;

private:
    QString m_label;
    float   m_confidence;
};
