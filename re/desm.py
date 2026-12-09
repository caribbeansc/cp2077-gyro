#!/usr/bin/env python3
# Desensambla un rango o una función, marcando hashes de la lista de direcciones y CNames conocidos.
#   python3 dis.py 0xINICIO [0xFIN]      (sin FIN: la función de .pdata que contiene INICIO)
import sys, pickle, os, re
sys.path.insert(0, os.path.dirname(__file__))
from pe import Exe

def fnv1a64(s):
    h = 0xCBF29CE484222325
    for b in s.encode():
        h ^= b
        h = (h * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h

NOMBRES = {}
ruta_nombres = os.path.join(os.path.dirname(os.path.abspath(__file__)), "cnames.txt")
if os.path.exists(ruta_nombres):
    for l in open(ruta_nombres):
        l = l.strip()
        if l:
            NOMBRES[fnv1a64(l)] = l

e = Exe("juego/Cyberpunk2077.exe")
e.hash_dir, e.dir_hash = pickle.load(open("juego/hashes.pkl", "rb"))
ini = int(sys.argv[1], 16)
if len(sys.argv) > 2:
    fin = int(sys.argv[2], 16)
else:
    f = e.funcion(ini)
    ini, fin = f if f else (ini, ini + 0x200)
print(f"; {e.nombre(ini)}  hasta {fin:#x}")
cod = e.lee(ini, fin - ini)
for ins in e.cs.disasm(bytes(cod), ini):
    extra = ""
    if ins.address in e.dir_hash:
        extra += f"   <== hash {e.dir_hash[ins.address][0]}"
    for m in re.findall(r"0x[0-9a-f]{12,16}", ins.op_str):
        v = int(m, 16)
        if v in NOMBRES:
            extra += f"   ; n\"{NOMBRES[v]}\""
    if ins.mnemonic == "call" and ins.op_str.startswith("0x"):
        d = int(ins.op_str, 16)
        if d in e.dir_hash:
            extra += f"   ; hash {e.dir_hash[d][0]}"
    m = re.search(r"\[rip ([+-]) (0x[0-9a-f]+)\]", ins.op_str)
    if m:
        dest = ins.address + ins.size + (int(m.group(2), 16) * (1 if m.group(1) == "+" else -1))
        extra += f"   ; [{dest:#x}]"
    print(f"{ins.address:x}: {ins.mnemonic} {ins.op_str}{extra}")
