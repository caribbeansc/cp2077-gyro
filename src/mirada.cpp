// La rama de giroscopio de la función de mirada, que la versión de PC no tiene.
//
// La función de mirada del jugador (hash 2761697535; en Switch 2, 0x2314dc0) calcula en cada fotograma cuánto gira la
// cámara: busca en la lista de acciones CameraX/Y (stick) y CameraMouseX/Y (ratón) y devuelve
//
//     guiñada = -f * (stick + ratón)        cabeceo = f * (stick + ratón)
//
// La de Switch 2 tiene además una rama para CameraGyroX/Y, que se suma al stick (el stick conserva su aceleración y
// su ayuda al apuntado; el giroscopio va aparte, como un ratón):
//
//     Gguiñada = k * cfg[0x40] * cfg[0x48] * CameraGyroX          cfg[0x40], cfg[0x44]: sensibilidad H y V del menú
//     Gcabeceo = k * cfg[0x44] * cfg[0x4c] * CameraGyroY          cfg[0x48], cfg[0x4c]: +1, o -1 con el eje invertido
//     zoomG    = zoom > 1 ? (modo «al apuntar» ? 1 : ZoomSensitivity) / zoom : 1
//     guiñada  = -f * (stick + Gguiñada * zoomG)       cabeceo = f * (stick + Gcabeceo * zoomG)
//
// k es el mismo valor de TweakDB que multiplica al ratón (self+0x5c) y f la misma curva de dilatación del tiempo
// (self+0xa8). Disparando, el giro hacia abajo usa GyroAimingShootSensitivityDown en lugar de la sensibilidad
// vertical. En un nido de francotirador el giroscopio se multiplica por 1,5 (por 0,5 con zoom).
//
// El mod engancha la función y, después del original, suma esa rama a la salida con los valores de giro.cpp.
// La llaman la actualización de la mirada en primera persona (4250476093) y la de un dispositivo controlado
// (858921847); solo se actúa dentro de ellas.
#include "mirada.h"

#include <windows.h>
#include <MinHook.h>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "ajustes.h"
#include "direcciones.h"
#include "giro.h"
#include "log.h"
#include "menu.h"
#include "reglas.h"

