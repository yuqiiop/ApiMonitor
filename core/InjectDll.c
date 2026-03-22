#include <Windows.h>

#define PipeName L"\\\\.\\pipe\\YuiiiTest"

HANDLE NamePipe = NULL;
PVOID g_VectoredHandler = NULL;

static DWORD g_TlsRehookSlot = TLS_OUT_OF_INDEXES;
static __forceinline void SetThreadRehookAddr(uintptr_t addr) {
    if (g_TlsRehookSlot != TLS_OUT_OF_INDEXES) TlsSetValue(g_TlsRehookSlot, (LPVOID)addr);
}
static __forceinline uintptr_t GetThreadRehookAddr() {
    if (g_TlsRehookSlot == TLS_OUT_OF_INDEXES) return 0;
    return (uintptr_t)TlsGetValue(g_TlsRehookSlot);
}

#include <winternl.h>

typedef NTSTATUS (NTAPI *PNT_READ_FILE)(HANDLE, HANDLE, PIO_APC_ROUTINE, PVOID, PIO_STATUS_BLOCK, PVOID, ULONG, PLARGE_INTEGER, PULONG);
typedef NTSTATUS (NTAPI *PNT_WRITE_FILE)(HANDLE, HANDLE, PIO_APC_ROUTINE, PVOID, PIO_STATUS_BLOCK, PVOID, ULONG, PLARGE_INTEGER, PULONG);

static PNT_READ_FILE pNtReadFile = NULL;
static PNT_WRITE_FILE pNtWriteFile = NULL;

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
        return FALSE;
    }
    return TRUE;
}

DWORD PipeRead(PVOID buffer, DWORD size) {
    IO_STATUS_BLOCK ioStatus;
    NTSTATUS status = pNtReadFile(NamePipe, NULL, NULL, NULL, &ioStatus, buffer, size, NULL, NULL);
    if (status != 0) {
        return FALSE;
    }
    return (DWORD)ioStatus.Information;
}

DWORD PipeWrite(PVOID buffer, DWORD size) {
    IO_STATUS_BLOCK ioStatus;
    NTSTATUS status = pNtWriteFile(NamePipe, NULL, NULL, NULL, &ioStatus, buffer, size, NULL, NULL);
    if (status != 0) {
        return FALSE;
    }
    return (DWORD)ioStatus.Information;
}

LONG NTAPI MY_VECTORED_EXCEPTION_HANDLER(PEXCEPTION_POINTERS ExceptionInfo);

VOID DLlInit() {
    pNtReadFile = (PNT_READ_FILE)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtReadFile");
    pNtWriteFile = (PNT_WRITE_FILE)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtWriteFile");
    g_TlsRehookSlot = TlsAlloc();
    ConnectNamePipe();
    g_VectoredHandler = AddVectoredExceptionHandler(1, MY_VECTORED_EXCEPTION_HANDLER);
}

LONG NTAPI MY_VECTORED_EXCEPTION_HANDLER(PEXCEPTION_POINTERS ExceptionInfo) {
    DWORD code = ExceptionInfo->ExceptionRecord->ExceptionCode;

    if (code == STATUS_BREAKPOINT) {
        // 异常触发地址即为设置断点的地址
        uintptr_t HookedFunc = (uintptr_t)ExceptionInfo->ExceptionRecord->ExceptionAddress;

        //将触发异常地址传递给server 获取原始字节
        PipeWrite(&HookedFunc, sizeof(HookedFunc));

        //接收原始首字节
        BYTE firstAsm = 0;
        if (PipeRead(&firstAsm, sizeof(firstAsm)) > 0 && firstAsm != 0) {
            DWORD oldProtect;
            if (VirtualProtect((LPVOID)HookedFunc, 1, PAGE_EXECUTE_READWRITE, &oldProtect)) {
                *(BYTE*)HookedFunc = firstAsm;
                FlushInstructionCache(GetCurrentProcess(), (LPCVOID)HookedFunc, 1);
                DWORD temp;
                VirtualProtect((LPVOID)HookedFunc, 1, oldProtect, &temp);
            }

            SetThreadRehookAddr(HookedFunc);
            ExceptionInfo->ContextRecord->EFlags |= 0x100; // TF

            // 恢复RIP为函数首地址
            ExceptionInfo->ContextRecord->Rip = HookedFunc;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
    }
    else if (code == STATUS_SINGLE_STEP) {
        uintptr_t rehookAddr = GetThreadRehookAddr();
        if (rehookAddr) {
            DWORD oldProtect;
            if (VirtualProtect((LPVOID)rehookAddr, 1, PAGE_EXECUTE_READWRITE, &oldProtect)) {
                *(BYTE*)rehookAddr = 0xCC; // 重新写入断点
                FlushInstructionCache(GetCurrentProcess(), (LPCVOID)rehookAddr, 1);
                DWORD temp;
                VirtualProtect((LPVOID)rehookAddr, 1, oldProtect, &temp);
            }

            SetThreadRehookAddr(0);
            ExceptionInfo->ContextRecord->EFlags &= ~0x100; // 清去TF标志
            return EXCEPTION_CONTINUE_EXECUTION;
        }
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
            if (g_VectoredHandler) {
                RemoveVectoredExceptionHandler(g_VectoredHandler);
                g_VectoredHandler = NULL;
            }
            if (NamePipe && NamePipe != INVALID_HANDLE_VALUE) {
                CloseHandle(NamePipe);
                NamePipe = NULL;
            }
            if (g_TlsRehookSlot != TLS_OUT_OF_INDEXES) {
                TlsFree(g_TlsRehookSlot);
                g_TlsRehookSlot = TLS_OUT_OF_INDEXES;
            }
            break;
        default:
            break;
    }
    return TRUE;
}
