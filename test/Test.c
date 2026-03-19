#include<windows.h>
#include<stdio.h>

#include "TestDll.h"

int main() {
    printf("PID %d\n", GetCurrentProcessId());

    for (;;) {
        WCHAR buffer[30] = {0};
        wsprintf(buffer, L"add func result :: %d", add(1, 2));
        wprintf(L"%s\n", buffer);
        Sleep(3000);
        memset(buffer, 0, sizeof(buffer));
        wsprintf(buffer, L"sub func result :: %d", sub(4, 3));
        wprintf(L"%s\n", buffer);
        Sleep(3000);
        memset(buffer, 0, sizeof(buffer));
        wsprintf(buffer, L"mul func result :: %d", mul(2, 3));
        wprintf(L"%s\n", buffer);
        Sleep(3000);

        HANDLE handle = CreateFileA("test.txt", GENERIC_READ, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        printf("open test.txt\n");
        Sleep(3000);

        WriteFile(handle, "hello world", 11, NULL, NULL);
        printf("write test.txt\n");
        Sleep(3000);

        CloseHandle(handle);
        Sleep(3000);
    }
}
