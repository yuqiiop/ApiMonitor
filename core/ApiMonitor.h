#pragma once
#include<Windows.h>
// 定义 DLL 导出宏（Windows 平台）
#ifdef _WIN32
    #ifdef API_EXPORTS
        #define API __declspec(dllexport)  // 编译 DLL 时导出
    #else
        #define API __declspec(dllimport)  // 调用 DLL 时导入
    #endif
#else
    #define MYDLL_API       // Linux/macOS 不需要特殊修饰
#endif

typedef struct _FuncInfo {
    CHAR Name[64];
    BYTE FirstAsm;
    BYTE HookStatus;   // 0 = 未Hook, 1 = 已Hook
    ULONG_PTR Address;
} FuncInfo, *PFuncInfo;

typedef struct _DllInfo {
    WCHAR Name[64];
    ULONG_PTR BaseAddr;
    DWORD Size;
    DWORD FuncCount;
    FuncInfo * FuncList;
    struct _DllInfo * Next;
}DllInfo, *PDllInfo;

typedef struct _HookList {
    CHAR DllName[64];
    CHAR FuncName[64];
    ULONG_PTR Address;
    BYTE FirstAsm;
    struct _HookList * Next;
} HookList, *PHookList;

extern API PDllInfo g_DllList;
extern API DWORD g_DllCount;

//Init Dll
API VOID InitDll(PROC CallBack);
API VOID StartMonitor(PROC CallBack);

//process info
API BOOL InitProcessInfo();
API BOOL CleanProcessInfo();
API BOOL GetNextProcessInfo(WCHAR * info, HICON * hIcon);

//module info
API BOOL InitModuleInfo(DWORD processId);

API PFuncInfo GetFuncInfo(CHAR * DllName, CHAR * FuncName);

//Tools
API BOOL InjectDll(DWORD pid, const char* dllPath);
API BOOL FreeDll(DWORD pid, const char* dllName);

//NamePipe
API BOOL InitNamePipe();
API BOOL CloseNamePipe();
API BOOL WaitNamePipe();
API DWORD WriteNamePipe(CHAR * data, DWORD size);
API DWORD ReadNamePipe(CHAR * data, DWORD size);

//Hook
API BOOL SetHook(CHAR * DllName, CHAR * FuncName, DWORD pid);
API BOOL UnSetHook(CHAR * DllName, CHAR * FuncName, DWORD pid);

API PHookList GetHookInfoByAddr(ULONGLONG addr);

//Stop Monitor
API BOOL UnHookAll(DWORD pid);
API BOOL StopMonitor(DWORD pid, const char* dllName);
