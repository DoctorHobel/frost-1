#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# FROST-1: Hör-Audit im Simulator. Jeder Test ist ein Skript für app/build/host/frost_host; gemessen wird, was man hört:
# Pegel, Stille, Übersteuerung, Klangfarbe (Spektrum in Terzbändern), Anschläge (Onsets), Reaktionszeit.
#   python3 tests/audit.py OUTDIR
import json, os, subprocess, sys, wave
import numpy as np

HOST = "app/build/host/frost_host"
OUT = sys.argv[1] if len(sys.argv) > 1 else "/tmp/audit"
os.makedirs(OUT, exist_ok=True)
SR = 44100
FINDINGS = []
# Effekte und Werte über ihre Namen, aus dem Quelltext (bis 20.12.: feste Nummern, die nach dem Umbau falsch waren)
import re as _re
_h = open("app/dsp/frost.h").read(); _e = _re.sub(r"/\*.*?\*/", "", _h[_h.index("enum {"):_h.index("P_NPARAMS")], flags=_re.S)
PI = {n: i for i, n in enumerate(_re.findall(r"\b(P_[A-Z0-9_]+)\b", _e))}
_c = open("app/dsp/frost.c").read()
FXI = {n: i for i, n in enumerate(_re.findall(r'"([^"]*)"', _re.search(r"EN_FX_NAME\[EN_NFX\] = \{(.*?)\};", _c, _re.S).group(1)))}
# die Effekt-Tasten (0.9): Taste -> Effekt aus der Tabelle EN_FX_KEY; KEY[Effekt] = Taste (None: keine Taste)
_fxe = _re.findall(r"\b(FX_[A-Z]+)\b", _re.search(r"enum \{\s*FX_BLAST(.*?)\};", _c, _re.S).group(0))
_tab = _re.sub(r"/\*.*?\*/", "", _re.search(r"EN_FX_KEY\[EN_FX_KEYS\] = \{(.*?)\};", _c, _re.S).group(1), flags=_re.S)
FXKEY = [(_fxe.index(t) if t != "-1" else -1) for t in _re.findall(r"FX_[A-Z]+|-1", _tab)]
KEY = {i: (FXKEY.index(i) if i in FXKEY else None) for i in range(len(_fxe))}

def finding(area, ok, what, detail=""):
    FINDINGS.append({"area": area, "ok": bool(ok), "what": what, "detail": detail})

START = ["expect steady_songs 1", "jack in", "wait 300", "tap HOME", "wait 500"]     # immer dieselben Songs; Kopfhörer, den Splash wegtippen
PRELUDE = START + ["tap PLAY", "tap FX", "spin K2 -40", "tap FX", "spin K1 -3", "tap FX", "wait 200"]   # PLAY, Auto-FX und Vocals aus (vergleichbar)

def run(name, lines, prelude=True):
    d = os.path.join(OUT, name)
    os.makedirs(d, exist_ok=True)
    script = os.path.join(d, "script.txt")
    with open(script, "w") as f:
        f.write("\n".join((PRELUDE if prelude else []) + lines) + "\n")
    r = subprocess.run([HOST, script, d], capture_output=True, text=True, timeout=600)
    if r.returncode != 0:                                                            # (bis 20.12.: ein Abbruch blieb unbemerkt)
        finding("Host", False, f"{name}: der Simulator endete mit Code {r.returncode}", (r.stdout + r.stderr)[-300:])
    return d, r.stdout + r.stderr

def load(path):
    w = wave.open(path)
    x = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).reshape(-1, w.getnchannels()).astype(float) / 32768
    return x.mean(1)

def db(x):
    return 20 * np.log10(np.sqrt(np.mean(x ** 2)) + 1e-9)

def win(x, t0, t1):
    return x[int(t0 * SR):int(t1 * SR)]

