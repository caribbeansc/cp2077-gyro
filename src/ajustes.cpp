#include "ajustes.h"

#include <cstdlib>

#include "log.h"

namespace gyro {
namespace {

Ajustes g_aj;
wchar_t g_ruta[MAX_PATH];

float leer_float(const wchar_t* clave, float defecto) {
    wchar_t buf[64];
    GetPrivateProfileStringW(L"Giroscopio", clave, L"", buf, 64, g_ruta);
    if (!buf[0]) return defecto;
    return wcstof(buf, nullptr);
}

int leer_int(const wchar_t* clave, int defecto) { return GetPrivateProfileIntW(L"Giroscopio", clave, defecto, g_ruta); }

}  // namespace

void ajustes_cargar(HMODULE dll) {
    DWORD n = GetModuleFileNameW(dll, g_ruta, MAX_PATH);
    while (n && g_ruta[n - 1] != L'\\') --n;
    g_ruta[n] = 0;
    lstrcatW(g_ruta, L"cp2077_gyro.ini");
    g_aj.activo = leer_int(L"Activo", 1) != 0;
    g_aj.escala_x = leer_float(L"EscalaX", g_aj.escala_x);
    g_aj.escala_y = leer_float(L"EscalaY", g_aj.escala_y);
    g_aj.eje_vertical = leer_int(L"EjeVertical", g_aj.eje_vertical);
    g_aj.eje_cabeceo = leer_int(L"EjeCabeceo", g_aj.eje_cabeceo);
    g_aj.signo_x = leer_int(L"InvertirX", 0) ? -1.f : 1.f;
    g_aj.signo_y = leer_int(L"InvertirY", 0) ? -1.f : 1.f;
    g_aj.espacio_jugador = leer_int(L"EspacioJugador", 1) != 0;
    g_aj.fuente_velocidad = leer_int(L"FuenteVelocidad", 1) != 0;
    log("ajustes: activo %d, escala %.3f/%.3f, ejes vertical %d cabeceo %d, signos %.0f/%.0f, espacio %s, fuente %s",
        g_aj.activo, g_aj.escala_x, g_aj.escala_y, g_aj.eje_vertical, g_aj.eje_cabeceo, g_aj.signo_x, g_aj.signo_y,
        g_aj.espacio_jugador ? "jugador" : "local", g_aj.fuente_velocidad ? "velocidad" : "cuaternión");
}

const Ajustes& ajustes() { return g_aj; }

}  // namespace gyro
