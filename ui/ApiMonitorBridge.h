#pragma once

#include <QObject>
#include <QString>
#include <QVector>

#include <cstdint>

#include <Windows.h>

extern "C" {
#include "ApiMonitor.h"
}

struct ProcessEntry {
    DWORD pid = 0;
    QString name;
    QString path;
};

struct FunctionEntry {
    QString name;
    quint64 address = 0;
    quint8 firstAsm = 0;
    bool hooked = false;
    QString dllName;
};

struct ModuleEntry {
    QString name;
    quint64 baseAddr = 0;
    DWORD size = 0;
    QVector<FunctionEntry> functions;
};

class ApiMonitorBridge final : public QObject {
    Q_OBJECT

public:
    explicit ApiMonitorBridge(QObject* parent = nullptr);

    QVector<ProcessEntry> loadProcesses(QString* error = nullptr);
    QVector<ModuleEntry> loadModules(DWORD pid, QString* error = nullptr);

    bool injectMonitorDll(DWORD pid, QString* error = nullptr) const;
    bool setHook(DWORD pid, const QString& dll, const QString& func, QString* error = nullptr) const;
    bool unsetHook(DWORD pid, const QString& dll, const QString& func, QString* error = nullptr) const;
    bool stopMonitor(DWORD pid, QString* error = nullptr) const;
    void clearMonitorState();

    bool startMonitor(QString* error = nullptr);
    bool monitorStarted() const { return monitorStarted_; }

signals:
    void hookTriggered(QString dll, QString func, quint64 address);

private:
    void postHookEvent(const char* dllName, const char* funcName, quint64 addr);
    friend void NativeMonitorCallback(PHookList pHook);

    bool monitorThreadStarted_ = false;
    bool monitorStarted_ = false;
};
