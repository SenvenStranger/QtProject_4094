#pragma once
#include <QWidget>
#include <QListWidget>
#include <QLabel>

class ImageCanvas;
class QTableWidget;
class QSplitter;
class QPushButton;

/**
 * @brief InferenceHistoryWidget - 推理历史记录可视化页面
 *
 * 左侧：推理记录列表（图片名 + 时间 + 耗时 + 模式）
 * 右侧：画布显示图片 + 检测框，下方统计表格
 */
class InferenceHistoryWidget : public QWidget
{
    Q_OBJECT
public:
    explicit InferenceHistoryWidget(QWidget* parent = nullptr);

public slots:
    void refreshHistory();

private slots:
    void onRecordClicked(int row);
    void onDeleteRecord();

private:
    void setupUi();
    void loadAndDisplay(int recordId);
    void loadThumbnails();

    QListWidget*   m_listWidget   = nullptr;
    ImageCanvas*   m_canvas       = nullptr;
    QLabel*        m_infoLbl      = nullptr;
    QTableWidget*  m_statsTable   = nullptr;
    QSplitter*     m_splitter     = nullptr;
    QPushButton*   m_btnRefresh   = nullptr;
    QPushButton*   m_btnDelete    = nullptr;
};
