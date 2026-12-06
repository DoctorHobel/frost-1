# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 Jaroslaw Kollar (FROST-1)
# Die Corpse-Paint-Gesichter für Splash und Mood-Screen: eigene Entwürfe, gezeichnet mit PIL in vierfacher Größe,
# verkleinert und auf 4 Graustufen gebracht (2 Bit je Pixel). Ergebnis: app/faces.h (und Vorschauen mit --png DIR).
#   python3 tools/make_faces.py [--png DIR]
import sys, math
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

FW, FH, S = 112, 144, 4                     # Größe auf dem Bildschirm, Zeichenmaßstab
W, H = FW * S, FH * S
NAMES = ["Splash", "Raw", "Atmospheric", "DSBM", "Symphonic", "Blackgaze", "Dissonant", "War", "Nachtwache"]

def P(x, y):                                # Koordinaten im 112 x 144-Raster
    return (x * S, y * S)

def poly(d, pts, fill):
    d.polygon([P(x, y) for x, y in pts], fill=fill)

def mirror(pts):
    return [(FW - x, y) for x, y in pts]

def sym(d, pts, fill):
    poly(d, pts, fill); poly(d, mirror(pts), fill)

def ell(d, x0, y0, x1, y1, fill):
    d.ellipse([P(x0, y0), P(x1, y1)], fill=fill)

def base(d, hair=True, hood=False, jaw=1.0):
    """Haar (lang, schwarz), Gesicht (weiß), Schatten an den Wangen"""
    if hood:
        poly(d, [(8, 144), (14, 60), (30, 18), (56, 6), (82, 18), (98, 60), (104, 144)], 40)
    elif hair:                                                  # wildes Haar: viele Strähnen, ausgefranst
        import random
        rnd = random.Random(13)
        poly(d, [(14, 144), (16, 70), (24, 32), (40, 16), (56, 12), (72, 16), (88, 32), (96, 70), (98, 144)], 0)
        for i in range(70):
            side = -1 if i % 2 else 1
            t = rnd.random()
            x0 = 56 + side * (8 + 26 * t); y0 = 14 + 30 * t
            x1 = 56 + side * (34 + 22 * rnd.random()); y1 = 90 + 54 * rnd.random()
            xm = (x0 + x1) / 2 + side * rnd.uniform(2, 12); ym = (y0 + y1) / 2
            d.line([P(x0, y0), P(xm, ym), P(x1, y1)], fill=0, width=int(S * rnd.uniform(1.5, 3.5)))
    ell(d, 26, 20, 86, 128 * jaw if jaw < 1 else 128, 255)
    poly(d, [(28, 80), (34, 112), (46, 128), (56, 132), (66, 128), (78, 112), (84, 80)], 255)
    # Wangenschatten (grau), der Nasenrücken
    poly(d, [(28, 84), (36, 96), (34, 112), (30, 100)], 150)
    poly(d, [(84, 84), (76, 96), (78, 112), (82, 100)], 150)
    poly(d, [(54, 62), (58, 62), (60, 84), (52, 84)], 205)
    ell(d, 49, 82, 55, 87, 60); ell(d, 57, 82, 63, 87, 60)  # Nasenlöcher

def eyes(d, wide=1.0, glow=False, closed=False):
    if closed:
        for sx in (1, -1):
            cx = 56 - 15 * sx
            d.line([P(cx - 7, 58), P(cx + 7, 58)], fill=255, width=2 * S)
        return
    for cx in (41, 71):
        ell(d, cx - 4 * wide, 54 - 2.5 * wide, cx + 4 * wide, 54 + 2.5 * wide, 255 if not glow else 255)
        ell(d, cx - 1.5, 52.5, cx + 1.5, 55.5, 0 if not glow else 200)

def brows(d, angry=1.0):                    # zusammengezogene Brauen, Falten über der Nase
    sym(d, [(30, 44 - 4 * angry), (50, 48 + 2 * angry), (50, 51 + 2 * angry), (30, 47 - 4 * angry)], 0)
    d.line([P(53, 42), P(55, 50)], fill=110, width=S); d.line([P(59, 42), P(57, 50)], fill=110, width=S)

def scream(d, open_=1.0, teeth=True):
    h = 14 * open_
    ell(d, 44, 100, 68, 100 + h, 0)
    if teeth:
        for i in range(4):
            x = 47 + i * 5
            poly(d, [(x, 100.5), (x + 4, 100.5), (x + 2, 104)], 220)
            poly(d, [(x, 100 + h - 0.5), (x + 4, 100 + h - 0.5), (x + 2, 100 + h - 4)], 200)

def frown(d):
    d.arc([P(44, 104), P(68, 118)], 200, 340, fill=0, width=3 * S)

