#include "PythonBridge.h"
#include "Logger.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDir>
#include <QCoreApplication>
#include <QProcessEnvironment>
#include <QRegularExpression>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

// 为所有 QProcess 设置 CREATE_NO_WINDOW 标志，防止 Windows 弹出"程序已停止工作"对话框
// 同时设置 SEM_NOGPFAULTERRORBOX 禁止 GPU/C 扩展崩溃时的 Windows Error Reporting 弹窗
static void setNoWindow(QProcess* proc)
{
#ifdef Q_OS_WIN
    // CREATE_NO_WINDOW: 防止子进程弹控制台窗口
    proc->setCreateProcessArgumentsModifier(
        [](QProcess::CreateProcessArguments* args) {
            args->flags |= CREATE_NO_WINDOW;
        });
#else
    Q_UNUSED(proc);
#endif
}

PythonBridge* PythonBridge::s_instance = nullptr;

PythonBridge* PythonBridge::instance()
{
    if (!s_instance) s_instance = new PythonBridge();
    return s_instance;
}

PythonBridge::PythonBridge(QObject* parent) : QObject(parent)
{
    // 使用 conda yolo15 环境的 Python
    m_pythonExe = "F:/tools/Anaconda/Anaconda_envs/envs/yolo15/python.exe";
}

PythonBridge::~PythonBridge()
{
    // 安全销毁所有子进程，防止僵尸进程
    auto safeKill = [](QProcess*& proc) {
        if (!proc) return;
        proc->disconnect();
        if (proc->state() != QProcess::NotRunning) {
            proc->kill();
            proc->waitForFinished(3000);
        }
        delete proc;
        proc = nullptr;
    };
    safeKill(m_inferProc);
    safeKill(m_trainProc);
    safeKill(m_serverProc);
    safeKill(m_quantProc);
}

// 过滤 ANSI 转义序列 (颜色/格式码)
// 匹配 \x1b[...m 或 [...m (ESC可能被分割)
static QString stripAnsi(const QString& input)
{
    static QRegularExpression ansiRegex(R"(\x1b?\[[0-9;]*[a-zA-Z])");
    QString result = input;
    return result.replace(ansiRegex, "");
}

// 尝试 UTF-8 解码，失败则用系统编码（Windows GBK）
static QString decodeOutput(const QByteArray& data)
{
    QString s = QString::fromUtf8(data);
    if (s.contains(QChar(0xFFFD))) {  // UTF-8 替换字符
        s = QString::fromLocal8Bit(data);
    }
    return stripAnsi(s);
}

void PythonBridge::setPythonExe(const QString& exe) { m_pythonExe = exe; }

QString PythonBridge::scriptDir() const
{
    return QDir(QCoreApplication::applicationDirPath()).absoluteFilePath("../../python");
}

// ---- 离线推理 ----
void PythonBridge::inferImage(const QString& imagePath, const QString& modelPath, int imageId)
{
    m_pendingImageId = imageId;
    // 安全销毁旧进程：先断开信号防止漂移，再等进程退出，最后直接 delete
    if (m_inferProc) {
        m_inferProc->disconnect(this);  // 断开所有信号连接，防止旧信号触发到新进程
        if (m_inferProc->state() != QProcess::NotRunning) {
            m_inferProc->kill();
            m_inferProc->waitForFinished(3000);  // 最多等 3 秒让进程退出
        }
        delete m_inferProc;
        m_inferProc = nullptr;
    }
    m_inferProc = new QProcess(this);
    setNoWindow(m_inferProc);
    connect(m_inferProc, &QProcess::readyReadStandardOutput, this, &PythonBridge::onInferOutput);
    connect(m_inferProc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, &PythonBridge::onInferFinished);

    // 设置环境变量：强制 Python 使用 UTF-8 编码 + 禁止 YOLO 联网
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("PYTHONIOENCODING", "utf-8");
    env.insert("PYTHONUTF8", "1");
    env.insert("YOLO_OFFLINE", "1");
    m_inferProc->setProcessEnvironment(env);

    // MergedChannels: 在 Windows 上 SeparateChannels 有时会导致数据丢失
    // YOLO 警告和 JSON 数据混在 stdout 中，但 JSON 行以 '{' 开头可以被正确解析
    m_inferProc->setProcessChannelMode(QProcess::MergedChannels);

    QStringList args = {
        scriptDir() + "/inference/infer_offline.py",
        "--image",  imagePath,
        "--model",  modelPath,
        "--image_id", QString::number(imageId)
    };
    m_inferProc->start(m_pythonExe, args);

    Logger::info("PythonBridge: infer " + imagePath);
}

