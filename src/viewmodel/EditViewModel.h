#pragma once
#include "BaseViewModel.h"
#include "ImageDataModel.h"
#include "AnnotationModel.h"

/**
 * @brief EditViewModel - 标注编辑页面的 ViewModel
 *
 * 支持手动绘制、修改、删除标注框；撤销/重做。
 */
class EditViewModel : public BaseViewModel
{
    Q_OBJECT
public:
    explicit EditViewModel(QObject* parent = nullptr);

    const QList<ImageRecord>& images() const { return m_imageModel.images(); }
    int  currentIndex() const { return m_currentIndex; }
    const QList<DetectionBox>& boxes() const { return m_annoModel->currentBoxes(); }
    QStringList labels() const { return m_annoModel->labels(); }
    QString currentLabel() const { return m_currentLabel; }
    bool canUndo() const { return !m_undoStack.isEmpty(); }
    bool canRedo() const { return !m_redoStack.isEmpty(); }

    // 命令
    Command* loadImagesCmd()   { return m_loadImagesCmd; }
    Command* selectImageCmd()  { return m_selectImageCmd; }
    Command* saveCmd()         { return m_saveCmd; }
    Command* undoCmd()         { return m_undoCmd; }
    Command* redoCmd()         { return m_redoCmd; }
    Command* deleteBoxCmd()    { return m_deleteBoxCmd; }
    Command* setLabelCmd()     { return m_setLabelCmd; }

public slots:
    void loadImages(const QString& dataset = QString());
    void selectImage(int index);
    void addBox(const DetectionBox& box);
    void updateBox(int index, const DetectionBox& box);
    void deleteBox(int index);
    void setCurrentLabel(const QString& label);
    void addLabel(const QString& label);
    void save();
    void undo();
    void redo();

signals:
    void imagesChanged();
    void currentImageChanged(int index);
    void boxesChanged();

private:
    void pushUndo();
    void syncLabels();

    ImageDataModel  m_imageModel;
    AnnotationModel* m_annoModel = nullptr;
    int             m_currentIndex = -1;
    QString         m_currentLabel;

    QList<QList<DetectionBox>> m_undoStack;
    QList<QList<DetectionBox>> m_redoStack;

    Command* m_loadImagesCmd  = nullptr;
    Command* m_selectImageCmd = nullptr;
    Command* m_saveCmd        = nullptr;
    Command* m_undoCmd        = nullptr;
    Command* m_redoCmd        = nullptr;
    Command* m_deleteBoxCmd   = nullptr;
    Command* m_setLabelCmd    = nullptr;
};
