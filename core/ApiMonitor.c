#define API_EXPORTS
#include <Windows.h>
#include "ApiMonitor.h"
#include <psapi.h>
#include<TlHelp32.h>
#include <wchar.h>
#include<winnt.h>
#include <winternl.h>
#pragma comment(lib, "dbghelp.lib")
#define PipeName L"\\\\.\\pipe\\YuiiiTest"
static HANDLE snap = NULL;
static PROCESSENTRY32 pe32;
static MODULEENTRY32 me32;
static PROC MessageCallBack = NULL;

PDllInfo g_DllList = 0;
DWORD g_DllCount = 0;
PHookList g_HookList = 0;
HANDLE g_NamePipe = NULL;

//初始化命名管道
BOOL InitNamePipe() {
    if (g_NamePipe == NULL) {
        g_NamePipe = CreateNamedPipe(
            PipeName,
            PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            0,
            0,
            0,
            NULL);
        if (g_NamePipe == INVALID_HANDLE_VALUE) {
            return FALSE;
        }
    }
    return TRUE;
}
//等待命名管道客户端链接
BOOL WaitNamePipe() {
    if (g_NamePipe == NULL) {
        return FALSE;
    }
    if (!ConnectNamedPipe(g_NamePipe, NULL)) {
        DWORD err = GetLastError();
        if (err == ERROR_PIPE_CONNECTED) {
            return TRUE;
        }
        return FALSE;
    }
    return TRUE;
}
//往命名管道写数据
DWORD WriteNamePipe(CHAR * data, DWORD size) {
    if (g_NamePipe == NULL) {
        return FALSE;
    }
    DWORD dwBytesWritten = 0;
    if (!WriteFile(g_NamePipe, data, size, &dwBytesWritten, NULL)) {
        return FALSE;
    }
    return dwBytesWritten;
}
//从命名管道读数据
DWORD ReadNamePipe(CHAR * data, DWORD size) {
    if (g_NamePipe == NULL) {
        return FALSE;
    }
    DWORD dwBytesRead = 0;
    if (!ReadFile(g_NamePipe, data, size, &dwBytesRead, NULL)) {
        return FALSE;
    }
    return dwBytesRead;
}
//关闭命名管道
BOOL CloseNamePipe() {
    if (g_NamePipe == NULL) {
        return FALSE;
    }
    CloseHandle(g_NamePipe);
    g_NamePipe = NULL;
    return TRUE;
}
//初始化dll
VOID InitDll(PROC CallBack) {

    MessageCallBack = CallBack;
}
//创建系统进程快照
BOOL InitProcessInfo() {
    pe32.dwSize = sizeof(PROCESSENTRY32);
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    if (!Process32First(snap, &pe32)) {
        CloseHandle(snap);
        return FALSE;
    }
    return TRUE;
}
//清理系统快照信息
BOOL CleanProcessInfo(){
    if (snap != INVALID_HANDLE_VALUE && snap != NULL) {
        BOOL result = CloseHandle(snap);
        snap = INVALID_HANDLE_VALUE;
        return result;
    }
    return FALSE;
}
//从系统进程快照中获取下一个进程的信息和图标
BOOL GetNextProcessInfo(WCHAR * info, HICON * hIcon){
    if (!Process32Next(snap, &pe32)) {
        CloseHandle(snap);
        snap = INVALID_HANDLE_VALUE;
        return FALSE;
    }

    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pe32.th32ProcessID);
    if (!hProcess) {
        //返回true  获取到之后判断hicon是否为null  为null则继续获取下一个
        hIcon = NULL;
        return TRUE;
    }

    // 获取进程的可执行文件路径
    WCHAR exePath[MAX_PATH];
    if (!GetModuleFileNameEx(hProcess, NULL, exePath, MAX_PATH)) {
        CloseHandle(hProcess);
        return FALSE;
    }
    CloseHandle(hProcess);

    ExtractIconEx(exePath, 0, hIcon, NULL, 1);
    if (!hIcon) {
        return FALSE;
    }
    swprintf(info, 256, L"Process name ::: %ls, Process ID ::: %d, Full Path :: %ls", pe32.szExeFile, pe32.th32ProcessID, exePath);
    return TRUE;
}

