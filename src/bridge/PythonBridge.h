#pragma once
#include <QObject>
#include <QProcess>
#include <QString>
#include "AnnotationModel.h"

/**
 * @brief PythonBridge - Qt 与 Python 后端通信桥接（单例）
 *
 * 通信协议：
 *   - 离线推理 / 训练：通过 QProcess 启动 Python 脚本，stdout/stderr 解析 JSON 行
 *   - 在线推理服务：QProcess 启动 FastAPI 服务进程，HTTP 调用由 InferenceClient 负责
 *
 * Python 脚本约定输出格式：
 *   推理完成：{"type":"infer_result","image_id":N,"infer_time_ms":T,"boxes":[...]}
 *   训练进度：{"type":"train_progress","epoch":E,"total":T,"loss":L,"map50":M}
 *   训练完成：{"type":"train_done","success":true,"model_path":"..."}
 *   服务启动：{"type":"server_ready","url":"http://..."}
 */
class PythonBridge : public QObject
{
    Q_OBJECT
public:
    static PythonBridge* instance();

    // 设置 Python 可执行文件路径（默认 "python"）
    void setPythonExe(const QString& exe);

    // 离线推理：启动 python inference/infer_offline.py
    void inferImage(const QString& imagePath, const QString& modelPath, int imageId);

    // 训练
    void startTrain(const QString& datasetPath, const QString& modelType,
                    const QString& configJson, int taskId,
                    const QString& trainDir = QString(),
                    const QString& valDir = QString());
    void stopTrain();

    // 在线推理服务
    void startInferenceServer(const QString& modelPath, int port);
    void stopInferenceServer();

    // 量化
    void startQuantize(const QString& modelPath, const QString& method,
                       const QString& dataPath, int imgsz, int batch,
                       int taskId, const QString& outputDir = "runs/quantize");
    void stopQuantize();
    bool isQuantizing() const {
        return m_quantProc && m_quantProc->state() != QProcess::NotRunning;
    }

    bool isTraining() const { return m_trainProc && m_trainProc->state() != QProcess::NotRunning; }

signals:
    void inferenceProgress(double progress, const QString& step, const QString& msg);
    void inferenceResult(int imageId, const InferenceResult& result);
    void inferenceFinished();  // 进程结束（批量模式下最后一个信号）
    void trainProgress(double progress, const QString& log);
    void trainFinished(bool success, const QString& modelPath,
                       double bestMap50, double finalBoxLoss,
                       double finalClsLoss, double finalDflLoss);
    void serverStatusChanged(bool running, const QString& url);
    void quantProgress(double progress, const QString& step, const QString& msg);
    void quantFinished(bool success, const QString& quantModelPath,
                       double sizeMb, const QString& method, int taskId);
    void errorOccurred(const QString& msg);

private slots:
    void onInferOutput();
    void onInferFinished(int code, QProcess::ExitStatus status);
    void onTrainOutput();
    void onTrainFinishedSlot(int code, QProcess::ExitStatus status);
    void onServerOutput();
    void onQuantOutput();
    void onQuantFinishedSlot(int code, QProcess::ExitStatus status);

private:
    explicit PythonBridge(QObject* parent = nullptr);
    ~PythonBridge() override;
    QString  scriptDir() const;

    QString   m_pythonExe = "python";
    QProcess* m_inferProc  = nullptr;
    QProcess* m_trainProc  = nullptr;
    QProcess* m_serverProc = nullptr;
    QProcess* m_quantProc  = nullptr;
    int       m_pendingImageId = -1;
    int       m_pendingQuantTaskId = -1;
    QString   m_pendingQuantMethod;

    // 缓存量化结果（onQuantOutput 解析，onQuantFinishedSlot 使用）
    bool      m_quantDoneReceived  = false;
    bool      m_quantDoneSuccess   = false;
    QString   m_quantDonePath;
    double    m_quantDoneSizeMb    = 0.0;

    // 缓存训练完成结果（onTrainOutput 解析，onTrainFinishedSlot 使用）
    bool      m_trainDoneReceived  = false;
    bool      m_trainDoneSuccess   = false;
    QString   m_trainDonePath;
    double    m_trainDoneBestMap50    = 0.0;
    double    m_trainDoneFinalBoxLoss = 0.0;
    double    m_trainDoneFinalClsLoss = 0.0;
    double    m_trainDoneFinalDflLoss = 0.0;

    static PythonBridge* s_instance;
};
