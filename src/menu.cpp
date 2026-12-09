#include "menu.h"

#include <windows.h>
#include <shlobj.h>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>

#include "log.h"

namespace gyro {
namespace {

// Valores oficiales de los preajustes del mando Pro, sacados del ejecutable de Switch 2 (función 0x9f8a80):
// sensibilidad Precise/Balanced/Freedom y estabilización Minimal/Medium/Strong.
constexpr float kSensPreciso = 3.f, kSensEquilibrado = 8.f, kSensLibertad = 13.f;
constexpr float kEstabSuave = 0.75f, kEstabMedia = 1.5f, kEstabFuerte = 3.0f;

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
        g_op = OpcionesMenu{};
        log("menú: UserSettings.json aún no tiene el grupo del giroscopio; uso los valores de serie de Switch 2");
        return;
    }
    const std::string s = t.substr(g);
    OpcionesMenu op;
    const std::string modo = valor(s, "GyroAimingActivationModeStyleProController");
    if (modo == "Disabled") op.modo = ModoGiro::Desactivado;
    else if (modo == "AlwaysOn") op.modo = ModoGiro::Siempre;
    else if (modo == "ActivateWhenRanged") op.modo = ModoGiro::ArmasDistancia;
    else op.modo = ModoGiro::AlApuntar;
    const std::string preajuste = valor(s, "GyroAimingSensitivityPresetStyleProController");
    if (preajuste == "Balanced") op.sens_h = op.sens_v = kSensEquilibrado;
    else if (preajuste == "Freedom") op.sens_h = op.sens_v = kSensLibertad;
    else if (preajuste == "Custom") {
        op.sens_h = numero(valor(s, "GyroAimingHorizontalSensitivityCustomValueStyleProController"), 5.f);
        op.sens_v = numero(valor(s, "GyroAimingVerticalSensitivityCustomValueStyleProController"), 5.f);
    } else op.sens_h = op.sens_v = kSensPreciso;
    op.sens_h = std::fmin(20.f, std::fmax(1.f, op.sens_h));
    op.sens_v = std::fmin(20.f, std::fmax(1.f, op.sens_v));
    const std::string zm = valor(s, "GyroAimingDeadzonePresetStyleProController");
    if (zm == "Medium") op.estabilizacion = kEstabMedia;
    else if (zm == "Strong") op.estabilizacion = kEstabFuerte;
    else if (zm == "Custom")
        op.estabilizacion = numero(valor(s, "GyroAimingDeadzoneCustomValueStyleProController"), 2.5f);
    else op.estabilizacion = kEstabSuave;
    op.estabilizacion = std::fmin(5.f, std::fmax(0.f, op.estabilizacion));
    op.zoom = std::fmin(1.f, std::fmax(0.1f, numero(valor(s, "GyroAimingZoomSensitivityStyleProController"), 1.f)));
    op.disparo_abajo =
        std::fmin(50.f, std::fmax(1.f, numero(valor(s, "GyroAimingShootSensitivityDownStyleProController"), 17.f)));
    const std::string eje = valor(s, "GyroAimingTurningAxisStyleProController");
    op.eje = eje == "Roll" ? EjeGiro::Balanceo : eje == "YawPlusRoll" ? EjeGiro::GuinadaYBalanceo : EjeGiro::Guinada;
    op.invertir_x = booleano(valor(s, "GyroAimingInvertXStyleProController"), false);
    op.invertir_y = booleano(valor(s, "GyroAimingInvertYStyleProController"), false);
    g_op = op;
    log("menú: modo %s, sensibilidad %s %.1f/%.1f, estabilización %s %.1f, zoom %.2f, retroceso %.0f, eje %s, "
        "invertir %d/%d",
        modo.empty() ? "(de serie)" : modo.c_str(), preajuste.empty() ? "(de serie)" : preajuste.c_str(), op.sens_h,
        op.sens_v, zm.empty() ? "(de serie)" : zm.c_str(), op.estabilizacion, op.zoom, op.disparo_abajo,
        eje.empty() ? "(de serie)" : eje.c_str(), op.invertir_x, op.invertir_y);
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
