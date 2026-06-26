#pragma once
#include <QWidget>
#include <QListWidget>
#include <QLabel>
#include <QPushButton>
#include <QComboBox>
#include <QLineEdit>
#include <QTableWidget>
#include <QSplitter>
#include <QToolButton>
#include <QPoint>
#include <QStack>
#include "ManualLabelViewModel.h"
#include "ImageCanvas.h"

/**
 * @brief ManualLabelWidget - 手工标注界面
 *
 * 布局：
 * ┌────────┬────────────────────────────┬──────────────────┐
 * │ 图片列表│      ImageCanvas（画布）   │  右侧面板         │
 * │ (左侧) │                            │  - 标签管理       │
 * │        │                            │  - 当前标注框列表 │
 * │        │                            │  - 操作按钮       │
 * └────────┴────────────────────────────┴──────────────────┘
 */
class ManualLabelWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ManualLabelWidget(QWidget* parent = nullptr);

private slots:
    void onLoadDirectory();
    void onImageSelected(int row);
    void onCurrentImageChanged(const QString& path, int imageId);
    void onBoxAdded(const DetectionBox& box);
    void onBoxSelected(int index);
    void onBoxDeleted(int index);
    void onBoxMoved(int index, const DetectionBox& box);
    void onSave();
    void onPrev();
    void onNext();
    void onAddLabel();
    void onRemoveLabel();
    void onLabelSelected(int row);
    void onExportYolo();
    void refreshBoxTable();
    void onBoxTableContextMenu(const QPoint& pos);  // 右键菜单
    void onEditBoxLabel(int row);                   // 修改标签
    void onDeleteBox(int row);                      // 删除框
    void onUndo();                                  // Ctrl+Z 撤销

private:
    void setupUi();
    void bindViewModel();
    void updateNavButtons();

    ManualLabelViewModel* m_vm         = nullptr;
    QListWidget*          m_imageList  = nullptr;
    ImageCanvas*          m_canvas     = nullptr;

    // 右侧面板
    QListWidget*  m_labelList    = nullptr;
    QLineEdit*    m_labelEdit    = nullptr;
    QPushButton*  m_btnAddLabel  = nullptr;
    QPushButton*  m_btnDelLabel  = nullptr;
    QTableWidget* m_boxTable     = nullptr;
    QPushButton*  m_btnSave      = nullptr;
    QPushButton*  m_btnPrev      = nullptr;
    QPushButton*  m_btnNext      = nullptr;
    QPushButton*  m_btnLoadDir   = nullptr;
    QPushButton*  m_btnExport    = nullptr;
    QLabel*       m_infoLbl      = nullptr;
    QLabel*       m_navLbl       = nullptr;

    // 绘制模式切换
    QToolButton*  m_btnDraw      = nullptr;
    QToolButton*  m_btnEdit      = nullptr;
    QToolButton*  m_btnView      = nullptr;

    // 旋转按钮
    QPushButton*  m_btnRotateL   = nullptr;
    QPushButton*  m_btnRotateR   = nullptr;

    bool m_updating = false;  // 阿递归刷新

    // 撤销栈
    QStack<QList<DetectionBox>> m_undoStack;
    void pushUndo();           // 保存当前标注框快照到栈
    void clearUndo();          // 切换图片时清空栈
};
