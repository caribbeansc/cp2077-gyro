#!/usr/bin/env python3
"""Installs or removes cp2077-gyro in a copy of Cyberpunk 2077.

  python3 install.py "PATH/Cyberpunk 2077"            install
  python3 install.py "PATH/Cyberpunk 2077" --remove   undo everything

Installs:
  bin/x64/version.dll           the mod
  bin/x64/cp2077_gyro.ini       controller calibration (only if it does not exist yet)
  r6/config/settings/platform/pc/options.json
                                adds the official "Gyro Settings" group (backup: options.json.pre-gyro)
On Steam (Proton) the launch option WINEDLLOVERRIDES="version=n,b" %command% is required.
"""
import json, os, shutil, sys

HERE = os.path.dirname(os.path.abspath(__file__))
GROUP = "/controls/gyroaiming"
BACKUP = ".pre-gyro"


def pc_options(game):
    return os.path.join(game, "r6", "config", "settings", "platform", "pc", "options.json")


def install(game):
    x64 = os.path.join(game, "bin", "x64")
    if not os.path.isfile(os.path.join(x64, "Cyberpunk2077.exe")):
        sys.exit(f"Cyberpunk2077.exe not found in {x64}")
    shutil.copy2(os.path.join(HERE, "build", "version.dll"), os.path.join(x64, "version.dll"))
    ini = os.path.join(x64, "cp2077_gyro.ini")
    if not os.path.exists(ini):
        shutil.copy2(os.path.join(HERE, "data", "cp2077_gyro.ini"), ini)
    path = pc_options(game)
    backup = path + BACKUP
    if not os.path.exists(backup):
        shutil.copy2(path, backup)
    with open(backup, encoding="utf-8") as f:
        data = json.load(f)
    with open(os.path.join(HERE, "data", "gyro_options.json"), encoding="utf-8") as f:
        group = json.load(f)
    data["options"] = [g for g in data["options"] if g.get("group_name") != GROUP] + [group]
    with open(path, "w", encoding="utf-8", newline="\r\n") as f:
        json.dump(data, f, ensure_ascii=False, indent=4)
    print('Installed: version.dll, cp2077_gyro.ini and the "Gyro Settings" menu.')


def remove(game):
    x64 = os.path.join(game, "bin", "x64")
    for name in ("version.dll", "cp2077_gyro.log"):
        p = os.path.join(x64, name)
        if os.path.exists(p):
            os.remove(p)
    path = pc_options(game)
    if os.path.exists(path + BACKUP):
        shutil.move(path + BACKUP, path)
    print("Removed (cp2077_gyro.ini is kept in case you install again).")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    (remove if "--remove" in sys.argv else install)(sys.argv[1])
