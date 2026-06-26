#pragma once
#include <QWidget>
#include <QListWidget>
#include <QComboBox>
#include <QPushButton>
#include <QLabel>
#include <QSplitter>
#include "EditViewModel.h"
#include "ImageCanvas.h"

class EditWidget : public QWidget
{
    Q_OBJECT
public:
    explicit EditWidget(QWidget* parent = nullptr);

private slots:
    void onImagesChanged();
    void onCurrentImageChanged(int index);
    void onBoxesChanged();
    void onBoxAdded(const DetectionBox& box);
    void onBoxSelected(int index);
    void onBoxDeleted(int index);

private:
    void setupUi();
    void bindViewModel();
    void refreshBoxList();

    EditViewModel* m_vm        = nullptr;
    QListWidget*   m_imgList   = nullptr;
    ImageCanvas*   m_canvas    = nullptr;
    QListWidget*   m_boxList   = nullptr;
    QComboBox*     m_labelCb   = nullptr;
    QPushButton*   m_btnSave   = nullptr;
    QPushButton*   m_btnUndo   = nullptr;
    QPushButton*   m_btnRedo   = nullptr;
    QPushButton*   m_btnDraw   = nullptr;
    QPushButton*   m_btnView   = nullptr;
    QPushButton*   m_btnAddLbl = nullptr;
    QLabel*        m_infoLbl   = nullptr;
};
