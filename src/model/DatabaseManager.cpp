#include "DatabaseManager.h"
#include <QDir>
#include <QFileInfo>
#include <QDebug>
#include <QSqlRecord>

DatabaseManager* DatabaseManager::s_instance = nullptr;

DatabaseManager* DatabaseManager::instance()
{
    if (!s_instance) {
        s_instance = new DatabaseManager();
        // 数据库存放在 F 盘，避免占用 C 盘空间
        QString defaultDbPath = "F:/AutoLabelSystem/data/autolabel.db";
        s_instance->open(defaultDbPath);
    }
    return s_instance;
}

DatabaseManager::DatabaseManager(QObject* parent) : QObject(parent) {}

bool DatabaseManager::open(const QString& dbPath)
{
    QDir().mkpath(QFileInfo(dbPath).absolutePath());
    m_dbPath = dbPath;
    m_db = QSqlDatabase::addDatabase("QSQLITE", "main_conn");
    m_db.setDatabaseName(dbPath);
    if (!m_db.open()) {
        m_lastError = m_db.lastError().text();
        return false;
    }
    return createTables();
}

void DatabaseManager::close()
{
    if (m_db.isOpen()) m_db.close();
}

bool DatabaseManager::isOpen() const { return m_db.isOpen(); }

bool DatabaseManager::createTables()
{
    QSqlQuery q(m_db);
    QStringList sqls = {
        R"(CREATE TABLE IF NOT EXISTS images (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            file_path TEXT NOT NULL,
            dataset_name TEXT,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP
        ))",
        R"(CREATE TABLE IF NOT EXISTS annotations (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            image_id INTEGER NOT NULL,
            label TEXT NOT NULL,
            x REAL, y REAL, w REAL, h REAL,
            confidence REAL DEFAULT 1.0,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
            FOREIGN KEY(image_id) REFERENCES images(id)
        ))",
        R"(CREATE TABLE IF NOT EXISTS train_tasks (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            task_name TEXT,
            model_type TEXT,
            dataset_path TEXT,
            config_json TEXT,
            status TEXT DEFAULT 'pending',
            progress REAL DEFAULT 0.0,
            model_path TEXT DEFAULT '',
            best_map50 REAL DEFAULT 0.0,
            final_box_loss REAL DEFAULT 0.0,
            final_cls_loss REAL DEFAULT 0.0,
            final_dfl_loss REAL DEFAULT 0.0,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP
        ))",
        R"(CREATE TABLE IF NOT EXISTS infer_results (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            image_id INTEGER,
            image_path TEXT DEFAULT '',
            model_path TEXT DEFAULT '',
            mode TEXT,
            infer_time_ms REAL DEFAULT 0.0,
            results_json TEXT,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP
        ))",
        R"(CREATE TABLE IF NOT EXISTS quantize_tasks (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            task_name TEXT,
            src_model_path TEXT,
            method TEXT,
            config_json TEXT,
            status TEXT DEFAULT 'pending',
            progress REAL DEFAULT 0.0,
            quant_model_path TEXT DEFAULT '',
            size_mb REAL DEFAULT 0.0,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP
        ))",
        R"(CREATE TABLE IF NOT EXISTS model_registry (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            model_name TEXT NOT NULL,
            model_type TEXT DEFAULT 'yolov8',
            model_path TEXT NOT NULL,
            quant_method TEXT DEFAULT 'fp32',
            size_mb REAL DEFAULT 0.0,
            extra_json TEXT DEFAULT '{}',
            registered_at DATETIME DEFAULT CURRENT_TIMESTAMP
        ))",
        R"(CREATE TABLE IF NOT EXISTS dataset_registry (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            dataset_name TEXT NOT NULL,
            dataset_path TEXT NOT NULL,
            yaml_path    TEXT DEFAULT '',
            train_dir    TEXT DEFAULT '',
            valid_dir    TEXT DEFAULT '',
            test_dir     TEXT DEFAULT '',
            num_classes  INTEGER DEFAULT 0,
            class_names  TEXT DEFAULT '[]',
            total_images INTEGER DEFAULT 0,
            notes        TEXT DEFAULT '',
            registered_at DATETIME DEFAULT CURRENT_TIMESTAMP
        ))"
    };
    for (const auto& sql : sqls) {
        if (!q.exec(sql)) {
            m_lastError = q.lastError().text();
            return false;
        }
    }

    // ---- 增量迁移：给 infer_results 补列（旧表可能没有这些字段）----
    QStringList migrations = {
        "ALTER TABLE infer_results ADD COLUMN image_path TEXT DEFAULT ''",
        "ALTER TABLE infer_results ADD COLUMN model_path TEXT DEFAULT ''",
        "ALTER TABLE infer_results ADD COLUMN infer_time_ms REAL DEFAULT 0.0",
        "ALTER TABLE train_tasks ADD COLUMN model_path TEXT DEFAULT ''",
        "ALTER TABLE train_tasks ADD COLUMN best_map50 REAL DEFAULT 0.0",
        "ALTER TABLE train_tasks ADD COLUMN final_box_loss REAL DEFAULT 0.0",
        "ALTER TABLE train_tasks ADD COLUMN final_cls_loss REAL DEFAULT 0.0",
        "ALTER TABLE train_tasks ADD COLUMN final_dfl_loss REAL DEFAULT 0.0",
    };
    for (const auto& sql : migrations) {
        q.exec(sql);  // 如果列已存在会失败，忽略即可
    }

    return true;
}

