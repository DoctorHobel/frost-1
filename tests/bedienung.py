#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 DoctorHobel (FROST-1)
# Bedienung, Album und Songwechsel im Simulator: je Fehler aus dem Audit vor 1.0 (22.12.2026, K1 bis K20) eine Bedienfolge,
# die ihn auslöste. Speichertests laden das Flash-Abbild in einem neuen Prozess: "reboot" behält Teile des Arbeitsspeichers.
#   python3 tests/bedienung.py [NAME ...]     nach: python3 base/tools/build.py app --host
import os, subprocess, sys

HOST = os.path.abspath("app/build/host/frost_host")
OUT = os.path.abspath("app/build/bedienung")
START = ["jack in", "wait 5600"]                       # nach dem Splash
S666 = 666                                             # der erste Song: "In the Silence of Torment"
only = sys.argv[1:]
bad = n = 0


def run(name, lines):
    d = f"{OUT}/{name}"; os.makedirs(d, exist_ok=True)
    open(f"{d}/s.txt", "w").write("\n".join(lines) + "\n")
    r = subprocess.run([HOST, f"{d}/s.txt", d], capture_output=True, text=True, cwd=d)
    return r.stdout + r.stderr


def test(name, what, *steps):
    """steps: Listen von Zeilen; jede Liste läuft in einem eigenen Prozess mit dem Flash der vorigen"""
    global bad, n
    if only and name not in only: return
    n += 1
    d = f"{OUT}/{name}"; os.makedirs(d, exist_ok=True)
    log = ""
    for i, lines in enumerate(steps):
        pre = [f"flash_load {d}/flash.bin"] if i else []
        if i: pre += ["reboot"]
        log += run(name, pre + START + lines + [f"flash_dump {d}/flash.bin"])
    ok = "FAIL" not in log and "no " not in log.split("\n")[0]
    for l in log.split("\n"):
        if l.startswith("line ") or "unknown" in l: ok = False
    bad += not ok
    print(f"{'OK  ' if ok else 'FAIL'} [{name}] {what}")
    if not ok: print("     " + "\n     ".join(l for l in log.split("\n") if "FAIL" in l or l.startswith("line ") or "unknown" in l)[:600])


ARR = ["tap ARP", "turn K1 2", "tap HOME"]            # Arrangeur an, zurück zum Song
SKIP = ["tapkey 11", "wait 1700", "tapkey 12", "wait 3400"]   # E4 Outro, F4 Weiter: der nächste Song kommt von selbst
NEW = ["press EDIT", "wait 1200", "release EDIT", "wait 300"]
ALB, SONG = ["tap HOME", "expect view 1"], ["tap HOME", "tap HOME", "expect view 0"]

# ---------------------------------------------------------------- Album und Favoriten
test("K1", "SAVE nach einem Schreibfehler sichert den Song von vorher, nicht den nächsten",
     ARR + ["tap PLAY", "wait 2000", "expect seed 666", "tapkey 11", "wait 1700"] + ALB +
     ["tapkey 12", "flash_fail 1", "tap SAVE", "wait 150", "expect seed 666", "wait 3000", "expect song_other 1", "flash_fail 0", "tap SAVE", "wait 300",
      "expect dirty 0", "shot retry.png"],
     ALB + ["turn K2 -1", "expect slot 0", "tap EDIT", "wait 300", "expect seed 666"])
test("K2", "HOME + SELECT ändert nur das Tempo, die Seite bleibt",
     ["press HOME", "wait 100", "turn SELECT 2 200", "wait 100", "release HOME", "wait 300", "expect view 0", "expect tempo 192",
      "tap ENV", "press HOME", "wait 50", "turn SELECT -1 200", "release HOME", "wait 100", "expect view 3", "expect tempo 191",
      "tap HOME", "expect view 0", "tap HOME", "expect view 1", "tap HOME", "expect view 2", "tap HOME", "expect view 0"])
test("K3_frei", "Album: der erste freie Platz ist vorgewählt",
     ALB + ["expect slot 0", "tap SAVE", "wait 200", "expect favs 1", "expect slot 0"] + NEW + ["expect slot 1", "tap SAVE", "wait 200", "expect favs 3"],
     ["expect slot 2"])
