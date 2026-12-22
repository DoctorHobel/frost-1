#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 DoctorHobel (FROST-1)
# Rechenlast-Wächter: zählt mit Callgrind die Instruktionen der Engine in festen Szenen und vergleicht sie mit
# tests/cost_ref.json (dem freigegebenen Stand). Mehr als 10 % darüber ist ein Befund.
#   Kern 1: en_render ohne die Gitarren (Trommeln, Bass, Atmo, Stimmen, Hall, Effekte), je Sample
#   Kern 2: gtr_job (die Gitarren; auf dem Gerät auf dem zweiten Kern), je Sample
#   Songstart: Struktur und erstes Riff im Audio-Block, je Start
# Die Zahlen gelten für den Host (x86, -O2), nicht für das Gerät: sie zeigen, ob die Last steigt.
#   python3 tests/cost.py            prüfen
#   python3 tests/cost.py --update   den jetzigen Stand als neue Referenz speichern (bewusst, mit dem Commit)
import json, os, shutil, subprocess, sys

REF = "tests/cost_ref.json"
OUT = "app/build/cost"
LIMIT = 1.10
SECS = 10
os.makedirs(OUT, exist_ok=True)
SK, GP = f"{OUT}/sketch", f"{OUT}/gen_probe"

STYLE_NM = ["Raw", "Atmo", "DSBM", "Symph", "Gaze", "Dissonant", "War", "Nachtwache"]
STY = [0, 1, 2, 3, 4, 5, 7]                       # (War ist abgeschaltet)
NOFX = "t=0 set=39:0"                              # Auto-FX aus: jede Szene spielt immer dasselbe
NOVOX = "t=0 set=49:0"                             # Vocals aus (P_VMODE): die Szenen wie in 0.6-beta
SCENES = {f"{STYLE_NM[s]}": (s, [NOFX, NOVOX]) for s in STY}
SCENES.update({                                    # die Stimmen und der Chor laufen auf Kern 1
    "Raw + Whisper": (0, [NOFX, NOVOX, "t=1 fxon=18"]),
    "Raw + Monk choir": (0, [NOFX, NOVOX, "t=1 fxon=19"]),
    "Raw + Choir + Whisper": (0, [NOFX, NOVOX, "t=1 fxon=19", "t=1 fxon=18"]),   # (bis 0.8: Choir + Growl, Growl gestrichen)
    "Atmo + Choir + Whisper": (1, [NOFX, NOVOX, "t=1 fxon=19", "t=1 fxon=18"]),
    "Raw + Vocals": (0, [NOFX, "t=0 set=49:1"]),   # die Vocal-Ebene an (Whisper, Sync, normal; seit 0.9 im Rezept aus)
    "Atmo + Vocals": (1, [NOFX, "t=0 set=49:1"]),
})


def ir(cmd, fn):
    r = subprocess.run(["valgrind", "--tool=callgrind", f"--toggle-collect={fn}", "--callgrind-out-file=/dev/null"] + cmd,
                       capture_output=True, text=True)
    m = [l for l in r.stderr.splitlines() if "Collected" in l]
    if not m: sys.exit(f"cost.py: Callgrind ohne Ergebnis ({' '.join(cmd)})")
    return int(m[-1].split()[-1])


def measure():
    cc = ["gcc", "-O2", "-w", "-DEN_HOST", "-Iapp/dsp", "-Ibase/include"]
    subprocess.run(cc + ["-o", SK, "tools/sketch.c", "app/dsp/frost.c", "-lm"], check=True)
    subprocess.run(cc + ["-o", GP, "tests/gen_probe.c", "-lm"], check=True)
    n = SECS * 44100
    res = {}
    for name, (st, ev) in SCENES.items():
        cmd = [SK, str(st), str(SECS), "/dev/null", "777"] + ev
        tot, g = ir(cmd, "en_render"), ir(cmd, "gtr_job")
        res[name] = {"kern1": round((tot - g) / n, 1), "kern2": round(g / n, 1)}
    for st in STY:
        res[f"Songstart {STYLE_NM[st]}"] = {"start": round(ir([GP, "cost", str(st), "20"], "gp_starts") / 20)}
    return res


def main():
    if not shutil.which("valgrind"):
        if os.environ.get("CI"): sys.exit("cost.py: valgrind fehlt")
        print("OFFEN [Rechenlast] nicht gemessen: valgrind fehlt (apt install valgrind)")
        sys.exit(77)                               # (77: ausgelassen, nicht bestanden)
    res = measure()
    if "--update" in sys.argv or not os.path.exists(REF):
        with open(REF, "w") as f: json.dump(res, f, indent=1, ensure_ascii=False); f.write("\n")
        print(f"cost.py: Referenz geschrieben ({REF})")
    ref = json.load(open(REF))
    bad = 0
    for name, v in res.items():
        r = ref.get(name)
        for k, x in v.items():
            o = (r or {}).get(k)
            if not o:
                print(f"OK   [Rechenlast] {name} {k}: {x:.0f} (neu, ohne Referenz)")
                continue
            ok = x <= o * LIMIT
            bad += not ok
            print(f"{'OK  ' if ok else 'FAIL'} [Rechenlast] {name} {k}: {x:.0f} gegen {o:.0f} ({100 * (x / o - 1):+.1f} %, erlaubt +10 %)")
    print(f"Rechenlast: {bad} Befunde")
    if bad: sys.exit(1)


main()
