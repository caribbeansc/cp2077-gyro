#!/usr/bin/env python3
# Step 2: rip-relative references to the gyro strings, grouped by function. Reads gyro_strings.txt (the output of
# step 1 saved to a file).
import sys, pickle, os, collections
import numpy as np
sys.path.insert(0, os.path.dirname(__file__))
from pe import Exe

e = Exe("game/Cyberpunk2077.exe")
e.hash_addr, e.addr_hash = pickle.load(open("game/hashes.pkl", "rb"))
strings = {}
for line in open("gyro_strings.txt"):
    if line.startswith("0x"):
        va, s = line.split(" ", 1)
        strings[int(va, 16)] = s.strip()
refs = e.refs_to(strings.keys(), instr_end=(4, 5, 8))
# also 8-byte pointers to the strings in .rdata/.data (tables)
pointers = collections.defaultdict(list)
for n, v, vs, p, ps in e.sections:
    if n not in (".rdata", ".data"):
        continue
    data = e.mm[p:p + ps]
    arr = np.frombuffer(data[: len(data) // 8 * 8], dtype="<u8")
    idx = np.nonzero(np.isin(arr, np.array(sorted(strings), dtype=np.uint64)))[0]
    for i in idx:
        pointers[int(arr[i])].append(v + 8 * int(i))
by_string = collections.defaultdict(list)
for pos, dest, extra in refs:
    by_string[dest].append(pos)
for va, s in sorted(strings.items(), key=lambda x: x[1]):
    r = by_string.get(va, [])
    funcs = sorted(set(e.name(x - 3) for x in r))
    print(f"{s:70s} code: {len(r):3d}  tables: {len(pointers.get(va, []))}")
    for f in funcs[:6]:
        print("      ", f)
    for t in pointers.get(va, [])[:3]:
        print("       table at", hex(t))
pickle.dump((dict(by_string), dict(pointers)), open("game/gyro_refs.pkl", "wb"))
