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

def finding(area, ok, what, detail=""):
    FINDINGS.append({"area": area, "ok": bool(ok), "what": what, "detail": detail})

START = ["jack in", "wait 300", "tap HOME", "wait 500"]                              # Kopfhörer, den Splash wegtippen
PRELUDE = START + ["tap PLAY", "tap FX", "spin K2 -40", "tap FX", "wait 200"]      # PLAY, Auto-FX aus (vergleichbar)

def run(name, lines, prelude=True):
    d = os.path.join(OUT, name)
    os.makedirs(d, exist_ok=True)
    script = os.path.join(d, "script.txt")
    with open(script, "w") as f:
        f.write("\n".join((PRELUDE if prelude else []) + lines) + "\n")
    r = subprocess.run([HOST, script, d], capture_output=True, text=True, timeout=600)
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
UNIT = {6: "OK   Dive" in u, 7: "OK   Dissonanz" in u, 8: "OK   Harmonie" in u}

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

d, log = run("fxstop", ["wait 7000", "tap EDIT", "tap FX", "wav a.wav", "wait 1000", "tapkey 3", "wait 25000", "tapkey 3", "wait 3000"])
x = load(f"{d}/a.wav")
lv = [db(win(x, s, s + 1)) for s in (0.2, 3, 10, 20, 25)]
finding("Effekte", lv[3] < -50, "Effekt Stopp (eingerastet): klingt irgendwann ganz aus",
        "Pegel 0/3/10/20 s: " + ", ".join(f"{v:.0f}" for v in lv[:4]) + " dB")
t3 = first_time(x, -30, after=26.1)
finding("Effekte", t3 is not None and t3 - 26.0 < 2.0, "Stopp aus: Band setzt wieder ein", f"nach {t3 - 26.0:.2f} s" if t3 else "kommt nicht")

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
NAV = {"HOME": ["tap ENV", "tap HOME"], "ENV": ["tap ENV"], "SEL": ["tap SEL"], "LFO": ["tap LFO"], "SEQ": ["tap SEQ"]}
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
knob_effect("Hall 0 vs 100", "SEL", "K1", -100, 100, lambda a, b: sdist(a, b), 1.0)
knob_effect("Bass-Ausklang 20 vs 400 ms", "LFO", "K2", -400, 400, lambda a, b: sdist(a, b), 0.8)
knob_effect("Kick lang 20 vs 300 ms", "SEQ", "K3", -300, 300, lambda a, b: sdist(a, b), 0.8)
knob_effect("Drums 0 vs 100", "SEQ", "K1", -100, 100, lambda a, b: db(b) - db(a), 3.0)
knob_effect("Atmo 0 vs 100 (im Song)", "SEL", "K3", -100, 100, lambda a, b: sdist(a, b), 0.5)

# ------------------------------------------------------------------ 4 Effekte: einrasten (tippen), 4 s, wieder lösen
FXLINE = ["wait 6000", "tap EDIT", "PRE", "tap FX", "wav a.wav", "wait 3000", "KEY", "wait 4000", "KEY", "wait 4000"]
CALM = {0, 2}                 # Blast jetzt, Raserei: in einem ruhigen Teil prüfen (Raserei-Regler 25)
ONESHOT = {5: (3.0, 4.6), 10: (3.0, 5.6), 15: (3.0, 4.6)}   # Pick-Slide, Fill, Reverse: kurz
def fxl(key, calm):
    return [("wait 90" if l == "KEY" and key is None else f"tapkey {key}" if l == "KEY" else ("spin K2 -25" if calm else "wait 1") if l == "PRE" else l) for l in FXLINE]
ctrl_d, _ = run("fx_ctrl", fxl(None, False))
c = load(f"{ctrl_d}/a.wav")
calm_d, _ = run("fx_ctrl_calm", fxl(None, True))
cc = load(f"{calm_d}/a.wav")
NAMES = ["Blast jetzt", "Halftime", "Raserei", "Stopp", "Feedback", "Pick-Slide", "Dive", "Dissonanz", "Harmonie", "Palm Mute",
         "Fill", "Becken-Wand", "Tom-Ritual", "Glocke", "Tape-Stop", "Reverse", "Ewiger Hall", "Keller", "Zerfall", "Stutter",
         "Pumpen", "Gate", "Schrei", "Growl", "Fluestern", "Moenchschor", "Sturm"]