// 释放模块链表内存
static VOID FreeDllList() {
    PDllInfo node = g_DllList;
    while (node) {
        PDllInfo next = node->Next;
        if (node->FuncList) {
            free(node->FuncList);
        }
        free(node);
        node = next;
    }
    g_DllList = NULL;
    g_DllCount = 0;
}
//通过模块基地址获取PDllInfo信息
BOOL GetProcByAddrBase(ULONGLONG buffer, PDllInfo pDllInfo, ULONGLONG addrBase) {
    if (!buffer || !pDllInfo) return FALSE;

    // 初始化默认值
    pDllInfo->FuncCount = 0;
    pDllInfo->FuncList = NULL;

    PIMAGE_DOS_HEADER pDosHeader = (PIMAGE_DOS_HEADER)buffer;

    // 检查 DOS 签名
    if (pDosHeader->e_magic != IMAGE_DOS_SIGNATURE) {
        return FALSE;
    }

    PIMAGE_NT_HEADERS pNtHeader = (PIMAGE_NT_HEADERS)(buffer + pDosHeader->e_lfanew);

    // 检查 NT 签名
    if (pNtHeader->Signature != IMAGE_NT_SIGNATURE) {
        return FALSE;
    }

    //判断是否有导出表
    if (pNtHeader->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress == 0) {
        return FALSE;
    }

    IMAGE_DATA_DIRECTORY Export = pNtHeader->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];

    PIMAGE_EXPORT_DIRECTORY pExport = (PIMAGE_EXPORT_DIRECTORY)(buffer + Export.VirtualAddress);
    PDWORD PAOF = (PDWORD)(buffer + pExport->AddressOfFunctions);
    PDWORD PAON = (PDWORD)(buffer + pExport->AddressOfNames);
    PWORD  PAONO = (PWORD )(buffer + pExport->AddressOfNameOrdinals);

    pDllInfo->FuncCount = pExport->NumberOfNames;
    pDllInfo->FuncList = calloc(pExport->NumberOfNames, sizeof(FuncInfo));
    if (!pDllInfo->FuncList) {
        pDllInfo->FuncCount = 0;
        return FALSE;
    }

    for (DWORD i = 0; i < pExport->NumberOfNames; i++) {
        PFuncInfo pFuncInfo = (PFuncInfo)(pDllInfo->FuncList + i);
        strncpy(pFuncInfo->Name, (char*)(buffer + PAON[i]), 63);  // 安全拷贝，防止溢出
        pFuncInfo->Name[63] = '\0';  // 确保以 null 结尾
        pFuncInfo->Address   = (ULONG_PTR)(addrBase + PAOF[PAONO[i]]);      // 地址
        pFuncInfo->FirstAsm  = *(BYTE*)(buffer + PAOF[PAONO[i]]);           // 首字节
        pFuncInfo->HookStatus = 0;
    }

    return TRUE;
}
//初始化每个模块信息到链表
BOOL InitModuleInfo(DWORD processId) {
    ULONG_PTR * buf;
    HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, processId);
    if (!hProcess) {
        return FALSE;
    }

    me32.dwSize = sizeof(MODULEENTRY32);
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, processId);
    if (snap == INVALID_HANDLE_VALUE) {
        CloseHandle(hProcess);
        return FALSE;
    }

    if (!Module32First(snap, &me32)) {
        CloseHandle(snap);
        CloseHandle(hProcess);
        return FALSE;
    }

    // 释放之前的链表内存，防止内存泄漏和悬空指针
    FreeDllList();

    // 分配第一个节点
    g_DllList = calloc(1, sizeof(DllInfo));
    if (!g_DllList) {
        CloseHandle(snap);
        CloseHandle(hProcess);
        return FALSE;
    }

    PDllInfo pTemp = g_DllList;
    g_DllCount = 0;

    do {
        buf = malloc(me32.modBaseSize);
        if (!buf) {
            if (Module32Next(snap, &me32)) {
                pTemp->Next = calloc(1, sizeof(DllInfo));
                if (!pTemp->Next) break;
                pTemp = pTemp->Next;
                continue;
            } else {
                break;
            }
        }

        if (!ReadProcessMemory(hProcess, me32.modBaseAddr, buf, me32.modBaseSize, NULL)) {
            free(buf);
            if (Module32Next(snap, &me32)) {
                pTemp->Next = calloc(1, sizeof(DllInfo));
                if (!pTemp->Next) break;
                pTemp = pTemp->Next;
                continue;
            } else {
                break;
            }
        }

        pTemp->BaseAddr = (ULONG_PTR)me32.modBaseAddr;
        pTemp->Size = me32.modBaseSize;
        wcscpy(pTemp->Name, me32.szModule);

        GetProcByAddrBase((ULONG_PTR)buf, pTemp, (ULONGLONG)me32.modBaseAddr);

        free(buf);
        g_DllCount++;

        // 为下一个模块预分配节点
        if (Module32Next(snap, &me32)) {
            pTemp->Next = calloc(1, sizeof(DllInfo));
            if (!pTemp->Next) {
                break;
            }
            pTemp = pTemp->Next;
        } else {
            pTemp->Next = NULL;  // 最后一个节点的 Next 设为 NULL
            break;
        }
    } while (TRUE);

    CloseHandle(snap);
    CloseHandle(hProcess);
    return TRUE;
}
//注入dll到目标进程
BOOL InjectDll(DWORD pid, const char* dllPath)
{
    HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
    if (!hProcess) {
        MessageBox(NULL, L"OpenProcess failed!", L"DLL注入错误", MB_ICONERROR | MB_OK);
        return FALSE;
    }

    // 在目标进程中分配内存
    LPVOID pRemoteMem = VirtualAllocEx(hProcess, NULL, strlen(dllPath) + 1, MEM_COMMIT, PAGE_READWRITE);
    if (pRemoteMem == NULL) {
        CloseHandle(hProcess);
        MessageBox(NULL, L"VirtualAllocEx failed!", L"DLL注入错误", MB_ICONERROR | MB_OK);
        return FALSE;
    }

    // 写入DLL路径
    if (!WriteProcessMemory(hProcess, pRemoteMem, dllPath, strlen(dllPath) + 1, NULL))
    {
        VirtualFreeEx(hProcess, pRemoteMem, 0, MEM_RELEASE);
        CloseHandle(hProcess);
        MessageBox(NULL, L"WriteProcessMemory failed!", L"DLL注入错误", MB_ICONERROR | MB_OK);
        return FALSE;
    }

    // 获取LoadLibraryA地址
    LPTHREAD_START_ROUTINE pLoadLibrary = (LPTHREAD_START_ROUTINE)GetProcAddress(GetModuleHandle(L"kernel32.dll"), "LoadLibraryA");
    if (pLoadLibrary == NULL) {
        VirtualFreeEx(hProcess, pRemoteMem, 0, MEM_RELEASE);
        CloseHandle(hProcess);
        MessageBox(NULL, L"GetProcAddress failed!", L"DLL注入错误", MB_ICONERROR | MB_OK);
        return FALSE;
    }

    // 创建远程线程
    HANDLE hThread = CreateRemoteThread(hProcess, NULL, 0, pLoadLibrary, pRemoteMem, 0, NULL);
    if (!hThread)
    {
        VirtualFreeEx(hProcess, pRemoteMem, 0, MEM_RELEASE);
        CloseHandle(hProcess);
        DWORD err = GetLastError();
        MessageBox(NULL, L"CreateRemoteThread failed!", L"DLL注入错误", MB_ICONERROR | MB_OK);
        return FALSE;
    }

    // 等待线程结束
    WaitForSingleObject(hThread, INFINITE);

    // 清理
    DWORD exitCode;
    GetExitCodeThread(hThread, &exitCode);

    // VirtualFreeEx(hProcess, pRemoteMem, 0, MEM_RELEASE);
    CloseHandle(hThread);
    CloseHandle(hProcess);

    if (exitCode == 0) {
        // MessageBox(NULL, L"DLL注入失败!", L"DLL注入结果", MB_ICONERROR | MB_OK);
        return FALSE;
    }
    else {
        // MessageBox(NULL, L"DLL注入成功!", L"DLL注入结果", MB_ICONINFORMATION | MB_OK);
        return TRUE;
    }
}

