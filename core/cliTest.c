#include<stdio.h>
#include "ApiMonitor.h"
#include <string.h>

VOID AnalysisFuncInfo() {
    if (!g_DllList) return;
    PDllInfo pTemp = g_DllList;
    for (DWORD i = 0; i < g_DllCount; i++) {
        printf("Dll Name : %ls\n", pTemp->Name);
        PFuncInfo pFuncInfo = pTemp->FuncList;
        for (DWORD j = 0; j < pTemp->FuncCount; j++) {
            printf("Func Name : %s\n", pFuncInfo->Name);
            printf("Func Address : 0x%p\n", pFuncInfo->Address);
            printf("Func First Asm : 0x%02x\n", pFuncInfo->FirstAsm);
            pFuncInfo++;
        }
        printf("\n");
        pTemp = pTemp->Next;
    }
}


VOID CALLBACK MyMonitorCallback(PHookList pHook) {
    if (pHook) {
        printf("[Monitor] Intercepted %s!%s at 0x%p\n", pHook->DllName, pHook->FuncName, (void*)pHook->Address);
    }
}

int main() {
    wprintf(L"Please input process id: ");
    DWORD processId;
    scanf_s("%d", &processId);
    InitModuleInfo(processId);
    
    char dllPath[MAX_PATH];
    GetModuleFileNameA(NULL, dllPath, MAX_PATH);
    char * lastSlash = strrchr(dllPath, '\\');
    if (lastSlash) {
        strcpy(lastSlash + 1, "InjectDll.dll");
    } else {
        strcpy(dllPath, "InjectDll.dll");
    }
    
    printf("Injecting %s...\n", dllPath);
    InjectDll(processId, dllPath);

    AnalysisFuncInfo();
    SetHook("KERNEL32.DLL", "GetCurrentThreadId", processId);
    UnSetHook("KERNEL32.DLL", "GetCurrentThreadId", processId);
    // SetHook("ApiMonitorTestDll.dll", "add", processId);
    // SetHook("ApiMonitorTestDll.dll", "sub", processId);
    // SetHook("ApiMonitorTestDll.dll", "mul", processId);
    // SetHook("KERNEL32.DLL", "WriteFile", processId);
    // SetHook("KERNEL32.DLL", "CreateFileA", processId);


    printf("Starting Monitor Loop...\n");
    StartMonitor((PROC)MyMonitorCallback);

    return 0;
}