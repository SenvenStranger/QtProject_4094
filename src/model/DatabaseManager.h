#pragma once
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlQuery>
#include <QtSql/QSqlError>
#include <QObject>
#include <QList>
#include <QVariantMap>

/**
 * @brief DatabaseManager - 单例数据库管理器
 *
 * 负责 SQLite 数据库的初始化、建表，以及所有 CRUD 操作。
 * 表结构：
 *   images        - 图片记录
 *   annotations   - 标注记录
 *   train_tasks   - 训练任务
 *   infer_results - 推理结果
 */
class DatabaseManager : public QObject
{
    Q_OBJECT
public:
    static DatabaseManager* instance();

    bool open(const QString& dbPath);
    void close();
    bool isOpen() const;
    QString currentDbPath() const { return m_dbPath; }

    // ---- 图片 ----
    int  insertImage(const QString& filePath, const QString& datasetName);
    bool deleteImage(int imageId);
    QList<QVariantMap> queryImages(const QString& dataset = QString());

    // ---- 标注 ----
    int  insertAnnotation(int imageId, const QString& label,
                          double x, double y, double w, double h,
                          double confidence = 1.0);
    bool updateAnnotation(int annoId, const QString& label,
                          double x, double y, double w, double h);
    bool deleteAnnotation(int annoId);
    bool deleteAnnotationsByImage(int imageId);
    QList<QVariantMap> queryAnnotations(int imageId);

    // ---- 训练任务 ----
    int  insertTrainTask(const QString& taskName, const QString& modelType,
                         const QString& datasetPath, const QString& configJson);
    bool updateTrainTaskStatus(int taskId, const QString& status, double progress = 0.0);
    bool updateTrainTaskResult(int taskId, const QString& modelPath,
                               double bestMap50, double finalBoxLoss,
                               double finalClsLoss, double finalDflLoss);
    QList<QVariantMap> queryTrainTasks();
    QList<QVariantMap> queryTrainTaskById(int taskId);

    // ---- 推理结果 ----
    int  insertInferResult(int imageId, const QString& mode,
                           const QString& resultsJson,
                           const QString& imagePath = QString(),
                           const QString& modelPath = QString(),
                           double inferTimeMs = 0.0);
    QList<QVariantMap> queryInferResults(int imageId);
    QList<QVariantMap> queryInferResultById(int resultId);  // 按 infer_results 主键查询
    QList<QVariantMap> queryAllInferResults();  // 查全部推理历史（可视化用）
    bool deleteInferResult(int resultId);

    // ---- 量化任务 ----
    int  insertQuantTask(const QString& taskName, const QString& srcModelPath,
                         const QString& method, const QString& configJson);
    bool updateQuantTaskStatus(int taskId, const QString& status,
                               double progress,
                               const QString& quantModelPath = QString(),
                               double sizeMb = 0.0);
    QList<QVariantMap> queryQuantTasks();

    // ---- 模型注册表（量化/训练完成后写入，推理时读取）----
    int  insertModelRegistry(const QString& modelName, const QString& modelType,
                             const QString& modelPath, const QString& quantMethod,
                             double sizeMb, const QString& extra = QString());
    QList<QVariantMap> queryModelRegistry(const QString& quantMethod = QString());
    bool deleteModelRegistry(int registryId);

    // ---- 数据集注册表（训练/量化时选择数据集用）----
    int  insertDatasetRegistry(const QString& datasetName,
                               const QString& datasetPath,
                               const QString& yamlPath    = QString(),
                               const QString& trainDir    = QString(),
                               const QString& validDir    = QString(),
                               const QString& testDir     = QString(),
                               int            numClasses  = 0,
                               const QString& classNamesJson = "[]",
                               int            totalImages = 0,
                               const QString& notes       = QString());
    QList<QVariantMap> queryDatasetRegistry();
    bool deleteDatasetRegistry(int datasetId);

    QString lastError() const;

private:
    explicit DatabaseManager(QObject* parent = nullptr);
    bool createTables();

    QSqlDatabase m_db;
    QString      m_lastError;
    QString      m_dbPath;

    static DatabaseManager* s_instance;
};
