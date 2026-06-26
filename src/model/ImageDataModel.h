#pragma once
#include <QObject>
#include <QString>
#include <QStringList>
#include <QImage>
#include <QPixmap>
#include <QRectF>

/**
 * @brief ImageDataModel - 单张图片及其元数据的封装
 */
struct ImageRecord {
    int     id = -1;
    QString filePath;
    QString datasetName;
    QString createdAt;
};

/**
 * @brief AnnotationRecord - 单个标注框数据
 */
struct AnnotationRecord {
    int     id = -1;
    int     imageId = -1;
    QString label;
    double  x = 0, y = 0, w = 0, h = 0;   // 归一化坐标 [0,1]
    double  confidence = 1.0;
};

class ImageDataModel : public QObject
{
    Q_OBJECT
public:
    explicit ImageDataModel(QObject* parent = nullptr);

    // 加载图片列表（从数据库）
    void loadImages(const QString& dataset = QString());

    // 获取图片列表
    const QList<ImageRecord>& images() const { return m_images; }

    // 导入图片到数据集
    QList<int> importImages(const QStringList& filePaths, const QString& dataset);

    // 删除图片
    bool removeImage(int imageId);

    // 删除所有标注
    bool deleteAllAnnotations();

    // 加载图片像素数据
    QPixmap loadPixmap(const QString& filePath) const;

    // 获取标注
    QList<AnnotationRecord> loadAnnotations(int imageId) const;

    // 保存标注（覆盖该图片所有标注）
    bool saveAnnotations(int imageId, const QList<AnnotationRecord>& annotations);

    // 导出 YOLO 格式标注
    bool exportYOLO(const QString& outputDir, const QStringList& labels) const;

    // 导出 COCO JSON 格式标注
    bool exportCOCO(const QString& outputFile, const QStringList& labels) const;

signals:
    void imagesChanged();
    void errorOccurred(const QString& msg);

private:
    QList<ImageRecord> m_images;
};
