#!/usr/bin/env python3
# Step 3: follow CName "getters" (small functions that register a name) to the global variables where the name is
# stored, and to the functions that read those variables.
#   python3 step3_cname_getters.py 0xGETTER [0xGETTER...]
import sys, pickle, os, collections
sys.path.insert(0, os.path.dirname(__file__))
from pe import Exe

e = Exe("game/Cyberpunk2077.exe")
e.hash_addr, e.addr_hash = pickle.load(open("game/hashes.pkl", "rb"))


def call_globals(site):
    """Looks for 'lea rcx, [rip+X]' in the instructions before the call."""
    res = []
    code = e.read(site - 40, 45)
    for i in range(len(code) - 7):
        if code[i] in (0x48, 0x4C) and code[i + 1] == 0x8D and (code[i + 2] & 0xC7) == 0x05:
            rel = int.from_bytes(code[i + 3:i + 7], "little", signed=True)
            va = site - 40 + i + 7 + rel
            reg = (code[i + 2] >> 3) & 7
            if code[i] == 0x4C:
                reg += 8
            if reg == 1 and i + 7 <= 40:  # rcx
                res.append(va)
    return res[-1:]


for arg in sys.argv[1:]:
    g = int(arg, 16)
    print(f"=== getter {e.name(g)}")
    print(e.dis(g, 12, until_ret=True))
    calls = e.calls_to(g)
    print(f"  called from {len(calls)} sites")
    found = []
    for c in calls[:20]:
        gl = call_globals(c)
        print(f"    {e.name(c)}  -> global {', '.join(hex(x) for x in gl)}")
        found += gl
    if found:
        refs = e.refs_to(found, instr_end=(4, 5, 8))
        readers = collections.defaultdict(set)
        for pos, dest, extra in refs:
            readers[dest].add(e.name(pos - 3).split("+")[0])
        for gl in found:
            print(f"  readers of {gl:#x}: {sorted(readers.get(gl, []))[:12]}")