void PythonBridge::onInferOutput()
{
    auto* proc = qobject_cast<QProcess*>(sender());
    if (!proc) return;
    while (proc->canReadLine()) {
        QByteArray line = proc->readLine().trimmed();
        if (line.isEmpty()) continue;
        qDebug() << "[PythonBridge] infer stdout:" << line;
        auto doc = QJsonDocument::fromJson(line);
        if (!doc.isObject()) continue;
        auto obj = doc.object();
        QString type = obj["type"].toString();
        if (type == "infer_progress") {
            double  p    = obj["progress"].toDouble();
            QString step = obj["step"].toString();
            QString msg  = obj["msg"].toString();
            emit inferenceProgress(p, step, msg);
        } else if (type == "infer_result") {
            qDebug() << "[PythonBridge] parsing infer_result JSON...";
            InferenceResult r = InferenceResult::fromJson(QString::fromUtf8(line));
            qDebug() << "[PythonBridge] parsed OK, boxes:" << r.boxes.size()
                     << "imageId:" << r.imageId;
            emit inferenceResult(r.imageId >= 0 ? r.imageId : m_pendingImageId, r);
            qDebug() << "[PythonBridge] inferenceResult emitted OK";
        } else if (type == "error") {
            // Python 脚本报告错误（模型不存在、无图片等），立即通知
            emit errorOccurred("[推理] " + obj["msg"].toString());
            Logger::error("PythonBridge infer script error: " + obj["msg"].toString());
        }
    }
}

void PythonBridge::onInferFinished(int code, QProcess::ExitStatus status)
{
    qDebug() << "[PythonBridge] onInferFinished code:" << code
             << "status:" << (status == QProcess::NormalExit ? "NormalExit" : "CrashExit");
    // 使用 sender() 获取真正的进程对象，避免竞态条件下 m_inferProc 已被替换
    auto* proc = qobject_cast<QProcess*>(sender());
    if (code != 0 || status != QProcess::NormalExit) {
        QString errOutput;
        if (proc) {
            errOutput = decodeOutput(proc->readAllStandardError());
            if (errOutput.isEmpty())
                errOutput = decodeOutput(proc->readAllStandardOutput());
        }
        if (errOutput.isEmpty())
            errOutput = QString("exit code %1, status=%2").arg(code).arg(status == QProcess::CrashExit ? "crashed" : "normal");
        emit errorOccurred("推理失败 (" + errOutput + ")");
        Logger::error("PythonBridge infer error: " + errOutput);
    }
    // 通知 ViewModel 进程已结束（重置 m_running）
    emit inferenceFinished();
}

// ---- 训练 ----
void PythonBridge::startTrain(const QString& datasetPath, const QString& modelType,
                               const QString& configJson, int taskId,
                               const QString& trainDir, const QString& valDir)
{
    // 安全销毁旧进程
    if (m_trainProc) {
        m_trainProc->disconnect(this);
        if (m_trainProc->state() != QProcess::NotRunning) {
            m_trainProc->kill();
            m_trainProc->waitForFinished(3000);
        }
        delete m_trainProc;
        m_trainProc = nullptr;
    }
    m_trainProc = new QProcess(this);
    setNoWindow(m_trainProc);
    connect(m_trainProc, &QProcess::readyReadStandardOutput, this, &PythonBridge::onTrainOutput);
    connect(m_trainProc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &PythonBridge::onTrainFinishedSlot);

    // 设置环境变量：强制 Python 使用 UTF-8 编码
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("PYTHONIOENCODING", "utf-8");
    env.insert("PYTHONUTF8", "1");
    env.insert("YOLO_OFFLINE", "1");
    m_trainProc->setProcessEnvironment(env);

    QStringList args = {
        scriptDir() + "/train/train.py",
        "--dataset", datasetPath,
        "--model",   modelType,
        "--config",  configJson,
        "--task_id", QString::number(taskId)
    };
    // 若用户指定了训练集/验证集路径，则追加参数
    if (!trainDir.isEmpty())
        args << "--train_dir" << trainDir;
    if (!valDir.isEmpty())
        args << "--val_dir" << valDir;
    m_trainProc->start(m_pythonExe, args);
    Logger::info("PythonBridge: start training " + modelType);
}

