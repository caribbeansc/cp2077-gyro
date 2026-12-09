#pragma once
#include <windows.h>
#include <cstdarg>
#include <cstdio>

namespace gyro {

// Log file cp2077_gyro.log, next to the DLL. Thread safe.
void log_open(HMODULE dll);
void log(const char* fmt, ...) __attribute__((format(printf, 1, 2)));

}  // namespace gyro
