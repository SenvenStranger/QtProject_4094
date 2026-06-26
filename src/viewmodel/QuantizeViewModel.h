#pragma once
#include "BaseViewModel.h"
#include <QVariantMap>
#include <QList>

/**
 * @brief QuantizeViewModel - 模型量化页面的 ViewModel
 *
 * 支持三种量化方式：
 *   ptq_fp16 - FP16 半精度（无需数据集）
 *   ptq_int8 - PTQ INT8（需要 data yaml）
 *   srt_int8 - SRT 静态范围调优 INT8（需要校准数据集）
 *
 * 量化完成后自动写入 quantize_tasks 和 model_registry 数据库表。
 */
class QuantizeViewModel : public BaseViewModel
{
    Q_OBJECT
public:
    explicit QuantizeViewModel(QObject* parent = nullptr);

    // 数据
    const QList<QVariantMap>& quantTasks()    const { return m_quantTasks; }
    const QList<QVariantMap>& modelRegistry() const { return m_modelRegistry; }
    QStringList availableMethods() const;
    bool   isQuantizing() const { return m_quantizing; }
    double progress()     const { return m_progress; }
    QString logText()     const { return m_logText; }

    // Commands
    Command* startQuantCmd()  { return m_startQuantCmd; }
    Command* stopQuantCmd()   { return m_stopQuantCmd; }
    Command* deleteTaskCmd()  { return m_deleteTaskCmd; }
    Command* refreshCmd()     { return m_refreshCmd; }
    Command* registerModelCmd() { return m_registerModelCmd; }

public slots:
    void startQuantize(const QString& taskName,
                       const QString& srcModelPath,
                       const QString& method,
                       const QString& dataPath,
                       int imgsz, int batch,
                       const QString& outputDir);
    void stopQuantize();
    void deleteTask(int taskId);
    void refresh();
    void registerModel(const QString& modelName, const QString& modelPath,
                       const QString& quantMethod, double sizeMb);

signals:
    void quantTasksChanged();
    void progressChanged(double p);
    void logAppended(const QString& text);
    void quantFinished(bool success);

private slots:
    void onQuantProgress(double p, const QString& step, const QString& msg);
    void onQuantFinished(bool success, const QString& quantModelPath,
                         double sizeMb, const QString& method, int taskId);

private:
    QList<QVariantMap> m_quantTasks;
    QList<QVariantMap> m_modelRegistry;
    bool    m_quantizing       = false;
    double  m_progress         = 0.0;
    QString m_logText;
    int     m_currentTaskId    = -1;

    Command* m_startQuantCmd   = nullptr;
    Command* m_stopQuantCmd    = nullptr;
    Command* m_deleteTaskCmd   = nullptr;
    Command* m_refreshCmd      = nullptr;
    Command* m_registerModelCmd= nullptr;
};
