#pragma once
#include <windows.h>
#include <cstdarg>
#include <cstdio>

namespace gyro {

// Registro en cp2077_gyro.log, junto a la DLL. Seguro desde varios hilos.
void log_abrir(HMODULE dll);
void log(const char* fmt, ...) __attribute__((format(printf, 1, 2)));

}  // namespace gyro
