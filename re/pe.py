#!/usr/bin/env python3
"""Utilidades de ingeniería inversa para Cyberpunk2077.exe (x64).

Uso como módulo:  from pe import Exe;  e = Exe(ruta_exe, ruta_json_direcciones)
"""
import bisect, json, mmap, os, re, struct, sys
import numpy as np
import pefile
import capstone

class Exe:
    def __init__(self, ruta, ruta_json=None):
        self.ruta = ruta
        f = open(ruta, "rb")
        self.mm = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
        self.pe = pefile.PE(data=self.mm, fast_load=True)
        self.pe.parse_data_directories(directories=[
            pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_IMPORT"],
            pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXCEPTION"]])
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.secs = []
        for s in self.pe.sections:
            nombre = s.Name.rstrip(b"\0").decode(errors="replace")
            self.secs.append((nombre, self.base + s.VirtualAddress, s.Misc_VirtualSize, s.PointerToRawData, s.SizeOfRawData))
        self.text = next(s for s in self.secs if s[0] == ".text")
        self.cs = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
        self.cs.detail = False
        # Funciones desde .pdata (RUNTIME_FUNCTION)
        self.func_ini, self.func_fin = [], []
        for e in getattr(self.pe, "DIRECTORY_ENTRY_EXCEPTION", []):
            self.func_ini.append(self.base + e.struct.BeginAddress)
            self.func_fin.append(self.base + e.struct.EndAddress)
        orden = np.argsort(self.func_ini)
        self.func_ini = [self.func_ini[i] for i in orden]
        self.func_fin = [self.func_fin[i] for i in orden]
        self.dir_hash, self.hash_dir = {}, {}
        if ruta_json:
            self.cargar_json(ruta_json)

    def cargar_json(self, ruta):
        d = json.load(open(ruta))
        for e in d["Addresses"]:
            seg, off = e["offset"].split(":")
            if seg != "0001":
                continue
            va = self.text[1] + int(off, 16)
            h = int(e["hash"])
            self.hash_dir[h] = va
            self.dir_hash[va] = (h, e.get("symbol"))

    # --- conversión
    def va2off(self, va):
        for n, v, vs, p, ps in self.secs:
            if v <= va < v + max(vs, ps):
                return p + (va - v)
        raise ValueError(hex(va))

    def off2va(self, off):
        for n, v, vs, p, ps in self.secs:
            if p <= off < p + ps:
                return v + (off - p)
        return None

    def lee(self, va, n):
        o = self.va2off(va)
        return self.mm[o:o + n]

    def u64(self, va): return struct.unpack("<Q", self.lee(va, 8))[0]
    def u32(self, va): return struct.unpack("<I", self.lee(va, 4))[0]

    # --- funciones
    def funcion(self, va):
        i = bisect.bisect_right(self.func_ini, va) - 1
        if i >= 0 and self.func_ini[i] <= va < self.func_fin[i]:
            return self.func_ini[i], self.func_fin[i]
        return None

    def nombre(self, va):
        f = self.funcion(va)
        if not f:
            return hex(va)
        h = self.dir_hash.get(f[0])
        s = f"{f[0]:#x}"
        if h:
            s += f" [hash {h[0]}{' ' + h[1] if h[1] else ''}]"
        if va != f[0]:
            s += f"+{va - f[0]:#x}"
        return s

    # --- importaciones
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

    # --- búsqueda de referencias rip-relativas (cualquier instrucción con disp32 relativo)
    def _text_np(self):
        if not hasattr(self, "_tnp"):
            n, v, vs, p, ps = self.text
            self._tnp = np.frombuffer(self.mm, dtype=np.uint8, count=ps, offset=p)
        return self._tnp

    def refs_a(self, destinos, fin_instr=(4,)):
        """Posiciones (va del disp32) cuyo rel32 apunta a algún destino, suponiendo que la instrucción
        acaba justo después del disp32 (+extra bytes de inmediato en fin_instr)."""
        n, v, vs, p, ps = self.text
        t = self._text_np()
        destinos = np.array(sorted(set(destinos)), dtype=np.int64)
        res = []
        for k in range(4):
            m = (ps - k) // 4
            rel = np.frombuffer(t[k:k + 4 * m].tobytes(), dtype="<i4").astype(np.int64)
            pos = v + k + 4 * np.arange(m, dtype=np.int64)
            for extra in fin_instr:
                obj = pos + extra + rel
                idx = np.nonzero(np.isin(obj, destinos))[0]
                for i in idx:
                    res.append((int(pos[i]), int(obj[i]), extra))
        # alineaciones no múltiplos de 4 ya cubiertas por k
        return sorted(res)

    def llamadas_a(self, va_dest):
        """call rel32 (E8) hacia va_dest."""
        n, v, vs, p, ps = self.text
        t = self._text_np()
        res = []
        for k in range(4):
            m = (ps - 1 - k) // 4
            rel = np.frombuffer(t[1 + k:1 + k + 4 * m].tobytes(), dtype="<i4").astype(np.int64)
            pos = v + k + 4 * np.arange(m, dtype=np.int64)  # va del opcode E8
            obj = pos + 5 + rel
            idx = np.nonzero(obj == va_dest)[0]
            for i in idx:
                if t[k + 4 * i] == 0xE8 or t[k + 4 * i] == 0xE9:
                    res.append(int(pos[i]))
        return sorted(res)

    def cadenas(self, patron, utf16=False):
        """VA de las cadenas que contienen el patrón (bytes o str)."""
        if isinstance(patron, str):
            patron = patron.encode("utf-16-le" if utf16 else "ascii")
        res = []
        for m in re.finditer(re.escape(patron), self.mm):
            va = self.off2va(m.start())
            if va:
                res.append(va)
        return res

    def dis(self, va, n=40, hasta_ret=False):
        cod = self.lee(va, n * 15)
        out = []
        for i, ins in enumerate(self.cs.disasm(cod, va)):
            if i >= n:
                break
            out.append(f"{ins.address:#x}: {ins.mnemonic} {ins.op_str}")
            if hasta_ret and ins.mnemonic in ("ret", "int3"):
                break
        return "\n".join(out)

    def dis_funcion(self, va, max_ins=4000):
        f = self.funcion(va)
        ini, fin = f if f else (va, va + 0x400)
        cod = self.lee(ini, fin - ini)
        return "\n".join(f"{i.address:#x}: {i.mnemonic} {i.op_str}" for i in self.cs.disasm(cod, ini))[: max_ins * 80]

if __name__ == "__main__":
    e = Exe(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None)
    print("base", hex(e.base), "funciones", len(e.func_ini), "hashes", len(e.hash_dir))
    for s in e.secs:
        print(s[0], hex(s[1]), hex(s[2]))
