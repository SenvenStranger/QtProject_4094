#include "ManualLabelViewModel.h"
#include "Logger.h"
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QFileInfo>
#include <QImageReader>

ManualLabelViewModel::ManualLabelViewModel(QObject* parent)
    : BaseViewModel(parent)
{
    // 默认标签（中文）
    m_model.setLabels({
        "开路",   "短路",   "多余铜",
        "鼠咬伤", "毛刺",   "缺孔"
    });
    m_currentLabel = m_model.labels().isEmpty() ? "" : m_model.labels().first();

    // Commands
    m_loadDirCmd = new Command([this](QVariant v) {
        loadDirectory(v.toString());
    }, nullptr, this);

    m_prevImageCmd = new Command([this](QVariant) { prevImage(); },
        [this]{ return m_currentIndex > 0; }, this);

    m_nextImageCmd = new Command([this](QVariant) { nextImage(); },
        [this]{ return m_currentIndex < m_imageList.size() - 1; }, this);

    m_saveCmd = new Command([this](QVariant) { saveCurrentAnnotations(); }, nullptr, this);

    m_addLabelCmd = new Command([this](QVariant v) { addLabel(v.toString()); }, nullptr, this);

    m_deleteLabelCmd = new Command([this](QVariant v) { removeLabel(v.toString()); }, nullptr, this);

    m_exportYoloCmd = new Command([this](QVariant v) { exportYoloFormat(v.toString()); },
        [this]{ return !m_imageList.isEmpty(); }, this);

    // 转发标注变更
    connect(&m_model, &AnnotationModel::boxesChanged,
            this,     &ManualLabelViewModel::boxesChanged);
    connect(&m_model, &AnnotationModel::labelsChanged,
            this,     &ManualLabelViewModel::labelsChanged);
}

// ── 图片路径 ─────────────────────────────────────────────────────
QString ManualLabelViewModel::currentImagePath() const
{
    if (m_currentIndex < 0 || m_currentIndex >= m_imageList.size()) return {};
    return m_imageList[m_currentIndex]["file_path"].toString();
}

int ManualLabelViewModel::currentImageId() const
{
    if (m_currentIndex < 0 || m_currentIndex >= m_imageList.size()) return -1;
    return m_imageList[m_currentIndex]["id"].toInt();
}

// ── 加载目录 ─────────────────────────────────────────────────────
void ManualLabelViewModel::loadDirectory(const QString& dir, const QString& datasetName)
{
    if (dir.isEmpty()) return;
    m_currentDir  = dir;
    m_datasetName = datasetName.isEmpty() ? QFileInfo(dir).baseName() : datasetName;

    QStringList filters = {"*.jpg","*.jpeg","*.png","*.bmp","*.tiff","*.tif","*.webp"};
    QDir d(dir);
    QStringList files = d.entryList(filters, QDir::Files, QDir::Name);

    m_imageList.clear();
    m_imageList.reserve(files.size());
    int fakeId = 0;
    for (const QString& f : files) {
        QVariantMap row;
        row["id"]        = fakeId++;          // 仅作行号，不入库
        row["file_path"] = d.absoluteFilePath(f);
        m_imageList.append(row);
    }

    m_currentIndex = -1;
    emit imageListChanged();
    emit statusMessage(QString("已加载 %1 张图片（目录：%2）").arg(files.size()).arg(dir));
    Logger::info(QString("ManualLabel: loaded %1 images from %2").arg(files.size()).arg(dir));

    if (!m_imageList.isEmpty()) gotoImage(0);
}

// ── 导航 ─────────────────────────────────────────────────────────
void ManualLabelViewModel::gotoImage(int index)
{
    if (index < 0 || index >= m_imageList.size()) return;

    // 有未保存标注时自动保存
    if (m_model.isDirty() && m_currentIndex >= 0)
        saveCurrentAnnotations();

    m_currentIndex = index;
    loadAnnotationsForCurrent();
    emit currentImageChanged(currentImagePath(), currentImageId());
    emit m_prevImageCmd->canExecuteChanged();
    emit m_nextImageCmd->canExecuteChanged();
}

void ManualLabelViewModel::prevImage() { gotoImage(m_currentIndex - 1); }
void ManualLabelViewModel::nextImage() { gotoImage(m_currentIndex + 1); }

// ── 标注操作 ─────────────────────────────────────────────────────
void ManualLabelViewModel::addBox(const DetectionBox& box)
{
    m_model.addBox(box);
}

void ManualLabelViewModel::updateBox(int index, const DetectionBox& box)
{
    m_model.updateBox(index, box);
}

void ManualLabelViewModel::removeBox(int index)
{
    m_model.removeBox(index);
}

void ManualLabelViewModel::clearBoxes()
{
    m_model.clear();
}

void ManualLabelViewModel::setCurrentLabel(const QString& label)
{
    m_currentLabel = label;
}

