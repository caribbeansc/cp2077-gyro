#!/usr/bin/env python3
# Step 4: who uses a CName. A CName is the 64-bit FNV-1a of the text. Code uses it as an immediate (movabs) or reads it
# from a global variable filled by a static initializer. This script looks for both.
#   python3 step4_cname_uses.py NAME [NAME...]
import sys, pickle, os, re, collections, struct
sys.path.insert(0, os.path.dirname(__file__))
from pe import Exe


def fnv1a64(s):
    h = 0xCBF29CE484222325
    for b in s.encode():
        h ^= b
        h = (h * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


e = Exe("game/Cyberpunk2077.exe")
e.hash_addr, e.addr_hash = pickle.load(open("game/hashes.pkl", "rb"))
n, v, vs, p, ps = e.text
text = e.mm[p:p + ps]

for name in sys.argv[1:]:
    h = fnv1a64(name)
    pattern = struct.pack("<Q", h)
    uses = [v + m.start() for m in re.finditer(re.escape(pattern), text)]
    print(f"=== {name}  hash {h:#x}  immediates: {len(uses)}")
    found = set()
    funcs = collections.Counter()
    for u in uses:
        f = e.name(u).split("+")[0]
        funcs[f] += 1
        # initializer? look for 'mov [rip+X], rbx/rax...' in the next 60 bytes
        code = e.read(u + 8, 60)
        for ins in e.cs.disasm(bytes(code), u + 8):
            if ins.mnemonic == "mov" and ins.op_str.split(",")[0].startswith("qword ptr [rip"):
                off = int(ins.op_str.split("+ ")[1].split("]")[0], 16)
                found.add(ins.address + ins.size + off)
            if ins.mnemonic == "ret":
                break
    for f, c in funcs.most_common(15):
        print(f"   immediate in {f} ({c})")
    if found:
        refs = e.refs_to(sorted(found), instr_end=(4, 5, 8))
        readers = collections.defaultdict(set)
        for pos, dest, extra in refs:
            readers[dest].add(e.name(pos - 3).split("+")[0])
        for g in sorted(found):
            r = sorted(readers.get(g, []))
            print(f"   global {g:#x}: {len(r)} functions -> {r[:10]}")
