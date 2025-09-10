#define API_EXPORTS
#include <Windows.h>
#include "ApiMonitor.h"
#include <psapi.h>
#include<TlHelp32.h>
#include <wchar.h>
#include<winnt.h>
#include <winternl.h>
#pragma comment(lib, "dbghelp.lib")

static HANDLE snap = NULL;
static PROCESSENTRY32 pe32;
static MODULEENTRY32 me32;
static PROC MessageCallBack = NULL;

PDllInfo g_DllList = 0;
DWORD g_DllCount = 0;


VOID InitDll(PROC CallBack) {
    MessageCallBack = CallBack;
}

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
BOOL CleanProcessInfo(){
    CloseHandle(snap);
    return TRUE;
}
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
BOOL GetProcByAddrBase(ULONG_PTR addrBase, PDllInfo pDllInfo) {
    if (!addrBase) return FALSE;

    PIMAGE_DOS_HEADER pDosHeader = (PIMAGE_DOS_HEADER)addrBase;

    PIMAGE_NT_HEADERS pNtHeader = (PIMAGE_NT_HEADERS)(addrBase + pDosHeader->e_lfanew);

    IMAGE_DATA_DIRECTORY Export = pNtHeader->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];

    PIMAGE_EXPORT_DIRECTORY pExport = (PIMAGE_EXPORT_DIRECTORY)(addrBase + Export.VirtualAddress);
    PDWORD PAOF = (PDWORD)(addrBase + pExport->AddressOfFunctions);
    PDWORD PAON = (PDWORD)(addrBase + pExport->AddressOfNames);
    PWORD  PAONO = (PWORD )(addrBase + pExport->AddressOfNameOrdinals);

    pDllInfo->FuncCount = pExport->NumberOfNames;
    pDllInfo->FuncList = malloc(pExport->NumberOfNames * sizeof(FuncInfo));

    for (DWORD i = 0; i < pExport->NumberOfNames; i++) {
        PFuncInfo pFuncInfo = (PFuncInfo)(pDllInfo->FuncList + i);
        strcpy(pFuncInfo->Name, (char*)(addrBase + PAON[i]));               // 名称
        pFuncInfo->Address   = (ULONG_PTR)(addrBase + PAOF[PAONO[i]]);      // 地址
        pFuncInfo->FirstAsm  = *(BYTE*)pFuncInfo->Address;                  // 首字节
        pFuncInfo->HookStatus = 0;
    }

    return TRUE;
}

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
        GetProcByAddrBase((ULONG_PTR)buf, pTemp);
        pTemp = pTemp->Next;
        g_DllCount++;
        free(buf);
    }
    CloseHandle(snap);
    return TRUE;
}
// BOOL GetNextModuleInfo(WCHAR * moduleInfo) {
//     if (!Module32Next(snap, &me32)) {
//         CloseHandle(snap);
//         return FALSE;
//     }
//     swprintf(moduleInfo, 256, L"Module name ::: %ls, Module Addr ::: 0x%llx, Module size ::: 0x%x", me32.szModule, me32.modBaseAddr, me32.modBaseSize);
//     return TRUE;
// }

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
    switch (ul_reason_for_call)
    {
        case DLL_PROCESS_ATTACH:
            g_DllList = malloc(sizeof(DllInfo));
            break;
        case DLL_PROCESS_DETACH:
            // 在这里可以恢复钩子
            break;
        default:
            break;
    }
    return TRUE;
}