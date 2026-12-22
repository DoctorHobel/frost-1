/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 DoctorHobel (FROST-1) */
/* FROST-1: die Engine. Ein Black-Metal-Generator, der von selbst spielt.
 *
 *   GITARREN   zwei Rhythmusgitarren (L/R, doppelt eingespielt) aus je drei Karplus-Strong-Saiten, Tremolo-Picking,
 *              Verstärker (Tight-Boost, drei Stufen, Sag) und 4x12-Box; eine Lead-Gitarre mit einer Saite
 *   BASS       kurz und perkussiv, Filter öffnet beim Anschlag
 *   DRUMS      Kick, Snare, Ride, Hi-Hat, Crash, Toms; Blast, Skank, D-Beat, Double-Bass, Halftime, Midtempo
 *   ATMO       Synthfläche, Mönchschor (Formant), Glocke (FM), Wind
 *   STIMMEN    Schrei, Growl, Flüstern (Formantsynthese)
 *   RAUM       Hall (Freeverb-artig), KVLT (Band, Bittiefe, Rauschen, Breite), Limiter
 *
 * Der Generator baut Songs aus Teilen (Intro, Riff A..D, Bridge, Höhepunkt, Outro); jeder Song hat einen Seed. Nach dem
 * Song kommt der nächste (Reise). Die Tasten übernehmen die Gitarren (Tremolo-Halten), spielen die Lead oder
 * wählen den nächsten Teil (Arrangeur).
 *
 * Threads: en_render() läuft im Audio-Interrupt. Die Oberfläche schreibt Parameter (en_set) und schickt Befehle über
 * einen Ring; die Zustände für den Bildschirm unten schreibt nur der Render. Nur float, kein libm: fastmath.h. */
#pragma once
#include <stdint.h>

#define EN_SR 44100.0f

/* Parameter (Bereiche: en_param_info) */
enum {
    P_STYLE,                                   /* der Stil (setzt sein Rezept) */
    P_TEMPO, P_RAGE, P_KVLT, P_CHAOS,          /* Song-Seite */
    P_SCALE, P_ROOT, P_TUNING, P_MINOR,        /* Tonmaterial: Skala, Grundton, Stimmung (E D C B), Moll-Zwang */
    P_GAIN, P_CHAR, P_TREM, P_DOUBLE,          /* Gitarren: Gain, Charakter (dünn .. voll), Tremolo-Raster, Doppelung */
    P_GLVL, P_LEAD, P_LLVL, P_LOCT,            /* Gitarren 2: Pegel, Lead-Häufigkeit, Lead-Pegel, Lead-Oktave */
    P_BLVL, P_BDEC, P_BCUT, P_BENV,            /* Bass */
    P_DLVL, P_KTUNE, P_KDEC, P_KCLICK,         /* Drums: Pegel, Kick */
    P_SNARE, P_CYM, P_FILLS, P_HUMAN,          /* Drums 2: Snare-Ton, Becken, Fills, Humanize */
    P_REV, P_SIZE, P_ATMO, P_WIND,             /* Raum und Atmo */
    P_KEYS, P_VOICING, P_KRATE, P_OWN,         /* Spielen: Tasten-Modus, Voicing, Raster beim Halten; P_OWN seit 0.9.1 ohne Wirkung (Platz im Speicher) */
    P_RECLEN,                                  /* (bis 0.9 Riff-Rekorder: Länge; seit 0.9.1 ohne Wirkung, Platz im Speicher) */
    P_FXLVL, P_FXAUTO, P_VOX, P_FXREV,         /* Effekte: Pegel, Auto-FX, Stimmen-Pegel, Effekt-Hall */
    P_JOURNEY,                                 /* Reise: Aus (Song wiederholt), Bleiben, Manchmal, Oft */
    P_SPEAKER,                                 /* Lautsprecher-Modus: Auto, Aus, An */
    P_SLEEP,                                   /* Nachtwache: Ausblenden nach 0, 30, 60, 90 min */
    P_SWITCH,                                  /* ein vorgemerkter Wechsel kommt: 0 am Taktende, 1 nach 4 Takten, 2 am Teilende */
    P_CMASK,                                   /* die Custom-Skala: Bit n = Halbton n über dem Grundton (12 Bit, je Stil) */
    P_PROG,                                    /* die Akkordfolge (ALGORITHM): 0 Auto (je Riff gewürfelt), 1..n eine Folge des Stils */
    P_GLVL2,                                   /* Mixer (seit Format 6): Pegel der Gitarre 2 (rechts); P_GLVL ist Gitarre 1 (links) */
    P_VMODE, P_VRATE, P_VDENS, P_VTEXT,        /* Vocals: Stimme (Aus, Whisper; bis 0.8 auch Growl, Wechsel), Tempo (Sync, 50, 100, 150 %),
                                                  Dichte (selten, normal, viel, immer), Text (Titel, Titel + Zeilen, Zeilen) */
    P_ACCENT,                                  /* (seit Format 7) Akzente: Aus, Leicht (30 %), An (60 %), je Stil */
    P_POOL,                                    /* Auto pool: woraus Auto-FX wählt: Alle, Band, Klang (Klang, Raum, Stimmen) */
    P_OUTLVL,                                  /* Ausgang: 0, -6, -12 dB nach dem Limiter (Gerät) */
    P_CLICK,                                   /* (0.9 Click beim Aufnehmen; seit 0.9.1 ohne Wirkung, Platz im Speicher) */
    P_NPARAMS
};
typedef struct {
    const char *name;
    int16_t lo, hi, def;
} en_param_t;
const en_param_t *en_param_info(int i);
void en_param_text(int i, int v, char *buf);   /* der Wert, wie der Bildschirm ihn zeigt (12 Bytes) */

