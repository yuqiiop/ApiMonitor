#include<stdio.h>
#include "ApiMonitor.h"
#include <Windows.h>
void SaveIconAsBitmap(HICON hIcon, const char* outputPath) {
    ICONINFO iconInfo;
    GetIconInfo(hIcon, &iconInfo);

    BITMAP bmp;
    GetObject(iconInfo.hbmColor, sizeof(BITMAP), &bmp);

    // 创建 BITMAPFILEHEADER 和 BITMAPINFOHEADER
    BITMAPFILEHEADER bmfHeader = {0};
    BITMAPINFOHEADER bi = {0};
    bi.biSize = sizeof(BITMAPINFOHEADER);
    bi.biWidth = bmp.bmWidth;
    bi.biHeight = bmp.bmHeight;
    bi.biPlanes = 1;
    bi.biBitCount = 32; // ARGB
    bi.biCompression = BI_RGB;

    DWORD dwSize = bmp.bmWidth * bmp.bmHeight * 4; // 32-bit = 4 bytes per pixel
    BYTE* pBits = malloc(dwSize);
    GetBitmapBits(iconInfo.hbmColor, dwSize, pBits);

    // 写入 BMP 文件
    HANDLE hFile = CreateFileA(outputPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile != INVALID_HANDLE_VALUE) {
        DWORD dwWritten;
        WriteFile(hFile, &bmfHeader, sizeof(BITMAPFILEHEADER), &dwWritten, NULL);
        WriteFile(hFile, &bi, sizeof(BITMAPINFOHEADER), &dwWritten, NULL);
        WriteFile(hFile, pBits, dwSize, &dwWritten, NULL);
        CloseHandle(hFile);
    }

    free(pBits);
    DeleteObject(iconInfo.hbmColor);
    DeleteObject(iconInfo.hbmMask);
}

VOID AnalysisFuncInfo() {
    if (!g_DllList) return;
    PDllInfo pTemp = g_DllList;
    for (DWORD i = 0; i < g_DllCount; i++) {
        printf("Dll Name : %ls\n", pTemp->Name);
        PFuncInfo pFuncInfo = pTemp->FuncList;
        for (DWORD j = 0; j < pTemp->FuncCount; j++) {
            printf("Func Name : %s\n", pFuncInfo->Name);
            printf("Func Address : %p\n", pFuncInfo->Address);
            printf("Func First Asm : 0x%02x\n", pFuncInfo->FirstAsm);
            pFuncInfo++;
        }
        pTemp = pTemp->Next;
    }
}
int main() {
    wprintf(L"Please input process id: ");
    DWORD processId;
    scanf_s("%d", &processId);
    InitModuleInfo(processId);
    AnalysisFuncInfo();
    return 0;
}



// 窗口过程函数
// LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
//     switch (message) {
//         case WM_CREATE: {
//             InitProcessInfo();
//             break;
//         }
//         case WM_PAINT: {
//             PAINTSTRUCT ps;
//             HDC hdc = BeginPaint(hWnd, &ps);
//             WCHAR info[256] = {0};
//             HICON hIcon = NULL;
//             while (GetNextProcessInfo(info, &hIcon)) {
//                 if (hIcon) {
//                     wprintf(L"%ls\n", info);
//                     // SaveIconAsBitmap(hIcon, "icon.bmp");
//                     DrawIcon(hdc, 50, 50, hIcon);
//                     DestroyIcon(hIcon); // 释放图标资源
//                     break;
//                 }
//             }
//
//             EndPaint(hWnd, &ps);
//             break;
//         }
//         case WM_DESTROY:
//             CleanProcessInfo();
//             PostQuitMessage(0);
//             break;
//         default:
//             return DefWindowProc(hWnd, message, wParam, lParam);
//     }
//     return 0;
// }
//
// int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
//     // 注册窗口类
//     WNDCLASS wc = {0};
//     wc.lpfnWndProc = WndProc;
//     wc.hInstance = hInstance;
//     wc.lpszClassName = "MyWindowClass";
//     RegisterClass(&wc);
//
//     // 创建窗口
//     HWND hWnd = CreateWindow("MyWindowClass", "Icon Display Example",
//                              WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
//                              400, 300, NULL, NULL, hInstance, NULL);
//     ShowWindow(hWnd, nCmdShow);
//
//     // 消息循环
//     MSG msg;
//     while (GetMessage(&msg, NULL, 0, 0)) {
//         TranslateMessage(&msg);
//         DispatchMessage(&msg);
//     }
//
//     return (int)msg.wParam;
// }