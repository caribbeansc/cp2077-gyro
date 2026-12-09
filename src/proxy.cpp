// Proxy de version.dll: el juego carga esta DLL en lugar de la del sistema (WINEDLLOVERRIDES="version=n,b" en Proton).
// Cada exportación salta a la función real de la version.dll del sistema. Si el mod se carga como .asi desde otro
// cargador, esto no se usa.
#include <windows.h>

extern "C" {
FARPROC g_version_real[17] = {};
}

static const char* const kNombres[17] = {
    "GetFileVersionInfoA",      "GetFileVersionInfoByHandle", "GetFileVersionInfoExA",   "GetFileVersionInfoExW",
    "GetFileVersionInfoSizeA",  "GetFileVersionInfoSizeExA",  "GetFileVersionInfoSizeExW", "GetFileVersionInfoSizeW",
    "GetFileVersionInfoW",      "VerFindFileA",               "VerFindFileW",            "VerInstallFileA",
    "VerInstallFileW",          "VerLanguageNameA",           "VerLanguageNameW",        "VerQueryValueA",
    "VerQueryValueW",
};

bool cargar_version_real() {
    wchar_t ruta[MAX_PATH];
    UINT n = GetSystemDirectoryW(ruta, MAX_PATH);
    if (!n || n > MAX_PATH - 20) return false;
    lstrcatW(ruta, L"\\version.dll");
    HMODULE h = LoadLibraryW(ruta);
    if (!h) return false;
    for (int i = 0; i < 17; ++i) g_version_real[i] = GetProcAddress(h, kNombres[i]);
    return true;
}