int DatabaseManager::insertImage(const QString& filePath, const QString& datasetName)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO images(file_path, dataset_name) VALUES(:fp,:ds)");
    q.bindValue(":fp", filePath);
    q.bindValue(":ds", datasetName);
    if (!q.exec()) { m_lastError = q.lastError().text(); return -1; }
    return q.lastInsertId().toInt();
}

bool DatabaseManager::deleteImage(int imageId)
{
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM images WHERE id=:id");
    q.bindValue(":id", imageId);
    return q.exec();
}

QList<QVariantMap> DatabaseManager::queryImages(const QString& dataset)
{
    QSqlQuery q(m_db);
    if (dataset.isEmpty())
        q.exec("SELECT * FROM images ORDER BY created_at DESC");
    else {
        q.prepare("SELECT * FROM images WHERE dataset_name=:ds ORDER BY created_at DESC");
        q.bindValue(":ds", dataset);
        q.exec();
    }
    QList<QVariantMap> result;
    auto rec = q.record();
    while (q.next()) {
        QVariantMap row;
        for (int i = 0; i < rec.count(); ++i)
            row[rec.fieldName(i)] = q.value(i);
        result.append(row);
    }
    return result;
}

int DatabaseManager::insertAnnotation(int imageId, const QString& label,
                                       double x, double y, double w, double h,
                                       double confidence)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO annotations(image_id,label,x,y,w,h,confidence) "
              "VALUES(:img,:lb,:x,:y,:w,:h,:conf)");
    q.bindValue(":img", imageId);
    q.bindValue(":lb", label);
    q.bindValue(":x", x); q.bindValue(":y", y);
    q.bindValue(":w", w); q.bindValue(":h", h);
    q.bindValue(":conf", confidence);
    if (!q.exec()) { m_lastError = q.lastError().text(); return -1; }
    return q.lastInsertId().toInt();
}

bool DatabaseManager::updateAnnotation(int annoId, const QString& label,
                                        double x, double y, double w, double h)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE annotations SET label=:lb,x=:x,y=:y,w=:w,h=:h WHERE id=:id");
    q.bindValue(":lb", label);
    q.bindValue(":x", x); q.bindValue(":y", y);
    q.bindValue(":w", w); q.bindValue(":h", h);
    q.bindValue(":id", annoId);
    return q.exec();
}

