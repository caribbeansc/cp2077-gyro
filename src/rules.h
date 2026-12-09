#pragma once
// When the gyro acts, with Switch 2's rules (function 0xa0538c in its executable):
//
//   Disabled                       never
//   Always on                      whenever the camera moves
//   Ranged weapons (always)        flag ActivateGyroAimingForRangedWeapons
//   Ranged weapons (when aiming)   flag ActivateGyroAimingForAiming
//
// The flags live in the GyroRestrictions blackboard and are set by the game's scripts (identical on PC and Switch 2):
// a ranged weapon in hand; aiming it or a throwable weapon; charging a grenade or arm cyberware; holding an enemy
// ready to throw; vehicle weapons; sniper nests and turrets. On Switch 2 native code receives them through blackboard
// listeners; the mod sees them by hooking blackboard writes (blackboard.cpp).
#include "menu.h"

namespace gyro {

bool rules_install();
bool rules_active(const MenuOptions& op, bool vehicle = false);
bool rules_shooting();     // IsShootingWithRangedWeapon
bool rules_sniper_nest();  // SniperNestDevice.IsInTheSniperNest
void rules_report();       // one diagnostic line with the state and the writes seen

}  // namespace gyro
