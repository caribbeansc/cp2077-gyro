#include "gyro.h"

#include <windows.h>
#include <atomic>
#include <cmath>

#include "log.h"
#include "menu.h"
#include "rules.h"
#include "settings.h"
#include "steam_input.h"

namespace gyro {
namespace {

// Steam Input angular velocity: +-32768 = +-2000 degrees/s. Controller axes (the same as nn::hid on Switch 2):
// X to the right (pitch, positive = nose up), Y forward (roll, positive = tilt right), Z up (yaw, positive = turn left).
constexpr float kVel = 2000.f / 32768.f;
// Switch 2 treats the gyro as a pointer: 90 degrees sweep the screen (1920x1080).
constexpr float kPixH = 1920.f / 90.f, kPixV = 1080.f / 90.f;
constexpr int kStaleFrames = 3;

std::atomic<int> g_frame{0};

struct Accumulator {
    SRWLOCK lock = SRWLOCK_INIT;
    GyroTurn pending;
    int last = -kStaleFrames;
};
Accumulator g_acc[3];

LONGLONG g_prev_time = 0;
bool g_have_prev = false;
float g_prev_vel[3] = {0, 0, 0};

struct {
    ULONGLONG next = 0;
    unsigned frames = 0, no_data = 0, active = 0, dropped = 0;
    float degrees[3] = {0, 0, 0};  // controller rotation per axis, signed
    float pix_h = 0, pix_v = 0;    // delivered
    float accel[3] = {0, 0, 0};
} g_diag;

void report(const Settings& st) {
    const ULONGLONG now = GetTickCount64();
    if (now < g_diag.next) return;
    if (g_diag.next && st.log_level >= 1 && g_diag.frames)
        log("gyro: %u frames (%u without Steam data), %u active, %u below threshold; controller %.1f/%.1f/%.1f degrees "
            "(pitch/roll/yaw); delivered %.1f/%.1f px (left/up); accel %.2f %.2f %.2f g",
            g_diag.frames, g_diag.no_data, g_diag.active, g_diag.dropped, g_diag.degrees[0], g_diag.degrees[1],
            g_diag.degrees[2], g_diag.pix_h, g_diag.pix_v, g_diag.accel[0], g_diag.accel[1], g_diag.accel[2]);
    g_diag.frames = g_diag.no_data = g_diag.active = g_diag.dropped = 0;
    g_diag.degrees[0] = g_diag.degrees[1] = g_diag.degrees[2] = 0;
    g_diag.pix_h = g_diag.pix_v = 0;
    g_diag.next = now + (st.log_level >= 2 ? 1000 : 5000);
}

}  // namespace

void gyro_frame() {
    g_frame.fetch_add(1);
    settings_reload();
    const Settings& st = settings();
    const MenuOptions& op = menu_options();

    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t);
    QueryPerformanceFrequency(&f);
    const float dt = g_prev_time ? float(double(t.QuadPart - g_prev_time) / double(f.QuadPart)) : 0.f;
    g_prev_time = t.QuadPart;
    const bool paused = dt <= 0.f || dt > 0.1f;  // first frame or back from a pause: nothing is integrated

    ++g_diag.frames;
    float rot[3] = {0, 0, 0};  // degrees turned this frame, per controller axis
    const Motion m = steam_read();
    if (m.valid) {
        const float vel[3] = {m.vx * kVel, m.vy * kVel, m.vz * kVel};
        if (!paused && g_have_prev)
            for (int i = 0; i < 3; ++i) rot[i] = 0.5f * (vel[i] + g_prev_vel[i]) * dt * st.scale;
        for (int i = 0; i < 3; ++i) g_prev_vel[i] = vel[i];
        g_have_prev = true;
        g_diag.accel[0] = m.ax / 16384.f;
        g_diag.accel[1] = m.ay / 16384.f;
        g_diag.accel[2] = m.az / 16384.f;
    } else {
        ++g_diag.no_data;
        g_have_prev = false;
    }
    for (int i = 0; i < 3; ++i) g_diag.degrees[i] += rot[i];

    // Official turning axis and conversion.
    float h = op.axis == TurnAxis::Yaw ? rot[2] : op.axis == TurnAxis::Roll ? -rot[1] : rot[2] - rot[1];
    float v = rot[0];
    if (st.invert_x) h = -h;
    if (st.invert_y) v = -v;
    if (!paused) {  // synthetic turn for testing without a controller
        h += st.test_x * dt;
        v += st.test_y * dt;
    }
    float px_h = h * kPixH, px_v = v * kPixV;

    const bool active = st.enabled && (st.test_force || rules_active(op));
    const bool active_vehicle = st.enabled && (st.test_force || rules_active(op, true));
    if (active || active_vehicle) {
        ++g_diag.active;
        // Stabilization: hard dead zone on the frame, without accumulating what is dropped.
        const float threshold = op.stabilization * (st.reference_fps > 0 ? dt * st.reference_fps : 1.f);
        if (std::sqrt(px_h * px_h + px_v * px_v) < threshold) {
            if (px_h != 0 || px_v != 0) ++g_diag.dropped;
            px_h = px_v = 0;
        }
        if (px_h != 0 || px_v != 0) {
            for (int i = 0; i < 3; ++i) {
                if (!(i == int(Camera::Vehicle) ? active_vehicle : active)) continue;
                Accumulator& a = g_acc[i];
                AcquireSRWLockExclusive(&a.lock);
                a.pending.left += px_h;
                a.pending.up += px_v;
                ReleaseSRWLockExclusive(&a.lock);
            }
            g_diag.pix_h += px_h;
            g_diag.pix_v += px_v;
        }
    }
    report(st);
}

GyroTurn gyro_take(Camera c) {
    Accumulator& a = g_acc[int(c)];
    AcquireSRWLockExclusive(&a.lock);
    const int now = g_frame.load();
    const bool stale = now - a.last >= kStaleFrames;
    a.last = now;
    const GyroTurn r = stale ? GyroTurn{} : a.pending;
    a.pending = GyroTurn{};
    ReleaseSRWLockExclusive(&a.lock);
    return r;
}

}  // namespace gyro
