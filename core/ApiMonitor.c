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
    CloseHandle(snap);
    return TRUE;
}
//从系统进程快照中获取下一个进程的信息和图标
BOOL GetNextProcessInfo(WCHAR * info, HICON * hIcon){
    if (!Process32Next(snap, &pe32)) {
        CloseHandle(snap);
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
//通过模块基地址获取PDllInfo信息
BOOL GetProcByAddrBase(ULONGLONG buffer, PDllInfo pDllInfo, ULONGLONG addrBase) {
    if (!buffer) return FALSE;

    PIMAGE_DOS_HEADER pDosHeader = (PIMAGE_DOS_HEADER)buffer;

    PIMAGE_NT_HEADERS pNtHeader = (PIMAGE_NT_HEADERS)(buffer + pDosHeader->e_lfanew);

    IMAGE_DATA_DIRECTORY Export = pNtHeader->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];

    PIMAGE_EXPORT_DIRECTORY pExport = (PIMAGE_EXPORT_DIRECTORY)(buffer + Export.VirtualAddress);
    PDWORD PAOF = (PDWORD)(buffer + pExport->AddressOfFunctions);
    PDWORD PAON = (PDWORD)(buffer + pExport->AddressOfNames);
    PWORD  PAONO = (PWORD )(buffer + pExport->AddressOfNameOrdinals);

    pDllInfo->FuncCount = pExport->NumberOfNames;
    pDllInfo->FuncList = malloc(pExport->NumberOfNames * sizeof(FuncInfo));

    for (DWORD i = 0; i < pExport->NumberOfNames; i++) {
        PFuncInfo pFuncInfo = (PFuncInfo)(pDllInfo->FuncList + i);
        strcpy(pFuncInfo->Name, (char*)(buffer + PAON[i]));               // 名称
        pFuncInfo->Address   = (ULONG_PTR)(addrBase + PAOF[PAONO[i]]);      // 地址
        pFuncInfo->FirstAsm  = *(BYTE*)(buffer + PAOF[PAONO[i]]);                  // 首字节
        pFuncInfo->HookStatus = 0;
    }

    return TRUE;
}
//初始化每个模块信息到链表
BOOL InitModuleInfo(DWORD processId) {
    ULONG_PTR * buf;
    PDllInfo pTemp = g_DllList;
    HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, processId);
    me32.dwSize = sizeof(MODULEENTRY32);
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, processId);
    if (snap == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    if (!Module32First(snap, &me32)) {
        CloseHandle(snap);
        return FALSE;
    }
    while (Module32Next(snap, &me32)) {
        buf = malloc(me32.modBaseSize);
        ReadProcessMemory(hProcess, me32.modBaseAddr, buf, me32.modBaseSize, NULL);
        pTemp->BaseAddr = (ULONG_PTR)me32.modBaseAddr;
        pTemp->Size = me32.modBaseSize;
        wcscpy(pTemp->Name, me32.szModule);
        pTemp->Next = malloc(sizeof(DllInfo));
        GetProcByAddrBase((ULONG_PTR)buf, pTemp, (ULONGLONG)me32.modBaseAddr);
        pTemp = pTemp->Next;
        g_DllCount++;
        free(buf);
    }
    CloseHandle(snap);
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
BOOL Int3Hook(ULONGLONG addr, DWORD pid) {
    HANDLE hProcess = OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, pid);
    if (!hProcess) return FALSE;
    BYTE int3 = 0xCC;
    BOOL res = WriteProcessMemory(hProcess, (LPVOID)addr, &int3, 1, NULL);

    CloseHandle(hProcess);
    return res;
}

//下int3断点
BOOL SetHook(CHAR * DllName, CHAR * FuncName, DWORD pid) {
    PFuncInfo funcInfo = GetFuncInfo(DllName, FuncName);
    if (funcInfo == 0) {
        return FALSE;
    }
    BOOL res = Int3Hook(funcInfo->Address, pid);
    if (res) {
        funcInfo->HookStatus = 1;
        PHookList pTemp = malloc(sizeof(HookList));
        pTemp->Address = funcInfo->Address;
        memcpy(pTemp->DllName, DllName, 64);
        memcpy(pTemp->FuncName, FuncName, 64);
        pTemp->Next = g_HookList;
        g_HookList = pTemp;
    }
    return res;
}

API BOOL UnSetHook(CHAR * DllName, CHAR * FuncName, DWORD pid) {
    PFuncInfo funcInfo = GetFuncInfo(DllName, FuncName);
    if (funcInfo == 0 || funcInfo->HookStatus == 0) {
        return FALSE;
    }

    HANDLE hProcess = OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, pid);
    if (!hProcess) return FALSE;

    BOOL res = WriteProcessMemory(hProcess, (LPVOID)funcInfo->Address, &funcInfo->FirstAsm, 1, NULL);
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

PFuncInfo GetFuncInfo(CHAR * DllName, CHAR * FuncName) {
    PDllInfo pTemp = g_DllList;
    int wideLen = MultiByteToWideChar(CP_ACP, 0, DllName, -1, NULL, 0);
    WCHAR* wideStr = malloc(wideLen * sizeof(wchar_t));
    MultiByteToWideChar(CP_ACP, 0, DllName, -1, wideStr, MAX_PATH);
    for (DWORD i = 0; i < g_DllCount; i++) {
        if (wcscmp(pTemp->Name, wideStr) == 0) {
            PFuncInfo pFuncInfo = pTemp->FuncList;
            for (DWORD j = 0; j < pTemp->FuncCount; j++) {
                if (strcmp(pFuncInfo->Name, FuncName) == 0) {
                    return pFuncInfo;
                }
                pFuncInfo++;
            }
        }
        pTemp = pTemp->Next;
    }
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
                DWORD len = ReadNamePipe((CHAR*)&hookedAddr, sizeof(hookedAddr));
                if (len == 0 || len != sizeof(hookedAddr)) break; // failed to read or disconnected

                PHookList pHook = GetHookInfoByAddr(hookedAddr);
                if (pHook) {
                    PFuncInfo pFunc = GetFuncInfo(pHook->DllName, pHook->FuncName);
                    if (pFunc) {
                        WriteNamePipe((CHAR*)&pFunc->FirstAsm, 1);
                        if (MessageCallBack) {
                            ((void (*)(PHookList))MessageCallBack)(pHook);
                        }
                    } else {
                        BYTE zero = 0; WriteNamePipe((CHAR*)&zero, 1);
                    }
                } else {
                    BYTE zero = 0; WriteNamePipe((CHAR*)&zero, 1);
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
            g_DllList = malloc(sizeof(DllInfo));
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