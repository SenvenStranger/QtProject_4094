#include "ImageCanvas.h"
#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QFontMetrics>
#include <QFutureWatcher>
#include <QtConcurrent>

const QList<QColor> ImageCanvas::s_colors = {
    {255, 99, 99},  {99, 200, 99},  {99, 150, 255},
    {255, 200, 60}, {200, 99, 255}, {99, 230, 230},
    {255, 160, 60}, {200, 60, 200}, {60, 200, 160},
    {230, 140, 140}
};

// ---- ImageCanvas ----
ImageCanvas::ImageCanvas(QWidget* parent) : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMouseTracking(true);

    m_watcher = new QFutureWatcher<QImage>(this);
    connect(m_watcher, &QFutureWatcher<QImage>::finished, this, &ImageCanvas::onImageReady);
}

ImageCanvas::~ImageCanvas()
{
    if (m_watcher->isRunning())
        m_watcher->waitForFinished();
}

void ImageCanvas::setImage(const QString& filePath)
{
    // 相同路径且已有图片，不重复加载
    if (filePath == m_currentFilePath && !m_pixmap.isNull())
        return;

    m_currentFilePath = filePath;
    m_selected = -1;
    m_loadToken.fetchAndAddRelaxed(1);

    if (filePath.isEmpty()) {
        m_pixmap = QPixmap();
        update();
        return;
    }

    // 清空旧图，显示空白
    m_pixmap = QPixmap();
    emit imageLoading(true);
    update();

    // 用 QtConcurrent 异步加载 QImage（线程安全），通过 QFutureWatcher 回主线程
    int token = m_loadToken.loadRelaxed();
    m_pendingToken = token;
    if (m_watcher->isRunning())
        m_watcher->cancel();
    m_watcher->setFuture(QtConcurrent::run([filePath]() -> QImage {
        return QImage(filePath);
    }));
}

void ImageCanvas::onImageReady()
{
    if (m_pendingToken != m_loadToken.loadRelaxed()) return;
    if (m_currentFilePath.isEmpty()) return;

    QImage img = m_watcher->result();
    if (img.isNull()) {
        emit imageLoading(false);
        return;
    }

    m_pixmap = QPixmap::fromImage(img);

    if (!m_pixmap.isNull()) {
        fitToWidget();  // 根据当前旋转计算缩放/偏移
    }

    emit imageLoading(false);
    update();
}

void ImageCanvas::setBoxes(const QList<DetectionBox>& boxes, const QStringList& labels)
{
    m_boxes  = boxes;
    m_labels = labels;
    update();
}

void ImageCanvas::setMode(Mode mode) { m_mode = mode; }
void ImageCanvas::clearBoxes()       { m_boxes.clear(); update(); }

QRectF ImageCanvas::imageRect() const
{
    if (m_pixmap.isNull()) return {};
    // 返回有效（考虑旋转后的）图像显示区域
    bool swap = (m_rotation == 90 || m_rotation == 270);
    double w = swap ? m_pixmap.height() * m_scale : m_pixmap.width()  * m_scale;
    double h = swap ? m_pixmap.width()  * m_scale : m_pixmap.height() * m_scale;
    return { m_offset.x(), m_offset.y(), w, h };
}

void ImageCanvas::fitToWidget()
{
    if (m_pixmap.isNull()) return;
    bool swap = (m_rotation == 90 || m_rotation == 270);
    int effW = swap ? m_pixmap.height() : m_pixmap.width();
    int effH = swap ? m_pixmap.width()  : m_pixmap.height();
    double sx = (double)width()  / effW;
    double sy = (double)height() / effH;
    m_scale = qMin(sx, sy) * 0.95;
    m_offset = { (double)(width()  - effW * m_scale) / 2.0,
                 (double)(height() - effH * m_scale) / 2.0 };
}

DetectionBox ImageCanvas::rotateBox(const DetectionBox& b, int rotation)
{
    switch (rotation) {
    case 0:   return b;
    case 90:  return { b.label, b.confidence, 1.f - b.y - b.h, b.x,        b.h, b.w };
    case 180: return { b.label, b.confidence, 1.f - b.x - b.w, 1.f - b.y - b.h, b.w, b.h };
    case 270: return { b.label, b.confidence, b.y,              1.f - b.x - b.w, b.h, b.w };
    default:  return b;
    }
}

DetectionBox ImageCanvas::unrotateBox(const DetectionBox& b, int rotation)
{
    switch (rotation) {
    case 0:   return b;
    case 90:  return { b.label, b.confidence, b.y,              1.f - b.x - b.w, b.h, b.w };
    case 180: return { b.label, b.confidence, 1.f - b.x - b.w, 1.f - b.y - b.h, b.w, b.h };
    case 270: return { b.label, b.confidence, 1.f - b.y - b.h, b.x,              b.h, b.w };
    default:  return b;
    }
}

