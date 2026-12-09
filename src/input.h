#pragma once
// Trigger reading: the game's XInput device (red::input, hash 3617596257) appends one event per button or axis to a
// list (DynArray<InputEvent>) every frame. The mod only reads it: LT and RT back up "aiming" and "shooting" while the
// official blackboard flags have not been seen. This read also marks the frame: the gyro is read there (gyro.cpp).
#include <cstdint>

namespace gyro {

constexpr uint32_t kIK_Pad_LeftTrigger = 150;
constexpr uint32_t kIK_Pad_RightTrigger = 151;

// Trigger values in the last frame (0 to 1), read from the game's own events.
extern float g_left_trigger, g_right_trigger;

#pragma pack(push, 1)
struct InputEvent {   // 0x48 bytes, as the game creates them
    uint32_t key;     // +0x00 EInputKey
    uint32_t action;  // +0x04 1 press, 2 release, 3 axis
    float value;      // +0x08
    uint64_t zero0c;  // +0x0c
    uint32_t zero14;  // +0x14
    uint64_t zero18;  // +0x18
    uint32_t type;    // +0x20 1 = key or axis event
    uint32_t zero24;  // +0x24
    uint64_t source;  // +0x28 (third argument of the device update)
    uint64_t index;   // +0x30 controller index (device field +8)
    uint64_t zero38;  // +0x38
    uint8_t zero40;   // +0x40
    uint8_t padding[7];
};
#pragma pack(pop)
static_assert(sizeof(InputEvent) == 0x48, "InputEvent");

struct EventList {  // red::DynArray<InputEvent>
    InputEvent* data;
    uint32_t capacity;
    uint32_t size;
};

bool input_install();

}  // namespace gyro
