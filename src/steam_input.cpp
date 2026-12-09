#include "steam_input.h"

#include <windows.h>
#include <cstdio>

#include "log.h"

namespace gyro {
namespace {

#pragma pack(push, 1)
struct MotionData {  // InputMotionData_t
    float qx, qy, qz, qw;
    float ax, ay, az;
    float vx, vy, vz;
};
#pragma pack(pop)

using Accessor_t = void*(__cdecl*)();
using Init_t = bool(__cdecl*)(void*, bool);
using RunFrame_t = void(__cdecl*)(void*, bool);
using Connected_t = int(__cdecl*)(void*, uint64_t*);
using MotionData_t = MotionData(__cdecl*)(void*, uint64_t);
using Type_t = int(__cdecl*)(void*, uint64_t);

void* g_input = nullptr;
Init_t g_init = nullptr;
RunFrame_t g_run_frame = nullptr;
Connected_t g_connected = nullptr;
MotionData_t g_motion = nullptr;
Type_t g_type = nullptr;
bool g_started = false, g_failed = false;
ULONGLONG g_next = 0;
uint64_t g_last_handle = ~0ull;

}  // namespace

bool steam_prepare() {
    if (g_started) return true;
    if (g_failed) return false;
    const ULONGLONG now = GetTickCount64();
    if (now < g_next) return false;
    g_next = now + 1000;
    HMODULE steam = GetModuleHandleW(L"steam_api64.dll");
    if (!steam) return false;
    if (!g_init) {
        g_init = reinterpret_cast<Init_t>(GetProcAddress(steam, "SteamAPI_ISteamInput_Init"));
        g_run_frame = reinterpret_cast<RunFrame_t>(GetProcAddress(steam, "SteamAPI_ISteamInput_RunFrame"));
        g_connected = reinterpret_cast<Connected_t>(GetProcAddress(steam, "SteamAPI_ISteamInput_GetConnectedControllers"));
        g_motion = reinterpret_cast<MotionData_t>(GetProcAddress(steam, "SteamAPI_ISteamInput_GetMotionData"));
        g_type = reinterpret_cast<Type_t>(GetProcAddress(steam, "SteamAPI_ISteamInput_GetInputTypeForHandle"));
        if (!g_init || !g_connected || !g_motion) {
            log("steam: steam_api64.dll lacks Steam Input functions (Init %p, connected %p, motion %p)",
                (void*)g_init, (void*)g_connected, (void*)g_motion);
            g_failed = true;
            return false;
        }
    }
    if (!g_input) {
        for (int v = 9; v >= 1 && !g_input; --v) {
            char name[40];
            snprintf(name, sizeof name, "SteamAPI_SteamInput_v%03d", v);
            auto a = reinterpret_cast<Accessor_t>(GetProcAddress(steam, name));
            if (!a) continue;
            g_input = a();  // nullptr until the game has called SteamAPI_Init
            if (g_input) log("steam: interface %s ready", name);
            else return false;
        }
        if (!g_input) {
            log("steam: no SteamAPI_SteamInput_v00N accessor");
            g_failed = true;
            return false;
        }
    }
    // bExplicitlyCallRunFrame = true: the mod calls RunFrame on every read, without relying on SteamAPI_RunCallbacks.
    const bool ok = g_init(g_input, true);
    log("steam: ISteamInput::Init -> %d", ok);
    g_started = ok;
    if (!ok) g_next = now + 3000;
    return ok;
}

Motion steam_read() {
    Motion m;
    if (!steam_prepare()) return m;
    if (g_run_frame) g_run_frame(g_input, false);
    uint64_t handles[16] = {};
    const int n = g_connected(g_input, handles);
    if (n <= 0) {
        if (g_last_handle != 0) log("steam: no controller connected to Steam Input");
        g_last_handle = 0;
        return m;
    }
    m.handle = handles[0];
    m.type = g_type ? g_type(g_input, m.handle) : -1;
    if (m.handle != g_last_handle) {
        log("steam: %d controller(s); using the first, handle %llx, type %d", n, (unsigned long long)m.handle, m.type);
        g_last_handle = m.handle;
    }
    const MotionData d = g_motion(g_input, m.handle);
    m.qx = d.qx; m.qy = d.qy; m.qz = d.qz; m.qw = d.qw;
    m.ax = d.ax; m.ay = d.ay; m.az = d.az;
    m.vx = d.vx; m.vy = d.vy; m.vz = d.vz;
    m.valid = true;
    return m;
}

}  // namespace gyro
