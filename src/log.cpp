#include "log.h"

namespace gyro {

static FILE* g_file = nullptr;
static CRITICAL_SECTION g_cs;

void log_open(HMODULE dll) {
    InitializeCriticalSection(&g_cs);
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(dll, path, MAX_PATH);
    while (n && path[n - 1] != L'\\') --n;
    path[n] = 0;
    lstrcatW(path, L"cp2077_gyro.log");
    g_file = _wfopen(path, L"w");
}

void log(const char* fmt, ...) {
    if (!g_file) return;
    EnterCriticalSection(&g_cs);
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(g_file, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list a;
    va_start(a, fmt);
    vfprintf(g_file, fmt, a);
    va_end(a);
    fputc('\n', g_file);
    fflush(g_file);
    LeaveCriticalSection(&g_cs);
}

}  // namespace gyro
