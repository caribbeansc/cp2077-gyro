// The gyro branch of the look function, which the PC build does not have.
//
// The player's look function (hash 2761697535; 0x2314dc0 on Switch 2) computes how much the camera turns every frame:
// it looks up CameraX/Y (stick) and CameraMouseX/Y (mouse) in the action list and returns
//
//     yaw = -f * (stick + mouse)        pitch = f * (stick + mouse)
//
// The Switch 2 one also has a branch for CameraGyroX/Y, added to the stick (the stick keeps its acceleration and aim
// assist; the gyro goes on top, like a mouse):
//
//     Gyaw   = k * cfg[0x40] * cfg[0x48] * CameraGyroX          cfg[0x40], cfg[0x44]: menu sensitivity H and V
//     Gpitch = k * cfg[0x44] * cfg[0x4c] * CameraGyroY          cfg[0x48], cfg[0x4c]: +1, or -1 when inverted
//     zoomG  = zoom > 1 ? ("when aiming" mode ? 1 : ZoomSensitivity) / zoom : 1
//     yaw    = -f * (stick + Gyaw * zoomG)       pitch = f * (stick + Gpitch * zoomG)
//
// k is the same TweakDB value that scales the mouse (self+0x5c) and f the same time dilation curve (self+0xa8).
// While shooting, turning down uses GyroAimingShootSensitivityDown instead of the vertical sensitivity. In a sniper
// nest the gyro is multiplied by 1.5 (by 0.5 when zoomed).
//
// The mod hooks the function and, after the original, adds that branch to the output with the values from gyro.cpp.
// It is called by the first person look update (4250476093) and by the controlled device view update (858921847);
// the mod only acts inside those.
#include "look.h"

#include <windows.h>
#include <MinHook.h>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "addresses.h"
#include "gyro.h"
#include "log.h"
#include "menu.h"
#include "rules.h"
#include "settings.h"

