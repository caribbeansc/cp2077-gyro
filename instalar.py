#!/usr/bin/env python3
"""Instala o quita cp2077-gyro en una copia de Cyberpunk 2077.

  python3 instalar.py "RUTA/Cyberpunk 2077"            instala
  python3 instalar.py "RUTA/Cyberpunk 2077" --quitar   deshace todo

Instala:
  bin/x64/version.dll           el mod
  bin/x64/cp2077_gyro.ini       ajustes de lectura del mando (solo si no existe)
  r6/config/settings/platform/pc/options.json
                                añade el grupo oficial «Ajustes del giroscopio» (copia previa: options.json.antes-gyro)
En Steam (Proton) hace falta la opción de arranque: WINEDLLOVERRIDES="version=n,b" %command%
"""
import json, os, shutil, sys

AQUI = os.path.dirname(os.path.abspath(__file__))
GRUPO = "/controls/gyroaiming"


def opciones_pc(juego):
    return os.path.join(juego, "r6", "config", "settings", "platform", "pc", "options.json")


def instalar(juego):
    x64 = os.path.join(juego, "bin", "x64")
    if not os.path.isfile(os.path.join(x64, "Cyberpunk2077.exe")):
        sys.exit(f"No encuentro Cyberpunk2077.exe en {x64}")
    shutil.copy2(os.path.join(AQUI, "build", "version.dll"), os.path.join(x64, "version.dll"))
    ini = os.path.join(x64, "cp2077_gyro.ini")
    if not os.path.exists(ini):
        shutil.copy2(os.path.join(AQUI, "data", "cp2077_gyro.ini"), ini)
    ruta = opciones_pc(juego)
    copia = ruta + ".antes-gyro"
    if not os.path.exists(copia):
        shutil.copy2(ruta, copia)
    with open(copia, encoding="utf-8") as f:
        datos = json.load(f)
    with open(os.path.join(AQUI, "data", "opciones_giroscopio.json"), encoding="utf-8") as f:
        bloque = json.load(f)
    datos["options"] = [g for g in datos["options"] if g.get("group_name") != GRUPO] + [bloque]
    with open(ruta, "w", encoding="utf-8", newline="\r\n") as f:
        json.dump(datos, f, ensure_ascii=False, indent=4)
    print("Instalado: version.dll, cp2077_gyro.ini y el menú «Ajustes del giroscopio».")


def quitar(juego):
    x64 = os.path.join(juego, "bin", "x64")
    for n in ("version.dll", "cp2077_gyro.log"):
        p = os.path.join(x64, n)
        if os.path.exists(p):
            os.remove(p)
    ruta = opciones_pc(juego)
    if os.path.exists(ruta + ".antes-gyro"):
        shutil.move(ruta + ".antes-gyro", ruta)
    print("Quitado (cp2077_gyro.ini se deja por si se vuelve a instalar).")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    (quitar if "--quitar" in sys.argv else instalar)(sys.argv[1])
