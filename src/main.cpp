#include <QApplication>
#include <QDir>
#include <QMessageBox>
#include <QDateTime>
#include <QFile>
#include <QTextStream>
#include <QStandardPaths>
#include "MainWindow.h"
#include "DatabaseManager.h"
#include "Settings.h"
#include "Logger.h"

#ifdef _WIN32
#include <windows.h>
#include <dbghelp.h>
#include <shlobj.h>
#pragma comment(lib, "dbghelp.lib")

// 写入崩溃日志到用户桌面
static void writeCrashLog(const QString& title, const QString& msg)
{
    QString desktopPath;
    WCHAR wPath[MAX_PATH] = {0};
    if (SHGetFolderPathW(nullptr, CSIDL_DESKTOP, nullptr, 0, wPath) == S_OK) {
        desktopPath = QString::fromWCharArray(wPath);
    } else {
        desktopPath = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    }

    QString logPath = desktopPath + "/crash_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".log";
    QFile f(logPath);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&f);
        out << "========== AutoLabelSystem 崩溃报告 ==========\n";
        out << "时间: " << QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss") << "\n";
        out << "标题: " << title << "\n";
        out << "\n详情:\n" << msg << "\n";
        f.close();
    }

    QMessageBox::critical(nullptr, title, title + "\n\n详细信息已保存到桌面:\n" + logPath + "\n\n请将 crash_*.log 文件发给开发者。");
}

// Windows 崩溃过滤器：获取堆栈
static void printStackTrace(QTextStream& out, CONTEXT* ctx)
{
    HANDLE process = GetCurrentProcess();
    HANDLE thread = GetCurrentThread();

    // 初始化符号加载器
    SymInitialize(process, nullptr, TRUE);

    // 获取当前进程的 exe 路径，设置符号搜索路径
    wchar_t exePath[MAX_PATH];
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    QString symPath = QString::fromWCharArray(exePath);
    int lastSlash = symPath.lastIndexOf('\\');
    if (lastSlash > 0) symPath = symPath.left(lastSlash);
    SymSetSearchPathW(process, reinterpret_cast<PCWSTR>(symPath.utf16()));

    // 设置栈帧
    STACKFRAME64 stackFrame = {};
    stackFrame.AddrPC.Offset = ctx->Rip;
    stackFrame.AddrPC.Mode = AddrModeFlat;
    stackFrame.AddrStack.Offset = ctx->Rsp;
    stackFrame.AddrStack.Mode = AddrModeFlat;
    stackFrame.AddrFrame.Offset = ctx->Rbp;
    stackFrame.AddrFrame.Mode = AddrModeFlat;

    out << "\n堆栈 (最顶层 = 崩溃位置):\n";

    for (int i = 0; i < 20; i++) {
        if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, thread, &stackFrame, ctx,
                         nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr))
            break;

        quint64 addr = stackFrame.AddrPC.Offset;
        out << QString("  #%1  0x%2").arg(i, 2).arg(addr, 16, 16, QChar('0'));

        // 尝试解析符号名
        BYTE buf[sizeof(SYMBOL_INFO) + MAX_SYM_NAME * 2] = {0};
        SYMBOL_INFO* sym = reinterpret_cast<SYMBOL_INFO*>(buf);
        sym->SizeOfStruct = sizeof(SYMBOL_INFO);
        sym->MaxNameLen = MAX_SYM_NAME;
        if (SymFromAddr(process, addr, nullptr, sym)) {
            out << "  " << QString::fromUtf8(sym->Name);
            // 尝试获取文件行号
            IMAGEHLP_LINE64 line = {};
            DWORD disp = 0;
            line.SizeOfStruct = sizeof(IMAGEHLP_LINE64);
            if (SymGetLineFromAddr64(process, addr, &disp, &line)) {
                QString file = QString::fromLocal8Bit(line.FileName);
                int slash = file.lastIndexOf('\\');
                if (slash >= 0) file = file.mid(slash + 1);
                out << " (" << file << ":" << line.LineNumber << ")";
            }
        }
        out << "\n";

        if (addr == 0) break;
    }

    SymCleanup(process);
}

