#pragma once
// Official options of Switch 2's "Gyro Settings" menu for the Pro Controller (group /controls/gyroaiming, variables
// ...StyleProController), as the game stores them in UserSettings.json. On Switch 2 they are read by native code that
// the PC build does not include; here the mod reads them.

namespace gyro {

enum class GyroMode { WhenAiming, WhenRanged, AlwaysOn, Disabled };  // same order as the official menu
enum class TurnAxis { Yaw, Roll, YawPlusRoll };

struct MenuOptions {
    GyroMode mode = GyroMode::WhenAiming;
    float sens_h = 3.0f, sens_v = 3.0f;  // official 1-20 scale; default is the "Precise" preset (3)
    float stabilization = 0.75f;         // official threshold in "pixels" per frame; default "Minimal" (0.75)
    float zoom = 1.0f;                   // GyroAimingZoomSensitivity, 0.1 to 1
    float shoot_down = 17.0f;            // GyroAimingShootSensitivityDown, 1 to 50 (hidden for the Pro Controller)
    TurnAxis axis = TurnAxis::Yaw;       // hidden for the Pro Controller; default Yaw
    bool invert_x = false, invert_y = false;
};

// Rereads UserSettings.json if it changed (cheap: checks the timestamp once per second).
const MenuOptions& menu_options();

}  // namespace gyro
