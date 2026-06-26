#pragma once
#include <QString>
#include <QStringList>

class FileUtils {
public:
    static QStringList findImages(const QString& dir, bool recursive = true);
    static QString     ensureDir(const QString& path);
    static bool        copyFile(const QString& src, const QString& dst);
};
