#include "AnnotationItem.h"
#include <QPainter>
#include <QFont>
#include <QFontMetrics>

AnnotationItem::AnnotationItem(const QRectF& rect, const QString& label,
                                float confidence, QGraphicsItem* parent)
    : QGraphicsRectItem(rect, parent), m_label(label), m_confidence(confidence)
{
    setFlag(QGraphicsItem::ItemIsSelectable);
    setFlag(QGraphicsItem::ItemIsMovable);
}

void AnnotationItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*)
{
    QColor c(99, 200, 99, 180);
    painter->setPen(QPen(c, 1.5));
    painter->setBrush(QColor(99, 200, 99, 40));
    painter->drawRect(boundingRect());

    QFont f; f.setPixelSize(11);
    painter->setFont(f);
    QFontMetrics fm(f);
    QString txt = QString("%1 %.2f").arg(m_label).arg(m_confidence);
    QRectF lbl(boundingRect().x(), boundingRect().y() - 16,
               fm.horizontalAdvance(txt) + 6, 16);
    painter->fillRect(lbl, c);
    painter->setPen(Qt::white);
    painter->drawText(lbl, Qt::AlignCenter, txt);
}
