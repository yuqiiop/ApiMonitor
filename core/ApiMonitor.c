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

BOOL InitModuleInfo(DWORD processId) {
    me32.dwSize = sizeof(MODULEENTRY32);
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, processId);
    if (snap == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    if (!Module32First(snap, &me32)) {
        CloseHandle(snap);
        return FALSE;
    }
    return TRUE;
}
BOOL GetNextModuleInfo(WCHAR * moduleInfo) {
    if (!Module32Next(snap, &me32)) {
        CloseHandle(snap);
        return FALSE;
    }
    swprintf(moduleInfo, 256, L"Module name ::: %ls, Module Addr ::: 0x%llx, Module size ::: 0x%x", me32.szModule, me32.modBaseAddr, me32.modBaseSize);
    return TRUE;
}
BOOL CleanModuleInfo() {
    CloseHandle(snap);
    return TRUE;
}