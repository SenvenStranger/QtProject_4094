#include "MainViewModel.h"
#include "DatabaseManager.h"
#include "Settings.h"
#include <QDir>

MainViewModel::MainViewModel(QObject* parent) : BaseViewModel(parent)
{
    m_switchPageCmd = new Command([this](QVariant v){
        switchPage(v.toInt());
    }, nullptr, this);

    m_openWorkDirCmd = new Command([this](QVariant v){
        openWorkDir(v.toString());
    }, nullptr, this);

    m_initProjectCmd = new Command([this](QVariant v){
        initProject(v.toString());
    }, nullptr, this);

    // 恢复上次工作目录
    QString lastDir = Settings::instance()->value("workDir").toString();
    if (!lastDir.isEmpty() && QDir(lastDir).exists())
        initProject(lastDir);
}

void MainViewModel::switchPage(int page)
{
    auto p = static_cast<Page>(page);
    setProperty(m_currentPage, p, "currentPage");
    emit pageChanged(page);
}

void MainViewModel::openWorkDir(const QString& dir)
{
    setProperty(m_workDir, dir, "workDir");
    Settings::instance()->setValue("workDir", dir);
}

void MainViewModel::initProject(const QString& workDir)
{
    QDir().mkpath(workDir + "/data/db");
    m_workDir = workDir;
    m_dbPath  = workDir + "/data/db/autolabel.db";

    auto* db = DatabaseManager::instance();
    // 如果数据库未打开，或需要切换到新的数据库路径，则重新打开
    if (!db->isOpen() || db->currentDbPath() != m_dbPath) {
        if (db->isOpen()) db->close();
        if (!db->open(m_dbPath)) {
            emit errorOccurred("数据库初始化失败: " + db->lastError());
            return;
        }
    }

    Settings::instance()->setValue("workDir", workDir);
    m_initialized = true;
    emit propertyChanged("initialized");
    emit projectInitialized();
    emit statusMessage("项目已初始化：" + workDir);
}
