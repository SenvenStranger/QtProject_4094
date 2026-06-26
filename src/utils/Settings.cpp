#include "Settings.h"
Settings* Settings::s_instance = nullptr;
Settings* Settings::instance() {
    if (!s_instance) s_instance = new Settings();
    return s_instance;
}
Settings::Settings(QObject* parent) : QObject(parent) {
    m_settings = new QSettings("AutoLabelSystem", "AutoLabel", this);
}
QVariant Settings::value(const QString& key, const QVariant& def) const {
    return m_settings->value(key, def);
}
void Settings::setValue(const QString& key, const QVariant& val) {
    m_settings->setValue(key, val);
}
