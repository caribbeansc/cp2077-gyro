#include "giro.h"

#include <windows.h>
#include <cmath>

#include "ajustes.h"
#include "gyro_math.h"
#include "log.h"
#include "menu.h"
#include "steam_gyro.h"

namespace gyro {
namespace {

ConversorGiro g_conv;
bool g_preparado = false;
LONGLONG g_t_prev = 0;

// Velocidad angular de Steam Input: +-32768 = +-2000 grados/s.
constexpr float kVel = 2000.f / 32768.f;

struct {
    ULONGLONG siguiente = 0;
    unsigned lecturas = 0, sin_datos = 0;
    Vec3 q_suma, v_suma;           // giro por eje del mando (con signo), por cuaternión y por velocidad, grados
    float sal_x = 0, sal_y = 0;    // giro entregado (con signo), grados
    float norma_q = 0;
    Vec3 acel;
    Quat q;
} g_d;

void preparar() {
    const Ajustes& aj = ajustes();
    g_conv.eje_vertical = aj.eje_vertical;
    g_conv.eje_cabeceo = aj.eje_cabeceo;
    g_conv.signo_guinada = aj.signo_x;
    g_conv.signo_cabeceo = aj.signo_y;
    g_conv.espacio = aj.espacio_jugador ? Espacio::Jugador : Espacio::Local;
    g_conv.velocidad = aj.fuente_velocidad;
    g_preparado = true;
}

void diagnostico() {
    const ULONGLONG ahora = GetTickCount64();
    if (ahora < g_d.siguiente) return;
    if (g_d.siguiente && (g_d.lecturas || g_d.sin_datos))
        log("giro: %u lecturas/s (%u sin datos); por eje del mando, cuaternión %.1f/%.1f/%.1f y velocidad "
            "%.1f/%.1f/%.1f grados; entregado %.1f/%.1f; |q| %.3f q %.3f %.3f %.3f %.3f; acel %.2f %.2f %.2f g",
            g_d.lecturas, g_d.sin_datos, g_d.q_suma.x, g_d.q_suma.y, g_d.q_suma.z, g_d.v_suma.x, g_d.v_suma.y,
            g_d.v_suma.z, g_d.sal_x, g_d.sal_y, g_d.norma_q, g_d.q.w, g_d.q.x, g_d.q.y, g_d.q.z, g_d.acel.x,
            g_d.acel.y, g_d.acel.z);
    g_d.lecturas = g_d.sin_datos = 0;
    g_d.q_suma = g_d.v_suma = Vec3{};
    g_d.sal_x = g_d.sal_y = 0;
    g_d.siguiente = ahora + 1000;
}

}  // namespace

bool giro_tomar(float& x, float& y) {
    x = y = 0;
    if (!g_preparado) preparar();
    const Ajustes& aj = ajustes();
    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t);
    QueryPerformanceFrequency(&f);
    const float dt = g_t_prev ? float(double(t.QuadPart - g_t_prev) / double(f.QuadPart)) : 1.f;
    g_t_prev = t.QuadPart;
    // Tras una pausa (menú, carga, cámara de otro tipo), se empieza de cero: nada de saltos acumulados.
    if (dt > 0.1f) g_conv.reiniciar();

    const Movimiento m = steam_leer();
    diagnostico();
    if (!m.valido) {
        ++g_d.sin_datos;
        g_conv.reiniciar();
        return false;
    }
    ++g_d.lecturas;
    const float n = std::sqrt(m.qw * m.qw + m.qx * m.qx + m.qy * m.qy + m.qz * m.qz);
    const Quat q = n > 0 ? Quat{m.qw / n, m.qx / n, m.qy / n, m.qz / n} : Quat{};
    const Vec3 acel{m.ax / 16384.f, m.ay / 16384.f, m.az / 16384.f};
    const Vec3 vel{m.vx * kVel, m.vy * kVel, m.vz * kVel};
    g_d.norma_q = n;
    g_d.q = q;
    g_d.acel = acel;
    const float dtv = dt > 0.1f ? 0.f : dt;
    g_d.v_suma.x += vel.x * dtv;
    g_d.v_suma.y += vel.y * dtv;
    g_d.v_suma.z += vel.z * dtv;

    const GiroCamara g = g_conv.actualizar(q, vel, dtv, acel);
    if (!g.valido) return false;
    g_d.q_suma.x += g.rot_q.x;
    g_d.q_suma.y += g.rot_q.y;
    g_d.q_suma.z += g.rot_q.z;

    const OpcionesMenu& op = menu_opciones();
    float gx = op.eje == EjeGiro::Guinada ? g.guinada_local : op.eje == EjeGiro::Balanceo ? g.balanceo : g.guinada_jugador;
    float gy = g.cabeceo;
    // Estabilización (zona muerta suave, grados/s): por debajo del umbral se atenúa en proporción.
    if (dtv > 0 && op.zona_muerta > 0) {
        const float v = std::sqrt(gx * gx + gy * gy) / dtv;
        const float k = std::fmin(1.f, v / op.zona_muerta);
        gx *= k;
        gy *= k;
    }
    x = gx * aj.escala_x;
    y = gy * aj.escala_y;
    g_d.sal_x += x;
    g_d.sal_y += y;
    return true;
}

}  // namespace gyro
