#pragma once
#include <cstdint>

namespace gyro {

// Resuelve funciones del juego por su hash estable de cyberpunk2077_addresses.json (el mismo sistema que RED4ext):
// los hashes se mantienen entre parches aunque cambien las direcciones.
bool direcciones_abrir();
// Dirección en memoria de la función con ese hash, o 0 si no está.
uintptr_t direccion(uint32_t hash);
void direcciones_cerrar();

}  // namespace gyro
