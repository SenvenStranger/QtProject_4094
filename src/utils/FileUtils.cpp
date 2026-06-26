#include "FileUtils.h"
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QFile>

QStringList FileUtils::findImages(const QString& dir, bool recursive)
{
    QStringList result;
    QDir d(dir);
    QStringList filters{"*.jpg","*.jpeg","*.png","*.bmp","*.tif","*.tiff"};
    auto flags = recursive
        ? QDirIterator::Subdirectories | QDirIterator::FollowSymlinks
        : QDirIterator::NoIteratorFlags;
    QDirIterator it(dir, filters, QDir::Files, (QDirIterator::IteratorFlags)flags);
    while (it.hasNext()) result << it.next();
    return result;
}

QString FileUtils::ensureDir(const QString& path)
{
    QDir().mkpath(path);
    return path;
}

bool FileUtils::copyFile(const QString& src, const QString& dst)
{
    if (QFile::exists(dst)) QFile::remove(dst);
    return QFile::copy(src, dst);
}