void PythonBridge::stopTrain()
{
    if (m_trainProc) m_trainProc->kill();
}

void PythonBridge::onTrainOutput()
{
    auto* proc = qobject_cast<QProcess*>(sender());
    if (!proc) return;
    while (proc->canReadLine()) {
        QByteArray line = proc->readLine().trimmed();
        auto doc = QJsonDocument::fromJson(line);
        if (!doc.isObject()) {
            emit trainProgress(-1, decodeOutput(line));
            continue;
        }
        auto obj = doc.object();
        QString type = obj["type"].toString();
        if (type == "train_progress") {
            int ep    = obj["epoch"].toInt();
            int total = obj["total"].toInt();
            double p  = total > 0 ? (double)ep / total : 0;
            // 格式化文本供日志显示，原始 JSON 行供图表解析（两者拼接）
            QString display = QString("Epoch %1/%2  loss=%3  box=%4  cls=%5  dfl=%6  mAP50=%7")
                .arg(ep).arg(total)
                .arg(obj["loss"].toDouble(), 0, 'f', 4)
                .arg(obj["box_loss"].toDouble(), 0, 'f', 4)
                .arg(obj["cls_loss"].toDouble(), 0, 'f', 4)
                .arg(obj["dfl_loss"].toDouble(), 0, 'f', 4)
                .arg(obj["mAP50"].toDouble(), 0, 'f', 4);
            // 附加原始 JSON 行，TrainWidget 用正则解析图表数据点
            QString rawJson = QString::fromUtf8(line);
            QString log = display + "\n" + rawJson;
            emit trainProgress(p, log);
        } else if (type == "train_done") {
            // 缓存训练完成结果，等进程退出后 emit
            m_trainDoneReceived     = true;
            m_trainDoneSuccess      = obj["success"].toBool();
            m_trainDonePath         = obj["model_path"].toString();
            m_trainDoneBestMap50    = obj["best_mAP50"].toDouble();
            m_trainDoneFinalBoxLoss = obj["final_box_loss"].toDouble();
            m_trainDoneFinalClsLoss = obj["final_cls_loss"].toDouble();
            m_trainDoneFinalDflLoss = obj["final_dfl_loss"].toDouble();
        }
    }
}

