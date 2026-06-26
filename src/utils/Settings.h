#pragma once
#include <QObject>
#include <QSettings>
#include <QString>
#include <QVariant>

class Settings : public QObject
{
    Q_OBJECT
public:
    static Settings* instance();
    QVariant value(const QString& key, const QVariant& defaultVal = QVariant()) const;
    void setValue(const QString& key, const QVariant& val);

private:
    explicit Settings(QObject* parent = nullptr);
    QSettings* m_settings = nullptr;
    static Settings* s_instance;
};