bool DatabaseManager::deleteAnnotation(int annoId)
{
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM annotations WHERE id=:id");
    q.bindValue(":id", annoId);
    return q.exec();
}

bool DatabaseManager::deleteAnnotationsByImage(int imageId)
{
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM annotations WHERE image_id=:id");
    q.bindValue(":id", imageId);
    return q.exec();
}

QList<QVariantMap> DatabaseManager::queryAnnotations(int imageId)
{
    QSqlQuery q(m_db);
    q.prepare("SELECT * FROM annotations WHERE image_id=:id");
    q.bindValue(":id", imageId);
    q.exec();
    QList<QVariantMap> result;
    auto rec = q.record();
    while (q.next()) {
        QVariantMap row;
        for (int i = 0; i < rec.count(); ++i)
            row[rec.fieldName(i)] = q.value(i);
        result.append(row);
    }
    return result;
}

int DatabaseManager::insertTrainTask(const QString& taskName, const QString& modelType,
                                      const QString& datasetPath, const QString& configJson)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO train_tasks(task_name,model_type,dataset_path,config_json) "
              "VALUES(:tn,:mt,:dp,:cj)");
    q.bindValue(":tn", taskName); q.bindValue(":mt", modelType);
    q.bindValue(":dp", datasetPath); q.bindValue(":cj", configJson);
    if (!q.exec()) { m_lastError = q.lastError().text(); return -1; }
    return q.lastInsertId().toInt();
}

bool DatabaseManager::updateTrainTaskStatus(int taskId, const QString& status, double progress)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE train_tasks SET status=:st,progress=:pg WHERE id=:id");
    q.bindValue(":st", status); q.bindValue(":pg", progress);
    q.bindValue(":id", taskId);
    return q.exec();
}

bool DatabaseManager::updateTrainTaskResult(int taskId, const QString& modelPath,
                                             double bestMap50, double finalBoxLoss,
                                             double finalClsLoss, double finalDflLoss)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE train_tasks SET model_path=:mp,best_map50=:bm,"
              "final_box_loss=:fb,final_cls_loss=:fc,final_dfl_loss=:fd WHERE id=:id");
    q.bindValue(":mp", modelPath);
    q.bindValue(":bm", bestMap50);
    q.bindValue(":fb", finalBoxLoss);
    q.bindValue(":fc", finalClsLoss);
    q.bindValue(":fd", finalDflLoss);
    q.bindValue(":id", taskId);
    return q.exec();
}

QList<QVariantMap> DatabaseManager::queryTrainTaskById(int taskId)
{
    QSqlQuery q(m_db);
    q.prepare("SELECT * FROM train_tasks WHERE id=:id");
    q.bindValue(":id", taskId);
    q.exec();
    QList<QVariantMap> result;
    auto rec = q.record();
    while (q.next()) {
        QVariantMap row;
        for (int i = 0; i < rec.count(); ++i)
            row[rec.fieldName(i)] = q.value(i);
        result.append(row);
    }
    return result;
}

QList<QVariantMap> DatabaseManager::queryTrainTasks()
{
    QSqlQuery q(m_db);
    q.exec("SELECT * FROM train_tasks ORDER BY created_at DESC");
    QList<QVariantMap> result;
    auto rec = q.record();
    while (q.next()) {
        QVariantMap row;
        for (int i = 0; i < rec.count(); ++i)
            row[rec.fieldName(i)] = q.value(i);
        result.append(row);
    }
    return result;
}

int DatabaseManager::insertInferResult(int imageId, const QString& mode,
                                        const QString& resultsJson,
                                        const QString& imagePath,
                                        const QString& modelPath,
                                        double inferTimeMs)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO infer_results(image_id,mode,results_json,image_path,model_path,infer_time_ms) "
              "VALUES(:img,:md,:rj,:ip,:mp,:tm)");
    q.bindValue(":img", imageId); q.bindValue(":md", mode);
    q.bindValue(":rj", resultsJson);
    q.bindValue(":ip", imagePath);
    q.bindValue(":mp", modelPath);
    q.bindValue(":tm", inferTimeMs);
    if (!q.exec()) { m_lastError = q.lastError().text(); return -1; }
    return q.lastInsertId().toInt();
}