# ------------------------------------------------------------------ die Gesichter
def face_splash(d):                         # der Klassiker: schwarze Augenhöhlen mit Stacheln, offener Schrei
    base(d)
    sym(d, [(30, 44), (48, 40), (50, 52), (46, 66), (40, 80), (38, 64), (32, 70), (33, 58)], 0)
    sym(d, [(40, 38), (44, 18), (48, 38)], 0)                  # Stachel zur Stirn
    sym(d, [(34, 42), (30, 26), (38, 40)], 0)
    poly(d, [(54, 26), (58, 26), (57, 40), (55, 40)], 0)       # Strich auf der Stirn
    eyes(d)
    brows(d, 1.2)
    scream(d, 1.3)
    sym(d, [(44, 108), (42, 126), (47, 112)], 0)               # Mundwinkel nach unten gezogen

def face_raw(d):                            # grob, schmutzig: verschmierte Höhlen, schwarze Lippen
    base(d)
    sym(d, [(28, 46), (50, 42), (52, 58), (44, 70), (36, 74), (30, 62)], 0)
    sym(d, [(36, 72), (40, 90), (42, 72)], 0)                  # Laufspur
    sym(d, [(44, 40), (48, 24), (51, 40)], 0)
    eyes(d, 0.9)
    brows(d, 1.0)
    poly(d, [(42, 104), (70, 104), (66, 114), (46, 114)], 0)   # schwarzer Mund, zusammengebissen
    for i in range(5):
        d.line([P(45 + i * 5, 106), P(45 + i * 5, 112)], fill=180, width=S)

def face_atmo(d):                           # Äste: Linien wie kahle Zweige über Stirn und Wangen
    base(d)
    for sx in (1, -1):
        def X(x): return 56 + (x - 56) * sx
        d.line([P(X(41), 54), P(X(34), 30), P(X(30), 22)], fill=0, width=3 * S)
        d.line([P(X(34), 30), P(X(42), 20)], fill=0, width=2 * S)
        d.line([P(X(38), 40), P(X(46), 32)], fill=0, width=2 * S)
        d.line([P(X(41), 58), P(X(36), 90), P(X(32), 104)], fill=0, width=3 * S)
        d.line([P(X(36), 80), P(X(28), 86)], fill=0, width=2 * S)
        ell(d, X(41) - 9 if sx > 0 else X(41) - 9, 47, X(41) + 9, 61, 0)
    eyes(d, 0.8)
    frown(d)

def face_dsbm(d):                           # Trauer: Tränen aus Schwarz, Blick nach unten, kein Schrei
    base(d, jaw=1.0)
    for cx in (41, 71):
        ell(d, cx - 10, 48, cx + 10, 62, 0)
        for k, (dx, ln) in enumerate([(-6, 40), (-1, 58), (4, 46), (8, 30)]):
            d.line([P(cx + dx, 58), P(cx + dx + 1, 58 + ln)], fill=0, width=(2 if k % 2 else 3) * S)
            ell(d, cx + dx - 1.6, 58 + ln - 1, cx + dx + 2.6, 58 + ln + 3, 0)
    for cx in (41, 71):                                       # Blick nach unten
        ell(d, cx - 3.5, 56, cx + 3.5, 59.5, 230)
    frown(d)

def face_symph(d):                          # streng, ornamental: Fledermausflügel über der Stirn, Spitzen
    base(d)
    sym(d, [(56, 46), (50, 30), (40, 34), (34, 24), (28, 34), (22, 30), (30, 48), (44, 50)], 0)
    sym(d, [(30, 50), (48, 48), (50, 60), (40, 66), (32, 60)], 0)
    sym(d, [(38, 64), (36, 86), (42, 66)], 0)
    poly(d, [(56, 16), (59, 40), (56, 48), (53, 40)], 0)
    eyes(d, 1.1)
    brows(d, 0.8)
    scream(d, 0.9)

def face_gaze(d):                           # fast ohne Bemalung: geschlossene Augen, ein Riss, Licht
    base(d, hair=True)
    for cx in (41, 71):
        ell(d, cx - 9, 50, cx + 9, 62, 120)
    eyes(d, closed=True)
    d.line([P(70, 20), P(74, 40), P(68, 52)], fill=60, width=S)   # ein feiner Riss
    d.line([P(74, 40), P(82, 46)], fill=60, width=S)
    d.arc([P(48, 106), P(64, 114)], 20, 160, fill=90, width=2 * S)

