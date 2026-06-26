#pragma once
#include "BaseViewModel.h"
#include "ImageDataModel.h"
#include <QStringList>

class ManageViewModel : public BaseViewModel
{
    Q_OBJECT
public:
    explicit ManageViewModel(QObject* parent = nullptr);

    const QList<ImageRecord>& images() const { return m_imageModel.images(); }
    QStringList datasets()   const { return m_datasets; }
    QString currentDataset() const { return m_currentDataset; }
    int totalImages()  const { return m_imageModel.images().size(); }
    int labeledCount() const { return m_labeledCount; }

    Command* refreshCmd()       { return m_refreshCmd; }
    Command* switchDatasetCmd() { return m_switchDatasetCmd; }
    Command* deleteImageCmd()   { return m_deleteImageCmd; }
    Command* importCmd()        { return m_importCmd; }

public slots:
    void refresh();
    void switchDataset(const QString& ds);
    void deleteImage(int imageId);
    void importImages(const QStringList& paths);

signals:
    void dataChanged();

private:
    void countLabeled();
    ImageDataModel m_imageModel;
    QStringList    m_datasets;
    QString        m_currentDataset;
    int            m_labeledCount = 0;

    Command* m_refreshCmd       = nullptr;
    Command* m_switchDatasetCmd = nullptr;
    Command* m_deleteImageCmd   = nullptr;
    Command* m_importCmd        = nullptr;
};
