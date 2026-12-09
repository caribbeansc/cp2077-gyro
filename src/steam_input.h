#pragma once
#include <cstdint>

namespace gyro {

// Gyro reading through the game's own Steam Input API (its steam_api64.dll). Cyberpunk does not start Steam Input by
// itself, so the mod calls Init. Steam keeps using the game's controller layout for the buttons; only motion data is
// read here.
struct Motion {
    bool valid = false;
    uint64_t handle = 0;
    int type = 0;                          // ESteamInputType
    float qx = 0, qy = 0, qz = 0, qw = 1;  // orientation fused by Steam
    float ax = 0, ay = 0, az = 0;          // acceleration, +-32768 = +-2 g
    float vx = 0, vy = 0, vz = 0;          // angular velocity, +-32768 = +-2000 degrees/s
};

// Prepares the API (returns false until the game has started Steam). Cheap once it is ready.
bool steam_prepare();
// Reads the first connected controller. Call from the game thread, once per frame.
Motion steam_read();

}  // namespace gyro
