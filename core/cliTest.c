#include<stdio.h>
#include "ApiMonitor.h"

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
int main() {
    wprintf(L"Please input process id: ");
    DWORD processId;
    scanf_s("%d", &processId);
    InitModuleInfo(processId);
    // AnalysisFuncInfo();
    // PFuncInfo Func = GetFuncInfo("ApiMonitorTestDll.dll", "add");
    SetHook("ApiMonitorTestDll.dll", "add", processId);
    SetHook("ApiMonitorTestDll.dll", "sub", processId);
    SetHook("ApiMonitorTestDll.dll", "mul", processId);

    ULONGLONG addr;
    wprintf(L"Please input address: ");
    scanf_s("%p", &addr);
    PHookList pHook = GetHookInfoByAddr(addr);
    if (pHook) {
        wprintf(L"Hooked Func Name: %hs\n", pHook->FuncName);
        wprintf(L"Hooked Dll Name: %hs\n", pHook->DllName);
    }
    else {
        wprintf(L"Not Hooked\n");
    }
    return 0;
}