QList<QVariantMap> DatabaseManager::queryInferResults(int imageId)
{
    QSqlQuery q(m_db);
    q.prepare("SELECT * FROM infer_results WHERE image_id=:id ORDER BY created_at DESC");
    q.bindValue(":id", imageId);
    q.exec();
    QList<QVariantMap> result;
    auto rec = q.record();
    while (q.next()) {
        QVariantMap row;
        for (int i = 0; i < rec.count(); ++i)
            row[rec.fieldName(i)] = q.value(i);
        result.append(row);
    }
    return result;
}

QList<QVariantMap> DatabaseManager::queryInferResultById(int resultId)
{
    QSqlQuery q(m_db);
    q.prepare("SELECT * FROM infer_results WHERE id=:id");
    q.bindValue(":id", resultId);
    q.exec();
    QList<QVariantMap> result;
    auto rec = q.record();
    while (q.next()) {
        QVariantMap row;
        for (int i = 0; i < rec.count(); ++i)
            row[rec.fieldName(i)] = q.value(i);
        result.append(row);
    }
    return result;
}

QList<QVariantMap> DatabaseManager::queryAllInferResults()
{
    QSqlQuery q(m_db);
    q.exec("SELECT * FROM infer_results ORDER BY created_at DESC");
    QList<QVariantMap> result;
    auto rec = q.record();
    while (q.next()) {
        QVariantMap row;
        for (int i = 0; i < rec.count(); ++i)
            row[rec.fieldName(i)] = q.value(i);
        result.append(row);
    }
    return result;
}

bool DatabaseManager::deleteInferResult(int resultId)
{
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM infer_results WHERE id=:id");
    q.bindValue(":id", resultId);
    return q.exec();
}

QString DatabaseManager::lastError() const { return m_lastError; }

// ============================================================
//  量化任务
// ============================================================
int DatabaseManager::insertQuantTask(const QString& taskName,
                                     const QString& srcModelPath,
                                     const QString& method,
                                     const QString& configJson)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO quantize_tasks(task_name,src_model_path,method,config_json) "
              "VALUES(:tn,:sm,:mt,:cj)");
    q.bindValue(":tn", taskName);
    q.bindValue(":sm", srcModelPath);
    q.bindValue(":mt", method);
    q.bindValue(":cj", configJson);
    if (!q.exec()) { m_lastError = q.lastError().text(); return -1; }
    return q.lastInsertId().toInt();
}

bool DatabaseManager::updateQuantTaskStatus(int taskId, const QString& status,
                                            double progress,
                                            const QString& quantModelPath,
                                            double sizeMb)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE quantize_tasks SET status=:st,progress=:pg,"
              "quant_model_path=:qp,size_mb=:sm WHERE id=:id");
    q.bindValue(":st", status);
    q.bindValue(":pg", progress);
    q.bindValue(":qp", quantModelPath);
    q.bindValue(":sm", sizeMb);
    q.bindValue(":id", taskId);
    return q.exec();
}

QList<QVariantMap> DatabaseManager::queryQuantTasks()
{
    QSqlQuery q(m_db);
    q.exec("SELECT * FROM quantize_tasks ORDER BY created_at DESC");
    QList<QVariantMap> result;
    auto rec = q.record();
    while (q.next()) {
        QVariantMap row;
        for (int i = 0; i < rec.count(); ++i)
            row[rec.fieldName(i)] = q.value(i);
        result.append(row);
    }
    return result;
}