def face_disso(d):                          # zersplittert: kantige Scherben, asymmetrisch
    base(d)
    poly(d, [(28, 40), (52, 44), (46, 62), (38, 58), (30, 76), (26, 52)], 0)
    poly(d, [(62, 44), (86, 34), (84, 54), (74, 70), (70, 58)], 0)
    poly(d, [(56, 14), (64, 30), (52, 38), (60, 22)], 0)
    poly(d, [(64, 70), (80, 92), (70, 86)], 0)
    poly(d, [(34, 88), (40, 110), (30, 98)], 0)
    eyes(d, 1.2)
    brows(d, 1.4)
    poly(d, [(44, 100), (70, 96), (66, 116), (48, 112)], 0)  # schiefer Schrei
    poly(d, [(48, 100), (66, 97), (62, 101), (50, 103)], 210)

def face_war(d):                            # Schädel: Augenhöhlen, Nasenloch, gemalte Zähne, Nägel
    base(d)
    for cx in (41, 71):
        ell(d, cx - 11, 45, cx + 11, 66, 0)
    poly(d, [(56, 70), (62, 84), (50, 84)], 0)
    eyes(d, 0.7)
    ell(d, 38, 98, 74, 122, 0)
    for i in range(7):                                        # gemalte Zähne
        x = 39 + i * 5
        d.rectangle([P(x, 101), P(x + 3.6, 110)], fill=230)
        d.rectangle([P(x, 112), P(x + 3.6, 120)], fill=200)
    for i in range(7):                                        # Nägel auf der Stirn
        x = 30 + i * 8.5
        poly(d, [(x, 32), (x + 3, 32), (x + 1.5, 8 + (i % 2) * 6)], 0)

def face_night(d):                          # unter der Kapuze: nur die Bemalung, die Augen leuchten
    base(d, hair=False, hood=True)
    ell(d, 28, 24, 84, 50, 60)                                # Schatten der Kapuze
    sym(d, [(30, 48), (50, 46), (52, 60), (44, 68), (34, 64)], 0)
    sym(d, [(34, 70), (36, 92), (38, 70)], 0)
    for cx in (41, 71):
        ell(d, cx - 3, 54, cx + 3, 58, 255)
    d.line([P(48, 108), P(64, 108)], fill=0, width=3 * S)
    sym(d, [(46, 108), (44, 124), (48, 110)], 0)

FACES = [face_splash, face_raw, face_atmo, face_dsbm, face_symph, face_gaze, face_disso, face_war, face_night]

def render(f):
    im = Image.new("L", (W, H), 30)                           # 30: der Hintergrund (später durchsichtig)
    d = ImageDraw.Draw(im)
    f(d)
    im = im.filter(ImageFilter.GaussianBlur(S * 0.4)).resize((FW, FH), Image.LANCZOS)
    return im

def quant(v):                               # 0 durchsichtig, 1 schwarz, 2 grau, 3 weiß
    if 22 <= v <= 38: return 0
    if v < 70: return 1
    if v < 175: return 2
    return 3

def main():
    png = sys.argv[sys.argv.index("--png") + 1] if "--png" in sys.argv else None
    out = ["/* SPDX-License-Identifier: MPL-2.0", " * Copyright (C) 2026 Jaroslaw Kollar (FROST-1) */",
           "/* die Corpse-Paint-Gesichter (tools/make_faces.py, nicht von Hand ändern): 2 Bit je Pixel, 4 je Byte,",
           " * 0 durchsichtig, 1 schwarz, 2 grau, 3 weiß. Gesicht 0: Splash, 1..8: die Stile */", "#pragma once",
           f"#define FACE_W {FW}", f"#define FACE_H {FH}", f"#define FACE_N {len(FACES)}",
           f"static const uint8_t FACES[FACE_N][FACE_H][FACE_W / 4] = {{"]
    for n, f in enumerate(FACES):
        im = render(f)
        px = im.load()
        q = [[quant(px[x, y]) for x in range(FW)] for y in range(FH)]
        if png:
            prev = Image.new("L", (FW, FH))
            pp = prev.load()
            for y in range(FH):
                for x in range(FW):
                    pp[x, y] = (20, 0, 140, 245)[q[y][x]]
            prev.resize((FW * 3, FH * 3), Image.NEAREST).save(Path(png) / f"face{n}_{NAMES[n]}.png")
        out.append(f"    {{ /* {NAMES[n]} */")
        for y in range(FH):
            row = []
            for x in range(0, FW, 4):
                b = q[y][x] | q[y][x + 1] << 2 | q[y][x + 2] << 4 | q[y][x + 3] << 6
                row.append(f"0x{b:02X}")
            out.append("        {" + ",".join(row) + "},")
        out.append("    },")
    out.append("};")
    Path("app/faces.h").write_text("\n".join(out) + "\n")

main()
