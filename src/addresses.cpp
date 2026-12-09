#include "addresses.h"

#include <windows.h>
#include <cstdio>
#include <cstring>

#include "log.h"

namespace gyro {
namespace {

HANDLE g_file = INVALID_HANDLE_VALUE, g_mapping = nullptr;
const char* g_text = nullptr;
size_t g_size = 0;

const char* find(const char* begin, const char* end, const char* needle, size_t n) {
    while (begin + n <= end) {
        const char* p = static_cast<const char*>(memchr(begin, needle[0], size_t(end - begin)));
        if (!p || p + n > end) return nullptr;
        if (memcmp(p, needle, n) == 0) return p;
        begin = p + 1;
    }
    return nullptr;
}

}  // namespace

bool addresses_open() {
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);  // ...\bin\x64\Cyberpunk2077.exe
    while (n && path[n - 1] != L'\\') --n;
    path[n] = 0;
    lstrcatW(path, L"cyberpunk2077_addresses.json");
    g_file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (g_file == INVALID_HANDLE_VALUE) {
        log("addresses: cannot open cyberpunk2077_addresses.json (%lu)", GetLastError());
        return false;
    }
    LARGE_INTEGER t;
    GetFileSizeEx(g_file, &t);
    g_size = size_t(t.QuadPart);
    g_mapping = CreateFileMappingW(g_file, nullptr, PAGE_READONLY, 0, 0, nullptr);
    g_text = g_mapping ? static_cast<const char*>(MapViewOfFile(g_mapping, FILE_MAP_READ, 0, 0, 0)) : nullptr;
    if (!g_text) {
        log("addresses: cannot map the json file");
        return false;
    }
    const char* end = g_text + (g_size < 200 ? g_size : 200);
    const char* stamp = find(g_text, end, "\",", 2);
    log("addresses: %.*s", stamp ? int(stamp - g_text + 1) : 60, g_text);
    return true;
}

uintptr_t address(uint32_t hash) {
    if (!g_text) return 0;
    char needle[40];
    const int n = snprintf(needle, sizeof needle, "{\"hash\": \"%u\",", hash);
    const char* p = find(g_text, g_text + g_size, needle, size_t(n));
    if (!p) {
        log("addresses: hash %u is not in the json file", hash);
        return 0;
    }
    const char* limit = p + 400 < g_text + g_size ? p + 400 : g_text + g_size;
    const char* o = find(p, limit, "\"offset\": \"", 11);
    unsigned segment = 0, offset = 0;
    if (!o || sscanf(o + 11, "%x:%x", &segment, &offset) != 2 || segment != 1) {
        log("addresses: hash %u has no code offset", hash);
        return 0;
    }
    const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    return base + 0x1000 + offset;
}

void addresses_close() {
    if (g_text) UnmapViewOfFile(g_text);
    if (g_mapping) CloseHandle(g_mapping);
    if (g_file != INVALID_HANDLE_VALUE) CloseHandle(g_file);
    g_text = nullptr;
    g_mapping = nullptr;
    g_file = INVALID_HANDLE_VALUE;
}

}  // namespace gyro
