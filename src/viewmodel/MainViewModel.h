#pragma once
#include "BaseViewModel.h"
#include <QStringList>

/**
 * @brief MainViewModel - 主窗口级别的 ViewModel
 *
 * 管理当前激活页面、全局状态（数据库路径、工作目录等）。
 */
class MainViewModel : public BaseViewModel
{
    Q_OBJECT
public:
    enum Page { AutoLabel = 0, Edit, Train, Inference };
    Q_ENUM(Page)

    explicit MainViewModel(QObject* parent = nullptr);

    Page    currentPage() const    { return m_currentPage; }
    QString workDir() const        { return m_workDir; }
    QString dbPath() const         { return m_dbPath; }
    bool    isInitialized() const  { return m_initialized; }

    // 命令
    Command* switchPageCmd()    { return m_switchPageCmd; }
    Command* openWorkDirCmd()   { return m_openWorkDirCmd; }
    Command* initProjectCmd()   { return m_initProjectCmd; }

public slots:
    void switchPage(int page);
    void openWorkDir(const QString& dir);
    void initProject(const QString& workDir);

signals:
    void pageChanged(int page);
    void projectInitialized();

private:
    Page    m_currentPage  = AutoLabel;
    QString m_workDir;
    QString m_dbPath;
    bool    m_initialized  = false;

    Command* m_switchPageCmd  = nullptr;
    Command* m_openWorkDirCmd = nullptr;
    Command* m_initProjectCmd = nullptr;
};
