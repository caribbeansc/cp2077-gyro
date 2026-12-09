#pragma once
// Gyro device layer, copied from Switch 2's (function 0xa04140 in its executable and the ones it calls):
//
//  - Adds up the controller's rotation, in degrees and in the controller's local axes, only while gyro aiming is
//    active (menu mode and GyroRestrictions flags). Motion made while inactive is dropped, so there are no jumps when
//    aiming starts again.
//  - Horizontal = yaw (Yaw), -roll (Roll) or yaw - roll (YawPlusRoll). Vertical = pitch.
//  - Converts it to "mouse pixels" per frame: 1920/90 per degree horizontally and 1080/90 vertically.
//  - Stabilization: a hard dead zone. If the frame's magnitude is below the threshold, the whole frame is dropped.
//
// On Switch 2 this is emitted as IK_GyroX/IK_GyroY events -> CameraGyroX/Y actions. The PC build lacks the branch of
// the look function that reads them, so the mod hands the values straight to that function (look.cpp).

namespace gyro {

struct GyroTurn {
    float left = 0, up = 0;  // official "mouse pixels": positive = turn left / look up
};

enum class Camera { FirstPerson = 0, Device = 1, Vehicle = 2 };

// Once per frame, from the game's controller read.
void gyro_frame();
// What was accumulated for that camera since the last call. If the camera has not asked for several frames (menu,
// loading), returns 0 and drops what was accumulated.
GyroTurn gyro_take(Camera c);

}  // namespace gyro
