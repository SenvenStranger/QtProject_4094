#pragma once
#include "BaseViewModel.h"
#include "AnnotationModel.h"
#include <QStringList>
#include <QFileInfo>

class InferenceViewModel : public BaseViewModel
{
    Q_OBJECT
public:
    explicit InferenceViewModel(QObject* parent = nullptr);

    enum Mode { Offline, Online };

    QString modelPath()     const { return m_modelPath; }
    Mode    mode()          const { return m_mode; }
    bool    isRunning()     const { return m_running; }
    double  inferTimeMs()   const { return m_inferTimeMs; }
    QString serverUrl()     const { return m_serverUrl; }
    const QList<DetectionBox>& boxes() const { return m_annoModel->currentBoxes(); }
    QString currentImagePath() const { return m_currentImagePath; }

    Command* selectModelCmd()  { return m_selectModelCmd; }
    Command* selectImageCmd()  { return m_selectImageCmd; }
    Command* inferOfflineCmd() { return m_inferOfflineCmd; }
    Command* inferOnlineCmd()  { return m_inferOnlineCmd; }
    Command* startServerCmd()  { return m_startServerCmd; }
    Command* stopServerCmd()   { return m_stopServerCmd; }

public slots:
    void selectModel(const QString& path);
    void selectImage(const QString& path);
    void inferOffline();
    void inferOnline();
    void startServer(const QString& modelPath, int port);
    void stopServer();
    void setBatchMode(bool batch) { m_batchMode = batch; }

    void onInferenceResult(const InferenceResult& result);
    void onInferFinished();   // Python 进程结束时调用（重置 m_running）
    void onServerStatus(bool running, const QString& url);

signals:
    void inferProgress(double progress, const QString& step, const QString& msg);
    void boxesChanged();
    void inferDone(double ms);
    void inferError(const QString& msg);  // 仅推理专属错误，不含量化/训练错误
    void batchImageDone(const QString& imagePath, double ms, int boxCount);  // 批量模式逐张通知
    void serverStatusChanged(bool running);

private:
    AnnotationModel* m_annoModel = nullptr;
    QString  m_modelPath;
    QString  m_currentImagePath;
    Mode     m_mode = Offline;
    bool     m_running = false;
    double   m_inferTimeMs = 0.0;
    QString  m_serverUrl;
    bool     m_serverRunning = false;

    Command* m_selectModelCmd  = nullptr;
    Command* m_selectImageCmd  = nullptr;
    Command* m_inferOfflineCmd = nullptr;
    Command* m_inferOnlineCmd  = nullptr;
    Command* m_startServerCmd  = nullptr;
    Command* m_stopServerCmd   = nullptr;

    bool     m_batchMode = false;  // 显式标记批量模式，避免用文件存在性判断
};
