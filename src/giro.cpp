#include "giro.h"

#include <windows.h>
#include <atomic>
#include <cmath>

#include "ajustes.h"
#include "log.h"
#include "menu.h"
#include "reglas.h"
#include "steam_gyro.h"

namespace gyro {
namespace {

// Velocidad angular de Steam Input: +-32768 = +-2000 grados/s. Ejes del mando (los mismos de nn::hid en Switch 2):
// X hacia la derecha (cabeceo, positivo = morro arriba), Y hacia delante (balanceo, positivo = inclinar a la derecha),
// Z hacia arriba (guiñada, positivo = girar a la izquierda).
constexpr float kVel = 2000.f / 32768.f;
// Switch 2 trata el giroscopio como un puntero: 90 grados recorren la pantalla (1920x1080).
constexpr float kPixH = 1920.f / 90.f, kPixV = 1080.f / 90.f;
constexpr int kFotogramasViejo = 3;

std::atomic<int> g_fotograma{0};

struct Acumulador {
    SRWLOCK cerrojo = SRWLOCK_INIT;
    Giro pendiente;
    int ultimo = -kFotogramasViejo;
};
Acumulador g_ac[3];

LONGLONG g_t_prev = 0;
bool g_hay_prev = false;
float g_vel_prev[3] = {0, 0, 0};

struct {
    ULONGLONG siguiente = 0;
    unsigned fotogramas = 0, sin_datos = 0, activos = 0, descartados = 0;
    float grados[3] = {0, 0, 0};   // giro del mando por eje, con signo
    float pix_h = 0, pix_v = 0;    // entregado
    float acel[3] = {0, 0, 0};
} g_d;

void diagnostico(const Ajustes& aj) {
    const ULONGLONG ahora = GetTickCount64();
    if (ahora < g_d.siguiente) return;
    if (g_d.siguiente && aj.registro >= 1 && g_d.fotogramas)
        log("giro: %u fotogramas (%u sin datos de Steam), %u activos, %u bajo el umbral; mando %.1f/%.1f/%.1f grados "
            "(cabeceo/balanceo/guiñada); entregado %.1f/%.1f px (izquierda/arriba); acel %.2f %.2f %.2f g",
            g_d.fotogramas, g_d.sin_datos, g_d.activos, g_d.descartados, g_d.grados[0], g_d.grados[1], g_d.grados[2],
            g_d.pix_h, g_d.pix_v, g_d.acel[0], g_d.acel[1], g_d.acel[2]);
    g_d.fotogramas = g_d.sin_datos = g_d.activos = g_d.descartados = 0;
    g_d.grados[0] = g_d.grados[1] = g_d.grados[2] = 0;
    g_d.pix_h = g_d.pix_v = 0;
    g_d.siguiente = ahora + (aj.registro >= 2 ? 1000 : 5000);
}

}  // namespace

void giro_fotograma() {
    g_fotograma.fetch_add(1);
    ajustes_recargar();
    const Ajustes& aj = ajustes();
    const OpcionesMenu& op = menu_opciones();

    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t);
    QueryPerformanceFrequency(&f);
    const float dt = g_t_prev ? float(double(t.QuadPart - g_t_prev) / double(f.QuadPart)) : 0.f;
    g_t_prev = t.QuadPart;
    const bool pausa = dt <= 0.f || dt > 0.1f;  // primer fotograma o vuelta de una pausa: no se integra

    ++g_d.fotogramas;
    float rot[3] = {0, 0, 0};  // grados girados en este fotograma, por eje del mando
    const Movimiento m = steam_leer();
    if (m.valido) {
        const float vel[3] = {m.vx * kVel, m.vy * kVel, m.vz * kVel};
        if (!pausa && g_hay_prev)
            for (int i = 0; i < 3; ++i) rot[i] = 0.5f * (vel[i] + g_vel_prev[i]) * dt * aj.escala;
        for (int i = 0; i < 3; ++i) g_vel_prev[i] = vel[i];
        g_hay_prev = true;
        g_d.acel[0] = m.ax / 16384.f;
        g_d.acel[1] = m.ay / 16384.f;
        g_d.acel[2] = m.az / 16384.f;
    } else {
        ++g_d.sin_datos;
        g_hay_prev = false;
    }
    for (int i = 0; i < 3; ++i) g_d.grados[i] += rot[i];

    // Eje de giro y conversión oficiales.
    float h = op.eje == EjeGiro::Guinada ? rot[2] : op.eje == EjeGiro::Balanceo ? -rot[1] : rot[2] - rot[1];
    float v = rot[0];
    if (aj.invertir_x) h = -h;
    if (aj.invertir_y) v = -v;
    if (!pausa) {  // giro sintético para probar sin mando
        h += aj.prueba_x * dt;
        v += aj.prueba_y * dt;
    }
    float px_h = h * kPixH, px_v = v * kPixV;

    const bool activo = aj.activo && (aj.prueba_forzar || reglas_activo(op));
    const bool activo_vehiculo = aj.activo && (aj.prueba_forzar || reglas_activo(op, true));
    if (activo || activo_vehiculo) {
        ++g_d.activos;
        // Estabilización: zona muerta dura sobre el fotograma, sin acumular lo descartado.
        const float umbral = op.estabilizacion * (aj.fps_referencia > 0 ? dt * aj.fps_referencia : 1.f);
        if (std::sqrt(px_h * px_h + px_v * px_v) < umbral) {
            if (px_h != 0 || px_v != 0) ++g_d.descartados;
            px_h = px_v = 0;
        }
        if (px_h != 0 || px_v != 0) {
            for (int i = 0; i < 3; ++i) {
                if (!(i == int(Camara::Vehiculo) ? activo_vehiculo : activo)) continue;
                Acumulador& a = g_ac[i];
                AcquireSRWLockExclusive(&a.cerrojo);
                a.pendiente.izquierda += px_h;
                a.pendiente.arriba += px_v;
                ReleaseSRWLockExclusive(&a.cerrojo);
            }
            g_d.pix_h += px_h;
            g_d.pix_v += px_v;
        }
    }
    diagnostico(aj);
}

Giro giro_tomar(Camara c) {
    Acumulador& a = g_ac[int(c)];
    AcquireSRWLockExclusive(&a.cerrojo);
    const int ahora = g_fotograma.load();
    const bool viejo = ahora - a.ultimo >= kFotogramasViejo;
    a.ultimo = ahora;
    const Giro r = viejo ? Giro{} : a.pendiente;
    a.pendiente = Giro{};
    ReleaseSRWLockExclusive(&a.cerrojo);
    return r;
}

}  // namespace gyro
