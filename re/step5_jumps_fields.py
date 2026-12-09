#!/usr/bin/env python3
# Step 5: who jumps into a chunk (a function split into hot and cold parts), and who reads given offsets of an object.
#   python3 step5_jumps_fields.py jumps 0xCHUNK [0xCHUNK_END]
#   python3 step5_jumps_fields.py field 0x294 0x298 [--near 0xSTART 0xEND]
import sys, pickle, os, re, collections
import numpy as np
sys.path.insert(0, os.path.dirname(__file__))
from pe import Exe

e = Exe("game/Cyberpunk2077.exe")
e.hash_addr, e.addr_hash = pickle.load(open("game/hashes.pkl", "rb"))
n, v, vs, p, ps = e.text
t = e._text_np()

if sys.argv[1] == "jumps":
    dest = int(sys.argv[2], 16)
    dest_end = int(sys.argv[3], 16) if len(sys.argv) > 3 else dest + 1
    res = []
    for k in range(4):
        m = (ps - 2 - k) // 4
        rel = np.frombuffer(t[2 + k:2 + k + 4 * m].tobytes(), dtype="<i4").astype(np.int64)
        pos = v + k + 4 * np.arange(m, dtype=np.int64)
        # jcc rel32: 0F 8x rel32 (6 bytes): disp at pos+2, end at pos+6
        target = pos + 6 + rel
        for i in np.nonzero((target >= dest) & (target < dest_end))[0]:
            if t[k + 4 * i] == 0x0F and 0x80 <= t[k + 4 * i + 1] <= 0x8F:
                res.append(("jcc", int(pos[i])))
    for k in range(4):
        m = (ps - 1 - k) // 4
        rel = np.frombuffer(t[1 + k:1 + k + 4 * m].tobytes(), dtype="<i4").astype(np.int64)
        pos = v + k + 4 * np.arange(m, dtype=np.int64)
        target = pos + 5 + rel
        for i in np.nonzero((target >= dest) & (target < dest_end))[0]:
            if t[k + 4 * i] in (0xE8, 0xE9):
                res.append(("call" if t[k + 4 * i] == 0xE8 else "jmp", int(pos[i])))
    for kind, pos in sorted(res, key=lambda x: x[1]):
        if dest <= pos < dest_end:
            continue
        print(kind, hex(pos), e.name(pos))
elif sys.argv[1] == "field":
    offsets = [int(x, 16) for x in sys.argv[2:] if x.startswith("0x")]
    near = None
    if "--near" in sys.argv:
        i = sys.argv.index("--near")
        near = (int(sys.argv[i + 1], 16), int(sys.argv[i + 2], 16))
        offsets = [int(x, 16) for x in sys.argv[2:i]]
    # disp32 = offset with a [reg+disp32] ModRM (mod=10): find the 4 displacement bytes and decode backwards
    count = collections.Counter()
    data = e.mm[p:p + ps]
    for off in offsets:
        pattern = off.to_bytes(4, "little")
        for mm in re.finditer(re.escape(pattern), data):
            pos = v + mm.start()
            if near and not (near[0] <= pos < near[1]):
                continue
            # decode the instruction that contains the disp: try starts 2 to 7 bytes before
            for back in range(2, 8):
                start = pos - back
                ins = next(e.cs.disasm(bytes(e.read(start, 15)), start), None)
                if ins and ins.address + ins.size > pos and f"{off:#x}]" in ins.op_str and \
                        ("xmm" in ins.op_str or "dword" in ins.op_str):
                    print(f"{off:#x}  {ins.address:#x}: {ins.mnemonic} {ins.op_str}   in {e.name(ins.address)}")
                    count[e.name(ins.address).split('+')[0]] += 1
                    break
    print(count.most_common(30))
