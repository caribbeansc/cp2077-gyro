// Marcas oficiales del giroscopio (blackboard GyroRestrictions). Los scripts de la versión de PC deciden, con las
// reglas de Switch 2, cuándo se permite el apuntado con giroscopio y las escriben con IBlackboard.SetBool:
//   ActivateGyroAimingForRangedWeapons  arma a distancia (o granada, cuerpo para lanzar, arma del coche) en la mano
//   ActivateGyroAimingForAiming         además, apuntando
//   IsShootingWithRangedWeapon          disparando
//
// SetBool (manejador nativo de script, hash 2374179881) acaba llamando a la función virtual +0x110 del blackboard,
// SetVariant(this, &id, &variante, forzar). El mod engancha esa función la primera vez que la ve y guarda el último
// valor de cada marca. El id (BlackboardID_Bool) es directamente el CName del nombre del campo: FNV-1a de 64 bits de
// «ActivateGyroAimingForAiming», sin el nombre de la definición (comprobado en la partida del 9 de diciembre: los ids
// registrados coinciden con SummonState, GarageState, AutoDriveAvailable...).
//
// Los scripts reinician las marcas a false y las vuelven a poner a true en cada actualización de estado, así que la
// cámara podría leer un false de paso: por eso se guarda también cuándo se vio true por última vez.
#include <windows.h>
#include <MinHook.h>
#include <atomic>
#include <cstdint>

#include "direcciones.h"
#include "log.h"
#include "pizarra.h"

namespace gyro {

std::atomic<int> g_marca_armas{-1}, g_marca_apuntar{-1}, g_marca_disparo{-1};
std::atomic<unsigned long long> g_apuntar_true_ms{0};

namespace {

constexpr uint32_t kHashSetBool = 2374179881;
constexpr uint64_t fnv1a64(const char* s) {
    uint64_t h = 0xCBF29CE484222325ull;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 0x100000001B3ull;
    return h;
}
constexpr uint64_t kArmas = fnv1a64("ActivateGyroAimingForRangedWeapons");
constexpr uint64_t kApuntar = fnv1a64("ActivateGyroAimingForAiming");
constexpr uint64_t kDisparo = fnv1a64("IsShootingWithRangedWeapon");

using Manejador_t = void(__fastcall*)(void* ctx, void* marco, void* salida, int64_t a4);
using SetVariant_t = uint64_t(__fastcall*)(void* self, uint64_t* id, void* variante, uint8_t forzar);

Manejador_t g_setbool = nullptr;
void* g_hooked[4] = {};
SetVariant_t g_orig[4] = {};
int g_n = 0;
unsigned g_registros = 0;

bool legible(const void* p, size_t n) {
    MEMORY_BASIC_INFORMATION mbi;
    if (!p || !VirtualQuery(p, &mbi, sizeof mbi)) return false;
    if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    return static_cast<const char*>(p) + n <= static_cast<const char*>(mbi.BaseAddress) + mbi.RegionSize;
}

unsigned g_crudos = 0;

void anotar(uint64_t* id, void* variante) {
    if (!id || !variante || !legible(id, 8)) return;
    const uint64_t nombre = *id;
    std::atomic<int>* marca = nombre == kArmas ? &g_marca_armas : nombre == kApuntar ? &g_marca_apuntar
                            : nombre == kDisparo ? &g_marca_disparo : nullptr;
    if (!marca) {
        if (g_registros < 6) {
            ++g_registros;
            log("pizarra: id %llx (no es una marca del giroscopio)", (unsigned long long)nombre);
        }
        return;
    }
    // Variante: [0] tipo (bit 0 = valor guardado dentro), [8] valor o puntero al valor.
    const uint64_t* var = static_cast<const uint64_t*>(variante);
    if (!legible(var, 16)) return;
    const uint8_t* dato = (var[0] & 1) ? reinterpret_cast<const uint8_t*>(&var[1])
                                       : reinterpret_cast<const uint8_t*>(var[1]);
    if (!legible(dato, 1)) return;
    const int nuevo = *dato ? 1 : 0;
    if (g_crudos < 12) {
        ++g_crudos;
        log("pizarra: crudo %llx: variante %llx %llx -> %d", (unsigned long long)nombre, (unsigned long long)var[0],
            (unsigned long long)var[1], nuevo);
    }
    if (marca == &g_marca_apuntar && nuevo) g_apuntar_true_ms.store(GetTickCount64());
    if (marca->exchange(nuevo) != nuevo)
        log("pizarra: %s = %d", marca == &g_marca_armas ? "ActivateGyroAimingForRangedWeapons"
                               : marca == &g_marca_apuntar ? "ActivateGyroAimingForAiming"
                                                           : "IsShootingWithRangedWeapon",
            nuevo);
}

template <int I>
uint64_t __fastcall setvariant_gancho(void* self, uint64_t* id, void* variante, uint8_t forzar) {
    const uint64_t r = g_orig[I](self, id, variante, forzar);
    anotar(id, variante);
    return r;
}
using Gancho_t = uint64_t(__fastcall*)(void*, uint64_t*, void*, uint8_t);
constexpr Gancho_t kGanchos[4] = {&setvariant_gancho<0>, &setvariant_gancho<1>, &setvariant_gancho<2>,
                                  &setvariant_gancho<3>};

void __fastcall setbool_gancho(void* ctx, void* marco, void* salida, int64_t a4) {
    if (ctx) {
        void* f = (*reinterpret_cast<void***>(ctx))[0x110 / 8];
        bool visto = false;
        for (int i = 0; i < g_n; ++i) visto |= g_hooked[i] == f;
        if (!visto && g_n < 4) {
            const int i = g_n++;
            g_hooked[i] = f;
            if (MH_CreateHook(f, reinterpret_cast<void*>(kGanchos[i]), reinterpret_cast<void**>(&g_orig[i])) ==
                    MH_OK &&
                MH_EnableHook(f) == MH_OK)
                log("pizarra: SetVariant enganchado en exe+%llx",
                    (unsigned long long)(reinterpret_cast<uintptr_t>(f) -
                                         reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr))));
            else
                log("pizarra: no se pudo enganchar SetVariant");
        }
    }
    g_setbool(ctx, marco, salida, a4);
}

}  // namespace

bool pizarra_instalar() {
    const uintptr_t f = direccion(kHashSetBool);
    if (!f) return false;
    if (MH_CreateHook(reinterpret_cast<void*>(f), reinterpret_cast<void*>(&setbool_gancho),
                      reinterpret_cast<void**>(&g_setbool)) != MH_OK ||
        MH_EnableHook(reinterpret_cast<void*>(f)) != MH_OK) {
        log("pizarra: no se pudo enganchar IBlackboard.SetBool");
        return false;
    }
    log("pizarra: IBlackboard.SetBool enganchado");
    return true;
}

}  // namespace gyro
