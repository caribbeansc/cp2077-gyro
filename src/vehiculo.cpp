// Cámara de vehículo: aquí la versión de PC sí trae el código del giroscopio de Switch 2, pero sin nada que lo
// alimente.
//
//  - El recolector de entrada del vehículo (hash 501486464) guarda CameraGyroX/Y en +0x294/+0x298. En PC nadie
//    produce esas acciones, así que el mod suma ahí el giro (solo en el vehículo que lleva la cámara del jugador:
//    el que tiene el handle de +0x548).
//  - El procesador de cámara (hash 966138492) hace
//        guiñada += -(giro.x * [+0x778] * [+0x700] * [+0x708])     cabeceo += giro.y * [+0x778] * [+0x704] * [+0x70c]
//    con [+0x778] la base del ratón y [+0x700..+0x70c] la sensibilidad H y V y los signos del menú, que en PC valen
//    0. El mod los rellena como hace Switch 2.
#include <windows.h>
#include <MinHook.h>
#include <cmath>
#include <cstdint>

#include "direcciones.h"
#include "giro.h"
#include "log.h"
#include "menu.h"
#include "mirada.h"
#include "reglas.h"

namespace gyro {
namespace {

constexpr uint32_t kHashRecolector = 501486464;
constexpr uint32_t kHashProcesador = 966138492;

using Recolector_t = void(__fastcall*)(void* self);
using Procesador_t = void(__fastcall*)(void* self, float dt, float* stick, float* raton, float* giro, uint8_t b6,
                                       float* sal_x, float* sal_y, uint8_t* bandera);
Recolector_t g_recolector = nullptr;
Procesador_t g_procesador = nullptr;
bool g_abajo = false;  // el último giro entregado iba hacia abajo (para la sensibilidad de retroceso)
unsigned g_n_rec = 0, g_n_proc = 0;

void __fastcall recolector_gancho(void* self) {
    g_recolector(self);
    char* u = static_cast<char*>(self);
    if (!*reinterpret_cast<void**>(u + 0x548)) return;
    const Giro g = giro_tomar(Camara::Vehiculo);
    if (g.izquierda == 0 && g.arriba == 0) return;
    *reinterpret_cast<float*>(u + 0x294) += -g.izquierda;  // CameraGyroX
    *reinterpret_cast<float*>(u + 0x298) += g.arriba;      // CameraGyroY
    g_abajo = g.arriba < 0;
    if (++g_n_rec == 1) log("vehículo: primer giro entregado al recolector %p", self);
}

void __fastcall procesador_gancho(void* self, float dt, float* stick, float* raton, float* giro, uint8_t b6,
                                  float* sal_x, float* sal_y, uint8_t* bandera) {
    const OpcionesMenu& op = menu_opciones();
    float* p = reinterpret_cast<float*>(static_cast<char*>(self) + 0x700);
    p[0] = op.sens_h;
    p[1] = (g_abajo && reglas_disparando()) ? op.disparo_abajo : op.sens_v;
    p[2] = op.invertir_x ? -1.f : 1.f;
    p[3] = op.invertir_y ? -1.f : 1.f;
    if (++g_n_proc == 1)
        log("vehículo: procesador de cámara %p, base del ratón %.5f", self,
            *reinterpret_cast<float*>(static_cast<char*>(self) + 0x778));
    g_procesador(self, dt, stick, raton, giro, b6, sal_x, sal_y, bandera);
}

}  // namespace

bool vehiculo_instalar() {
    const uintptr_t r = direccion(kHashRecolector), p = direccion(kHashProcesador);
    if (!r || !p) return false;
    if (MH_CreateHook(reinterpret_cast<void*>(r), reinterpret_cast<void*>(&recolector_gancho),
                      reinterpret_cast<void**>(&g_recolector)) != MH_OK ||
        MH_CreateHook(reinterpret_cast<void*>(p), reinterpret_cast<void*>(&procesador_gancho),
                      reinterpret_cast<void**>(&g_procesador)) != MH_OK ||
        MH_EnableHook(reinterpret_cast<void*>(r)) != MH_OK || MH_EnableHook(reinterpret_cast<void*>(p)) != MH_OK) {
        log("vehículo: no se pudo enganchar");
        return false;
    }
    log("vehículo: recolector %p y procesador %p enganchados", (void*)r, (void*)p);
    return true;
}

}  // namespace gyro