QPointF ImageCanvas::toImageCoord(const QPointF& wp) const
{
    if (m_pixmap.isNull()) return {};
    QRectF ir = imageRect();
    if (ir.isEmpty()) return {};
    // Widget 点 → 旋转视图归一化坐标
    double rnx = (wp.x() - ir.x()) / ir.width();
    double rny = (wp.y() - ir.y()) / ir.height();
    // 逆旋转 → 原始图像归一化坐标
    switch (m_rotation) {
    case 0:   return { rnx, rny };
    case 90:  return { rny, 1.0 - rnx };
    case 180: return { 1.0 - rnx, 1.0 - rny };
    case 270: return { 1.0 - rny, rnx };
    default:  return { rnx, rny };
    }
}

QRectF ImageCanvas::toWidgetRect(const DetectionBox& b) const
{
    if (m_pixmap.isNull()) return {};
    DetectionBox rb = rotateBox(b, m_rotation);
    QRectF ir = imageRect();
    return { ir.x() + rb.x * ir.width(), ir.y() + rb.y * ir.height(),
             rb.w * ir.width(), rb.h * ir.height() };
}

QColor ImageCanvas::labelColor(const QString& label) const
{
    int idx = m_labels.indexOf(label);
    if (idx < 0) idx = qAbs(qHash(label)) % s_colors.size();
    return s_colors[idx % s_colors.size()];
}

void ImageCanvas::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), QColor(18, 18, 28));

    if (!m_pixmap.isNull()) {
        p.save();
        if (m_rotation != 0) {
            // 旋转：以有效图像区域中心为旋转中心
            QPointF center = imageRect().center();
            p.translate(center);
            p.rotate(m_rotation);
            // drawW/drawH 使用原始图像尺寸（QPainter.rotate 处理视觉旋转，不需要 swap）
            double drawW = m_pixmap.width()  * m_scale;
            double drawH = m_pixmap.height() * m_scale;
            p.translate(-drawW / 2.0, -drawH / 2.0);
            p.drawPixmap(QRectF(0, 0, drawW, drawH), m_pixmap, QRectF(0, 0, m_pixmap.width(), m_pixmap.height()));
        } else {
            auto ir = imageRect();
            p.drawPixmap(ir.toRect(), m_pixmap);
        }
        p.restore();
    }

    // 标注框绘制 — 使用 rotateBox 将原始坐标转到旋转视图坐标
    for (int i = 0; i < m_boxes.size(); ++i) {
        const auto& b = m_boxes[i];
        QRectF wr = toWidgetRect(b);
        QColor c = labelColor(b.label);
        p.setPen(QPen(i == m_selected ? Qt::white : c, i == m_selected ? 2.5 : 1.5));
        p.setBrush(QColor(c.red(), c.green(), c.blue(), 35));
        p.drawRect(wr);

        QString txt = QString("%1  %2").arg(b.label).arg(b.confidence, 0, 'f', 2);
        QFont font = p.font(); font.setPixelSize(12); p.setFont(font);
        QFontMetrics fm(font);
        QRectF lblRect(wr.x(), wr.y() - 18, fm.horizontalAdvance(txt) + 8, 18);
        p.fillRect(lblRect, c);
        p.setPen(Qt::white);
        p.drawText(lblRect, Qt::AlignCenter, txt);
    }

    // 绘制预览框 — 转换到原始坐标再用 toWidgetRect 显示（与旋转图像对齐）
    if (m_drawing) {
        auto p1 = toImageCoord(m_drawStart), p2 = toImageCoord(m_drawCurrent);
        double x = qMin(p1.x(), p2.x()), y = qMin(p1.y(), p2.y());
        double w = qAbs(p1.x() - p2.x()), h = qAbs(p1.y() - p2.y());
        if (w > 0.003 && h > 0.003) {
            DetectionBox preview;
            preview.x = (float)x; preview.y = (float)y;
            preview.w = (float)w; preview.h = (float)h;
            QRectF wr = toWidgetRect(preview);
            p.setPen(QPen(Qt::yellow, 1.5, Qt::DashLine));
            p.setBrush(QColor(255, 255, 0, 30));
            p.drawRect(wr);
        }
    }
}

