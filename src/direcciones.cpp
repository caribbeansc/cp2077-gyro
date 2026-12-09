#include "direcciones.h"

#include <windows.h>
#include <cstdio>
#include <cstring>

#include "log.h"

namespace gyro {
namespace {

HANDLE g_fichero = INVALID_HANDLE_VALUE, g_mapa = nullptr;
const char* g_texto = nullptr;
size_t g_tam = 0;

const char* buscar(const char* ini, const char* fin, const char* aguja, size_t n) {
    while (ini + n <= fin) {
        const char* p = static_cast<const char*>(memchr(ini, aguja[0], size_t(fin - ini)));
        if (!p || p + n > fin) return nullptr;
        if (memcmp(p, aguja, n) == 0) return p;
        ini = p + 1;
    }
    return nullptr;
}

}  // namespace

bool direcciones_abrir() {
    wchar_t ruta[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, ruta, MAX_PATH);  // ...\bin\x64\Cyberpunk2077.exe
    while (n && ruta[n - 1] != L'\\') --n;
    ruta[n] = 0;
    lstrcatW(ruta, L"cyberpunk2077_addresses.json");
    g_fichero = CreateFileW(ruta, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (g_fichero == INVALID_HANDLE_VALUE) {
        log("direcciones: no se puede abrir cyberpunk2077_addresses.json (%lu)", GetLastError());
        return false;
    }
    LARGE_INTEGER t;
    GetFileSizeEx(g_fichero, &t);
    g_tam = size_t(t.QuadPart);
    g_mapa = CreateFileMappingW(g_fichero, nullptr, PAGE_READONLY, 0, 0, nullptr);
    g_texto = g_mapa ? static_cast<const char*>(MapViewOfFile(g_mapa, FILE_MAP_READ, 0, 0, 0)) : nullptr;
    if (!g_texto) {
        log("direcciones: no se puede mapear el json");
        return false;
    }
    const char* fin = g_texto + (g_tam < 200 ? g_tam : 200);
    log("direcciones: %.*s", int(buscar(g_texto, fin, "\",", 2) ? buscar(g_texto, fin, "\",", 2) - g_texto + 1 : 60), g_texto);
    return true;
}

uintptr_t direccion(uint32_t hash) {
    if (!g_texto) return 0;
    char aguja[40];
    const int n = snprintf(aguja, sizeof aguja, "{\"hash\": \"%u\",", hash);
    const char* p = buscar(g_texto, g_texto + g_tam, aguja, size_t(n));
    if (!p) {
        log("direcciones: hash %u no está en el json", hash);
        return 0;
    }
    const char* lim = p + 400 < g_texto + g_tam ? p + 400 : g_texto + g_tam;
    const char* o = buscar(p, lim, "\"offset\": \"", 11);
    unsigned seg = 0, off = 0;
    if (!o || sscanf(o + 11, "%x:%x", &seg, &off) != 2 || seg != 1) {
        log("direcciones: hash %u sin desplazamiento de código", hash);
        return 0;
    }
    const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    return base + 0x1000 + off;
}

void direcciones_cerrar() {
    if (g_texto) UnmapViewOfFile(g_texto);
    if (g_mapa) CloseHandle(g_mapa);
    if (g_fichero != INVALID_HANDLE_VALUE) CloseHandle(g_fichero);
    g_texto = nullptr;
    g_mapa = nullptr;
    g_fichero = INVALID_HANDLE_VALUE;
}

}  // namespace gyro