/* die Effekt-Tasten (0.9): Taste k (F3 + k) -> Effekt, -1 frei. Weiß = Band (F3..E4 Drums und Rhythmus, F4..C5 Gitarre),
 * schwarz = Klang, Raum, Stimmen (F#3..D#4, F#4..A#4); G#4, C#5 und D5..G5 frei. Die Tabelle ist unabhängig von der
 * Effekt-Nummer: neue Effekte kommen auf freie Tasten, nichts rückt nach. */
#define EN_FX_KEYS 27
extern const int8_t EN_FX_KEY[EN_FX_KEYS];
/* Tasten-Modi (P_KEYS) */
enum { KEYS_HOLD, KEYS_LEAD, KEYS_ARR, KEYS_SCALE, KEYS_N };   /* Skala: Tasten schalten Skalentöne (Custom) */
/* Voicings beim Halten (P_VOICING) */
enum { VO_POWER, VO_MINOR, VO_OPEN, VO_EXACT, VO_N };

/* Stile (P_STYLE) */
#define EN_NSTYLES 8
enum { ST_RAW, ST_ATMO, ST_DSBM, ST_SYMPH, ST_GAZE, ST_ORTHO, ST_WAR, ST_NIGHT };
#define EN_STYLE_ON(s) ((s) != ST_WAR)                /* War ist vorerst abgeschaltet (Rezept und Riffs bleiben, nicht wählbar) */
extern const char *const EN_STYLE_NAME[EN_NSTYLES];
extern const char *const EN_STYLE_SHORT[EN_NSTYLES];
void en_style_recipe(int style, int16_t *par);   /* die Werte eines Stils (Rezept) in par[P_NPARAMS] */

/* Skalen (P_SCALE) */
#define EN_NSCALES 10
#define SC_CUSTOM 9                                /* die eigene Skala: P_CMASK */
extern const char *const EN_SCALE_NAME[EN_NSCALES];
uint16_t en_scale_mask(int scale);           /* Bit n: Halbton n über dem Grundton gehört zur Skala (Custom: P_CMASK) */
int en_low_note(int tuning, int pc);           /* der tiefste Ton der Gitarre (MIDI) bei dieser Stimmung und Tonart (0.9: Tuning ohne Wirkung?) */
int en_prog_count(int style);                  /* wie viele Akkordfolgen der Stil hat (P_PROG: 0 Auto, 1..n) */
/* die Folge v (P_PROG) des Stils als Akkordnamen auf dem Grundton root (Tonklasse), z. B. "Em Fm Em Dm" (Auto: "Auto");
 * Dur/Moll aus Skalenmaske und Moll-Zwang, wie die Engine sie spielt */
