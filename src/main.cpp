// cp2077-gyro: brings Switch 2's gyro aiming to Cyberpunk 2077 on PC, fed by the gyro that Steam Input provides.
#include <windows.h>
#include <MinHook.h>

#include "addresses.h"
#include "input.h"
#include "log.h"
#include "look.h"
#include "rules.h"
#include "settings.h"

bool load_real_version();

namespace gyro {
namespace {

constexpr const char* kVersion = "0.4.1";

DWORD WINAPI startup_thread(void*) {
    if (!addresses_open()) return 0;
    if (MH_Initialize() != MH_OK) {
        log("could not initialize MinHook; the game is left unchanged");
        return 0;
    }
    // The camera first: if the look function is not the expected one, the mod touches nothing.
    const bool ok = look_install() && input_install();
    if (ok) {
        rules_install();
        vehicle_install();
    }
    addresses_close();
    log(ok ? "ready: Switch 2 gyro aiming active (on foot, controlled devices and vehicles)"
           : "could not install; the game is left unchanged");
    return 0;
}

}  // namespace
}  // namespace gyro

extern "C" BOOL WINAPI DllMain(HINSTANCE dll, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(dll);
        load_real_version();
        // Other programs in bin/x64 (REDEngineErrorReporter...) load this DLL too: for them it is just version.dll,
        // with no log and no hooks.
        char exe[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        const char* base = exe;
        for (const char* p = exe; *p; ++p)
            if (*p == '\\' || *p == '/') base = p + 1;
        if (lstrcmpiA(base, "Cyberpunk2077.exe") != 0) return TRUE;
        gyro::log_open(dll);
        gyro::log("cp2077-gyro %s loaded in %s", gyro::kVersion, exe);
        gyro::settings_load(dll);
        CreateThread(nullptr, 0, gyro::startup_thread, nullptr, 0, nullptr);
    }
    return TRUE;
}