static long __stdcall crashFilter(PEXCEPTION_POINTERS info)
{
    QString desktopPath;
    WCHAR wPath[MAX_PATH] = {0};
    if (SHGetFolderPathW(nullptr, CSIDL_DESKTOP, nullptr, 0, wPath) == S_OK) {
        desktopPath = QString::fromWCharArray(wPath);
    } else {
        desktopPath = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    }

    QString logPath = desktopPath + "/crash_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".log";
    QFile f(logPath);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&f);
        out << "========== AutoLabelSystem 崩溃报告 ==========\n";
        out << "时间: " << QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss") << "\n";
        out << "\n异常代码: 0x" << QString::number(info->ExceptionRecord->ExceptionCode, 16) << "\n";
        out << "异常地址: 0x" << QString::number(reinterpret_cast<quintptr>(info->ExceptionRecord->ExceptionAddress), 16) << "\n";

        HMODULE baseAddr = GetModuleHandleW(nullptr);
        if (baseAddr) {
            wchar_t path[MAX_PATH];
            GetModuleFileNameW(baseAddr, path, MAX_PATH);
            out << "Exe: " << QString::fromWCharArray(path) << "\n";
            out << "偏移: 0x" << QString::number(reinterpret_cast<quintptr>(info->ExceptionRecord->ExceptionAddress)
                - reinterpret_cast<quintptr>(baseAddr), 16) << "\n";
        }

        // 打印堆栈
        printStackTrace(out, info->ContextRecord);

        f.close();
    }

    QString crashTitle = "程序崩溃 (0x"
        + QString::number(info->ExceptionRecord->ExceptionCode, 16) + ")";
    QMessageBox::critical(nullptr, crashTitle,
        crashTitle + "\n\n详细信息已保存到桌面:\n" + logPath + "\n\n请将此文件发给开发者。");

    return EXCEPTION_EXECUTE_HANDLER;
}

// Qt 致命错误槽（Qt 5/6 内部崩溃、assert 失败等）
static void qtMessageHandler(QtMsgType type, const QMessageLogContext& ctx, const QString& msg)
{
    QString txt;
    switch (type) {
        case QtFatalMsg:      txt = "[FATAL] "; break;
        case QtCriticalMsg:   txt = "[CRITICAL] "; break;
        case QtWarningMsg:    txt = "[WARNING] "; break;
        default:              txt = "[DEBUG] "; break;
    }
    txt += msg;
    if (ctx.file) txt += QString("\n  文件: %1:%2").arg(ctx.file).arg(ctx.line);
    if (ctx.function) txt += QString("\n  函数: %1").arg(ctx.function);

    Logger::error(txt);

    if (type == QtFatalMsg) {
        writeCrashLog("Qt Fatal Error", txt);
        abort();
    }
}
#endif

int main(int argc, char* argv[])
{
    // 安装 Qt 消息处理器（必须最先）
#ifdef _WIN32
    qInstallMessageHandler(qtMessageHandler);
#endif

    QApplication app(argc, argv);
    app.setApplicationName("AutoLabelSystem");
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("AutoLabel");

    // 安装 Windows 崩溃过滤器
#ifdef _WIN32
    SetUnhandledExceptionFilter(crashFilter);
#endif

    // 初始化日志
    QString logDir = QDir::homePath() + "/.autolabel/logs";
    QDir().mkpath(logDir);
    Logger::setLogFile(logDir + "/app.log");
    Logger::info("AutoLabelSystem 启动");

    // 初始化数据库（必须在 MainWindow 之前，避免 Widget 构造函数里触发查询时数据库未打开）
    if (!DatabaseManager::instance()->isOpen()) {
        Logger::error("数据库初始化失败: " + DatabaseManager::instance()->lastError());
        QMessageBox::critical(nullptr, "数据库错误",
            "无法打开数据库:\n" + DatabaseManager::instance()->lastError() +
            "\n\n程序将无法保存数据，是否继续？");
    } else {
        Logger::info("数据库初始化成功: F:/AutoLabelSystem/data/autolabel.db");
    }

    // 显示主窗口
    MainWindow w;
    w.show();

    // 自动恢复上次项目
    QString lastDir = Settings::instance()->value("workDir").toString();
    if (!lastDir.isEmpty() && QDir(lastDir).exists()) {
        Logger::info("恢复上次项目: " + lastDir);
    }

    return app.exec();
}
