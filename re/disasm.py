#!/usr/bin/env python3
# Disassembles a range or a function, marking hashes from the address list and known CNames.
#   python3 disasm.py 0xSTART [0xEND]      (without END: the .pdata function that contains START)
import sys, pickle, os, re
sys.path.insert(0, os.path.dirname(__file__))
from pe import Exe


def fnv1a64(s):
    h = 0xCBF29CE484222325
    for b in s.encode():
        h ^= b
        h = (h * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


NAMES = {}
names_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "cnames.txt")
if os.path.exists(names_path):
    for l in open(names_path):
        l = l.strip()
        if l:
            NAMES[fnv1a64(l)] = l

e = Exe("game/Cyberpunk2077.exe")
e.hash_addr, e.addr_hash = pickle.load(open("game/hashes.pkl", "rb"))
start = int(sys.argv[1], 16)
if len(sys.argv) > 2:
    end = int(sys.argv[2], 16)
else:
    f = e.function(start)
    start, end = f if f else (start, start + 0x200)
print(f"; {e.name(start)}  to {end:#x}")
code = e.read(start, end - start)
for ins in e.cs.disasm(bytes(code), start):
    extra = ""
    if ins.address in e.addr_hash:
        extra += f"   <== hash {e.addr_hash[ins.address][0]}"
    for m in re.findall(r"0x[0-9a-f]{12,16}", ins.op_str):
        v = int(m, 16)
        if v in NAMES:
            extra += f"   ; n\"{NAMES[v]}\""
    if ins.mnemonic == "call" and ins.op_str.startswith("0x"):
        d = int(ins.op_str, 16)
        if d in e.addr_hash:
            extra += f"   ; hash {e.addr_hash[d][0]}"
    m = re.search(r"\[rip ([+-]) (0x[0-9a-f]+)\]", ins.op_str)
    if m:
        dest = ins.address + ins.size + (int(m.group(2), 16) * (1 if m.group(1) == "+" else -1))
        extra += f"   ; [{dest:#x}]"
    print(f"{ins.address:x}: {ins.mnemonic} {ins.op_str}{extra}")
