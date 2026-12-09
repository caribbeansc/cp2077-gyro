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

// Official Pro Controller preset values, taken from the Switch 2 executable (function 0x9f8a80):
// sensitivity Precise/Balanced/Freedom and stabilization Minimal/Medium/Strong.
constexpr float kSensPrecise = 3.f, kSensBalanced = 8.f, kSensFreedom = 13.f;
constexpr float kStabMinimal = 0.75f, kStabMedium = 1.5f, kStabStrong = 3.0f;

MenuOptions g_options;
std::wstring g_path;
FILETIME g_stamp{};
ULONGLONG g_next = 0;

// Finds "name": "<name>" and returns the text of the "value" that follows it (without quotes), or "" if missing.
std::string value(const std::string& t, const char* name) {
    const std::string key = std::string("\"") + name + "\"";
    size_t p = t.find(key);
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

float number(const std::string& s, float fallback) { return s.empty() ? fallback : strtof(s.c_str(), nullptr); }
bool boolean(const std::string& s, bool fallback) { return s.empty() ? fallback : s == "true" || s == "1"; }

void load() {
    HANDLE h = CreateFileW(g_path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0,
                           nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER size;
    GetFileSizeEx(h, &size);
    std::string t(size_t(size.QuadPart), '\0');
    DWORD got = 0;
    ReadFile(h, t.data(), DWORD(t.size()), &got, nullptr);
    CloseHandle(h);
    t.resize(got);
    const size_t g = t.find("/controls/gyroaiming");
    if (g == std::string::npos) {
        g_options = MenuOptions{};
        log("menu: UserSettings.json has no gyro group yet; using the Switch 2 defaults");
        return;
    }
    const std::string s = t.substr(g);
    MenuOptions op;
    const std::string mode = value(s, "GyroAimingActivationModeStyleProController");
    if (mode == "Disabled") op.mode = GyroMode::Disabled;
    else if (mode == "AlwaysOn") op.mode = GyroMode::AlwaysOn;
    else if (mode == "ActivateWhenRanged") op.mode = GyroMode::WhenRanged;
    else op.mode = GyroMode::WhenAiming;
    const std::string preset = value(s, "GyroAimingSensitivityPresetStyleProController");
    if (preset == "Balanced") op.sens_h = op.sens_v = kSensBalanced;
    else if (preset == "Freedom") op.sens_h = op.sens_v = kSensFreedom;
    else if (preset == "Custom") {
        op.sens_h = number(value(s, "GyroAimingHorizontalSensitivityCustomValueStyleProController"), 5.f);
        op.sens_v = number(value(s, "GyroAimingVerticalSensitivityCustomValueStyleProController"), 5.f);
    } else op.sens_h = op.sens_v = kSensPrecise;
    op.sens_h = std::fmin(20.f, std::fmax(1.f, op.sens_h));
    op.sens_v = std::fmin(20.f, std::fmax(1.f, op.sens_v));
    const std::string dz = value(s, "GyroAimingDeadzonePresetStyleProController");
    if (dz == "Medium") op.stabilization = kStabMedium;
    else if (dz == "Strong") op.stabilization = kStabStrong;
    else if (dz == "Custom")
        op.stabilization = number(value(s, "GyroAimingDeadzoneCustomValueStyleProController"), 2.5f);
    else op.stabilization = kStabMinimal;
    op.stabilization = std::fmin(5.f, std::fmax(0.f, op.stabilization));
    op.zoom = std::fmin(1.f, std::fmax(0.1f, number(value(s, "GyroAimingZoomSensitivityStyleProController"), 1.f)));
    op.shoot_down =
        std::fmin(50.f, std::fmax(1.f, number(value(s, "GyroAimingShootSensitivityDownStyleProController"), 17.f)));
    const std::string axis = value(s, "GyroAimingTurningAxisStyleProController");
    op.axis = axis == "Roll" ? TurnAxis::Roll : axis == "YawPlusRoll" ? TurnAxis::YawPlusRoll : TurnAxis::Yaw;
    op.invert_x = boolean(value(s, "GyroAimingInvertXStyleProController"), false);
    op.invert_y = boolean(value(s, "GyroAimingInvertYStyleProController"), false);
    g_options = op;
    log("menu: mode %s, sensitivity %s %.1f/%.1f, stabilization %s %.1f, zoom %.2f, recoil %.0f, axis %s, "
        "invert %d/%d",
        mode.empty() ? "(default)" : mode.c_str(), preset.empty() ? "(default)" : preset.c_str(), op.sens_h, op.sens_v,
        dz.empty() ? "(default)" : dz.c_str(), op.stabilization, op.zoom, op.shoot_down,
        axis.empty() ? "(default)" : axis.c_str(), op.invert_x, op.invert_y);
}

}  // namespace

const MenuOptions& menu_options() {
    const ULONGLONG now = GetTickCount64();
    if (now < g_next) return g_options;
    g_next = now + 1000;
    if (g_path.empty()) {
        PWSTR local = nullptr;
        if (SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local) != S_OK) return g_options;
        g_path = std::wstring(local) + L"\\CD Projekt Red\\Cyberpunk 2077\\UserSettings.json";
        CoTaskMemFree(local);
    }
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExW(g_path.c_str(), GetFileExInfoStandard, &a)) return g_options;
    if (CompareFileTime(&a.ftLastWriteTime, &g_stamp) != 0) {
        g_stamp = a.ftLastWriteTime;
        load();
    }
    return g_options;
}

}  // namespace gyro
