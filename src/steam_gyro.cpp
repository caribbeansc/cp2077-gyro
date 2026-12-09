#include "steam_gyro.h"

#include <windows.h>
#include <cstdio>

#include "log.h"

namespace gyro {
namespace {

#pragma pack(push, 1)
struct MotionData {  // InputMotionData_t
    float qx, qy, qz, qw;
    float ax, ay, az;
    float vx, vy, vz;
};
#pragma pack(pop)

using Accesor_t = void*(__cdecl*)();
using Init_t = bool(__cdecl*)(void*, bool);
using RunFrame_t = void(__cdecl*)(void*, bool);
using Conectados_t = int(__cdecl*)(void*, uint64_t*);
using Movimiento_t = MotionData(__cdecl*)(void*, uint64_t);
using Tipo_t = int(__cdecl*)(void*, uint64_t);

void* g_input = nullptr;
Init_t g_init = nullptr;
RunFrame_t g_runframe = nullptr;
Conectados_t g_conectados = nullptr;
Movimiento_t g_movimiento = nullptr;
Tipo_t g_tipo = nullptr;
bool g_iniciado = false, g_fallo = false;
ULONGLONG g_siguiente = 0;
uint64_t g_ultimo_mando = ~0ull;

// El accesor devuelve nullptr mientras el juego no haya iniciado Steam (SteamAPI_Init).
void* llamar_accesor(Accesor_t a) { return a(); }

}  // namespace

bool steam_preparar() {
    if (g_iniciado) return true;
    if (g_fallo) return false;
    const ULONGLONG ahora = GetTickCount64();
    if (ahora < g_siguiente) return false;
    g_siguiente = ahora + 1000;
    HMODULE steam = GetModuleHandleW(L"steam_api64.dll");
    if (!steam) return false;
    if (!g_init) {
        g_init = reinterpret_cast<Init_t>(GetProcAddress(steam, "SteamAPI_ISteamInput_Init"));
        g_runframe = reinterpret_cast<RunFrame_t>(GetProcAddress(steam, "SteamAPI_ISteamInput_RunFrame"));
        g_conectados = reinterpret_cast<Conectados_t>(GetProcAddress(steam, "SteamAPI_ISteamInput_GetConnectedControllers"));
        g_movimiento = reinterpret_cast<Movimiento_t>(GetProcAddress(steam, "SteamAPI_ISteamInput_GetMotionData"));
        g_tipo = reinterpret_cast<Tipo_t>(GetProcAddress(steam, "SteamAPI_ISteamInput_GetInputTypeForHandle"));
        if (!g_init || !g_conectados || !g_movimiento) {
            log("steam: a steam_api64.dll le faltan funciones de Steam Input (Init %p, conectados %p, movimiento %p)",
                (void*)g_init, (void*)g_conectados, (void*)g_movimiento);
            g_fallo = true;
            return false;
        }
    }
    if (!g_input) {
        for (int v = 9; v >= 1 && !g_input; --v) {
            char nombre[40];
            snprintf(nombre, sizeof nombre, "SteamAPI_SteamInput_v%03d", v);
            auto a = reinterpret_cast<Accesor_t>(GetProcAddress(steam, nombre));
            if (!a) continue;
            g_input = llamar_accesor(a);
            if (g_input) log("steam: interfaz %s lista", nombre);
            else return false;  // el juego aún no ha iniciado Steam
        }
        if (!g_input) {
            log("steam: no hay accesor SteamAPI_SteamInput_v00N");
            g_fallo = true;
            return false;
        }
    }
    // bExplicitlyCallRunFrame = true: el mod llama a RunFrame en cada lectura, sin depender de SteamAPI_RunCallbacks.
    const bool ok = g_init(g_input, true);
    log("steam: ISteamInput::Init -> %d", ok);
    g_iniciado = ok;
    if (!ok) g_siguiente = ahora + 3000;
    return ok;
}

Movimiento steam_leer() {
    Movimiento m;
    if (!steam_preparar()) return m;
    if (g_runframe) g_runframe(g_input, false);
    uint64_t mandos[16] = {};
    const int n = g_conectados(g_input, mandos);
    if (n <= 0) {
        if (g_ultimo_mando != 0) log("steam: ningún mando conectado a Steam Input");
        g_ultimo_mando = 0;
        return m;
    }
    m.mando = mandos[0];
    m.tipo = g_tipo ? g_tipo(g_input, m.mando) : -1;
    if (m.mando != g_ultimo_mando) {
        log("steam: %d mando(s); uso el primero, handle %llx, tipo %d", n, (unsigned long long)m.mando, m.tipo);
        g_ultimo_mando = m.mando;
    }
    const MotionData d = g_movimiento(g_input, m.mando);
    m.qx = d.qx; m.qy = d.qy; m.qz = d.qz; m.qw = d.qw;
    m.ax = d.ax; m.ay = d.ay; m.az = d.az;
    m.vx = d.vx; m.vy = d.vy; m.vz = d.vz;
    m.valido = true;
    return m;
}

}  // namespace gyro
