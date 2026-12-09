#include "menu.h"

#include <windows.h>
#include <shlobj.h>
#include <cstdlib>
#include <cstring>
#include <string>

#include "log.h"

namespace gyro {
namespace {

OpcionesMenu g_op;
std::wstring g_ruta;
FILETIME g_fecha{};
ULONGLONG g_siguiente = 0;

// Busca "name": "<nombre>" y devuelve el texto del "value" que le sigue (sin comillas), o "" si no está.
std::string valor(const std::string& t, const char* nombre) {
    const std::string clave = std::string("\"") + nombre + "\"";
    size_t p = t.find(clave);
    if (p == std::string::npos) return "";
    p = t.find("\"value\"", p);
    if (p == std::string::npos) return "";
    p = t.find(':', p);
    if (p == std::string::npos) return "";
    ++p;
    while (p < t.size() && (t[p] == ' ' || t[p] == '\t' || t[p] == '\r' || t[p] == '\n')) ++p;
    if (p < t.size() && t[p] == '"') {
        const size_t f = t.find('"', p + 1);
        return f == std::string::npos ? "" : t.substr(p + 1, f - p - 1);
    }
    size_t f = p;
    while (f < t.size() && t[f] != ',' && t[f] != '}' && t[f] != '\r' && t[f] != '\n') ++f;
    return t.substr(p, f - p);
}

float numero(const std::string& s, float defecto) { return s.empty() ? defecto : strtof(s.c_str(), nullptr); }
bool booleano(const std::string& s, bool defecto) { return s.empty() ? defecto : s == "true" || s == "1"; }

void cargar() {
    HANDLE h = CreateFileW(g_ruta.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0,
                           nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER tam;
    GetFileSizeEx(h, &tam);
    std::string t(size_t(tam.QuadPart), '\0');
    DWORD leidos = 0;
    ReadFile(h, t.data(), DWORD(t.size()), &leidos, nullptr);
    CloseHandle(h);
    t.resize(leidos);
    const size_t g = t.find("/controls/gyroaiming");
    if (g == std::string::npos) {
        log("menú: UserSettings.json aún no tiene el grupo del giroscopio; uso los valores de serie");
        return;
    }
    const std::string s = t.substr(g);
    const std::string modo = valor(s, "GyroAimingActivationModeStyleProController");
    if (modo == "Disabled") g_op.modo = ModoGiro::Desactivado;
    else if (modo == "AlwaysOn") g_op.modo = ModoGiro::Siempre;
    else if (modo == "ActivateWhenRanged") g_op.modo = ModoGiro::ArmasDistancia;
    else if (modo == "ActivateWhenAiming") g_op.modo = ModoGiro::AlApuntar;
    else if (modo == "Toggle") g_op.modo = ModoGiro::Alternar;
    const std::string preajuste = valor(s, "GyroAimingSensitivityPresetStyleProController");
    if (preajuste == "Precise") { g_op.sens_h = 1.0f; g_op.sens_v = 0.9f; }
    else if (preajuste == "Freedom") { g_op.sens_h = 2.6f; g_op.sens_v = 2.2f; }
    else if (preajuste == "Custom") {
        g_op.sens_h = numero(valor(s, "GyroAimingHorizontalSensitivityCustomValueStyleProController"), 1.6f);
        g_op.sens_v = numero(valor(s, "GyroAimingVerticalSensitivityCustomValueStyleProController"), 1.4f);
    } else { g_op.sens_h = 1.6f; g_op.sens_v = 1.4f; }
    const std::string zm = valor(s, "GyroAimingDeadzonePresetStyleProController");
    if (zm == "Minimal") g_op.zona_muerta = 0.5f;
    else if (zm == "Strong") g_op.zona_muerta = 3.0f;
    else if (zm == "Custom") g_op.zona_muerta = numero(valor(s, "GyroAimingDeadzoneCustomValueStyleProController"), 1.5f);
    else g_op.zona_muerta = 1.5f;
    g_op.disparo_abajo = numero(valor(s, "GyroAimingShootSensitivityDownStyleProController"), 1.0f);
    g_op.zoom = numero(valor(s, "GyroAimingZoomSensitivityStyleProController"), 1.0f);
    const std::string eje = valor(s, "GyroAimingTurningAxisStyleProController");
    g_op.eje = eje == "Yaw" ? EjeGiro::Guinada : eje == "Roll" ? EjeGiro::Balanceo : EjeGiro::GuinadaYBalanceo;
    g_op.invertir_x = booleano(valor(s, "GyroAimingInvertXStyleProController"), false);
    g_op.invertir_y = booleano(valor(s, "GyroAimingInvertYStyleProController"), false);
    log("menú: modo %s, sensibilidad %.2f/%.2f, estabilización %.1f, retroceso %.2f, zoom %.2f, eje %s, invertir %d/%d",
        modo.empty() ? "(de serie)" : modo.c_str(), g_op.sens_h, g_op.sens_v, g_op.zona_muerta, g_op.disparo_abajo,
        g_op.zoom, eje.empty() ? "(de serie)" : eje.c_str(), g_op.invertir_x, g_op.invertir_y);
}

}  // namespace

const OpcionesMenu& menu_opciones() {
    const ULONGLONG ahora = GetTickCount64();
    if (ahora < g_siguiente) return g_op;
    g_siguiente = ahora + 1000;
    if (g_ruta.empty()) {
        PWSTR local = nullptr;
        if (SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local) != S_OK) return g_op;
        g_ruta = std::wstring(local) + L"\\CD Projekt Red\\Cyberpunk 2077\\UserSettings.json";
        CoTaskMemFree(local);
    }
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExW(g_ruta.c_str(), GetFileExInfoStandard, &a)) return g_op;
    if (CompareFileTime(&a.ftLastWriteTime, &g_fecha) != 0) {
        g_fecha = a.ftLastWriteTime;
        cargar();
    }
    return g_op;
}

}  // namespace gyro
