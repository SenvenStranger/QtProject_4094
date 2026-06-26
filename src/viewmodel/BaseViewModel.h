#pragma once
#include <QObject>
#include <QString>
#include <QVariant>
#include <functional>

/**
 * @brief Command - MVVM 命令模式封装
 *
 * 绑定一个可执行的 lambda，并支持 canExecute 判断。
 * View 层通过 execute() 触发，通过 canExecuteChanged 刷新按钮状态。
 */
class Command : public QObject
{
    Q_OBJECT
public:
    using ExecuteFunc   = std::function<void(QVariant)>;
    using CanExecuteFunc= std::function<bool()>;

    explicit Command(ExecuteFunc exec,
                     CanExecuteFunc canExec = nullptr,
                     QObject* parent = nullptr)
        : QObject(parent), m_exec(exec), m_canExec(canExec) {}

    bool canExecute() const { return m_canExec ? m_canExec() : true; }

    void execute(const QVariant& param = QVariant()) {
        if (canExecute()) m_exec(param);
    }

signals:
    void canExecuteChanged();

private:
    ExecuteFunc    m_exec;
    CanExecuteFunc m_canExec;
};

/**
 * @brief BaseViewModel - 所有 ViewModel 的基类
 *
 * 提供属性变更通知机制。
 */
class BaseViewModel : public QObject
{
    Q_OBJECT
public:
    explicit BaseViewModel(QObject* parent = nullptr) : QObject(parent) {}

signals:
    void propertyChanged(const QString& name);
    void errorOccurred(const QString& message);
    void statusMessage(const QString& message);

protected:
    template<typename T>
    bool setProperty(T& field, const T& value, const QString& name) {
        if (field == value) return false;
        field = value;
        emit propertyChanged(name);
        return true;
    }
};
