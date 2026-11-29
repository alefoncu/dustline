#!/usr/bin/env python3
"""Empaqueta grabaciones reales de golpes (Kenney "Impact Sounds", CC0) en Content/Data/impacts.bin para el sonido de choques.

uso: python3 tools/make_impacts.py <carpeta con los .ogg de Kenney> [salida]
Necesita ffmpeg. Formato DLS1: "DLS1", u32 n; por grabación: u8 categoría, 3 bytes de relleno, u32 muestras, int16 mono 48 kHz.
Categorías (las mismas que DustlineSoundGen): 0 golpe sordo, 1 metal, 2 chapa, 3 cristal, 4 madera, 5 restos sueltos, 6 roca.
"""
import os, struct, subprocess, sys

CATS = {
    0: ["impactPunch_heavy", "impactSoft_heavy"],
    1: ["impactMetal_heavy", "impactMetal_medium"],
    2: ["impactPlate_heavy", "impactPlate_medium"],
    3: ["impactGlass_heavy", "impactGlass_medium"],
    4: ["impactWood_heavy", "impactPlank_medium"],
    5: ["impactMetal_light", "impactTin_medium", "impactGlass_light"],
    6: ["impactMining"],
}
SR = 48000

def decode(path):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-ac", "1", "-ar", str(SR), "-f", "s16le", "-"],
                         check=True, capture_output=True).stdout
    s = list(struct.unpack("<%dh" % (len(raw) // 2), raw))
    # recorta el silencio del principio (el golpe empieza en la primera muestra) y del final
    thr = 300
    a = next((i for i, v in enumerate(s) if abs(v) > thr), 0)
    b = len(s) - next((i for i, v in enumerate(reversed(s)) if abs(v) > thr // 3), 0)
    s = s[max(0, a - 24):b]
    # normaliza a -1 dBFS y suaviza los 3 ms finales
    peak = max(1, max(abs(v) for v in s)); g = 0.89 * 32767 / peak
    n = len(s); f = min(n, int(0.003 * SR))
    return [int(max(-32767, min(32767, v * g * (min(1.0, (n - i) / f) if i >= n - f else 1.0)))) for i, v in enumerate(s)]

def main():
    src = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(__file__), "..", "Content", "Data", "impacts.bin")
    items = []
    for cat, prefixes in CATS.items():
        for p in prefixes:
            for f in sorted(os.listdir(src)):
                if f.startswith(p + "_") and f.endswith(".ogg"):
                    items.append((cat, decode(os.path.join(src, f))))
    with open(out, "wb") as fo:
        fo.write(b"DLS1"); fo.write(struct.pack("<I", len(items)))
        for cat, s in items:
            fo.write(struct.pack("<B3xI", cat, len(s))); fo.write(struct.pack("<%dh" % len(s), *s))
    print("impacts.bin:", len(items), "grabaciones,", os.path.getsize(out) // 1024, "KB ->", os.path.abspath(out))

if __name__ == "__main__":
    main()
