#pragma once
#include <cstdint>

namespace gyro {

// Resolves game functions by their stable hash from cyberpunk2077_addresses.json (the same scheme RED4ext uses):
// hashes stay the same across patches even when addresses change.
bool addresses_open();
// In-memory address of the function with that hash, or 0 if it is not listed.
uintptr_t address(uint32_t hash);
void addresses_close();

}  // namespace gyro
