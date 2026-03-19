#define API_EXPORTS
#include "TestDll.h"

DWORD add(DWORD a, DWORD b) {
    return a + b;
}

DWORD sub(DWORD a, DWORD b) {
    return a - b;
}

DWORD mul(DWORD a, DWORD b) {
    return a * b;
}