void PythonBridge::onTrainFinishedSlot(int code, QProcess::ExitStatus status)
{
    Q_UNUSED(status);
    bool    success        = m_trainDoneReceived ? m_trainDoneSuccess  : (code == 0);
    QString modelPath      = m_trainDoneReceived ? m_trainDonePath     : QString();
    double  bestMap50      = m_trainDoneReceived ? m_trainDoneBestMap50    : 0.0;
    double  finalBoxLoss   = m_trainDoneReceived ? m_trainDoneFinalBoxLoss : 0.0;
    double  finalClsLoss   = m_trainDoneReceived ? m_trainDoneFinalClsLoss : 0.0;
    double  finalDflLoss   = m_trainDoneReceived ? m_trainDoneFinalDflLoss : 0.0;

    // 若未收到 train_done JSON，尝试从 stdout 最后一行解析 model_path
    if (modelPath.isEmpty() && m_trainProc) {
        QByteArray out = m_trainProc->readAllStandardOutput();
        if (!out.isEmpty()) {
            auto lines = out.split('\n');
            for (int i = lines.size() - 1; i >= 0; --i) {
                auto doc = QJsonDocument::fromJson(lines[i].trimmed());
                if (doc.isObject() && doc.object()["type"].toString() == "train_done") {
                    modelPath = doc.object()["model_path"].toString();
                    bestMap50    = doc.object()["best_mAP50"].toDouble(bestMap50);
                    finalBoxLoss = doc.object()["final_box_loss"].toDouble(finalBoxLoss);
                    finalClsLoss = doc.object()["final_cls_loss"].toDouble(finalClsLoss);
                    finalDflLoss = doc.object()["final_dfl_loss"].toDouble(finalDflLoss);
                    break;
                }
            }
        }
    }

    // 重置缓存
    m_trainDoneReceived = false;
    m_trainDoneSuccess  = false;
    m_trainDonePath.clear();
    m_trainDoneBestMap50    = 0.0;
    m_trainDoneFinalBoxLoss = 0.0;
    m_trainDoneFinalClsLoss = 0.0;
    m_trainDoneFinalDflLoss = 0.0;

    emit trainFinished(success, modelPath, bestMap50, finalBoxLoss, finalClsLoss, finalDflLoss);
}

// ---- 在线服务 ----
void PythonBridge::startInferenceServer(const QString& modelPath, int port)
{
    // 安全销毁旧进程
    if (m_serverProc) {
        m_serverProc->disconnect(this);
        if (m_serverProc->state() != QProcess::NotRunning) {
            m_serverProc->kill();
            m_serverProc->waitForFinished(3000);
        }
        delete m_serverProc;
        m_serverProc = nullptr;
    }
    m_serverProc = new QProcess(this);
    setNoWindow(m_serverProc);
    connect(m_serverProc, &QProcess::readyReadStandardOutput, this, &PythonBridge::onServerOutput);
    connect(m_serverProc, &QProcess::readyReadStandardError, this, &PythonBridge::onServerOutput);

    QStringList args = {
        scriptDir() + "/server/server.py",
        "--model", modelPath,
        "--port",  QString::number(port)
    };
    m_serverProc->start(m_pythonExe, args);
    Logger::info("PythonBridge: starting inference server on port " + QString::number(port));
}

void PythonBridge::stopInferenceServer()
{
    if (m_serverProc) {
        m_serverProc->kill();
        emit serverStatusChanged(false, "");
    }
}

void PythonBridge::onServerOutput()
{
    auto* proc = qobject_cast<QProcess*>(sender());
    if (!proc) return;
    while (proc->canReadLine()) {
        QByteArray line = proc->readLine().trimmed();
        auto doc = QJsonDocument::fromJson(line);
        if (doc.isObject()) {
            auto obj = doc.object();
            if (obj["type"].toString() == "server_ready") {
                emit serverStatusChanged(true, obj["url"].toString());
            }
        }
        Logger::info("[Server] " + QString::fromUtf8(line));
    }
}

// ---- 量化 ----
void PythonBridge::startQuantize(const QString& modelPath, const QString& method,
                                  const QString& dataPath, int imgsz, int batch,
                                  int taskId, const QString& outputDir)
{
    // 安全销毁旧进程
    if (m_quantProc) {
        m_quantProc->disconnect(this);
        if (m_quantProc->state() != QProcess::NotRunning) {
            m_quantProc->kill();
            m_quantProc->waitForFinished(3000);
        }
        delete m_quantProc;
        m_quantProc = nullptr;
    }
    m_pendingQuantTaskId = taskId;
    m_pendingQuantMethod = method;

    m_quantProc = new QProcess(this);
    setNoWindow(m_quantProc);
    // MergedChannels: stderr 合并到 stdout，确保 Python traceback 能被 onQuantOutput 捕获
    m_quantProc->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_quantProc, &QProcess::readyReadStandardOutput, this, &PythonBridge::onQuantOutput);
    connect(m_quantProc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &PythonBridge::onQuantFinishedSlot);

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("PYTHONIOENCODING", "utf-8");
    env.insert("PYTHONUTF8", "1");
    env.insert("YOLO_OFFLINE", "1");
    m_quantProc->setProcessEnvironment(env);

    QStringList args = {
        scriptDir() + "/quantize/quantize.py",
        "--model",   modelPath,
        "--method",  method,
        "--imgsz",   QString::number(imgsz),
        "--batch",   QString::number(batch),
        "--task_id", QString::number(taskId),
        "--output",  outputDir,
    };
    if (!dataPath.isEmpty()) {
        args << "--data" << dataPath;
    }
    m_quantProc->start(m_pythonExe, args);
    Logger::info("PythonBridge: start quantize method=" + method);
}

