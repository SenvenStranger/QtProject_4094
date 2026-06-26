#include "EditViewModel.h"

EditViewModel::EditViewModel(QObject* parent) : BaseViewModel(parent),
    m_annoModel(new AnnotationModel(this))
{
    m_annoModel->setLabels({"PCB","chip","resistor","capacitor",
                            "connector","LED","transistor","IC","battery","switch"});
    m_currentLabel = m_annoModel->labels().value(0);

    m_loadImagesCmd = new Command([this](QVariant v){ loadImages(v.toString()); }, nullptr, this);
    m_selectImageCmd= new Command([this](QVariant v){ selectImage(v.toInt()); }, nullptr, this);
    m_saveCmd       = new Command([this](QVariant){ save(); }, nullptr, this);
    m_undoCmd       = new Command([this](QVariant){ undo(); }, [this](){ return canUndo(); }, this);
    m_redoCmd       = new Command([this](QVariant){ redo(); }, [this](){ return canRedo(); }, this);
    m_deleteBoxCmd  = new Command([this](QVariant v){ deleteBox(v.toInt()); }, nullptr, this);
    m_setLabelCmd   = new Command([this](QVariant v){ setCurrentLabel(v.toString()); }, nullptr, this);
    connect(m_annoModel, &AnnotationModel::boxesChanged, this, &EditViewModel::boxesChanged);
}

void EditViewModel::loadImages(const QString& dataset)
{
    m_imageModel.loadImages(dataset);
    emit imagesChanged();
}

void EditViewModel::selectImage(int index)
{
    if (index < 0 || index >= m_imageModel.images().size()) return;
    save(); // 先保存当前
    m_currentIndex = index;
    m_undoStack.clear(); m_redoStack.clear();
    const auto& img = m_imageModel.images().at(index);
    auto annos = m_imageModel.loadAnnotations(img.id);
    QList<DetectionBox> boxes;
    for (const auto& a : annos) {
        DetectionBox b{ a.label, (float)a.confidence,
                        (float)a.x,(float)a.y,(float)a.w,(float)a.h };
        boxes.append(b);
    }
    m_annoModel->setBoxes(boxes);
    m_annoModel->setClean();
    emit currentImageChanged(index);
}

void EditViewModel::addBox(const DetectionBox& box)
{
    pushUndo();
    m_annoModel->addBox(box);
    m_undoCmd->canExecuteChanged();
}

void EditViewModel::updateBox(int index, const DetectionBox& box)
{
    pushUndo();
    m_annoModel->updateBox(index, box);
    m_undoCmd->canExecuteChanged();
}

void EditViewModel::deleteBox(int index)
{
    pushUndo();
    m_annoModel->removeBox(index);
    m_undoCmd->canExecuteChanged();
}

void EditViewModel::setCurrentLabel(const QString& label) { m_currentLabel = label; }

void EditViewModel::addLabel(const QString& label)
{
    if (!label.isEmpty() && !m_annoModel->labels().contains(label)) {
        m_annoModel->addLabel(label);
    }
}

void EditViewModel::save()
{
    if (m_currentIndex < 0 || !m_annoModel->isDirty()) return;
    const auto& img = m_imageModel.images().at(m_currentIndex);
    QList<AnnotationRecord> records;
    for (const auto& b : m_annoModel->currentBoxes()) {
        AnnotationRecord r;
        r.imageId=img.id; r.label=b.label;
        r.x=b.x; r.y=b.y; r.w=b.w; r.h=b.h; r.confidence=b.confidence;
        records.append(r);
    }
    m_imageModel.saveAnnotations(img.id, records);
    m_annoModel->setClean();
    emit statusMessage("标注已保存");
}

void EditViewModel::pushUndo()
{
    m_undoStack.append(m_annoModel->currentBoxes());
    m_redoStack.clear();
    if (m_undoStack.size() > 50) m_undoStack.removeFirst();
    m_redoCmd->canExecuteChanged();
}

void EditViewModel::undo()
{
    if (m_undoStack.isEmpty()) return;
    m_redoStack.append(m_annoModel->currentBoxes());
    m_annoModel->setBoxes(m_undoStack.takeLast());
    m_undoCmd->canExecuteChanged();
    m_redoCmd->canExecuteChanged();
}

void EditViewModel::redo()
{
    if (m_redoStack.isEmpty()) return;
    m_undoStack.append(m_annoModel->currentBoxes());
    m_annoModel->setBoxes(m_redoStack.takeLast());
    m_undoCmd->canExecuteChanged();
    m_redoCmd->canExecuteChanged();
}
