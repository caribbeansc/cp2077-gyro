# Reverse engineering scripts

Python helpers used to map the gyro code of the PC build. They need `pefile`, `capstone` and `numpy`, and run on any
OS (no Windows tools).

Put `Cyberpunk2077.exe` and `cyberpunk2077_addresses.json` (both from `bin/x64`) in `re/game/`, then run from `re/`:

| Script | What it does |
|---|---|
| `pe.py` | `Exe` class: sections, `.pdata` functions, address hashes, rip-relative references, calls, strings and disassembly |
| `step1_strings.py` | Finds the gyro strings and caches the hash table in `game/hashes.pkl` (run it first) |
| `step2_string_refs.py` | Code and table references to those strings, by function |
| `step3_cname_getters.py` | Follows CName getters to their globals and readers |
| `step4_cname_uses.py` | Where a CName is used, as an immediate or through a global |
| `step5_jumps_fields.py` | Who jumps into a function chunk, and who reads given object offsets |
| `disasm.py` | Disassembles a function or range, annotating hashes, CNames and rip-relative targets |

`cnames.txt` (optional, one name per line) adds CName labels to `disasm.py`.
