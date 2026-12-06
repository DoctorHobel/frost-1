# FROST-1 (BETA)

**Ein Black-Metal-Generator für das M-VAVE FM-1.** Riffs, Drums, Bass und Atmosphäre spielen von selbst, Song für Song, in sieben Stilen: Raw, Atmosphärisch, Depressiv, Symphonisch, Blackgaze, Dissonant und Dungeon-Synth-Zwischenspiele (War ist vorerst abgeschaltet). Dazu Tremolo-Halten (die Tasten spielen, das Gerät macht die Anschläge), Riff-Rekorder, Arrangeur, 27 Effekte, Album- und Bildmodus.

![FROST-1 auf dem FM-1](docs/img/screen-song.png)

> **Beta.** FROST-1 ist in Entwicklung. Nutzung auf eigenes Risiko. Die Original-Firmware von M-VAVE lässt sich jederzeit zurückspielen.
>
> Inoffiziell. Nicht verbunden mit M-VAVE oder JieLi und nicht von ihnen unterstützt.

## Firmware holen

- **Testbuilds:** Reiter *Actions* → Workflow *FROST-1 BETA* → letzter erfolgreicher Lauf → Artefakt *packages*. Darin `FROST-1-BETA.fwsc`.
- **Vorab-Versionen:** Reiter *Releases*, z. B. `v0.1-beta`.

Installation: mit dem Web-Installer von fm1-base in Chrome oder Edge über USB.

## Selbst bauen

```sh
./build.sh            # Gerät: app/build/frost.fwsc (braucht JieLis Linux-Toolchain und das AC79-SDK)
./build.sh --host     # Host-Simulator, ohne JieLi
sh tests/run_tests.sh # Tests im Host-Simulator
```

`tools/get_base.sh` holt die Plattform fm1-base in der getesteten Version nach `base/` und wendet `patches/` an. Auf GitHub baut der Workflow `.github/workflows/build.yml` alles automatisch.

## Aufbau

| Ordner | Inhalt |
|---|---|
| `app/` | FROST-1: Klang-Engine und Generator (`app/dsp/`), Oberfläche, Speichern |
| `tests/` | Tests im Host-Simulator |
| `tools/` | Plattform holen, Hörproben als WAV (`sketch.c`), Browser-Emulator |
| `patches/` | Kleine Änderungen an fm1-base (MPL-2.0, hier offengelegt) |

## Lizenz und Credits

FROST-1 steht unter der **Mozilla Public License 2.0** (`LICENSE`). Copyright (C) 2026 Jaroslaw Kollar.

Gebaut auf:

- **fm1-base** von Charles Vestal, MPL-2.0: https://github.com/charlesvestal/fm1-base. Darin Code von Leo Kuroshita, Kerem Kilic, Henri David, Chris Farrell und anderen; siehe `LICENSING.md` und `CREDITS.md` von fm1-base.
- **felucca-bsp** von Leo Kuroshita (Hügelton Instruments), MPL-2.0: https://github.com/hugelton/felucca-bsp
- **ZENITH-1**: Vorbild für Aufbau und Bedienung. Von dort übernommen: `build.sh` (Charles Vestal) und `tools/emu_shim/`.
- **Freeverb** von Jezar at Dreampoint (gemeinfrei): die Verzögerungszeiten des Halls.
- Gebaut auf GitHub mit dem gemeinsamen FM-1-Builder **fm1-build** (zvenson).

Die Firmware enthält weder Code von M-VAVE noch das JieLi-SDK. Die nötigen SDK-Dateien liest der Build aus dem SDK (Apache-2.0).
