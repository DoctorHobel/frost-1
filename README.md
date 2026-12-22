# FROST-1

**A black metal generator for the M-VAVE FM-1.** Riffs, drums, bass and atmosphere play by themselves, song after song, in seven styles: Raw, Atmospheric, Depressive, Symphonic, Blackgaze, Dissonant and Nightwatch (dungeon synth interludes). Plus tremolo hold (you hold the keys, the device does the picking), arranger, vocals, mixer, 19 effects, album and mood screen. No MIDI: the FM-1 shows up as a MIDI device on a computer only for installing.

![FROST-1 on the FM-1](docs/img/screen-song.png)

> Free and without warranty: install at your own risk. The original M-VAVE firmware can be restored at any time.
>
> **Before you install:** saving in FROST-1 can replace projects that other firmwares saved on the FM-1. Going back to the original firmware does not bring them back.
>
> **Tested on newer FM-1 units only** (M-VAVE logo below the display, flash chip UC25HQ80). Older units have not been tested.
>
> Unofficial. Not affiliated with, endorsed or supported by M-VAVE or JieLi.

## Get the firmware

- **Install page:** https://doctorhobel.github.io/frost-1/install/ (Chrome or Edge, FM-1 over USB).
- **Manual:** [English](docs/FROST-1-Manual-EN.pdf)
- **Releases:** *Releases* tab.
- **Test builds:** *Actions* tab → workflow *FROST-1* → latest successful run → artifact *packages*, containing `FROST-1-TEST.fwsc`.

## Saved projects

FROST-1 carries over its own saves from earlier versions: styles, settings and album. Songs in the album keep their form. Songs stored since 1.0 also bring back their key, scale, progression, Chaos, Lead and Fills. It does not read projects saved by other firmwares, and saving in FROST-1 may replace them.

**Note for earlier beta users:** the riff recorder was removed in 0.9.1. Riffs you recorded in earlier betas are no longer played by the generator. Seven of the eight slots stay unchanged in the device memory. The eighth holds the extra values of the album once you store a song in 1.0.

## Build it yourself

```sh
./build.sh            # device: app/build/frost.fwsc (needs JieLi's Linux toolchain and the AC79 SDK)
./build.sh --host     # host simulator, without JieLi
sh tests/run_tests.sh # tests in the host simulator
```

New to the code? Start with [docs/DEVELOPER.md](docs/DEVELOPER.md).

`tools/get_base.sh` fetches the fm1-base platform in the tested version into `base/` and applies `patches/`. On GitHub, the workflow `.github/workflows/build.yml` builds everything automatically.

## Layout

| Folder | Contents |
|---|---|
| `app/` | FROST-1: sound engine and generator (`app/dsp/`), user interface, storage |
| `tests/` | Tests in the host simulator |
| `tools/` | Fetch the platform, render audio as WAV (`sketch.c`), browser emulator |
| `patches/` | Small changes to fm1-base (MPL-2.0, published here), two of them fixes from later fm1-base versions |
| `docs/` | Manual, developer notes (`DEVELOPER.md`), pictures |

## License and credits

FROST-1 is licensed under the **Mozilla Public License 2.0** (`LICENSE`). Copyright (C) 2026 DoctorHobel.

The mood figures (`art/moods/`) were made with Adobe Firefly.

Built on:

- **fm1-base** by Charles Vestal, MPL-2.0: https://github.com/charlesvestal/fm1-base. It contains code by Leo Kuroshita, Kerem Kilic, Henri David, Chris Farrell and others; see `LICENSING.md` and `CREDITS.md` of fm1-base.
- **felucca-bsp** by Leo Kuroshita (Hügelton Instruments), MPL-2.0: https://github.com/hugelton/felucca-bsp
- **ZENITH-1**: model for structure and controls. Taken from it: `build.sh` (Charles Vestal) and `tools/emu_shim/`.
- **Freeverb** by Jezar at Dreampoint (public domain): the reverb delay times.
- **klattsch** by Tony Gies, MIT (`LICENSES/MIT-klattsch.txt`): the phoneme table for the whispered words (`app/dsp/vox_speech.h`), after D. H. Klatt (1980), and its timing rules.
- Built on GitHub with the shared FM-1 builder **fm1-build** (zvenson).

The firmware contains neither M-VAVE code nor the JieLi SDK. The build reads the required SDK files from the SDK (Apache-2.0).
