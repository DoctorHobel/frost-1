# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 Jaroslaw Kollar (FROST-1)
# Die Mood-Figuren für Splash und Mood-Screen: Jaros Bilder in art/moods/ (Graustufen-Pixelart, 816 x 1024,
# Hintergrund durchsichtig), auf das Pixelraster der Vorlage verkleinert (1/6: 136 x 170) und auf 16 Stufen gebracht
# (4 Bit je Pixel, 0 = durchsichtig, 1..15 = schwarz .. weiß). Ergebnis: app/faces.h (Vorschauen mit --png DIR).
#   python3 tools/make_faces.py [--png DIR]
import sys
from pathlib import Path
from PIL import Image

FW, FH = 136, 170
SRC = Path("art/moods")
# Figur 0: Splash (Raw), 1..8: die Stile in der Reihenfolge der Engine
FILES = ["1_raw.png", "1_raw.png", "2_atmospheric.png", "3_dsbm.png", "4_symphonic.png", "5_blackgaze.png",
         "6_dissonant.png", "7_war.png", "8_nachtwache.png"]
NAMES = ["Splash", "Raw", "Atmospheric", "DSBM", "Symphonic", "Blackgaze", "Dissonant", "War", "Nachtwache"]

def convert(path):
    im = Image.open(path).convert("RGBA")
    g = im.convert("L").resize((FW, FH), Image.BOX)
    a = im.getchannel("A").resize((FW, FH), Image.BOX)
    gp, ap = g.load(), a.load()
    q = [[0] * FW for _ in range(FH)]
    for y in range(FH):
        for x in range(FW):
            if ap[x, y] < 128:
                continue
            q[y][x] = 1 + min(14, int(gp[x, y] * 15 / 256))
    return q

def main():
    png = sys.argv[sys.argv.index("--png") + 1] if "--png" in sys.argv else None
    out = ["/* SPDX-License-Identifier: MPL-2.0", " * Copyright (C) 2026 Jaroslaw Kollar (FROST-1) */",
           "/* die Mood-Figuren (tools/make_faces.py aus art/moods/, nicht von Hand ändern): 4 Bit je Pixel, 2 je Byte",
           " * (das linke unten), 0 durchsichtig, 1..15 schwarz .. weiß. Figur 0: Splash, 1..8: die Stile */", "#pragma once",
           f"#define FACE_W {FW}", f"#define FACE_H {FH}", f"#define FACE_N {len(FILES)}",
           "static const uint8_t FACES[FACE_N][FACE_H][FACE_W / 2] = {"]
    for n, f in enumerate(FILES):
        q = convert(SRC / f)
        if png:
            prev = Image.new("RGB", (FW, FH), (24, 28, 40))
            pp = prev.load()
            for y in range(FH):
                for x in range(FW):
                    if q[y][x]:
                        v = (q[y][x] - 1) * 255 // 14
                        pp[x, y] = (v, v, v)
            prev.resize((FW * 3, FH * 3), Image.NEAREST).save(Path(png) / f"mood{n}_{NAMES[n]}.png")
        out.append(f"    {{ /* {NAMES[n]} */")
        for y in range(FH):
            out.append("        {" + ",".join(f"0x{q[y][x] | q[y][x + 1] << 4:02X}" for x in range(0, FW, 2)) + "},")
        out.append("    },")
    out.append("};")
    Path("app/faces.h").write_text("\n".join(out) + "\n")

main()