namespace gyro {
namespace {

constexpr uint32_t kHashLook = 2761697535;         // look input for the frame
constexpr uint32_t kHashFirstPerson = 4250476093;
constexpr uint32_t kHashDevice = 858921847;
constexpr uint32_t kHashFlat = 3713993698;         // TweakDB float from its reference
constexpr uint32_t kHashCurve = 2142967097;        // evaluates a curve

using Look_t = float*(__fastcall*)(void* self, float* out, float* dt, float* zoom, void* a5, void* actions);
using Update_t = void*(__fastcall*)(void* a, void* b, void* c, void* d);
using Flat_t = float(__fastcall*)(void* ref);
using Curve_t = float(__fastcall*)(void* curve, float x);

Look_t g_look = nullptr;
Update_t g_first_person = nullptr, g_device = nullptr;
Flat_t g_flat = nullptr;
Curve_t g_curve = nullptr;
DWORD g_tls = TLS_OUT_OF_INDEXES;  // 0 outside the updates, 1 first person, 2 device

struct {
    unsigned calls = 0, first_person = 0, device = 0, with_gyro = 0, no_owner = 0, no_actions = 0;
    float px_h = 0, px_v = 0, deg_h = 0, deg_v = 0;
    float k = 0, f = 0, zoom = 0, gz = 0;
    float cfg[6] = {};
    float out_h = 0, out_v = 0;
    bool cfg_warned = false;
} g_diag;

// Writes the menu options where Switch 2's settings code writes them (0x1fd139c): the four floats of the sensitivity
// block that the PC build leaves at 0. On PC the block is at object+0x6c0 (fields +0x700).
void write_cfg(char* source, float sens_h, float sens_v, float sign_x, float sign_y) {
    using Cfg_t = char*(__fastcall*)(void*);
    char* cfg = reinterpret_cast<Cfg_t>((*reinterpret_cast<void***>(source))[0x340 / 8])(source);
    if (!cfg || cfg - source != 0x6c0) {
        if (!g_diag.cfg_warned) {
            log("look: sensitivity block is not where expected (%p relative to %p); not filling it", cfg, source);
            g_diag.cfg_warned = true;
        }
        return;
    }
    float* c = reinterpret_cast<float*>(cfg);
    c[0x40 / 4] = sens_h;
    c[0x44 / 4] = sens_v;
    c[0x48 / 4] = sign_x;
    c[0x4c / 4] = sign_y;
    for (int i = 0; i < 6; ++i) g_diag.cfg[i] = c[2 + i];  // +0x8..+0x1c: mouse and pad, for the log
}

void gyro_branch(void* self, float* out, const float* dt, const float* zoom, void* actions, const GyroTurn& g) {
    auto** s = reinterpret_cast<void**>(self);
    void* owner = s[0];
    const int* refs = static_cast<const int*>(s[1]);
    char* source = static_cast<char*>(s[2]);
    if (!owner || !refs || *refs == 0 || !source) {  // like the original: no live player, no input
        ++g_diag.no_owner;
        return;
    }
    const MenuOptions& op = menu_options();
    const float sens_v = (g.up < 0 && rules_shooting()) ? op.shoot_down : op.sens_v;
    const float sign_x = op.invert_x ? -1.f : 1.f, sign_y = op.invert_y ? -1.f : 1.f;
    write_cfg(source, op.sens_h, sens_v, sign_x, sign_y);
    if (!actions) {  // the game hands no camera input this frame
        ++g_diag.no_actions;
        return;
    }
    if (g.left == 0 && g.up == 0) return;

    const float k = g_flat(static_cast<char*>(self) + 0x5c);
    const float z = zoom ? *zoom : 1.f;
    float gz = z > 1.f ? (op.mode == GyroMode::WhenAiming ? 1.f : op.zoom) / z : 1.f;
    if (rules_sniper_nest()) gz *= z > 1.f ? 0.5f : 1.5f;
    void* curve = *reinterpret_cast<void**>(static_cast<char*>(self) + 0xa8);
    const float f = (curve && dt) ? g_curve(curve, dt[1]) : 1.f;

    // CameraGyroX = -left (official IK_GyroX = -H); CameraGyroY = up (IK_GyroY with "invertRelative").
    const float g_yaw = k * op.sens_h * sign_x * -g.left;
    const float g_pitch = k * sens_v * sign_y * g.up;
    const float d_yaw = -f * g_yaw * gz, d_pitch = f * g_pitch * gz;
    out[2] += d_yaw;
    out[1] += d_pitch;

    ++g_diag.with_gyro;
    g_diag.px_h += g.left;
    g_diag.px_v += g.up;
    g_diag.deg_h += d_yaw;
    g_diag.deg_v += d_pitch;
    g_diag.k = k;
    g_diag.f = f;
    g_diag.zoom = z;
    g_diag.gz = gz;
}

float* __fastcall look_hook(void* self, float* out, float* dt, float* zoom, void* a5, void* actions) {
    float* r = g_look(self, out, dt, zoom, a5, actions);
    ++g_diag.calls;
    const intptr_t scope = reinterpret_cast<intptr_t>(TlsGetValue(g_tls));
    if (scope == 0 || !r || !self) return r;
    ++(scope == 1 ? g_diag.first_person : g_diag.device);
    const GyroTurn g = gyro_take(scope == 1 ? Camera::FirstPerson : Camera::Device);
    gyro_branch(self, r, dt, zoom, actions, g);
    g_diag.out_h = std::fmax(g_diag.out_h, std::fabs(r[2]));
    g_diag.out_v = std::fmax(g_diag.out_v, std::fabs(r[1]));
    return r;
}

template <int Scope, Update_t* Original>
void* __fastcall update_hook(void* a, void* b, void* c, void* d) {
    void* previous = TlsGetValue(g_tls);
    TlsSetValue(g_tls, reinterpret_cast<void*>(intptr_t(Scope)));
    void* r = (*Original)(a, b, c, d);
    TlsSetValue(g_tls, previous);
    return r;
}

bool hook(uint32_t hash, void* detour, void** original, const char* name) {
    const uintptr_t f = address(hash);
    if (!f || MH_CreateHook(reinterpret_cast<void*>(f), detour, original) != MH_OK ||
        MH_EnableHook(reinterpret_cast<void*>(f)) != MH_OK) {
        log("look: could not hook %s (hash %u, %p)", name, hash, (void*)f);
        return false;
    }
    log("look: %s hooked at %p", name, (void*)f);
    return true;
}

}  // namespace

bool look_install() {
    g_flat = reinterpret_cast<Flat_t>(address(kHashFlat));
    g_curve = reinterpret_cast<Curve_t>(address(kHashCurve));
    const uintptr_t m = address(kHashLook);
    if (!g_flat || !g_curve || !m) {
        log("look: missing addresses (flat %p, curve %p, look %p)", (void*)g_flat, (void*)g_curve, (void*)m);
        return false;
    }
    // The expected function starts with "mov [rsp+0x20], r9; mov [rsp+0x18], r8". If the game changed, touch nothing.
    static const unsigned char kStart[10] = {0x4c, 0x89, 0x4c, 0x24, 0x20, 0x4c, 0x89, 0x44, 0x24, 0x18};
    if (memcmp(reinterpret_cast<const void*>(m), kStart, sizeof kStart) != 0) {
        log("look: the look function is not the expected one; this game version is not supported");
        return false;
    }
    g_tls = TlsAlloc();
    if (g_tls == TLS_OUT_OF_INDEXES) return false;
    if (!hook(kHashLook, reinterpret_cast<void*>(&look_hook), reinterpret_cast<void**>(&g_look), "look input"))
        return false;
    const bool a = hook(kHashFirstPerson, reinterpret_cast<void*>(&update_hook<1, &g_first_person>),
                        reinterpret_cast<void**>(&g_first_person), "first person look update");
    hook(kHashDevice, reinterpret_cast<void*>(&update_hook<2, &g_device>), reinterpret_cast<void**>(&g_device),
         "controlled device view update");
    return a;
}

void look_report() {
    if (g_diag.calls)
        log("look: %u calls (%u first person, %u device), %u with gyro, %u without player, %u without actions; gyro "
            "%.1f/%.1f px -> %.2f/%.2f degrees (yaw/pitch); k %.5f, f %.2f, zoom %.2f, zoomG %.2f; mouse %.4f/%.4f x "
            "%.3f/%.3f, pad %.3f/%.3f; max output %.2f/%.2f",
            g_diag.calls, g_diag.first_person, g_diag.device, g_diag.with_gyro, g_diag.no_owner, g_diag.no_actions,
            g_diag.px_h, g_diag.px_v, g_diag.deg_h, g_diag.deg_v, g_diag.k, g_diag.f, g_diag.zoom, g_diag.gz,
            g_diag.cfg[0], g_diag.cfg[1], g_diag.cfg[4], g_diag.cfg[5], g_diag.cfg[2], g_diag.cfg[3], g_diag.out_h,
            g_diag.out_v);
    g_diag.calls = g_diag.first_person = g_diag.device = g_diag.with_gyro = g_diag.no_owner = g_diag.no_actions = 0;
    g_diag.px_h = g_diag.px_v = g_diag.deg_h = g_diag.deg_v = g_diag.out_h = g_diag.out_v = 0;
}

}  // namespace gyro