void PythonBridge::stopQuantize()
{
    if (m_quantProc) m_quantProc->kill();
}

void PythonBridge::onQuantOutput()
{
    auto* proc = qobject_cast<QProcess*>(sender());
    if (!proc) return;
    while (proc->canReadLine()) {
        QByteArray line = proc->readLine().trimmed();
        auto doc = QJsonDocument::fromJson(line);
        if (!doc.isObject()) {
            // 非 JSON 行直接打印到日志（Python 普通输出）
            Logger::info("[Quant] " + decodeOutput(line));
            continue;
        }
        auto obj  = doc.object();
        QString t = obj["type"].toString();
        if (t == "quant_progress") {
            double   p    = obj["progress"].toDouble();
            QString  step = obj["step"].toString();
            QString  msg  = obj["msg"].toString();
            emit quantProgress(p, step, msg);
        } else if (t == "quant_done") {
            // 缓存结果，等进程退出后在 onQuantFinishedSlot 里 emit
            m_quantDoneReceived = true;
            m_quantDoneSuccess  = obj["success"].toBool();
            m_quantDonePath     = obj["quant_model_path"].toString();
            m_quantDoneSizeMb   = obj["size_mb"].toDouble();
            if (!obj["method"].toString().isEmpty())
                m_pendingQuantMethod = obj["method"].toString();
            if (obj.contains("task_id"))
                m_pendingQuantTaskId = obj["task_id"].toInt(m_pendingQuantTaskId);
        } else if (t == "error") {
            emit errorOccurred("[量化] " + obj["msg"].toString());
        }
    }
}

void PythonBridge::onQuantFinishedSlot(int code, QProcess::ExitStatus status)
{
    auto* proc = qobject_cast<QProcess*>(sender());
    bool    success        = m_quantDoneReceived ? m_quantDoneSuccess  : (code == 0);
    QString quantModelPath = m_quantDoneReceived ? m_quantDonePath     : QString();
    double  sizeMb         = m_quantDoneReceived ? m_quantDoneSizeMb   : 0.0;
    QString method         = m_pendingQuantMethod;
    int     taskId         = m_pendingQuantTaskId;

    // 进程异常退出且未收到 quant_done JSON 时，读取残留输出作为错误信息
    if (!success && proc) {
        QByteArray remaining = proc->readAll();
        if (!remaining.isEmpty()) {
            QString errOutput = decodeOutput(remaining);
            Logger::error("PythonBridge quant stderr: " + errOutput);
            emit errorOccurred("[量化] " + errOutput.left(500));
        }
    }
    if (code != 0 || status != QProcess::NormalExit) {
        if (!success)
            emit errorOccurred(QString("[量化] 进程异常退出 code=%1").arg(code));
        Logger::error(QString("PythonBridge: quant abnormal exit code=%1 status=%2")
                      .arg(code).arg(status == QProcess::CrashExit ? "crashed" : "normal"));
    }

    // 重置缓存
    m_quantDoneReceived = false;
    m_quantDoneSuccess  = false;
    m_quantDonePath.clear();
    m_quantDoneSizeMb   = 0.0;

    emit quantFinished(success, quantModelPath, sizeMb, method, taskId);
    Logger::info(QString("PythonBridge: quant finished success=%1 path=%2")
                 .arg(success).arg(quantModelPath));
}
