#pragma once
#include <QWidget>
#include <QTableWidget>
#include <QLabel>
#include <QPushButton>
#include <QComboBox>
#include "ManageViewModel.h"

class ManageWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ManageWidget(QWidget* parent = nullptr);
    void refresh();

private slots:
    void onDataChanged();

private:
    void setupUi();
    void bindViewModel();

    ManageViewModel* m_vm     = nullptr;
    QTableWidget*    m_table  = nullptr;
    QLabel*          m_statsLbl = nullptr;
    QComboBox*       m_dsCb   = nullptr;
    QPushButton*     m_btnImport  = nullptr;
    QPushButton*     m_btnDelete  = nullptr;
    QPushButton*     m_btnRefresh = nullptr;
};
