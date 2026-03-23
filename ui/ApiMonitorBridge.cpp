#include "ApiMonitorBridge.h"

#include <QCoreApplication>
#include <QMetaObject>
#include <QString>

#include <algorithm>
#include <cstdlib>
#include <thread>
#include <unordered_set>

namespace {
ApiMonitorBridge* g_bridge = nullptr;

QString formatWinError(DWORD code) {
    LPWSTR buf = nullptr;
    const DWORD len = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr,
        code,
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        (LPWSTR)&buf,
        0,
        nullptr);
    QString msg = len ? QString::fromWCharArray(buf).trimmed() : QStringLiteral("未知错误");
    if (buf) {
        LocalFree(buf);
    }
    return QStringLiteral("WinError %1: %2").arg(code).arg(msg);
}

bool checkBitnessCompatibility(DWORD pid, QString* error) {
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hProcess) {
        if (error) *error = QStringLiteral("无法打开目标进程：%1").arg(formatWinError(GetLastError()));
        return false;
    }

    BOOL selfWow64 = FALSE;
    BOOL targetWow64 = FALSE;
    if (!IsWow64Process(GetCurrentProcess(), &selfWow64)) {
        CloseHandle(hProcess);
        if (error) *error = QStringLiteral("无法读取当前进程位数信息：%1").arg(formatWinError(GetLastError()));
        return false;
    }
    if (!IsWow64Process(hProcess, &targetWow64)) {
        DWORD err = GetLastError();
        CloseHandle(hProcess);
        if (error) *error = QStringLiteral("无法读取目标进程位数信息：%1").arg(formatWinError(err));
        return false;
    }
    CloseHandle(hProcess);

    SYSTEM_INFO si{};
    GetNativeSystemInfo(&si);
    const bool os64 = (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64 ||
                       si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_IA64);

    if (os64 && selfWow64 != targetWow64) {
        if (error) {
            *error = selfWow64
                         ? QStringLiteral("位数不匹配：当前 UI/InjectDll 是 32 位，而目标进程是 64 位。请选择 32 位目标进程，或改用 64 位 Qt 工具链重新编译。")
                         : QStringLiteral("位数不匹配：当前 UI/InjectDll 是 64 位，而目标进程是 32 位。");
        }
        return false;
    }
    return true;
}
}

void NativeMonitorCallback(PHookList pHook) {
    if (!g_bridge || !pHook) {
        return;
    }
    g_bridge->postHookEvent(pHook->DllName, pHook->FuncName, static_cast<quint64>(pHook->Address));
}

ApiMonitorBridge::ApiMonitorBridge(QObject* parent) : QObject(parent) {}

QVector<ProcessEntry> ApiMonitorBridge::loadProcesses(QString* error) {
    QVector<ProcessEntry> result;

    if (!InitProcessInfo()) {
        if (error) *error = QStringLiteral("InitProcessInfo 失败，无法枚举进程。");
        return result;
    }

    for (;;) {
        WCHAR info[512] = {0};
        HICON icon = nullptr;
        if (!GetNextProcessInfo(info, &icon)) {
            break;
        }

        const QString line = QString::fromWCharArray(info);
        const QString pidMark = QStringLiteral("Process ID ::: ");
        const QString pathMark = QStringLiteral(", Full Path :: ");
        const QString nameMark = QStringLiteral("Process name ::: ");

        const int pidStart = line.indexOf(pidMark);
        const int pathStart = line.indexOf(pathMark);
        const int nameStart = line.indexOf(nameMark);

        if (pidStart < 0 || pathStart < 0 || nameStart < 0) {
            if (icon) DestroyIcon(icon);
            continue;
        }

        const QString name = line.mid(nameStart + nameMark.size(), pidStart - (nameStart + nameMark.size()) - 2);
        const QString pidText = line.mid(pidStart + pidMark.size(), pathStart - (pidStart + pidMark.size()));
        const QString path = line.mid(pathStart + pathMark.size());

        bool ok = false;
        DWORD pid = pidText.trimmed().toULong(&ok);
        if (!ok) {
            if (icon) DestroyIcon(icon);
            continue;
        }

        ProcessEntry entry;
        entry.pid = pid;
        entry.name = name.trimmed();
        entry.path = path.trimmed();
        result.push_back(entry);

        if (icon) DestroyIcon(icon);
    }

    CleanProcessInfo();
    std::sort(result.begin(), result.end(), [](const ProcessEntry& a, const ProcessEntry& b) {
        return a.pid < b.pid;
    });

    return result;
}

