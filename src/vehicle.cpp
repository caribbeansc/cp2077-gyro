// Vehicle camera: here the PC build does include Switch 2's gyro code, but nothing feeds it.
//
//  - The vehicle input collector (hash 501486464) stores CameraGyroX/Y at +0x294/+0x298. On PC nothing produces those
//    actions, so the mod adds the turn there (only on the object that drives the player's vehicle camera: the one with
//    the +0x548 handle).
//  - The camera processor (hash 966138492) does
//        yaw += -(gyro.x * [+0x778] * [+0x700] * [+0x708])     pitch += gyro.y * [+0x778] * [+0x704] * [+0x70c]
//    with [+0x778] the mouse base and [+0x700..+0x70c] the menu sensitivity H and V and the signs, which are 0 on PC.
//    The mod fills them in as Switch 2 does.
#include <windows.h>
#include <MinHook.h>
#include <cstdint>

#include "addresses.h"
#include "gyro.h"
#include "log.h"
#include "look.h"
#include "menu.h"
#include "rules.h"

namespace gyro {
namespace {

constexpr uint32_t kHashCollector = 501486464;
constexpr uint32_t kHashProcessor = 966138492;

using Collector_t = void(__fastcall*)(void* self);
using Processor_t = void(__fastcall*)(void* self, float dt, float* stick, float* mouse, float* gyro, uint8_t b6,
                                      float* out_x, float* out_y, uint8_t* flag);
Collector_t g_collector = nullptr;
Processor_t g_processor = nullptr;
bool g_down = false;  // the last turn handed over went down (for the recoil sensitivity)
unsigned g_collector_count = 0, g_processor_count = 0;

void __fastcall collector_hook(void* self) {
    g_collector(self);
    char* u = static_cast<char*>(self);
    if (!*reinterpret_cast<void**>(u + 0x548)) return;
    const GyroTurn g = gyro_take(Camera::Vehicle);
    if (g.left == 0 && g.up == 0) return;
    *reinterpret_cast<float*>(u + 0x294) += -g.left;  // CameraGyroX
    *reinterpret_cast<float*>(u + 0x298) += g.up;     // CameraGyroY
    g_down = g.up < 0;
    if (++g_collector_count == 1) log("vehicle: first turn handed to collector %p", self);
}

void __fastcall processor_hook(void* self, float dt, float* stick, float* mouse, float* gyro, uint8_t b6,
                               float* out_x, float* out_y, uint8_t* flag) {
    const MenuOptions& op = menu_options();
    float* p = reinterpret_cast<float*>(static_cast<char*>(self) + 0x700);
    p[0] = op.sens_h;
    p[1] = (g_down && rules_shooting()) ? op.shoot_down : op.sens_v;
    p[2] = op.invert_x ? -1.f : 1.f;
    p[3] = op.invert_y ? -1.f : 1.f;
    if (++g_processor_count == 1)
        log("vehicle: camera processor %p, mouse base %.5f", self,
            *reinterpret_cast<float*>(static_cast<char*>(self) + 0x778));
    g_processor(self, dt, stick, mouse, gyro, b6, out_x, out_y, flag);
}

}  // namespace

bool vehicle_install() {
    const uintptr_t c = address(kHashCollector), p = address(kHashProcessor);
    if (!c || !p) return false;
    if (MH_CreateHook(reinterpret_cast<void*>(c), reinterpret_cast<void*>(&collector_hook),
                      reinterpret_cast<void**>(&g_collector)) != MH_OK ||
        MH_CreateHook(reinterpret_cast<void*>(p), reinterpret_cast<void*>(&processor_hook),
                      reinterpret_cast<void**>(&g_processor)) != MH_OK ||
        MH_EnableHook(reinterpret_cast<void*>(c)) != MH_OK || MH_EnableHook(reinterpret_cast<void*>(p)) != MH_OK) {
        log("vehicle: could not hook");
        return false;
    }
    log("vehicle: collector %p and processor %p hooked", (void*)c, (void*)p);
    return true;
}

}  // namespace gyro
