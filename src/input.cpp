#include "input.h"

#include <windows.h>
#include <MinHook.h>

#include "addresses.h"
#include "gyro.h"
#include "log.h"
#include "look.h"
#include "rules.h"
#include "settings.h"

namespace gyro {

float g_left_trigger = 0, g_right_trigger = 0;

namespace {

constexpr uint32_t kHashXInputUpdate = 3617596257;  // XInput device: reads the controller and appends events

using Update_t = uint64_t(__fastcall*)(void* device, EventList* list, void* source);
Update_t g_original = nullptr;

struct {
    ULONGLONG next = 0;
    unsigned calls = 0;
    void* last_device = nullptr;
    uint64_t last_index = ~0ull;
} g_diag;

uint64_t __fastcall update_hook(void* device, EventList* list, void* source) {
    const uint32_t before = list ? list->size : 0;
    const uint64_t r = g_original(device, list, source);
    // Triggers this frame (the game only creates their events when one of them is not at rest).
    if (list) {
        float lt = 0, rt = 0;
        for (uint32_t i = before; i < list->size; ++i) {
            const InputEvent& e = list->data[i];
            if (e.action == 3 && e.key == kIK_Pad_LeftTrigger) lt = e.value;
            if (e.action == 3 && e.key == kIK_Pad_RightTrigger) rt = e.value;
        }
        g_left_trigger = lt;
        g_right_trigger = rt;
    }
    ++g_diag.calls;
    gyro_frame();
    const uint64_t index = *reinterpret_cast<uint32_t*>(static_cast<char*>(device) + 8);
    if (device != g_diag.last_device || index != g_diag.last_index) {
        log("input: XInput device %p, index %llu", device, (unsigned long long)index);
        g_diag.last_device = device;
        g_diag.last_index = index;
    }
    const ULONGLONG now = GetTickCount64();
    if (now >= g_diag.next) {
        if (g_diag.next && settings().log_level >= 1) {
            log("input: %u controller reads; LT %.2f RT %.2f", g_diag.calls, g_left_trigger, g_right_trigger);
            rules_report();
            look_report();
        }
        g_diag.calls = 0;
        g_diag.next = now + (settings().log_level >= 2 ? 1000 : 5000);
    }
    return r;
}

}  // namespace

bool input_install() {
    const uintptr_t f = address(kHashXInputUpdate);
    log("input: XInput update at %p", (void*)f);
    if (!f) return false;
    // Check that the code is the expected one: it starts with push rbx.
    const unsigned char* c = reinterpret_cast<const unsigned char*>(f);
    if (!(c[0] == 0x40 && c[1] == 0x53) && !(c[0] == 0x53)) {
        log("input: unexpected code at %p (%02x %02x %02x %02x); not hooking", (void*)f, c[0], c[1], c[2], c[3]);
        return false;
    }
    if (MH_CreateHook(reinterpret_cast<void*>(f), reinterpret_cast<void*>(&update_hook),
                      reinterpret_cast<void**>(&g_original)) != MH_OK ||
        MH_EnableHook(reinterpret_cast<void*>(f)) != MH_OK) {
        log("input: could not hook");
        return false;
    }
    log("input: hooked");
    return true;
}

}  // namespace gyro