void en_prog_text(int style, int v, uint16_t mask, int minor, int root, char *buf, int n);
int en_chord_quality(int rel);                 /* der Akkord auf der Stufe rel (Halbtöne über der Tonart): 0 Moll, 1 Dur, 2 vermindert, 3 Powerchord */
/* einen Ton der Custom-Skala schalten (pc 0..11 über dem Grundton): 0 ok, 1 der Grundton bleibt, 2 mindestens 3 Töne */
int en_scale_toggle(uint16_t mask, int pc, uint16_t *out);
int en_popcount12(uint16_t m);

/* Songteile */
enum { PT_INTRO, PT_A, PT_B, PT_C, PT_BRIDGE, PT_CLIMAX, PT_OUTRO, PT_N };
extern const char *const EN_PART_NAME[PT_N];
extern const char *const EN_PART_SHORT[PT_N];
/* Drum-Feels */
enum { FE_NONE, FE_BLAST, FE_SKANK, FE_DBEAT, FE_DOUBLE, FE_HALF, FE_MID, FE_N };
extern const char *const EN_FEEL_NAME[FE_N];

/* Effekte (FX-Menü: eine Taste je Effekt) */
#define EN_NFX 21
extern const char *const EN_FX_NAME[EN_NFX];
extern const char *const EN_FX_SHORT[EN_NFX];

/* Befehle (Oberfläche -> Render) */
void en_init(void);
void en_set(int p, int v);
int en_get(int p);
void en_play(int on);                          /* spielt / ruht (Hall klingt aus) */
void en_new_song(uint32_t seed);               /* ein neuer Song (seed 0: gewürfelt) in der Songform von heute */
/* die Songform: 0 bis 0.8, 1 seit 0.9 (Aufbau je Stil), 2 seit 1.0 (derselbe Aufbau; Auto-FX auf der Eins, in Nightwatch
 * keine stummen Schlagzeug-Effekte). Favoriten merken sie und klingen wie an dem Tag, an dem sie gespeichert wurden. */
#define EN_FORM_NOW 2
void en_new_song_form(uint32_t seed, int form); /* ein Song in einer bestimmten Songform (alte Favoriten: 0) */
void en_new_song_key(uint32_t seed, int form, int key_off);   /* dazu die Tonart der Reise (Halbtöne über P_ROOT) */
void en_entropy(uint32_t t);                   /* ein Zeitpunkt von außen (Tastendruck): würfelt die nächsten Songs */
void en_next_part(void);                       /* der nächste Teil, am Taktende */
void en_part_req(int part);                    /* Arrangeur: dieser Teil als nächstes, am Taktende */
void en_bann(int on);                          /* Bann: der Teil, der spielt, wiederholt sich endlos */
void en_key(int note, int on);                 /* eine Taste (MIDI-Note der Taste) gedrückt / losgelassen */
void en_keys_off(void);
void en_fx(int i, int on);                     /* Effekt i an (1) / aus (0) / einmal (2: läuft zu Ende, dann von selbst aus) */
int en_fx_once(int i);                         /* 1: ein Effekt, der beim Antippen einmal klingt (Fill, Bell, Pick slide) */
int en_fx_silent(int i);                       /* 1: der Effekt spielt nur Schlagzeug, und dessen Regler steht auf 0 */
int en_rage_step(int v);                       /* Frenzy: die Stufe 0..4 zu einem Wert 0..100 */
void en_fx_off(void);
void en_vocals(int on);                       /* Vocal-Ebene (Demo): Whisper singt in den Hauptteilen */
void en_out(int headphones);                   /* 0 Lautsprecher, 1 Kopfhörer */
/* vorgemerkter Wechsel: Werte vormerken (stage), dann scharf schalten. Am Wechselpunkt (P_SWITCH) übernimmt die Engine
 * sie und beginnt auf der Eins einen neuen Song; ohne Wiedergabe sofort. cancel verwirft alles Vorgemerkte. */
void en_stage(int p, int v);
void en_switch(void);
void en_switch_cancel(void);
void en_panic(void);

/* eigene Riffs (vom Rekorder): je Riff 64 Schritte (4 Takte zu 16), je Schritt 3 Saiten (MIDI, -1 aus) */
#define EN_NOWN 8
#define EN_RIFF_STEPS 64
typedef struct {
    uint8_t bars;                              /* 0 leer, sonst 2 oder 4 */
    uint8_t rsv;
    int8_t n[EN_RIFF_STEPS][3];
} en_riff_t;
extern en_riff_t en_own[EN_NOWN];              /* Riffs aus dem Rekorder bis 0.9: nur geladen und unverändert wieder gespeichert */

