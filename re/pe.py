#!/usr/bin/env python3
"""Reverse engineering helpers for Cyberpunk2077.exe (x64).

As a module:  from pe import Exe;  e = Exe(exe_path, addresses_json_path)
"""
import bisect, json, mmap, re, struct, sys
import numpy as np
import pefile
import capstone


class Exe:
    def __init__(self, path, json_path=None):
        self.path = path
        f = open(path, "rb")
        self.mm = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
        self.pe = pefile.PE(data=self.mm, fast_load=True)
        self.pe.parse_data_directories(directories=[
            pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_IMPORT"],
            pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXCEPTION"]])
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.sections = []
        for s in self.pe.sections:
            name = s.Name.rstrip(b"\0").decode(errors="replace")
            self.sections.append((name, self.base + s.VirtualAddress, s.Misc_VirtualSize, s.PointerToRawData,
                                  s.SizeOfRawData))
        self.text = next(s for s in self.sections if s[0] == ".text")
        self.cs = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
        self.cs.detail = False
        # Functions from .pdata (RUNTIME_FUNCTION)
        self.func_start, self.func_end = [], []
        for e in getattr(self.pe, "DIRECTORY_ENTRY_EXCEPTION", []):
            self.func_start.append(self.base + e.struct.BeginAddress)
            self.func_end.append(self.base + e.struct.EndAddress)
        order = np.argsort(self.func_start)
        self.func_start = [self.func_start[i] for i in order]
        self.func_end = [self.func_end[i] for i in order]
        self.addr_hash, self.hash_addr = {}, {}
        if json_path:
            self.load_json(json_path)

    def load_json(self, path):
        d = json.load(open(path))
        for e in d["Addresses"]:
            seg, off = e["offset"].split(":")
            if seg != "0001":
                continue
            va = self.text[1] + int(off, 16)
            h = int(e["hash"])
            self.hash_addr[h] = va
            self.addr_hash[va] = (h, e.get("symbol"))

    # --- conversion
    def va2off(self, va):
        for n, v, vs, p, ps in self.sections:
            if v <= va < v + max(vs, ps):
                return p + (va - v)
        raise ValueError(hex(va))

    def off2va(self, off):
        for n, v, vs, p, ps in self.sections:
            if p <= off < p + ps:
                return v + (off - p)
        return None

    def read(self, va, n):
        o = self.va2off(va)
        return self.mm[o:o + n]

    def u64(self, va): return struct.unpack("<Q", self.read(va, 8))[0]
    def u32(self, va): return struct.unpack("<I", self.read(va, 4))[0]

    # --- functions
    def function(self, va):
        i = bisect.bisect_right(self.func_start, va) - 1
        if i >= 0 and self.func_start[i] <= va < self.func_end[i]:
            return self.func_start[i], self.func_end[i]
        return None

    def name(self, va):
        f = self.function(va)
        if not f:
            return hex(va)
        h = self.addr_hash.get(f[0])
        s = f"{f[0]:#x}"
        if h:
            s += f" [hash {h[0]}{' ' + h[1] if h[1] else ''}]"
        if va != f[0]:
            s += f"+{va - f[0]:#x}"
        return s

    # --- imports
    def iat(self, dll=None, fn=None):
        res = []
        for imp in self.pe.DIRECTORY_ENTRY_IMPORT:
            d = imp.dll.decode().lower()
            if dll and dll.lower() not in d:
                continue
            for s in imp.imports:
                n = s.name.decode() if s.name else f"#{s.ordinal}"
                if fn and fn.lower() not in n.lower():
                    continue
                res.append((d, n, s.address))
        return res

    # --- rip-relative references (any instruction with a relative disp32)
    def _text_np(self):
        if not hasattr(self, "_tnp"):
            n, v, vs, p, ps = self.text
            self._tnp = np.frombuffer(self.mm, dtype=np.uint8, count=ps, offset=p)
        return self._tnp

    def refs_to(self, targets, instr_end=(4,)):
        """Positions (va of the disp32) whose rel32 points to one of the targets, assuming the instruction ends right
        after the disp32 (plus the extra immediate bytes given in instr_end)."""
        n, v, vs, p, ps = self.text
        t = self._text_np()
        targets = np.array(sorted(set(targets)), dtype=np.int64)
        res = []
        for k in range(4):
            m = (ps - k) // 4
            rel = np.frombuffer(t[k:k + 4 * m].tobytes(), dtype="<i4").astype(np.int64)
            pos = v + k + 4 * np.arange(m, dtype=np.int64)
            for extra in instr_end:
                dest = pos + extra + rel
                idx = np.nonzero(np.isin(dest, targets))[0]
                for i in idx:
                    res.append((int(pos[i]), int(dest[i]), extra))
        return sorted(res)

    def calls_to(self, target):
        """call/jmp rel32 (E8/E9) to target."""
        n, v, vs, p, ps = self.text
        t = self._text_np()
        res = []
        for k in range(4):
            m = (ps - 1 - k) // 4
            rel = np.frombuffer(t[1 + k:1 + k + 4 * m].tobytes(), dtype="<i4").astype(np.int64)
            pos = v + k + 4 * np.arange(m, dtype=np.int64)  # va of the E8 opcode
            dest = pos + 5 + rel
            idx = np.nonzero(dest == target)[0]
            for i in idx:
                if t[k + 4 * i] == 0xE8 or t[k + 4 * i] == 0xE9:
                    res.append(int(pos[i]))
        return sorted(res)

    def strings(self, pattern, utf16=False):
        """VAs of the strings that contain the pattern (bytes or str)."""
        if isinstance(pattern, str):
            pattern = pattern.encode("utf-16-le" if utf16 else "ascii")
        res = []
        for m in re.finditer(re.escape(pattern), self.mm):
            va = self.off2va(m.start())
            if va:
                res.append(va)
        return res

    def dis(self, va, n=40, until_ret=False):
        code = self.read(va, n * 15)
        out = []
        for i, ins in enumerate(self.cs.disasm(code, va)):
            if i >= n:
                break
            out.append(f"{ins.address:#x}: {ins.mnemonic} {ins.op_str}")
            if until_ret and ins.mnemonic in ("ret", "int3"):
                break
        return "\n".join(out)

    def dis_function(self, va, max_ins=4000):
        f = self.function(va)
        start, end = f if f else (va, va + 0x400)
        code = self.read(start, end - start)
        return "\n".join(f"{i.address:#x}: {i.mnemonic} {i.op_str}" for i in self.cs.disasm(code, start))[: max_ins * 80]


if __name__ == "__main__":
    e = Exe(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None)
    print("base", hex(e.base), "functions", len(e.func_start), "hashes", len(e.hash_addr))
    for s in e.sections:
        print(s[0], hex(s[1]), hex(s[2]))
