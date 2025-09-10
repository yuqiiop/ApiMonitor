#include<windows.h>

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
    switch (ul_reason_for_call)
    {
        case DLL_PROCESS_ATTACH:


            break;
        case DLL_PROCESS_DETACH:
            // 在这里可以恢复钩子
            break;
        default:
            break;
    }
    return TRUE;
}