/* der Render (Audio-Interrupt): n Stereo-Frames, 24 Bit in int32; gain Q12 (MASTER) */
void en_render(int32_t *out_lr, uint32_t n, uint32_t gain_q12);

/* Zustand für den Bildschirm (schreibt nur der Render) */
typedef struct {
    uint32_t seed;                             /* der Song */
    uint32_t song_no;                          /* Songs seit dem Start */
    uint8_t nparts, part_i;                    /* Anzahl Teile, der Teil jetzt */
    uint8_t part_type[16], part_bars[16], part_feel[16];
    uint8_t part_next;                         /* angefordert (Arrangeur), 0xFF keiner */
    uint16_t bar_in_part;                      /* Takt im Teil */
    float beat_frac;                           /* 0..1 im Takt */
    uint8_t feel;                              /* Drum-Feel jetzt (mit Raserei, FX) */
    uint8_t chord_root[4];                     /* Grundtöne (0..11, relativ zur Tonart) des Riffs jetzt */
    uint8_t chord_n;
    uint8_t chord_i;                           /* der Akkord jetzt */
    uint8_t playing, stopping, bann;   /* stopping: der Takt wird zu Ende gespielt */
    uint8_t keys_own;                          /* die Tasten haben die Gitarren */
    uint8_t lead_on;
    float out_level, kick_glow, snare_glow, crash_glow, gtr_glow;
    float rage_now;                            /* Raserei 0..1, wie sie wirkt */
    uint32_t fx_on;                            /* Effekte, die klingen (Bits) */
    float bpm;
    char title[32];                            /* der Songtitel */
    uint32_t sheds;                            /* CPU-Überlast: Effekte abgeworfen */
    uint8_t asleep;                            /* Nachtwache: ausgeblendet */
    uint32_t steps;                            /* 16tel seit dem Start (Tests) */
    float lim_gr;                              /* Limiter jetzt (1 = nichts) */
    uint8_t vox_on, choir_on;                  /* eine Stimme / der Chor klingt (Tests) */
    char vox_text[32];                         /* die Zeile, die die Vocal-Ebene zuletzt begonnen hat */
    uint8_t mix_lvl[8];                        /* Mixer: Pegel je Kanal (0..255): Drums, Bass, Gitarre 1, Gitarre 2, Lead, Vocals, Atmo, FX */
    uint8_t blen, meter;                       /* 16tel im Takt, Taktart (0 4/4, 1 3/4, 2 6/8, 3 7/8) */
    uint8_t sw_armed;                          /* ein Wechsel ist vorgemerkt */
    uint8_t key_off;                           /* die Reise hat die Tonart verschoben: Halbtöne über P_ROOT (0 = Grundtonart) */
    uint8_t song_style;                        /* der Stil des Songs (der Titel: en_title aus seed und song_style) */
    uint16_t sw_left;                          /* 16tel bis zum Wechsel */
    uint16_t sw_count;                         /* Wechsel seit dem Start (die Oberfläche übernimmt die Werte) */
    uint8_t el_i;                              /* v2: der Riff-Durchlauf im Teil (Phrase: A A A B ...) */
    uint8_t part_int[16], part_trans[16];      /* v2: Intensität 1..5 und Übergang am Ende je Teil */
    uint8_t form;                              /* die Songform des Songs (EN_FORM_NOW oder älter) */
    uint8_t cs_chaos, cs_lead, cs_fills;       /* die Werte, mit denen der Song gebaut ist (die Regler wirken ab dem nächsten) */
} en_state_t;
extern volatile en_state_t en_st;

/* für den Titel- und Logo-Generator: ein Titel aus dem Seed */
void en_title(uint32_t seed, int style, char *buf, int n);
/* das Drum-Raster eines Feels in einer Taktart (Bits = 16tel), wie die Engine es spielt */
void en_drum_rows(int feel, int meter, uint16_t *kick, uint16_t *snare, uint16_t *cym);
/* der zweite Kern für die Gitarren (fm1-base plat_cpu2_run/plat_cpu2_wait); ohne Aufruf rechnet alles der erste */
void en_cpu2(int (*run)(void (*)(uint32_t), uint32_t), int (*wait)(void));
void en_cpu(int pct);                          /* die CPU-Last jetzt, Prozent (aus der Oberfläche, je Frame) */
