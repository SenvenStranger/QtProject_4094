#pragma once
#include <QString>

class Logger {
public:
    static void info(const QString& msg);
    static void warn(const QString& msg);
    static void error(const QString& msg);
    static void setLogFile(const QString& path);
private:
    static QString s_logFile;
    static void write(const QString& level, const QString& msg);
};