void ManualLabelViewModel::addLabel(const QString& label)
{
    if (label.isEmpty() || m_model.labels().contains(label)) return;
    m_model.addLabel(label);
    emit labelsChanged();
}

void ManualLabelViewModel::removeLabel(const QString& label)
{
    QStringList lst = m_model.labels();
    lst.removeAll(label);
    m_model.setLabels(lst);
    emit labelsChanged();
}

// ── 保存标注到文件（与图片同目录，同名 .txt） ────────────────────
void ManualLabelViewModel::saveCurrentAnnotations()
{
    QString imgPath = currentImagePath();
    if (imgPath.isEmpty()) return;

    QFileInfo fi(imgPath);
    QString   txtPath = fi.dir().filePath(fi.completeBaseName() + ".txt");

    const QList<DetectionBox>& boxes = m_model.currentBoxes();
    QStringList labels = m_model.labels();

    if (boxes.isEmpty()) {
        // 无标注时删除旧 txt（避免残留）
        QFile::remove(txtPath);
    } else {
        QFile f(txtPath);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
            emit statusMessage(QString("保存失败，无法写入：%1").arg(txtPath));
            return;
        }
        QTextStream ts(&f);
        for (const DetectionBox& b : boxes) {
            int clsIdx = labels.indexOf(b.label);
            if (clsIdx < 0) clsIdx = 0;
            ts << clsIdx << " "
               << QString::number(b.x, 'f', 6) << " "
               << QString::number(b.y, 'f', 6) << " "
               << QString::number(b.w, 'f', 6) << " "
               << QString::number(b.h, 'f', 6) << "\n";
        }
    }

    // 同步写 classes.txt（每次保存都更新）
    QString clsPath = fi.dir().filePath("classes.txt");
    QFile cls(clsPath);
    if (cls.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream ts(&cls);
        for (const QString& lb : labels) ts << lb << "\n";
    }

    m_model.setClean();
    emit saveSuccess();
    emit statusMessage(QString("已保存 %1 个标注框 → %2").arg(boxes.size()).arg(txtPath));
    Logger::info(QString("ManualLabel: saved %1 boxes to %2").arg(boxes.size()).arg(txtPath));
}

// ── 导出 YOLO txt（汇总复制到指定目录） ──────────────────────────
void ManualLabelViewModel::exportYoloFormat(const QString& outputDir)
{
    if (outputDir.isEmpty()) return;
    QDir().mkpath(outputDir);
    QStringList labels = m_model.labels();

    // 先写 classes.txt
    QFile cls(outputDir + "/classes.txt");
    if (cls.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream ts(&cls);
        for (const QString& lb : labels) ts << lb << "\n";
    }

    int exported = 0;
    for (const auto& imgRow : m_imageList) {
        QString imgPath = imgRow["file_path"].toString();
        QFileInfo fi(imgPath);
        QString   srcTxt = fi.dir().filePath(fi.completeBaseName() + ".txt");
        if (!QFile::exists(srcTxt)) continue;

        QString dstTxt = outputDir + "/" + fi.completeBaseName() + ".txt";
        QFile::remove(dstTxt);
        if (QFile::copy(srcTxt, dstTxt)) exported++;
    }

    emit exportSuccess(outputDir);
    emit statusMessage(QString("已导出 %1 个标注文件到：%2").arg(exported).arg(outputDir));
    Logger::info(QString("ManualLabel: exported %1 txt to %2").arg(exported).arg(outputDir));
}

// ── 私有：加载当前图片的已有标注（从同目录 txt 文件读取） ─────────
void ManualLabelViewModel::loadAnnotationsForCurrent()
{
    m_model.clear();
    QString imgPath = currentImagePath();
    if (imgPath.isEmpty()) return;

    QFileInfo fi(imgPath);
    QString   txtPath = fi.dir().filePath(fi.completeBaseName() + ".txt");
    QFile     f(txtPath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        m_model.setClean();
        return;   // 还没有标注文件，正常情况
    }

    QStringList labels = m_model.labels();
    QTextStream ts(&f);
    while (!ts.atEnd()) {
        QString line = ts.readLine().trimmed();
        if (line.isEmpty()) continue;
        QStringList parts = line.split(' ', Qt::SkipEmptyParts);
        if (parts.size() < 5) continue;
        bool ok;
        int clsIdx = parts[0].toInt(&ok);
        if (!ok) continue;

        DetectionBox b;
        b.label      = (clsIdx >= 0 && clsIdx < labels.size()) ? labels[clsIdx]
                                                                : QString::number(clsIdx);
        b.x          = parts[1].toFloat();
        b.y          = parts[2].toFloat();
        b.w          = parts[3].toFloat();
        b.h          = parts[4].toFloat();
        b.confidence = 1.0f;
        m_model.addBox(b);
    }
    m_model.setClean();
}


