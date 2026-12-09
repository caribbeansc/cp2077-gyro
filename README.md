# cp2077-gyro

Brings **Nintendo Switch 2's gyro aiming** to **Cyberpunk 2077 on PC**, exactly as it works there with the Pro
Controller: the same settings menu, the same rules for when it is active and the same camera formula. The controller's
gyro is read through **Steam Input**. Tested with the 2026 Steam Controller on Linux with Proton.

This is not mouse emulation. As on Switch 2, the gyro turn is added to the right stick inside the game's own look
function: the stick keeps its acceleration and aim assist, and the game keeps treating the controller as a controller.

## What the PC build has, and what the mod adds

| Piece | In the PC build (2.51) | What the mod does |
|---|---|---|
| Rules for when gyro aiming is allowed (`GyroRestrictions` blackboard): ranged weapon in hand, aiming, grenades, charged arm cyberware, holding an enemy to throw, vehicle weapons, turrets | Present in the scripts, and working | Reads the flags the scripts write |
| "Gyro Settings" menu strings, localized | Present | Adds Switch 2's Pro Controller options to the PC `options.json`, with their ranges and defaults |
| Gyro branch of the on-foot look function | Missing | Implements it with the Switch 2 formula |
| Gyro in the vehicle camera | Present, with its multipliers left at 0 | Fills them in and feeds it the turn |
| Sensor reading and conversion to camera input | Missing | Reads Steam Input (`ISteamInput::GetMotionData`) and converts it as Switch 2 does |

## How it works (same as Switch 2)

- **Activation mode:** `ActivateWhenAiming` (ranged weapons, when aiming; the default), `ActivateWhenRanged` (ranged
  weapons, always), `AlwaysOn` or `Disabled`. Motion made while the gyro is inactive is dropped, so there are no jumps
  when you start aiming again. Nothing happens in menus.
- **Turning axis:** yaw. Roll, or both together, exist in the game as a hidden option.
- **Conversion:** 90° of controller turn sweeps the screen: 1920/90 per degree horizontally and 1080/90 vertically.
- **Camera stabilization:** a per-frame dead zone. `Minimal` 0.75 (default), `Medium` 1.5, `Strong` 3, `Custom` 0–5.
- **Sensitivity:** `Precise` 3 (default), `Balanced` 8, `Freedom` 13, `Custom` 1–20, horizontal and vertical separately.
- **Zoom:** when zoomed, the gyro turn is divided by the zoom factor. In `ActivateWhenAiming` mode the zoom sensitivity
  setting is ignored; in the other modes it multiplies on top.
- **Recoil:** while shooting, turning down uses its own sensitivity (17).
- **Sniper nests:** the gyro turn is ×1.5, or ×0.5 when zoomed.

The numbers come from the Switch 2 executable: presets, conversion, dead zone and activation rules. The Python tools
used to map the PC executable are in [`re/`](re/).

## Requirements

- Cyberpunk 2077 2.51 on PC. On other versions the mod checks the code before touching it and does nothing if it does
  not match.
- A controller with a gyro that Steam Input recognizes.
- Nothing else: no RED4ext, CET or redscript.

## Install

1. Build with `make` (needs `mingw-w64`), or download the zip from the releases page.
2. Run `python3 install.py "PATH/Cyberpunk 2077"`. It copies `version.dll` and `cp2077_gyro.ini` to `bin/x64/` and adds
   the menu to the PC `options.json`, keeping a copy of the original (`options.json.pre-gyro`).
3. On Linux or Steam Deck (Proton) only, set the game's launch options in Steam to
   `WINEDLLOVERRIDES="version=n,b" %command% --launcher-skip`
4. In the game's Steam Input layout, leave the gyro **unbound** (neither mouse nor joystick): the mod reads it directly.
5. In the game: Settings → Controls → **Gyro Settings**.

To uninstall: `python3 install.py "PATH/Cyberpunk 2077" --remove`.

`cp2077_gyro.ini` only holds controller calibration: invert an axis if your controller turns the wrong way, and an
overall scale. It is reloaded while the game runs. The mod's log is `bin/x64/cp2077_gyro.log`.

## Status

- **Tested:** on foot, aiming with ranged weapons.
- **Implemented but untested:** vehicle combat, controlled turrets and cameras, sniper nests and the recoil sensitivity.

## Credits

References from [kurushimee/cyberpunk-gyro-aim](https://github.com/kurushimee/cyberpunk-gyro-aim) (the PC on-foot and
vehicle camera functions), [Havner/cp2077-mixed-input-fix](https://github.com/Havner/cp2077-mixed-input-fix) and the
[RED4ext SDK](https://github.com/wopss/RED4ext.SDK).

Uses [MinHook](https://github.com/TsudaKageyu/minhook) (BSD 2-Clause license), in `third_party/minhook`. The mod is MIT
licensed.

No game files are included: `data/gyro_options.json` only defines the menu options by their internal names and ranges;
the game supplies the text.
