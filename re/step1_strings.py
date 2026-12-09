#!/usr/bin/env python3
# Step 1: gyro strings and who uses them. Also caches the hash table for the other scripts (game/hashes.pkl).
import sys, pickle, os
sys.path.insert(0, os.path.dirname(__file__))
from pe import Exe

e = Exe("game/Cyberpunk2077.exe", "game/cyberpunk2077_addresses.json")
pickle.dump((e.hash_addr, e.addr_hash), open("game/hashes.pkl", "wb"))

words = ["Gyro", "gyro", "IK_Gyro", "Jcms", "GYRO"]
seen = set()
for w in words:
    for va in e.strings(w):
        # walk back to the start of the full string (ASCII, NUL terminated)
        start = va
        while True:
            b = e.read(start - 1, 1)
            if not (32 <= b[0] < 127):
                break
            start -= 1
        if start in seen:
            continue
        seen.add(start)
        s = bytes(e.read(start, 120)).split(b"\0")[0].decode(errors="replace")
        print(f"{start:#x} {s!r}")
print("total strings", len(seen))
pickle.dump(sorted(seen), open("game/gyro_strings.pkl", "wb"))
