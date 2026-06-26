#pragma once
#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QList>

/**
 * @brief TrainTask - 训练任务数据结构
 */
struct TrainTask {
    int     id = -1;
    QString taskName;
    QString modelType;     // "yolov8n" | "yolov8s" | "yolov8m" ...
    QString datasetPath;
    QString configJson;
    QString status;        // pending | running | done | failed
    double  progress = 0.0;
    QString modelPath;     // 训练完成后的模型文件路径
    double  bestMap50    = 0.0;  // 训练过程中最佳 mAP50
    double  finalBoxLoss = 0.0;  // 最终 epoch 的 box_loss
    double  finalClsLoss = 0.0;  // 最终 epoch 的 cls_loss
    double  finalDflLoss = 0.0;  // 最终 epoch 的 dfl_loss
    QString createdAt;
};

/**
 * @brief TrainModelData - 管理训练任务的模型层
 */
class TrainModelData : public QObject
{
    Q_OBJECT
public:
    explicit TrainModelData(QObject* parent = nullptr);

    void loadTasks();
    const QList<TrainTask>& tasks() const { return m_tasks; }

    int  createTask(const QString& taskName, const QString& modelType,
                    const QString& datasetPath, const QString& configJson);
    bool updateStatus(int taskId, const QString& status, double progress);
    bool removeTask(int taskId);

    // 可用模型列表（内置 + 自定义）
    QStringList availableModels() const;

signals:
    void tasksChanged();

private:
    QList<TrainTask> m_tasks;
};
