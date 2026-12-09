#include "ajustes.h"

#include <cstdlib>

#include "log.h"

namespace gyro {
namespace {

Ajustes g_aj;
wchar_t g_ruta[MAX_PATH];
FILETIME g_fecha{};

float leer_float(const wchar_t* seccion, const wchar_t* clave, float defecto) {
    wchar_t buf[64];
    GetPrivateProfileStringW(seccion, clave, L"", buf, 64, g_ruta);
    return buf[0] ? wcstof(buf, nullptr) : defecto;
}

int leer_int(const wchar_t* seccion, const wchar_t* clave, int defecto) {
    return GetPrivateProfileIntW(seccion, clave, defecto, g_ruta);
}

void leer() {
    Ajustes a;
    a.activo = leer_int(L"Giroscopio", L"Activo", 1) != 0;
    a.invertir_x = leer_int(L"Giroscopio", L"InvertirX", 0) != 0;
    a.invertir_y = leer_int(L"Giroscopio", L"InvertirY", 0) != 0;
    a.escala = leer_float(L"Giroscopio", L"Escala", a.escala);
    a.fps_referencia = leer_float(L"Giroscopio", L"FotogramasReferencia", a.fps_referencia);
    a.registro = leer_int(L"Giroscopio", L"Registro", 1);
    a.prueba_x = leer_float(L"Prueba", L"GiroX", 0);
    a.prueba_y = leer_float(L"Prueba", L"GiroY", 0);
    a.prueba_forzar = leer_int(L"Prueba", L"Forzar", 0) != 0;
    g_aj = a;
    log("ajustes: activo %d, invertir %d/%d, escala %.2f, referencia %.0f fps, registro %d, prueba %.1f/%.1f forzar %d",
        a.activo, a.invertir_x, a.invertir_y, a.escala, a.fps_referencia, a.registro, a.prueba_x, a.prueba_y,
        a.prueba_forzar);
}

bool fecha(FILETIME& f) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(g_ruta, GetFileExInfoStandard, &d)) return false;
    f = d.ftLastWriteTime;
    return true;
}

}  // namespace

void ajustes_cargar(HMODULE dll) {
    DWORD n = GetModuleFileNameW(dll, g_ruta, MAX_PATH);
    while (n && g_ruta[n - 1] != L'\\') --n;
    g_ruta[n] = 0;
    lstrcatW(g_ruta, L"cp2077_gyro.ini");
    fecha(g_fecha);
    leer();
}

void ajustes_recargar() {
    static ULONGLONG siguiente = 0;
    const ULONGLONG ahora = GetTickCount64();
    if (ahora < siguiente || !g_ruta[0]) return;
    siguiente = ahora + 1000;
    FILETIME f;
    if (!fecha(f) || CompareFileTime(&f, &g_fecha) == 0) return;
    g_fecha = f;
    leer();
}

const Ajustes& ajustes() { return g_aj; }

}  // namespace gyro