QVector<ModuleEntry> ApiMonitorBridge::loadModules(DWORD pid, QString* error) {
    QVector<ModuleEntry> result;

    if (!checkBitnessCompatibility(pid, error)) {
        return result;
    }

    if (!InitModuleInfo(pid)) {
        if (error) {
            *error = QStringLiteral("InitModuleInfo 失败，无法读取目标进程模块。%1")
                         .arg(formatWinError(GetLastError()));
        }
        return result;
    }

    std::unordered_set<std::string> seenModule;
    PDllInfo dll = g_DllList;
    for (DWORD i = 0; i < g_DllCount && dll; ++i, dll = dll->Next) {
        const QString moduleName = QString::fromWCharArray(dll->Name).trimmed();
        if (moduleName.isEmpty()) {
            continue;
        }
        const std::string moduleKey = moduleName.toStdString();
        if (seenModule.find(moduleKey) != seenModule.end()) {
            continue;
        }
        seenModule.insert(moduleKey);

        ModuleEntry m;
        m.name = moduleName;
        m.baseAddr = static_cast<quint64>(dll->BaseAddr);
        m.size = dll->Size;

        std::unordered_set<std::string> seenFunction;
        PFuncInfo f = dll->FuncList;
        for (DWORD j = 0; j < dll->FuncCount && f; ++j, ++f) {
            const QString fn = QString::fromLocal8Bit(f->Name).trimmed();
            if (fn.isEmpty()) {
                continue;
            }
            const std::string key = (fn + QStringLiteral("@") + QString::number(static_cast<quint64>(f->Address), 16)).toStdString();
            if (seenFunction.find(key) != seenFunction.end()) {
                continue;
            }
            seenFunction.insert(key);

            FunctionEntry fe;
            fe.name = fn;
            fe.address = static_cast<quint64>(f->Address);
            fe.firstAsm = static_cast<quint8>(f->FirstAsm);
            fe.hooked = f->HookStatus != 0;
            fe.dllName = moduleName;
            m.functions.push_back(fe);
        }

        result.push_back(m);
    }

    return result;
}

bool ApiMonitorBridge::injectMonitorDll(DWORD pid, QString* error) const {
    if (!checkBitnessCompatibility(pid, error)) {
        return false;
    }

    QString path = QCoreApplication::applicationDirPath() + QStringLiteral("/InjectDll.dll");
    const QByteArray pathBytes = path.toLocal8Bit();
    if (!InjectDll(pid, pathBytes.constData())) {
        if (error) {
            *error = QStringLiteral("InjectDll 失败，请确认管理员权限、位数一致、以及 DLL 路径存在。\n路径: %1")
                         .arg(path);
        }
        return false;
    }
    return true;
}

bool ApiMonitorBridge::setHook(DWORD pid, const QString& dll, const QString& func, QString* error) const {
    QByteArray dllBytes = dll.toLocal8Bit();
    QByteArray funcBytes = func.toLocal8Bit();
    if (!SetHook(dllBytes.data(), funcBytes.data(), pid)) {
        if (error) *error = QStringLiteral("SetHook 失败，函数可能不存在或权限不足。");
        return false;
    }
    return true;
}

bool ApiMonitorBridge::unsetHook(DWORD pid, const QString& dll, const QString& func, QString* error) const {
    QByteArray dllBytes = dll.toLocal8Bit();
    QByteArray funcBytes = func.toLocal8Bit();
    if (!UnSetHook(dllBytes.data(), funcBytes.data(), pid)) {
        if (error) *error = QStringLiteral("UnSetHook 失败，当前函数可能未处于 Hook 状态。");
        return false;
    }
    return true;
}

bool ApiMonitorBridge::stopMonitor(DWORD pid, QString* error) const {
    static const char kInjectDllName[] = "InjectDll.dll";
    //判断进程是否关闭
    if (!StopMonitor(pid, kInjectDllName)) {
        if (error) {
            *error = QStringLiteral("停止监控失败，未能完成全量 UnHook 或卸载 InjectDll.dll。");
        }
        return false;
    }
    if (error) {
        error->clear();
    }
    return true;
}

void ApiMonitorBridge::clearMonitorState() {
    monitorStarted_ = false;
}

bool ApiMonitorBridge::startMonitor(QString* error) {
    if (!monitorThreadStarted_) {
        g_bridge = this;
        monitorThreadStarted_ = true;
        std::thread([] {
            StartMonitor((PROC)NativeMonitorCallback);
        }).detach();
    }

    monitorStarted_ = true;
    if (error) error->clear();
    return true;
}

void ApiMonitorBridge::postHookEvent(const char* dllName, const char* funcName, quint64 addr) {
    const QString dll = QString::fromLocal8Bit(dllName ? dllName : "");
    const QString fn = QString::fromLocal8Bit(funcName ? funcName : "");
    QMetaObject::invokeMethod(
        this,
        [this, dll, fn, addr] {
            emit hookTriggered(dll, fn, addr);
        },
        Qt::QueuedConnection);
}
