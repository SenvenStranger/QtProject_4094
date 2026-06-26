#include "TrainViewModel.h"
#include "PythonBridge.h"
#include "DatabaseManager.h"
#include <QFileInfo>

TrainViewModel::TrainViewModel(QObject* parent) : BaseViewModel(parent)
{
    m_trainData.loadTasks();

    m_startTrainCmd = new Command([this](QVariant v){
        auto m = v.toMap();
        startTrain(m["taskName"].toString(), m["modelType"].toString(),
                   m["datasetPath"].toString(), m["configJson"].toString(),
                   m["trainDir"].toString(), m["valDir"].toString());
    }, [this](){ return !m_training; }, this);

    m_stopTrainCmd = new Command([this](QVariant){
        stopTrain();
    }, [this](){ return m_training; }, this);

    m_deleteTaskCmd = new Command([this](QVariant v){
        deleteTask(v.toInt());
    }, nullptr, this);

    m_refreshCmd = new Command([this](QVariant){ refresh(); }, nullptr, this);

    connect(PythonBridge::instance(), &PythonBridge::trainProgress,
            this, &TrainViewModel::onTrainProgress);
    connect(PythonBridge::instance(), &PythonBridge::trainFinished,
            this, &TrainViewModel::onTrainFinished);
    connect(&m_trainData, &TrainModelData::tasksChanged,
            this, &TrainViewModel::tasksChanged);
}

void TrainViewModel::startTrain(const QString& taskName, const QString& modelType,
                                 const QString& datasetPath, const QString& configJson,
                                 const QString& trainDir, const QString& valDir)
{
    if (m_training) return;
    m_currentTaskId = m_trainData.createTask(taskName, modelType, datasetPath, configJson);
    m_trainData.updateStatus(m_currentTaskId, "running", 0.0);
    m_training = true;
    m_logText.clear();
    m_progress = 0.0;
    m_startTrainCmd->canExecuteChanged();
    m_stopTrainCmd->canExecuteChanged();
    emit progressChanged(0.0);
    PythonBridge::instance()->startTrain(datasetPath, modelType, configJson, m_currentTaskId,
                                         trainDir, valDir);
}

void TrainViewModel::stopTrain()
{
    PythonBridge::instance()->stopTrain();
}

void TrainViewModel::deleteTask(int taskId)
{
    m_trainData.removeTask(taskId);
}

void TrainViewModel::refresh()
{
    m_trainData.loadTasks();
}

void TrainViewModel::onTrainProgress(double p, const QString& log)
{
    m_progress = p;
    m_logText += log + "\n";
    if (m_currentTaskId > 0)
        m_trainData.updateStatus(m_currentTaskId, "running", p);
    emit progressChanged(p);
    emit logAppended(log);
}

void TrainViewModel::onTrainFinished(bool success, const QString& modelSavePath,
                                       double bestMap50, double finalBoxLoss,
                                       double finalClsLoss, double finalDflLoss)
{
    m_training = false;
    QString status = success ? "done" : "failed";
    if (m_currentTaskId > 0)
        m_trainData.updateStatus(m_currentTaskId, status, success ? 1.0 : m_progress);

    // 训练成功 → 保存模型路径和指标到 train_tasks 表
    if (success && m_currentTaskId > 0) {
        DatabaseManager::instance()->updateTrainTaskResult(
            m_currentTaskId, modelSavePath,
            bestMap50, finalBoxLoss, finalClsLoss, finalDflLoss);
    }

    // 训练成功 → 自动注册到模型注册表，推理界面刷新后即可直接选用
    if (success && !modelSavePath.isEmpty()) {
        QFileInfo fi(modelSavePath);
        double sizeMb = fi.exists() ? fi.size() / 1024.0 / 1024.0 : 0.0;
        DatabaseManager::instance()->insertModelRegistry(
            fi.baseName(),       // 模型名
            "yolov8",            // 类型
            modelSavePath,       // 路径
            "fp32",              // 量化方式（训练后原始模型为 fp32）
            sizeMb
        );
    }

    m_startTrainCmd->canExecuteChanged();
    m_stopTrainCmd->canExecuteChanged();
    emit trainFinished(success);
    emit statusMessage(success ? "训练完成！模型: " + modelSavePath : "训练失败");
}
