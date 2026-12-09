#!/usr/bin/env python3
# Paso 2: referencias rip-relativas a las cadenas del giroscopio, agrupadas por función.
import sys, pickle, os, collections
sys.path.insert(0, os.path.dirname(__file__))
from pe import Exe

e = Exe("juego/Cyberpunk2077.exe")
e.hash_dir, e.dir_hash = pickle.load(open("juego/hashes.pkl", "rb"))
cadenas = {}
for linea in open("cadenas_gyro.txt"):
    if linea.startswith("0x"):
        va, s = linea.split(" ", 1)
        cadenas[int(va, 16)] = s.strip()
refs = e.refs_a(cadenas.keys(), fin_instr=(4, 5, 8))
# también punteros de 8 bytes en .rdata/.data a las cadenas (tablas)
import re as _re, struct
ptrs = collections.defaultdict(list)
for n, v, vs, p, ps in e.secs:
    if n not in (".rdata", ".data"):
        continue
    datos = e.mm[p:p + ps]
    objetivo = set(cadenas.keys())
    import numpy as np
    arr = np.frombuffer(datos[: len(datos) // 8 * 8], dtype="<u8")
    idx = np.nonzero(np.isin(arr, np.array(sorted(objetivo), dtype=np.uint64)))[0]
    for i in idx:
        ptrs[int(arr[i])].append(v + 8 * int(i))
por_cadena = collections.defaultdict(list)
for pos, obj, extra in refs:
    por_cadena[obj].append(pos)
for va, s in sorted(cadenas.items(), key=lambda x: x[1]):
    r = por_cadena.get(va, [])
    fs = sorted(set(e.nombre(x - 3) for x in r))
    print(f"{s:70s} código: {len(r):3d}  tablas: {len(ptrs.get(va, []))}")
    for f in fs[:6]:
        print("      ", f)
    for t in ptrs.get(va, [])[:3]:
        print("       tabla en", hex(t))
pickle.dump((dict(por_cadena), dict(ptrs)), open("juego/refs_gyro.pkl", "wb"))
