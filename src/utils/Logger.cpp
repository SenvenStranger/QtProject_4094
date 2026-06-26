#include "Logger.h"
#include <QFile>
#include <QTextStream>
#include <QDateTime>
#include <QDebug>

QString Logger::s_logFile;

void Logger::setLogFile(const QString& path) { s_logFile = path; }

void Logger::write(const QString& level, const QString& msg)
{
    QString line = QString("[%1][%2] %3")
        .arg(QDateTime::currentDateTime().toString("hh:mm:ss.zzz"))
        .arg(level).arg(msg);
    qDebug().noquote() << line;
    if (!s_logFile.isEmpty()) {
        QFile f(s_logFile);
        if (f.open(QIODevice::Append | QIODevice::Text)) {
            QTextStream ts(&f);
            ts << line << "\n";
        }
    }
}

void Logger::info(const QString& msg)  { write("INFO ", msg); }
void Logger::warn(const QString& msg)  { write("WARN ", msg); }
void Logger::error(const QString& msg) { write("ERROR", msg); }
