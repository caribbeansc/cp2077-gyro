// cp2077-gyro: activa el apuntado con giroscopio oficial (el de la versión de Switch 2) en Cyberpunk 2077 para PC,
// alimentándolo con el giroscopio que da Steam Input.
#include <windows.h>

#include "ajustes.h"
#include "direcciones.h"
#include "entrada.h"
#include "log.h"
#include "pizarra.h"

bool cargar_version_real();

namespace gyro {
namespace {

DWORD WINAPI hilo_inicio(void*) {
    if (!direcciones_abrir()) return 0;
    const bool ok = entrada_instalar() && camara_instalar();
    if (ok && !pizarra_instalar()) log("pizarra: sin marcas oficiales; «al apuntar» usará el gatillo izquierdo");
    direcciones_cerrar();
    log(ok ? "listo: el giroscopio entra por IK_GyroX/IK_GyroY" : "no se pudo instalar; el juego sigue sin cambios");
    return 0;
}

}  // namespace
}  // namespace gyro

extern "C" BOOL WINAPI DllMain(HINSTANCE dll, DWORD motivo, LPVOID) {
    if (motivo == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(dll);
        cargar_version_real();
        gyro::log_abrir(dll);
        char exe[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        gyro::log("cp2077-gyro 0.2 cargado en %s", exe);
        gyro::ajustes_cargar(dll);
        CreateThread(nullptr, 0, gyro::hilo_inicio, nullptr, 0, nullptr);
    }
    return TRUE;
}