fx_res = []
for i, nm in enumerate(NAMES):
    d, log = run(f"fx{i:02d}", fxl(i, i in CALM))
    x = load(f"{d}/a.wav")
    ref = cc if i in CALM else c
    t0, t1 = ONESHOT.get(i, (3.2, 7))
    E, P, cE, cP = win(x, t0, t1), win(x, 8.5, 11), win(ref, t0, t1), win(ref, 8.5, 11)
    sd, fd, dl = sdist(cE, E), fdist(cE, E), db(E) - db(cE)
    rs, rf, rl = sdist(cP, P), fdist(cP, P), db(P) - db(cP)
    audible = sd > 1.0 or fd > 2.0 or abs(dl) > 1.5
    extra = ""
    if i in (15, 14):                               # Reverse, Tape-Stop: wie stark weicht das Signal vom Referenzlauf ab
        n = min(len(E), len(cE)); dd = db(E[:n] - cE[:n]) - db(cE[:n])
        audible = audible or dd > -6; extra = f", Abweichung {dd:+.0f} dB"
    if i == 19:                                     # Stutter: das Signal wiederholt sich in Sechzehnteln
        L = int(SR * 60 / 190 / 4); rc = np.corrcoef(E[:-L], E[L:])[0, 1]
        audible = audible or rc > 0.6; extra = f", Wiederholung {rc:.2f}"
    if i in (6, 7, 8):                              # Dive, Dissonanz, Harmonie: Tonhöhe, im Einzeltest geprüft
        audible = audible or UNIT.get(i, False); extra = ", Einzeltest " + ("ok" if UNIT.get(i) else "FEHLT")
    back = rs < 1.0 and rf < 2.5 and abs(rl) < 1.5
    fx_res.append((i, nm, sd, fd, dl, rs, rf, rl))
    finding("Effekte", audible, f"{nm}: deutlich hoerbar", f"Klangfarbe {sd:.1f} / fein {fd:.1f} dB, Pegel {dl:+.1f} dB{extra}")
    finding("Effekte", back, f"{nm}: nach dem Loesen wieder normal", f"Rest: {rs:.1f} / fein {rf:.1f} dB, Pegel {rl:+.1f} dB")

