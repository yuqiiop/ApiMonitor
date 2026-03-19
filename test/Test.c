#include<windows.h>
#include<stdio.h>

#include "TestDll.h"

int main() {
    printf("PID %d", GetCurrentProcessId());

    for (;;) {
        WCHAR buffer[30] = {0};
        wsprintf(buffer, L"add func result :: %d", add(1, 2));
        MessageBox(NULL, buffer, L"add func", 0);
        Sleep(3000);
        memset(buffer, 0, sizeof(buffer));
        wsprintf(buffer, L"sub func result :: %d", sub(4, 3));
        MessageBox(NULL, buffer, L"sub func", 0);
        Sleep(3000);
        memset(buffer, 0, sizeof(buffer));
        wsprintf(buffer, L"mul func result :: %d", mul(2, 3));
        MessageBox(NULL, buffer, L"mul func", 0);
        Sleep(3000);
    }
}
