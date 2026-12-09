#include "log.h"

namespace gyro {

static FILE* g_f = nullptr;
static CRITICAL_SECTION g_cs;

void log_abrir(HMODULE dll) {
    InitializeCriticalSection(&g_cs);
    wchar_t ruta[MAX_PATH];
    DWORD n = GetModuleFileNameW(dll, ruta, MAX_PATH);
    while (n && ruta[n - 1] != L'\\') --n;
    ruta[n] = 0;
    lstrcatW(ruta, L"cp2077_gyro.log");
    g_f = _wfopen(ruta, L"w");
}

void log(const char* fmt, ...) {
    if (!g_f) return;
    EnterCriticalSection(&g_cs);
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(g_f, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list a;
    va_start(a, fmt);
    vfprintf(g_f, fmt, a);
    va_end(a);
    fputc('\n', g_f);
    fflush(g_f);
    LeaveCriticalSection(&g_cs);
}

}  // namespace gyro