BOOL FreeDll(DWORD pid, const char* dllName) {
    MODULEENTRY32 moduleEntry = { 0 };
    HANDLE moduleSnap = INVALID_HANDLE_VALUE;
    HMODULE hRemoteModule = NULL;
    WCHAR dllNameWide[MAX_PATH] = { 0 };

    HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
    if (!hProcess) {
        MessageBox(NULL, L"OpenProcess failed!", L"DLL注入错误", MB_ICONERROR | MB_OK);
        return FALSE;
    }

    // 获取FreeLibraryA地址
    LPTHREAD_START_ROUTINE pFreeLibrary = (LPTHREAD_START_ROUTINE)GetProcAddress(GetModuleHandle(L"kernel32.dll"), "FreeLibrary");
    if (pFreeLibrary == NULL) {
        CloseHandle(hProcess);
        MessageBox(NULL, L"GetProcAddress failed!", L"DLL注入错误", MB_ICONERROR | MB_OK);
        return FALSE;
    }

    if (MultiByteToWideChar(CP_ACP, 0, dllName, -1, dllNameWide, MAX_PATH) == 0) {
        CloseHandle(hProcess);
        MessageBox(NULL, L"MultiByteToWideChar failed!", L"DLL注入错误", MB_ICONERROR | MB_OK);
        return FALSE;
    }

    moduleEntry.dwSize = sizeof(moduleEntry);
    moduleSnap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (moduleSnap == INVALID_HANDLE_VALUE) {
        CloseHandle(hProcess);
        MessageBox(NULL, L"CreateToolhelp32Snapshot failed!", L"DLL注入错误", MB_ICONERROR | MB_OK);
        return FALSE;
    }

    if (Module32First(moduleSnap, &moduleEntry)) {
        do {
            if (_wcsicmp(moduleEntry.szModule, dllNameWide) == 0) {
                hRemoteModule = moduleEntry.hModule;
                break;
            }
        } while (Module32Next(moduleSnap, &moduleEntry));
    }
    CloseHandle(moduleSnap);

    if (hRemoteModule == NULL) {
        CloseHandle(hProcess);
        MessageBox(NULL, L"Target module not found!", L"DLL注入错误", MB_ICONERROR | MB_OK);
        return FALSE;
    }

    // 创建远程线程
    HANDLE hThread = CreateRemoteThread(hProcess, NULL, 0, pFreeLibrary, hRemoteModule, 0, NULL);
    if (!hThread)
    {
        CloseHandle(hProcess);
        MessageBox(NULL, L"CreateRemoteThread failed!", L"DLL注入错误", MB_ICONERROR | MB_OK);
        return FALSE;
    }

    // 等待线程结束
    WaitForSingleObject(hThread, INFINITE);
    DWORD exitCode = 0;
    GetExitCodeThread(hThread, &exitCode);
    CloseHandle(hThread);
    CloseHandle(hProcess);
    return exitCode != 0;
}

