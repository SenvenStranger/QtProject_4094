#include "InferenceViewModel.h"
#include "PythonBridge.h"
#include "InferenceClient.h"
#include "DatabaseManager.h"

InferenceViewModel::InferenceViewModel(QObject* parent) : BaseViewModel(parent),
    m_annoModel(new AnnotationModel(this))
{
    m_selectModelCmd = new Command([this](QVariant v){ selectModel(v.toString()); }, nullptr, this);
    m_selectImageCmd = new Command([this](QVariant v){ selectImage(v.toString()); }, nullptr, this);

    m_inferOfflineCmd = new Command([this](QVariant){ inferOffline(); },
        [this](){ return !m_modelPath.isEmpty() && !m_currentImagePath.isEmpty() && !m_running; }, this);

    m_inferOnlineCmd = new Command([this](QVariant){ inferOnline(); },
        [this](){ return m_serverRunning && !m_currentImagePath.isEmpty() && !m_running; }, this);

    m_startServerCmd = new Command([this](QVariant v){
        auto m = v.toMap();
        startServer(m["modelPath"].toString(), m["port"].toInt());
    }, [this](){ return !m_serverRunning; }, this);

    m_stopServerCmd = new Command([this](QVariant){ stopServer(); },
        [this](){ return m_serverRunning; }, this);

    connect(PythonBridge::instance(), &PythonBridge::inferenceProgress,
            this, &InferenceViewModel::inferProgress);
    connect(PythonBridge::instance(), &PythonBridge::inferenceResult,
            this, [this](int, const InferenceResult& r){ onInferenceResult(r); });
    connect(PythonBridge::instance(), &PythonBridge::inferenceFinished,
            this, &InferenceViewModel::onInferFinished);
    connect(PythonBridge::instance(), &PythonBridge::serverStatusChanged,
            this, &InferenceViewModel::onServerStatus);
    // 只转发推理专属错误（前缀 "[推理]" 或 "推理失败"），隔离量化/训练错误对推理 UI 的污染
    connect(PythonBridge::instance(), &PythonBridge::errorOccurred,
            this, [this](const QString& msg){
                if (msg.startsWith("[推理]") || msg.startsWith("推理失败"))
                    emit inferError(msg);
            });
}

void InferenceViewModel::selectModel(const QString& path) { m_modelPath = path; m_inferOfflineCmd->canExecuteChanged(); }
void InferenceViewModel::selectImage(const QString& path) { m_currentImagePath = path; m_inferOfflineCmd->canExecuteChanged(); m_inferOnlineCmd->canExecuteChanged(); }

void InferenceViewModel::inferOffline()
{
    if (m_running || m_modelPath.isEmpty() || m_currentImagePath.isEmpty()) return;
    m_running = true;
    m_mode = Offline;
    // 批量模式由 InferenceWidget 在调用前通过 setBatchMode 设置
    PythonBridge::instance()->inferImage(m_currentImagePath, m_modelPath, -1);
}

void InferenceViewModel::inferOnline()
{
    if (m_running || !m_serverRunning || m_currentImagePath.isEmpty()) return;
    m_running = true;
    m_mode = Online;
    InferenceClient::instance()->sendImage(m_currentImagePath, m_serverUrl);
}

void InferenceViewModel::startServer(const QString& modelPath, int port)
{
    PythonBridge::instance()->startInferenceServer(modelPath, port);
}

void InferenceViewModel::stopServer()
{
    PythonBridge::instance()->stopInferenceServer();
}

void InferenceViewModel::onInferenceResult(const InferenceResult& result)
{
    qDebug() << "[InferenceVM] onInferenceResult ENTER batchMode:" << m_batchMode
             << "boxes:" << result.boxes.size() << "running:" << m_running;
    // 使用显式 m_batchMode 标志区分单张/批量，不再依赖文件存在性判断
    if (!m_batchMode) {
        // 单张模式：更新画布检测框
        m_inferTimeMs = result.inferTimeMs;
        qDebug() << "[InferenceVM] calling setBoxes...";
        m_annoModel->setBoxes(result.boxes);
        qDebug() << "[InferenceVM] setBoxes done, emit boxesChanged...";
        emit boxesChanged();
        qDebug() << "[InferenceVM] boxesChanged emitted, saving to DB...";

        // 自动保存推理结果到数据库
        QString modeStr = (m_mode == Online) ? "online" : "offline";
        QString imgPath = result.imagePath.isEmpty() ? m_currentImagePath : result.imagePath;
        DatabaseManager::instance()->insertInferResult(
            result.imageId, modeStr, result.toJson(),
            imgPath, result.modelPath, result.inferTimeMs);
        qDebug() << "[InferenceVM] DB insert done, emit inferDone...";

        // 单张模式：立即 emit inferDone 并重置 m_running
        m_running = false;
        m_batchMode = false;
        emit inferDone(result.inferTimeMs);
        qDebug() << "[InferenceVM] inferDone emitted" << result.inferTimeMs;
        m_inferOfflineCmd->canExecuteChanged();
        m_inferOnlineCmd->canExecuteChanged();
        qDebug() << "[InferenceVM] onInferenceResult EXIT";
    } else {
        // 批量模式：emit batchImageDone 通知 Widget，同时存入数据库
        QString modeStr = (m_mode == Online) ? "online" : "offline";
        QString imgPath = result.imagePath.isEmpty() ? m_currentImagePath : result.imagePath;
        DatabaseManager::instance()->insertInferResult(
            result.imageId, modeStr, result.toJson(),
            imgPath, result.modelPath, result.inferTimeMs);
        emit batchImageDone(result.imagePath, result.inferTimeMs, result.boxes.size());
    }
}

void InferenceViewModel::onInferFinished()
{
    qDebug() << "[InferenceVM] onInferFinished running:" << m_running << "batchMode:" << m_batchMode;
    // 进程结束时重置 m_running，仅在批量模式下 emit inferDone
    // 单张模式：onInferenceResult 已经 emit 过 inferDone，这里只做清理
    // 批量模式：onInferenceResult 只发 batchImageDone，需要这里 emit inferDone 触发下一批
    if (m_running) {
        bool wasBatch = m_batchMode;
        m_running = false;
        m_batchMode = false;
        if (wasBatch) {
            emit inferDone(m_inferTimeMs);
        }
        m_inferOfflineCmd->canExecuteChanged();
        m_inferOnlineCmd->canExecuteChanged();
    }
}

void InferenceViewModel::onServerStatus(bool running, const QString& url)
{
    m_serverRunning = running;
    m_serverUrl = url;
    emit serverStatusChanged(running);
    m_startServerCmd->canExecuteChanged();
    m_stopServerCmd->canExecuteChanged();
    m_inferOnlineCmd->canExecuteChanged();
    emit statusMessage(running ? "推理服务已启动: " + url : "推理服务已停止");
}
