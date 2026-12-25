# FROST-1: notes for developers

The code comments are in German. This page is the map: where a key press goes, how a song is made, what must not change.

## From a key press to sound

1. **Platform** (`base/`, fm1-base): reads buttons, keys and knobs, calls `app_frame()` in the main loop and `app_render()` in the audio interrupt (256 frames at 44.1 kHz).
2. **User interface** (`app/ui.c`): `input()` handles buttons and knobs, `keys_input()` the 27 keys, `draw()` the screen. It never touches the engine directly. It sets values with `en_set()` and posts commands such as `en_new_song()`.
3. **Engine** (`app/dsp/frost.c`): `render_blk()` copies the values once per block, runs the commands (`do_cmds()`), then the clock. `on_step()` runs on every 16th note: parts, drums, bass, pads. `guitars_pick()` strikes the strings.
4. **Second core**: calculates the guitars (`gtr_job()`), one block later. If it fails, the first core does it.
5. **Storage** (`app/project.c`): two objects in flash, settings (`project_t`, format 7) and album (`riffs_t`).

## How a song is made

`song_start(seed)` calls `compose_v2()`: song form, chord progression, plan of the four riffs, phrases, transitions. The riffs follow in small steps, one per audio block. The musical values of each style are in `app/dsp/style_tab.h`, the recipes in `en_style_recipe()`, the progressions in the `PR_*` tables.

A song depends on its seed, its style, the song form and these values: Chaos, Lead, Fills, Scale, Force min, Key, Tuning and the progression. `fav_ext_t` in `app/app.h` stores them with every song in the album.

## What must not change

Songs in people's albums must sound the same after an update.

- **Never change how an existing song form builds a song.** Add a new one: raise `EN_FORM_NOW`, ask for `form_ver >= N`, leave the old path alone.
- **Do not add, remove or reorder random numbers** (`crand()`, `frand()`, `vtrand()`) on the path of an old form. Each one shifts all that follow.
- **The seed also decides title, logo and whispered lines.** The word lists in `en_title()` are frozen.
- **Storage format 7 stays readable.** Parameters are stored by number, so new ones go to the end of the `P_*` list. `P_OWN`, `P_RECLEN` and `P_CLICK` have no effect and keep their place.

`tests/unit.c` checks the parts and riffs of old songs against checksums. For a change in the sound engine, also compare the audio of old and new builds.

## Tests

`sh tests/run_tests.sh` runs everything, no device needed. It takes about 15 minutes.

| File | What it checks |
|---|---|
| `tests/unit.c` | The engine: harmony, song forms, effects, every fix of 1.0 |
| `tests/bedienung.py` | Buttons, album, song changes. Storage is read back in a new process |
| `tests/fuzz.c`, `tests/monkey.py` | Random use, the engine with AddressSanitizer and UBSan |
| `tests/audit.py` | The sound as WAV: level, silence, clipping, effects |
| `tests/cost.py` | CPU load against `cost_ref.json`, needs Valgrind |

The simulator's `reboot` keeps part of the memory. To test storage, use `flash_dump` and `flash_load` with a new process.

## Release

*Actions* → *FROST-1* → *Run workflow* with a version such as `1.0`. A suffix such as `-rc1` makes it a pre-release. The release contains the signed package and a ZIP with the full source including the platform, built by `tools/source_zip.sh`. The version of fm1-base is pinned in `tools/get_base.sh`.

**Package identity:** every release identifies itself as `FM-1_6600XYZZ`: X.Y in two digits, Z in two digits (1.0.1 is `FM-1_66001001`). The Firmware Hub refuses a release whose number belongs to another firmware, and then offers an old version. `FM-1_6601....` belongs to J6. X and Y must stay below 10. `tests/identity.py` checks this before a release is published. Before you change the numbering, check the new number at https://thefirmwarehub.com/submit/#check.
