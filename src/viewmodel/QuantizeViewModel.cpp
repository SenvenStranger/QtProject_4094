#include "QuantizeViewModel.h"
#include "PythonBridge.h"
#include "DatabaseManager.h"
#include "Logger.h"
#include <QDateTime>
#include <QFileInfo>
#include <QtSql/QSqlQuery>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlError>

QuantizeViewModel::QuantizeViewModel(QObject* parent)
    : BaseViewModel(parent)
{
    // Commands
    m_startQuantCmd = new Command([this](QVariant) {}, nullptr, this);
    m_stopQuantCmd  = new Command([this](QVariant) { stopQuantize(); }, nullptr, this);
    m_deleteTaskCmd = new Command([this](QVariant v) { deleteTask(v.toInt()); }, nullptr, this);
    m_refreshCmd    = new Command([this](QVariant) { refresh(); }, nullptr, this);
    m_registerModelCmd = new Command([this](QVariant) {}, nullptr, this);

    // 连接 PythonBridge 信号
    auto* bridge = PythonBridge::instance();
    connect(bridge, &PythonBridge::quantProgress,
            this,   &QuantizeViewModel::onQuantProgress);
    connect(bridge, &PythonBridge::quantFinished,
            this,   &QuantizeViewModel::onQuantFinished);
    connect(bridge, &PythonBridge::errorOccurred,
            this,   &BaseViewModel::errorOccurred);

    refresh();
}

QStringList QuantizeViewModel::availableMethods() const
{
    return { "ptq_fp16", "ptq_int8", "srt_int8" };
}

void QuantizeViewModel::refresh()
{
    m_quantTasks    = DatabaseManager::instance()->queryQuantTasks();
    m_modelRegistry = DatabaseManager::instance()->queryModelRegistry();
    emit quantTasksChanged();
}

void QuantizeViewModel::startQuantize(const QString& taskName,
                                       const QString& srcModelPath,
                                       const QString& method,
                                       const QString& dataPath,
                                       int imgsz, int batch,
                                       const QString& outputDir)
{
    if (m_quantizing) {
        emit errorOccurred("已有量化任务在运行，请先停止当前任务");
        return;
    }
    if (srcModelPath.isEmpty()) {
        emit errorOccurred("请选择要量化的模型文件（.pt）");
        return;
    }

    QString configJson = QString(R"({"imgsz":%1,"batch":%2,"data":"%3","output":"%4"})")
                             .arg(imgsz).arg(batch)
                             .arg(dataPath)
                             .arg(outputDir);

    int taskId = DatabaseManager::instance()->insertQuantTask(
        taskName, srcModelPath, method, configJson);
    if (taskId < 0) {
        emit errorOccurred("创建量化任务失败: " + DatabaseManager::instance()->lastError());
        return;
    }
    DatabaseManager::instance()->updateQuantTaskStatus(taskId, "running", 0.0);

    m_quantizing    = true;
    m_progress      = 0.0;
    m_logText.clear();
    m_currentTaskId = taskId;

    PythonBridge::instance()->startQuantize(
        srcModelPath, method, dataPath, imgsz, batch, taskId, outputDir);

    refresh();
    emit progressChanged(0.0);
    emit logAppended(QString("[%1] 开始量化  方法=%2  模型=%3")
        .arg(QDateTime::currentDateTime().toString("hh:mm:ss"))
        .arg(method)
        .arg(srcModelPath));

    emit statusMessage("量化任务已启动：" + taskName);
    Logger::info("QuantizeViewModel: start task=" + taskName + " method=" + method);
}

void QuantizeViewModel::stopQuantize()
{
    if (!m_quantizing) return;
    PythonBridge::instance()->stopQuantize();
    m_quantizing = false;
    if (m_currentTaskId >= 0)
        DatabaseManager::instance()->updateQuantTaskStatus(m_currentTaskId, "stopped", m_progress);
    refresh();
    emit logAppended("[系统] 量化已中止");
    emit quantFinished(false);
}

void QuantizeViewModel::deleteTask(int taskId)
{
    QSqlQuery q(QSqlDatabase::database("main_conn"));
    q.prepare("DELETE FROM quantize_tasks WHERE id=:id");
    q.bindValue(":id", taskId);
    if (!q.exec()) {
        emit errorOccurred("删除任务失败: " + q.lastError().text());
        return;
    }
    refresh();
}

void QuantizeViewModel::registerModel(const QString& modelName,
                                       const QString& modelPath,
                                       const QString& quantMethod,
                                       double sizeMb)
{
    int rid = DatabaseManager::instance()->insertModelRegistry(
        modelName, "yolov8", modelPath, quantMethod, sizeMb);
    if (rid < 0) {
        emit errorOccurred("注册模型失败: " + DatabaseManager::instance()->lastError());
    } else {
        refresh();
        emit statusMessage("模型已注册到库：" + modelName);
    }
}

void QuantizeViewModel::onQuantProgress(double p, const QString& step, const QString& msg)
{
    m_progress = p;
    QString log = QString("[%1] [%2] %3")
        .arg(QDateTime::currentDateTime().toString("hh:mm:ss"))
        .arg(step)
        .arg(msg);
    m_logText += log + "\n";
    emit progressChanged(p);
    emit logAppended(log);
}

void QuantizeViewModel::onQuantFinished(bool success, const QString& quantModelPath,
                                         double sizeMb, const QString& method, int taskId)
{
    m_quantizing = false;
    m_progress   = success ? 1.0 : m_progress;

    // 更新数据库
    QString status = success ? "done" : "failed";
    DatabaseManager::instance()->updateQuantTaskStatus(
        taskId, status, m_progress, quantModelPath, sizeMb);

    if (success && !quantModelPath.isEmpty()) {
        // 自动注册到模型注册表
        DatabaseManager::instance()->insertModelRegistry(
            QFileInfo(quantModelPath).baseName(),
            "yolov8", quantModelPath, method, sizeMb);
        emit logAppended(QString("[完成] 量化成功！模型已保存：%1（%2 MB）")
                         .arg(quantModelPath)
                         .arg(sizeMb, 0, 'f', 2));
        emit statusMessage("量化完成：" + quantModelPath);
    } else {
        emit logAppended("[失败] 量化任务未成功完成");
    }

    refresh();
    emit quantFinished(success);
    Logger::info(QString("QuantizeViewModel: finished success=%1 path=%2")
                 .arg(success).arg(quantModelPath));
}
