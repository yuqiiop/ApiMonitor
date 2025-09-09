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

//process info
API BOOL InitProcessInfo();
API BOOL CleanProcessInfo();
API BOOL GetNextProcessInfo(WCHAR * info, HICON * hIcon);


//module info
API BOOL InitModuleInfo(DWORD processId);
API BOOL GetNextModuleInfo(WCHAR * moduleInfo);
API BOOL CleanModuleInfo();