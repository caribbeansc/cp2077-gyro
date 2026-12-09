#!/usr/bin/env python3
# Paso 1: cadenas del giroscopio y quién las usa.
import sys, pickle, os
sys.path.insert(0, os.path.dirname(__file__))
from pe import Exe

e = Exe("juego/Cyberpunk2077.exe", "juego/cyberpunk2077_addresses.json")
pickle.dump((e.hash_dir, e.dir_hash), open("juego/hashes.pkl", "wb"))

palabras = ["Gyro", "gyro", "IK_Gyro", "Jcms", "GYRO"]
vistos = set()
for p in palabras:
    for va in e.cadenas(p):
        # recorta la cadena completa (ASCII, terminada en 0)
        ini = va
        while True:
            b = e.lee(ini - 1, 1)
            if not (32 <= b[0] < 127):
                break
            ini -= 1
        if ini in vistos:
            continue
        vistos.add(ini)
        s = bytes(e.lee(ini, 120)).split(b"\0")[0].decode(errors="replace")
        print(f"{ini:#x} {s!r}")
print("total cadenas", len(vistos))
pickle.dump(sorted(vistos), open("juego/cadenas_gyro.pkl", "wb"))
