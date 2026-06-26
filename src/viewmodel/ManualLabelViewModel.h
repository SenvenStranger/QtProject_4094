#pragma once
#include "BaseViewModel.h"
#include "AnnotationModel.h"
#include <QVariantMap>
#include <QStringList>

/**
 * @brief ManualLabelViewModel - 手工标注页面的 ViewModel
 *
 * 功能：
 *  - 从指定目录加载图片列表（纯文件系统，不入数据库）
 *  - 标注框保存为与图片同目录、同名的 YOLO txt 文件
 *  - 管理标签列表（类别名），同步写 classes.txt
 *  - 支持上一张/下一张翻页
 *  - 支持汇总导出 YOLO txt 格式标注到指定目录
 */
class ManualLabelViewModel : public BaseViewModel
{
    Q_OBJECT
public:
    explicit ManualLabelViewModel(QObject* parent = nullptr);

    // ── 图片列表 ──────────────────────────────────────────────
    const QList<QVariantMap>& imageList()    const { return m_imageList; }
    int   currentIndex()                     const { return m_currentIndex; }
    QString currentImagePath()               const;
    int   currentImageId()                   const;
    int   totalImages()                      const { return m_imageList.size(); }

    // ── 标注 ──────────────────────────────────────────────────
    const QList<DetectionBox>& currentBoxes() const { return m_model.currentBoxes(); }
    QStringList labels()                      const { return m_model.labels(); }
    bool isDirty()                            const { return m_model.isDirty(); }

    // ── 数据集名 ──────────────────────────────────────────────
    QString datasetName() const { return m_datasetName; }

    // Commands
    Command* loadDirCmd()     { return m_loadDirCmd; }
    Command* prevImageCmd()   { return m_prevImageCmd; }
    Command* nextImageCmd()   { return m_nextImageCmd; }
    Command* saveCmd()        { return m_saveCmd; }
    Command* addLabelCmd()    { return m_addLabelCmd; }
    Command* deleteLabelCmd() { return m_deleteLabelCmd; }
    Command* exportYoloCmd()  { return m_exportYoloCmd; }

public slots:
    void loadDirectory(const QString& dir, const QString& datasetName = QString());
    void gotoImage(int index);
    void prevImage();
    void nextImage();
    void addBox(const DetectionBox& box);
    void updateBox(int index, const DetectionBox& box);
    void removeBox(int index);
    void clearBoxes();
    void setCurrentLabel(const QString& label);
    void addLabel(const QString& label);
    void removeLabel(const QString& label);
    void saveCurrentAnnotations();
    void exportYoloFormat(const QString& outputDir);
    QString currentLabel() const { return m_currentLabel; }

signals:
    void imageListChanged();
    void currentImageChanged(const QString& path, int imageId);
    void boxesChanged();
    void labelsChanged();
    void saveSuccess();
    void exportSuccess(const QString& dir);

private:
    void loadAnnotationsForCurrent();

    AnnotationModel     m_model;
    QList<QVariantMap>  m_imageList;
    int                 m_currentIndex = -1;
    QString             m_currentLabel;
    QString             m_datasetName;
    QString             m_currentDir;   // 当前加载的图片目录

    Command* m_loadDirCmd     = nullptr;
    Command* m_prevImageCmd   = nullptr;
    Command* m_nextImageCmd   = nullptr;
    Command* m_saveCmd        = nullptr;
    Command* m_addLabelCmd    = nullptr;
    Command* m_deleteLabelCmd = nullptr;
    Command* m_exportYoloCmd  = nullptr;
};
