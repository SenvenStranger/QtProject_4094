#pragma once
#include <QWidget>
#include <QPixmap>
#include <QImage>
#include <QRectF>
#include <QList>
#include <QStringList>
#include <QAtomicInt>
#include <QFutureWatcher>
#include <QtConcurrent>
#include "AnnotationModel.h"

/**
 * @brief ImageCanvas - 图像标注画布
 *
 * 支持：
 *  - 显示图片（自适应缩放，异步加载）
 *  - 绘制/选中/拖拽/删除标注框
 *  - 鼠标拖拽新建框
 *  - 键盘 Delete 删除选中框
 */
class ImageCanvas : public QWidget
{
    Q_OBJECT
public:
    enum Mode { View, Draw, Edit };

    explicit ImageCanvas(QWidget* parent = nullptr);
    ~ImageCanvas() override;

    void setImage(const QString& filePath);
    void setBoxes(const QList<DetectionBox>& boxes, const QStringList& labels);
    void setMode(Mode mode);
    void clearBoxes();
    const QList<DetectionBox>& boxes() const { return m_boxes; }

    void setCurrentLabel(const QString& label) { m_currentLabel = label; }
    void rotate(int degrees);        // 顺时针旋转，自动取 0/90/180/270
    void resetView();                // 重置缩放/偏移/旋转到初始状态
    int  rotation() const { return m_rotation; }

signals:
    void boxAdded(const DetectionBox& box);
    void boxSelected(int index);
    void boxDeleted(int index);
    void boxMoved(int index, const DetectionBox& box);
    void imageLoading(bool loading);  // 图片加载状态

private slots:
    void onImageReady();

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void resizeEvent(QResizeEvent*) override;

private:
    QRectF  imageRect() const;             // 返回有效（考虑旋转后的）图像显示区域
    QPointF toImageCoord(const QPointF& widgetPt) const;
    QRectF  toWidgetRect(const DetectionBox& b) const;
    QColor  labelColor(const QString& label) const;
    void    fitToWidget();                 // 根据当前旋转计算缩放/偏移使图像适应控件

    // 旋转坐标变换：标注框始终存储在原始图像归一化坐标系中
    // 显示时需 rotateBox 转到旋转视图坐标，交互时需 unrotateBox 转回原始坐标
    static DetectionBox rotateBox(const DetectionBox& b, int rotation);
    static DetectionBox unrotateBox(const DetectionBox& b, int rotation);

    QPixmap             m_pixmap;
    QList<DetectionBox> m_boxes;
    QStringList         m_labels;
    Mode                m_mode       = View;
    int                 m_selected   = -1;
    bool                m_drawing    = false;
    QPointF             m_drawStart;
    QPointF             m_drawCurrent;
    double              m_scale      = 1.0;
    QPointF             m_offset;
    bool                m_panning    = false;
    QPointF             m_panStart;
    QString             m_currentLabel;
    QString             m_currentFilePath;

    // 标注框拖拽移动
    bool                m_dragging   = false;
    QPointF             m_dragStartWidget;   // 拖拽起始鼠标位置（控件坐标）
    DetectionBox        m_dragStartBox;      // 拖拽起始时框的坐标（图像归一化坐标）

    // 图像旋转（度数，顺时针，0/90/180/270）
    int                 m_rotation    = 0;

    QAtomicInt          m_loadToken{0};
    QFutureWatcher<QImage>* m_watcher = nullptr;
    int                 m_pendingToken = 0;

    static const QList<QColor> s_colors;
};