BANDS = [(lo, lo * 1.26) for lo in 31.5 * 1.26 ** np.arange(0, 28)]
def spec(x):
    if len(x) < 4096:
        return np.zeros(len(BANDS))
    n = 4096
    acc = None
    for i in range(0, len(x) - n, n // 2):
        s = np.abs(np.fft.rfft(x[i:i + n] * np.hanning(n))) ** 2
        acc = s if acc is None else acc + s
    f = np.fft.rfftfreq(n, 1 / SR)
    return np.array([10 * np.log10(acc[(f >= a) & (f < b)].sum() + 1e-12) for a, b in BANDS])

FINE = [(lo, lo * 2 ** (1 / 12)) for lo in 80 * 2 ** (np.arange(0, 72) / 12)]
def fspec(x):
    n = 16384
    acc = None
    for i in range(0, max(1, len(x) - n), n // 2):
        seg = x[i:i + n]
        if len(seg) < n: break
        s2 = np.abs(np.fft.rfft(seg * np.hanning(n))) ** 2
        acc = s2 if acc is None else acc + s2
    f = np.fft.rfftfreq(n, 1 / SR)
    return np.array([10 * np.log10(acc[(f >= a) & (f < b)].sum() + 1e-12) for a, b in FINE])
def fdist(a, b):
    sa, sb = fspec(a), fspec(b)
    sa, sb = sa - sa.max(), sb - sb.max()
    return float(np.mean(np.abs(sa - sb)))
def sdist(a, b):           # Klangfarben-Abstand in dB (Mittel über Terzbänder, nach Pegelausgleich)
    sa, sb = spec(a), spec(b)
    sa, sb = sa - sa.max(), sb - sb.max()
    m = (sa > -60) | (sb > -60)
    return float(np.mean(np.abs(sa[m] - sb[m]))) if m.any() else 0.0

def centroid(x):
    s = np.abs(np.fft.rfft(x * np.hanning(len(x))))
    f = np.fft.rfftfreq(len(x), 1 / SR)
    return float((s * f).sum() / (s.sum() + 1e-9))

def onsets_per_s(x):       # Anschläge: Anstiege der Hüllkurve im Bass/Kick-Band und im Höhenband
    hop = 256
    e = np.array([np.sqrt(np.mean(x[i:i + hop] ** 2)) for i in range(0, len(x) - hop, hop)])
    d = np.diff(np.log(e + 1e-6))
    thr = np.percentile(d, 90)
    peaks = [i for i in range(1, len(d) - 1) if d[i] > thr and d[i] >= d[i - 1] and d[i] >= d[i + 1] and d[i] > 0.15]
    return len(peaks) / (len(x) / SR)

def attack_skew(x):        # Schiefe der Hüllkurven-Änderung: positiv = scharfe Anschläge, negativ = rückwärts
    hop = 441
    e = np.log(np.array([np.sqrt(np.mean(x[i:i + hop] ** 2)) for i in range(0, len(x) - hop, hop)]) + 1e-6)
    d = np.diff(e); d = d - d.mean()
    return float(np.mean(d ** 3) / (np.std(d) ** 3 + 1e-9))

def first_time(x, thr_db, after=0.0, below=False, hold=0.3):
    hop = 441
    for i in range(int(after * SR), len(x) - hop, hop):
        v = 20 * np.log10(np.sqrt(np.mean(x[i:i + hop] ** 2)) + 1e-9)
        if (v < thr_db) if below else (v > thr_db):
            j = i + int(hold * SR)
            seg = x[i:j]
            if len(seg) and ((20 * np.log10(np.abs(seg).max() + 1e-9) < thr_db) if below else True):
                return i / SR
    return None

# ------------------------------------------------------------------ 0 Einzeltests der Engine
subprocess.run(["gcc", "-O2", "-w", "-DEN_HOST", "-Iapp/dsp", "-Ibase/include", "-o", f"{OUT}/unit", "tests/unit.c", "-lm"], check=True)
u = subprocess.run([f"{OUT}/unit"], capture_output=True, text=True).stdout
for line in u.strip().splitlines():
    finding("Engine", line.startswith("OK"), line[5:])
UNIT = {5: "OK   Dive" in u, 6: "OK   Dissonanz" in u, 7: "OK   Harmonie" in u}

# ------------------------------------------------------------------ 1 Start, Transport
d, log = run("boot", ["wav a.wav", "wait 1500", "shot splash.png", "expect splash 1", "wait 5000", "expect splash 0", "expect view 0",
                       "expect playing 0", "wait 1000", "tap PLAY", "wait 4000"], prelude=False)
x = load(f"{d}/a.wav")
finding("Start", "FAIL" not in log, "Einschalten: Splash, danach Song-Seite, nichts spielt von selbst", "ok" if "FAIL" not in log else log[log.find("FAIL"):][:120])
finding("Start", db(win(x, 0, 7.4)) < -70, "Einschalten: still, bis PLAY kommt", f"{db(win(x, 0, 7.4)):.0f} dB")
t = first_time(x, -45, after=7.5)
finding("Start", t is not None and t - 7.5 < 3.0, "PLAY nach dem Start: Klang", f"hoerbar nach {t - 7.5:.2f} s" if t is not None else "keiner")
d, log = run("splash_skip", ["wait 800", "tap SEL", "wait 450", "expect splash 0", "expect view 0", "expect playing 0"], prelude=False)
finding("Start", "FAIL" not in log, "Splash: eine Taste blendet ihn sofort aus (ohne sonst etwas zu tun)", "ok" if "FAIL" not in log else log[log.find("FAIL"):][:120])
# Mood-Screen nach 10 s ohne Berührung; der Regler-Glitch: Drehen über das Ende bleibt auf der Seite
d, log = run("idle_mood", ["tap ENV", "wait 9000", "expect view 3", "spin K1 400", "spin K1 -800", "wait 300", "expect view 3",
                           "wait 9500", "expect view 3", "wait 1200", "expect view 2", "shot mood.png"])
finding("Bedienung", "FAIL" not in log, "Mood-Screen nach 10 s ohne Beruehrung, nicht waehrend man dreht", "ok" if "FAIL" not in log else log[log.find("FAIL"):][:160])
d, log = run("mood_faces", ["tap HOME", "tap HOME", "wait 300", "expect view 2", "wait 30000", "expect faces_2to3 1"])
finding("Bedienung", "FAIL" not in log, "Mood-Screen: 2 bis 3 Figuren-Blitze je 10 s",
        log[log.find("Mood-Blitze:"):].split("\n")[0] if "Mood-Blitze:" in log else log[-160:])
# der vorgemerkte Wechsel: erst nach 1,5 s Ruhe scharf, dann auf der Eins; weiteres Drehen setzt die Wahl zurück
d, log = run("switch", ["wait 3000", "turn PRESET 1 150", "wait 1000", "expect pending 1", "turn PRESET 1 150", "wait 1000",
                        "expect pending 1", "expect style 0", "wait 3500",
                        "expect pending 0", "expect style 2", "shot after.png"])
finding("Bedienung", "FAIL" not in log, "Stilwahl: vorgemerkt, nach 1,5 s Ruhe scharf, Wechsel auf der Eins", "ok" if "FAIL" not in log else log[log.find("FAIL"):][:160])

d, log = run("stop", ["wait 8000", "wav a.wav", "wait 1000", "tap PLAY", "expect stopping 1", "wait 3000", "expect playing 0", "wait 17000", "tap PLAY", "wait 6000"])
x = load(f"{d}/a.wav")
t_end = first_time(x, db(win(x, 0.2, 1.0)) - 6, after=1.1, below=True, hold=0.15)
finding("Transport", "FAIL" not in log, "STOP: spielt den Takt zu Ende (Zustand ENDE, dann aus)", "ok" if "FAIL" not in log else log[log.find("FAIL"):][:120])
finding("Transport", t_end is None or t_end - 1.1 > 0.15, "STOP: kein sofortiger Abbruch, die Band spielt weiter bis zur Eins",
        f"Pegel faellt erst nach {t_end - 1.1:.2f} s" if t_end else "faellt nicht sofort")
t = first_time(x, -70, after=1.1, below=True, hold=1.0)
finding("Transport", t is not None and t - 1.1 < 11.0, "STOP: danach blendet alles ganz aus",
        f"Stille (< -70 dB) nach {t - 1.1:.1f} s" if t is not None else f"nach 20 s noch {db(win(x, 19, 21)):.0f} dB")
t2 = first_time(x, -35, after=21.2)
finding("Transport", t2 is not None and t2 - 21.1 < 3.0, "PLAY wieder an: Band kommt zurueck", f"nach {t2 - 21.1:.2f} s" if t2 else "kommt nicht")
log = ""
for w in (7000, 7500, 8000, 8500):                  # auch kurz vor der Eins: der zweite Druck startet nicht neu
    d, l2 = run(f"stop2_{w}", [f"wait {w}", "tap PLAY", "wait 100", "tap PLAY", "wait 500", "expect playing 0", "expect stopping 0"])
    log += l2
finding("Transport", "FAIL" not in log, "Zweimal STOP: sofort aus", "ok" if "FAIL" not in log else log[log.find("FAIL"):][:120])


d, log = run("master", ["wait 6000", "wav a.wav", "master 0", "wait 2000", "master 4096", "wait 2000"])
x = load(f"{d}/a.wav")
finding("Transport", db(win(x, 0.5, 1.9)) < -80, "MASTER auf 0 = still", f"{db(win(x, 0.5, 1.9)):.0f} dB")

# ------------------------------------------------------------------ 2 Stile
style_feat = {}
STY = [0, 1, 2, 3, 4, 5, 7]   # die wählbaren Stile (War, 6, ist vorerst abgeschaltet)
for pos, st in enumerate(STY):
    lines = START + (["turn PRESET 1 120"] * pos) + ["wait 2000", f"expect style {st}", "tap PLAY", "tap FX", "spin K2 -40", "tap FX", "wait 2500", "wav a.wav", "wait 30000",
                                                   "wavstop", "press EDIT", "wait 1150", "release EDIT", "wait 2500", "wav b.wav", "wait 30000"]   # b: ein zweiter Song des Stils
    d, log = run(f"style{st}", lines, prelude=False)
    finding("Stile", "FAIL" not in log, f"Stil {st}: mit PRESET erreicht", "ok" if "FAIL" not in log else log[log.find("FAIL"):][:120])
    x = load(f"{d}/a.wav")
    pk = float(np.abs(x).max())
    clip = int((np.abs(x) > 0.995).sum())
    sil = float(np.mean([db(x[i:i + 4410]) < -50 for i in range(0, len(x) - 4410, 4410)]))
    lo = 10 * np.log10(np.sum(np.abs(np.fft.rfft(x))[:int(150 * len(x) / SR)] ** 2) / np.sum(np.abs(np.fft.rfft(x)) ** 2) + 1e-12)
    style_feat[st] = dict(level=db(x), peak=pk, clip=clip, silence=sil, centroid=centroid(x[:SR * 20]), onsets=onsets_per_s(x), low=lo, spec=spec(x))
    f = style_feat[st]
    finding("Stile", clip == 0 and pk < 0.99, f"Stil {st}: keine Uebersteuerung", f"Spitze {pk:.2f}, Clips {clip}")
    finding("Stile", sil < 0.35, f"Stil {st}: nicht zu viel Stille", f"{sil * 100:.0f} % der Zeit unter -50 dB")
levels = [style_feat[s]["level"] for s in STY]
finding("Stile", max(levels) - min(levels) < 9, "Lautstaerke der Stile aehnlich (Stilwechsel ohne Sprung)",
        ", ".join(f"{s}:{v:.0f}" for s, v in zip(STY, levels)) + " dB")
dist = np.array([[np.mean(np.abs((style_feat[a]["spec"] - style_feat[a]["spec"].max()) - (style_feat[b]["spec"] - style_feat[b]["spec"].max()))) if b in STY else 0.0 for b in range(8)] if a in STY else [0.0] * 8 for a in range(8)])
close = [(a, b, dist[a, b]) for a in STY for b in STY if b > a if dist[a, b] < 1.5]
finding("Stile", not close, "Stile klingen unterscheidbar (Klangfarbe)",
        "zu aehnlich: " + ", ".join(f"{a}/{b} ({v:.1f} dB)" for a, b, v in close) if close else "kleinster Abstand %.1f dB" % min(dist[a, b] for a in STY for b in STY if b > a))
finding("Stile", True, "Anschlagdichte je Stil (Info)", ", ".join(f"{s}:{style_feat[s]['onsets']:.1f}/s" for s in STY))
# Harmonik unabhängig von der Tonart: Tonklassen relativ zum Grundton des Stils (Dur/Moll, Dorisch, Tritonus ...)
ROOT = [4, 2, 9, 2, 6, 11, 1, 9]          # die Tonart je Stil (Rezept)
def chroma(x):
    n = 16384; acc = None
    for i in range(0, len(x) - n, n // 2):
        s2 = np.abs(np.fft.rfft(x[i:i + n] * np.hanning(n))) ** 2; acc = s2 if acc is None else acc + s2
    f = np.fft.rfftfreq(n, 1 / SR); m = (f > 70) & (f < 2000)
    c = np.bincount(np.round(69 + 12 * np.log2(f[m] / 440)).astype(int) % 12, weights=acc[m], minlength=12)
    return c / c.sum()
def rhythm(x):             # Modulationsspektrum der Anstiege (0,5 bis 30 Hz): Tempo und Muster
    hop = 256; e = np.sqrt(np.array([np.mean(x[i:i + hop] ** 2) for i in range(0, len(x) - hop, hop)]))
    e = np.maximum(np.diff(e), 0); e -= e.mean()
    M = np.abs(np.fft.rfft(e * np.hanning(len(e)))); fm = np.fft.rfftfreq(len(e), hop / SR)
    v = np.array([M[(fm >= 0.5 * 1.25 ** k) & (fm < 0.5 * 1.25 ** (k + 1))].mean() for k in range(17)]); return v / v.sum()
for st in STY:             # Harmonik und Rhythmus über zwei Songs des Stils (ein einzelner Song ist Zufall)
    xa, xb = load(f"{OUT}/style{st}/a.wav"), load(f"{OUT}/style{st}/b.wav")
    style_feat[st]["chroma"] = np.roll(0.5 * (chroma(xa) + chroma(xb)), -ROOT[st]); style_feat[st]["rhythm"] = 0.5 * (rhythm(xa) + rhythm(xb))
hd = np.array([[0.5 * np.abs(style_feat[a]["chroma"] - style_feat[b]["chroma"]).sum() if b in STY else 0.0 for b in range(8)] if a in STY else [0.0] * 8 for a in range(8)])
rd = np.array([[0.5 * np.abs(style_feat[a]["rhythm"] - style_feat[b]["rhythm"]).sum() if b in STY else 0.0 for b in range(8)] if a in STY else [0.0] * 8 for a in range(8)])
hclose = [(a, b, hd[a, b]) for a in STY for b in STY if b > a if hd[a, b] < 0.1]
finding("Stile", not hclose, "Stile unterscheidbar (Harmonik, tonartunabhaengig)",
        "zu aehnlich: " + ", ".join(f"{a}/{b} ({v:.2f})" for a, b, v in hclose) if hclose else "kleinster Abstand %.2f" % min(hd[a, b] for a in STY for b in STY if b > a))
both = [(a, b) for a in STY for b in STY if b > a if dist[a, b] < 2.0 and rd[a, b] < 0.08]
finding("Stile", not both, "Stile unterscheidbar (Klangfarbe oder Rhythmus deutlich)",
        "zu aehnlich: " + ", ".join(f"{a}/{b}" for a, b in both) if both else "kleinster Rhythmus-Abstand %.2f" % min(rd[a, b] for a in STY for b in STY if b > a))

# ------------------------------------------------------------------ 3 Regler mit hörbarer Wirkung
NAV = {"HOME": ["tap ENV", "tap HOME"], "ENV": ["tap ENV"], "MIX": ["tap SEL"], "MIX2": ["tap SEL", "tap SEL"],
       "ROOM": ["tap SEL", "tap SEL", "tap SEL"], "LFO": ["tap LFO"], "SEQ": ["tap SEQ"]}
def knob_effect(name, page_btn, knob, lo_spin, hi_spin, metric, need):
    res = []
    for tag, sp in (("lo", lo_spin), ("hi", hi_spin)):
        lines = ["wait 6000", "tap EDIT"] + NAV[page_btn] + [f"spin {knob} {sp}", "wait 2500", "wav a.wav", "wait 6000"]
        d, log = run(f"{name}_{tag}".replace(" ", "_"), lines)
        res.append(load(f"{d}/a.wav"))
    v = metric(res[0], res[1])
    finding("Regler", v >= need, f"{name}: hoerbare Wirkung", f"{v:.1f} (noetig {need})")
    return v

knob_effect("Raserei 0 vs 100", "HOME", "K2", -100, 100, lambda a, b: sdist(a, b), 1.5)
knob_effect("KVLT 0 vs 100", "HOME", "K3", -100, 100, lambda a, b: sdist(a, b), 2.0)
knob_effect("Gain 0 vs 100", "ENV", "K1", -100, 100, lambda a, b: sdist(a, b), 1.5)
knob_effect("Charakter 0 vs 100", "ENV", "K2", -100, 100, lambda a, b: sdist(a, b), 1.5)
def modfreq(x):            # die stärkste Modulation der Hüllkurve im Gitarrenband (Anschläge je Sekunde)
    f = np.fft.rfftfreq(len(x), 1 / SR); X = np.fft.rfft(x); X[(f < 1200) | (f > 5000)] = 0
    e = np.abs(np.fft.irfft(X, len(x))); hop = 64
    env = np.array([e[i:i + hop].mean() for i in range(0, len(e) - hop, hop)]); env -= env.mean()
    M = np.abs(np.fft.rfft(env * np.hanning(len(env)))); fm = np.fft.rfftfreq(len(env), hop / SR)
    m = (fm > 4) & (fm < 40)
    return float(fm[m][np.argmax(M[m])])
def modline(x, hz):        # Stärke der Hüllkurven-Modulation bei hz (Gitarrenband)
    f = np.fft.rfftfreq(len(x), 1 / SR); X = np.fft.rfft(x); X[(f < 1200) | (f > 5000)] = 0
    e = np.abs(np.fft.irfft(X, len(x))); hop = 64
    env = np.array([e[i:i + hop].mean() for i in range(0, len(e) - hop, hop)]); env -= env.mean()
    M = np.abs(np.fft.rfft(env * np.hanning(len(env)))); fm = np.fft.rfftfreq(len(env), hop / SR)
    return float(M[np.abs(fm - hz) < 0.5].max())
T32 = 190 * 8 / 60          # 32tel bei 190 BPM: die Drums spielen 16tel, die Linie gehört allein dem Tremolo
knob_effect("Tremolo 8tel vs 32tel", "ENV", "K3", -5, 5, lambda a, b: modline(b, T32) / max(modline(a, T32), 1e-9), 2.0)
knob_effect("Hall 0 vs 100", "ROOM", "K1", -100, 100, lambda a, b: sdist(a, b), 1.0)
knob_effect("Bass-Ausklang 20 vs 400 ms", "LFO", "K2", -400, 400, lambda a, b: sdist(a, b), 0.8)
knob_effect("Kick lang 20 vs 300 ms", "SEQ", "K3", -300, 300, lambda a, b: sdist(a, b), 0.8)
knob_effect("Drums 0 vs 100 (Mixer)", "MIX", "K1", -100, 100, lambda a, b: db(b) - db(a), 2.5)   # (2,85..3,05 dB je Song)
knob_effect("Atmo 0 vs 100 (Mixer, im Song)", "MIX2", "K3", -100, 100, lambda a, b: sdist(a, b), 0.5)

# ------------------------------------------------------------------ 4 Effekte: einrasten (tippen), 4 s, wieder lösen
FXLINE = ["wait 6000", "tap EDIT", "PRE", "tap FX", "wav a.wav", "wait 3000", "KEY", "wait 4000", "KEY", "wait 4000"]
CALM = {0, 2}                 # Blast jetzt, Raserei: in einem ruhigen Teil prüfen (Raserei-Regler 25)
ONESHOT = {4: (3.0, 4.6), 9: (3.0, 5.6), 13: (3.0, 4.6)}   # Pick-Slide, Fill, Reverse: kurz
ONCE_KEYS = {FXKEY.index(FXI[n]) for n in ("Fill", "Bell", "Pick slide")}
def fxl(key, calm):
    out, n = [], 0
    for l in FXLINE:
        if l == "KEY":                                 # (Fill, Bell, Pick slide klingen angetippt nur einmal: hier halten)
            n += 1; l = "wait 90" if key is None else f"key {key} {'down' if n == 1 else 'up'}" if key in ONCE_KEYS else f"tapkey {key}"
        elif l == "PRE": l = "spin K2 -25" if calm else "wait 1"
        out.append(l)
    return out
ctrl_d, _ = run("fx_ctrl", fxl(None, False))
c = load(f"{ctrl_d}/a.wav")
calm_d, _ = run("fx_ctrl_calm", fxl(None, True))
cc = load(f"{calm_d}/a.wav")
NAMES = ["Blast jetzt", "Halftime", "Raserei", "Feedback", "Pick-Slide", "Dive", "Dissonanz", "Harmonie", "Palm Mute",
         "Fill", "Becken-Wand", "Tom-Ritual", "Glocke", "Reverse", "Ewiger Hall", "Keller",
         "Schrei", "Growl", "Fluestern", "Moenchschor", "Sturm"]        # (Zerfall, Stutter, Pumpen, Gate: gestrichen am 19.12.)
OFF = {FXI["Scream (off)"], FXI["Growl (off)"]}                  # Schrei abgeschaltet (19.12.), Growl gestrichen (0.9): keine Taste
finding("Tests", len(NAMES) == len(FXI), "Die Effektliste des Tests passt zur Firmware", f"{len(NAMES)} im Test, {len(FXI)} in der Firmware")
# die Belegung (0.9): 19 Effekte, jeder genau eine Taste; Storm auf C#4, G#4 und C#5 frei; weiß = Band, schwarz = Klang/Raum/Stimmen
BLACK = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25}
band = {FXI[n] for n in ("Blast now", "Halftime", "Frenzy", "Fill", "Cymbal wall", "Tom ritual", "Palm Mute", "Pick slide", "Dive", "Harmony", "Dissonance", "Feedback")}
on_keys = [i for i in FXKEY if i >= 0]
okmap = (len(on_keys) == 19 and len(set(on_keys)) == 19 and not (OFF & set(on_keys)) and FXKEY[8] == FXI["Storm"] and FXKEY[15] == -1 and FXKEY[20] == -1
         and all((k in BLACK) == (FXKEY[k] not in band) for k in range(len(FXKEY)) if FXKEY[k] >= 0))
finding("Effekte", okmap, "Tasten-Tabelle: 19 Effekte, weiss = Band, schwarz = Klang/Raum/Stimmen, Storm C#4, G#4/C#5 frei",
        " ".join(f"{k}:{NAMES[i]}" for k, i in enumerate(FXKEY) if i >= 0))
fx_res = []
for i, nm in enumerate(NAMES):
    if i in OFF:                                    # ohne Taste: die freien Tasten G#4 und C#5 bleiben stumm (unten geprüft)
        continue
    d, log = run(f"fx{i:02d}", fxl(KEY[i], i in CALM))
    x = load(f"{d}/a.wav")
    ref = cc if i in CALM else c
    t0, t1 = ONESHOT.get(i, (3.2, 7))
    E, P, cE, cP = win(x, t0, t1), win(x, 8.5, 11), win(ref, t0, t1), win(ref, 8.5, 11)
    sd, fd, dl = sdist(cE, E), fdist(cE, E), db(E) - db(cE)
    rs, rf, rl = sdist(cP, P), fdist(cP, P), db(P) - db(cP)
    audible = sd > 1.0 or fd > 2.0 or abs(dl) > 1.5
    extra = ""
    if i == 13:                                     # Reverse: wie stark weicht das Signal vom Referenzlauf ab
        n = min(len(E), len(cE)); dd = db(E[:n] - cE[:n]) - db(cE[:n])
        audible = audible or dd > -6; extra = f", Abweichung {dd:+.0f} dB"
    if i == 3:                                      # Feedback: ein einzelner Ton; liegt er auf einem Ton des Riffs, sieht ihn nur das Schmalband
        n = min(len(E), len(cE)); w = np.hanning(n)
        pk = float(np.max(20 * np.log10((np.abs(np.fft.rfft(E[:n] * w)) + 1e-6) / (np.abs(np.fft.rfft(cE[:n] * w)) + 1e-6))[int(200 * n / SR):int(5000 * n / SR)]))
        audible = audible or pk > 20; extra = f", Ton {pk:+.0f} dB (schmal)"
    if i in (5, 6, 7):                              # Dive, Dissonanz, Harmonie: Tonhöhe, im Einzeltest geprüft
        audible = audible or UNIT.get(i, False); extra = ", Einzeltest " + ("ok" if UNIT.get(i) else "FEHLT")
    back = rs < 1.0 and rf < 2.5 and abs(rl) < 1.5
    fx_res.append((i, nm, sd, fd, dl, rs, rf, rl))
    finding("Effekte", audible, f"{nm}: deutlich hoerbar", f"Klangfarbe {sd:.1f} / fein {fd:.1f} dB, Pegel {dl:+.1f} dB{extra}")
    finding("Effekte", back, f"{nm}: nach dem Loesen wieder normal", f"Rest: {rs:.1f} / fein {rf:.1f} dB, Pegel {rl:+.1f} dB")

for k, nm in ((15, "G#4"), (20, "C#5")):          # freie Tasten: kein Klang, kein Effekt
    d, log = run(f"fx_free{k}", fxl(k, False) + ["expect fx 0"])
    x = load(f"{d}/a.wav"); E, cE = win(x, 3.2, 7), win(c, 3.2, 7)
    finding("Effekte", sdist(cE, E) < 1.0 and fdist(cE, E) < 2.0 and "FAIL" not in log, f"Freie Taste {nm}: stumm, kein Effekt",
            f"Klangfarbe {sdist(cE, E):.1f} / fein {fdist(cE, E):.1f} dB")
# kein Effekt hängt: jede belegte Taste drücken, FX-Taste los, Taste los (das Loslassen gehört zur Taste); dann tippen und lösen
lines = ["wait 4000", "tap EDIT"]
for k, i in enumerate(FXKEY):
    if i < 0 or i in (FXI["Reverse"], FXI["Fill"], FXI["Pick slide"], FXI["Bell"]): continue   # (Einmal-Effekte enden von selbst)
    lines += ["press FX", f"key {k} down", "wait 400", "release FX", "wait 200", f"key {k} up", "wait 300", f"expect fx 0"]
    lines += ["tap FX", f"tapkey {k}", "wait 600", f"tapkey {k}", "wait 300", "tap FX", "tap FX", "wait 100", "expect fx 0"]
d, log = run("fx_nohang", lines)
finding("Effekte", "FAIL" not in log, "Kein Effekt haengt: jede Taste gehalten (FX zuerst los) und getippt/geloest", "ok" if "FAIL" not in log else log[log.find("FAIL"):][:200])
# Regler ohne Wirkung (0.9): abgedunkelt mit Hinweis, der Wert bleibt; Chaos bleibt aktiv
d, log = run("dim_rules", ["wait 1000", "tap FX", "wait 100", "expect dimmed 4", "spin K2 20", "wait 100", "expect dimmed 0", "spin K3 1", "spin K2 -20",
                           "wait 100", "expect dimmed 4", "shot fx_dim.png", "tap FX", "wait 100", "expect dimmed 14", "spin K1 1", "wait 100", "expect dimmed 0",
                           "spin K1 -1", "tap FX", "tap LFO", "tap LFO", "wait 100", "expect dimmed 2", "shot key_dim.png", "spin K1 -2", "wait 100", "expect dimmed 0",
                           "spin K1 2", "tap HOME", "wait 100", "expect dimmed 0"])
finding("Bedienung", "FAIL" not in log, "Regler ohne Wirkung: Auto pool bei Auto-FX 0, Vocals bei Voice Off, Tuning in E; Wert bleibt, Chaos aktiv",
        "ok" if "FAIL" not in log else log[log.find("FAIL"):][:200])
d, log = run("dim_night", START + ["turn PRESET 1 120"] * 6 + ["wait 2000", "expect style 7", "tap SEQ", "wait 100", "expect dimmed 14", "shot drum_dim.png",
                           "tap SEQ", "wait 100", "expect dimmed 15", "tap LFO", "wait 100", "expect dimmed 2", "tap SEL", "spin K1 70", "tap SEQ", "wait 100",
                           "expect dimmed 0", "tap SEQ", "wait 100", "expect dimmed 4"], prelude=False)
finding("Bedienung", "FAIL" not in log, "Nightwatch: Bass-Decay und Fills abgedunkelt; Kick, Snare, Becken, Human nur bei Drums 0",
        "ok" if "FAIL" not in log else log[log.find("FAIL"):][:200])
# Auto pool umschalten: ein vorgemerkter Whisper startet nicht mehr (Unit-Test), von Hand gespielte Effekte bleiben
# LEDs im FX-Modus: belegt schwach, an hell, frei aus
d, log = run("fx_leds", ["wait 3000", "tap EDIT", "tap FX", f"tapkey {KEY[FXI['Storm']]}", "wait 300", "leds"])
WK, BK = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26], [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25]
ch = lambda k: "#" if FXKEY[k] == FXI["Storm"] else "+" if FXKEY[k] >= 0 else "."
want = "white " + "".join(ch(k) for k in WK) + " black " + "".join(ch(k) for k in BK)
m = _re.search(r"white \S+ black \S+", log)
ok = bool(m) and m.group(0) == want
finding("Effekte", ok, "LEDs im FX-Modus: belegt schwach, an hell, frei aus", (m.group(0) if m else log[-200:]) + ("" if ok else " (erwartet " + want + ")"))
# Halten statt tippen: nur solange gedrückt
d, log = run("fx_hold", ["wait 6000", "tap EDIT", "tap FX", "wav a.wav", "wait 2000", f"key {KEY[FXI['Basement']]} down", "wait 2000", f"key {KEY[FXI['Basement']]} up", "wait 5000"])
x = load(f"{d}/a.wav")
finding("Effekte", sdist(win(c, 4.5, 6.5), win(x, 4.5, 6.5)) < 1.0, "Effekt gehalten (Keller): endet mit dem Loslassen",
        f"Rest {sdist(win(c, 4.5, 6.5), win(x, 4.5, 6.5)):.1f} dB")

# ------------------------------------------------------------------ 5 Tasten: Tremolo-Halten, Lead, Arrangeur
def band(x, lo=1200, hi=5000):
    f = np.fft.rfftfreq(len(x), 1 / SR); X = np.fft.rfft(x); X[(f < lo) | (f > hi)] = 0
    return np.fft.irfft(X, len(x))
KL = ["wait 6000", "spin K2 -100", "wait 3000", "tap ARP", "wav a.wav", "wait 1500", "KD", "wait 2500", "KU", "wait 3000"]
d0, _ = run("keys_ctrl", [l if l not in ("KD", "KU") else "wait 1" for l in KL])
d1, _ = run("keys_latency", [("key 11 down" if l == "KD" else "key 11 up" if l == "KU" else l) for l in KL])
a0, a1 = band(load(f"{d0}/a.wav")), band(load(f"{d1}/a.wav"))
hop = 220
e0 = np.array([db(a0[k:k + hop]) for k in range(0, len(a0) - hop, hop)]); e1 = np.array([db(a1[k:k + hop]) for k in range(0, len(a1) - hop, hop)])
nmin = min(len(e0), len(e1)); e0, e1 = e0[:nmin], e1[:nmin]
diff = e1 - e0
k0 = int(1.5 * SR / hop)
hit = next((k for k in range(k0, len(diff)) if diff[k] > 6), None)
finding("Tasten", hit is not None and (hit - k0) * hop / SR < 0.06, "Tremolo-Halten: Reaktion auf die Taste",
        f"{(hit - k0) * hop / SR * 1000:.0f} ms" if hit is not None else "keine Reaktion")
k1 = int(4.0 * SR / hop)
conv = next((k for k in range(k1, len(diff)) if np.all(np.abs(diff[k:k + 10]) < 2.5)), None)
finding("Tasten", conv is not None and (conv - k1) * hop / SR < 1.5, "Taste los: der Generator uebernimmt ab der naechsten Eins",
        f"nach {(conv - k1) * hop / SR * 1000:.0f} ms" if conv is not None else "nicht")

d, log = run("keys_voicing", ["wait 6000", "tap EDIT", "tap ARP", "wav pw.wav", "key 11 down", "wait 3000", "key 11 up", "wavstop",
                              "turn K2 1", "wav mo.wav", "key 11 down", "wait 3000", "key 11 up", "wavstop"])
finding("Tasten", sdist(load(f"{d}/pw.wav"), load(f"{d}/mo.wav")) > 0.4, "Voicing Power vs Moll hoerbar verschieden",
        f"{sdist(load(f'{d}/pw.wav'), load(f'{d}/mo.wav')):.2f} dB")

d, log = run("keys_lead", ["wait 6000", "tap EDIT", "tap ARP", "turn K1 1", "wait 500", "wav a.wav", "wait 2000", "key 20 down",
                           "wait 2500", "key 20 up", "wait 1500"])
x = load(f"{d}/a.wav")
finding("Tasten", sdist(win(x, 0, 2), win(x, 2.3, 4.4)) > 0.6, "Lead-Modus: Taste spielt hoerbar eine Lead",
        f"{sdist(win(x, 0, 2), win(x, 2.3, 4.4)):.2f} dB")

d, log = run("arranger", ["wait 6000", "tap ARP", "turn K1 2", "wait 300", "tapkey 7", "wait 2600", "expect ptype 4", "shot after.png"])
finding("Tasten", "FAIL" not in log, "Arrangeur: weisse Taste 5 waehlt die Bridge (am Taktende)", "ok" if "FAIL" not in log else log[-160:])

# ------------------------------------------------------------------ 6 Speichern, Neustart (0.9.1: der Rekorder ist entfernt)
d, log = run("rec_dead", ["wait 6000", "tap ARP", "expect view 5", "tap REC", "key 11 down", "wait 9000", "key 11 up", "wait 3500", "expect own0 0",
                          "expect store_writes 0", "expect view 5", "tap ARP", "expect view 5", "shot perform.png", "leds"])
ok = "FAIL" not in log and "REC" not in log[log.find("leds:"):].split("|")[0]
finding("Bedienung", ok, "REC ohne Funktion (kein Riff, nichts gespeichert, LED aus); ARP zeigt nur PERFORM", "ok" if ok else log[-200:])
# Auto-FX hoch: Stimmen und Chor dürfen nie stehen bleiben (auch über Stilwechsel)
lines = START + ["tap FX", "tap FX", "spin K1 -3", "tap FX", "tap PLAY", "wait 2000", "tap FX", "spin K2 100"]   # (Vocals aus)
for k in range(7):          # sieben Wechsel: zurück bei Raw (die Nachtwache hat ihren eigenen Chor)
    lines += ["wait 22000", "turn PRESET 1", "wait 500", "turn PRESET 1 150"]   # (der erste Dreh weckt nur den Mood-Screen)
lines += ["spin K2 -100", "tap FX", "wait 12000", "expect vox 0", "expect choir 0", "wav a.wav", "wait 4000"]
d, log = run("autofx_long", lines, prelude=False)
finding("Effekte", "FAIL" not in log, "Auto-FX 100, 154 s, sieben Stilwechsel: danach keine haengende Stimme, kein haengender Chor",
        "ok" if "FAIL" not in log else log[log.find("FAIL"):][:160])
# von Hand: Flüstern eingerastet und gelöst, Chor an und aus
KW, KC = KEY[FXI["Whisper"]], KEY[FXI["Monk choir"]]
d, log = run("vox_manual", ["wait 6000", "tap FX", f"tapkey {KW}", "wait 3000", f"tapkey {KW}", "wait 3000",
                            "expect vox 0", f"tapkey {KC}", "wait 2000", f"tapkey {KC}", "wait 8000", "expect choir 0"])
finding("Effekte", "FAIL" not in log, "Fluestern eingerastet und geloest, Chor an und aus: nichts haengt", "ok" if "FAIL" not in log else log[log.find("FAIL"):][:160])
d, log = run("home_cycle", ["wait 2000", "tap ENV", "tap HOME", "expect view 0", "tap HOME", "expect view 1", "tap HOME", "expect view 2",
                             "tap HOME", "expect view 0", "tap HOME", "tap HOME", "tap HOME", "expect view 0"])
finding("Bedienung", "FAIL" not in log, "HOME: Song -> Album -> Bild -> Song, aus dem Bild zurueck zum Song", "ok" if "FAIL" not in log else log[log.find("FAIL"):][:160])
# Custom-Skala: Tasten-Modus Skala, Grundton-Schutz, mindestens 3 Toene, ALGORITHM bis Custom, SAVE + Neustart,
# Speicherstand von 0.1-beta, SAVE gehalten = Rezept
d, log = run("custom_scale", START + ['tap ARP', 'turn K1 3', 'wait 200', 'expect keysmode 3', 'expect scale 0', 'expect cmask 1451', 'tapkey 13', 'wait 100', 'expect scale 9', 'expect cmask 1455', 'shot play_scale.png', 'tapkey 11', 'wait 100', 'expect cmask 1455', 'shot root_msg.png', 'leds', 'tapkey 13', 'tapkey 12', 'tapkey 14', 'tapkey 16', 'tapkey 18', 'tapkey 19', 'wait 100', 'expect cmask 1281', 'tapkey 21', 'wait 100', 'expect cmask 1281', 'shot min3.png', 'tap HOME', 'wait 300', 'shot song_custom.png', 'turn ALGO 1', 'wait 200', 'expect prog 1', 'expect scale 9', 'expect cmask 1281', 'turn ALGO -1', 'wait 200', 'expect prog 0', 'tap SAVE', 'wait 300', 'reboot', 'wait 300', 'tap HOME', 'wait 600', 'expect scale 9', 'expect cmask 1281', 'expect migrate_v1 1', 'expect migrate_v2 1', 'press SAVE', 'wait 1700', 'release SAVE', 'wait 200', 'expect scale 0', 'expect cmask 1451'], prelude=False)
finding("Skala", "FAIL" not in log, "Custom-Skala per Tasten: schalten, Grundton bleibt, mind. 3 Toene, ALGORITHM laesst die Skala, Speichern, alter Stand, Rezept",
        "ok" if "FAIL" not in log else log[log.find("FAIL"):][:200])
finding("Skala", "white ++++++#++++++#++" in log, "Skala-Modus: Grundton hell, Skalentoene mittel, uebrige dunkel", log[log.find("leds:"):][:80] if "leds:" in log else "keine Lichter")
# ALGORITHM: Akkordfolge. Im Stopp sofort; im Spiel vorgemerkt, auf der Eins, derselbe Song (Seed bleibt); rundum bis Auto
d, log = run("prog", START + ["turn ALGO 1", "wait 300", "expect prog 1", "shot prog_stop.png", "tap PLAY", "wait 4000", "turn ALGO 1", "wait 300",
                              "expect pending 1", "expect prog 1", "wait 4500", "expect pending 0", "expect prog 2", "shot prog_play.png",
                              "tap PLAY", "wait 7000", "turn ALGO -1", "wait 200", "turn ALGO -1", "wait 200", "turn ALGO -1", "wait 300", "expect prog 8",
                              "turn ALGO 1", "wait 300", "expect prog 0"], prelude=False)
finding("Bedienung", "FAIL" not in log, "ALGORITHM waehlt die Akkordfolge (Stopp sofort, Spiel vorgemerkt, rundum Auto .. 8)",
        "ok" if "FAIL" not in log else log[log.find("FAIL"):][:160])
# Seitentaste halten: nur ihre Seite zurück auf das Rezept (Raw: Gain 70, Drums 70)
d, log = run("page_reset", ["tap SEL", "spin K1 -30", "wait 200", "expect dlvl 40", "tap ENV", "spin K1 20", "wait 200", "expect gain 90",
                            "press ENV", "wait 1700", "release ENV", "wait 200", "expect gain 70", "expect dlvl 40", "shot page_reset.png",
                            "press SEL", "wait 600", "release SEL", "wait 200", "expect dlvl 40",
                            "press SEL", "wait 1700", "release SEL", "wait 200", "expect dlvl 70", "expect dirty 1"])
d2, log2 = run("tone_page", ["tap LFO", "expect view 7", "tap LFO", "expect view 8", "spin K1 3", "wait 200", "expect root 7",
                             "press LFO", "wait 1700", "release LFO", "wait 200", "expect root 4", "expect view 8"])
log += log2
finding("Bedienung", "FAIL" not in log, "Seitentaste halten: nur diese Seite zurueck (kurz: nur blaettern)",
        "ok" if "FAIL" not in log else log[log.find("FAIL"):][:200])
d, log = run("war_off", START + ["turn PRESET 1 120"] * 6 + ["wait 300", "expect style 7", "turn PRESET 1 120", "wait 300", "expect style 0",
                                  "turn PRESET -1 120", "wait 300", "turn PRESET -1 120", "wait 300", "expect style 5"], prelude=False)
finding("Bedienung", "FAIL" not in log, "War abgeschaltet: PRESET springt von Ortho zu Nachtwache und zurueck", "ok" if "FAIL" not in log else log[log.find("FAIL"):][:160])
d, log = run("edit_new", ["wait 9000", "expect part 1", "press EDIT", "wait 1150", "release EDIT", "wait 30", "expect pending 0", "expect part 0"])
finding("Bedienung", "FAIL" not in log, "EDIT gehalten: neuer Song sofort (nicht vorgemerkt)", "ok" if "FAIL" not in log else log[log.find("FAIL"):][:160])
d, log = run("persist", ["wait 3000", "turn PRESET 2 150", "wait 4500", "spin K1 5", "tap SAVE", "wait 500", "reboot", "wait 2000",
                         "expect style 2", "expect dirty 0"])
finding("Speichern", "FAIL" not in log, "SAVE + Neustart: Stil bleibt", "ok" if "FAIL" not in log else log[-200:])
d, log = run("nosave", ["wait 3000", "turn PRESET 2 150", "wait 4500", "leds"])
finding("Speichern", "SAVE" in log, "Ungespeichert: SAVE leuchtet", log[log.find("lit"):][:120] if "lit" in log else log[-120:])

# ------------------------------------------------------------------ 7 Lautsprecher
d, log = run("speaker", ["wait 6000", "tap EDIT", "wav hp.wav", "wait 4000", "wavstop", "jack out", "wait 1500", "wav sp.wav", "wait 4000", "wavstop"])
hp, sp = load(f"{d}/hp.wav"), load(f"{d}/sp.wav")
def lowfrac(x):
    s = np.abs(np.fft.rfft(x)) ** 2; f = np.fft.rfftfreq(len(x), 1 / SR)
    return 10 * np.log10(s[f < 100].sum() / s.sum())
finding("Lautsprecher", lowfrac(sp) < lowfrac(hp) - 6 and np.abs(sp).max() < 0.6, "Ohne Kopfhoerer: keine tiefen Baesse, niedrigere Spitze",
        f"Anteil < 100 Hz {lowfrac(hp):.0f} -> {lowfrac(sp):.0f} dB, Spitze {np.abs(hp).max():.2f} -> {np.abs(sp).max():.2f}")

# ------------------------------------------------------------------ 9 Generator v2 (Komposition): messbar
# Die Struktur aus tests/gen_probe.c (Teile, Phrasen, Übergänge, Riffs je 16tel), je Stil 30 Songs; dazu Bitgleichheit
# (gleicher Seed; derselbe Klang). Die Rechenlast misst tests/cost.py.
import hashlib, shutil, tempfile
from collections import Counter
STYLE_NM = ["Raw", "Atmo", "DSBM", "Symph", "Gaze", "Dissonant", "War", "Nachtwache"]
GP = f"{OUT}/gen_probe"
subprocess.run(["gcc", "-O2", "-w", "-DEN_HOST", "-Iapp/dsp", "-Ibase/include", "-o", GP, "tests/gen_probe.c", "-lm"], check=True)
def gprobe(st, seeds):
    return json.loads(subprocess.run([GP, str(st)] + [str(s) for s in seeds], capture_output=True, text=True, check=True).stdout)
def strong16(s, blen, meter):               # schwere Zählzeit: die Eins, in 4/4 und 6/8 auch die Taktmitte
    return s == 0 or (meter in (0, 2) and s == blen // 2)
def gen_metrics(songs):
    chg = bars = fr_strong = fr_weak = weak = mot_ok = mot_n = ph_ok = ph_n = bnd = bnd_ok = blast = drum = mv = mv_small = 0
    for song in songs:
        R = {r["slot"]: r for r in song["riffs"]}
        prev = None
        for p in song["parts"]:
            base = R[p["el"][0]]; blen = base["blen"]; L = max(base["bars"], 4) * blen   # (ein Durchlauf: mindestens 4 Takte)
            for b in range(p["bars"]):                    # der Akkord je Takt, wie er im Song läuft (Phrasen eingerechnet)
                r = R[p["el"][(b * blen // L) % p["nel"]]]
                root = r["root"][(b * blen) % (r["bars"] * blen)] % 12
                if p["type"] not in (0, 6):
                    bars += 1; chg += prev is not None and root != prev
                prev = root
            if p["feel"] != 0 and p["type"] not in (0, 6):
                drum += p["bars"]; blast += p["bars"] if p["feel"] == 1 else 0
            if p["type"] in (1, 2, 3, 5):                  # Hauptteile: eine Variante (B, A', A'') in der Phrase
                ph_n += 1; ph_ok += any(R[x]["base"] != 254 for x in p["el"][:p["nel"]])
        for p in song["parts"][:-1]:
            bnd += 1; bnd_ok += 0 <= p["trans"] < 7
        for r in song["riffs"]:
            if r["kind"] == 4: continue                    # (eigene Riffs)
            blen = r["blen"]
            for s in range(r["bars"] * blen):
                for key in ("n0", "n1", "n2", "lead"):
                    v = r[key][s]
                    iv = (v - r["root"][s]) % 12            # (der Tritonus eines verminderten Akkords ist Akkordton)
                    if v >= 0 and strong16(s % blen, blen, r["meter"]) and (iv == 1 or (iv == 6 and r["root"][s] % 12 not in song.get("dim", []))): fr_strong += 1
            orig = r["base"] == 254                        # (ein Original, keine Variante)
            if r["kind"] == 0 and orig:                    # Akkord-Tremolo: das Motiv der Oberstimme kehrt Takt für Takt wieder
                pats = []
                for b in range(r["bars"]):
                    seq = r["n2"][b * blen:(b + 1) * blen]
                    cells = [seq[0]] + [seq[i] for i in range(1, blen) if seq[i] != seq[i - 1]]
                    pats.append(tuple((x > y) - (x < y) for x, y in zip(cells[1:], cells[:-1])))
                    s0, root = 0, r["root"][b * blen]
                    while s0 < blen:                       # Reibung auf schwachen Motivtönen
                        e0 = s0
                        while e0 < blen and seq[e0] == seq[s0]: e0 += 1
                        if not any(strong16(t, blen, r["meter"]) for t in range(s0, e0)):
                            weak += 1; fr_weak += (seq[s0] - root) % 12 in (1, 6)
                        s0 = e0
                mot_n += 1; mot_ok += Counter(pats).most_common(1)[0][1] * 2 >= len(pats)
            if r["kind"] in (1, 2, 8) and orig:            # Melodien: Schritte
                key = "n1" if r["kind"] == 1 else "n2"
                mel = [r[key][s] for s in range(0, r["bars"] * blen, 2)]
                for x, y in zip(mel[1:], mel[:-1]):
                    if x != y: mv += 1; mv_small += abs(x - y) <= 2
    return dict(chg=chg / max(bars, 1), fr_strong=fr_strong, fr_weak=100 * fr_weak / max(weak, 1), motif=(mot_ok, mot_n),
                phrase=(ph_ok, ph_n), bounds=(bnd_ok, bnd), blast=100 * blast / max(drum, 1), steps=100 * mv_small / max(mv, 1), nmel=mv)
REC_BPM = [190, 165, 84, 175, 160, 150, 235, 66]       # die Tempi der Stil-Rezepte
def form_metrics(songs, st):
    L, NP, tr, soft, n, ret, rok, lk, lok = [], [], Counter(), 0, 0, 0, 0, 0, 0
    for song in songs:
        P = song["parts"]
        L.append(sum(p["secs"] for p in P)); NP.append(len(P))     # (echte Dauer: Taktart und Tempo je Teil, seit 0.5)
        for a, b in zip(P, P[1:]):
            tr[a["trans"]] += 1; n += 1; soft += abs(b["intens"] - a["intens"]) <= 1
        for i, p in enumerate(P):
            if p["type"] in (1, 2, 3, 5):
                for q in P[:i]:
                    if q["type"] in (1, 2, 3, 5) and (q["riff"], q["nel"], q["bars"]) == (p["riff"], p["nel"], p["bars"]):
                        ret += 1; rok += q["el"] == p["el"]; break
            if p.get("link"): lk += 1; lok += P[i - 1]["trans"] == 0 and P[i - 1]["riff"] == p["riff"]
    L.sort()
    return dict(len_med=L[len(L) // 2], len_min=L[0], len_max=L[-1], parts=sorted(NP)[len(NP) // 2], direct=100 * tr[0] / max(n, 1),
                fills=100 * (tr[1] + tr[2]) / max(n, 1), soft=100 * soft / max(n, 1), ret=(rok, ret), link=(lok, lk))
GSTY = STY
LENMED = {}
for st in GSTY:
    m, nm = gen_metrics(gprobe(st, range(1, 31))), STYLE_NM[st]
    finding("Generator", m["chg"] < 0.6 if st == 0 else True, f"{nm}: Akkordwechsel pro Takt" + (" im Schnitt unter 0,6" if st == 0 else " (Info)"),
            f"{m['chg']:.2f}")
    finding("Generator", m["fr_strong"] == 0 or st == 5, f"{nm}: keine Reibungstoene (kl. Sekunde, Tritonus) auf schweren Zaehlzeiten",
            f"{m['fr_strong']}")
    finding("Generator", m["fr_weak"] <= (16 if st == 0 else 100), f"{nm}: Reibung auf schwachen Motivtoenen" + (" hoechstens etwa 15 %" if st == 0 else " (Info)"),
            f"{m['fr_weak']:.1f} %")
    if m["motif"][1]:                              # (Dissonant: die Reibung darf ein Motiv brechen, 90 %)
        finding("Generator", m["motif"][0] == m["motif"][1] or (st == 5 and m["motif"][0] * 10 >= m["motif"][1] * 9),
                f"{nm}: Motiv-Wiederholung in jedem Akkord-Riff" + (" (Dissonant: 90 %)" if st == 5 else ""), "%d von %d Riffs" % m["motif"])
    else: finding("Generator", True, f"{nm}: Motiv-Wiederholung (Info)", "keine Akkord-Tremolo-Riffs in diesem Stil")
    finding("Generator", m["phrase"][0] == m["phrase"][1] > 0, f"{nm}: Phrasenmuster (A A A B ...) in jedem Hauptteil", "%d von %d Teilen" % m["phrase"])
    finding("Generator", m["bounds"][0] == m["bounds"][1] > 0, f"{nm}: jede Teilgrenze hat einen Uebergang", "%d von %d Grenzen" % m["bounds"])
    finding("Generator", m["blast"] <= 50 if st == 0 else True, f"{nm}: Blast-Takte" + (" hoechstens 50 %" if st == 0 else " (Info)"),
            f"{m['blast']:.0f} %")
    finding("Generator", m["steps"] >= 60 or not m["nmel"], f"{nm}: Melodien meist in Sekundschritten",
            f"{m['steps']:.0f} %" if m["nmel"] else "keine Melodie-Riffs in diesem Stil")
    # v2.1: Form nach der Song-Analyse (FROST-1_Uebergabe: Kernauswahl 134 Songs)
    fs = form_metrics(gprobe(st, range(1, 31)), st)
    finding("Generator", 180 <= fs["len_med"] <= 480, f"{nm}: Songlaenge im Median 3 bis 8 min (echte Dauer; Analyse: Raw 5:31, Atmo 6:57)",
            f"{fs['len_med'] / 60:.1f} min ({fs['len_min'] / 60:.1f} bis {fs['len_max'] / 60:.1f}), {fs['parts']:.0f} Teile")
    finding("Generator", fs["direct"] >= 55, f"{nm}: Uebergaenge meist direkt (Analyse 69 bis 83 %)", f"{fs['direct']:.0f} %, Fills {fs['fills']:.0f} %")
    finding("Generator", fs["soft"] >= 55, f"{nm}: Intensitaet zwischen Nachbarteilen meist 0 oder 1 Stufe (Analyse 65 bis 70 %)", f"{fs['soft']:.0f} %")
    finding("Generator", fs["ret"][0] == fs["ret"][1] > 0, f"{nm}: Rueckkehr eines Riffs unveraendert (gleiche Phrasen)", "%d von %d" % fs["ret"])
    finding("Generator", fs["link"][0] == fs["link"][1] > 0, f"{nm}: Boegen aus zwei Teilen ohne Uebergang", "%d von %d" % fs["link"])
    # 0.5: nach der Pruefung der 0.4-Demos (B mit eigener Akkorddauer, Hoehepunkt als Ereignis, 12/24 Takte)
    nb, nbc, th, th_ok, fa, fa_ok, s3, s3_ok, nsong = 0, 0, 0, 0, 0, 0, 0, 0, 0
    for song in gprobe(st, range(1, 31)):
        nsong += 1
        R = {r["slot"]: r for r in song["riffs"]}; P = song["parts"]
        A, B = R.get(0), R.get(1)
        if A and B and A["kshow"] and B["kshow"] == A["kshow"] and B["ch"][:B["kshow"]] == A["ch"][:A["kshow"]]:
            nb += 1; nbc += sum(B["cd"][:B["kshow"]]) != sum(A["cd"][:A["kshow"]])
        for i, p in enumerate(P):
            if p["thin"]:
                th += 1; th_ok += i + 1 < len(P) and P[i + 1]["type"] == 5 and P[i + 1]["harm"] == 1 and p["trans"] in (0, 3)
            if p["fade"]:
                fa += 1; fa_ok += i + 1 == len(P) - 1 and P[-1]["type"] == 6 and p["trans"] == 0
            if p["nel"] == 3 and p["type"] in (1, 2, 3):
                s3 += 1; s3_ok += p["bars"] in (12, 24)
    finding("Generator", nb == 0 or nbc * 100 >= nb * (40 if st in (0, 1) else 0), f"{nm}: B auf dem Kern mit eigener Akkorddauer (doppelt oder halb)" + (" in mindestens 40 %" if st in (0, 1) else " (Info)"),
            f"{nbc} von {nb} Songs" if nb else "B spielt in diesem Stil eine andere Folge")
    finding("Generator", th_ok == th, f"{nm}: vor dem Hoehepunkt 2 Takte ausgeduennt, im Hoehepunkt die Gegenstimme", f"{th} von {nsong} Songs, {th_ok} richtig")
    finding("Generator", fa_ok == fa, f"{nm}: Schluss mit stufenweisem Abbau der Drums (vor dem Outro)", f"{fa} von {nsong} Songs, {fa_ok} richtig")
    finding("Generator", s3_ok == s3, f"{nm}: Hauptteile mit drei Durchlaeufen (12 oder 24 Takte)", f"{s3} Teile in {nsong} Songs, {s3_ok} richtig")
    # 0.5.1: der Stopp gezielt (nie zwischen Wiederholungen desselben Riffs, nie in einem Bogen), Laenge Achtel/Viertel/halber Takt
    stp = n_b = bad = 0; ln = Counter(); cx = 0
    for song in gprobe(st, range(1, 101)):
        P = song["parts"]
        for a, b in zip(P, P[1:]):
            n_b += 1
            if a["trans"] != 3: continue
            stp += 1; ln[a["slen"]] += 1; cx += b["type"] == 5
            bad += (a["riff"] == b["riff"] and b["type"] != 5) or b["link"] == 1 or a["feel"] == 0 or not 0 <= a["slen"] <= 2
    if st == 7:
        finding("Generator", stp == 0, f"{nm}: kein Stopp (ohne Drums)", f"{stp}")
    else:
        finding("Generator", bad == 0 and stp > 0, f"{nm}: Stopp nur vor einem anderen Riff oder dem Hoehepunkt, nie in einem Bogen",
                f"{stp} Stopps an {n_b} Grenzen ({100 * stp / max(n_b, 1):.1f} %), {cx} vor dem Hoehepunkt, {bad} falsch")
        finding("Generator", 1.0 <= 100 * stp / max(n_b, 1) <= 9.0 and (st != 1 or 100 * stp / max(n_b, 1) <= 4.5),
                f"{nm}: Stopps selten (1 bis 9 % der Grenzen" + ("; Atmospheric hoechstens 4,5 %)" if st == 1 else ")"), f"{100 * stp / max(n_b, 1):.1f} %")
        finding("Generator", len(ln) == 3, f"{nm}: Stopp-Laengen Achtel, Viertel, halber Takt kommen vor",
                f"Achtel {ln[0]}, Viertel {ln[1]}, halber Takt {ln[2]}")
    LENMED[st] = fs["len_med"]
finding("Generator", LENMED[1] >= 1.2 * LENMED[0], "Atmospheric deutlich laenger als Raw (Analyse: 6:57 gegen 5:31; 6/8-Takte echt gezaehlt)",
        f"{LENMED[1] / 60:.1f} gegen {LENMED[0] / 60:.1f} min")
# Bitgleich: derselbe Seed zweimal. 0.4-beta (2c809d1) dient als Vergleich fuer die Rechenlast
SK = f"{OUT}/sketch"
subprocess.run(["gcc", "-O2", "-w", "-DEN_HOST", "-Iapp/dsp", "-Ibase/include", "-o", SK, "tools/sketch.c", "app/dsp/frost.c", "-lm"], check=True)
def md5_render(exe, st, secs, seed, *extra):
    f = f"{OUT}/bit_{os.path.basename(exe)}_{st}_{seed}.wav"
    subprocess.run([exe, str(st), str(secs), f, str(seed), *extra], capture_output=True, check=True)
    h = hashlib.md5(open(f, "rb").read()).hexdigest(); os.remove(f); return h
same = [md5_render(SK, st, 60, 4242) == md5_render(SK, st, 60, 4242) for st in GSTY]
finding("Generator", all(same), "Gleicher Seed ergibt bitgleich gleiches Audio (60 s je Stil)", ", ".join(f"{STYLE_NM[s]} {'gleich' if ok else 'ANDERS'}" for s, ok in zip(GSTY, same)))
# (Rechenlast: tests/cost.py gegen tests/cost_ref.json)
# Stimmen (Schrei, Growl, Flüstern) solo: sie singen Phrasen mit Atempausen, sind gedoppelt (links und rechts nicht gleich)
# und setzen beim Drücken sofort ein (die erste Silbe auf dem nächsten 16tel)
VMUTE = [f"t=0 set={PI[p]}:0" for p in ("P_FXAUTO", "P_VMODE", "P_GLVL", "P_GLVL2", "P_LLVL", "P_BLVL", "P_DLVL", "P_ATMO", "P_WIND")]
for fx, nm in ((FXI["Whisper"], "Fluestern"),):
    f = f"{OUT}/vox_{fx}.wav"
    subprocess.run([SK, "0", "14", f, "666"] + VMUTE + [f"t=1 fxon={fx}"], capture_output=True, check=True)
    w = wave.open(f); x = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).reshape(-1, 2).astype(float) / 32768
    L, R = x[:, 0], x[:, 1]
    seg = L[int(SR * 2):int(SR * 13)]
    e = np.array([db(seg[k:k + 2205]) for k in range(0, len(seg) - 2205, 2205)])
    rest = float(np.mean(e < e.max() - 20))
    onset = next((k * 0.01 for k in range(200) if db(L[int(SR * (1 + k * 0.01)):int(SR * (1.01 + k * 0.01))]) > e.max() - 25), 9.9)
    rc = float(np.corrcoef(L[int(SR * 2):int(SR * 13)], R[int(SR * 2):int(SR * 13)])[0, 1])
    finding("Stimmen", 0.04 < rest < 0.6, f"{nm}: singt Phrasen mit Atempausen", f"{rest * 100:.0f} % der Zeit Pause")
    finding("Stimmen", rc < 0.9, f"{nm}: gedoppelt (links und rechts nicht gleich)", f"Korrelation {rc:.2f}")
    finding("Stimmen", onset < 0.25, f"{nm}: setzt beim Druecken sofort ein", f"nach {onset * 1000:.0f} ms")
# Speicherstände von 0.3.1-beta (Format 3) und 0.4-beta (Format 4, mit dem Generator-Schalter) laden; Setup 2 ohne Schalter
d, log = run("gen_saves", ["wait 3000", "expect migrate_v3 1", "expect migrate_v4 1", "expect migrate_v5 1", "expect migrate_v6 1", "expect migrate_matrix 1",
                           "expect exact08_store 1", "reboot", "wait 300", "tap HOME", "wait 600", "expect exact08_check 1", "tap SAVE", "wait 300",
                           "reboot", "wait 300", "tap HOME", "wait 600", "expect exact08_check 1", "tap GLO", "tap GLO", "wait 300", "shot setup2.png"])
finding("Generator", "FAIL" not in log, "Speicherstaende 0.3.1, 0.4, 0.6 (Format 5) und 0.8 (Format 6) laden; Matrix: alle Stilplaetze, volle Riffbank, Exact-Riffs, Favoriten",
        "ok" if "FAIL" not in log else log[log.find("FAIL"):][:200])

# Fixes vom 20.12.: eine gehaltene Taste über die FX-Seite; der Mood-Screen weckt, ohne das Tempo zu ändern
d, log = run("hold_fx", ["wait 3000", "key 5 down", "wait 400", "expect keynotes 1", "tap FX", "wait 200", "key 5 up", "wait 300",
                         "expect keynotes 0", "tap FX", "tap FX", "key 7 down", "wait 300", "press FX", "key 7 up", "release FX", "wait 200", "expect keynotes 0"])
finding("Bedienung", "FAIL" not in log, "Gehaltene Taste: Loslassen auf der FX-Seite beendet den Ton", "ok" if "FAIL" not in log else log[log.find("FAIL"):][:200])
d, log = run("wake_tempo", ["wait 1000", "expect tempo 190", "wait 11000", "expect view 2", "turn K1 3",
                            "wait 300", "expect view 0", "expect tempo 190"])
finding("Bedienung", "FAIL" not in log, "Mood-Screen: der erste Dreh weckt nur (Tempo bleibt)", "ok" if "FAIL" not in log else log[log.find("FAIL"):][:200])

# ------------------------------------------------------------------ 8 Bildschirme
shots = ["wait 3000", "shot song.png", "tap HOME", "shot album.png", "tap HOME", "wait 300", "shot pic.png", "tap HOME", "wait 300",
         "tap ENV", "shot gtr.png", "tap ENV", "shot gtr2.png", "tap ARP", "shot play.png", "tap LFO", "shot bass.png", "tap LFO", "shot tone.png",
         "tap ARP", "turn K1 2", "shot arr.png", "turn K1 -2", "tap SEQ", "shot drum.png", "tap SEQ", "shot drum2.png", "tap SEL", "shot mixer.png", "tap SEL", "shot mixer2.png", "tap SEL", "shot room.png", "tap GLO", "shot setup.png", "tap GLO",
         "shot setup2.png", "tap GLO", "shot guide.png", "tap FX", "shot fx.png", "tap FX", "shot vocals.png", "tap FX", "press HOME", "turn SELECT 3", "release HOME",
         "shot tempo.png", "turn ALGO 1", "shot prog.png", "wait 2000"]
d, log = run("screens", shots)
# Seiteninhalt (0.9.1: beim Entfernen des Rekorders fielen Mixer- und Vocals-Anzeige mit weg): die acht Fader des Mixers
# und die Zeile der Vocals-Seite müssen gezeichnet sein
def png_rgb(path):
    import zlib, struct
    b = open(path, "rb").read(); i = 8; w = h = 0; ct = 2; dat = b""
    while i < len(b):
        n, t = struct.unpack(">I4s", b[i:i + 8]); c = b[i + 8:i + 8 + n]; i += 12 + n
        if t == b"IHDR": w, h, _, ct = struct.unpack(">IIBB", c[:10])
        elif t == b"IDAT": dat += c
    bpp = 4 if ct == 6 else 3; raw = zlib.decompress(dat); st = w * bpp; out = np.zeros((h, st), np.int32); prev = np.zeros(st, np.int32)
    for y in range(h):
        f = raw[y * (st + 1)]; line = np.frombuffer(raw[y * (st + 1) + 1:(y + 1) * (st + 1)], np.uint8).astype(np.int32); cur = np.zeros(st, np.int32)
        for x in range(st):
            a_ = cur[x - bpp] if x >= bpp else 0; b_ = prev[x]; c_ = prev[x - bpp] if x >= bpp else 0
            if f == 0: v = 0
            elif f == 1: v = a_
            elif f == 2: v = b_
            elif f == 3: v = (a_ + b_) // 2
            else:
                pp = a_ + b_ - c_; pa, pb, pc = abs(pp - a_), abs(pp - b_), abs(pp - c_); v = a_ if pa <= pb and pa <= pc else (b_ if pb <= pc else c_)
            cur[x] = (line[x] + v) & 255
        out[y] = cur; prev = cur
    return out.reshape(h, w, bpp)[:, :, :3]
ok = True; det = []
try:
    m = png_rgb(f"{d}/mixer.png"); cols = 0
    for k in range(8):
        x = 4 + k * 29 + (4 if k >= 4 else 0) + 11; col = m[28 + 36:28 + 78, x]
        cols += int((col.max(axis=1) > 30).sum() > 10)
    det.append(f"Mixer: {cols} von 8 Fadern"); ok &= cols == 8
    v = png_rgb(f"{d}/vocals.png"); rows = (v[48:124, 4:120].max(axis=2) > 30).any(axis=1)
    g = int(rows[0]) + int((rows[1:] & ~rows[:-1]).sum())          # Textzeilen links: vier Werte und die gesungene Zeile ("-")
    det.append(f"Vocals: {g} Zeilen (soll 5)"); ok &= g == 5
except Exception as e:
    ok = False; det.append(str(e))
finding("Bildschirme", ok, "Mixer zeigt acht Fader, Vocals die Zeile darunter", ", ".join(det))

json.dump(FINDINGS, open(os.path.join(OUT, "findings.json"), "w"), ensure_ascii=False, indent=1)
json.dump([dict(i=r[0], name=r[1], timbre=r[2], fine=r[3], level=r[4], rest=r[5], rest_fine=r[6], rest_level=r[7]) for r in fx_res],
          open(os.path.join(OUT, "fx.json"), "w"), indent=1)
bad = [f for f in FINDINGS if not f["ok"]]
for f in FINDINGS:
    print(("OK   " if f["ok"] else "FAIL ") + f"[{f['area']}] {f['what']}: {f['detail']}")
print(f"\n{len(FINDINGS) - len(bad)} ok, {len(bad)} Befunde")
