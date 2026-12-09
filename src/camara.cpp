// El procesador de cámara oficial (hash 966138492, función virtual +0x350 del componente de cámara del jugador)
// recibe en cada fotograma el stick, el ratón y el giroscopio (CameraGyroX/Y) y los convierte en giro:
//
//     guiñada += -(giro.x * [+0x778] * [+0x700] * [+0x708])
//     cabeceo +=   giro.y * [+0x778] * [+0x704] * [+0x70c]
//
// [+0x778] es SensitivityConfig.Base.mouse (TweakDB). [+0x700..+0x70c] los rellenaba en Switch 2 el código de
// ajustes del giroscopio, que no está compilado en PC: el constructor los deja a 0 y el giroscopio no hace nada.
// El mod los rellena con las opciones del menú oficial y decide, según el modo de activación, si este fotograma
// llega el giroscopio. La suma con el stick y el ratón y la aplicación a la cámara siguen siendo del juego.
#include <windows.h>
#include <MinHook.h>
#include <cmath>
#include <cstdint>

#include "ajustes.h"
#include "direcciones.h"
#include "entrada.h"
#include "giro.h"
#include "log.h"
#include "menu.h"
#include "pizarra.h"

namespace gyro {
namespace {

constexpr uint32_t kHashProcesador = 966138492;

using Procesador_t = void(__fastcall*)(void* self, float dt, float* stick, float* raton, float* giro, uint8_t b6,
                                       float* sal_x, float* sal_y, uint8_t* bandera);
Procesador_t g_original = nullptr;

bool g_alternado = false;     // modo Alternar
bool g_lt_antes = false;
struct {
    ULONGLONG siguiente = 0;
    unsigned llamadas = 0, con_giro = 0, permitidas = 0;
    float max_gx = 0, max_gy = 0, max_sx = 0, max_sy = 0, base = 0;
    void* ultimo = nullptr;
} g_d;

// Apuntando según las reglas oficiales de Switch 2 (ActivateGyroAimingForAiming): arma a distancia apuntando, arma
// arrojadiza apuntando, granada o brazo cargando, enemigo cogido para lanzar, armas del coche, torretas. Se acepta un
// true visto hace menos de 100 ms porque los scripts reinician la marca a false antes de volver a ponerla.
// Si la marca aún no se ha visto nunca, se usa el gatillo izquierdo.
bool apuntando_oficial() {
    const int apuntar = g_marca_apuntar.load();
    if (apuntar < 0) return g_gatillo_izq > 0.3f;
    return apuntar == 1 || GetTickCount64() - g_apuntar_true_ms.load() < 100;
}

bool permitido(const OpcionesMenu& op) {
    const bool lt = g_gatillo_izq > 0.3f;
    const int armas = g_marca_armas.load();
    const bool con_arma = armas >= 0 ? armas == 1 : false;
    const bool apuntando = apuntando_oficial();
    if (lt && !g_lt_antes) g_alternado = !g_alternado;
    g_lt_antes = lt;
    switch (op.modo) {
        case ModoGiro::Desactivado: return false;
        case ModoGiro::Siempre: return true;
        case ModoGiro::ArmasDistancia: return con_arma;
        case ModoGiro::AlApuntar: return apuntando;
        case ModoGiro::Alternar: return g_alternado;
    }
    return false;
}

void __fastcall procesador_gancho(void* self, float dt, float* stick, float* raton, float* giro, uint8_t b6,
                                  float* sal_x, float* sal_y, uint8_t* bandera) {
    auto* b = static_cast<char*>(self);
    auto campo = [b](int off) -> float& { return *reinterpret_cast<float*>(b + off); };
    const OpcionesMenu& op = menu_opciones();
    const float base = campo(0x778);
    float guardado[2] = {0, 0};
    // El giro del mando se lee siempre (para no acumular saltos), pero solo llega a la cámara si está permitido.
    float mx = 0, my = 0;
    const bool hay_giro = ajustes().activo && giro_tomar(mx, my) && (mx != 0 || my != 0);
    const bool ok = permitido(op);
    if (giro) {
        guardado[0] = giro[0];
        guardado[1] = giro[1];
    }
    if (giro && hay_giro && ok && base > 0) {
        // Exactamente donde la versión de Switch 2 pone CameraGyroX/Y: el procesador oficial lo multiplica y suma.
        giro[0] = mx;
        giro[1] = my;
    } else if (giro) {
        giro[0] = giro[1] = 0;
    }
    if (base > 0) {
        // El juego niega la guiñada; el mod entrega positivo = girar el mando a la izquierda = mirar a la izquierda.
        const float zoom = apuntando_oficial() ? op.zoom : 1.f;
        campo(0x700) = op.sens_h * zoom / base;
        campo(0x704) = op.sens_v * zoom / base;
        campo(0x708) = op.invertir_x ? 1.f : -1.f;
        campo(0x70c) = op.invertir_y ? -1.f : 1.f;
        // Retroceso: al disparar (gatillo derecho), el giro hacia abajo se multiplica.
        const bool disparando = g_marca_disparo.load() >= 0 ? g_marca_disparo.load() == 1 : g_gatillo_der > 0.3f;
        if (giro && disparando && giro[1] < 0) giro[1] *= op.disparo_abajo;
    }
    g_original(self, dt, stick, raton, giro, b6, sal_x, sal_y, bandera);
    if (giro) {
        giro[0] = guardado[0];
        giro[1] = guardado[1];
    }

    ++g_d.llamadas;
    if (hay_giro) ++g_d.con_giro;
    if (hay_giro && ok) ++g_d.permitidas;
    if (hay_giro) {
        g_d.max_gx = std::fmax(g_d.max_gx, std::fabs(mx));
        g_d.max_gy = std::fmax(g_d.max_gy, std::fabs(my));
    }
    if (sal_x && sal_y) {
        g_d.max_sx = std::fmax(g_d.max_sx, std::fabs(*sal_x));
        g_d.max_sy = std::fmax(g_d.max_sy, std::fabs(*sal_y));
    }
    g_d.base = base;
    if (self != g_d.ultimo) {
        log("cámara: procesador %p (base del ratón %.4f, b6 %u)", self, base, b6);
        g_d.ultimo = self;
    }
    const ULONGLONG ahora = GetTickCount64();
    if (ahora >= g_d.siguiente) {
        if (g_d.siguiente && g_d.llamadas)
            log("cámara: %u fotogramas, %u con giroscopio, %u aplicados; giro máx %.2f/%.2f, salida máx %.2f/%.2f; "
                "LT %.2f RT %.2f, marcas armas %d apuntar %d disparo %d; modo %d",
                g_d.llamadas, g_d.con_giro, g_d.permitidas, g_d.max_gx, g_d.max_gy, g_d.max_sx, g_d.max_sy,
                g_gatillo_izq, g_gatillo_der, g_marca_armas.load(), g_marca_apuntar.load(), g_marca_disparo.load(),
                int(op.modo));
        g_d.llamadas = g_d.con_giro = g_d.permitidas = 0;
        g_d.max_gx = g_d.max_gy = g_d.max_sx = g_d.max_sy = 0;
        g_d.siguiente = ahora + 1000;
    }
}

}  // namespace

bool camara_instalar() {
    const uintptr_t f = direccion(kHashProcesador);
    log("cámara: procesador oficial en %p", (void*)f);
    if (!f) return false;
    if (MH_CreateHook(reinterpret_cast<void*>(f), reinterpret_cast<void*>(&procesador_gancho),
                      reinterpret_cast<void**>(&g_original)) != MH_OK ||
        MH_EnableHook(reinterpret_cast<void*>(f)) != MH_OK) {
        log("cámara: no se pudo enganchar");
        return false;
    }
    log("cámara: enganchado");
    return true;
}

}  // namespace gyro
