#!/usr/bin/env python3
# Paso 3: seguir los "getters" de CName (funciones pequeñas que registran un nombre) hasta las variables globales
# donde se guarda el nombre y hasta las funciones que leen esas variables.
#   python3 re3.py 0xGETTER [0xGETTER...]
import sys, pickle, os, collections
sys.path.insert(0, os.path.dirname(__file__))
from pe import Exe

e = Exe("juego/Cyberpunk2077.exe")
e.hash_dir, e.dir_hash = pickle.load(open("juego/hashes.pkl", "rb"))

def globales_de_llamada(sitio):
    """Busca 'lea rcx, [rip+X]' en las instrucciones previas a la llamada."""
    res = []
    cod = e.lee(sitio - 40, 45)
    for i in range(len(cod) - 7):
        if cod[i] in (0x48, 0x4C) and cod[i + 1] == 0x8D and (cod[i + 2] & 0xC7) == 0x05:
            rel = int.from_bytes(cod[i + 3:i + 7], "little", signed=True)
            va = sitio - 40 + i + 7 + rel
            reg = (cod[i + 2] >> 3) & 7
            if cod[i] == 0x4C:
                reg += 8
            if reg == 1 and i + 7 <= 40:  # rcx
                res.append(va)
    return res[-1:]

for arg in sys.argv[1:]:
    g = int(arg, 16)
    print(f"=== getter {e.nombre(g)}")
    print(e.dis(g, 12, hasta_ret=True))
    llamadas = e.llamadas_a(g)
    print(f"  llamado desde {len(llamadas)} sitios")
    globs = []
    for c in llamadas[:20]:
        gl = globales_de_llamada(c)
        print(f"    {e.nombre(c)}  -> global {', '.join(hex(x) for x in gl)}")
        globs += gl
    if globs:
        refs = e.refs_a(globs, fin_instr=(4, 5, 8))
        por = collections.defaultdict(set)
        for pos, obj, extra in refs:
            por[obj].add(e.nombre(pos - 3).split("+")[0])
        for gl in globs:
            print(f"  lectores de {gl:#x}: {sorted(por.get(gl, []))[:12]}")
