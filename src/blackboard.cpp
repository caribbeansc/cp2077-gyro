// Reading flags from the game's blackboards.
//
// IBlackboard.SetBool (native script handler, hash 2374179881) and the other writes end up in the blackboard's virtual
// function +0x110, SetVariant(this, &id, &variant, force). The mod hooks that function the first time it sees it. The
// id is the CName of the field name (64-bit FNV-1a, without the definition name) and the variant holds the type in [0]
// (bit 0 = value stored inline) and the value, or a pointer to it, in [8].
//
// The scripts reset the gyro flags to false and set them back to true on every update, so the time true was last seen
// is kept as well.
#include <windows.h>
#include <MinHook.h>
#include <atomic>
#include <cstdint>

#include "addresses.h"
#include "input.h"
#include "log.h"
#include "rules.h"

namespace gyro {
namespace {

constexpr uint32_t kHashSetBool = 2374179881;
constexpr uint64_t fnv1a64(const char* s) {
    uint64_t h = 0xCBF29CE484222325ull;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 0x100000001B3ull;
    return h;
}
// GyroRestrictions
constexpr uint64_t kRanged = fnv1a64("ActivateGyroAimingForRangedWeapons");
constexpr uint64_t kAiming = fnv1a64("ActivateGyroAimingForAiming");
constexpr uint64_t kShooting = fnv1a64("IsShootingWithRangedWeapon");
// SniperNestDevice
constexpr uint64_t kNest = fnv1a64("IsInTheSniperNest");
// PlayerStateMachine (fallback in case the scripts never set the gyro flags)
constexpr uint64_t kPsmOnly = fnv1a64("LocomotionDetailed");  // only exists in PlayerStateMachine
constexpr uint64_t kPsmUpperBody = fnv1a64("UpperBody");      // 6 = aiming
constexpr uint64_t kPsmWeapon = fnv1a64("RightWeapon");       // ranged weapon state; 0 = none

struct Flag {
    std::atomic<int> value{-1};  // -1 = not seen yet
    std::atomic<unsigned long long> last_true{0};
    std::atomic<unsigned> to_true{0}, to_false{0};
    bool is_set(unsigned long long now) const {
        return value.load() == 1 || (last_true.load() && now - last_true.load() < 100);
    }
};
Flag g_ranged, g_aiming, g_shooting;
std::atomic<bool> g_nest{false};
std::atomic<void*> g_psm{nullptr};
std::atomic<int> g_psm_upper_body{-1}, g_psm_weapon{-1};

using Handler_t = void(__fastcall*)(void* ctx, void* frame, void* out, int64_t a4);
using SetVariant_t = uint64_t(__fastcall*)(void* self, uint64_t* id, void* variant, uint8_t force);
Handler_t g_set_bool = nullptr;
void* g_hooked[4] = {};
SetVariant_t g_original[4] = {};
int g_count = 0;

bool readable(const void* p, size_t n) {
    MEMORY_BASIC_INFORMATION mbi;
    if (!p || !VirtualQuery(p, &mbi, sizeof mbi)) return false;
    if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    return static_cast<const char*>(p) + n <= static_cast<const char*>(mbi.BaseAddress) + mbi.RegionSize;
}

// Value of the variant as an integer (bool = 0 or 1). Returns false if it cannot be read.
bool read(const void* variant, int bytes, int& value) {
    const uint64_t* var = static_cast<const uint64_t*>(variant);
    const void* data = (var[0] & 1) ? static_cast<const void*>(&var[1]) : reinterpret_cast<const void*>(var[1]);
    if (!(var[0] & 1) && !readable(data, size_t(bytes))) return false;
    value = bytes == 1 ? int(*static_cast<const uint8_t*>(data)) : *static_cast<const int32_t*>(data);
    return true;
}

void mark(Flag& f, const char* name, const void* variant) {
    int v;
    if (!read(variant, 1, v)) return;
    v = v ? 1 : 0;
    if (v) {
        f.last_true.store(GetTickCount64());
        f.to_true.fetch_add(1);
    } else {
        f.to_false.fetch_add(1);
    }
    if (f.value.exchange(v) == -1) log("blackboard: first write of %s (%d)", name, v);
}

void note(void* self, const uint64_t* id, const void* variant) {
    if (!id || !variant) return;
    const uint64_t n = *id;
    if (n == kRanged) mark(g_ranged, "ActivateGyroAimingForRangedWeapons", variant);
    else if (n == kAiming) mark(g_aiming, "ActivateGyroAimingForAiming", variant);
    else if (n == kShooting) mark(g_shooting, "IsShootingWithRangedWeapon", variant);
    else if (n == kNest) {
        int v;
        if (read(variant, 1, v)) g_nest.store(v != 0);
    } else if (n == kPsmOnly) {
        if (g_psm.exchange(self) != self) log("blackboard: player state machine blackboard %p", self);
    } else if (n == kPsmUpperBody || n == kPsmWeapon) {
        int v;
        if (self == g_psm.load() && read(variant, 4, v)) (n == kPsmUpperBody ? g_psm_upper_body : g_psm_weapon).store(v);
    }
}

template <int I>
uint64_t __fastcall set_variant_hook(void* self, uint64_t* id, void* variant, uint8_t force) {
    note(self, id, variant);
    return g_original[I](self, id, variant, force);
}
constexpr SetVariant_t kHooks[4] = {&set_variant_hook<0>, &set_variant_hook<1>, &set_variant_hook<2>,
                                    &set_variant_hook<3>};

void __fastcall set_bool_hook(void* ctx, void* frame, void* out, int64_t a4) {
    if (ctx) {
        void* f = (*reinterpret_cast<void***>(ctx))[0x110 / 8];
        bool seen = false;
        for (int i = 0; i < g_count; ++i) seen |= g_hooked[i] == f;
        if (!seen && g_count < 4) {
            const int i = g_count++;
            g_hooked[i] = f;
            if (MH_CreateHook(f, reinterpret_cast<void*>(kHooks[i]), reinterpret_cast<void**>(&g_original[i])) ==
                    MH_OK &&
                MH_EnableHook(f) == MH_OK)
                log("blackboard: SetVariant hooked at exe+%llx",
                    (unsigned long long)(reinterpret_cast<uintptr_t>(f) -
                                         reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr))));
            else
                log("blackboard: could not hook SetVariant");
        }
    }
    g_set_bool(ctx, frame, out, a4);
}