# Halten statt tippen: nur solange gedrückt
d, log = run("fx_hold", ["wait 6000", "tap EDIT", "tap FX", "wav a.wav", "wait 2000", "key 19 down", "wait 2000", "key 19 up", "wait 5000"])
x = load(f"{d}/a.wav")
finding("Effekte", sdist(win(c, 4.5, 6.5), win(x, 4.5, 6.5)) < 1.0, "Effekt gehalten (Stutter): endet mit dem Loslassen",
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

# ------------------------------------------------------------------ 6 Rekorder, Speichern, Neustart
d, log = run("recorder", ["wait 6000", "tap ARP", "tap REC", "key 11 down", "wait 9000", "key 11 up", "key 12 down", "wait 300", "key 12 up",
                          "wait 2000", "expect own0 4", "reboot", "wait 2000", "expect own0 4"])
finding("Rekorder", "FAIL" not in log, "REC nimmt 4 Takte auf und behaelt sie nach Neustart", "ok" if "FAIL" not in log else log[-200:])
d, log = run("rec_empty", ["wait 6000", "tap REC", "wait 8000", "expect own0 0", "shot msg.png"])
finding("Rekorder", "FAIL" not in log, "REC ohne Tasten: kein leeres Riff gespeichert", "ok" if "FAIL" not in log else log[-160:])
# Auto-FX hoch: Stimmen und Chor dürfen nie stehen bleiben (auch über Stilwechsel)
lines = START + ["tap PLAY", "wait 2000", "tap FX", "spin K2 100"]
for k in range(7):          # sieben Wechsel: zurück bei Raw (die Nachtwache hat ihren eigenen Chor)
    lines += ["wait 22000", "turn PRESET 1 150"]
lines += ["spin K2 -100", "tap FX", "wait 12000", "expect vox 0", "expect choir 0", "wav a.wav", "wait 4000"]
d, log = run("autofx_long", lines, prelude=False)
finding("Effekte", "FAIL" not in log, "Auto-FX 100, 154 s, sieben Stilwechsel: danach keine haengende Stimme, kein haengender Chor",
        "ok" if "FAIL" not in log else log[log.find("FAIL"):][:160])
# von Hand: Schrei und Growl eingerastet, beide wieder gelöst
d, log = run("vox_manual", ["wait 6000", "tap FX", "tapkey 22", "wait 1500", "tapkey 23", "wait 1500", "tapkey 23", "wait 300", "tapkey 22", "wait 3000",
                            "expect vox 0", "tapkey 25", "wait 2000", "tapkey 25", "wait 8000", "expect choir 0"])
finding("Effekte", "FAIL" not in log, "Schrei + Growl eingerastet und geloest, Chor an und aus: nichts haengt", "ok" if "FAIL" not in log else log[log.find("FAIL"):][:160])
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
d, log = run("page_reset", ["tap SEQ", "spin K1 -30", "wait 200", "expect dlvl 40", "tap ENV", "spin K1 20", "wait 200", "expect gain 90",
                            "press ENV", "wait 1700", "release ENV", "wait 200", "expect gain 70", "expect dlvl 40", "shot page_reset.png",
                            "press SEQ", "wait 600", "release SEQ", "wait 200", "expect dlvl 40",
                            "press SEQ", "wait 1700", "release SEQ", "wait 200", "expect dlvl 70", "expect dirty 1"])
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
# D4: der Rekorder schreibt nicht mitten im Spiel in den Flash, sondern erst 3 s danach (oder im Stopp)
d, log = run("rec_deferred", ["wait 6000", "expect store_writes 0", "tap ARP", "tap REC", "key 11 down", "wait 6500", "expect own0 4",
                              "expect store_writes 0", "key 11 up", "wait 3000", "expect store_writes 1"])
finding("Rekorder", "FAIL" not in log, "Rekorder: speichert nicht sofort im Spiel, sondern 3 s spaeter", "ok" if "FAIL" not in log else log[log.find("FAIL"):][:160])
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

# ------------------------------------------------------------------ 8 Bildschirme
shots = ["wait 3000", "shot song.png", "tap HOME", "shot album.png", "tap HOME", "wait 300", "shot pic.png", "tap HOME", "wait 300",
         "tap ENV", "shot gtr.png", "tap ENV", "shot gtr2.png", "tap ARP", "shot play.png", "tap ARP", "shot rec.png", "tap LFO", "shot bass.png", "tap LFO", "shot tone.png",
         "tap ARP", "turn K1 2", "shot arr.png", "turn K1 -2", "tap SEQ", "shot drum.png", "tap SEQ", "shot drum2.png", "tap SEL", "shot room.png", "tap GLO", "shot setup.png", "tap GLO",
         "shot setup2.png", "tap GLO", "shot guide.png", "tap FX", "shot fx.png", "tap FX", "press HOME", "turn SELECT 3", "release HOME",
         "shot tempo.png", "turn ALGO 1", "shot prog.png", "wait 2000"]
d, log = run("screens", shots)

json.dump(FINDINGS, open(os.path.join(OUT, "findings.json"), "w"), ensure_ascii=False, indent=1)
json.dump([dict(i=r[0], name=r[1], timbre=r[2], fine=r[3], level=r[4], rest=r[5], rest_fine=r[6], rest_level=r[7]) for r in fx_res],
          open(os.path.join(OUT, "fx.json"), "w"), indent=1)
bad = [f for f in FINDINGS if not f["ok"]]
for f in FINDINGS:
    print(("OK   " if f["ok"] else "FAIL ") + f"[{f['area']}] {f['what']}: {f['detail']}")
print(f"\n{len(FINDINGS) - len(bad)} ok, {len(bad)} Befunde")
