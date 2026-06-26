#include "ManageViewModel.h"
#include "DatabaseManager.h"
#include <QtSql/QSqlQuery>

ManageViewModel::ManageViewModel(QObject* parent) : BaseViewModel(parent)
{
    m_refreshCmd       = new Command([this](QVariant){ refresh(); }, nullptr, this);
    m_switchDatasetCmd = new Command([this](QVariant v){ switchDataset(v.toString()); }, nullptr, this);
    m_deleteImageCmd   = new Command([this](QVariant v){ deleteImage(v.toInt()); }, nullptr, this);
    m_importCmd        = new Command([this](QVariant v){ importImages(v.toStringList()); }, nullptr, this);
}

void ManageViewModel::refresh()
{
    // 刷新数据集列表
    QSqlQuery q(QSqlDatabase::database("main_conn"));
    q.exec("SELECT DISTINCT dataset_name FROM images");
    m_datasets.clear();
    while (q.next()) m_datasets << q.value(0).toString();

    m_imageModel.loadImages(m_currentDataset);
    countLabeled();
    emit dataChanged();
}

void ManageViewModel::switchDataset(const QString& ds)
{
    m_currentDataset = ds;
    m_imageModel.loadImages(ds);
    countLabeled();
    emit dataChanged();
}

void ManageViewModel::deleteImage(int imageId)
{
    m_imageModel.removeImage(imageId);
    countLabeled();
    emit dataChanged();
}

void ManageViewModel::importImages(const QStringList& paths)
{
    m_imageModel.importImages(paths, m_currentDataset.isEmpty() ? "default" : m_currentDataset);
    refresh();
}

void ManageViewModel::countLabeled()
{
    m_labeledCount = 0;
    for (const auto& img : m_imageModel.images()) {
        auto annos = m_imageModel.loadAnnotations(img.id);
        if (!annos.isEmpty()) ++m_labeledCount;
    }
}
