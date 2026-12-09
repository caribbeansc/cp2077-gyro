// version.dll proxy: the game loads this DLL instead of the system one (WINEDLLOVERRIDES="version=n,b" on Proton).
// Every export jumps to the real function in the system version.dll.
#include <windows.h>

extern "C" {
FARPROC g_real_version[17] = {};
}

static const char* const kNames[17] = {
    "GetFileVersionInfoA",      "GetFileVersionInfoByHandle", "GetFileVersionInfoExA",   "GetFileVersionInfoExW",
    "GetFileVersionInfoSizeA",  "GetFileVersionInfoSizeExA",  "GetFileVersionInfoSizeExW", "GetFileVersionInfoSizeW",
    "GetFileVersionInfoW",      "VerFindFileA",               "VerFindFileW",            "VerInstallFileA",
    "VerInstallFileW",          "VerLanguageNameA",           "VerLanguageNameW",        "VerQueryValueA",
    "VerQueryValueW",
};

bool load_real_version() {
    wchar_t path[MAX_PATH];
    UINT n = GetSystemDirectoryW(path, MAX_PATH);
    if (!n || n > MAX_PATH - 20) return false;
    lstrcatW(path, L"\\version.dll");
    HMODULE h = LoadLibraryW(path);
    if (!h) return false;
    for (int i = 0; i < 17; ++i) g_real_version[i] = GetProcAddress(h, kNames[i]);
    return true;
}
