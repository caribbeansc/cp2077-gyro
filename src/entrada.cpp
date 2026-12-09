#include "entrada.h"

#include <windows.h>
#include <MinHook.h>
#include <cmath>

#include "direcciones.h"
#include "ajustes.h"
#include "giro.h"
#include "log.h"
#include "mirada.h"
#include "reglas.h"

namespace gyro {

float g_gatillo_izq = 0, g_gatillo_der = 0;

namespace {

// Hashes estables (cyberpunk2077_addresses.json).
constexpr uint32_t kHashXInputActualizar = 3617596257;  // dispositivo XInput: lee el mando y añade eventos

using Actualizar_t = uint64_t(__fastcall*)(void* dispositivo, ListaEventos* lista, void* origen);

Actualizar_t g_original = nullptr;

// Diagnóstico: resumen cada segundo.
struct {
    ULONGLONG siguiente = 0;
    unsigned llamadas = 0;
    void* ultimo_disp = nullptr;
    uint64_t ultimo_indice = ~0ull;
} g_diag;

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
    giro_fotograma();
    const uint64_t indice = *reinterpret_cast<uint32_t*>(static_cast<char*>(dispositivo) + 8);
    if (dispositivo != g_diag.ultimo_disp || indice != g_diag.ultimo_indice) {
        log("entrada: dispositivo XInput %p, índice %llu", dispositivo, (unsigned long long)indice);
        g_diag.ultimo_disp = dispositivo;
        g_diag.ultimo_indice = indice;
    }
    const ULONGLONG ahora = GetTickCount64();
    if (ahora >= g_diag.siguiente) {
        if (g_diag.siguiente && ajustes().registro >= 1) {
            log("entrada: %u lecturas del mando; LT %.2f RT %.2f", g_diag.llamadas, g_gatillo_izq, g_gatillo_der);
            reglas_informe();
            mirada_informe();
        }
        g_diag.llamadas = 0;
        g_diag.siguiente = ahora + (ajustes().registro >= 2 ? 1000 : 5000);
    }
    return r;
}

}  // namespace

bool entrada_instalar() {
    const uintptr_t act = direccion(kHashXInputActualizar);
    log("entrada: actualizar XInput %p", (void*)act);
    if (!act) return false;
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
