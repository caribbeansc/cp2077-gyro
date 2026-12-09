#!/usr/bin/env python3
# Paso 5: quién salta a un trozo (función partida en caliente/frío) y quién lee unos desplazamientos de un objeto.
#   python3 re5.py saltos 0xTROZO
#   python3 re5.py campo 0x294 0x298 [--cerca 0xINI 0xFIN]
import sys, pickle, os, re, collections
sys.path.insert(0, os.path.dirname(__file__))
from pe import Exe
import numpy as np

e = Exe("juego/Cyberpunk2077.exe")
e.hash_dir, e.dir_hash = pickle.load(open("juego/hashes.pkl", "rb"))
n, v, vs, p, ps = e.text
t = e._text_np()

if sys.argv[1] == "saltos":
    dest = int(sys.argv[2], 16)
    dfin = int(sys.argv[3], 16) if len(sys.argv) > 3 else dest + 1
    res = []
    for k in range(4):
        m = (ps - 2 - k) // 4
        rel = np.frombuffer(t[2 + k:2 + k + 4 * m].tobytes(), dtype="<i4").astype(np.int64)
        pos = v + k + 4 * np.arange(m, dtype=np.int64)
        # jcc rel32: 0F 8x rel32 (6 bytes): disp en pos+2, fin en pos+6
        obj = pos + 6 + rel
        for i in np.nonzero((obj >= dest) & (obj < dfin))[0]:
            if t[k + 4 * i] == 0x0F and 0x80 <= t[k + 4 * i + 1] <= 0x8F:
                res.append(("jcc", int(pos[i])))
    for k in range(4):
        m = (ps - 1 - k) // 4
        rel = np.frombuffer(t[1 + k:1 + k + 4 * m].tobytes(), dtype="<i4").astype(np.int64)
        pos = v + k + 4 * np.arange(m, dtype=np.int64)
        obj = pos + 5 + rel
        for i in np.nonzero((obj >= dest) & (obj < dfin))[0]:
            if t[k + 4 * i] in (0xE8, 0xE9):
                res.append(("call" if t[k + 4 * i] == 0xE8 else "jmp", int(pos[i])))
    for tipo, pos in sorted(res, key=lambda x: x[1]):
        if dest <= pos < dfin:
            continue
        print(tipo, hex(pos), e.nombre(pos))
elif sys.argv[1] == "campo":
    offs = [int(x, 16) for x in sys.argv[2:] if x.startswith("0x") and "--" not in x]
    cerca = None
    if "--cerca" in sys.argv:
        i = sys.argv.index("--cerca")
        cerca = (int(sys.argv[i + 1], 16), int(sys.argv[i + 2], 16))
        offs = [int(x, 16) for x in sys.argv[2:i]]
    # disp32 = off con ModRM de [reg+disp32] (mod=10): busca los 4 bytes del desplazamiento precedidos de un ModRM 0x80-0xBF
    cuenta = collections.Counter()
    for off in offs:
        patron = off.to_bytes(4, "little")
        datos = e.mm[p:p + ps]
        for mm in re.finditer(re.escape(patron), datos):
            pos = v + mm.start()
            if cerca and not (cerca[0] <= pos < cerca[1]):
                continue
            # decodifica la instrucción que contiene el disp: prueba inicios de 2 a 6 bytes antes
            for back in range(2, 8):
                ini = pos - back
                ins = next(e.cs.disasm(bytes(e.lee(ini, 15)), ini), None)
                if ins and ins.address + ins.size > pos and f"{off:#x}]" in ins.op_str and ("xmm" in ins.op_str or "dword" in ins.op_str):
                    print(f"{off:#x}  {ins.address:#x}: {ins.mnemonic} {ins.op_str}   en {e.nombre(ins.address)}")
                    cuenta[e.nombre(ins.address).split('+')[0]] += 1
                    break
    print(cuenta.most_common(30))