namespace gyro {
namespace {

constexpr uint32_t kHashMirada = 2761697535;       // entrada de mirada del fotograma
constexpr uint32_t kHashPrimeraPersona = 4250476093;
constexpr uint32_t kHashDispositivo = 858921847;
constexpr uint32_t kHashFlat = 3713993698;         // float de TweakDB a partir de su referencia
constexpr uint32_t kHashCurva = 2142967097;        // evalúa una curva

using Mirada_t = float*(__fastcall*)(void* self, float* out, float* dt, float* zoom, void* a5, void* acciones);
using Actualizar_t = void*(__fastcall*)(void* a, void* b, void* c, void* d);
using Flat_t = float(__fastcall*)(void* ref);
using Curva_t = float(__fastcall*)(void* curva, float x);

Mirada_t g_mirada = nullptr;
Actualizar_t g_primera = nullptr, g_dispositivo = nullptr;
Flat_t g_flat = nullptr;
Curva_t g_curva = nullptr;
DWORD g_tls = TLS_OUT_OF_INDEXES;  // 0 fuera de las actualizaciones, 1 primera persona, 2 dispositivo

struct {
    unsigned llamadas = 0, primera = 0, dispositivo = 0, con_giro = 0, sin_dueno = 0, sin_acciones = 0;
    float px_h = 0, px_v = 0, grados_h = 0, grados_v = 0;
    float k = 0, f = 0, zoom = 0, gz = 0;
    float cfg[6] = {};
    float salida_h = 0, salida_v = 0;
    bool cfg_avisado = false;
} g_d;

// Escribe las opciones del menú donde las escribe el código de ajustes de Switch 2 (0x1fd139c): los cuatro floats
// del bloque de sensibilidad que la versión de PC deja a 0. En PC el bloque está en objeto+0x6c0 (campos +0x700).
void escribir_cfg(char* fuente, float sens_h, float sens_v, float signo_x, float signo_y) {
    using Cfg_t = char*(__fastcall*)(void*);
    char* cfg = reinterpret_cast<Cfg_t>((*reinterpret_cast<void***>(fuente))[0x340 / 8])(fuente);
    if (!cfg || cfg - fuente != 0x6c0) {
        if (!g_d.cfg_avisado) {
            log("mirada: el bloque de sensibilidad no está donde se esperaba (%p respecto a %p); no lo relleno", cfg,
                fuente);
            g_d.cfg_avisado = true;
        }
        return;
    }
    float* c = reinterpret_cast<float*>(cfg);
    c[0x40 / 4] = sens_h;
    c[0x44 / 4] = sens_v;
    c[0x48 / 4] = signo_x;
    c[0x4c / 4] = signo_y;
    for (int i = 0; i < 6; ++i) g_d.cfg[i] = c[2 + i];  // +0x8..+0x1c: ratón y mando, para el registro
}

void rama_giroscopio(void* self, float* out, const float* dt, const float* zoom, void* acciones, const Giro& g) {
    auto** s = reinterpret_cast<void**>(self);
    void* dueno = s[0];
    const int* refs = static_cast<const int*>(s[1]);
    char* fuente = static_cast<char*>(s[2]);
    if (!dueno || !refs || *refs == 0 || !fuente) {  // igual que el original: sin jugador vivo no hay entrada
        ++g_d.sin_dueno;
        return;
    }
    const OpcionesMenu& op = menu_opciones();
    const float sens_v = (g.arriba < 0 && reglas_disparando()) ? op.disparo_abajo : op.sens_v;
    const float signo_x = op.invertir_x ? -1.f : 1.f, signo_y = op.invertir_y ? -1.f : 1.f;
    escribir_cfg(fuente, op.sens_h, sens_v, signo_x, signo_y);
    if (!acciones) {  // el juego no entrega entrada de cámara este fotograma
        ++g_d.sin_acciones;
        return;
    }
    if (g.izquierda == 0 && g.arriba == 0) return;

    const float k = g_flat(static_cast<char*>(self) + 0x5c);
    const float z = zoom ? *zoom : 1.f;
    float gz = z > 1.f ? (op.modo == ModoGiro::AlApuntar ? 1.f : op.zoom) / z : 1.f;
    if (reglas_nido()) gz *= z > 1.f ? 0.5f : 1.5f;
    void* curva = *reinterpret_cast<void**>(static_cast<char*>(self) + 0xa8);
    const float f = (curva && dt) ? g_curva(curva, dt[1]) : 1.f;

    // CameraGyroX = -izquierda (IK_GyroX oficial = -H); CameraGyroY = arriba (IK_GyroY con «invertRelative»).
    const float g_guinada = k * op.sens_h * signo_x * -g.izquierda;
    const float g_cabeceo = k * sens_v * signo_y * g.arriba;
    const float d_guinada = -f * g_guinada * gz, d_cabeceo = f * g_cabeceo * gz;
    out[2] += d_guinada;
    out[1] += d_cabeceo;

    ++g_d.con_giro;
    g_d.px_h += g.izquierda;
    g_d.px_v += g.arriba;
    g_d.grados_h += d_guinada;
    g_d.grados_v += d_cabeceo;
    g_d.k = k;
    g_d.f = f;
    g_d.zoom = z;
    g_d.gz = gz;
}

float* __fastcall mirada_gancho(void* self, float* out, float* dt, float* zoom, void* a5, void* acciones) {
    float* r = g_mirada(self, out, dt, zoom, a5, acciones);
    ++g_d.llamadas;
    const intptr_t ambito = reinterpret_cast<intptr_t>(TlsGetValue(g_tls));
    if (ambito == 0 || !r || !self) return r;
    ++(ambito == 1 ? g_d.primera : g_d.dispositivo);
    const Giro g = giro_tomar(ambito == 1 ? Camara::PrimeraPersona : Camara::Dispositivo);
    rama_giroscopio(self, r, dt, zoom, acciones, g);
    g_d.salida_h = std::fmax(g_d.salida_h, std::fabs(r[2]));
    g_d.salida_v = std::fmax(g_d.salida_v, std::fabs(r[1]));
    return r;
}

template <int Ambito, Actualizar_t* Original>
void* __fastcall actualizar_gancho(void* a, void* b, void* c, void* d) {
    void* antes = TlsGetValue(g_tls);
    TlsSetValue(g_tls, reinterpret_cast<void*>(intptr_t(Ambito)));
    void* r = (*Original)(a, b, c, d);
    TlsSetValue(g_tls, antes);
    return r;
}

bool enganchar(uint32_t hash, void* gancho, void** original, const char* nombre) {
    const uintptr_t f = direccion(hash);
    if (!f || MH_CreateHook(reinterpret_cast<void*>(f), gancho, original) != MH_OK ||
        MH_EnableHook(reinterpret_cast<void*>(f)) != MH_OK) {
        log("mirada: no se pudo enganchar %s (hash %u, %p)", nombre, hash, (void*)f);
        return false;
    }
    log("mirada: %s enganchada en %p", nombre, (void*)f);
    return true;
}

}  // namespace

bool mirada_instalar() {
    g_flat = reinterpret_cast<Flat_t>(direccion(kHashFlat));
    g_curva = reinterpret_cast<Curva_t>(direccion(kHashCurva));
    const uintptr_t m = direccion(kHashMirada);
    if (!g_flat || !g_curva || !m) {
        log("mirada: faltan direcciones (flat %p, curva %p, mirada %p)", (void*)g_flat, (void*)g_curva, (void*)m);
        return false;
    }
    // La función esperada empieza por «mov [rsp+0x20], r9; mov [rsp+0x18], r8». Si el juego cambia, no se toca.
    static const unsigned char kInicio[10] = {0x4c, 0x89, 0x4c, 0x24, 0x20, 0x4c, 0x89, 0x44, 0x24, 0x18};
    if (memcmp(reinterpret_cast<const void*>(m), kInicio, sizeof kInicio) != 0) {
        log("mirada: la función de mirada no es la esperada; esta versión del juego no está soportada");
        return false;
    }
    g_tls = TlsAlloc();
    if (g_tls == TLS_OUT_OF_INDEXES) return false;
    if (!enganchar(kHashMirada, reinterpret_cast<void*>(&mirada_gancho), reinterpret_cast<void**>(&g_mirada),
                   "la entrada de mirada"))
        return false;
    const bool a = enganchar(kHashPrimeraPersona, reinterpret_cast<void*>(&actualizar_gancho<1, &g_primera>),
                             reinterpret_cast<void**>(&g_primera), "la mirada en primera persona");
    enganchar(kHashDispositivo, reinterpret_cast<void*>(&actualizar_gancho<2, &g_dispositivo>),
              reinterpret_cast<void**>(&g_dispositivo), "la vista de dispositivos controlados");
    return a;
}

void mirada_informe() {
    if (g_d.llamadas)
        log("mirada: %u llamadas (%u en primera persona, %u en dispositivo), %u con giro, %u sin jugador, %u sin "
            "acciones; giro %.1f/%.1f px -> %.2f/%.2f grados (guiñada/cabeceo); k %.5f, f %.2f, zoom %.2f, zoomG %.2f; "
            "ratón %.4f/%.4f x %.3f/%.3f, mando %.3f/%.3f; salida máx %.2f/%.2f",
            g_d.llamadas, g_d.primera, g_d.dispositivo, g_d.con_giro, g_d.sin_dueno, g_d.sin_acciones, g_d.px_h,
            g_d.px_v, g_d.grados_h, g_d.grados_v, g_d.k, g_d.f, g_d.zoom, g_d.gz, g_d.cfg[0], g_d.cfg[1], g_d.cfg[4],
            g_d.cfg[5], g_d.cfg[2], g_d.cfg[3], g_d.salida_h, g_d.salida_v);
    g_d.llamadas = g_d.primera = g_d.dispositivo = g_d.con_giro = g_d.sin_dueno = g_d.sin_acciones = 0;
    g_d.px_h = g_d.px_v = g_d.grados_h = g_d.grados_v = g_d.salida_h = g_d.salida_v = 0;
}

}  // namespace gyro
