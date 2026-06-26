#include "TrainModelData.h"
#include "DatabaseManager.h"

TrainModelData::TrainModelData(QObject* parent) : QObject(parent) {}

void TrainModelData::loadTasks()
{
    m_tasks.clear();
    auto rows = DatabaseManager::instance()->queryTrainTasks();
    for (const auto& row : rows) {
        TrainTask t;
        t.id          = row["id"].toInt();
        t.taskName    = row["task_name"].toString();
        t.modelType   = row["model_type"].toString();
        t.datasetPath = row["dataset_path"].toString();
        t.configJson  = row["config_json"].toString();
        t.status      = row["status"].toString();
        t.progress    = row["progress"].toDouble();
        t.modelPath   = row["model_path"].toString();
        t.bestMap50   = row["best_map50"].toDouble();
        t.finalBoxLoss = row["final_box_loss"].toDouble();
        t.finalClsLoss = row["final_cls_loss"].toDouble();
        t.finalDflLoss = row["final_dfl_loss"].toDouble();
        t.createdAt   = row["created_at"].toString();
        m_tasks.append(t);
    }
    emit tasksChanged();
}

int TrainModelData::createTask(const QString& taskName, const QString& modelType,
                                const QString& datasetPath, const QString& configJson)
{
    int id = DatabaseManager::instance()->insertTrainTask(taskName, modelType, datasetPath, configJson);
    if (id > 0) loadTasks();
    return id;
}

bool TrainModelData::updateStatus(int taskId, const QString& status, double progress)
{
    bool ok = DatabaseManager::instance()->updateTrainTaskStatus(taskId, status, progress);
    if (ok) {
        for (auto& t : m_tasks) {
            if (t.id == taskId) {
                t.status   = status;
                t.progress = progress;
                break;
            }
        }
        emit tasksChanged();
    }
    return ok;
}

bool TrainModelData::removeTask(int taskId)
{
    m_tasks.removeIf([taskId](const TrainTask& t){ return t.id == taskId; });
    emit tasksChanged();
    return true;
}

QStringList TrainModelData::availableModels() const
{
    return {
        "yolov8n", "yolov8s", "yolov8m", "yolov8l", "yolov8x",
        "yolov9t", "yolov9s", "yolov9m",
        "rtdetr-l", "rtdetr-x"
    };
}