test("K3_belegt", "Ein belegter Platz: erst das zweite SAVE ersetzt, und zwar mit dem Song vom ersten",
     ALB + ["tap SAVE", "wait 200", "expect favs 1"] + NEW + ["turn K2 -1", "expect slot 0", "tap SAVE", "wait 200", "expect store_writes 2", "shot frage.png",
      "tap SAVE", "wait 200", "expect store_writes 4", "expect slot 0"],
     ALB + ["turn K2 -1", "tap EDIT", "wait 300", "expect song_other 1"])
test("K3_nein", "REPLACE? verfällt nach 4 Sekunden und beim Drehen",
     ALB + ["tap SAVE", "wait 200"] + NEW + ["turn K2 -1", "tap SAVE", "wait 4300", "tap SAVE", "wait 200", "expect store_writes 2",
      "turn K2 1", "turn K2 -1", "tap SAVE", "wait 200", "expect store_writes 2"],
     ALB + ["turn K2 -1", "tap EDIT", "wait 300", "expect seed 666"])
test("K3_gleich", "Derselbe Song auf seinem Platz: ohne Nachfrage", ALB + ["tap SAVE", "wait 200", "tap SAVE", "wait 200", "expect store_writes 4"])
test("K4_werte", "Ein Favorit bringt Chaos, Lead, Fills, Skala, Moll, Folge und Tonart mit (neuer Prozess)",
     ["tap PLAY", "wait 2000", "expect bars 200", "expect chaos 35", "spin K4 -100", "wait 200", "expect chaos 0"] + ALB +
     ["tap SAVE", "wait 300", "tap EDIT", "wait 300", "expect chaos 35", "expect bars 200", "expect dirty 1"] + SONG +
     ["spin K4 -100", "tap LFO", "tap LFO", "turn K1 3", "turn K3 -1", "turn K4 2", "tap SEQ", "tap SEQ", "spin K3 40", "tap SAVE", "wait 300", "expect dirty 0"],
     ["expect chaos 0", "expect root 7", "expect minor 0"] + ALB + ["turn K2 -1", "tap EDIT", "wait 300", "expect seed 666", "expect bars 200", "expect chaos 35",
      "expect root 4", "expect minor 1", "expect scale 0", "expect dirty 1"])
test("K4_tonart", "Ein Favorit bringt die Tonart der Reise mit (neuer Prozess)",
     ALB + ["turn K1 1"] + ["tap HOME", "tap HOME"] + ARR + ["tap PLAY", "wait 2000"] + SKIP + ["expect keyoff >0"] + ALB + ["tap SAVE", "wait 300", "expect keyoff >0", "shot a.png"],
     ALB + ["turn K2 -1", "tap EDIT", "wait 300", "expect keyoff >0", "shot b.png"])
test("K4_alt", "Ein Favorit von 0.9.2 lädt wie damals: Songform 1, mit den Werten des Stils",
     ["spin K4 -100", "wait 100", "expect old_fav 1"] + ALB + ["turn K2 -1", "tap EDIT", "wait 300", "expect seed 666", "expect form 1", "expect chaos 0", "expect bars 232",
      "expect own7mark 0"])
test("K5", "Album und Titel folgen dem Song, auch bei offenem Album",
     ["tap GLO", "turn K3 -1"] + ARR + ["tap PLAY", "wait 2000", "tapkey 11", "wait 1700"] + ALB + ["wait 8000", "expect song_other 1", "shot a.png", "tap ENV", "tap HOME", "tap HOME", "shot b.png"])
test("K6", "Ein Sprung aus dem Arrangeur wirkt nicht auf den geladenen Favoriten",
     ALB + ["tap SAVE"] + ["tap ARP", "turn K1 2", "tap HOME", "tap HOME"] + NEW + ["tap PLAY", "wait 1450", "turn K2 -1", "tapkey 11", "tap EDIT", "wait 1550", "expect seed 666", "expect ptype 0"])
test("K7", "Laden aus einem anderen Stil: SAVE leuchtet, das Logo gehört zum Titel",
     ALB + ["tap SAVE", "wait 200", "turn PRESET 1", "wait 1900", "tap ENV", "tap SAVE", "wait 200", "expect dirty 0"],
     ["expect style 1", "expect seed 666", "expect logo_ok 1"] + ALB + ["turn K2 -1", "tap EDIT", "wait 300", "expect style 0", "expect dirty 1"] + SONG + ["wait 300", "expect logo_ok 1"])
