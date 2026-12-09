#include "entrada.h"

#include <windows.h>
#include <MinHook.h>
#include <cmath>

#include "ajustes.h"
#include "direcciones.h"
#include "gyro_math.h"
#include "log.h"
#include "menu.h"
#include "steam_gyro.h"

namespace gyro {

float g_gatillo_izq = 0, g_gatillo_der = 0;

namespace {

// Hashes estables (cyberpunk2077_addresses.json).
constexpr uint32_t kHashXInputActualizar = 3617596257;  // dispositivo XInput: lee el mando y añade eventos
constexpr uint32_t kHashListaRealloc = 2057311186;      // red::DynamicBuffer::ResizeBuffer (DynArray_Realloc)
constexpr uint32_t kHashMoverEventos = 4162133372;      // función de copia de InputEvent para el realloc

using Actualizar_t = uint64_t(__fastcall*)(void* dispositivo, ListaEventos* lista, void* origen);
using Realloc_t = void(__fastcall*)(ListaEventos*, uint32_t capacidad, uint32_t tam_elem, uint32_t alineacion,
                                    void* mover);

Actualizar_t g_original = nullptr;
Realloc_t g_realloc = nullptr;
void* g_mover = nullptr;
ConversorGiro g_conv;

// Diagnóstico: resumen cada segundo.
struct {
    ULONGLONG siguiente = 0;
    unsigned llamadas = 0, inyectados = 0, sin_steam = 0;
    float suma_x = 0, suma_y = 0;
    void* ultimo_disp = nullptr;
    uint64_t ultimo_indice = ~0ull;
} g_diag;

bool anadir(ListaEventos* lista, const InputEvent& ev) {
    if (lista->tam + 1 > lista->capacidad) {
        uint32_t nueva = lista->capacidad + lista->capacidad / 2;
        if (nueva < lista->tam + 4) nueva = lista->tam + 4;
        g_realloc(lista, nueva, sizeof(InputEvent), 8, lista->tam ? g_mover : nullptr);
        if (lista->tam + 1 > lista->capacidad) return false;
    }
    lista->datos[lista->tam++] = ev;
    return true;
}

InputEvent evento_eje(uint32_t tecla, float valor, void* dispositivo, void* origen) {
    InputEvent e{};
    e.tecla = tecla;
    e.accion = 3;
    e.valor = valor;
    e.tipo = 1;
    e.origen = reinterpret_cast<uint64_t>(origen);
    e.indice = *reinterpret_cast<uint32_t*>(static_cast<char*>(dispositivo) + 8);
    return e;
}

uint64_t __fastcall actualizar_gancho(void* dispositivo, ListaEventos* lista, void* origen) {
    const uint32_t antes = lista ? lista->tam : 0;
    const uint64_t r = g_original(dispositivo, lista, origen);
    // Gatillos de este fotograma (el juego solo crea sus eventos si alguno no está en reposo).
    if (lista) {
        float lt = 0, rt = 0;
        for (uint32_t i = antes; i < lista->tam; ++i) {
            const InputEvent& e = lista->datos[i];
            if (e.accion == 3 && e.tecla == kIK_Pad_LeftTrigger) lt = e.valor;
            if (e.accion == 3 && e.tecla == kIK_Pad_RightTrigger) rt = e.valor;
        }
        g_gatillo_izq = lt;
        g_gatillo_der = rt;
    }
    ++g_diag.llamadas;
    const Ajustes& aj = ajustes();
    const uint64_t indice = *reinterpret_cast<uint32_t*>(static_cast<char*>(dispositivo) + 8);
    if (dispositivo != g_diag.ultimo_disp || indice != g_diag.ultimo_indice) {
        log("entrada: dispositivo XInput %p, índice %llu", dispositivo, (unsigned long long)indice);
        g_diag.ultimo_disp = dispositivo;
        g_diag.ultimo_indice = indice;
    }
    if (aj.activo && lista) {
        const Movimiento m = steam_leer();
        if (!m.valido) {
            ++g_diag.sin_steam;
            g_conv.reiniciar();
        } else {
            const float n = std::sqrt(m.qw * m.qw + m.qx * m.qx + m.qy * m.qy + m.qz * m.qz);
            const Quat q = n > 0 ? Quat{m.qw / n, m.qx / n, m.qy / n, m.qz / n} : Quat{};
            const Vec3 acel{m.ax / 16384.f, m.ay / 16384.f, m.az / 16384.f};
            const GiroCamara g = g_conv.actualizar(q, acel);
            const OpcionesMenu& op = menu_opciones();
            // Eje de giro del menú oficial: guiñada, balanceo o los dos (espacio del jugador).
            float gx = op.eje == EjeGiro::Guinada ? g.guinada_local
                     : op.eje == EjeGiro::Balanceo ? g.balanceo
                                                   : g.guinada_jugador;
            float gy = g.cabeceo;
            // Estabilización (zona muerta suave por velocidad, grados/s): por debajo del umbral se atenúa en
            // proporción, así los temblores no mueven la cámara y los giros lentos siguen siendo posibles.
            LARGE_INTEGER t, f;
            QueryPerformanceCounter(&t);
            QueryPerformanceFrequency(&f);
            static LONGLONG t_prev = 0;
            const float dt = t_prev ? float(double(t.QuadPart - t_prev) / double(f.QuadPart)) : 0.f;
            t_prev = t.QuadPart;
            if (dt > 0 && dt < 0.5f && op.zona_muerta > 0) {
                const float vel = std::sqrt(gx * gx + gy * gy) / dt;
                const float k = std::fmin(1.f, vel / op.zona_muerta);
                gx *= k;
                gy *= k;
            }
            // Se entregan grados reales del mando; la sensibilidad, la inversión y cuándo se aplica los pone el
            // procesador de cámara oficial (camara.cpp) con las opciones del menú.
            const float x = gx * aj.escala_x;
            const float y = gy * aj.escala_y;
            if (x != 0 || y != 0) {
                bool ok = true;
                if (x != 0) ok &= anadir(lista, evento_eje(kIK_GyroX, x, dispositivo, origen));
                if (y != 0) ok &= anadir(lista, evento_eje(kIK_GyroY, y, dispositivo, origen));
                if (ok) ++g_diag.inyectados;
                g_diag.suma_x += std::fabs(x);
                g_diag.suma_y += std::fabs(y);
            }
        }
    }
    const ULONGLONG ahora = GetTickCount64();
    if (ahora >= g_diag.siguiente) {
        if (g_diag.siguiente)
            log("entrada: %u lecturas del mando/s, %u con giroscopio, %u sin Steam Input; giro |x| %.2f |y| %.2f",
                g_diag.llamadas, g_diag.inyectados, g_diag.sin_steam, g_diag.suma_x, g_diag.suma_y);
        g_diag.llamadas = g_diag.inyectados = g_diag.sin_steam = 0;
        g_diag.suma_x = g_diag.suma_y = 0;
        g_diag.siguiente = ahora + 1000;
    }
    return r;
}

}  // namespace

bool entrada_instalar() {
    const Ajustes& aj = ajustes();
    g_conv.eje_vertical = aj.eje_vertical;
    g_conv.eje_cabeceo = aj.eje_cabeceo;
    g_conv.signo_guinada = aj.signo_x;
    g_conv.signo_cabeceo = aj.signo_y;
    g_conv.espacio = aj.espacio_jugador ? Espacio::Jugador : Espacio::Local;

    const uintptr_t act = direccion(kHashXInputActualizar);
    g_realloc = reinterpret_cast<Realloc_t>(direccion(kHashListaRealloc));
    g_mover = reinterpret_cast<void*>(direccion(kHashMoverEventos));
    log("entrada: actualizar XInput %p, realloc %p, mover %p", (void*)act, (void*)g_realloc, g_mover);
    if (!act || !g_realloc || !g_mover) return false;
    // Comprobación de que el código es el esperado: empieza por push rbx; push r13; push r15.
    const unsigned char* c = reinterpret_cast<const unsigned char*>(act);
    if (!(c[0] == 0x40 && c[1] == 0x53) && !(c[0] == 0x53)) {
        log("entrada: el código en %p no es el esperado (%02x %02x %02x %02x); no engancho", (void*)act, c[0], c[1],
            c[2], c[3]);
        return false;
    }
    if (MH_Initialize() != MH_OK && MH_Initialize() != MH_ERROR_ALREADY_INITIALIZED) return false;
    if (MH_CreateHook(reinterpret_cast<void*>(act), reinterpret_cast<void*>(&actualizar_gancho),
                      reinterpret_cast<void**>(&g_original)) != MH_OK) {
        log("entrada: MH_CreateHook falló");
        return false;
    }
    if (MH_EnableHook(reinterpret_cast<void*>(act)) != MH_OK) {
        log("entrada: MH_EnableHook falló");
        return false;
    }
    log("entrada: enganchado");
    return true;
}

}  // namespace gyro
