// cp2077-gyro: activa el apuntado con giroscopio oficial (el de la versión de Switch 2) en Cyberpunk 2077 para PC,
// alimentándolo con el giroscopio que da Steam Input.
#include <windows.h>
#include <MinHook.h>

#include "ajustes.h"
#include "direcciones.h"
#include "entrada.h"
#include "log.h"
#include "mirada.h"
#include "reglas.h"

bool cargar_version_real();

namespace gyro {
namespace {

DWORD WINAPI hilo_inicio(void*) {
    if (!direcciones_abrir()) return 0;
    if (MH_Initialize() != MH_OK) {
        log("no se pudo iniciar MinHook; el juego sigue sin cambios");
        return 0;
    }
    // La cámara primero: si la función de mirada no es la esperada, el mod no toca nada.
    const bool ok = mirada_instalar() && entrada_instalar();
    if (ok) {
        reglas_instalar();
        vehiculo_instalar();
    }
    direcciones_cerrar();
    log(ok ? "listo: giroscopio de Switch 2 activo (a pie, dispositivos y vehículo)"
           : "no se pudo instalar; el juego sigue sin cambios");
    return 0;
}

}  // namespace
}  // namespace gyro

extern "C" BOOL WINAPI DllMain(HINSTANCE dll, DWORD motivo, LPVOID) {
    if (motivo == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(dll);
        cargar_version_real();
        // Otros programas de bin/x64 (REDEngineErrorReporter...) cargan también esta DLL: con ellos solo hace de
        // version.dll, sin registro ni ganchos.
        char exe[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        const char* base = exe;
        for (const char* p = exe; *p; ++p)
            if (*p == '\\' || *p == '/') base = p + 1;
        if (lstrcmpiA(base, "Cyberpunk2077.exe") != 0) return TRUE;
        gyro::log_abrir(dll);
        gyro::log("cp2077-gyro 0.4 cargado en %s", exe);
        gyro::ajustes_cargar(dll);
        CreateThread(nullptr, 0, gyro::hilo_inicio, nullptr, 0, nullptr);
    }
    return TRUE;
}
