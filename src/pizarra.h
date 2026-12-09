#pragma once
#include <atomic>

namespace gyro {

// Último valor de las marcas oficiales del blackboard GyroRestrictions: -1 = aún no visto, 0 o 1.
extern std::atomic<int> g_marca_armas, g_marca_apuntar, g_marca_disparo;

bool pizarra_instalar();

}  // namespace gyro
