#include <Windows.h>
#include<stdio.h>

#define PipeName L"\\\\.\\pipe\\YuiiiTest"

HANDLE NamePipe = NULL;

static DWORD g_TlsRehookSlot = TLS_OUT_OF_INDEXES;
static __forceinline void SetThreadRehookAddr(uintptr_t addr) {
    if (g_TlsRehookSlot != TLS_OUT_OF_INDEXES) TlsSetValue(g_TlsRehookSlot, (LPVOID)addr);
}
static __forceinline uintptr_t GetThreadRehookAddr() {
    if (g_TlsRehookSlot == TLS_OUT_OF_INDEXES) return 0;
    return (uintptr_t)TlsGetValue(g_TlsRehookSlot);
}

BOOL ConnectNamePipe() {
    if (NamePipe) {
        CloseHandle(NamePipe);
        NamePipe = NULL;
    }
    NamePipe = CreateFile(PipeName,
        GENERIC_READ | GENERIC_WRITE,
        0,
        NULL,
        OPEN_EXISTING,
        0,
        NULL);
    DWORD mode = PIPE_READMODE_MESSAGE;
    SetNamedPipeHandleState(NamePipe, &mode, NULL, NULL);
    if (NamePipe == INVALID_HANDLE_VALUE) {
        printf("CreateNamedPipe failed: %lu\n", GetLastError());
        return FALSE;
    }
    return TRUE;
}
DWORD PipeRead(PVOID buffer, DWORD size) {
    DWORD read;
    if (!ReadFile(NamePipe, buffer, size, &read, NULL)) {
        printf("ReadFile failed: %lu\n", GetLastError());
        return FALSE;
    }
    return read;
}

DWORD PipeWrite(PVOID buffer, DWORD size) {
    DWORD written;
    if (!WriteFile(NamePipe, buffer, size, &written, NULL)) {
        printf("WriteFile failed: %lu\n", GetLastError());
        return FALSE;
    }
    return written;
}

VOID DLlInit() {
    ConnectNamePipe();
}

LONG NTAPI MY_VECTORED_EXCEPTION_HANDLER(PEXCEPTION_POINTERS ExceptionInfo) {
    DWORD code = ExceptionInfo->ExceptionRecord->ExceptionCode;

    if (code == STATUS_BREAKPOINT) {
        uintptr_t HookedFunc = ExceptionInfo->ContextRecord->Rip;

        // 判断是否命中我们设置的INT3
        // for (DWORD i = 0; i < g_FuncCount; i++) {
        //     PFuncInfo pFuncInfo = (PFuncInfo)(g_FuncList + i * sizeof(FuncInfo));
        //     if (HookedFunc == pFuncInfo->Address) {
        //         printf("HookedFunc: %s (0x%p)\n", pFuncInfo->Name, (void*)pFuncInfo->Address);
        //
        //         // 1) 恢复原始首字节
        //         DWORD oldProtect;
        //         if (!VirtualProtect((LPVOID)pFuncInfo->Address, 1, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        //             printf("VirtualProtect failed: %lu\n", GetLastError());
        //             return EXCEPTION_CONTINUE_SEARCH;
        //         }
        //         *(BYTE*)pFuncInfo->Address = pFuncInfo->FirstAsm;
        //         FlushInstructionCache(GetCurrentProcess(), (LPCVOID)pFuncInfo->Address, 1);
        //         DWORD temp;
        //         VirtualProtect((LPVOID)pFuncInfo->Address, 1, oldProtect, &temp);
        //
        //         // 2) 标记当前线程的“待回钩地址”
        //         SetThreadRehookAddr(pFuncInfo->Address);
        //
        //         // 3) 设置单步标志，让CPU只执行“下一条指令”然后产生单步异常
        //         ExceptionInfo->ContextRecord->EFlags |= 0x100; // TF
        //
        //         // 4) 指令指针回到函数开头（执行第一条原始指令）
        //         ExceptionInfo->ContextRecord->Rip = pFuncInfo->Address;
        //
        //         // 暂时视为未Hook（防并发：也可以加 2=临时）
        //         pFuncInfo->HookStatus = 0;
        //
        //         return EXCEPTION_CONTINUE_EXECUTION;
        //     }
        // }

        //将触发异常地址传递给server 获取原始字节
        PipeWrite(&HookedFunc, sizeof(HookedFunc));
        //接收原始首字节
    }
    else if (code == STATUS_SINGLE_STEP) {
        // 无需依赖 RIP 偏移（指令长度可变！）
        uintptr_t rehookAddr = GetThreadRehookAddr();
        if (rehookAddr) {
            // 找回对应函数并重设INT3
            // for (DWORD i = 0; i < g_FuncCount; i++) {
            //     PFuncInfo pFuncInfo = (PFuncInfo)(g_FuncList + i * sizeof(FuncInfo));
            //     if (pFuncInfo->Address == rehookAddr && pFuncInfo->HookStatus == 0) {
            //         DWORD oldProtect;
            //         if (!VirtualProtect((LPVOID)pFuncInfo->Address, 1, PAGE_EXECUTE_READWRITE, &oldProtect)) {
            //             printf("VirtualProtect failed(rehook): %lu\n", GetLastError());
            //             // 即便失败，也清掉TLS，避免死循环
            //             SetThreadRehookAddr(0);
            //             return EXCEPTION_CONTINUE_SEARCH;
            //         }
            //         *(BYTE*)pFuncInfo->Address = 0xCC; // 重新写入断点
            //         FlushInstructionCache(GetCurrentProcess(), (LPCVOID)pFuncInfo->Address, 1);
            //         DWORD temp;
            //         VirtualProtect((LPVOID)pFuncInfo->Address, 1, oldProtect, &temp);
            //
            //         pFuncInfo->HookStatus = 1;
            //         SetThreadRehookAddr(0);
            //
            //         // （可选）清除TF，通常在引发异常时CPU已清，保持显式更稳妥
            //         ExceptionInfo->ContextRecord->EFlags &= ~0x100;
            //
            //         return EXCEPTION_CONTINUE_EXECUTION;
            //     }
            // }
            // 没找到匹配，也清掉以免反复进入
            SetThreadRehookAddr(0);
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        // 非我们的单步，交给后续处理
    }

    return EXCEPTION_CONTINUE_SEARCH;
}



BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
    switch (ul_reason_for_call)
    {
        case DLL_PROCESS_ATTACH:
            DLlInit();
            // char * buffer = "Hello From Client";
            // PipeWrite(buffer, strlen(buffer) + 1);
            break;
        case DLL_PROCESS_DETACH:
            // 在这里可以恢复钩子
            break;
        default:
            break;
    }
    return TRUE;
}