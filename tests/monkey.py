#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 DoctorHobel (FROST-1)
# Zufallsbedienung der ganzen App im Simulator: alle Tasten, Regler, Seiten, Speichern, Neustart. Ein Absturz ist ein Befund.
#   python3 tests/monkey.py [LAEUFE] [SEED]
import os, random, subprocess, sys
RUNS, SEED = int(sys.argv[1]) if len(sys.argv) > 1 else 6, int(sys.argv[2]) if len(sys.argv) > 2 else 1
B = "PLAY EDIT SAVE HOME FX ENV ARP LFO SEQ SEL GLO REC OCT- OCT+".split()
E = "K1 K2 K3 K4 SELECT ALGO PRESET".split()
bad = 0
for run in range(RUNS):
    r = random.Random(run + SEED); held = set()
    L = ["jack in", "wait 300", "tap HOME", "wait 400", "tap PLAY"]
    for _ in range(400):
        m = r.random()
        if m < .35: L.append("tap " + r.choice(B))
        elif m < .6: L.append(f"spin {r.choice(E)} {r.choice([-30, -3, -1, 1, 1, 3, 40])}")
        elif m < .8:
            k = r.randrange(27)
            L.append(f"key {k} {'up' if k in held else 'down'}"); held ^= {k}
        elif m < .86:
            b = r.choice(["FX", "HOME", "EDIT", "SAVE", "SEL", "ENV"])
            L += [f"press {b}", f"wait {r.choice([50, 400, 1300, 1700])}", f"spin SELECT {r.choice([-2, 1, 3])}", f"release {b}"]
        elif m < .88: L.append(r.choice(["jack in", "jack out"]))
        elif m < .883: L.append("reboot")
        elif m < .89: L.append(f"flash_fail {r.randrange(2)}")
        L.append(f"wait {r.choice([5, 20, 60, 200, 900, 1600, 4000])}")
    d = f"app/build/monkey/{run}"; os.makedirs(d, exist_ok=True)
    open(f"{d}/s.txt", "w").write("\n".join(L) + "\n")
    p = subprocess.run(["app/build/host/frost_host", f"{d}/s.txt", d], capture_output=True, text=True, timeout=600)
    o = p.stdout + p.stderr
    if p.returncode or "runtime error" in o or "line " in o: bad += 1; print(f"FAIL [monkey] Lauf {run}: {o[-300:]}")
print(f"{'FAIL' if bad else 'OK  '} monkey: {RUNS} Laeufe zu 400 Schritten, {bad} Befunde")
sys.exit(1 if bad else 0)