// ============================================================
//  模型注册表
// ============================================================
int DatabaseManager::insertModelRegistry(const QString& modelName,
                                         const QString& modelType,
                                         const QString& modelPath,
                                         const QString& quantMethod,
                                         double sizeMb,
                                         const QString& extra)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO model_registry"
              "(model_name,model_type,model_path,quant_method,size_mb,extra_json) "
              "VALUES(:mn,:mt,:mp,:qm,:sm,:ex)");
    q.bindValue(":mn", modelName);
    q.bindValue(":mt", modelType);
    q.bindValue(":mp", modelPath);
    q.bindValue(":qm", quantMethod);
    q.bindValue(":sm", sizeMb);
    q.bindValue(":ex", extra.isEmpty() ? "{}" : extra);
    if (!q.exec()) { m_lastError = q.lastError().text(); return -1; }
    return q.lastInsertId().toInt();
}

QList<QVariantMap> DatabaseManager::queryModelRegistry(const QString& quantMethod)
{
    if (!m_db.isOpen()) {
        m_lastError = "数据库未打开";
        return {};
    }
    QSqlQuery q(m_db);
    if (quantMethod.isEmpty())
        q.exec("SELECT * FROM model_registry ORDER BY registered_at DESC");
    else {
        q.prepare("SELECT * FROM model_registry WHERE quant_method=:qm ORDER BY registered_at DESC");
        q.bindValue(":qm", quantMethod);
        q.exec();
    }
    if (!q.isActive()) {
        m_lastError = q.lastError().text();
        return {};
    }
    QList<QVariantMap> result;
    auto rec = q.record();
    if (!rec.isEmpty()) {
        while (q.next()) {
            QVariantMap row;
            for (int i = 0; i < rec.count(); ++i)
                row[rec.fieldName(i)] = q.value(i);
            result.append(row);
        }
    }
    return result;
}

bool DatabaseManager::deleteModelRegistry(int registryId)
{
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM model_registry WHERE id=:id");
    q.bindValue(":id", registryId);
    return q.exec();
}

// ============================================================
//  数据集注册表
// ============================================================
int DatabaseManager::insertDatasetRegistry(const QString& datasetName,
                                           const QString& datasetPath,
                                           const QString& yamlPath,
                                           const QString& trainDir,
                                           const QString& validDir,
                                           const QString& testDir,
                                           int numClasses,
                                           const QString& classNamesJson,
                                           int totalImages,
                                           const QString& notes)
{
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO dataset_registry"
              "(dataset_name,dataset_path,yaml_path,train_dir,valid_dir,test_dir,"
              " num_classes,class_names,total_images,notes) "
              "VALUES(:dn,:dp,:yp,:tr,:vl,:te,:nc,:cn,:ti,:nt)");
    q.bindValue(":dn", datasetName);
    q.bindValue(":dp", datasetPath);
    q.bindValue(":yp", yamlPath);
    q.bindValue(":tr", trainDir);
    q.bindValue(":vl", validDir);
    q.bindValue(":te", testDir);
    q.bindValue(":nc", numClasses);
    q.bindValue(":cn", classNamesJson);
    q.bindValue(":ti", totalImages);
    q.bindValue(":nt", notes);
    if (!q.exec()) { m_lastError = q.lastError().text(); return -1; }
    return q.lastInsertId().toInt();
}

QList<QVariantMap> DatabaseManager::queryDatasetRegistry()
{
    if (!m_db.isOpen()) {
        m_lastError = "数据库未打开";
        return {};
    }
    QSqlQuery q(m_db);
    if (!q.exec("SELECT * FROM dataset_registry ORDER BY registered_at DESC")) {
        m_lastError = q.lastError().text();
        return {};
    }
    QList<QVariantMap> result;
    auto rec = q.record();
    if (!rec.isEmpty()) {
        while (q.next()) {
            QVariantMap row;
            for (int i = 0; i < rec.count(); ++i)
                row[rec.fieldName(i)] = q.value(i);
            result.append(row);
        }
    }
    return result;
}

bool DatabaseManager::deleteDatasetRegistry(int datasetId)
{
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM dataset_registry WHERE id=:id");
    q.bindValue(":id", datasetId);
    return q.exec();
}
