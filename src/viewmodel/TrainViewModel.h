#pragma once
#include "BaseViewModel.h"
#include "TrainModelData.h"

class TrainViewModel : public BaseViewModel
{
    Q_OBJECT
public:
    explicit TrainViewModel(QObject* parent = nullptr);

    const QList<TrainTask>& tasks()  const { return m_trainData.tasks(); }
    QStringList availableModels()    const { return m_trainData.availableModels(); }
    bool   isTraining()  const { return m_training; }
    double progress()    const { return m_progress; }
    QString logText()    const { return m_logText; }
    int    currentTaskId() const { return m_currentTaskId; }

    Command* startTrainCmd()  { return m_startTrainCmd; }
    Command* stopTrainCmd()   { return m_stopTrainCmd; }
    Command* deleteTaskCmd()  { return m_deleteTaskCmd; }
    Command* refreshCmd()     { return m_refreshCmd; }

public slots:
    void startTrain(const QString& taskName, const QString& modelType,
                    const QString& datasetPath, const QString& configJson,
                    const QString& trainDir = QString(),
                    const QString& valDir = QString());
    void stopTrain();
    void deleteTask(int taskId);
    void refresh();

    void onTrainProgress(double p, const QString& log);
    void onTrainFinished(bool success, const QString& modelSavePath,
                         double bestMap50, double finalBoxLoss,
                         double finalClsLoss, double finalDflLoss);

signals:
    void tasksChanged();
    void progressChanged(double p);
    void logAppended(const QString& text);
    void trainFinished(bool success);

private:
    TrainModelData m_trainData;
    bool           m_training = false;
    double         m_progress = 0.0;
    QString        m_logText;
    int            m_currentTaskId = -1;

    Command* m_startTrainCmd = nullptr;
    Command* m_stopTrainCmd  = nullptr;
    Command* m_deleteTaskCmd = nullptr;
    Command* m_refreshCmd    = nullptr;
};