BOOL Int3Hook(ULONGLONG addr, DWORD pid) {
    HANDLE hProcess = OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, pid);
    if (!hProcess) return FALSE;
    BYTE int3 = 0xCC;
    DWORD oldProtect = 0;
    BOOL protectOk = VirtualProtectEx(hProcess, (LPVOID)addr, 1, PAGE_EXECUTE_READWRITE, &oldProtect);
    if (!protectOk) {
        CloseHandle(hProcess);
        return FALSE;
    }
    BOOL res = WriteProcessMemory(hProcess, (LPVOID)addr, &int3, 1, NULL);
    DWORD tmp = 0;
    VirtualProtectEx(hProcess, (LPVOID)addr, 1, oldProtect, &tmp);

    CloseHandle(hProcess);
    return res;
}

//下int3断点
BOOL SetHook(CHAR * DllName, CHAR * FuncName, DWORD pid) {
    PFuncInfo funcInfo = GetFuncInfo(DllName, FuncName);
    if (funcInfo == 0) {
        return FALSE;
    }
    if (funcInfo->HookStatus != 0) {
        return TRUE;
    }
    BOOL res = Int3Hook(funcInfo->Address, pid);
    if (res) {
        funcInfo->HookStatus = 1;
        PHookList pTemp = malloc(sizeof(HookList));
        if (!pTemp) {
            funcInfo->HookStatus = 0;
            return FALSE;
        }
        pTemp->Address = funcInfo->Address;
        memcpy(pTemp->DllName, DllName, 64);
        memcpy(pTemp->FuncName, FuncName, 64);
        pTemp->FirstAsm = funcInfo->FirstAsm;
        pTemp->Next = g_HookList;
        g_HookList = pTemp;
    }
    return res;
}

