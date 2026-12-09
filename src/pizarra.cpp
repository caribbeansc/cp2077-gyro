// Lectura de las marcas de los blackboards del juego.
//
// IBlackboard.SetBool (manejador nativo de script, hash 2374179881) y el resto de escrituras acaban en la función
// virtual +0x110 del blackboard, SetVariant(this, &id, &variante, forzar). El mod engancha esa función la primera
// vez que la ve. El id es el CName del nombre del campo (FNV-1a de 64 bits, sin el nombre de la definición) y la
// variante lleva el tipo en [0] (bit 0 = valor guardado dentro) y el valor o un puntero a él en [8].
//
// Los scripts reinician las marcas del giroscopio a false y las vuelven a poner a true en cada actualización, así que
// se guarda también cuándo se vio true por última vez.
#include <windows.h>
#include <MinHook.h>
#include <atomic>
#include <cstdint>

#include "direcciones.h"
#include "entrada.h"
#include "log.h"
#include "reglas.h"

namespace gyro {
namespace {

constexpr uint32_t kHashSetBool = 2374179881;
constexpr uint64_t fnv1a64(const char* s) {
    uint64_t h = 0xCBF29CE484222325ull;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 0x100000001B3ull;
    return h;
}
// GyroRestrictions
constexpr uint64_t kArmas = fnv1a64("ActivateGyroAimingForRangedWeapons");
constexpr uint64_t kApuntar = fnv1a64("ActivateGyroAimingForAiming");
constexpr uint64_t kDisparo = fnv1a64("IsShootingWithRangedWeapon");
// SniperNestDevice
constexpr uint64_t kNido = fnv1a64("IsInTheSniperNest");
// PlayerStateMachine (respaldo si los scripts no pusieran las marcas del giroscopio)
constexpr uint64_t kPsmUnico = fnv1a64("LocomotionDetailed");  // solo existe en PlayerStateMachine
constexpr uint64_t kPsmCuerpo = fnv1a64("UpperBody");          // 6 = apuntando
constexpr uint64_t kPsmArma = fnv1a64("RightWeapon");          // estado del arma a distancia; 0 = ninguna

struct Marca {
    std::atomic<int> valor{-1};  // -1 = aún no vista
    std::atomic<unsigned long long> ultimo_true{0};
    std::atomic<unsigned> a_true{0}, a_false{0};
    bool es(unsigned long long ahora) const {
        return valor.load() == 1 || (ultimo_true.load() && ahora - ultimo_true.load() < 100);
    }
};
Marca g_armas, g_apuntar, g_disparo;
std::atomic<bool> g_nido{false};
std::atomic<void*> g_psm{nullptr};
std::atomic<int> g_psm_cuerpo{-1}, g_psm_arma{-1};

using Manejador_t = void(__fastcall*)(void* ctx, void* marco, void* salida, int64_t a4);
using SetVariant_t = uint64_t(__fastcall*)(void* self, uint64_t* id, void* variante, uint8_t forzar);
Manejador_t g_setbool = nullptr;
void* g_hooked[4] = {};
SetVariant_t g_orig[4] = {};
int g_n = 0;

bool legible(const void* p, size_t n) {
    MEMORY_BASIC_INFORMATION mbi;
    if (!p || !VirtualQuery(p, &mbi, sizeof mbi)) return false;
    if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    return static_cast<const char*>(p) + n <= static_cast<const char*>(mbi.BaseAddress) + mbi.RegionSize;
}

// Valor de la variante como entero (bool = 0 o 1). Devuelve false si no se puede leer.
bool leer(const void* variante, int bytes, int& valor) {
    const uint64_t* var = static_cast<const uint64_t*>(variante);
    const void* dato = (var[0] & 1) ? static_cast<const void*>(&var[1]) : reinterpret_cast<const void*>(var[1]);
    if (!(var[0] & 1) && !legible(dato, size_t(bytes))) return false;
    valor = bytes == 1 ? int(*static_cast<const uint8_t*>(dato)) : *static_cast<const int32_t*>(dato);
    return true;
}

void marcar(Marca& m, const char* nombre, const void* variante) {
    int v;
    if (!leer(variante, 1, v)) return;
    v = v ? 1 : 0;
    if (v) {
        m.ultimo_true.store(GetTickCount64());
        m.a_true.fetch_add(1);
    } else {
        m.a_false.fetch_add(1);
    }
    if (m.valor.exchange(v) == -1) log("pizarra: primera escritura de %s (%d)", nombre, v);
}

void anotar(void* self, const uint64_t* id, const void* variante) {
    if (!id || !variante) return;
    const uint64_t n = *id;
    if (n == kArmas) marcar(g_armas, "ActivateGyroAimingForRangedWeapons", variante);
    else if (n == kApuntar) marcar(g_apuntar, "ActivateGyroAimingForAiming", variante);
    else if (n == kDisparo) marcar(g_disparo, "IsShootingWithRangedWeapon", variante);
    else if (n == kNido) {
        int v;
        if (leer(variante, 1, v)) g_nido.store(v != 0);
    } else if (n == kPsmUnico) {
        if (g_psm.exchange(self) != self) log("pizarra: blackboard del jugador %p", self);
    } else if (n == kPsmCuerpo || n == kPsmArma) {
        int v;
        if (self == g_psm.load() && leer(variante, 4, v)) (n == kPsmCuerpo ? g_psm_cuerpo : g_psm_arma).store(v);
    }
}

template <int I>
uint64_t __fastcall setvariant_gancho(void* self, uint64_t* id, void* variante, uint8_t forzar) {
    anotar(self, id, variante);
    return g_orig[I](self, id, variante, forzar);
}
constexpr SetVariant_t kGanchos[4] = {&setvariant_gancho<0>, &setvariant_gancho<1>, &setvariant_gancho<2>,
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

// Las marcas oficiales valen en cuanto los scripts las han puesto a true alguna vez en esta sesión.
bool marcas_vivas() { return g_armas.ultimo_true.load() || g_apuntar.ultimo_true.load(); }

// Respaldo mientras los scripts no hayan puesto las marcas: el estado «apuntando» del jugador o el gatillo izquierdo.
// El gatillo solo vale a pie: en un vehículo es el freno.
bool apuntando(bool vehiculo = false) {
    const unsigned long long ahora = GetTickCount64();
    if (marcas_vivas()) return g_apuntar.es(ahora);
    if (g_psm_cuerpo.load() == 6) return true;
    return !vehiculo && g_gatillo_izq > 0.3f;
}

bool con_arma(bool vehiculo = false) {
    const unsigned long long ahora = GetTickCount64();
    if (marcas_vivas()) return g_armas.es(ahora);
    return g_psm_arma.load() > 0 || apuntando(vehiculo);
}

}  // namespace

bool reglas_instalar() {
    const uintptr_t f = direccion(kHashSetBool);
    if (!f || MH_CreateHook(reinterpret_cast<void*>(f), reinterpret_cast<void*>(&setbool_gancho),
                            reinterpret_cast<void**>(&g_setbool)) != MH_OK ||
        MH_EnableHook(reinterpret_cast<void*>(f)) != MH_OK) {
        log("pizarra: no se pudo enganchar IBlackboard.SetBool; «al apuntar» usará el gatillo izquierdo");
        return false;
    }
    log("pizarra: IBlackboard.SetBool enganchado");
    return true;
}

bool reglas_activo(const OpcionesMenu& op, bool vehiculo) {
    switch (op.modo) {
        case ModoGiro::Desactivado: return false;
        case ModoGiro::Siempre: return true;
        case ModoGiro::ArmasDistancia: return con_arma(vehiculo);
        case ModoGiro::AlApuntar: return apuntando(vehiculo);
    }
    return false;
}

bool reglas_disparando() {
    if (marcas_vivas() && g_disparo.valor.load() >= 0) return g_disparo.es(GetTickCount64());
    return g_gatillo_der > 0.3f && con_arma();
}

bool reglas_nido() { return g_nido.load(); }

void reglas_informe() {
    log("reglas: marcas %s; armas %d (a 1: %u, a 0: %u), apuntar %d (%u, %u), disparo %d (%u, %u); jugador %p cuerpo %d "
        "arma %d; LT %.2f RT %.2f; apuntando %d, con arma %d, nido %d",
        marcas_vivas() ? "oficiales" : "sin ver a 1 (respaldo)", g_armas.valor.load(), g_armas.a_true.exchange(0),
        g_armas.a_false.exchange(0), g_apuntar.valor.load(), g_apuntar.a_true.exchange(0),
        g_apuntar.a_false.exchange(0), g_disparo.valor.load(), g_disparo.a_true.exchange(0),
        g_disparo.a_false.exchange(0), g_psm.load(), g_psm_cuerpo.load(), g_psm_arma.load(), g_gatillo_izq,
        g_gatillo_der, apuntando(), con_arma(), g_nido.load());
}

}  // namespace gyro
