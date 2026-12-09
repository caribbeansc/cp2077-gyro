#include "settings.h"

#include <cstdlib>

#include "log.h"

namespace gyro {
namespace {

Settings g_settings;
wchar_t g_path[MAX_PATH];
FILETIME g_stamp{};

float read_float(const wchar_t* section, const wchar_t* key, float fallback) {
    wchar_t buf[64];
    GetPrivateProfileStringW(section, key, L"", buf, 64, g_path);
    return buf[0] ? wcstof(buf, nullptr) : fallback;
}

int read_int(const wchar_t* section, const wchar_t* key, int fallback) {
    return GetPrivateProfileIntW(section, key, fallback, g_path);
}

void read() {
    Settings s;
    s.enabled = read_int(L"Gyro", L"Enabled", 1) != 0;
    s.invert_x = read_int(L"Gyro", L"InvertX", 0) != 0;
    s.invert_y = read_int(L"Gyro", L"InvertY", 0) != 0;
    s.scale = read_float(L"Gyro", L"Scale", s.scale);
    s.reference_fps = read_float(L"Gyro", L"ReferenceFps", s.reference_fps);
    s.log_level = read_int(L"Gyro", L"LogLevel", 1);
    s.test_x = read_float(L"Test", L"TurnX", 0);
    s.test_y = read_float(L"Test", L"TurnY", 0);
    s.test_force = read_int(L"Test", L"Force", 0) != 0;
    g_settings = s;
    log("settings: enabled %d, invert %d/%d, scale %.2f, reference %.0f fps, log level %d, test %.1f/%.1f force %d",
        s.enabled, s.invert_x, s.invert_y, s.scale, s.reference_fps, s.log_level, s.test_x, s.test_y, s.test_force);
}

bool stamp(FILETIME& f) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(g_path, GetFileExInfoStandard, &d)) return false;
    f = d.ftLastWriteTime;
    return true;
}

}  // namespace

void settings_load(HMODULE dll) {
    DWORD n = GetModuleFileNameW(dll, g_path, MAX_PATH);
    while (n && g_path[n - 1] != L'\\') --n;
    g_path[n] = 0;
    lstrcatW(g_path, L"cp2077_gyro.ini");
    stamp(g_stamp);
    read();
}

void settings_reload() {
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next || !g_path[0]) return;
    next = now + 1000;
    FILETIME f;
    if (!stamp(f) || CompareFileTime(&f, &g_stamp) == 0) return;
    g_stamp = f;
    read();
}

const Settings& settings() { return g_settings; }

}  // namespace gyro
