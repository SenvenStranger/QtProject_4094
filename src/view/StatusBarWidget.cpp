#include "StatusBarWidget.h"
#include <QHBoxLayout>
#include <QDateTime>
#include <QTimer>

StatusBarWidget::StatusBarWidget(QWidget* parent) : QWidget(parent)
{
    auto* lay = new QHBoxLayout(this);
    lay->setContentsMargins(4,0,4,0);
    m_msgLbl  = new QLabel("就绪", this);
    m_timeLbl = new QLabel(this);
    lay->addWidget(m_msgLbl, 1);
    lay->addWidget(m_timeLbl);

    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this]{
        m_timeLbl->setText(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss"));
    });
    timer->start(1000);
    m_timeLbl->setText(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss"));
}

void StatusBarWidget::setMessage(const QString& msg) { m_msgLbl->setText(msg); }