void ImageCanvas::mousePressEvent(QMouseEvent* e)
{
    // 右键拖拽 → 平移（所有模式可用，最直观）
    if (e->button() == Qt::RightButton) {
        m_panning = true; m_panStart = e->position() - m_offset; return;
    }
    if (e->button() == Qt::MiddleButton || (e->button() == Qt::LeftButton && e->modifiers() & Qt::AltModifier)) {
        m_panning = true; m_panStart = e->position() - m_offset; return;
    }
    if (e->button() == Qt::LeftButton) {
        if (m_mode == Draw) {
            m_drawing = true; m_drawStart = e->position(); m_drawCurrent = m_drawStart; return;
        }

        // 检查是否点中了某个框 → 进入拖拽模式 或 仅选中
        int hit = -1;
        for (int i = m_boxes.size() - 1; i >= 0; --i) {
            if (toWidgetRect(m_boxes[i]).contains(e->position())) {
                hit = i; break;
            }
        }

        if (hit >= 0) {
            m_selected = hit;
            emit boxSelected(hit);
            // 开始拖拽：记录起始状态
            m_dragging      = true;
            m_dragStartWidget = e->position();
            m_dragStartBox   = m_boxes[hit];   // 保存拖拽起始坐标
            update();
            return;
        }

        // 点击空白处 → 取消选中
        m_selected = -1;
        m_dragging = false;
        update();
    }
}

void ImageCanvas::mouseMoveEvent(QMouseEvent* e)
{
    if (m_panning) {
        m_offset = e->position() - m_panStart; update(); return;
    }
    if (m_drawing) {
        m_drawCurrent = e->position(); update(); return;
    }
    // 拖拽移动标注框 — 使用 toImageCoord 转换鼠标坐标（支持旋转）
    if (m_dragging && m_selected >= 0) {
        QPointF origCurrent = toImageCoord(e->position());
        QPointF origStart   = toImageCoord(m_dragStartWidget);
        float normDx = (float)(origCurrent.x() - origStart.x());
        float normDy = (float)(origCurrent.y() - origStart.y());
        DetectionBox newBox = m_dragStartBox;
        newBox.x = qBound(0.0f, m_dragStartBox.x + normDx, 1.0f - m_dragStartBox.w);
        newBox.y = qBound(0.0f, m_dragStartBox.y + normDy, 1.0f - m_dragStartBox.h);
        m_boxes[m_selected] = newBox;
        update();
    }
}

void ImageCanvas::mouseReleaseEvent(QMouseEvent* e)
{
    if (m_panning) { m_panning = false; return; }

    // 结束拖拽
    if (m_dragging && e->button() == Qt::LeftButton) {
        m_dragging = false;
        if (m_selected >= 0) {
            emit boxMoved(m_selected, m_boxes[m_selected]);
        }
        update();
        return;
    }

    if (m_drawing && e->button() == Qt::LeftButton) {
        m_drawing = false;
        auto p1 = toImageCoord(m_drawStart), p2 = toImageCoord(m_drawCurrent);
        double x = qMin(p1.x(), p2.x()), y = qMin(p1.y(), p2.y());
        double w = qAbs(p1.x() - p2.x()), h = qAbs(p1.y() - p2.y());
        if (w > 0.005 && h > 0.005) {
            DetectionBox b;
            b.label = m_currentLabel.isEmpty() && !m_labels.isEmpty() ? m_labels[0] : m_currentLabel;
            b.confidence = 1.0f;
            b.x=(float)x; b.y=(float)y; b.w=(float)w; b.h=(float)h;
            emit boxAdded(b);
        }
        update();
    }
}

void ImageCanvas::keyPressEvent(QKeyEvent* e)
{
    if (e->key() == Qt::Key_Delete && m_selected >= 0) {
        emit boxDeleted(m_selected); m_selected = -1; update();
    }
    // R → 顺时针旋转 90°, Shift+R → 逆时针旋转 90°（所有模式可用）
    if (e->key() == Qt::Key_R) {
        int delta = (e->modifiers() & Qt::ShiftModifier) ? -90 : 90;
        rotate((m_rotation + delta) % 360);
    }
    // Home → 重置视图（缩放/偏移/旋转）
    if (e->key() == Qt::Key_Home) {
        resetView();
    }
}

void ImageCanvas::wheelEvent(QWheelEvent* e)
{
    double factor = e->angleDelta().y() > 0 ? 1.1 : 0.9;
    QPointF center = e->position();
    m_offset = center + (m_offset - center) * factor;
    m_scale *= factor;
    m_scale = qBound(0.05, m_scale, 20.0);
    update();
}

void ImageCanvas::resizeEvent(QResizeEvent*)
{
    if (!m_pixmap.isNull()) {
        fitToWidget();  // 窗口大小变化时根据当前旋转重新计算
        update();
    }
}

void ImageCanvas::rotate(int degrees)
{
    // 归一化到 0/90/180/270
    int r = degrees % 360;
    if (r < 0) r += 360;
    // 取最近的 90 的倍数
    r = ((r + 45) / 90) * 90;
    r %= 360;
    m_rotation = r;
    fitToWidget();  // 旋转后重新计算缩放/偏移（确保图像适应控件）
    update();
}

void ImageCanvas::resetView()
{
    m_rotation = 0;
    fitToWidget();
    update();
}
