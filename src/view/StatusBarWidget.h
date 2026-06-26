#pragma once
#include <QWidget>
#include <QLabel>
#include <QPushButton>

class StatusBarWidget : public QWidget
{
    Q_OBJECT
public:
    explicit StatusBarWidget(QWidget* parent = nullptr);
    void setMessage(const QString& msg);

private:
    QLabel* m_msgLbl = nullptr;
    QLabel* m_timeLbl = nullptr;
};