test("E2", "Song zurück (Album, OCT-) und wieder vor (OCT+)",
     ["tap PLAY", "wait 3000", "expect seed 666"] + NEW + ["wait 3000", "expect song_other 1"] + ALB + ["tap OCT-", "wait 300", "expect seed 666", "shot a.png",
      "tap OCT-", "wait 300", "expect seed 666", "tap OCT+", "wait 300", "expect song_other 1", "tap OCT-", "wait 300", "expect seed 666", "expect loct 0",
      "wait 2500"] + NEW + ["wait 2500", "expect song_other 1", "tap OCT-", "wait 300", "expect seed 666"])
test("E2_stil", "Song zurück holt auch Stil und Werte zurück; ungespielte Songs zählen nicht",
     ["tap PLAY", "wait 3000", "spin K4 -100", "turn PRESET 1", "wait 4000", "expect style 1"] + ALB + ["tap OCT-", "wait 300", "expect style 0", "expect seed 666", "expect chaos 35", "expect bars 200",
      "tap PLAY", "wait 2500", "expect playing 0"] + NEW + NEW + NEW + ["tap OCT-", "wait 300", "expect seed 666"])
# ---------------------------------------------------------------- Songwechsel
test("K9_folge", "ALGORITHM eine Raste vor und zurück: derselbe Song läuft weiter",
     ["tap PLAY", "wait 550", "turn ALGO 1", "turn ALGO -1", "expect pending 0", "wait 3500", "expect prog 0", "expect seed 666"])
test("K9_stil", "PRESETS eine Raste vor und zurück: derselbe Song läuft weiter (Wiedergabe und Stopp)",
     ["turn PRESET 1", "turn PRESET -1", "wait 2000", "expect seed 666", "tap PLAY", "wait 550", "turn PRESET 1", "wait 200", "turn PRESET -1", "expect pending 0", "wait 3500", "expect style 0",
      "expect seed 666", "turn PRESET 1", "wait 1600", "expect pending 2", "turn PRESET -1", "wait 3000", "expect pending 0", "expect style 0", "expect seed 666"])
for w in (1500, 1540, 1580, 1620, 1700, 1900, 2150):    # zurückdrehen, während die Engine gerade wechselt
    test(f"K9_rennen_{w}", f"PRESETS nach {w} ms zurück: Anzeige und Engine bleiben beieinander",
         ["tap PLAY", "wait 2000", "turn PRESET 1", f"wait {w}", "turn PRESET -1", "wait 4500", "expect pending 0", "expect consistent 1"])
test("K10", "Stilwahl im Stopp, dann PLAY oder EDIT: genau ein neuer Song",
     ["turn PRESET 1", "tap PLAY", "wait 200", "expect style 1", "expect mark_seed 1", "wait 4000", "expect seed_marked 1", "tap PLAY", "wait 3500", "expect playing 0", "turn PRESET 1"] + NEW +
     ["expect mark_seed 1", "tap PLAY", "wait 3000", "expect seed_marked 1"])
test("K11", "Ein neuer Song schaltet LOOP aus",
     ["tap PLAY", "wait 6500", "tap EDIT", "expect bann 1", "shot loop.png"] + NEW + ["expect bann 0", "wait 9000", "expect part >0", "tap EDIT", "expect bann 1", "turn PRESET 1", "wait 4500", "expect style 1", "expect bann 0"])
test("K12", "Eine Akkordfolge, die der neue Stil nicht hat, wird nicht mitgenommen (und im Speicher zu Auto)",
     ["tap PLAY", "wait 550", "turn ALGO -1", "turn PRESET 1", "wait 4000", "expect pending 0", "expect style 1", "expect prog 0", "expect bad_prog 1", "tap SAVE", "wait 300"],
     ["expect style 1", "expect prog 0"])
# ---------------------------------------------------------------- Mitspielen und Anzeige
test("K13", "Ein gehaltener Effekt endet beim Loslassen, auch wenn FX davor zuerst losgelassen wurde",
     ["tap PLAY", "wait 500", "press FX", "tapkey 0", "release FX", "expect fx 1", "press FX", "key 0 down", "wait 120", "release FX", "wait 100", "key 0 up", "wait 200", "expect fx 0",
      "press FX", "key 0 down", "wait 650", "expect fx 1", "key 0 up", "release FX", "wait 500", "expect fx 0"])
