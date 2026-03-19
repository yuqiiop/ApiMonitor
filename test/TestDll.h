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


//exports

API DWORD add(DWORD a, DWORD b);
API DWORD sub(DWORD a, DWORD b);
API DWORD mul(DWORD a, DWORD b);
