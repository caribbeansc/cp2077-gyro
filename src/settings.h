#pragma once
#include <windows.h>

namespace gyro {

// Mod settings in cp2077_gyro.ini, next to the DLL. The gyro preferences (mode, sensitivity, stabilization...) live in
// the game's menu, as on Switch 2; this file only holds what the game does not have: controller calibration and
// testing aids. It is reloaded while the game runs.
struct Settings {
    bool enabled = true;
    bool invert_x = false, invert_y = false;  // controller calibration, not preference (the menu has Invert for that)
    float scale = 1.0f;                       // controller turn multiplier; 1 = real degrees, as on Switch 2
    // The official stabilization is a per-frame threshold. Switch 2 runs at 30 fps in quality mode; to feel the same at
    // any frame rate the threshold is scaled to this reference. 0 = literal per-frame threshold.
    float reference_fps = 30.0f;
    int log_level = 1;  // 0 startup and errors only, 1 summary every 5 s, 2 every second
    // Testing without a controller: synthetic turn in degrees per second (left, up), and bypassing the activation rules.
    float test_x = 0, test_y = 0;
    bool test_force = false;
};

void settings_load(HMODULE dll);
void settings_reload();  // at most once per second, and only if the file changed
const Settings& settings();

}  // namespace gyro