API BOOL UnSetHook(CHAR * DllName, CHAR * FuncName, DWORD pid) {
    PFuncInfo funcInfo = GetFuncInfo(DllName, FuncName);
    if (funcInfo == 0) {
        return FALSE;
    }
    if (funcInfo->HookStatus == 0) {
        return TRUE;
    }

    HANDLE hProcess = OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, pid);
    if (!hProcess) return FALSE;

    DWORD oldProtect = 0;
    BOOL protectOk = VirtualProtectEx(hProcess, (LPVOID)funcInfo->Address, 1, PAGE_EXECUTE_READWRITE, &oldProtect);
    if (!protectOk) {
        CloseHandle(hProcess);
        return FALSE;
    }
    BOOL res = WriteProcessMemory(hProcess, (LPVOID)funcInfo->Address, &funcInfo->FirstAsm, 1, NULL);
    FlushInstructionCache(hProcess, (LPCVOID)funcInfo->Address, 1);
    DWORD tmp = 0;
    VirtualProtectEx(hProcess, (LPVOID)funcInfo->Address, 1, oldProtect, &tmp);
    CloseHandle(hProcess);

    if (res) {
        funcInfo->HookStatus = 0;
        
        PHookList pTemp = g_HookList;
        PHookList pPrev = NULL;
        while (pTemp) {
            if (pTemp->Address == funcInfo->Address) {
                if (pPrev) {
                    pPrev->Next = pTemp->Next;
                } else {
                    g_HookList = pTemp->Next;
                }
                free(pTemp);
                break;
            }
            pPrev = pTemp;
            pTemp = pTemp->Next;
        }
    }
    
    return res;
}

API BOOL UnHookAll(DWORD pid) {
    HANDLE hProcess = NULL;
    PHookList current = NULL;

    if (g_HookList == NULL) {
        return TRUE;
    }

    hProcess = OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, pid);
    if (!hProcess) {
        return FALSE;
    }

    current = g_HookList;
    while (current) {
        PHookList next = current->Next;
        DWORD oldProtect = 0;
        if (VirtualProtectEx(hProcess, (LPVOID)current->Address, 1, PAGE_EXECUTE_READWRITE, &oldProtect)) {
            DWORD tmp = 0;
            WriteProcessMemory(hProcess, (LPVOID)current->Address, &current->FirstAsm, 1, NULL);
            FlushInstructionCache(hProcess, (LPCVOID)current->Address, 1);
            VirtualProtectEx(hProcess, (LPVOID)current->Address, 1, oldProtect, &tmp);
        }

        PFuncInfo funcInfo = GetFuncInfo(current->DllName, current->FuncName);
        if (funcInfo) {
            funcInfo->HookStatus = 0;
        }

        free(current);
        current = next;
    }

    g_HookList = NULL;
    CloseHandle(hProcess);
    return TRUE;
}

