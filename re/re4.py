#!/usr/bin/env python3
# Paso 4: quién usa un CName. Un CName es el FNV-1a de 64 bits del texto. El código lo usa como inmediato (movabs) o
# lo lee de una variable global que rellena un inicializador estático. Este script busca las dos cosas.
#   python3 re4.py NOMBRE [NOMBRE...]
import sys, pickle, os, re, collections, struct
sys.path.insert(0, os.path.dirname(__file__))
from pe import Exe

def fnv1a64(s):
    h = 0xCBF29CE484222325
    for b in s.encode():
        h ^= b
        h = (h * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h

e = Exe("juego/Cyberpunk2077.exe")
e.hash_dir, e.dir_hash = pickle.load(open("juego/hashes.pkl", "rb"))
n, v, vs, p, ps = e.text
texto = e.mm[p:p + ps]

for nombre in sys.argv[1:]:
    h = fnv1a64(nombre)
    patron = struct.pack("<Q", h)
    usos = [v + m.start() for m in re.finditer(re.escape(patron), texto)]
    print(f"=== {nombre}  hash {h:#x}  inmediatos: {len(usos)}")
    globs = set()
    funcs = collections.Counter()
    for u in usos:
        f = e.nombre(u).split("+")[0]
        funcs[f] += 1
        # ¿inicializador? busca 'mov [rip+X], rbx/rax...' en los 40 bytes siguientes
        cod = e.lee(u + 8, 60)
        for ins in e.cs.disasm(bytes(cod), u + 8):
            if ins.mnemonic == "mov" and "qword ptr [rip" in ins.op_str and ins.op_str.split(",")[0].startswith("qword ptr [rip"):
                off = int(ins.op_str.split("+ ")[1].split("]")[0], 16)
                globs.add(ins.address + ins.size + off)
            if ins.mnemonic == "ret":
                break
    for f, c in funcs.most_common(15):
        print(f"   inmediato en {f} ({c})")
    if globs:
        refs = e.refs_a(sorted(globs), fin_instr=(4, 5, 8))
        por = collections.defaultdict(set)
        for pos, obj, extra in refs:
            por[obj].add(e.nombre(pos - 3).split("+")[0])
        for g in sorted(globs):
            lect = sorted(por.get(g, []))
            print(f"   global {g:#x}: {len(lect)} funciones -> {lect[:10]}")