// The official flags count as soon as the scripts have set one of them to true at least once in this session.
bool flags_live() { return g_ranged.last_true.load() || g_aiming.last_true.load(); }

// Fallback while the scripts have not set the flags: the player's "aiming" state or the left trigger. The trigger only
// counts on foot: in a vehicle it is the brake.
bool aiming(bool vehicle = false) {
    const unsigned long long now = GetTickCount64();
    if (flags_live()) return g_aiming.is_set(now);
    if (g_psm_upper_body.load() == 6) return true;
    return !vehicle && g_left_trigger > 0.3f;
}

bool ranged_weapon(bool vehicle = false) {
    const unsigned long long now = GetTickCount64();
    if (flags_live()) return g_ranged.is_set(now);
    return g_psm_weapon.load() > 0 || aiming(vehicle);
}

}  // namespace

bool rules_install() {
    const uintptr_t f = address(kHashSetBool);
    if (!f || MH_CreateHook(reinterpret_cast<void*>(f), reinterpret_cast<void*>(&set_bool_hook),
                            reinterpret_cast<void**>(&g_set_bool)) != MH_OK ||
        MH_EnableHook(reinterpret_cast<void*>(f)) != MH_OK) {
        log("blackboard: could not hook IBlackboard.SetBool; \"when aiming\" will use the left trigger");
        return false;
    }
    log("blackboard: IBlackboard.SetBool hooked");
    return true;
}

bool rules_active(const MenuOptions& op, bool vehicle) {
    switch (op.mode) {
        case GyroMode::Disabled: return false;
        case GyroMode::AlwaysOn: return true;
        case GyroMode::WhenRanged: return ranged_weapon(vehicle);
        case GyroMode::WhenAiming: return aiming(vehicle);
    }
    return false;
}

bool rules_shooting() {
    if (flags_live() && g_shooting.value.load() >= 0) return g_shooting.is_set(GetTickCount64());
    return g_right_trigger > 0.3f && ranged_weapon();
}

bool rules_sniper_nest() { return g_nest.load(); }

void rules_report() {
    log("rules: flags %s; ranged %d (to 1: %u, to 0: %u), aiming %d (%u, %u), shooting %d (%u, %u); player %p upper "
        "body %d weapon %d; LT %.2f RT %.2f; aiming %d, ranged weapon %d, nest %d",
        flags_live() ? "official" : "never seen at 1 (fallback)", g_ranged.value.load(), g_ranged.to_true.exchange(0),
        g_ranged.to_false.exchange(0), g_aiming.value.load(), g_aiming.to_true.exchange(0),
        g_aiming.to_false.exchange(0), g_shooting.value.load(), g_shooting.to_true.exchange(0),
        g_shooting.to_false.exchange(0), g_psm.load(), g_psm_upper_body.load(), g_psm_weapon.load(), g_left_trigger,
        g_right_trigger, aiming(), ranged_weapon(), g_nest.load());
}

}  // namespace gyro