API BOOL StopMonitor(DWORD pid, const char* dllName) {
    const char* targetDll = dllName ? dllName : "InjectDll.dll";
    if (!UnHookAll(pid)) {
        return FALSE;
    }
    return FreeDll(pid, targetDll);
}

PFuncInfo GetFuncInfo(CHAR * DllName, CHAR * FuncName) {
    PDllInfo pTemp = g_DllList;
    int wideLen = MultiByteToWideChar(CP_ACP, 0, DllName, -1, NULL, 0);
    WCHAR* wideStr = malloc(wideLen * sizeof(wchar_t));
    if (!wideStr) return 0;
    MultiByteToWideChar(CP_ACP, 0, DllName, -1, wideStr, wideLen);
    for (DWORD i = 0; i < g_DllCount; i++) {
        if (wcscmp(pTemp->Name, wideStr) == 0) {
            PFuncInfo pFuncInfo = pTemp->FuncList;
            for (DWORD j = 0; j < pTemp->FuncCount; j++) {
                if (strcmp(pFuncInfo->Name, FuncName) == 0) {
                    free(wideStr);
                    return pFuncInfo;
                }
                pFuncInfo++;
            }
        }
        pTemp = pTemp->Next;
    }
    free(wideStr);
    return 0;
}

PHookList GetHookInfoByAddr(ULONGLONG addr) {
    PHookList pTemp = g_HookList;
    while (pTemp) {
        if (pTemp->Address == addr) {
            return pTemp;
        }
        pTemp = pTemp->Next;
    }
    return 0;
}

VOID StartMonitor(PROC CallBack) {
    MessageCallBack = CallBack;
    
    while (TRUE) {
        if (WaitNamePipe()) {

            while (TRUE) {
                uintptr_t hookedAddr;
                DWORD len = 0;

                // 在 Windows 中，如果客户端关闭了句柄，ReadFile 会返回 FALSE
                len = ReadNamePipe((CHAR*)&hookedAddr, sizeof(hookedAddr));

                if (len == 0) {
                    DWORD err = GetLastError();
                    if (err == ERROR_BROKEN_PIPE) {
                        // 情况 A: 客户端正常关闭了管道
                        OutputDebugString(L"Client disconnected (Broken pipe).\n");
                    } else if (err == ERROR_NO_DATA) {
                        // 情况 B: 客户端关闭了它的写入端
                        OutputDebugString(L"Client closing pipe.\n");
                    } else {
                        // 情况 C: 其他错误（如管道被占用、内存错误等）
                        OutputDebugString(L"Pipe read error.\n");
                    }
                    break;
                }

                if (len != sizeof(hookedAddr)) {
                    // 数据包大小不匹配
                    break;
                }

                PHookList pHook = GetHookInfoByAddr(hookedAddr);
                BOOL writeSuccess = FALSE;

                if (pHook) {
                    PFuncInfo pFunc = GetFuncInfo(pHook->DllName, pHook->FuncName);
                    if (pFunc) {
                        writeSuccess = WriteNamePipe((CHAR*)&pFunc->FirstAsm, 1);
                        if (MessageCallBack) {
                            ((void (*)(PHookList))MessageCallBack)(pHook);
                        }
                    } else {
                        BYTE zero = 0;
                        writeSuccess = WriteNamePipe((CHAR*)&zero, 1);
                    }
                } else {
                    BYTE zero = 0;
                    writeSuccess = WriteNamePipe((CHAR*)&zero, 1);
                }

                if (!writeSuccess) {
                    if (GetLastError() == ERROR_NO_DATA || GetLastError() == ERROR_BROKEN_PIPE) {
                        break;
                    }
                }
            }

            DisconnectNamedPipe(g_NamePipe);
        }
    }
}


BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
    switch (ul_reason_for_call)
    {
        case DLL_PROCESS_ATTACH:
            g_DllList = calloc(1, sizeof(DllInfo));  // 使用 calloc 初始化为 0
            if (!g_DllList) return FALSE;
            InitNamePipe();
            break;
        case DLL_PROCESS_DETACH:
            // 在这里可以恢复钩子
            break;
        default:
            break;
    }
    return TRUE;
}
