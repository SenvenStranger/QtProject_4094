#include <QApplication>
#include <QWidget>
#include <QPushButton>
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QFileDialog>
#include <QImage>
#include <QPixmap>
#include <QGraphicsRectItem>
#include <QGraphicsSceneMouseEvent>
#include <QTextEdit>
#include <QGraphicsTextItem>
#include <QPen>
#include <QBrush>
#include <QMessageBox>
#include "mainwindow.h"  // 引入 Qt Designer 自动生成的 UI 文件

class ImageLabelingWindow : public QMainWindow {
    Q_OBJECT

public:
    ImageLabelingWindow(QWidget *parent = nullptr) : QMainWindow(parent), ui(new Ui::MainWindow) {
        ui->setupUi(this); // 使用自动生成的 setupUi 方法来加载界面

        // 初始化
        scene = new QGraphicsScene(this);
        ui->graphicsView->setScene(scene); // 设置 QGraphicsView 的场景为我们的 scene
        scene->setSceneRect(0, 0, 640, 480); // 设置场景大小

        m_rectItem = nullptr;
        m_startPos = QPointF();
        m_annotations.clear();
        m_maxAnnotations = 4;  // 最大标注框数量

        // 连接信号和槽
        connect(ui->loadImageButton, &QPushButton::clicked, this, &ImageLabelingWindow::loadImage);
        connect(ui->saveAnnotationsButton, &QPushButton::clicked, this, &ImageLabelingWindow::saveAnnotations);
    }

    ~ImageLabelingWindow() {
        delete ui;
    }

private slots:
    void loadImage() {
        // 选择图像文件
        QString fileName = QFileDialog::getOpenFileName(this, "选择图像", "", "Images (*.png *.xpm *.jpg)");
        if (!fileName.isEmpty()) {
            QImage image(fileName);
            scene->clear();  // 清空之前的内容
            scene->addPixmap(QPixmap::fromImage(image));  // 显示图像
            m_image = image;
        }
    }

    void saveAnnotations() {
        // 保存标注数据
        QString fileName = QFileDialog::getSaveFileName(this, "保存标注", "", "Text Files (*.txt)");
        if (!fileName.isEmpty()) {
            QFile file(fileName);
            if (file.open(QIODevice::WriteOnly)) {
                QTextStream out(&file);
                for (const QRectF &rect : m_annotations) {
                    out << rect.left() << " " << rect.top() << " " << rect.width() << " " << rect.height() << "\n";
                }
                file.close();
            }
        }
    }

protected:
    void mousePressEvent(QMouseEvent *event) override {
        // 判断标注框数量是否超过限制
        if (m_annotations.size() >= m_maxAnnotations) {
            QMessageBox::warning(this, "警告", "已达到最大标注框数量！");
            return;
        }

        // 开始绘制矩形框
        if (m_rectItem) {
            scene->removeItem(m_rectItem);  // 清除之前的矩形框
        }

        m_startPos = event->pos();
        m_rectItem = new QGraphicsRectItem(QRectF(m_startPos, QSizeF()));
        scene->addItem(m_rectItem);  // 添加矩形框到场景

        // 设置矩形框的边框颜色和填充颜色
        QPen pen;
        pen.setColor(Qt::red);  // 红色边框
        pen.setWidth(2);  // 设置边框宽度
        m_rectItem->setPen(pen);

        // 设置矩形框的填充颜色（半透明）
        QBrush brush;
        brush.setColor(Qt::green);
        brush.setStyle(Qt::SolidPattern);
        m_rectItem->setBrush(brush);
    }

    void mouseMoveEvent(QMouseEvent *event) override {
        // 更新矩形框大小
        if (m_rectItem) {
            QRectF rect(m_startPos, event->pos());
            m_rectItem->setRect(rect.normalized());  // 更新矩形框
        }
    }

    void mouseReleaseEvent(QMouseEvent *event) override {
        // 完成绘制并保存矩形框
        if (m_rectItem) {
            m_annotations.append(m_rectItem->rect());  // 保存标注框的坐标
            ui->annotationText->append(QString("标注框: %1, %2, %3, %4")
                                           .arg(m_rectItem->rect().left())
                                           .arg(m_rectItem->rect().top())
                                           .arg(m_rectItem->rect().width())
                                           .arg(m_rectItem->rect().height()));

            // 如果标注框数量达到最大值，合并所有矩形框并绘制一个大的矩形框
            if (m_annotations.size() == m_maxAnnotations) {
                QRectF boundingRect = m_annotations.first();  // 初始化为第一个矩形框
                for (const QRectF &rect : m_annotations) {
                    boundingRect = boundingRect.united(rect);  // 合并矩形框
                }

                // 绘制一个大的矩形框，包含所有小矩形框
                QGraphicsRectItem *boundingBox = new QGraphicsRectItem(boundingRect);
                QPen pen;
                pen.setColor(Qt::blue);  // 蓝色边框
                pen.setWidth(2);  // 设置边框宽度
                boundingBox->setPen(pen);
                scene->addItem(boundingBox);
            }

            // 添加文本标签
            QGraphicsTextItem *textItem = new QGraphicsTextItem("目标");
            textItem->setPos(m_rectItem->rect().topLeft());
            textItem->setDefaultTextColor(Qt::white);  // 白色字体
            scene->addItem(textItem);
        }
    }

private:
    Ui::MainWindow *ui;  // 自动生成的 UI
    QGraphicsScene *scene;
    QGraphicsRectItem *m_rectItem; // 当前绘制的矩形框
    QPointF m_startPos;  // 鼠标按下的位置
    QImage m_image;     // 当前加载的图像
    QList<QRectF> m_annotations;  // 存储所有标注框
    int m_maxAnnotations;  // 最大标注框数量
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    ImageLabelingWindow window;
    window.resize(800, 600);
    window.show();

    return app.exec();
}

#include "main.moc"