test("S7", "Angetippt: Fill, Bell und Pick slide klingen einmal, andere Effekte bleiben an",
     ["tap PLAY", "wait 7000", "tap FX", "tapkey 6", "expect fx 512", "wait 3000", "expect fx 0", "tapkey 10", "wait 100", "expect fx 0", "tapkey 12", "wait 100", "expect fx 16", "wait 2500", "expect fx 0",
      "tapkey 7", "wait 3000", "expect fx 1024", "tapkey 7", "wait 100", "expect fx 0", "key 6 down", "wait 3000", "expect fx 512", "key 6 up", "wait 100", "expect fx 0"])
test("K15", "GUITARS 2 und KEY folgen den Akkorden",
     ["tap PLAY", "wait 5600", "tap ENV", "tap ENV", "wait 250", "shot a.png", "wait 5500", "shot b.png", "tap LFO", "tap LFO", "wait 200", "shot c.png", "wait 2600", "shot d.png"])
test("K16", "Langes SEL setzt auch ROOM zurück, und nur ROOM",
     ["tap SEL", "spin K1 -20", "tap SEL", "tap SEL", "expect view 11", "turn K1 2", "wait 200", "expect rev 37", "press SEL", "wait 1800", "release SEL", "wait 200", "expect rev 35", "expect view 11", "expect dlvl 50"])
test("K20", "Force min wechselt mit dem nächsten Teil", ["tap LFO", "tap LFO", "turn K3 -1", "expect minor 0", "tap PLAY", "wait 1000", "turn K3 1", "expect minor 1", "wait 9000", "expect seed 666"])
test("stop_play", "Nach dem Sofortstopp spielt PLAY gleich wieder; nach dem Schluss am Taktende bleibt ein zweiter Druck aus",
     ["tap PLAY", "wait 3000", "tap PLAY", "wait 200", "tap PLAY", "wait 450", "expect playing 0", "tap PLAY", "wait 300", "expect playing 1",
      "wait 2000", "tap PLAY", "wait 1350", "expect playing 0", "tap PLAY", "wait 300", "expect playing 0"])
test("stopp_tasten", "Im Stopp sagt eine Taste PRESS PLAY", ["key 5 down", "wait 200", "shot a.png", "key 5 up", "expect keynotes 0"])
test("album_oct", "OCT-/OCT+ ändern im Album nicht die Oktave, sonst schon", ALB + ["tap OCT+", "expect loct 0", "tap ENV", "tap OCT+", "expect loct 1"])
test("S9", "Nach Sleep: Bild und Lichter aus, eine Taste holt beides zurück, PLAY spielt wieder",
     ["tap GLO", "tap GLO", "turn K1 1", "tap HOME", "tap PLAY", "wait 1000", "expect dark 0", "wait 1960000", "expect playing 0", "expect dark 1", "leds", "shot dunkel.png",
      "tap ENV", "expect dark 0", "shot wach.png", "wait 11000", "expect dark 1", "turn K1 1", "expect dark 0", "tap PLAY", "wait 1500", "expect playing 1", "expect dark 0", "wait 12000", "expect dark 0"])
test("E2_rand", "Song zurück während eines vorgemerkten Wechsels; Laden während einer Wahl",
     ["tap PLAY", "wait 3000"] + NEW + ["wait 3000", "turn PRESET 1", "wait 800", "expect pending 1"] + ["tap HOME", "tap OCT-", "wait 300", "expect seed 666", "expect pending 0", "wait 6000",
      "expect style 0", "expect seed 666", "turn PRESET 1", "tap OCT+", "wait 300", "expect song_other 1", "wait 4000", "expect style 0"])
# ---------------------------------------------------------------- Zufall
if not only or "K8" in only:
    seqs = set(); n += 1
    for w in (0, 137, 911):
        l = run(f"K8_{w}", START + [f"wait {w}"] + ["tap PLAY", "wait 300", "expect print_seed 1"] + NEW + ["expect print_seed 1"] + NEW + ["expect print_seed 1"])
        seqs.add(tuple(x for x in l.split("\n") if x.startswith("  seed")))
    ok = len(seqs) == 3 and len({s[0] for s in seqs}) == 1 and all(len(s) == 3 for s in seqs)
    bad += not ok
    print(f"{'OK  ' if ok else 'FAIL'} [K8] Der erste Song ist fest, die Folge danach hängt am Zeitpunkt des Tastendrucks" + ("" if ok else f" {seqs}"))
print(f"bedienung.py: {n} geprüft, {bad} Befunde")
sys.exit(1 if bad else 0)
