/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 DoctorHobel (FROST-1) */
/* FROST-1: die Engine (frost.h). Eine Übersetzungseinheit, -O2. */
#include "frost.h"
#include "fastmath.h"
#include <stddef.h>
#if defined(EN_HOST) || defined(PLAT_HOST)
#include <stdlib.h>                       /* (getenv: Hörvergleich im Simulator) */
#endif

#if defined EN_HOST || defined PLAT_HOST
#define EN_POOL
#else
#define EN_POOL __attribute__((section(".pool")))
#endif
#define BARRIER() __asm__ volatile("" ::: "memory")
#define SR EN_SR
#define PI 3.14159265f
#define TWO_PI 6.2831853f

/* ================================================================== Tabellen */
const char *const EN_STYLE_NAME[EN_NSTYLES] = {"Raw", "Atmospheric", "Depressive", "Symphonic",
                                               "Blackgaze", "Dissonant", "War", "Nightwatch"};
const char *const EN_STYLE_SHORT[EN_NSTYLES] = {"RAW", "ATMO", "DSBM", "SYMPH", "GAZE", "DISSO", "WAR", "NIGHT"};
const char *const EN_SCALE_NAME[EN_NSCALES] = {"Phrygian", "Aeolian", "Harm. Minor", "Phryg. Dom.",
                                               "Locrian", "Dorian", "Dissonant", "Major", "Lydian", "Custom"};
static const uint16_t SCALE_MASK[EN_NSCALES] = {
    0x5AB,   /* 0 1 3 5 7 8 10 */
    0x5AD,   /* 0 2 3 5 7 8 10 */
    0x9AD,   /* 0 2 3 5 7 8 11 */
    0x5B3,   /* 0 1 4 5 7 8 10 */
    0x56B,   /* 0 1 3 5 6 8 10 */
    0x6AD,   /* 0 2 3 5 7 9 10 */
    0x5DB,   /* 0 1 3 4 6 7 8 10 */
    0xAB5,   /* 0 2 4 5 7 9 11 (Blackgaze) */
    0xAD5,   /* 0 2 4 6 7 9 11 (Blackgaze, schwebend) */
    0x5AB,   /* Custom: (Platzhalter, die Maske ist P_CMASK) */
};
static volatile int16_t par_ui[P_NPARAMS];   /* was die Oberfläche setzt (en_set) */
static int16_t par[P_NPARAMS];                /* die Kopie der Engine: am Blockanfang aus par_ui (ein Block, ein Satz) */
uint16_t en_scale_mask(int sc)
{
    sc = (int)((unsigned)sc % EN_NSCALES);
    return sc == SC_CUSTOM ? (uint16_t)((par[P_CMASK] & 0xFFF) | 1u) : SCALE_MASK[sc];
}
int en_popcount12(uint16_t m) { int n = 0, i; for (i = 0; i < 12; i++) n += m >> i & 1u; return n; }
int en_scale_toggle(uint16_t mask, int pc, uint16_t *out)
{
    pc = ((pc % 12) + 12) % 12;
    mask = (uint16_t)((mask & 0xFFF) | 1u);
    *out = mask;
    if (pc == 0) return 1;
    if ((mask >> pc & 1u) && en_popcount12(mask) <= 3) return 2;
    *out = (uint16_t)(mask ^ (1u << pc));
    return 0;
}
const char *const EN_PART_NAME[PT_N] = {"Intro", "Riff A", "Riff B", "Riff C", "Bridge", "Climax", "Outro"};
const char *const EN_PART_SHORT[PT_N] = {"IN", "A", "B", "C", "BR", "CL", "OUT"};
const char *const EN_FEEL_NAME[FE_N] = {"NO DRUMS", "BLAST", "SKANK", "D-BEAT", "DOUBLE", "HALFTIME", "MID"};

enum {
    FX_BLAST, FX_HALF, FX_RAGE, FX_FEEDBACK, FX_SLIDE, FX_DIVE, FX_DISSO, FX_HARM, FX_MUTE,
    FX_FILL, FX_CYMWALL, FX_TOMS, FX_BELL,
    FX_REVERSE, FX_FREEZE, FX_CELLAR,                 /* (Decay, Stutter, Pump, Gate: gestrichen am 19.12.) */
    FX_SCREAM, FX_GROWL, FX_WHISPER, FX_CHOIR, FX_STORM
};
const char *const EN_FX_NAME[EN_NFX] = {
    "Blast now", "Halftime", "Frenzy", "Feedback", "Pick slide", "Dive", "Dissonance", "Harmony",
    "Palm Mute", "Fill", "Cymbal wall", "Tom ritual", "Bell",
    "Reverse", "Endless reverb", "Basement",
    "Scream (off)", "Growl (off)", "Whisper", "Monk choir", "Storm"};
const char *const EN_FX_SHORT[EN_NFX] = {
    "BLST", "HALF", "RAGE", "FDBK", "SLID", "DIVE", "DISS", "HARM", "MUTE",
    "FILL", "CYMB", "TOMS", "BELL",
    "REV", "FREZ", "BSMT",
    "----", "GROW", "WHSP", "CHOR", "STRM"};

const int8_t EN_FX_KEY[EN_FX_KEYS] = {
    FX_BLAST, FX_REVERSE, FX_HALF, FX_FREEZE, FX_RAGE, FX_CELLAR, FX_FILL,      /* F3 F#3 G3 G#3 A3 A#3 B3 */
    FX_CYMWALL, FX_STORM, FX_TOMS, FX_BELL, FX_MUTE,                            /* C4 C#4 D4 D#4 E4 */
    FX_SLIDE, FX_WHISPER, FX_DIVE, -1, FX_HARM, FX_CHOIR, FX_DISSO, FX_FEEDBACK, /* F4 F#4 G4 G#4 (frei) A4 A#4 B4 C5 */
    -1, -1, -1, -1, -1, -1, -1};                                                 /* C#5 (frei für Scream) D5 .. G5 */
static const en_param_t PARAMS[P_NPARAMS] = {
    {"Style", 0, EN_NSTYLES - 1, 0},
    {"Tempo", 50, 260, 190}, {"Frenzy", 0, 100, 50}, {"KVLT", 0, 100, 80}, {"Chaos", 0, 100, 35},
    {"Scale", 0, EN_NSCALES - 1, 0}, {"Key", 0, 11, 4}, {"Tuning", 0, 3, 0}, {"Force min", 0, 1, 1},
    {"Gain", 0, 100, 70}, {"Character", 0, 100, 25}, {"Tremolo", 0, 3, 1}, {"Doubling", 0, 100, 70},
    {"Guitar 1", 0, 100, 75}, {"Lead", 0, 100, 40}, {"Lead level", 0, 100, 60}, {"Lead oct.", -1, 1, 0},
    {"Bass", 0, 100, 60}, {"Decay", 20, 400, 70}, {"Filter", 0, 100, 25}, {"Bite", 0, 100, 60},
    {"Drums", 0, 100, 70}, {"Kick tune", 35, 80, 54}, {"Kick len", 20, 300, 65}, {"Kick click", 0, 100, 65},
    {"Snare", 0, 100, 50}, {"Cymbals", 0, 100, 50}, {"Fills", 0, 100, 50}, {"Human", 0, 100, 40},
    {"Reverb", 0, 100, 35}, {"Room", 0, 100, 60}, {"Atmo", 0, 100, 40}, {"Wind", 0, 100, 30},
    {"Keys", 0, KEYS_N - 1, 0}, {"Voicing", 0, VO_N - 1, 0}, {"Grid", 0, 3, 1}, {"Own riffs", 0, 100, 50},
    {"Rec bars", 0, 1, 1},
    {"FX level", 0, 100, 70}, {"Auto-FX", 0, 100, 20}, {"Vocals", 0, 100, 70}, {"FX reverb", 0, 100, 50},
    {"Journey", 0, 3, 2}, {"Speaker", 0, 2, 0}, {"Sleep", 0, 3, 0}, {"Switch", 0, 2, 0}, {"Mask", 1, 4095, 0x5AB},
    {"Prog", 0, 8, 0},
    {"Guitar 2", 0, 100, 75},
    {"Voice", 0, 1, 0}, {"Rate", 0, 3, 0}, {"Density", 0, 3, 1}, {"Text", 0, 2, 1},
    {"Accents", 0, 2, 2}, {"Auto pool", 0, 2, 0}, {"Out level", 0, 2, 0}, {"Click", 0, 1, 0},
};
const en_param_t *en_param_info(int i) { return &PARAMS[i < 0 ? 0 : i >= P_NPARAMS ? P_NPARAMS - 1 : i]; }

static const char *const NOTE_NAME[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
static void s_cpy(char *d, const char *s, int n) { while (--n > 0 && *s) *d++ = *s++; *d = 0; }
static void s_int(char *d, int v, const char *unit)
{
    char t[12]; int n = 0; unsigned u = (unsigned)(v < 0 ? -v : v);
    do t[n++] = (char)('0' + u % 10u); while ((u /= 10u) && n < 11);
    if (v < 0) *d++ = '-';
    while (n) *d++ = t[--n];
    while (unit && *unit) *d++ = *unit++;
    *d = 0;
}
void en_param_text(int i, int v, char *b)
{
    static const char *const KEYSN[KEYS_N] = {"Hold", "Lead", "Arranger", "Scale"};
    static const char *const VON[VO_N] = {"Power", "Minor", "Open", "Exact"};
    static const char *const RATEN[4] = {"8th", "16th", "Sextup.", "32nd"};
    static const char *const TUNEN[4] = {"E", "D", "C", "B"};
    static const char *const JOURN[4] = {"Off", "Stay", "Sometimes", "Often"};
    static const char *const SPKN[3] = {"Auto", "Off", "On"};
    static const char *const SLEEPN[4] = {"Off", "30 min", "60 min", "90 min"};
    static const char *const VMODEN[2] = {"Off", "Whisper"};                /* (Growl und Wechsel: bis 0.8) */
    static const char *const ACCN[3] = {"Off", "Light", "On"};
    static const char *const POOLN[3] = {"All", "Band", "Sound"};
    static const char *const OUTN[3] = {"0 dB", "-6 dB", "-12 dB"};
    static const char *const VRATEN[4] = {"Sync", "50%", "100%", "150%"};
    static const char *const VDENSN[4] = {"Sparse", "Normal", "Dense", "Always"};
    static const char *const VTEXTN[3] = {"Title", "Title+lines", "Lines"};
    switch (i) {
    case P_STYLE: s_cpy(b, EN_STYLE_NAME[v % EN_NSTYLES], 12); break;
    case P_TEMPO: s_int(b, v, " BPM"); break;
    case P_SCALE: s_cpy(b, EN_SCALE_NAME[v % EN_NSCALES], 12); break;
    case P_ROOT: s_cpy(b, NOTE_NAME[v % 12], 12); break;
    case P_TUNING: s_cpy(b, TUNEN[v & 3], 12); break;
    case P_MINOR: s_cpy(b, v ? "On" : "Off", 12); break;
    case P_TREM: case P_KRATE: s_cpy(b, RATEN[v & 3], 12); break;
    case P_LOCT: s_int(b, v, v ? "" : ""); if (v > 0) { b[0] = '+'; b[1] = '1'; b[2] = 0; } break;
    case P_BDEC: case P_KDEC: s_int(b, v, " ms"); break;
    case P_KTUNE: s_int(b, v, " Hz"); break;
    case P_KEYS: s_cpy(b, KEYSN[v % KEYS_N], 12); break;
    case P_VOICING: s_cpy(b, VON[v % VO_N], 12); break;
    case P_RECLEN: s_cpy(b, v ? "4 bars" : "2 bars", 12); break;
    case P_JOURNEY: s_cpy(b, JOURN[v & 3], 12); break;
    case P_PROG: if (v <= 0) s_cpy(b, "Auto", 12); else { b[0] = 'F'; b[1] = 'o'; b[2] = 'l'; b[3] = 'g'; b[4] = 'e'; b[5] = ' '; b[6] = (char)('0' + v % 10); b[7] = 0; } break;
    case P_SPEAKER: s_cpy(b, SPKN[v % 3], 12); break;
    case P_SLEEP: s_cpy(b, SLEEPN[v & 3], 12); break;
    case P_VMODE: s_cpy(b, VMODEN[v & 1], 12); break;
    case P_ACCENT: s_cpy(b, ACCN[v % 3], 12); break;
    case P_POOL: s_cpy(b, POOLN[v % 3], 12); break;
    case P_OUTLVL: s_cpy(b, OUTN[v % 3], 12); break;
    case P_CLICK: s_cpy(b, v ? "On" : "Off", 12); break;
    case P_VRATE: s_cpy(b, VRATEN[v & 3], 12); break;
    case P_VDENS: s_cpy(b, VDENSN[v & 3], 12); break;
    case P_VTEXT: s_cpy(b, VTEXTN[v % 3], 12); break;
    case P_SWITCH: s_cpy(b, v == 2 ? "Part end" : v == 1 ? "4 bars" : "Bar end", 12); break;
    default: s_int(b, v, ""); break;
    }
}

/* die Rezepte der Stile: nur was vom Standard abweicht */
void en_style_recipe(int st, int16_t *p)
{
    int i;
    for (i = 0; i < P_NPARAMS; i++) p[i] = PARAMS[i].def;
    p[P_STYLE] = (int16_t)st;
    switch (st) {
    case ST_RAW: break;
    case ST_ATMO:
        p[P_TEMPO] = 165; p[P_KVLT] = 45; p[P_SCALE] = 1; p[P_MINOR] = 0; p[P_TUNING] = 1; p[P_ROOT] = 2; p[P_CHAR] = 45; p[P_GAIN] = 75; p[P_LEAD] = 85; p[P_REV] = 65;
        p[P_SIZE] = 90; p[P_ATMO] = 80; p[P_WIND] = 55; p[P_RAGE] = 50; p[P_DLVL] = 66; break;
    case ST_DSBM:
        p[P_TEMPO] = 84; p[P_KVLT] = 55; p[P_SCALE] = 1; p[P_MINOR] = 0; p[P_TUNING] = 1; p[P_ROOT] = 9; p[P_TREM] = 1; p[P_GAIN] = 55; p[P_CHAR] = 45;
        p[P_LEAD] = 70; p[P_REV] = 70; p[P_SIZE] = 90; p[P_ATMO] = 50; p[P_RAGE] = 35; p[P_BDEC] = 220;
        p[P_KDEC] = 120; p[P_ACCENT] = 1; break;         /* (Akzente leicht: wie 0.8, nur einmal halbiert) */
    case ST_SYMPH:                                     /* Orchester vorn: Fläche eine Oktave höher, Chor, glatte Produktion */
        p[P_TEMPO] = 175; p[P_KVLT] = 10; p[P_SCALE] = 2; p[P_MINOR] = 0; p[P_TUNING] = 1; p[P_ROOT] = 2;
        p[P_CHAR] = 55; p[P_ATMO] = 100; p[P_GLVL] = 62; p[P_REV] = 55; p[P_SIZE] = 85; p[P_LEAD] = 45; p[P_CYM] = 70; break;
    case ST_GAZE:                                      /* warme Wand, Shimmer, die Drums weiter hinten */
        p[P_TEMPO] = 160; p[P_KVLT] = 0; p[P_SCALE] = 7; p[P_MINOR] = 0; p[P_ROOT] = 6; p[P_CHAR] = 100; p[P_GAIN] = 25;
        p[P_LEAD] = 70; p[P_REV] = 95; p[P_SIZE] = 100; p[P_ATMO] = 55; p[P_DOUBLE] = 100; p[P_TREM] = 1; p[P_DLVL] = 50;
        p[P_CYM] = 80; p[P_KDEC] = 50; break;
    case ST_ORTHO:                                     /* trocken, modern, tief (H), Snare und Bass vorn */
        p[P_TEMPO] = 150; p[P_KVLT] = 0; p[P_SCALE] = 6; p[P_TUNING] = 3; p[P_ROOT] = 11; p[P_CHAOS] = 80; p[P_CHAR] = 0;
        p[P_GAIN] = 95; p[P_TREM] = 2; p[P_LEAD] = 25; p[P_REV] = 12; p[P_SIZE] = 30; p[P_ATMO] = 0; p[P_WIND] = 0;
        p[P_RAGE] = 60; p[P_SNARE] = 90; p[P_DLVL] = 85; p[P_BLVL] = 80; p[P_KCLICK] = 90; break;
    case ST_WAR:                                       /* Krach: Dauer-Blast, tief (C#), Bass laut, kein Raum */
        p[P_TEMPO] = 235; p[P_KVLT] = 65; p[P_SCALE] = 4; p[P_TUNING] = 2; p[P_ROOT] = 1; p[P_GAIN] = 100; p[P_CHAR] = 35;
        p[P_LEAD] = 10; p[P_REV] = 8; p[P_SIZE] = 20; p[P_ATMO] = 0; p[P_WIND] = 0; p[P_RAGE] = 70; p[P_CHAOS] = 60;
        p[P_BLVL] = 90; p[P_BCUT] = 60; p[P_ACCENT] = 0; break;
    case ST_NIGHT:
        p[P_TEMPO] = 66; p[P_KVLT] = 30; p[P_SCALE] = 5; p[P_MINOR] = 0; p[P_ROOT] = 9; p[P_RAGE] = 0; p[P_LEAD] = 50; p[P_REV] = 85;
        p[P_SIZE] = 95; p[P_ATMO] = 100; p[P_WIND] = 60; p[P_GLVL] = 70; p[P_GAIN] = 35; p[P_DLVL] = 0; p[P_TREM] = 0;
        p[P_ACCENT] = 0; break;                           /* (Nightwatch: keine Akzente; die Vocal-Ebene ist seit 0.9 überall aus) */
    }
    p[P_GLVL2] = p[P_GLVL];                               /* Mixer: beide Gitarren gleich laut */
    p[P_CMASK] = (int16_t)SCALE_MASK[p[P_SCALE] % SC_CUSTOM];   /* Custom beginnt als die Skala des Stils */
}

/* ================================================================== Zustand, Befehle */
volatile en_state_t en_st;
en_riff_t en_own[EN_NOWN];                                 /* 0.9.1: der Rekorder ist entfernt; die Riffs alter Stände bleiben nur gespeichert */

enum { C_PLAY = 1, C_NEW, C_NEXT, C_PREQ, C_BANN, C_KEY, C_KEYSOFF, C_FX, C_FXOFF, C_OUT, C_PANIC, C_SWITCH, C_SWCANCEL,
       C_STAGE };
#define NCMD 128u
static volatile uint32_t cmd_ring[NCMD];
static volatile uint32_t cmd_w, cmd_r;
static volatile uint32_t new_seed;
static volatile uint8_t new_form_req = EN_FORM_NOW;   /* die Songform des nächsten Songs (0.9: alte Favoriten 0) */
static volatile uint8_t new_key_req;                  /* und seine Tonart: Halbtöne über P_ROOT (1.0: Favoriten merken sie) */
static volatile uint32_t entropy;                     /* Zeitpunkte von Tastendrücken (1.0) */
static void post(uint32_t c, uint32_t a, uint32_t b)
{
    uint32_t w = cmd_w;
    if (w - cmd_r >= NCMD) return;                /* voll: der Befehl geht verloren (kommt nie vor) */
    cmd_ring[w % NCMD] = c << 24 | (a & 0xFFFFu) << 8 | (b & 0xFFu);
    BARRIER();
    cmd_w = w + 1u;
}
void en_set(int p, int v)
{
    if (p < 0 || p >= P_NPARAMS) return;
    if (v < PARAMS[p].lo) v = PARAMS[p].lo;
    if (v > PARAMS[p].hi) v = PARAMS[p].hi;
    par_ui[p] = (int16_t)v;
    par[p] = (int16_t)v;                          /* (vor dem ersten Block und für die Einzeltests sofort) */
}
int en_get(int p) { return p >= 0 && p < P_NPARAMS ? par_ui[p] : 0; }
void en_play(int on) { post(C_PLAY, (uint32_t)on, 0); }
void en_new_song(uint32_t seed) { en_new_song_form(seed, EN_FORM_NOW); }
void en_new_song_form(uint32_t seed, int form) { en_new_song_key(seed, form, 0); }
void en_new_song_key(uint32_t seed, int form, int key_off)
{
    new_seed = seed; new_form_req = (uint8_t)form; new_key_req = (uint8_t)(((key_off % 12) + 12) % 12);
    post(C_NEW, 0, 0);
}
#if defined(EN_HOST) || defined(PLAT_HOST)
int en_entropy_off;                              /* Tests: immer dieselbe Songfolge (Klangvergleiche) */
#endif
void en_entropy(uint32_t t)
{
#if defined(EN_HOST) || defined(PLAT_HOST)
    if (en_entropy_off) return;
#endif
    entropy = (entropy ^ t) * 2654435761u + 0x9E3779B9u;
}
void en_next_part(void) { post(C_NEXT, 0, 0); }
void en_part_req(int part) { post(C_PREQ, (uint32_t)part, 0); }
void en_bann(int on) { post(C_BANN, (uint32_t)on, 0); }
void en_key(int note, int on) { post(C_KEY, (uint32_t)note, (uint32_t)on); }
void en_keys_off(void) { post(C_KEYSOFF, 0, 0); }
void en_fx(int i, int on) { post(C_FX, (uint32_t)i, (uint32_t)on); }
void en_fx_off(void) { post(C_FXOFF, 0, 0); }
void en_out(int hp) { post(C_OUT, (uint32_t)hp, 0); }
static int16_t par_stage[P_NPARAMS];             /* nur die Engine schreibt sie (C_STAGE): kein Wettlauf */
static uint32_t stage_mask[(P_NPARAMS + 31) / 32];
static int sw_armed;
static int do_switch(void);
void en_stage(int p, int v)
{
    if (p < 0 || p >= P_NPARAMS) return;
    if (v < PARAMS[p].lo) v = PARAMS[p].lo;
    if (v > PARAMS[p].hi) v = PARAMS[p].hi;
    post(C_STAGE, (uint32_t)(uint16_t)(int16_t)v, (uint32_t)p);
}
void en_switch(void) { post(C_SWITCH, 0, 0); }
void en_switch_cancel(void) { post(C_SWCANCEL, 0, 0); }
void en_panic(void) { post(C_PANIC, 0, 0); }

static int cpu_pct;
static int step_abs = -1;                /* 16tel seit Songbeginn (ganz) */
static float step_phase;                 /* der Bruchteil im 16tel, 0..1 (die Uhr: ganz plus Bruchteil, nie ungenau) */
void en_cpu(int pct) { cpu_pct = pct; }

/* ================================================================== Zufall, Mathe */
static uint32_t rng = 0x9E3779B9u;   /* die Steuerung (Anschläge, Auto-FX, Reise): je Song aus dem Seed (seit 0.8) */
static uint32_t rng_a = 0x2545F491u; /* das Rauschen im Klang (Klick, Snare, Becken, Wind) und neue Seeds; bis 0.7 lief es über rng,
                                        dann verschob jeder leisere oder lautere Anschlag die Zufallsfolge der Steuerung */
static uint32_t srng = 1u;           /* für die Komposition (aus dem Seed: ein Song ist wiederholbar) */
static inline uint32_t xr(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x; }
static inline uint32_t xrm(uint32_t *s)  /* xorshift, durchmischt (0.8): direkt aufeinanderfolgende Werte hängen nicht mehr zusammen */
{ uint32_t x = xr(s); x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16; return x; }
static inline float frand(void) { return (float)(xrm(&rng) >> 8) * (1.0f / 16777216.0f); }
static inline float fnoise(void) { return frand() * 2.0f - 1.0f; }
static inline float anoise(void) { return (float)(xr(&rng_a) >> 8) * (2.0f / 16777216.0f) - 1.0f; }   /* (im Klang, je Sample) */
static uint32_t rng_h = 0x6C8E9CF5u;   /* das Rauschen von KVLT (eigener Zufall: der Rest der Kette läuft einen Block später) */
static inline float hnoise(void) { return (float)(xr(&rng_h) >> 8) * (2.0f / 16777216.0f) - 1.0f; }
static inline float crand(void) { return (float)(xr(&srng) >> 8) * (1.0f / 16777216.0f); }
static inline int cpick(int n) { return n > 0 ? (int)(xr(&srng) % (uint32_t)n) : 0; }
static inline float ftanh(float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
static inline float mtof(float m) { return 440.0f * fm_exp2f((m - 69.0f) * (1.0f / 12.0f)); }
static inline float tc(float sec) { return sec <= 0.0f ? 0.0f : fm_exp2f(-1.442695f / (sec * SR)); }   /* Abklingfaktor je Sample */
static inline float sin_t(float ph) { return fm_sin_turns(ph); }

/* ================================================================== Filter */
enum { LP, HP, PK, BP };
typedef struct { float b0, b1, b2, a1, a2, z1, z2; } bq_t;
static void bq_set(bq_t *f, int t, float fc, float q, float db)
{
    if (fc > 18000.0f) fc = 18000.0f;
    if (fc < 10.0f) fc = 10.0f;
    float w = TWO_PI * fc / SR, c = fm_cosf(w), s = fm_sinf(w), al = s / (2.0f * q);
    float A = fm_exp2f(db * (1.0f / 40.0f) * 3.3219281f);
    float b0, b1, b2, a0, a1, a2;
    switch (t) {
    case LP: b0 = (1 - c) * 0.5f; b1 = 1 - c; b2 = b0; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
    case HP: b0 = (1 + c) * 0.5f; b1 = -(1 + c); b2 = b0; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
    case PK: b0 = 1 + al * A; b1 = -2 * c; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * c; a2 = 1 - al / A; break;
    default: b0 = al; b1 = 0; b2 = -al; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
    }
    float ia = 1.0f / a0;
    f->b0 = b0 * ia; f->b1 = b1 * ia; f->b2 = b2 * ia; f->a1 = a1 * ia; f->a2 = a2 * ia;
}
static inline float bq(bq_t *f, float x)
{
    float y = f->b0 * x + f->z1;
    f->z1 = f->b1 * x - f->a1 * y + f->z2;
    f->z2 = f->b2 * x - f->a2 * y;
    return y;
}
static inline void bq_clear(bq_t *f) { f->z1 = f->z2 = 0; }

/* ================================================================== Saite (Karplus-Strong) */
#define KSN 2048
#define NSTR 7
static float ksbuf[NSTR][KSN] EN_POOL;
typedef struct { float *buf; int w; float base, lp, bright, loss, bend, apa, apx, apy; } ks_t;
static float dive_mul = 1.0f;          /* Dive: alle Saiten tiefer (Verzögerung länger) */

static void ks_note(ks_t *s, float midi, float cents)
{
    float per = SR / mtof(midi + cents * 0.01f);
    float gd = (1.0f - s->bright) / s->bright + (1.0f - s->apa) / (1.0f + s->apa);
    s->base = per - gd;
    if (s->base < 6.0f) s->base = 6.0f;
    if (s->base > KSN / 2 - 8) s->base = KSN / 2 - 8;
}
#define NTAB 4096
static float noise_tab[NTAB] EN_POOL;     /* Rauschen für die Anschläge (einmal gewürfelt, Start zufällig) */
static int noise_ready;
static void noise_init(void)              /* (die Steuerung würfelt; der Job liest nur) */
{
    int i;
    if (noise_ready) return;
    for (i = 0; i < NTAB; i++) noise_tab[i] = fnoise();
    noise_ready = 1;
}
static void ks_pick(ks_t *s, float amp, float keep, float pickbright, float bend, unsigned nt, unsigned nc)
{
    int L = (int)s->base, p = L / 7 + 1, i, j = 0;
    float lp = 0.0f, prev[64];
    int np = p < 64 ? p : 64;
    /* der Burst wird direkt in die nächste Periode gelegt; das Plektrum-Kammfilter über einen kleinen Rückblick */
    for (i = 0; i < np; i++) prev[i] = 0.0f;
    float g = amp * 0.62f;
    for (i = 0; i < L; i++) {
        lp += pickbright * (noise_tab[nt] - lp);
        nt = (nt + 1) & (NTAB - 1);
        float v = lp - prev[j];
        prev[j] = lp;
        if (++j >= np) j = 0;
        float click = 0.0f;
        if (i < 20) { click = noise_tab[nc] * amp * 0.5f * (1.0f - (float)i * 0.05f); nc = (nc + 1) & (NTAB - 1); }
        int idx = (s->w - L + i) & (KSN - 1);
        s->buf[idx] = s->buf[idx] * keep + g * v * 2.2f + click;
    }
    s->bend = bend;
}
static inline float ks_tick(ks_t *s)
{
    float d = s->base * (1.0f - s->bend) * dive_mul;
    if (d > KSN - 8) d = KSN - 8;
    s->bend *= 0.9991f;
    float rp = (float)s->w - d;
    if (rp < 0) rp += KSN;
    int i0 = (int)rp; float fr = rp - (float)i0;
    i0 &= KSN - 1;
    int i1 = (i0 + 1) & (KSN - 1);
    float y = s->buf[i0] + fr * (s->buf[i1] - s->buf[i0]);
    s->lp += s->bright * (y - s->lp);
    float ap = s->apa * s->lp + s->apx - s->apa * s->apy;
    s->apx = s->lp; s->apy = ap;
    s->buf[s->w] = fm_flush(ap * s->loss);           /* (nie Denormal-Zahlen im Puffer) */
    s->w = (s->w + 1) & (KSN - 1);
    return y;
}

/* ================================================================== Gitarre: Saiten + Verstärker + Box */
typedef struct {
    ks_t str[3];
    int nstr;
    int8_t cur[3];
    float cents, jit, off;              /* Verstimmung, Timing-Streuung und Versatz (Samples) */
    int32_t next_pick;                  /* der letzte Anschlagindex (ab pick_base); -1 keiner */
    int32_t pick_base;                  /* der Teilbeginn (16tel), auf den sich next_pick bezieht */
    bq_t tight, mid_in, is1lp, is1hp, is2lp;              /* (die Filter hintereinander: flush_states geht sie durch) */
    bq_t c_hp, c_lo, c_sc, c_pk, c_pk2, c_lp1, c_lp2, c_n;
    int sleep;                          /* still: wird nicht gerechnet, bis ein Anschlag oder Feedback kommt */
    float peak;                         /* Spitze des Ausgangs in diesem Block */
    float sag_k; int sag_n;             /* Sag: g3 / (1 + 0,9 env), alle 16 Samples neu */
    float pv1, pv2, env, art, mute_lp;
    float g1, g2, g3, bias0;
    float fb_in;                        /* Feedback / Pick-Slide in den Verstärker */
    float makeup;                       /* Pegelausgleich: wenig Gain klingt sonst leiser */
    float acc;                          /* Akzent des letzten Anschlags (nach dem Amp; 1 = keiner) */
} gtr_t;
static gtr_t gtr[3];                    /* 0 links, 1 rechts, 2 Lead */
static int tone_char = -1, tone_gain = -1, tone_body = -1, tone_carve = -1, tone_sty = -1;
static float body_carve = 1.0f;          /* Platz für Fläche und Chor (1 = ganz): über dem ATMO-Standard des Stils und solange der
                                            Mönchschor (Effekt) hörbar klingt, baut sich die Anhebung bei 170 Hz ab (Befund 20.12.:
                                            der Gitarrenkörper verdeckte Fläche und Chor). Stile mit ATMO-Standard ab 90 (Symphonic,
                                            Nightwatch) dünnen nicht aus (0.9; bis 0.8 sprang Symphonic bei ATMO 99 -> 100). */
static float body_now = -1.0f;          /* die Körperstufe gleitet (0.9): kein Sprung an Teilgrenzen (Tremolo, Akkord, Arpeggio, Outro) */
static float carve_chw;                 /* Platz für den Mönchschor: folgt seinem wirksamen Pegel (Hüllkurve x FX-Pegel), gleitend */
static int carve_def_sty = -1, carve_def = 40;
/* Körper (Tiefmitten, seit 0.8): wie viel der Grundtöne vor der Verzerrung bleibt und wie die Box um 170 Hz anhebt.
 * 0 = bis 0.7 (Vergleich), 1 moderat, 2 deutlich; je Stil in style_tab.h (ST_BODY). Je Stufe: Hochpass vor dem Amp
 * (a - b * Charakter), Hochpass zwischen den Stufen, Box-Hochpass (a - b * Charakter, Güte), Box-Anhebung (Hz, Güte, dB a + b * Charakter).
 * Zwischenwerte (0.9) mischen die Nachbarstufen: so gleitet der Klang, und 0,5 ist die Zwischenstufe A/B. */
typedef struct { float th0, th1, is, ch0, ch1, chq, lof, loq, log0, log1; } body_t;
static const body_t BODY[3] = {
    {700.0f, 480.0f, 140.0f, 150.0f, 80.0f, 1.0f, 115.0f, 1.2f, -2.0f, 7.0f},
    {250.0f, 120.0f, 85.0f, 85.0f, 20.0f, 0.8f, 170.0f, 0.8f, 9.0f, 1.0f},
    {160.0f, 60.0f, 80.0f, 80.0f, 10.0f, 0.8f, 170.0f, 0.8f, 11.0f, 0.0f}};
#define BODY_Q 20                       /* Raster der gleitenden Stufe (1/20) und des Platzes (1/40): Filter nur bei Änderung neu */
#ifndef CARVE_Q
#define CARVE_Q 40
#endif
#if defined(EN_HOST) || defined(PLAT_HOST)
static float en_body_force = -1.0f;     /* Hörproben: eine Stufe für alle Stile (-1: die des Stils; 3 = FROST_BODYDEF) */
static float en_hold_force = -1.0f;     /* Hörproben: Stufe bei gehaltenen Akkorden (-1: die des Stils; auch 0,5 = Zwischenstufe) */
static body_t body_test;                /* Hörvergleich: FROST_BODY=3 mit FROST_BODYDEF="th0,th1,is,ch0,ch1,chq,lof,loq,log0,log1" */
static unsigned en_solo_off;            /* Diagnose: Gruppen nur in der Summe stumm, alle Steuersignale bleiben (FROST_MUTE, Bits:
                                           1 Drums, 2 Bass, 4 Fläche+Wind, 8 Chor, 16 Stimme, 32 Glocke, 64 Gitarren, 128 Lead) */
#define SOLO_K(b) ((en_solo_off & (b)) ? 0.0f : 1.0f)
static int en_noglide;                  /* Vergleich: die Körperstufe springt (wie bis 0.8), FROST_NOGLIDE=1 */
#else
#define SOLO_K(b) 1.0f
#endif

/* bq: Stufe in 1/BODY_Q, cw: Platz in 1/CARVE_Q (0 kein Abbau, CARVE_Q die ganze Anhebung weg) */
static void gtr_tone(gtr_t *g, int ch, int gain, int lead, int bq_, int cw)
{
    float c = (float)ch * 0.01f, gn = (float)gain * 0.01f;
    body_t Bm;
    const body_t *B = &Bm;
    int i0 = bq_ / BODY_Q, nz;
    if (i0 < 0) i0 = 0;
    if (i0 > 2) i0 = 2;
    {   float t = (float)(bq_ - i0 * BODY_Q) * (1.0f / BODY_Q);
        const float *a = &BODY[i0].th0, *b = &BODY[i0 < 2 ? i0 + 1 : 2].th0;
        float *m = &Bm.th0; int k;
        if (t < 0.0f) t = 0.0f;
        for (k = 0; k < 10; k++) m[k] = a[k] + (b[k] - a[k]) * t; }
    nz = bq_ > 0;
#if defined(EN_HOST) || defined(PLAT_HOST)
    if (bq_ == 3 * BODY_Q) B = &body_test;          /* Hörvergleich: eine Stufe aus FROST_BODYDEF */
#endif
    bq_set(&g->tight, HP, B->th0 - B->th1 * c, 0.6f, 0);
    bq_set(&g->mid_in, PK, 1000.0f, 0.7f, 6.0f - 2.0f * c);
    bq_set(&g->is1lp, LP, 6500.0f, 0.7f, 0);
    bq_set(&g->is1hp, HP, B->is, 0.7f, 0);
    bq_set(&g->is2lp, LP, 7500.0f, 0.7f, 0);
    bq_set(&g->c_hp, HP, B->ch0 - B->ch1 * c, B->chq, 0);
    float lg = B->log0 + B->log1 * c;
    if (nz && cw > 0 && lg > 0.0f) lg -= body_carve * lg * (float)cw * (1.0f / CARVE_Q);
    bq_set(&g->c_lo, PK, B->lof, B->loq, lg);
    bq_set(&g->c_sc, PK, 420.0f, 0.8f, 1.0f - 8.0f * c);
    bq_set(&g->c_pk, PK, 3300.0f - 1300.0f * c, 1.1f, 7.0f - 4.0f * c);
    bq_set(&g->c_pk2, PK, 4300.0f, 2.0f, 3.0f - 1.5f * c);
    bq_set(&g->c_lp1, LP, lead ? 4600.0f : 7000.0f - 2600.0f * c, 0.71f, 0);
    bq_set(&g->c_lp2, LP, 7800.0f - 2600.0f * c, 0.9f, 0);
    bq_set(&g->c_n, PK, 7500.0f, 2.0f, -10.0f);
    g->g1 = 0.35f + 18.0f * gn * gn; g->g2 = 1.2f + 6.0f * gn; g->g3 = 1.4f + 1.2f * gn;
    g->makeup = 1.0f + 1.6f * (1.0f - gn) * (1.0f - gn);
    g->bias0 = ftanh(0.3f);
}
static inline float shaper(float x, float b0) { return ftanh(x + 0.3f) - b0; }
static inline float gtr_tick(gtr_t *g, float mute)
{
    float x = 0.0f;
    int i;
    for (i = 0; i < g->nstr; i++) x += ks_tick(&g->str[i]);
    x += g->fb_in;
    g->mute_lp += (0.15f + 0.85f * (1.0f - mute)) * (x - g->mute_lp);     /* Palm Mute: dumpfer vor dem Amp */
    x = bq(&g->tight, g->mute_lp) * 0.5f;
    x = bq(&g->mid_in, x);
    float xm = 0.5f * (g->pv1 + x); g->pv1 = x;
    x = 0.5f * (shaper(g->g1 * xm, g->bias0) + shaper(g->g1 * x, g->bias0));
    x = bq(&g->is1hp, bq(&g->is1lp, x));
    xm = 0.5f * (g->pv2 + x); g->pv2 = x;
    x = 0.5f * (ftanh(g->g2 * xm) + ftanh(g->g2 * x));
    x = bq(&g->is2lp, x);
    g->env += 0.0005f * (fm_fabsf(x) - g->env);
    if ((++g->sag_n & 15) == 1) g->sag_k = g->g3 / (1.0f + 0.9f * g->env);
    x = ftanh(x * g->sag_k);
    x = bq(&g->c_hp, x); x = bq(&g->c_lo, x); x = bq(&g->c_sc, x); x = bq(&g->c_pk, x);
    x = bq(&g->c_pk2, x); x = bq(&g->c_lp1, x); x = bq(&g->c_lp2, x); x = bq(&g->c_n, x);
    g->art += (1.0f - g->art) * 0.0045f;
    x *= g->art * g->makeup * g->acc;
    { float ax = fm_fabsf(x); if (ax > g->peak) g->peak = ax; }
    return x;
}
static void bq_zero(bq_t *f, int n) { for (; n > 0; n--, f++) f->z1 = f->z2 = 0.0f; }
#define GTR_NBQ ((int)((offsetof(gtr_t, c_n) - offsetof(gtr_t, tight)) / sizeof(bq_t)) + 1)
static void gtr_sleep(gtr_t *g)          /* schlafen legen: alles auf null, damit das Aufwachen sauber ist */
{
    int k, j;
    g->sleep = 1;
    bq_zero(&g->tight, GTR_NBQ);
    g->pv1 = g->pv2 = g->mute_lp = g->env = 0.0f;
    for (k = 0; k < g->nstr; k++) {
        ks_t *s = &g->str[k];
        s->lp = s->apx = s->apy = 0.0f;
        for (j = 0; j < KSN; j++) s->buf[j] = 0.0f;
    }
}

/* ================================================================== Drums */
typedef struct { float ph, fenv, amp, click, dec; bq_t chp, hpo; } kick_t;
typedef struct { float ph, ta, na, tdec, ndec, f; bq_t bp, hp; } snare_t;
static const float MF[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
typedef struct { float ph[6], mul, env, dec, noise; bq_t h1, h2; } metal_t;
typedef struct { float ph, f, fenv, amp, dec; } tom_t;
static kick_t kick;
static snare_t snare;
static metal_t ride, hat, crash;
static tom_t tom;

#ifdef EN_HOST
static int dbg_kick, dbg_snare, dbg_bass, dbg_pick;   /* (nur Tests: Anschläge zählen) */
#define DBG_N(x) (x++)
#else
#define DBG_N(x) ((void)0)
#endif
static void kick_trig(float v)
{
    DBG_N(dbg_kick);
    kick.fenv = 1.0f; kick.amp = v; kick.click = v * (float)par[P_KCLICK] * 0.02f;
    kick.dec = tc((float)par[P_KDEC] * 0.001f);
}
static float kick_tune;                  /* (aus par, einmal je Block) */
static int kick_idle;
static inline float kick_tick(void)
{
    if (kick.amp < 1e-5f && kick.click <= 1e-4f) {      /* ausgeklungen: nichts zu rechnen */
        if (!kick_idle) { kick_idle = 1; bq_clear(&kick.hpo); bq_clear(&kick.chp); }
        return 0.0f;
    }
    kick_idle = 0;
    float f = kick_tune + 95.0f * kick.fenv;
    kick.fenv *= 0.9965f;
    kick.ph += f * (1.0f / SR); if (kick.ph >= 1.0f) kick.ph -= 1.0f;
    float y = sin_t(kick.ph) * kick.amp;
    kick.amp *= kick.dec;
    if (kick.click > 1e-4f) { y += bq(&kick.chp, anoise() * kick.click) * 0.9f; kick.click *= 0.985f; }
    return bq(&kick.hpo, ftanh(y * 1.6f));
}
static void snare_trig(float v)
{
    DBG_N(dbg_snare);
    float t = (float)par[P_SNARE] * 0.01f;
    snare.ta = v * (0.4f + 0.6f * t); snare.na = v * (1.2f - 0.5f * t); snare.ph = 0.0f;
    snare.f = 170.0f + 60.0f * t;
}
static inline float snare_tick(void)
{
    if (snare.na < 1e-5f && snare.ta < 1e-5f) return 0.0f;
    snare.ph += snare.f * (1.0f / SR); if (snare.ph >= 1.0f) snare.ph -= 1.0f;
    float t = sin_t(snare.ph) * snare.ta;
    snare.ta *= 0.99945f;
    float n = bq(&snare.hp, bq(&snare.bp, anoise())) * snare.na;
    snare.na *= 0.99975f;
    return ftanh((0.6f * t + 1.4f * n) * 1.3f);
}
static void metal_init(metal_t *m, float mul, float dec_s, float hp, float noise)
{
    int i;
    m->mul = mul; m->dec = tc(dec_s); m->noise = noise; m->env = 0.0f;
    bq_set(&m->h1, HP, hp, 0.7f, 0); bq_set(&m->h2, HP, hp, 0.7f, 0);
    for (i = 0; i < 6; i++) m->ph[i] = frand();
}
static inline float metal_tick(metal_t *m)
{
    if (m->env < 1e-5f) return 0.0f;
    float s = 0.0f;
    int i;
    for (i = 0; i < 6; i++) {
        m->ph[i] += MF[i] * m->mul * (1.0f / SR); if (m->ph[i] >= 1.0f) m->ph[i] -= 1.0f;
        s += m->ph[i] < 0.5f ? 1.0f : -1.0f;
    }
    s = s * (1.0f / 6.0f) * (1.0f - m->noise) + anoise() * m->noise;
    float y = bq(&m->h2, bq(&m->h1, s)) * m->env;
    m->env *= m->dec;
    return y;
}
static void tom_trig(float v, float f) { tom.amp = v; tom.f = f; tom.fenv = 1.0f; tom.dec = tc(0.28f); }
static inline float tom_tick(void)
{
    if (tom.amp < 1e-5f) return 0.0f;
    tom.ph += tom.f * (1.0f + 0.5f * tom.fenv) * (1.0f / SR); if (tom.ph >= 1.0f) tom.ph -= 1.0f;
    tom.fenv *= 0.9985f;
    float y = sin_t(tom.ph) * tom.amp + anoise() * tom.amp * 0.08f * tom.fenv;
    tom.amp *= tom.dec;
    return ftanh(y * 1.4f);
}

/* ================================================================== Bass */
typedef struct { float ph, f, amp, fenv, adec, fdec, click; uint32_t cnt; bq_t lp, lp2, hp; } bass_t;
static bass_t bass;
static void bass_trig(float midi, int ring)
{
    DBG_N(dbg_bass);
    bass.f = mtof(midi); bass.amp = 1.0f; bass.fenv = 1.0f; bass.click = 1.0f;
    bass.adec = tc(ring ? 0.6f : (float)par[P_BDEC] * 0.001f);
    bass.fdec = tc(ring ? 0.15f : 0.035f);
    bass.cnt = 0;
}
static inline float bass_tick(void)
{
    if (bass.amp < 1e-5f) return 0.0f;
    if ((bass.cnt++ & 15) == 0) {
        float fc = 120.0f + 5.0f * (float)par[P_BCUT] + 30.0f * (float)par[P_BENV] * bass.fenv;
        bq_set(&bass.lp, LP, fc, 1.1f, 0);
        bq_set(&bass.lp2, LP, fc * 1.5f, 0.7f, 0);
    }
    bass.ph += bass.f / dive_mul * (1.0f / SR); if (bass.ph >= 1.0f) bass.ph -= 1.0f;
    float s = 2.0f * bass.ph - 1.0f + anoise() * 0.6f * bass.click;
    bass.click *= 0.96f;
    float y = bq(&bass.lp2, bq(&bass.lp, s)) * bass.amp;
    bass.amp *= bass.adec;
    bass.fenv *= bass.fdec;
    return bq(&bass.hp, ftanh(y * 2.4f) * 0.8f);
}

/* ================================================================== Atmo: Fläche, Glocke, Wind */
typedef struct { float ph[6], f[6], lvl, tgt; bq_t lp; } pad_t;
static pad_t pad;
static inline float pad_tick(void)
{
    pad.lvl += (pad.tgt - pad.lvl) * 0.00003f;
    if (pad.lvl < 1e-4f) return 0.0f;
    float s = 0.0f;
    int i;
    for (i = 0; i < 6; i++) { pad.ph[i] += pad.f[i] * (1.0f / SR); if (pad.ph[i] >= 1.0f) pad.ph[i] -= 1.0f; s += 2.0f * pad.ph[i] - 1.0f; }
    return bq(&pad.lp, s * (1.0f / 6.0f)) * pad.lvl;
}
typedef struct { float pc, pm, fc, amp, idx; } bell_t;
static bell_t bell;
static void bell_trig(float midi) { bell.fc = mtof(midi); bell.amp = 1.0f; bell.idx = 3.5f; }
static inline float bell_tick(void)
{
    if (bell.amp < 1e-5f) return 0.0f;
    bell.pm += bell.fc * 2.76f * (1.0f / SR); if (bell.pm >= 1.0f) bell.pm -= 1.0f;
    bell.pc += bell.fc * (1.0f / SR) + bell.idx * sin_t(bell.pm) * bell.fc * 2.76f * (1.0f / SR) * 0.15f;
    bell.pc -= (float)(int)bell.pc;
    float y = sin_t(bell.pc) * bell.amp;
    bell.amp *= 0.99993f;
    bell.idx *= 0.99995f;
    return y;
}
typedef struct { bq_t bp; float lfo, lvl, tgt; int cnt; } wind_t;
static wind_t wind;
static inline float wind_tick(void)
{
    wind.lvl += (wind.tgt - wind.lvl) * 0.00002f;
    if (wind.lvl < 1e-4f) return 0.0f;
    if (++wind.cnt >= 64) {
        wind.cnt = 0;
        wind.lfo += 64.0f / SR;
        if (wind.lfo > 1000.0f) wind.lfo -= 1000.0f;
        float c = 650.0f + 420.0f * sin_t(wind.lfo * 0.11f) + 180.0f * sin_t(wind.lfo * 0.37f);
        bq_set(&wind.bp, BP, c, 2.5f, 0);
    }
    return bq(&wind.bp, anoise()) * wind.lvl;
}

/* ================================================================== Stimmen (Formantsynthese nach Klatt)
 * Quelle: Glottis-Puls (Ableitung von x² − x³ in der offenen Phase, wie KLGLOTT88), je Periode Zittern, Schimmern und
 * jede zweite Periode leiser (Strohbass, Subharmonische); Hauchrauschen im Takt der Glottis, beim Schrei dazu Rauheit
 * (Rauschen im Puls, schnelle unregelmäßige Lautstärke). Parallele Formanten F1..F4 mit Bandbreiten (Klatt 1980,
 * Hillenbrand 1995). Konsonanten als Rauschstoß am Silbenanfang. Die Stimme singt Phrasen: Silben auf dem 16tel-Raster
 * (Rhythmen in style_tab.h), Tonhöhe mit Ansatz von unten und Fall am Phrasenende, danach Atempause.
 * Doppelung: rechts eine zweite, leicht schwankend verzögerte Spur. Eigener Zufall: eine Stimme ändert den Song nicht. */
enum { V_A, V_E, V_I, V_O, V_U, V_AE, V_N };
static const float VOWEL[V_N][4] = {{730, 1090, 2440, 3400}, {530, 1840, 2480, 3500}, {290, 2250, 3000, 3600},
                                    {570, 840, 2410, 3300}, {320, 870, 2240, 3300}, {660, 1720, 2410, 3400}};
static const float VBW[4] = {90, 110, 160, 250};                       /* Bandbreiten der Formanten (Hz) */
enum { C_NONE, C_H, C_S, C_SCH, C_F, C_T, C_K, C_N };                  /* Konsonant am Silbenanfang */
/* der Klang je Stimme (0 Schrei, 1 Growl, 2 Flüstern) */
typedef struct {
    float fmul, bwmul, oq, voiced, jit, shim, sub, asp, rasp, drive, hp, lp, g[4], vol, pdec;   /* pdec: Rauschstoß je Periode (s) */
} vxs_t;
#ifndef VX_SCREAM_ROW
#define VX_SCREAM_ROW {0.82f, 1.8f, 0.45f, 0.30f, 0.12f, 0.55f, 0.55f, 0.30f, 1.80f, 6.5f, 130.0f, 2600.0f, {1.2f, 0.75f, 0.28f, 0.1f}, 2.2f, 0.0035f}
#endif
#ifndef VX_SCREAM_NOTE
#define VX_SCREAM_NOTE 10
#endif
static const vxs_t VXS[3] = {
    /* Schrei (Taschenfalten, Strohbass): dunkel (Variante C, noch dunkler), chaotische Tonhöhe eine kleine
     * Septime über dem Grundton, je Periode ein Rauschstoß, offener Vokal, Schwerpunkt um 0,6 kHz; heller als der Growl
     * nur durch mehr Rauschen und die offenen Vokale (a, ä statt o, u) */
    VX_SCREAM_ROW,
    /* Growl: tief, jede zweite Periode schwach (hörbar halb so hoch), gurgelnde Rauschstöße, dunkle Vokale, Brustraum */
    {0.78f, 1.6f, 0.50f, 0.45f, 0.15f, 0.60f, 0.70f, 0.25f, 1.40f, 7.0f, 60.0f, 2800.0f, {1.2f, 0.8f, 0.4f, 0.2f}, 2.90f, 0.004f},
    /* Flüstern: nur Hauch, breite Formanten; spricht die Wörter des Songtitels */
    {1.00f, 2.2f, 0.60f, 0.00f, 0.00f, 0.00f, 0.00f, 1.00f, 0.00f, 2.5f, 450.0f, 8500.0f, {0.6f, 0.9f, 0.8f, 0.6f}, 5.20f, 0.001f}};
#define VDL 1024                                                       /* Doppelung: bis 23 ms */
static float vox_dl[VDL] EN_POOL;
typedef struct {
    int kind, snd;                       /* kind: 0 aus (klingt aus), FX_SCREAM, FX_GROWL, FX_WHISPER; snd: 0..2 (Klang) */
    uint32_t rng, trng;                  /* rng: das Rauschen der Stimme; trng: Zeilen, Wörter, Silben, Tonhöhe (je Song aus dem Seed) */
    float ph, f0, fcur, bend, btgt, bspeed, amp, tgt, env, envt, sh, rough, rought, lfo, pe, pdk;
    float fv[4], ft[4], cons, cgap, ccut, r;
    bq_t f[4], hp, lp, cf;
    uint32_t cnt;                        /* (ohne Vorzeichen: läuft nach 27 Stunden sauber um) */
    int step, left, syl, pat, last, ctype, dw;
    /* Sprechen (Flüstern): Lautfolge, Laut jetzt, Ticks (je 32 Samples) bis zum nächsten Schritt */
    uint8_t seq[64];
    int speak, si, sleft, str, s2at, s2code, s2glide, s2tr;
    float sc[9], sinc[9];               /* F1..F3, Bandbreiten, Pegel A1..A3 jetzt und je Tick */
} vox_t;
static vox_t vox;
static int vox_root = 52;                /* der Akkordgrundton jetzt (MIDI, C3 + Tonklasse) */
static inline float vrand(void) { vox.rng = vox.rng * 1664525u + 1013904223u; return (float)(vox.rng >> 8) * (1.0f / 16777216.0f); }
static inline float vtrand(void) { vox.trng = vox.trng * 1664525u + 1013904223u; return (float)(vox.trng >> 8) * (1.0f / 16777216.0f); }   /* (Entscheidungen) */
static inline float vnoise(void) { return vrand() * 2.0f - 1.0f; }
static void vox_syllable(void);          /* (nach style_tab.h: die Rhythmen) */
static void vox_speak_tick(void);        /* (das Flüstern spricht: nach den Titelwörtern) */
static void vox_vowel(int v, int snap)
{
    int k;
    const vxs_t *P = &VXS[vox.snd];
    for (k = 0; k < 4; k++) { vox.ft[k] = VOWEL[v][k] * P->fmul; if (snap) vox.fv[k] = vox.ft[k]; }
}
static void vox_filters(void)
{
    int k;
    const vxs_t *P = &VXS[vox.snd];
    for (k = 0; k < 4; k++) bq_set(&vox.f[k], BP, vox.fv[k], vox.fv[k] / (VBW[k] * P->bwmul), 0);
}
static void vox_start(int kind, float midi)
{
    int snd = kind == FX_GROWL ? 1 : kind == FX_WHISPER ? 2 : 0;
    const vxs_t *P = &VXS[snd];
    if (!vox.rng) vox.rng = 0x5EEDu;
    vox.kind = kind; vox.snd = snd; vox.f0 = mtof(midi); vox.tgt = 1.0f;
    vox.cnt = 0; vox.syl = 0; vox.left = 0; vox.step = step_abs; vox.pat = (int)(vtrand() * 64.0f); vox.env = vox.envt = 0.0f;
    vox.bend = vox.btgt = 0.0f; vox.fcur = vox.f0;
    vox_vowel(snd == 1 ? V_O : V_AE, 1);
    vox_filters();
    bq_set(&vox.hp, HP, P->hp, 0.7f, 0);
    bq_set(&vox.lp, LP, P->lp, 0.7f, 0);
    vox.pdk = tc(P->pdec);
    vox_syllable();                                       /* die erste Silbe sofort */
}
static inline float vox_tick(void)
{
    if (!vox.kind && vox.amp < 1e-4f) { vox.r = 0.0f; return 0.0f; }
    const vxs_t *P = &VXS[vox.snd];
    vox.amp += (vox.tgt - vox.amp) * (vox.tgt > vox.amp ? 0.003f : 0.0006f);
    if ((vox.cnt++ & 31) == 0) {                          /* Steuerung (1,4 kHz): Uhr der Phrase, Formanten, Tonhöhe */
        int k;
        if (vox.kind && step_abs != vox.step) { vox.step = step_abs; if (!vox.speak && --vox.left <= 0) vox_syllable(); }
        if (!vox.kind) { vox.envt = 0.0f; vox.speak = 0; }
        if (vox.speak) vox_speak_tick();
        int mv = 0;
        for (k = 0; k < 4; k++) { float d = vox.ft[k] - vox.fv[k]; if (d > 3.0f || d < -3.0f) { vox.fv[k] += d * 0.12f; mv = 1; } }
        if (mv && !vox.speak) vox_filters();
        vox.bend += (vox.btgt - vox.bend) * vox.bspeed;
        if ((vox.cnt & 511) == 1) vox.rought = vrand();       /* Rauheit: neue Stärke etwa 85-mal je Sekunde */
        vox.rough += (vox.rought - vox.rough) * 0.35f;
        vox.lfo += 32.0f / SR * 0.7f; if (vox.lfo >= 1.0f) vox.lfo -= 1.0f;
    }
    /* Quelle */
    vox.ph += vox.fcur * (1.0f / SR);
    if (vox.ph >= 1.0f) {                                 /* eine neue Glottis-Periode */
        vox.ph -= 1.0f;
        vox.fcur = vox.f0 * fm_exp2f(vox.bend * (1.0f / 12.0f)) * (1.0f + P->jit * vnoise());
        vox.sh = 1.0f - P->shim * vrand();
        if (vox.last ^= 1) vox.sh *= 1.0f - P->sub;
        vox.pe = vox.sh;                                  /* der Rauschstoß dieser Periode */
    }
    vox.pe *= vox.pdk;
    float g = 0.0f, open = 0.25f;
    if (vox.ph < P->oq) { float x = vox.ph * (1.0f / P->oq); g = x * (2.0f - 3.0f * x) * 1.5f * vox.sh; open = 1.0f; }
    float nz = vnoise();
    float src = P->voiced * g + nz * (P->asp * open + P->rasp * vox.pe);
    src *= 1.0f + P->rasp * 0.9f * (vox.rough - 0.5f);
    if (vox.ctype == C_H) src += nz * vox.cons * 1.5f;
    float y = vox.speak ? vox.sc[6] * bq(&vox.f[0], src) + vox.sc[7] * bq(&vox.f[1], src) + vox.sc[8] * bq(&vox.f[2], src)
                        : P->g[0] * bq(&vox.f[0], src) + P->g[1] * bq(&vox.f[1], src) + P->g[2] * bq(&vox.f[2], src) + P->g[3] * bq(&vox.f[3], src);
    y = ftanh(y * P->drive);
    /* Silbe: Hüllkurve, vor einem Plosiv kurz Stille, der Konsonant als Rauschstoß */
    vox.env += (vox.envt - vox.env) * (vox.envt > vox.env ? 0.004f : 0.0025f);
    y *= vox.env * (vox.cgap > 0.0f ? 0.0f : 1.0f);
    if (vox.cgap > 0.0f) vox.cgap -= 1.0f;
    else if (vox.cons > 1e-3f && !vox.speak) {
        if (vox.ctype != C_H) y += bq(&vox.cf, nz) * vox.cons * 1.4f;
        vox.cons *= vox.ccut;
    }
    y = bq(&vox.lp, bq(&vox.hp, y)) * P->vol * vox.amp;
    /* Doppelung: rechts dieselbe Stimme 9..13 ms später */
    vox_dl[vox.dw] = y;
    {
        float d = 480.0f + 90.0f * sin_t(vox.lfo), rp = (float)vox.dw - d;
        if (rp < 0.0f) rp += (float)VDL;
        int i0 = (int)rp;
        float fr = rp - (float)i0;
        i0 &= VDL - 1;                                    /* (rp kann durch Rundung genau VDL sein: bis 0.9.2 ein Lesen daneben) */
        int i1 = (i0 + 1) & (VDL - 1);
        vox.r = 0.35f * y + 0.8f * (vox_dl[i0] + (vox_dl[i1] - vox_dl[i0]) * fr);
    }
    vox.dw = (vox.dw + 1) & (VDL - 1);
    return y;
}
/* Mönchschor: je Akkordton zwei Stimmen (links, rechts), leicht verstimmt und frei schwankend, durch die Formanten eines
 * dunklen Vokals (o, u, a), der mit den Akkorden langsam wechselt; dazu etwas Atem. Formanten auf der Mitte (F1..F3),
 * die Seite nur durch F1 (die Breite kommt aus der Verstimmung). */
typedef struct { float ph[8], inc[8], f[4], dt[8], dv[8], dvt[8], amp, tgt, fv[3], ft[3]; bq_t fm[3], fs; uint32_t cnt; float r; } choir_t;
static choir_t choir;
static const float CHV[3][3] = {{570, 840, 2410}, {340, 760, 2300}, {650, 1000, 2500}};     /* o, u, dunkles a */
static void choir_filters(void)
{
    static const float Q[3] = {6.5f, 8.0f, 14.0f};
    int k;
    for (k = 0; k < 3; k++) bq_set(&choir.fm[k], BP, choir.fv[k], Q[k], 0);
    bq_set(&choir.fs, BP, choir.fv[0], 4.0f, 0);
}
static void choir_vowel(int v) { int k; for (k = 0; k < 3; k++) choir.ft[k] = CHV[v % 3][k]; }
static inline float choir_tick(void)
{
    choir.amp += (choir.tgt - choir.amp) * 0.00008f;
    if (choir.amp < 1e-4f) { choir.r = 0.0f; return 0.0f; }
    int i;
    if ((choir.cnt++ & 63) == 0) {                        /* jede Stimme schwankt für sich, der Vokal gleitet */
        int k, mv = 0;
        for (i = 0; i < 8; i++) {
            if ((choir.cnt & 4095) == 1u + (uint32_t)i * 8u || choir.dvt[i] == 0.0f) choir.dvt[i] = 0.004f * vnoise() + 1e-6f;
            choir.dv[i] += (choir.dvt[i] - choir.dv[i]) * 0.01f;
            choir.inc[i] = choir.f[i & 3] * (1.0f + choir.dt[i] + choir.dv[i]) * (1.0f / SR);
        }
        for (k = 0; k < 3; k++) { float d = choir.ft[k] - choir.fv[k]; if (d > 2.0f || d < -2.0f) { choir.fv[k] += d * 0.02f; mv = 1; } }
        if (mv) choir_filters();
    }
    float sl = 0.0f, sr = 0.0f;
    for (i = 0; i < 4; i++) {
        choir.ph[i] += choir.inc[i]; if (choir.ph[i] >= 1.0f) choir.ph[i] -= 1.0f;
        choir.ph[i + 4] += choir.inc[i + 4]; if (choir.ph[i + 4] >= 1.0f) choir.ph[i + 4] -= 1.0f;
        sl += choir.ph[i]; sr += choir.ph[i + 4];
    }
    /* (Summe der Sägezähne 2·ph − 1: der Gleichanteil fällt im Bandpass weg) */
    float m = (sl + sr) * 0.25f + vnoise() * 0.35f, sd = (sl - sr) * 0.25f;
    float y = bq(&choir.fm[0], m) + 0.6f * bq(&choir.fm[1], m) + 0.22f * bq(&choir.fm[2], m), z = bq(&choir.fs, sd) * 0.9f;
    choir.r = (y - z) * choir.amp * 1.7f;
    return (y + z) * choir.amp * 1.7f;
}

/* ================================================================== Hall */
static float revbuf[2 * (1116 + 1188 + 1277 + 1356 + 556 + 441) + 8 * 23 + 64] EN_POOL;
typedef struct { float *b; int n, i; float s; } comb_t;
typedef struct { float *b; int n, i; } ap_t;
static comb_t cL[4], cR[4];
static ap_t aL[2], aR[2];
static float rev_fb = 0.84f, rev_damp = 0.35f;
static int rev_sleep;
static float rev_peak;
static void rev_init(void)
{
    static const int cn[4] = {1116, 1188, 1277, 1356}, an[2] = {556, 441};
    float *p = revbuf;
    int i, k;
    for (i = 0; i < (int)(sizeof revbuf / sizeof revbuf[0]); i++) revbuf[i] = 0.0f;
    for (i = 0; i < 4; i++) {
        cL[i].b = p; cL[i].n = cn[i]; cL[i].i = 0; cL[i].s = 0; p += cn[i];
        cR[i].b = p; cR[i].n = cn[i] + 23; cR[i].i = 0; cR[i].s = 0; p += cn[i] + 23;
    }
    for (k = 0; k < 2; k++) {
        aL[k].b = p; aL[k].n = an[k]; aL[k].i = 0; p += an[k];
        aR[k].b = p; aR[k].n = an[k] + 23; aR[k].i = 0; p += an[k] + 23;
    }
}
static inline float comb(comb_t *c, float x)
{
    float y = c->b[c->i];
    c->s = y * (1.0f - rev_damp) + c->s * rev_damp;
    c->b[c->i] = x + c->s * rev_fb;
    if (++c->i >= c->n) c->i = 0;
    return y;
}
static inline float allp(ap_t *a, float x)
{
    float bo = a->b[a->i];
    a->b[a->i] = x + bo * 0.5f;
    if (++a->i >= a->n) a->i = 0;
    return bo - x;
}
static inline void rev_tick(float in, float *l, float *r)
{
    float yl = 0.0f, yr = 0.0f;
    int i;
    for (i = 0; i < 4; i++) { yl += comb(&cL[i], in); yr += comb(&cR[i], in); }
    for (i = 0; i < 2; i++) { yl = allp(&aL[i], yl); yr = allp(&aR[i], yr); }
    *l = yl; *r = yr;
}

/* ================================================================== Ringpuffer (Reverse) */
#define RBN 32768                        /* 0,74 s mono: so viel Speicher wie vorher 0,37 s stereo */
static int16_t ring[RBN] EN_POOL;
static int ring_w;

/* ================================================================== Komposition */
/* Rifftypen. Jeder Stil hat eigene: Akkord-Tremolo (Raw, Atmo, Symph, Gaze), Pedalton (Raw, Atmo, Symph),
 * Arpeggio (DSBM, Gaze, Nachtwache, Atmo-Bridge), chromatische Läufe (War), dissonante Zellen (Dissonant),
 * Volksweise über Bordun (Atmo, Nachtwache), neoklassische Arpeggien (Symph). */
enum { RK_CHORD, RK_PEDAL, RK_MELODY, RK_OPEN, RK_OWN, RK_ARP, RK_CHROM, RK_DISSO, RK_FOLK, RK_NEO };
/* Taktarten: Schritte (16tel) je Takt. 6/8 hat 12 Schritte wie 3/4, aber zwei Zählzeiten zu je 6. */
enum { M_44, M_34, M_68, M_78 };
static const uint8_t METER_BLEN[4] = {16, 12, 12, 14};
#define RIFF_STEPS 128                   /* bis 8 Takte */
typedef struct {
    uint8_t bars;                        /* 2, 4 oder 8 */
    uint8_t kind;                        /* RK_... */
    uint8_t blen, meter;                 /* Schritte je Takt, Taktart */
    int8_t n[RIFF_STEPS][3];             /* Saiten relativ zum tiefen Grundton; -1 aus, -2 klingen lassen (Arpeggio) */
    int8_t lead[RIFF_STEPS];             /* Lead relativ, -1 aus */
    int8_t root[RIFF_STEPS];             /* Grundton relativ (Bass, Fläche) */
    uint8_t ring[RIFF_STEPS];            /* 1: hier anschlagen und klingen lassen */
    /* v2 */
    uint8_t nch, kshow;                  /* Akkorde im Riff; so viele zeigt die Anzeige (die Kernfolge) */
    int8_t ch[8];                        /* die Akkorde (Grundtöne relativ zur Tonart) */
    uint8_t cd[8];                       /* ihre Dauer in Takten */
    uint8_t half;                        /* Variante: Rhythmus halbiert (halb so viele Anschläge) */
    uint8_t base, ops;                   /* Variante: das Fach, aus dem sie entstand, und ihre Operatoren (Bits OP_) */
    int8_t lo_off;                       /* eigenes Riff mit Tönen unter dem Grundton: n liegt so viele Halbtöne höher (0.8) */
} riff_t;
enum { R_A, R_B, R_C, R_D, R_V0, R_N = R_V0 + 8 };   /* vier Riffs, dazu bis 8 Varianten (v2) */
static riff_t riffs[R_N];
/* tmul: Tempo des Teils in Prozent. v2: nel Riff-Durchläufe im Teil (Phrase), el das Fach je Durchlauf, intens 1..5,
 * trans der Übergang am Teilende, lmask die Durchläufe mit Lead, ig Takte nur Gitarre (Intro) */
typedef struct { uint8_t type, bars, feel, riff, lead, tmul, nel, el[4], intens, trans, lmask, link, thin, fade, harm, slen;
                 uint8_t hrate, solo1, ldel, garp, gout, lsoft; } part_t;
/* link: setzt den Teil davor fort; thin: die letzten 2 Takte ausgedünnt (vor dem Höhepunkt); fade: die Drums bauen am Ende
 * stufenweise ab (Schluss); harm: die rechte Gitarre in Terzen (Gegenstimme im Höhepunkt); slen: Länge der Pause beim Stopp
 * (SL_8, SL_4, SL_HALF). Songformen 0.9: hrate: Rhythmusgitarren halb so schnell (eigene Rhythmik); solo1: nur die linke
 * Gitarre; ldel: die Lead setzt einen Schlag später ein; garp: die Lead spielt das Arpeggio-Motiv dieses Fachs (+1); gout: die
 * Gitarren schweigen, der Chor trägt (Outro) */
#define MAXPARTS 16
static part_t parts[MAXPARTS];
static int nparts;
static int part_start;                   /* der erste 16tel des Teils (die Riffs zählen ab hier) */
#include "style_tab.h"                   /* Generator v2: die Musikwerte je Stil */
#include "vox_speech.h"                  /* das Flüstern spricht: Laute nach Klatt (aus klattsch, MIT) */

/* Gesang: die nächste Silbe (oder Pause) der Phrase; Rhythmen, Vokale, Konsonanten und Tonhöhen aus style_tab.h */
static float steps_per_sample(void);
static void vox_speak_start(void);
static int vox_layer;                     /* (am Blockanfang aus P_VMODE; 0 im Stopp) */
static int vox_layer_slot(void);
static int vox_layer_rest(void);
static float tempo_now(void);
static int vpick(const uint8_t *w, int n)
{
    int i, t = 0;
    for (i = 0; i < n; i++) t += w[i];
    float r = vtrand() * (float)t;
    for (i = 0; i < n; i++) { r -= (float)w[i]; if (r < 0.0f) return i; }
    return n - 1;
}
static void vox_syllable(void)
{
    static const float CF[C_N] = {0, 0, 6500, 2600, 4200, 4000, 1800}, CQ[C_N] = {1, 1, 2.0f, 1.6f, 0.7f, 1.0f, 1.4f};
    static const float CL[C_N] = {0, 0.05f, 0.08f, 0.08f, 0.06f, 0.012f, 0.015f};
    const int sn = vox.snd;
    if (sn == 2) { vox_speak_start(); return; }          /* das Flüstern spricht Wörter */
    en_st.vox_text[0] = 0;                                /* (Growl: keine Zeile; bis 20.12. stand die alte Whisper-Zeile weiter da) */
    if (vox_layer && vox.syl == 0 && !vox_layer_slot()) { vox.envt = 0.0f; vox.left = vox_layer_rest(); return; }
    const int8_t *R = VOX_RHY[sn][vox.pat % 6];
    int L = R[vox.syl];
    if (L == 0) {
        vox.pat = (int)(vtrand() * 6.0f) % 6; vox.syl = 0;
        if (vox_layer) { vox.envt = 0.0f; vox.left = vox_layer_rest(); return; }   /* (Vocal-Ebene: bis zum nächsten Platz) */
        R = VOX_RHY[sn][vox.pat]; L = R[0];
    }
    vox.syl++;
    if (L < 0) { vox.left = -L; vox.envt = 0.0f; return; }   /* Atem */
    vox.left = L;
    vox_vowel(vpick(VOX_VW[sn], V_N), vox.env < 0.05f);
    int c = vpick(VOX_CW[sn], C_N);
    vox.ctype = c; vox.cgap = 0.0f;
    if (c) {
        if (CF[c] > 0.0f) bq_set(&vox.cf, BP, CF[c], CQ[c], 0);
        vox.cons = 1.0f; vox.ccut = tc(CL[c]);
        if (c >= C_T && vox.env > 0.05f) vox.cgap = 0.012f * SR;  /* vor t und k: kurz Stille */
    }
    vox.env *= 0.4f;                                      /* (zwei Silben hintereinander: hörbar getrennt) */
    vox.envt = sn == 2 ? 0.6f + 0.4f * vtrand() : 1.0f;
    float p = (float)VOX_PITCH[sn][(int)(vtrand() * 4.0f) & 3];
    vox.bend = p + (float)VOX_SCOOP[sn]; vox.btgt = p; vox.bspeed = 0.03f;
    if (R[vox.syl] <= 0 && L >= 4) {                      /* die letzte lange Silbe: fällt über ihre ganze Länge */
        float ticks = (float)L / steps_per_sample() * (1.0f / 32.0f);
        vox.btgt = p + (float)VOX_FALL[sn]; vox.bspeed = ticks > 1.0f ? 1.6f / ticks : 0.05f;
    }
}

/* Akkordfolgen je Stil (Grundtöne relativ zur Tonart; die Terz kommt aus der Skala oder dem Moll-Zwang) */
static const int8_t PR_RAW[][4] = {{0, 1, 0, 10}, {0, 1, 8, 7}, {0, 8, 1, 0}, {0, 6, 0, 1}, {0, 5, 1, 0},
                                   {0, 10, 8, 1}, {0, 3, 1, 0}, {0, 8, 10, 0}};                /* phrygisch: der Halbton bII über allem */
static const int8_t PR_ATMO[][4] = {{0, 8, 3, 10}, {0, 10, 8, 10}, {0, 5, 8, 7}, {0, 8, 10, 0}, {0, 3, 10, 5},
                                    {0, 8, 5, 10}};                                           /* i VI III VII: episch */
static const int8_t PR_DSBM[][4] = {{0, 8, 3, 10}, {0, 7, 8, 5}, {0, 5, 0, 8}, {0, 8, 0, 8}, {0, 3, 8, 10},
                                    {0, 8, 5, 3}};                                            /* i v VI iv: schwer */
static const int8_t PR_SYMPH[][4] = {{0, 5, 7, 0}, {0, 8, 2, 7}, {0, 1, 7, 0}, {0, 8, 5, 7}, {0, 5, 8, 7},
                                     {0, 11, 0, 7}};                                          /* V Dur, ii°, bII, vii° */
static const int8_t PR_GAZE[][4] = {{0, 7, 9, 5}, {0, 4, 9, 5}, {9, 5, 0, 7}, {5, 0, 7, 9}, {0, 2, 9, 5},
                                    {0, 9, 5, 7}};                                            /* I V vi IV, lydisch II */
static const int8_t PR_ORTHO[][4] = {{0, 6, 1, 7}, {0, 1, 6, 5}, {0, 3, 6, 9}, {0, 11, 6, 5}, {0, 6, 3, 9},
                                     {0, 1, 11, 6}};                                          /* Tritonus-Achse */
static const int8_t PR_WAR[][4] = {{0, 1, 0, 6}, {0, 6, 5, 1}, {0, 3, 1, 0}, {0, 1, 11, 0}, {0, 5, 6, 0},
                                   {0, 1, 3, 1}};                                             /* chromatisch */
static const int8_t PR_NIGHT[][4] = {{0, 10, 0, 10}, {0, 3, 10, 0}, {0, 5, 10, 0}, {0, 8, 10, 0}, {0, 5, 0, 5},
                                     {0, 10, 8, 10}};                                         /* modal, Dorisch IV */
static const int8_t (*const PROGS[EN_NSTYLES])[4] = {PR_RAW, PR_ATMO, PR_DSBM, PR_SYMPH, PR_GAZE, PR_ORTHO, PR_WAR, PR_NIGHT};
static const uint8_t NPROG[EN_NSTYLES] = {8, 6, 6, 6, 6, 6, 6, 6};
/* Taktarten je Stil (Gewichte 4/4, 3/4, 6/8, 7/8) */
static const uint8_t METER_W[EN_NSTYLES][4] = {{10, 0, 0, 0}, {3, 1, 6, 0}, {3, 4, 3, 0}, {7, 2, 1, 0},
                                               {7, 0, 3, 0}, {3, 2, 0, 5}, {10, 0, 0, 0}, {4, 4, 2, 0}};

static uint16_t cur_mask = 0x5AB;        /* die Skala, mit der die Riffs gebaut sind (neu ab dem nächsten Teil) */
static int min_built = 1;                /* der Moll-Zwang, mit dem sie gebaut sind (1.0: wechselt mit ihnen, nicht davor) */
static int in_scale(int r) { r %= 12; if (r < 0) r += 12; return (cur_mask >> r) & 1u; }
static int third_of(int r)               /* 3 Moll, 4 Dur, 0 keine Terz in der Skala: Powerchord */
{
    if (min_built) return 3;
    return in_scale(r + 3) ? 3 : in_scale(r + 4) ? 4 : 0;
}
static int fifth_of(int r)
{
    if (min_built) return 7;
    return in_scale(r + 7) ? 7 : in_scale(r + 6) ? 6 : 7;        /* vermindert, wo die Skala es will (ii°, vii°) */
}
int en_chord_quality(int rel)             /* 0 Moll, 1 Dur, 2 vermindert, 3 Powerchord: wie die Engine den Akkord spielt */
{
    int th = third_of(rel), fi = fifth_of(rel);
    return th == 0 ? 3 : fi == 6 ? 2 : th == 4 ? 1 : 0;
}
static int wpick(const uint8_t *w, int n)
{
    int i, s = 0, r;
    for (i = 0; i < n; i++) s += w[i];
    r = cpick(s > 0 ? s : 1);
    for (i = 0; i < n; i++) { if (r < w[i]) return i; r -= w[i]; }
    return 0;
}
static int st_now(void) { return par[P_STYLE] % EN_NSTYLES; }
static int prog_built;                   /* die Folge (P_PROG), mit der die Riffs gebaut sind */
int en_prog_count(int style) { return NPROG[((style % EN_NSTYLES) + EN_NSTYLES) % EN_NSTYLES]; }
void en_prog_text(int style, int v, uint16_t mask, int minor, int root, char *buf, int n)
{
    int st = ((style % EN_NSTYLES) + EN_NSTYLES) % EN_NSTYLES, b, k = 0, i;
    if (n < 1) return;
    buf[0] = 0;
    if (v < 1 || v > NPROG[st]) { s_cpy(buf, "Auto", n); return; }
    for (b = 0; b < 4; b++) {
        int r = PROGS[st][v - 1][b], th, fi;
        if (minor) { th = 3; fi = 7; }
        else {
            th = (mask >> ((r + 3) % 12) & 1u) ? 3 : (mask >> ((r + 4) % 12) & 1u) ? 4 : 0;
            fi = (mask >> ((r + 7) % 12) & 1u) ? 7 : (mask >> ((r + 6) % 12) & 1u) ? 6 : 7;
        }
        const char *nm = NOTE_NAME[((root + r) % 12 + 12) % 12];
        const char *sf = th == 0 ? "5" : fi == 6 ? "dim" : th == 3 ? "m" : "";   /* wie die Akkordzeile der Song-Seite */
        if (b && k < n - 1) buf[k++] = ' ';
        for (i = 0; nm[i] && k < n - 1; i++) buf[k++] = nm[i];
        for (i = 0; sf[i] && k < n - 1; i++) buf[k++] = sf[i];
        buf[k] = 0;
    }
}
static int meter_pick(void) { return wpick(METER_W[st_now()], 4); }
static int beat_len(int meter) { return meter == M_68 ? 6 : 4; }

static void riff_clear(riff_t *R, int bars, int meter)
{
    int s, k;
    R->bars = (uint8_t)bars; R->meter = (uint8_t)meter; R->blen = METER_BLEN[meter & 3]; R->lo_off = 0;
    for (s = 0; s < EN_RIFF_STEPS; s++) {
        for (k = 0; k < 3; k++) R->n[s][k] = -1;
        R->lead[s] = -1; R->root[s] = 0; R->ring[s] = 0;
    }
}

/* Feels je Stil für die Teile A, B, C, Höhepunkt (der Arrangeur braucht sie) */
static const uint8_t FEEL_OF[EN_NSTYLES][4] = {
    {FE_BLAST, FE_SKANK, FE_DBEAT, FE_BLAST},  {FE_BLAST, FE_HALF, FE_BLAST, FE_BLAST},
    {FE_MID, FE_HALF, FE_MID, FE_DOUBLE},      {FE_BLAST, FE_DOUBLE, FE_SKANK, FE_BLAST},
    {FE_BLAST, FE_HALF, FE_DOUBLE, FE_BLAST},  {FE_BLAST, FE_MID, FE_DOUBLE, FE_BLAST},
    {FE_BLAST, FE_BLAST, FE_SKANK, FE_BLAST},  {FE_NONE, FE_NONE, FE_NONE, FE_NONE}};
/* wo die Oberstimme wechselt: je Taktart drei Muster (Schritte im Takt) */

static void add_part_t(int type, int bars, int feel, int riff, int lead, int tmul)
{
    if (nparts >= MAXPARTS) return;
    part_t *p = &parts[nparts++];
    p->type = (uint8_t)type; p->bars = (uint8_t)bars; p->feel = (uint8_t)feel; p->riff = (uint8_t)riff;
    p->lead = (uint8_t)lead; p->tmul = (uint8_t)tmul;
    p->nel = 1; p->el[0] = p->el[1] = p->el[2] = p->el[3] = (uint8_t)riff;      /* (v2: ein Durchlauf, ohne Phrase) */
    p->intens = 3; p->trans = TR_DIRECT; p->lmask = 0x0F; p->link = 0; p->thin = 0; p->fade = 0; p->harm = 0; p->slen = SL_8;
    p->hrate = 0; p->solo1 = 0; p->ldel = 0; p->garp = 0; p->gout = 0; p->lsoft = 0;
}
static void add_part(int type, int bars, int feel, int riff, int lead) { add_part_t(type, bars, feel, riff, lead, 100); }
/* Fläche und Chor je Stil: Tiefpass, Lage, wie viel Chor von selbst */
static float pad_oct, choir_style;
static void style_sound(int st)
{
    static const float PLP[EN_NSTYLES] = {1400, 1800, 900, 3200, 4500, 1000, 800, 1600};
    static const float OCT[EN_NSTYLES] = {0, 0, 0, 12, 12, 0, 0, 0};
    static const float CH[EN_NSTYLES] = {0, 0.5f, 0, 0.8f, 0, 0, 0, 1.0f};
    bq_set(&pad.lp, LP, PLP[st], 0.7f, 0);
    pad_oct = OCT[st];
    choir_style = CH[st];
}
/* ================================================================== Generator v2
 * Weniger gestresst, weniger zufällig, mehr wie komponiert. Alle Musikwerte stehen in style_tab.h.
 *   1 Harmonischer Rhythmus: Akkorde 1, 2 oder 4 Takte (Gewichte je Stil), Riffs 4 oder 8 Takte
 *   2 Oberstimme als Motiv (2..4 Töne, Kontur), Stimmführung zum nächsten Akkordton; Reibung nur schwach, als Durchgang
 *   3 EINE Kernfolge je Song: A = Kern, B = Kern als anderer Rifftyp, C = verwandt, Bridge = Kern offen
 *   4 Phrasen im Teil (AAAB, AABA, A A' A A''); Varianten durch Operatoren
 *   5 Melodien mit Ziel: Frage endet auf der Quinte, Antwort auf dem Grundton; Sekundschritte, nach Sprung Gegenbewegung
 *   6 Übergänge an jeder Teilgrenze, nach dem Intensitätssprung gewählt; Intro: erst Gitarre, dann die Band mit Crash
 *   7 Lead: eigene Linie aus dem Motiv, lange Töne, nur in ausgewählten Teilen und ganzen Phrasen
 * Kein Gerät-Zufall: alles aus dem Seed (crand). Erst die Struktur (Form, Kern, Längen, Phrasen), dann der Inhalt. */
static float v2_diss;                    /* Reibungsdichte des Songs (0..1) */
static uint8_t v2_pct[144];              /* Tonklasse für -48..95 (einmal gefüllt) */
static inline int pc12(int x)
{
    if (x >= -48 && x < 96) return v2_pct[x + 48];
    while (x < 0) x += 12;
    while (x >= 12) x -= 12;
    return x;
}
static uint16_t v2_ctm[12];              /* je Grundton (Tonklasse): die Akkordtöne als Maske relativ zum Grundton */
static uint8_t v2_ctt[12];               /* je Grundton: welche der (wenigen) Akkordformen */
static uint16_t v2_tm[12];
static uint8_t v2_dnt[12][12], v2_upt[12][12];   /* je Akkordform und Ton (relativ): Abstand zum Akkordton darunter, darüber */
static uint8_t v2_sc[12];                /* die Skala als Tabelle (Tonklasse -> 1) */
static uint8_t v2_th[12], v2_fi[12];     /* Terz und Quinte je Grundton (wie third_of, fifth_of) */
static void v2_ct_init(void)             /* (einmal je Song, nach der Skala; Moll, Dur, vermindert, Power: meist 1..3 Formen) */
{
    int r, i, t, nt = 0;
    if (!v2_pct[1]) for (i = 0; i < 144; i++) v2_pct[i] = (uint8_t)(i % 12);   /* (-48 = 0 mod 12) */
    for (r = 0; r < 12; r++) v2_sc[r] = (uint8_t)(cur_mask >> r & 1u);
    for (r = 0; r < 12; r++) {                               /* (wie third_of / fifth_of, mit der Tabelle) */
        int th = min_built ? 3 : v2_sc[v2_pct[r + 51]] ? 3 : v2_sc[v2_pct[r + 52]] ? 4 : 0;
        int fi = min_built ? 7 : v2_sc[v2_pct[r + 55]] ? 7 : v2_sc[v2_pct[r + 54]] ? 6 : 7;
        uint16_t m = (uint16_t)(1u | (th ? 1u << th : 0u) | 1u << fi);
        v2_th[r] = (uint8_t)th; v2_fi[r] = (uint8_t)fi;
        v2_ctm[r] = m;
        for (t = 0; t < nt && v2_tm[t] != m; t++) {}
        if (t == nt) {                                       /* eine neue Form: die Abstände einmal ausrechnen */
            int last = -12, nx = 24;
            v2_tm[nt++] = m;
            for (i = -12; i < 12; i++) { if (m >> v2_pct[i + 48] & 1u) last = i; if (i >= 0) v2_dnt[t][i] = (uint8_t)(i - last); }
            for (i = 23; i >= 0; i--) { if (m >> v2_pct[i + 48] & 1u) nx = i; if (i < 12) v2_upt[t][i] = (uint8_t)(nx - i); }
        }
        v2_ctt[r] = (uint8_t)t;
    }
}
static inline int insc(int p) { return v2_sc[pc12(p)]; }
static inline int is_fric(int note, int r) { int i = pc12(note - r); return i == 1 || i == 6; }     /* kleine Sekunde, Tritonus */
static inline int v2_third(int r) { return v2_th[pc12(r)]; }
static inline int v2_fifth(int r) { return v2_fi[pc12(r)]; }
static inline int is_ct(int note, int r) { return v2_ctm[pc12(r)] >> pc12(note - r) & 1u; }
static int ct_near(int x, int r, int lo, int hi)  /* der Akkordton von r, der x am nächsten liegt (lo..hi) */
{
    int d, t = v2_ctt[pc12(r)], i = pc12(x - r), a = x - v2_dnt[t][i], b = x + v2_upt[t][i];
    if (x - a <= b - x) { if (a >= lo && a <= hi) return a; if (b >= lo && b <= hi && b - x <= 12) return b; }
    else { if (b >= lo && b <= hi) return b; if (a >= lo && a <= hi && x - a <= 12) return a; }
    for (d = 0; d < 13; d++) {                              /* (am Rand des Bereichs: suchen) */
        if (x - d >= lo && x - d <= hi && is_ct(x - d, r)) return x - d;
        if (x + d <= hi && x + d >= lo && is_ct(x + d, r)) return x + d;
    }
    return x < lo ? lo : x > hi ? hi : x;
}
static int sc_near(int x, int r, int lo, int hi)  /* ein Skalenton nahe x, der nicht gegen r reibt */
{
    int d;
    for (d = 0; d < 7; d++) {
        if (x - d >= lo && x - d <= hi && insc(x - d) && !is_fric(x - d, r)) return x - d;
        if (x + d <= hi && x + d >= lo && insc(x + d) && !is_fric(x + d, r)) return x + d;
    }
    return ct_near(x, r, lo, hi);
}
static int fric_near(int x, int r)        /* der Reibungston (kl. Sekunde oder Tritonus über r) nahe x, sonst x */
{
    int p, best = x, bd = 3;
    for (p = x - 2; p <= x + 2; p++) if (is_fric(p, r)) { int d = p > x ? p - x : x - p; if (d < bd) { bd = d; best = p; } }
    return best;
}
/* die Leiter: Skalentöne lo..hi (wenige Töne in der Custom-Skala: chromatisch) */
typedef struct { int8_t t[40]; int n; } ladder_t;
static void ladder(ladder_t *L, int lo, int hi)
{
    int p;
    L->n = 0;
    for (p = lo; p <= hi + 24 && L->n < 40; p++) if (insc(p) && (p <= hi || L->n < 6)) L->t[L->n++] = (int8_t)p;   /* (wenige Töne: weiter hinauf) */
    if (!L->n) L->t[L->n++] = (int8_t)lo;
}
static int mt_near(int x, int r, int lo, int hi)  /* Melodie, schwer: ein Akkordton aus der Skala nahe x, sonst ein Skalenton */
{
    int d;
    for (d = 0; d < 6; d++) {
        if (x - d >= lo && x - d <= hi && is_ct(x - d, r) && insc(x - d)) return x - d;
        if (x + d <= hi && x + d >= lo && is_ct(x + d, r) && insc(x + d)) return x + d;
    }
    return sc_near(x, r, lo, hi);
}
static int lad_idx(const ladder_t *L, int x)   /* der nächste Leiterton (binäre Suche; bei Gleichstand der tiefere) */
{
    int a = 0, b = L->n - 1;
    while (a < b) { int m = (a + b) >> 1; if (L->t[m] < x) a = m + 1; else b = m; }
    if (a > 0 && x - L->t[a - 1] <= L->t[a] - x) a--;
    return a;
}
static int lad_at(const ladder_t *L, int i) { return L->t[i < 0 ? 0 : i >= L->n ? L->n - 1 : i]; }
static int strong_step(int s, int meter)  /* schwere Zählzeit: die Eins, in 4/4 und 6/8 auch die Taktmitte */
{
    return s == 0 || ((meter == M_44 || meter == M_68) && s == METER_BLEN[meter] / 2);
}
static int span_strong(int a, int b, int meter) { int s; for (s = a; s < b; s++) if (strong_step(s, meter)) return 1; return 0; }

/* der Plan eines Riffs: Akkorde und ihre Dauer (harmonischer Rhythmus) */
typedef struct { int8_t ch[8]; uint8_t cd[8], n, bars, kn; } hplan_t;
static void plan_build(hplan_t *H, const int8_t *ker, int kn, int d, int minb, int want8)   /* jeder Akkord d Takte */
{
    int i, n = kn, sum, tgt, k = 0;
    for (i = 0; i < kn; i++) { H->ch[i] = ker[i]; H->cd[i] = (uint8_t)d; }
    sum = kn * d;
    while ((sum < minb || (want8 && sum == 4)) && n * 2 <= 8) {   /* zu kurz: die Folge noch einmal */
        for (i = 0; i < n; i++) { H->ch[n + i] = H->ch[i]; H->cd[n + i] = H->cd[i]; }
        n *= 2; sum *= 2;
    }
    tgt = sum <= 2 && minb == 2 ? 2 : sum <= 4 ? 4 : 8;   /* (2 Takte nur, wenn die Tabelle sie will) */
    while (sum < tgt) { H->cd[k]++; sum++; k += kn; if (k >= n) k = 0; }   /* die Tonika (je Durchgang) länger */
    while (sum > tgt) {                                           /* zu lang: der längste (späteste) Akkord kürzer */
        int j = 0;
        for (i = 1; i < n; i++) if (H->cd[i] >= H->cd[j]) j = i;
        sum -= H->cd[j] > 2 ? H->cd[j] / 2 : 1;
        H->cd[j] = (uint8_t)(H->cd[j] > 2 ? H->cd[j] / 2 : H->cd[j] - 1);
    }
    H->n = (uint8_t)n; H->bars = (uint8_t)sum; H->kn = (uint8_t)kn;
}
static void v2_plan(hplan_t *H, const int8_t *ker, int kn, int min_d, const style_tab_t *T)
{
    static const uint8_t D[3] = {1, 2, 4};
    int d = D[wpick(T->cdur_w, 3)], want = wpick(T->rbars_w, 3);
    if (d < min_d) d = min_d;
    plan_build(H, ker, kn, d, want == 0 ? 2 : 4, want == 2);
}
static int plan_cycle(const hplan_t *H)  /* Takte eines Durchgangs durch die Folge (kn Akkorde) */
{
    int i, s = 0;
    for (i = 0; i < H->kn && i < H->n; i++) s += H->cd[i];
    return s;
}
static int plan_chord(const hplan_t *H, int bar, int *first)   /* der Akkord im Takt bar; first: der erste Takt des Akkords */
{
    int j, acc = 0;
    for (j = 0; j < H->n; j++) {
        if (bar < acc + H->cd[j]) { if (first) *first = bar == acc; return j; }
        acc += H->cd[j];
    }
    if (first) *first = 0;
    return H->n - 1;
}
static riff_t riff_blank;                /* ein leeres Riff (alles aus): einmal gebaut, dann kopiert */
static void v2_clear(riff_t *R, const hplan_t *H, int meter)
{
    int k;
    if (riff_blank.blen == 0) {
        int s;
        for (s = 0; s < RIFF_STEPS; s++) { for (k = 0; k < 3; k++) riff_blank.n[s][k] = -1; riff_blank.lead[s] = -1; }
        riff_blank.blen = 16;
    }
    *R = riff_blank;
    R->bars = H->bars; R->meter = (uint8_t)meter; R->blen = METER_BLEN[meter & 3];
    R->nch = H->n; R->kshow = H->kn;
    for (k = 0; k < 8; k++) { R->ch[k] = k < H->n ? H->ch[k] : 0; R->cd[k] = k < H->n ? H->cd[k] : 0; }
    R->half = 0; R->base = 0xFF; R->ops = 0;
}

/* Konturen in Leiterschritten (die Kontur fällt bei Vorzeichen +1) und die Zellen des Motivs im Takt (Motiv 2, 3, 4 Töne) */
static const int8_t CONT[CT_N][4] = {{0, -1, -2, -3}, {0, 1, 0, -1}, {0, 2, 0, 2}, {0, 0, 1, 0}};
static const uint8_t MSEG[4][3][4] = {
    {{0, 8, 99, 99}, {0, 6, 12, 99}, {0, 4, 8, 12}},       /* 4/4: Halbe, 3+3+2, Viertel */
    {{0, 6, 99, 99}, {0, 4, 8, 99}, {0, 3, 6, 9}},         /* 3/4 */
    {{0, 6, 99, 99}, {0, 6, 9, 99}, {0, 3, 6, 9}},         /* 6/8 */
    {{0, 8, 99, 99}, {0, 4, 8, 99}, {0, 4, 8, 11}}};       /* 7/8 */
static void v2_motif(const style_tab_t *T, int *c, int *m, int *sg)
{
    int k = cpick(3), s = cpick(2);
    *c = wpick(T->contour_w, CT_N);
    *m = *c == CT_WAVE ? 4 : *c == CT_FALL ? 3 + (k & 1) : *c == CT_PEND ? (s ? 4 : 2) : 2 + k;
    *sg = *c == CT_FALL ? 1 : s ? 1 : -1;
}
/* ein Motivton auf einer Zelle: schwer = Akkordton; schwach = Skalenton, selten (Dichte) ein Reibungston als Durchgang,
 * nie zweimal hintereinander */
static int v2_cell_note(int x, int r, int strong, int mel, int *prevf, int lo, int hi)
{
    float roll = crand();
    if (strong && mel) x = mt_near(x, r, lo, hi);              /* (Melodie: in der Skala bleiben) */
    else if (strong) x = ct_near(x, r, lo, hi);
    else if (roll < v2_diss && !*prevf) {                      /* (Melodie: nur ein Reibungston aus der Skala) */
        int f = fric_near(x, r);
        x = f >= lo && f <= hi && (!mel || insc(f)) ? f : sc_near(x, r, lo, hi);
    }
    else if (is_fric(x, r) || !insc(x)) x = sc_near(x, r, lo, hi);
    *prevf = is_fric(x, r);
    return x;
}
/* Akkord-Tremolo (auch offen): Grundton, Quinte, oben das Motiv; die Lead in langen Tönen aus dem Motiv */
static void v2_chord_riff(riff_t *R, const hplan_t *H, int meter, int open)
{
    const style_tab_t *T = &STAB[st_now()];
    ladder_t L, LL;
    int c, m, sg, blen = METER_BLEN[meter], b, s, k, slot, first, prevf = 0, lpos = 0, sb = 0;
    v2_clear(R, H, meter);
    R->kind = open ? RK_OPEN : RK_CHORD;
    v2_motif(T, &c, &m, &sg);
    ladder(&L, 10, 30); ladder(&LL, 22, 40);
    const uint8_t *seg = MSEG[meter & 3][m - 2];
    int anchor = ct_near(17, H->ch[0], 12, 24), la = ct_near(anchor + 12, H->ch[0], 24, 38);
    for (b = 0; b < R->bars; b++) {
        int cell[4], r;
        slot = plan_chord(H, b, &first);
        r = H->ch[slot];
        if (first && b) { anchor = ct_near(anchor, r, 12, 24); la = ct_near(la, r, 24, 38); }   /* Stimmführung */
        if (first) { lpos = 0; sb = 0; } else sb++;
        for (k = 0; k < (open ? 1 : m); k++) {               /* offen: ein Motivton je Takt, die Kontur über die Takte */
            int a = seg[k], e = k + 1 < m ? seg[k + 1] : blen;
            if (e > blen) e = blen;
            int x = lad_at(&L, lad_idx(&L, anchor) + sg * CONT[c][open ? sb % m : k]);
            cell[k] = v2_cell_note(x, r, open || span_strong(a, e, meter), 0, &prevf, 10, 30);
            if (!open && k > 0) {                                /* die Richtung des Motivs gilt in jedem Takt (das Einrasten */
                int d = CONT[c][k] - CONT[c][k - 1], dir = (d > 0) - (d < 0);   /*  auf die Akkordtöne darf sie nicht drehen) */
                dir *= sg;
                if (dir == 0) cell[k] = cell[k - 1];
                else if ((cell[k] - cell[k - 1]) * dir <= 0) {
                    int t = cell[k - 1] + dir, strong = span_strong(a, e, meter);
                    while (t >= 10 && t <= 30 && !(strong ? is_ct(t, r) : insc(t) && !is_fric(t, r))) t += dir;
                    cell[k] = t >= 10 && t <= 30 ? t : cell[k - 1];   /* (am Rand der Lage: liegen bleiben) */
                }
            }
        }
        /* die Lead: ein langer Ton je Takt (Akkord 2+ Takte) oder je halben Takt, die Kontur über die Takte */
        int l1 = ct_near(lad_at(&LL, lad_idx(&LL, la) + sg * CONT[c][lpos % m]), r, 22, 40);
        int l2 = H->cd[slot] == 1 ? ct_near(lad_at(&LL, lad_idx(&LL, la) + sg * CONT[c][(lpos + 1) % m]), r, 22, 40) : l1;
        lpos += H->cd[slot] == 1 ? 2 : 1;
        for (s = 0; s < blen; s++) {
            int st = b * blen + s, ki = 0;
            while (ki + 1 < m && s >= seg[ki + 1]) ki++;
            R->n[st][0] = (int8_t)r; R->n[st][1] = (int8_t)(r + v2_fifth(r)); R->n[st][2] = (int8_t)cell[open ? 0 : ki];
            R->root[st] = (int8_t)r;
            R->lead[st] = (int8_t)(s < blen / 2 ? l1 : l2);
            if (open) R->ring[st] = (uint8_t)(s == 0 && (first || (b & 1) == 0));   /* offen: anschlagen, lange klingen */
        }
    }
}
/* eine Melodie mit Ziel: E Töne zu je u Schritten; Frage (1. Hälfte) endet auf der Quinte, Antwort auf dem Grundton;
 * meist Sekundschritte, nach einem Sprung Gegenbewegung; die Kontur aus der Stiltabelle */
static void v2_melody(int8_t *mel, int E, int u, int blen, int meter, const hplan_t *H, int lo, int hi)
{
    const style_tab_t *T = &STAB[st_now()];
    ladder_t L;
    int c, m, sg, e, half = E / 2, idx, idx0, leap = 0, prevf = 0;
    ladder(&L, lo, hi);
    v2_motif(T, &c, &m, &sg);
    (void)m;
    idx0 = lad_idx(&L, ct_near(c == CT_FALL ? hi - 3 : (lo + hi) / 2, H->ch[0], lo, hi));
    idx = idx0;
    for (e = 0; e < E; e++) {
        int st = e * u, bar = st / blen, r = H->ch[plan_chord(H, bar, 0)], pos = e % half, want, mv, x;
        float r1 = crand();
        if (pos == 0) idx = idx0;                                /* die Antwort beginnt wie die Frage */
        switch (c) {
        case CT_FALL: want = idx0 - sg * (4 * pos / (half > 1 ? half - 1 : 1)); break;
        case CT_WAVE: { int t = 2 * pos * 6 / (half > 1 ? half : 1); want = idx0 + sg * (t <= 6 ? t / 2 : 6 - t / 2); break; }
        case CT_PEND: want = idx0 + ((pos & 1) ? 2 * sg : 0); break;
        default: want = idx0 + ((pos & 3) == 2 ? sg : 0); break;
        }
        mv = want - idx;
        if (leap) { mv = leap > 0 ? -1 : 1; leap = 0; }          /* nach dem Sprung: Gegenbewegung */
        else if (r1 < 0.12f && (mv >= 2 || mv <= -2)) { mv = mv > 3 ? 3 : mv < -3 ? -3 : mv; leap = mv; }
        else mv = mv > 1 ? 1 : mv < -1 ? -1 : mv;
        idx += mv;
        if (idx < 0) idx = 1;
        if (idx > L.n - 1) idx = L.n - 2;
        x = lad_at(&L, idx);
        if (pos == half - 2 && e < half) x = mt_near(x, r, lo, hi);   /* das Ziel kommt: ein Akkordton davor */
        if (pos == half - 1) {                                    /* Frage: Quinte, Antwort: Grundton */
            int tgt = e < half ? r + v2_fifth(r) : r;
            while (tgt < lo) tgt += 12;
            while (tgt > hi) tgt -= 12;
            int a = tgt, bdd = 99, o;
            for (o = -24; o <= 24; o += 12) { int p = tgt + o; if (p >= lo && p <= hi) { int d = p > x ? p - x : x - p; if (d < bdd) { bdd = d; a = p; } } }
            if (!insc(a)) a = mt_near(a, r, lo, hi);          /* (Custom-Skala ohne diesen Ton) */
            x = a; prevf = 0;
            idx = lad_idx(&L, x);
        } else x = v2_cell_note(x, r, span_strong(st % blen, st % blen + u, meter), 1, &prevf, lo, hi);
        mel[e] = (int8_t)x;
    }
}
/* Pedalton: der tiefe Grundton des Akkords schlägt mit, darüber eine Melodie mit Ziel in Achteln */
static void v2_pedal_riff(riff_t *R, const hplan_t *H, int meter)
{
    static int8_t mel[64];
    int blen = METER_BLEN[meter], E, e, s;
    v2_clear(R, H, meter);
    R->kind = RK_PEDAL;
    E = R->bars * blen / 2;
    v2_melody(mel, E, 2, blen, meter, H, 12, 29);
    for (e = 0; e < E; e++) {
        int bar = e * 2 / blen, r = H->ch[plan_chord(H, bar, 0)], lb = mel[(bar * blen) / 2];
        for (s = 0; s < 2; s++) {
            int st = e * 2 + s;
            R->n[st][0] = (int8_t)pc12(r); R->n[st][1] = mel[e]; R->n[st][2] = -1;
            R->root[st] = (int8_t)pc12(r);
            R->lead[st] = (int8_t)ct_near(lb + 12, r, 22, 40);   /* die Lead: ein langer Ton je Takt */
        }
    }
}
/* Melodie über den Akkorden: Grundton und Quinte bleiben, oben eine Tremolo-Melodie mit Ziel */
static void v2_melody_riff(riff_t *R, const hplan_t *H, int meter)
{
    static int8_t mel[64];
    int blen = METER_BLEN[meter], E, e, s;
    v2_clear(R, H, meter);
    R->kind = RK_MELODY;
    E = R->bars * blen / 2;
    v2_melody(mel, E, 2, blen, meter, H, 14, 31);
    for (e = 0; e < E; e++) {
        int bar = e * 2 / blen, r = H->ch[plan_chord(H, bar, 0)], lb = mel[(bar * blen) / 2];
        for (s = 0; s < 2; s++) {
            int st = e * 2 + s;
            R->n[st][0] = (int8_t)r; R->n[st][1] = (int8_t)(r + v2_fifth(r)); R->n[st][2] = mel[e];
            R->root[st] = (int8_t)r;
            R->lead[st] = (int8_t)ct_near(lb + 12, r, 22, 40);
        }
    }
}
/* Volksweise über dem Bordun: Grundton und Quinte des Akkords liegen, oben die Melodie; je neuer Ton ein Anschlag */
static void v2_folk_riff(riff_t *R, const hplan_t *H, int meter)
{
    static int8_t mel[64];
    int blen = METER_BLEN[meter], u = beat_len(meter) / 2, E, e, s;
    v2_clear(R, H, meter);
    R->kind = RK_FOLK;
    E = R->bars * blen / u;
    v2_melody(mel, E, u, blen, meter, H, 12, 27);
    for (e = 0; e < E; e++) {
        int bar = e * u / blen, r = H->ch[plan_chord(H, bar, 0)], lb = mel[(bar * blen) / u];
        for (s = 0; s < u; s++) {
            int st = e * u + s;
            R->n[st][0] = (int8_t)pc12(r); R->n[st][1] = (int8_t)(pc12(r) + v2_fifth(r)); R->n[st][2] = mel[e];
            R->root[st] = (int8_t)pc12(r);
            R->lead[st] = (int8_t)ct_near(lb + 12, r, 22, 40);
            R->ring[st] = (uint8_t)(st == 0 || (s == 0 && mel[e] != mel[e - 1]) || (s == 0 && st % blen == 0));
        }
    }
}
/* Arpeggio über dem Kern (Atmo-Bridge, Intro, Outro): die Töne des Akkords nacheinander, jeder klingt weiter */
static void v2_arp_riff(riff_t *R, const hplan_t *H, int meter)
{
    static const uint8_t PAT[4][6] = {{0, 2, 3, 4, 3, 2}, {0, 1, 2, 3, 2, 1}, {0, 3, 2, 4, 2, 3}, {0, 2, 4, 2, 3, 2}};
    int pi = cpick(4), b, e, s, k, blen = METER_BLEN[meter], la = -1;
    v2_clear(R, H, meter);
    R->kind = RK_ARP;
    for (b = 0; b < R->bars; b++) {
        int r = H->ch[plan_chord(H, b, 0)], th = v2_third(r);
        int v[5] = {r, r + v2_fifth(r), r + 12, r + 12 + th, r + 14};
        la = ct_near(la < 0 ? r + 24 + th : la, r, 22, 40);
        for (e = 0; e < blen / 2; e++) {
            int idx = PAT[pi][(b * (blen / 2) + e) % 6], str = idx < 2 ? 0 : idx == 2 ? 1 : 2, st0 = b * blen + e * 2;
            for (s = 0; s < 2; s++) { for (k = 0; k < 3; k++) R->n[st0 + s][k] = -2; R->root[st0 + s] = (int8_t)r; R->lead[st0 + s] = (int8_t)la; }
            R->n[st0][str] = (int8_t)v[idx];
            R->ring[st0] = 1;
        }
    }
}

/* Neoklassisch (Symphonic): Powerchord unten, oben 16tel-Arpeggien durch den Akkord; die Figur bleibt je Riff gleich
 * (das Motiv), sie folgt den Akkorden; die Lead hält je Takt einen Akkordton */
static void v2_neo_riff(riff_t *R, const hplan_t *H, int meter)
{
    static const int8_t FIG[3][6] = {{0, 1, 2, 3, 2, 1}, {0, 1, 2, 3, 3, 2}, {3, 2, 1, 0, 1, 2}};   /* auf und ab, auf, ab und auf */
    int f = cpick(3), blen = METER_BLEN[meter], b, s, la = -1;
    v2_clear(R, H, meter);
    R->kind = RK_NEO;
    for (b = 0; b < R->bars; b++) {
        int r = H->ch[plan_chord(H, b, 0)], th = v2_third(r), fi = v2_fifth(r);
        int arp[4] = {r + 12, r + 12 + (th ? th : 7), r + 12 + fi, r + 24};
        la = ct_near(la < 0 ? r + 24 + (th ? th : 7) : la, r, 22, 40);
        for (s = 0; s < blen; s++) {
            int st = b * blen + s;
            R->n[st][0] = (int8_t)r; R->n[st][1] = (int8_t)(r + fi); R->n[st][2] = (int8_t)arp[FIG[f][s % 6]];
            R->root[st] = (int8_t)r; R->lead[st] = (int8_t)la;
        }
    }
}
/* Dissonante Zellen (Dissonant): je Gruppe eine Zelle aus kleiner Sekunde, Tritonus, großer Septime; die Zellenfolge
 * ist das Motiv und kehrt jeden Takt wieder, ihr Grundton folgt der Achse (der Folge) */
static void v2_disso_riff(riff_t *R, const hplan_t *H, int meter)
{
    static const int8_t SH[6][3] = {{0, 1, 6}, {0, 6, 11}, {0, 1, 13}, {0, 5, 6}, {0, 6, 7}, {0, 3, 6}};
    static const int8_t AXO[4] = {0, 6, 1, 3};                   /* Versatz der Gruppen auf der Achse */
    static const uint8_t GR[4][3] = {{6, 6, 4}, {4, 4, 4}, {6, 6, 0}, {4, 4, 6}};
    int blen = METER_BLEN[meter], b, g, s, k, sh[3], ax[3];
    v2_clear(R, H, meter);
    R->kind = RK_DISSO;
    for (g = 0; g < 3; g++) { sh[g] = cpick(6); ax[g] = g ? AXO[cpick(4)] : 0; }
    for (b = 0; b < R->bars; b++) {
        int r = H->ch[plan_chord(H, b, 0)], pos = 0;
        for (g = 0; g < 3 && pos < blen; g++) {
            int len = GR[meter & 3][g], rr = r + ax[g];
            if (!len) continue;
            if (pos + len > blen || g == 2) len = blen - pos;
            for (s = 0; s < len; s++) {
                int st = b * blen + pos + s;
                for (k = 0; k < 3; k++) R->n[st][k] = (int8_t)(rr + SH[sh[g]][k]);
                R->root[st] = (int8_t)r;
                R->lead[st] = (int8_t)(r + 24 + 11);              /* die Lead: die große Septime über der Achse, lange */
            }
            pos += len;
        }
    }
}

/* ------------------------------------------------------------------ Varianten (B, A', A'') */
static int v2_melstr(const riff_t *R) { return R->kind == RK_PEDAL ? 1 : 2; }   /* die Saite mit Oberstimme / Melodie */
/* Läufe gleicher Töne neu setzen: schwer (ein Lauf über eine schwere Zählzeit) = Akkordton, sonst Skalenton ohne Reibung */
static void v2_resnap(riff_t *V, int b, int str, int r)
{
    int blen = V->blen ? V->blen : 16, s = 0;
    while (s < blen) {
        int st = b * blen + s, x = V->n[st][str], e = s;
        while (e < blen && V->n[b * blen + e][str] == x) e++;
        if (x >= 0) {
            int y = span_strong(s, e, V->meter & 3) ? ct_near(x, r, 10, 34) : sc_near(x, r, 10, 34), q;
            for (q = s; q < e; q++) V->n[b * blen + q][str] = (int8_t)y;
        }
        s = e;
    }
}
static void v2_apply(riff_t *V, int ops)
{
    int blen = V->blen ? V->blen : 16, last = V->bars - 1, s, str = v2_melstr(V), b;
    int shift = V->kind == RK_ARP || V->kind == RK_NEO || V->kind == RK_DISSO;   /* Formen, die verschoben statt neu gesetzt werden */
    if (shift) { ops &= 1 << OP_TURN | 1 << OP_HALF | 1 << OP_OCT; if (!ops) ops = 1 << OP_OCT; }
    if (shift && (ops >> OP_TURN & 1)) {                         /* Turnaround: der letzte Takt verschoben auf bVII oder V */
        int r0 = V->root[last * blen], rn = crand() < 0.6f ? 10 : 7, d, k;
        if (pc12(r0) == rn) rn = rn == 10 ? 7 : 10;
        d = rn - pc12(r0);
        if (d > 6) d -= 12;
        if (d < -6) d += 12;
        for (s = 0; s < blen; s++) {
            int st = last * blen + s;
            V->root[st] = (int8_t)rn;
            for (k = 0; k < 3; k++) if (V->n[st][k] >= 0) { int x = V->n[st][k] + d; V->n[st][k] = (int8_t)(x < 0 ? x + 12 : x > 48 ? x - 12 : x); }
            if (V->lead[st] >= 0) V->lead[st] = (int8_t)ct_near(V->lead[st], rn, 22, 46);
        }
        ops &= ~(1 << OP_TURN);
    }
    if (ops >> OP_INV & 1)                                       /* die Oberstimme umkehren (um ihren ersten Ton je Takt) */
        for (b = 0; b < V->bars; b++) {
            int a = V->n[b * blen][str], r = V->root[b * blen];
            if (a < 0) continue;
            for (s = 0; s < blen; s++) { int st = b * blen + s, x = V->n[st][str]; if (x >= 0) { x = 2 * a - x; V->n[st][str] = (int8_t)(x < 10 ? x + 12 : x > 34 ? x - 12 : x); } }
            v2_resnap(V, b, str, r);
        }
    if (ops >> OP_OCT & 1) {                                     /* eine Oktave höher (Oberstimme und Lead) */
        int hi = 0;
        for (s = 0; s < V->bars * blen; s++) if (V->n[s][str] > hi) hi = V->n[s][str];
        if (hi + 12 <= 40) for (s = 0; s < V->bars * blen; s++) if (V->n[s][str] >= 0) V->n[s][str] = (int8_t)(V->n[s][str] + 12);
        for (s = 0; s < V->bars * blen; s++) if (V->lead[s] >= 0 && V->lead[s] + 12 <= 46) V->lead[s] = (int8_t)(V->lead[s] + 12);
    }
    if (ops >> OP_TURN & 1) {                                    /* der letzte Takt als Turnaround zurück zur i: bVII oder V */
        int r0 = V->root[last * blen], rn = crand() < 0.6f ? 10 : 7;
        if (pc12(r0) == rn) rn = rn == 10 ? 7 : 10;
        for (s = 0; s < blen; s++) {
            int st = last * blen + s;
            V->root[st] = (int8_t)rn;
            if (V->n[st][0] >= 0) V->n[st][0] = (int8_t)rn;
            if (str == 2 && V->n[st][1] >= 0) V->n[st][1] = (int8_t)(rn + v2_fifth(rn));
            if (V->lead[st] >= 0) V->lead[st] = (int8_t)ct_near(V->lead[st], rn, 22, 46);
        }
        v2_resnap(V, last, str, rn);
        if (V->kind == RK_CHORD || V->kind == RK_OPEN)            /* die Oberstimme ganz im Akkord */
            for (s = 0; s < blen; s++) { int st = last * blen + s; if (V->n[st][2] >= 0) V->n[st][2] = (int8_t)ct_near(V->n[st][2], rn, 10, 40); }
    }
    if (ops >> OP_CELL & 1) {                                    /* die letzte Zelle: ein anderer Akkordton */
        int a = blen - blen / 4, r = V->root[last * blen + a], x = V->n[last * blen + a][str], y;
        if (x >= 0) {
            y = ct_near(x + 3, r, 10, 40);
            if (y == x) y = ct_near(x - 3, r, 10, 40);
            for (s = a; s < blen; s++) V->n[last * blen + s][str] = (int8_t)y;
        }
    }
    if (ops >> OP_HALF & 1) V->half = 1;                         /* der Rhythmus halbiert */
}
static int v2_variant(int base, int ops)  /* das Fach der Variante (gleiche gibt es nur einmal); voll: eine Variante desselben */
{                                        /*  Riffs (sonst das Original) */
    int i, alt = base;
    for (i = R_V0; i < R_N; i++) if (riffs[i].base == base) alt = i;
    for (i = R_V0; i < R_N; i++) {
        if (riffs[i].base == base && riffs[i].ops == ops) return i;
        if (riffs[i].base == 0xFF) {
            riffs[i] = riffs[base];
            v2_apply(&riffs[i], ops);
            riffs[i].base = (uint8_t)base; riffs[i].ops = (uint8_t)ops;
            return i;
        }
    }
    return alt;
}
static int v2_ops(const style_tab_t *T, int end, float chaos)   /* die Operatoren einer Variante (end: am Phrasenende) */
{
    int a = wpick(T->op_w, OP_N), b = wpick(T->op_w, OP_N), o = end ? 1 << OP_TURN : 0;
    float r = crand();
    o |= 1 << a;
    if (r < 0.2f + 0.5f * chaos) o |= 1 << b;
    return o;
}

static void add_part_t(int type, int bars, int feel, int riff, int lead, int tmul);
static void style_sound(int st);
#define V2_SPEC 16                       /* el >= V2_SPEC: eine Variante, die erst nach den Riffs entsteht */
/* Der Bau in Schritten: compose_v2 legt die Struktur fest (Form, Kern, Pläne, Phrasen, Übergänge); die Riffs und Varianten
 * entstehen danach einzeln (v2_work_one, eins je Audioblock oder sofort, wenn ein Teil sie braucht). Die Reihenfolge ist
 * fest und der Zufall läuft weiter (srng): das Ergebnis ist dasselbe wie am Stück gebaut. */
static hplan_t v2_H[4];
static uint8_t v2_kind[4], v2_mtr[4];             /* je Fach: Rifftyp, Taktart */
static uint8_t v2_order[4], v2_norder, v2_next;    /* die Riffs in der Reihenfolge ihres ersten Einsatzes */
static uint8_t spec_b[32], spec_o[32], v2_nspec, v2_vnext;   /* die Varianten: Fach und Operatoren */
static void v2_build_riff(int i)
{
    riff_t *R = &riffs[i];
    const hplan_t *H = &v2_H[i];
    int me = v2_mtr[i];
    switch (v2_kind[i]) {
        case RK_PEDAL: v2_pedal_riff(R, H, me); break;
        case RK_MELODY: v2_melody_riff(R, H, me); break;
        case RK_FOLK: {                                     /* Bordun: ein liegender Akkord (der erste der Folge) */
            hplan_t B = *H;
            B.n = 1; B.cd[0] = B.bars; B.kn = 1;
            v2_folk_riff(R, &B, me);
            break;
        }
        case RK_ARP: v2_arp_riff(R, H, me); break;
        case RK_NEO: v2_neo_riff(R, H, me); break;
        case RK_DISSO: v2_disso_riff(R, H, me); break;
        case RK_OPEN: v2_chord_riff(R, H, me, 1); break;
        default: v2_chord_riff(R, H, me, 0); break;
    }
    R->base = 0xFE;                                         /* (ein Original, gebaut) */
}
static void v2_build_var(int sp)          /* eine Variante bauen und in den Phrasen eintragen */
{
    int i, k, b = spec_b[sp], slot = v2_variant(b, spec_o[sp]);
    for (i = 0; i < nparts; i++) for (k = 0; k < 4; k++) if (parts[i].el[k] == V2_SPEC + sp) parts[i].el[k] = (uint8_t)slot;
}
static int v2_work_one(void)              /* ein Bauschritt; 0: alles fertig */
{
    if (v2_next < v2_norder) { v2_build_riff(v2_order[v2_next++]); return 1; }
    if (v2_vnext < v2_nspec) { v2_build_var(v2_vnext++); return 1; }
    return 0;
}
static void v2_finish(void) { while (v2_work_one()) {} }
static int v2_ready(const part_t *p)      /* alle Riffs des Teils sind gebaut */
{
    int k;
    for (k = 0; k < p->nel && k < 4; k++) if (p->el[k] >= V2_SPEC || riffs[p->el[k]].base == 0xFF) return 0;
    return 1;
}
/* ------------------------------------------------------------------ Songformen 0.9 (je Stil, nach den Hörstellen A3)
 * Die Form von 0.8 bleibt für alte Favoriten (form_ver 0, gemerkt in fav.rsv[0]). Die Eingriffe kommen nach der Struktur
 * von Generator v2 und ziehen aus einem eigenen Zufall: die Riffs bleiben Note für Note dieselben (Vergleich alt gegen neu).
 * Jeder Eingriff ist ein Bit (Hörproben: FROST_FORMOPS), damit jede hörbare Änderung einzeln zuzuordnen ist. */
static uint8_t form_ver = EN_FORM_NOW;
#if defined(EN_HOST) || defined(PLAT_HOST)
static int en_form_force = -1;          /* Hörproben: FROST_FORM=0/1 */
static uint32_t form_ops = 0xFFFFFFFFu;  /* Hörproben: FROST_FORMOPS=Bits */
#define FORM_OP(b) (form_ops >> (b) & 1u)
#else
#define FORM_OP(b) 1
#endif
static int part_ins(int at, const part_t *src)   /* einen Teil einfügen (vor at); -1: voll */
{
    int i;
    if (nparts >= MAXPARTS || at < 0 || at > nparts) return -1;
    for (i = nparts; i > at; i--) parts[i] = parts[i - 1];
    parts[at] = *src; nparts++;
    return at;
}
static int is_main(int t) { return t == PT_A || t == PT_B || t == PT_C || t == PT_CLIMAX; }
static int first_of(int type, int riff, int from)   /* der erste Teil ab from (type < 0: jeder Typ; riff < 0: jedes Riff) */
{
    int i;
    for (i = from; i < nparts; i++) if ((type < 0 || parts[i].type == type) && (riff < 0 || parts[i].riff == riff)) return i;
    return -1;
}
static int last_climax(void)             /* der Beginn des letzten Höhepunkts (verbundene Höhepunkte zählen als einer) */
{
    int i;
    for (i = nparts - 1; i >= 0; i--) if (parts[i].type == PT_CLIMAX) { while (i > 0 && parts[i - 1].type == PT_CLIMAX && parts[i].link) i--; return i; }
    return -1;
}
static void quiet_part(part_t *q, int type, int riff_el, int bars, int intens)   /* ein ruhiger Teil ohne Drums, ein Durchlauf */
{
    int k;
    q->type = (uint8_t)type; q->bars = (uint8_t)bars; q->feel = FE_NONE; q->nel = 1; q->lead = 0; q->intens = (uint8_t)intens;
    q->trans = TR_DIRECT; q->link = 0; q->thin = 0; q->fade = 0; q->harm = 0; q->lmask = 0x0F; q->tmul = 100;
    q->hrate = 0; q->solo1 = 0; q->ldel = 0; q->garp = 0; q->gout = 0; q->lsoft = 0;
    for (k = 0; k < 4; k++) q->el[k] = (uint8_t)riff_el;
}
static void form_v09(uint32_t seed, int st)
{
    uint32_t fr = seed ^ 0xF0E09A11u;
    int i, j, k;
    fr ^= fr >> 16; fr *= 0x7FEB352Du; fr ^= fr >> 15; fr *= 0x846CA68Bu; fr ^= fr >> 16; fr |= 1u;
    xr(&fr);
    switch (st) {
    case ST_RAW:
        /* Riff B mit eigener Rhythmik: die Rhythmusgitarren halb so schnell (gegen den Tremolo-Puls von A) */
        if (FORM_OP(0)) for (i = 0; i < nparts; i++) if (parts[i].type == PT_B) parts[i].hrate = 1;
        /* das Anfangsriff gelegentlich nach dem Höhepunkt zurück, ohne Drums (ein Durchlauf, vor dem Outro) */
        if (FORM_OP(1) && xr(&fr) % 100u < 50u) {
            int c = last_climax(), a = first_of(PT_A, R_A, 0), e;
            for (e = c; e >= 0 && e + 1 < nparts && parts[e + 1].type == PT_CLIMAX; e++) {}
            if (c >= 0 && a >= 0 && e + 1 < nparts && parts[e + 1].type == PT_OUTRO) {
                part_t q = parts[a]; int rb = v2_H[R_A].bars < 4 ? 8 : v2_H[R_A].bars;
                quiet_part(&q, PT_BRIDGE, parts[a].el[0], rb, 2); q.riff = R_A;   /* (ein ruhiger Teil, kein Hauptteil) */
                parts[e].trans = TR_DIRECT; parts[e].fade = 0;
                part_ins(e + 1, &q);
            }
        }
        break;
    case ST_ATMO:
        /* vor dem letzten Anstieg: 4 Takte Fläche und eine Gitarre, dann 4 Takte mit der zweiten, dann die schnellen Drums */
        if (FORM_OP(0)) {
            int c = last_climax(), s0;
            while (c > 1 && parts[c].link) c--;               /* der letzte Anstieg beginnt, wo sein Bogen beginnt */
            for (s0 = c; s0 < nparts && parts[s0].type != PT_OUTRO; s0++) if (parts[s0].feel == FE_BLAST) { c = s0; break; }   /* (Hörurteil 20.12.:
                                                                 direkt vor dem Blast; Halftime davor setzt wie früher ein) */
            if (c > 1 && nparts + 2 <= MAXPARTS && parts[c - 1].type != PT_INTRO) {
                part_t q1 = parts[c], q2;
                quiet_part(&q1, PT_BRIDGE, parts[c].el[0], 4, 2); q1.riff = parts[c].riff; q1.solo1 = 1;
                q2 = q1; q2.solo1 = 0; q2.intens = 3;
                parts[c - 1].thin = 0; parts[c - 1].trans = TR_DIRECT; parts[c].link = 0;
                part_ins(c, &q2); part_ins(c, &q1);
            }
        }
        break;
    case ST_SYMPH: {
        /* das Hauptthema nach der Bridge erst andeuten (ein Durchlauf, Halftime, ohne Lead); die volle Rückkehr erst im letzten
         * Höhepunkt; das Outro gehört dem Chor (die Gitarren schweigen) */
        int b = first_of(PT_BRIDGE, -1, 0), c = last_climax();
        if (FORM_OP(0) && b >= 0) {
            int a0 = first_of(PT_A, R_A, 0), h = -1;
            for (i = b + 1; i < nparts && (c < 0 || i < c); i++) if (parts[i].riff == R_A && parts[i].type != PT_CLIMAX) {
                if (h < 0) {                                  /* die Andeutung */
                    int rb = v2_H[R_A].bars < 4 ? 4 : v2_H[R_A].bars;
                    h = i; parts[i].nel = 1; parts[i].bars = (uint8_t)rb; parts[i].feel = FE_HALF; parts[i].lead = 0;
                    parts[i].intens = 2; parts[i].link = 0;
                    {   int v = a0 >= 0 ? parts[a0].el[0] : R_A;   /* die Andeutung: eine Variante von A (A'), wenn es eine gibt */
                        if (a0 >= 0) for (k = 0; k < parts[a0].nel && k < 4; k++) if (parts[a0].el[k] != R_A) { v = parts[a0].el[k]; break; }
                        for (k = 0; k < 4; k++) parts[i].el[k] = (uint8_t)v; }
                } else {                                      /* weitere Rückkehr vor dem Höhepunkt: das Gegenthema (C) */
                    int cc = first_of(-1, R_C, 0);
                    if (cc >= 0) { parts[i].riff = R_C; for (k = 0; k < 4; k++) parts[i].el[k] = parts[cc].el[k]; }
                }
            }
        }
        if (FORM_OP(1)) for (i = 0; i < nparts; i++) if (parts[i].type == PT_OUTRO) parts[i].gout = 1;
        break;
    }
    case ST_DSBM:
        /* bei der Wiederkehr eines Riffs: die hohe melodische Antwort (Lead) einen Schlag später; die Pausen bleiben */
        if (FORM_OP(0)) for (i = 1; i < nparts; i++) if (is_main(parts[i].type) && parts[i].lead) {   /* (nur wo die Lead spielt) */
            for (j = 0; j < i; j++) if (is_main(parts[j].type) && parts[j].riff == parts[i].riff) { parts[i].ldel = 1; break; }
        }
        break;
    case ST_GAZE: {
        /* das Arpeggio-Motiv über den Wechsel zu langen Akkorden erhalten (die Lead spielt es weiter) und beim zweiten Aufbau
         * unter dem Tremolo wieder aufgreifen */
        int a = -1, n = 0;
        for (k = 0; k < 4; k++) if (v2_kind[k] == RK_ARP) { a = k; break; }
        if (a < 0) break;
        {   /* die erste Bridge nach dem ersten Arpeggio: lange Akkorde, die Lead trägt das Motiv weiter */
            int fa = first_of(-1, a, 0), br = fa >= 0 ? first_of(PT_BRIDGE, -1, fa + 1) : -1;
            if (FORM_OP(0) && br > 0 && parts[br].riff != a) parts[br].garp = (uint8_t)(a + 1);
            /* der zweite Aufbau (nach der Bridge): der erste steigende Hauptteil, das Motiv unter dem Tremolo */
            if (FORM_OP(1) && br > 0) for (i = br + 1; i < nparts; i++)
                if (is_main(parts[i].type) && parts[i].intens > parts[i - 1].intens && parts[i].riff != a) { parts[i].garp = (uint8_t)(a + 1); break; }
            (void)n;
        }
        break;
    }
    case ST_ORTHO: {
        /* ein einzelnes Stopp-Achtel vor der (letzten) Wiederkehr des dichten Riffs A (in gut zwei von drei Songs); es bleibt der
         * einzige Stopp im Song, die Phrasen laufen durch */
        if (FORM_OP(0) && xr(&fr) % 100u < 70u) {
            int r = -1;
            for (i = nparts - 1; i >= 2 && r < 0; i--)
                if (parts[i].riff == R_A && is_main(parts[i].type) && parts[i - 1].riff != R_A && !parts[i].link && first_of(-1, R_A, 0) < i - 1) r = i;
            if (r > 0 && parts[r - 1].feel != FE_NONE) {
                for (i = 0; i < nparts; i++) if (parts[i].trans == TR_STOP) parts[i].trans = TR_DIRECT;   /* (ein einzelner Stopp im Song) */
                parts[r - 1].trans = TR_STOP; parts[r - 1].slen = SL_8; parts[r - 1].thin = 0;
            }
        }
        break;
    }
    case ST_NIGHT: {
        /* vor der letzten Fläche (Outro) der Anfang der ersten Glockenmelodie (Riff A), leise, 4 Takte; die Gitarren schweigen,
         * keine Drums, keine Akzente; danach klingt die Fläche frei aus (Hörurteil 20.12.) */
        int o = nparts - 1, a = first_of(-1, R_A, 0);
        if (a > 0 && !parts[a].lead) for (k = a; k < nparts; k++) if (parts[k].riff == R_A && parts[k].lead) { a = k; break; }
        if (FORM_OP(0) && o > 1 && a > 0 && parts[o].type == PT_OUTRO) {
            part_t q = parts[a];
            quiet_part(&q, PT_BRIDGE, R_A, 4, 1); q.riff = R_A; q.lead = 1; q.lmask = 0x0F; q.gout = 1; q.lsoft = 1;
            parts[o - 1].trans = TR_DIRECT;
            part_ins(o, &q);
        }
        break;
    }
    default: break;
    }
    /* Stopp-Achtel sparsam (alle Stile): höchstens eins je Song; die übrigen werden Viertel oder fallen weg (der Fluss läuft) */
    if (FORM_OP(7)) {
        int seen = 0;
        for (i = 0; i < nparts; i++) if (parts[i].trans == TR_STOP && parts[i].slen == SL_8 && seen++) {
            if (xr(&fr) & 1u) parts[i].slen = SL_4; else parts[i].trans = TR_DIRECT;
        }
    }
}

/* Chaos, Lead und Fills formen den Aufbau. Ein Song behält die Werte, mit denen er gebaut wurde (1.0): Regler wirken ab dem
 * nächsten Song, und ein Umbau mittendrin (Skala, Folge, Moll) ändert den Aufbau nicht mit. */
static int cs_chaos, cs_lead, cs_fills, cs_hold;
static void compose_v2(uint32_t seed)
{
    const style_tab_t *T = &STAB[st_now()];
    if (!cs_hold) { cs_chaos = par[P_CHAOS]; cs_lead = par[P_LEAD]; cs_fills = par[P_FILLS]; }
    float lead = (float)cs_lead * 0.01f, chaos = (float)cs_chaos * 0.01f;
    hplan_t *H = v2_H;
    int8_t ker[4], rel[4];
    int nspec = 0, i, k, m, m2, kn, ig, f = par[P_PROG], st = st_now();
    srng = seed ? seed : 1u;                                    /* (derselbe Seed, derselbe Song) */
    for (i = 0; i < 4; i++) xr(&srng);
    cur_mask = en_scale_mask(par[P_SCALE]);
    prog_built = par[P_PROG]; min_built = par[P_MINOR] != 0;
    v2_ct_init();
    m = meter_pick(); m2 = crand() < 0.3f + 0.4f * chaos ? meter_pick() : m;
    /* Struktur: Formvorlage, Intro, EINE Kernfolge, die verwandte Folge, die Pläne der vier Riffs */
    const stp_form_t *F = &T->form[cpick(T->nform)];
    ig = T->intro_g[0] + 2 * cpick((T->intro_g[1] - T->intro_g[0]) / 2 + 1);
    {
        int ix = 0, sw = 0;
        for (i = 0; i < T->nprog; i++) sw += T->prog[i].w;
        { int r = cpick(sw); for (i = 0; i < T->nprog; i++) { if (r < T->prog[i].w) { ix = i; break; } r -= T->prog[i].w; } }
        if (f >= 1 && f <= NPROG[st]) { for (i = 0; i < 4; i++) ker[i] = PROGS[st][f - 1][i]; kn = 4; }   /* ALGORITHM: die feste Folge ist der Kern */
        else { for (i = 0; i < 4; i++) ker[i] = T->prog[ix].ch[i]; kn = T->prog[ix].n; }
    }
    {
        int r = wpick(T->rel_w, 3), ok = 1;
        for (i = 0; i < 4; i++) rel[i] = ker[i];
        if (r < 2) {                                            /* eine Quarte oder kleine Terz höher */
            for (i = 0; i < kn; i++) { rel[i] = (int8_t)pc12(ker[i] + (r == 0 ? 5 : 3)); if (!min_built && !insc(rel[i])) ok = 0; }
            if (!ok) { r = 2; for (i = 0; i < 4; i++) rel[i] = ker[i]; }   /* (ohne Moll-Zwang: Akkorde außerhalb der Skala klängen vermindert) */
        }
        if (r == 2) {                                           /* zwei Akkorde getauscht */
            if (kn >= 3) { rel[1] = ker[2]; rel[2] = ker[1]; }
            else { rel[0] = ker[1]; rel[1] = ker[0]; }
        }
    }
    for (i = 0; i < 4; i++) v2_plan(&H[i], T->rrel[i] ? rel : ker, kn, T->rmin_cdur[i], T);
    if (!T->rrel[R_B] && crand() * 100.0f < (float)T->bcon && plan_cycle(&H[R_A]) == plan_cycle(&H[R_B])) {
        int da = plan_cycle(&H[R_A]) / (kn > 0 ? kn : 1), d = crand() < 0.5f ? da * 2 : da / 2;   /* B: dieselbe Folge, der Zyklus */
        if (d * kn > 8) d = da / 2;                                                                /*  doppelt oder halb so lang */
        if (d < 1 || d < T->rmin_cdur[R_B]) d = da * 2;
        if (d != da && d >= 1 && d * kn <= 8) plan_build(&H[R_B], ker, kn, d, 4, d * kn > 4);
    }
    for (i = 0; i < 4; i++) { v2_kind[i] = crand() * 100.0f < (float)T->rk_alt_p[i] ? T->rk_alt[i] : T->rk[i]; v2_mtr[i] = (uint8_t)(T->rmeter[i] == 1 ? m2 : T->rmeter[i] == 2 ? M_44 :
                                                                                            T->rmeter[i] == 3 ? (m2 != m ? m2 : m == M_78 ? M_44 : M_78) : m); }
    /* die Teile: Länge in ganzen Riff-Durchläufen, Phrasenmuster, Lead; je Song vielleicht ein Hauptteil mit drei Durchläufen */
    nparts = 0;
    int s3 = crand() * 100.0f < (float)T->short3 ? cpick(2) : -1;
    for (i = 0; i < F->n; i++) {
        const stp_part_t *q = &F->p[i];
        int ret = -1, j;
        int rb = H[q->riff].bars < 4 ? 4 : H[q->riff].bars, tgt = q->bars ? q->bars : ig, nel, bars, main = q->type == PT_A || q->type == PT_B ||
            q->type == PT_C || q->type == PT_CLIMAX;
        float lr = crand(), lf = crand(), l4 = crand();
        int ph = wpick((const uint8_t[]){(uint8_t)(T->phrase_w[0] + (int)(4.0f * (1.0f - chaos))), T->phrase_w[1],
                                          (uint8_t)(T->phrase_w[2] + (int)(4.0f * chaos))}, PH_N);
        if (tgt < rb) { nel = 1; bars = tgt; } else { nel = tgt / rb; if (nel > 4) nel = 4; bars = nel * rb; }
        if (main && nel == 2 && rb == 8 && l4 * 100.0f < (float)T->phr4_p) { nel = 4; bars = 32; }   /* vier Durchläufe: A A A B ... */
        if (main && nel == 4 && q->type != PT_CLIMAX && !q->link && s3 >= 0 && s3-- == 0) { nel = 3; bars = 3 * rb; }   /* 12 / 24 */
        add_part_t(q->type, bars, q->feel, q->riff, q->lead && lr * 100.0f < (float)q->lead * lead, q->tmul ? q->tmul : 100);
        part_t *p = &parts[nparts - 1];
        p->nel = (uint8_t)nel; p->intens = q->intens;
        p->link = (uint8_t)(q->link && nparts > 1 && parts[nparts - 2].riff == q->riff);
        for (k = 0; k < 4; k++) p->el[k] = q->riff;
        /* Rückkehr: ein Riff, das schon in einem Hauptteil gleicher Länge lief, kommt unverändert wieder (dieselben Phrasen
         * und Varianten); was sich ändert, sagt die Formvorlage (Feel, Lead) */
        if (main) for (j = 0; j < nparts - 1 && ret < 0; j++)
            if (parts[j].riff == q->riff && parts[j].nel == nel && parts[j].bars == bars &&
                (parts[j].type == PT_A || parts[j].type == PT_B || parts[j].type == PT_C || parts[j].type == PT_CLIMAX)) ret = j;
        if (ret >= 0) { for (k = 0; k < 4; k++) p->el[k] = parts[ret].el[k]; }
        else if (main && nspec < 30) {
#define SPEC(slot, end) do { spec_b[nspec] = q->riff; spec_o[nspec] = (uint8_t)v2_ops(T, end, chaos); p->el[slot] = (uint8_t)(V2_SPEC + nspec++); } while (0)
            if (nel == 1) SPEC(0, 1);                           /* ein Durchlauf: das Ende als Turnaround */
            else if (nel == 2) SPEC(1, 1);                      /* A A' */
            else if (nel == 3) SPEC(2, 1);                      /* A A A' */
            else if (ph == PH_AAAB) SPEC(3, 1);
            else if (ph == PH_AABA) SPEC(2, 0);
            else { SPEC(1, 0); SPEC(3, 1); }                    /* A A' A A'' */
#undef SPEC
        }
        p->lmask = (uint8_t)(nel == 1 || lf < 0.5f ? 0x0F : 0x0E);   /* die Lead setzt am Anfang einer Phrase ein */
        if (ret >= 0) p->lmask = parts[ret].lmask;
    }
    /* Raw: höchstens blast_max % der Takte mit Drums sind Blast (sonst wird ein kurzer Blast-Teil D-Beat; nie der erste Teil
     * nach dem Intro: Raw beginnt mit Blast) */
    for (k = 0; k < MAXPARTS; k++) {
        int drum = 0, blast = 0, j = -1, first = nparts > 1 && parts[0].type == PT_INTRO ? 1 : 0;
        for (i = 0; i < nparts; i++) if (parts[i].feel != FE_NONE && parts[i].type != PT_INTRO && parts[i].type != PT_OUTRO) {
            drum += parts[i].bars;
            if (parts[i].feel == FE_BLAST) { blast += parts[i].bars; if (parts[i].type != PT_CLIMAX && i != first && (j < 0 || parts[i].bars < parts[j].bars)) j = i; }
        }
        if (blast * 100 <= T->blast_max * drum || j < 0) break;
        parts[j].feel = FE_DBEAT;
    }
    /* der Übergang an jeder Teilgrenze: nach dem Intensitätssprung. Der Stopp nur vor einem anderen Riff (nie zwischen
     * Wiederholungen desselben Riffs), dreifach nach einer langen Blast-Passage; vor dem Höhepunkt gilt stop_cx (unten). */
    int blastrun = 0;                                       /* Takte Blast am Stück bis zum Ende dieses Teils */
    for (i = 0; i < nparts; i++) {
        part_t *p = &parts[i];
        const part_t *q = i + 1 < nparts ? &parts[i + 1] : 0;
        uint8_t w[TR_N];
        int d = q ? (int)q->intens - (int)p->intens : 0, cls = d <= -2 ? 0 : d == -1 ? 1 : d == 0 ? 2 : d == 1 ? 3 : 4, t, sum = 0;
        blastrun = p->feel == FE_BLAST ? blastrun + p->bars : 0;
        for (t = 0; t < TR_N; t++) {
            int v = T->trans_w[t] * TR_AFF[cls][t];
            if (t == TR_FILL1 || t == TR_FILLH || t == TR_ROLL) v = v * (cs_fills + 10) / 60;
            if ((t == TR_STOP || t == TR_HALF) && p->feel == FE_NONE) v = 0;     /* ohne Drums: nichts zu stoppen */
            if (t == TR_STOP && q) {
                if (q->type == PT_CLIMAX || q->riff == p->riff) v = 0;
                else if (blastrun >= 32) v *= 3;
            }
            if (q && q->type == PT_OUTRO && t != TR_DIRECT && t != TR_STOP && t != TR_HALF && t != TR_FILL1) v = 0;
            if (!q || p->type == PT_OUTRO) v = t == TR_DIRECT;
            w[t] = (uint8_t)(v > 255 ? 255 : v);
            sum += w[t];
        }
        p->trans = (uint8_t)(sum ? wpick(w, TR_N) : TR_DIRECT);
        if (q && q->link) p->trans = TR_DIRECT;                 /* ein Bogen: ohne Übergang weiter */
    }
    /* der Höhepunkt als eigenes Ereignis: davor 2 Takte ausgedünnt, dann mit Crash die Gegenstimme (rechte Gitarre in Terzen);
     * der Schluss: der Blast endet direkt im Outro oder die Drums bauen stufenweise ab */
    if (crand() * 100.0f < (float)T->pre_thin) {
        for (i = 1; i < nparts; i++) if (parts[i].type == PT_CLIMAX) {
            part_t *b = &parts[i - 1];
            if (b->feel != FE_NONE && b->type != PT_INTRO && b->bars >= 8) {
                b->thin = 1; b->trans = TR_DIRECT; parts[i].link = 0;
                for (k = i; k < nparts && parts[k].type == PT_CLIMAX; k++) parts[k].harm = 1;
            }
            break;
        }
    }
    if (crand() * 100.0f < (float)T->end_fade && nparts >= 2 && parts[nparts - 1].type == PT_OUTRO) {
        part_t *b = &parts[nparts - 2];
        if (b->feel != FE_NONE && b->bars >= 8) { b->fade = 1; b->trans = TR_DIRECT; }
    }
    {   /* der Stopp vor dem Höhepunkt (auch nach den ausgedünnten 2 Takten; nicht in einem Bogen) und die Länge jeder Pause.
         * Eigene Zufallsfolge: derselbe Seed bleibt sonst derselbe Song. */
        uint32_t sr = seed ^ 0x570B5EEDu;
        sr ^= sr >> 16; sr *= 0x7FEB352Du; sr ^= sr >> 15; sr *= 0x846CA68Bu; sr ^= sr >> 16; sr |= 1u;   /* (gemischt) */
        xr(&sr);
        if (xr(&sr) % 100u < T->stop_cx)
            for (i = 1; i < nparts; i++) if (parts[i].type == PT_CLIMAX) {
                part_t *b = &parts[i - 1];
                if (b->feel != FE_NONE && b->type != PT_INTRO && !parts[i].link) b->trans = TR_STOP;
                break;
            }
        for (i = 0; i < nparts; i++) if (parts[i].trans == TR_STOP) {
            const uint8_t *w = i + 1 < nparts && parts[i + 1].type == PT_CLIMAX ? T->stop_len_cx : T->stop_len;
            uint32_t sum = (uint32_t)w[0] + w[1] + w[2], r = xr(&sr) % (sum ? sum : 1u);
            parts[i].slen = (uint8_t)(r < w[0] ? SL_8 : r < (uint32_t)w[0] + w[1] ? SL_4 : SL_HALF);
        }
    }
#if defined(EN_HOST) || defined(PLAT_HOST)
    if (en_form_force >= 0) form_ver = (uint8_t)en_form_force;
#endif
    if (form_ver >= 1) form_v09(seed, st);                  /* 0.9: die Songform je Stil (alte Favoriten: wie bis 0.8) */
    /* der Inhalt entsteht danach in Schritten (v2_work_one): erst die Riffs in der Reihenfolge ihres Einsatzes, dann die
     * Varianten. (Bis 0.9 ersetzten eigene Riffs aus dem Rekorder A oder C; ohne eigene Riffs zog das keinen Zufall.) */
    v2_diss = ((float)T->diss + (float)T->diss_chaos * chaos) * 0.01f;
    for (i = 0; i < R_N; i++) { riffs[i].base = 0xFF; riffs[i].bars = 0; riffs[i].kind = 0xFF; riffs[i].meter = M_44; }   /* (leer) */
    v2_norder = 0; v2_next = 0;
    for (i = 0; i < nparts && v2_norder < 4; i++) {
        int r = parts[i].riff & 3, seen = 0;
        for (k = 0; k < v2_norder; k++) if (v2_order[k] == r) seen = 1;
        if (!seen) v2_order[v2_norder++] = (uint8_t)r;
    }
    for (i = 0; i < 4; i++) {                                   /* (ein Fach, das kein Teil spielt: trotzdem gebaut) */
        int seen = 0;
        for (k = 0; k < v2_norder; k++) if (v2_order[k] == i) seen = 1;
        if (!seen) v2_order[v2_norder++] = (uint8_t)i;
    }
    v2_nspec = (uint8_t)nspec; v2_vnext = 0;
    style_sound(st);
    en_st.song_style = (uint8_t)st;
}

static int v2_lazy;                      /* der Song beginnt im Render: die Riffs entstehen in Schritten (sonst sofort alle) */
static void compose(uint32_t seed)
{
    compose_v2(seed);
    if (!v2_lazy) v2_finish();
}

/* ================================================================== Titel */
static const char *const W_ADJ[] = {"Eternal", "Frozen", "Black", "Ancient", "Northern", "Funeral", "Hollow", "Grim",
    "Silent", "Burning", "Forgotten", "Cold", "Pale", "Desolate", "Wretched", "Moonless", "Bleak", "Endless"};
static const char *const W_NOUN[] = {"Frost", "Winter", "Night", "Abyss", "Throne", "Forest", "Mist", "Storm", "Void",
    "Ashes", "Ravens", "Wolves", "Crypt", "Moon", "Silence", "Torment", "Dusk", "Oblivion", "Hymns", "Shadows",
    "Graves", "Mountains", "Darkness", "Embers", "Sorrow", "Ruins"};
static const char *const W_DE[] = {"Nebelheim", "Frostnacht", "Totenwald", "Nachtgesang", "Grabesruh", "Eisenwald",
    "Sturmkrone", "Schattenreich", "Aschenmond", "Weltenbrand"};
void en_title(uint32_t seed, int style, char *b, int n)
{
    uint32_t s = seed * 2654435761u + (uint32_t)style * 97u + 7u;
    char t[64];
    int f;
    #define R(a) a[xr(&s) % (sizeof a / sizeof a[0])]
    xr(&s); xr(&s);
    f = (int)(xr(&s) % 7u);
    t[0] = 0;
    const char *p[4] = {0, 0, 0, 0};
    switch (f) {
    case 0: p[0] = R(W_ADJ); p[1] = " "; p[2] = R(W_NOUN); break;
    case 1: p[0] = R(W_NOUN); p[1] = " of "; p[2] = R(W_NOUN); break;
    case 2: p[0] = "Under the "; p[1] = R(W_ADJ); p[2] = " Moon"; break;
    case 3: p[0] = R(W_DE); break;
    case 4: p[0] = "The "; p[1] = R(W_ADJ); p[2] = " "; p[3] = R(W_NOUN); break;
    case 5: p[0] = R(W_NOUN); p[1] = " Eternal"; break;
    default: p[0] = "In the "; p[1] = R(W_NOUN); p[2] = " of "; p[3] = R(W_NOUN); break;
    }
    #undef R
    int k, j = 0;
    for (k = 0; k < 4; k++) { const char *q = p[k]; while (q && *q && j < 62) t[j++] = *q++; }
    t[j] = 0;
    s_cpy(b, t, n);
}

/* ================================================================== Sequenzer */
static int bar_i, part_i, step_i;        /* Takt im Teil, Teil, 16tel im Takt */
static int blen_now = 16;                /* 16tel im Takt jetzt (Taktart des Riffs) */
static int arp_last[3] = {-1, -1, -1}, bell_last = -1, bell_lead;
static float choir_auto;                 /* Chor von selbst (Symph, Nachtwache, Atmo) */
static uint32_t seed_now = 666u;
static int playing, bann, part_req = -1, next_req;
static int stop_pending;                 /* STOP: der Takt wird zu Ende gespielt, auf der Eins der Schluss */
static int resume_hit;                   /* PLAY nach STOP: die nächste Eins bekommt Kick und Crash (1.0) */
static int headphones = 0;                /* bis die Buchse gelesen ist: Lautsprecher (der leise, sichere Weg) */
static float play_fade = 1.0f;

/* ================================================================== Flüstern: Sprechen
 * Das Flüstern spricht den Titel des Songs (oder ein Wort daraus, oder zwei Wörter aus der Titelliste), Laut für Laut
 * nach den Zeitregeln von klattsch: ein Laut 95 ms, betont das 1,6-Fache, der letzte das 1,4-Fache; ein Plosiv ist
 * Stille und dann 25 ms Stoß; Diphthonge gleiten über die halbe Dauer; Übergänge 35 ms (höchstens 40 % des Lauts).
 * Zwischen Wörtern 60 ms Pause, nach der Phrase 4..8 16tel Atem. Die Phrase beginnt auf einem 16tel. */
#define VT(ms) ((int)((ms) * (SR / 1000.0f / 32.0f) + 0.5f))     /* ms in Steuer-Ticks (je 32 Samples) */
#define VW_N 44                                                    /* (die ersten 44 Wörter: Adjektive und Nomen) */
static int vword_find(const char *w, int n)
{
    unsigned k;
    int i;
    for (k = 0; k < sizeof VWORDS / sizeof VWORDS[0]; k++) {
        const char *a = VWORDS[k].w;
        for (i = 0; i < n && a[i]; i++) {
            char x = w[i], y = a[i];
            if (x >= 'A' && x <= 'Z') x = (char)(x + 32);
            if (y >= 'A' && y <= 'Z') y = (char)(y + 32);
            if (x != y) break;
        }
        if (i == n && !a[i]) return (int)k;
    }
    return -1;
}
static int vseq_add(int at, int k)
{
    const uint8_t *ph = VWORDS[k].ph;
    int i;
    if (at > 0 && at < 62) vox.seq[at++] = 0xFE;
    for (i = 0; ph[i] != 0xFF && at < 62; i++) vox.seq[at++] = ph[i];
    return at;
}
static void vsp_target(int code, int glide, float *o)
{
    const vph_t *v = &VPH[code];
    int k;
    for (k = 0; k < 3; k++) {
        o[k] = (float)(glide && v->g[k] ? v->g[k] : v->f[k]);
        o[3 + k] = (float)v->bw[k] * 1.3f;                   /* (geflüstert: etwas breitere Formanten) */
        o[6 + k] = (float)v->a[k] * 0.01f;
    }
}
static void vsp_to(const float *t, int ticks)
{
    int k;
    if (ticks < 1) ticks = 1;
    for (k = 0; k < 9; k++) vox.sinc[k] = (t[k] - vox.sc[k]) / (float)ticks;
    vox.str = ticks;
}
static void vsp_quiet(int ticks)                          /* Pegel auf null, Formanten bleiben */
{
    float o[9];
    int k;
    for (k = 0; k < 9; k++) o[k] = k < 6 ? vox.sc[k] : 0.0f;
    vsp_to(o, ticks);
}
/* Vocal-Ebene (Seite VOCALS): eine Stimme singt in den Hauptteilen (A, B, C, Höhepunkt) wie ein Sänger. Jede Zeile
 * beginnt auf der Eins eines geraden Takts (Plätze zu 2 Takten); Intro, Bridge und Outro bleiben instrumental.
 * P_VMODE: Aus, Whisper (spricht Zeilen; bis 0.8 auch Growl und Wechsel). P_VDENS: welche Plätze singen.
 * P_VRATE: Sprechtempo (Sync: ein Laut je 16tel des Songs, bei langsamen Songs je 32tel; sonst 50/100/150 % von 95 ms).
 * P_VTEXT: nur der Titel, Titel und neue Zeilen aus seinen Wörtern, nur neue Zeilen. */
void en_vocals(int on) { en_set(P_VMODE, on ? 1 : 0); }
static int vox_layer_voice(void) { return FX_WHISPER; }   /* die Stimme der Vocal-Ebene (bis 0.8 auch Growl, Wechsel je Teil) */
static void vox_line(char *b, int n)
{
    #define VR(a) a[(int)(vtrand() * (float)(sizeof a / sizeof a[0])) % (int)(sizeof a / sizeof a[0])]
    const char *p[4] = {0, 0, 0, 0};
    switch ((int)(vtrand() * 6.0f)) {
    case 0: p[0] = VR(W_ADJ); p[1] = " "; p[2] = VR(W_NOUN); break;
    case 1: p[0] = VR(W_NOUN); p[1] = " of "; p[2] = VR(W_NOUN); break;
    case 2: p[0] = "Under the "; p[1] = VR(W_ADJ); p[2] = " Moon"; break;
    case 3: p[0] = "The "; p[1] = VR(W_ADJ); p[2] = " "; p[3] = VR(W_NOUN); break;
    case 4: p[0] = VR(W_NOUN); p[1] = " Eternal"; break;
    default: p[0] = "In the "; p[1] = VR(W_NOUN); p[2] = " of "; p[3] = VR(W_NOUN); break;
    }
    #undef VR
    int k, j = 0;
    for (k = 0; k < 4; k++) { const char *q = p[k]; while (q && *q && j < n - 1) b[j++] = *q++; }
    b[j] = 0;
}
static const part_t *cur_part(void);
static int vox_layer_part(void)
{
    const part_t *p = cur_part();
    return p->type == PT_A || p->type == PT_B || p->type == PT_C || p->type == PT_CLIMAX;
}
static int vox_layer_slot(void)                           /* singt der Sänger in diesem 2-Takt-Platz? (P_VDENS) */
{
    int k = bar_i / 2;
    if (!vox_layer_part()) return 0;
    switch (par[P_VDENS]) {
    case 0: return bar_i >= 2 && k % 4 == 1;              /* selten: eine Zeile je 8 Takte */
    case 1: return bar_i >= 2 && k % 4 != 3;              /* normal: die ersten 2 Takte frei, jeder vierte Platz Atem */
    case 2: return bar_i >= 2;                            /* viel: nur die ersten 2 Takte frei */
    default: return 1;                                    /* immer */
    }
}
static float vox_slot_ms(void)                            /* Dauer eines Lauts (ms) nach P_VRATE */
{
    switch (par[P_VRATE]) {
    case 1: return 190.0f;
    case 2: return 95.0f;
    case 3: return 63.0f;
    default: { float s16 = 15000.0f / tempo_now(); return s16 > 130.0f ? s16 * 0.5f : s16; }
    }
}
static int vox_layer_rest(void)                           /* 16tel bis zur Eins des nächsten geraden Takts */
{
    int r = blen_now - step_i;
    if (bar_i % 2 == 0) r += blen_now;
    return r < 1 ? 1 : r;
}
static void vox_speak_start(void)
{
    char t[64];
    int n = 0, i = 0, nw = 0, w0[8], wl[8];
    if (vox_layer && !vox_layer_slot()) { vox.speak = 0; vox.envt = 0.0f; vox.left = vox_layer_rest(); return; }
    if (vox_layer && (par[P_VTEXT] == 2 || (par[P_VTEXT] == 1 && vtrand() < 0.65f))) vox_line(t, (int)sizeof t);
    else en_title(seed_now, par[P_STYLE], t, (int)sizeof t);
    while (t[i] && nw < 8) {
        while (t[i] == ' ') i++;
        if (!t[i]) break;
        w0[nw] = i;
        while (t[i] && t[i] != ' ') i++;
        wl[nw] = i - w0[nw]; nw++;
    }
    float r = vox_layer ? 0.0f : vtrand();                /* (die Vocal-Ebene singt immer die ganze Zeile) */
    if (r < 0.5f) { for (i = 0; i < nw; i++) { int k = vword_find(t + w0[i], wl[i]); if (k >= 0) n = vseq_add(n, k); } }
    else if (r < 0.8f && nw > 0) {                        /* das letzte Wort, manchmal zweimal */
        int k = vword_find(t + w0[nw - 1], wl[nw - 1]);
        if (k >= 0) { n = vseq_add(n, k); if (vtrand() < 0.5f) n = vseq_add(n, k); }
    }
    if (!n) { n = vseq_add(n, (int)(vtrand() * VW_N) % VW_N); n = vseq_add(n, (int)(vtrand() * VW_N) % VW_N); }
    vox.seq[n] = 0xFF;
    { int k = 0; while (t[k] && k < 31) { en_st.vox_text[k] = t[k]; k++; } en_st.vox_text[k] = 0; }
    if (!vox.speak) {                                     /* aus der Stille: die Formanten stehen schon auf dem ersten Laut */
        float o[9];
        int k;
        vsp_target(vox.seq[0] & 0x7F, 0, o);
        for (k = 0; k < 9; k++) vox.sc[k] = k < 6 ? o[k] : 0.0f;
    }
    vox.si = 0; vox.sleft = 0; vox.s2at = 0; vox.speak = 1; vox.env = vox.envt = 1.0f; vox.cons = 0.0f; vox.cgap = 0.0f;
}
static void vox_speak_tick(void)
{
    int k;
    if (vox.str > 0) {
        for (k = 0; k < 9; k++) vox.sc[k] += vox.sinc[k];
        vox.str--;
        for (k = 0; k < 3; k++) bq_set(&vox.f[k], BP, vox.sc[k], vox.sc[k] / vox.sc[3 + k], 0);
    }
    if (vox.sleft > 0) {
        if (--vox.sleft == vox.s2at && vox.s2at > 0) {      /* der zweite Abschnitt des Lauts: Stoß oder Gleiten */
            float o[9];
            vsp_target(vox.s2code, vox.s2glide, o);
            vsp_to(o, vox.s2tr);
            vox.s2at = 0;
        }
        return;
    }
    uint8_t c = vox.seq[vox.si];
    if (c == 0xFF) { vox.speak = 0; vsp_quiet(VT(20)); vox.envt = 0.0f; vox.left = vox_layer ? vox_layer_rest() : 4 + (int)(vtrand() * 5.0f); return; }
    vox.si++;
    if (c == 0xFE) { vsp_quiet(VT(20)); vox.sleft = VT(60); return; }
    int code = c & 0x7F, st = (c & VS) != 0;
    int sync = vox_layer && par[P_VRATE] == 0;           /* (Sync: betont und Zeilenende zwei Raster lang) */
    float slot = (vox_layer ? vox_slot_ms() : 95.0f) * (st ? (sync ? 2.0f : 1.6f) : 1.0f) * (vox.seq[vox.si] == 0xFF ? (sync ? 2.0f : 1.4f) : 1.0f);
    const vph_t *v = &VPH[code];
    float o[9];
    vox.sleft = VT(slot); vox.s2at = 0;
    vox.envt = st ? 1.0f : 0.8f;
    if (v->stop) {                                        /* Stille, dann der Stoß */
        float sil = slot - 25.0f;
        vsp_quiet(VT(sil * 0.4f < 20.0f ? sil * 0.4f : 20.0f));
        vox.s2at = VT(25.0f); vox.s2code = code; vox.s2glide = 0; vox.s2tr = VT(5.0f);
    } else if (v->g[0]) {                                 /* Diphthong: ansetzen, dann gleiten */
        vsp_target(code, 0, o);
        vsp_to(o, VT(slot * 0.25f < 20.0f ? slot * 0.25f : 20.0f));
        vox.s2at = VT(slot * 0.75f); vox.s2code = code; vox.s2glide = 1; vox.s2tr = VT(slot * 0.5f);
    } else {
        vsp_target(code, 0, o);
        vsp_to(o, VT(slot * 0.4f < 35.0f ? slot * 0.4f : 35.0f));
    }
}
static uint32_t song_no;
static int key_off, key_home = -1;     /* die Reise: die Tonart des Songs, Halbtöne über P_ROOT (der Stil bleibt immer) */

/* Tasten */
#define MAXHELD 8
static int8_t held[MAXHELD]; static int nheld;
static int keys_own_bars;                /* Takte, die die Gitarren noch den Tasten gehören (nach dem Loslassen) */
static int keys_pick_idx = -1;
/* Effekte */
static uint32_t fx_on;
static float fx_t[EN_NFX];               /* Sekunden seit dem Start des Effekts */
static int fb_note = 64;
static float fb_hz = 330.0f;             /* mtof(fb_note), beim Auslösen bestimmt */
static float fb_ph, fb_amp;
static float slide_env, slide_d;
static float slide_buf[512]; static int slide_w;
static int rev_len, rev_pos, rev_start, rev_wait;
static float auto_fx_next = 4.0f;
static int auto_fx_i = -1; static float auto_fx_left;
static bq_t cel_hp[2], cel_lp[2];
static bq_t kv_lp[2];                    /* KVLT: Band-Tiefpass */
static bq_t spk_hp[2], spk_hp2[2], spk_lo[2];  /* Lautsprecher-Modus */
static float lim_g = 1.0f;
static uint32_t sample_n;
static float sleep_fade = 1.0f;

int en_low_note(int tuning, int pc)
{
    static const int TUNE_LOW[4] = {40, 38, 36, 35};
    int r = TUNE_LOW[tuning & 3];
    while ((r % 12) != ((pc % 12 + 12) % 12)) r++;
    return r;
}
static int low_root(void) { return en_low_note(par[P_TUNING], par[P_ROOT] + key_off); }   /* der tiefe Grundton (MIDI): die tiefste Lage der Tonart */
static const part_t *cur_part(void) { return &parts[part_i < nparts ? part_i : 0]; }
static const riff_t *riff_cur = &riffs[0];   /* v2: das Riff des Durchlaufs jetzt (je Takt bestimmt) */
static int el_part = -1;                 /* v2: der Teil, für den riff_cur bestimmt ist */
static void el_update(void);
static const riff_t *cur_riff(void)
{
    if (el_part != part_i) el_update();                    /* (der Teil wurde von außen gesetzt) */
    return riff_cur;
}
static void el_update(void)              /* v2: welcher Durchlauf der Phrase (A A A B ...) jetzt spielt */
{
    const part_t *p = cur_part();
    const riff_t *B;
    int L, e = 0, pos;
    while (!v2_ready(p) && v2_work_one()) {}               /* (noch nicht gebaut: jetzt, nur so viel wie nötig) */
    B = &riffs[p->el[0] % R_N];
    L = (B->bars < 4 && B->bars ? 4 : B->bars) * (B->blen ? B->blen : 16);   /* ein Durchlauf: mindestens 4 Takte */
    pos = step_abs - part_start;
    if (p->nel > 1 && L > 0 && pos > 0) e = (pos / L) % p->nel;
    riff_cur = &riffs[p->el[e] % R_N];
    el_part = part_i;
    en_st.el_i = (uint8_t)e;
}
static int tr_now(void)                  /* v2: der Übergang, wenn jetzt der letzte Takt des Teils läuft (sonst -1) */
{
    const part_t *p = cur_part();
    return bar_i == p->bars - 1 ? p->trans : -1;
}
static int stop_gap(int bl)              /* Stopp: der erste 16tel der Pause im letzten Takt (Achtel, Viertel, halber Takt) */
{
    int sl = cur_part()->slen, g = sl == SL_8 ? 2 : sl == SL_4 ? 4 : bl / 2;
    if (g > bl / 2) g = bl / 2;
    return bl - g;
}
static int stop_quiet(int pos, int bl)   /* Stopp: Gitarren und Bass schweigen ab hier (mit Schlag: ab dem 16tel danach) */
{
    int g = stop_gap(bl);
    return pos >= (cur_part()->slen == SL_8 ? g : g - 1);
}
static int tr_fb;                        /* v2: der Feedback-Übergang klingt */
static int stop_q;                       /* Stopp: jetzt die Pause (der Sequenzer setzt es je 16tel) */
static float stop_duck = 1.0f;           /* Stopp: Pegel der Rhythmusgitarren hinter dem Verstärker (klingen aus oder hart weg) */
static float tempo_now(void) { int m = cur_part()->tmul; return (float)par[P_TEMPO] * (float)(m ? m : 100) * 0.01f; }
static float steps_per_sample(void) { return tempo_now() * 4.0f / 60.0f / SR; }
static int riff_blen(const riff_t *R) { return R->blen ? R->blen : 16; }
static int riff_ix(int step)             /* der Schritt im Riff (die Riffs zählen ab dem Beginn des Teils) */
{
    const riff_t *R = cur_riff();
    int L = R->bars * riff_blen(R), x;
    if (L <= 0) return 0;
    x = (step - part_start) % L;
    return x < 0 ? x + L : x;
}

/* Raserei: die Stufe 0..4 (0 Stille, 1 ruhig, 2 wie der Song, 3 heftiger, 4 Raserei) */
int en_rage_step(int v)
{
    float r = (float)v * 0.01f;
    return r < 0.12f ? 0 : r < 0.32f ? 1 : r < 0.68f ? 2 : r < 0.88f ? 3 : 4;
}
static int rage_level(void)
{
    en_st.rage_now = (float)par[P_RAGE] * 0.01f;
    return en_rage_step(par[P_RAGE]);
}
static int feel_now(void)
{
    const part_t *p = cur_part();
    int f = p->feel, lv = rage_level();
    if (p->type == PT_INTRO || p->type == PT_OUTRO) f = FE_NONE;
    else if (lv == 0) f = FE_NONE;
    else if (lv == 1) f = f == FE_NONE ? FE_NONE : FE_HALF;
    else if (lv == 3) f = f == FE_SKANK || f == FE_DBEAT ? FE_BLAST : f == FE_HALF ? FE_DOUBLE : f == FE_MID ? FE_DBEAT : f;
    else if (lv == 4 && f != FE_NONE) f = FE_BLAST;
    if (f != FE_NONE && p->thin && bar_i >= p->bars - 2) f = FE_HALF;   /* vor dem Höhepunkt: ausgedünnt */
    if (f != FE_NONE && p->fade && bar_i >= p->bars - 4) f = bar_i >= p->bars - 2 ? FE_NONE : FE_HALF;   /* Schluss: Abbau */
    {                                                     /* der Übergang im letzten Takt */
        int tr = tr_now();
        if (tr == TR_HALF && f != FE_NONE) f = FE_HALF;
        else if (tr == TR_FB) f = FE_NONE;
    }
    if (fx_on & 1u << FX_BLAST) f = FE_BLAST;
    if (fx_on & 1u << FX_HALF) f = FE_HALF;
    if (fx_on & 1u << FX_RAGE) f = FE_BLAST;
    return f;
}
static float rate_now = 1.0f;            /* trem_rate und part_ring, einmal je 16tel bestimmt */
static int ring_now;
static float trem_rate(void)             /* Anschläge je 16tel */
{
    static const float R[4] = {0.5f, 1.0f, 1.5f, 2.0f};
    const part_t *p = cur_part();
    int lv = rage_level(), t = par[P_TREM] & 3;
    if (lv == 4 || (fx_on & 1u << FX_RAGE)) t = 3;
    if (lv <= 1 && t > 0) t--;
    if (p->type == PT_INTRO && par[P_STYLE] == ST_NIGHT) t = 0;
    return R[t];
}
static int part_ring(void)               /* offene, klingende Akkorde statt Tremolo */
{
    const part_t *p = cur_part();
    return p->type == PT_BRIDGE || p->type == PT_OUTRO || rage_level() == 0 || par[P_STYLE] == ST_NIGHT;   /* (das Intro tremoliert) */
}

/* die Noten der Gitarren jetzt: aus den Tasten oder dem Riff; abs: MIDI */
static int gtr_notes(int step, int which, int8_t out[3])
{
    int lo = low_root(), k;
    const riff_t *R = cur_riff();
    int st = riff_ix(step);
    for (k = 0; k < 3; k++) out[k] = -1;
    if (which == 2) {
        int l = R->lead[st];
        if (l < 0) return 0;
        out[0] = (int8_t)(lo + l + 12 * par[P_LOCT]);
        return 1;
    }
    for (k = 0; k < 3; k++) out[k] = R->n[st][k] >= 0 ? (int8_t)(lo + R->lo_off + R->n[st][k]) : R->n[st][k];   /* -2: klingen lassen */
    if ((fx_on & 1u << FX_DISSO) && out[0] >= 0) {
        if (out[1] >= 0) out[1] = (int8_t)(out[0] + 6);
        if (out[2] >= 0) out[2] = (int8_t)(out[2] + (which ? 6 : 1));
        else out[2] = (int8_t)(out[0] + (which ? 13 : 18));
    }
    if (which == 1 && ((fx_on & 1u << FX_HARM) || cur_part()->harm)) {   /* zweite Gitarre: alles eine Terz (der Skala) höher, oben eine Oktave
                                                                           (der Effekt Harmonie; im Höhepunkt die Gegenstimme) */
        int k2;
        for (k2 = 0; k2 < 3; k2++) if (out[k2] >= 0) {
            int t = out[k2] - lo + 3; if (!in_scale(t)) t++;
            if (!in_scale(t)) { int u = t; while (!in_scale(u) && u < t + 4) u++; if (in_scale(u)) t = u; }
            out[k2] = (int8_t)(lo + t + (k2 == 2 ? 12 : 0));
        }
    }
    return 1;
}
static void key_voicing(int8_t out[3])
{
    int lo = low_root(), k, base = held[0], i;
    for (i = 1; i < nheld; i++) if (held[i] < base) base = held[i];
    for (k = 0; k < 3; k++) out[k] = -1;
    if (par[P_VOICING] == VO_EXACT) {          /* genau die gehaltenen Tasten, eine Oktave tiefer, die tiefsten drei */
        int8_t s[MAXHELD]; int n = nheld, a, b2;
        for (a = 0; a < n; a++) s[a] = held[a];
        for (a = 0; a < n; a++) for (b2 = a + 1; b2 < n; b2++) if (s[b2] < s[a]) { int8_t t = s[a]; s[a] = s[b2]; s[b2] = t; }
        for (k = 0; k < 3 && k < n; k++) out[k] = (int8_t)(s[k] - 12);
        return;
    }
    int root = lo + ((base - lo) % 12 + 12) % 12;  /* der Grundton in tiefer Lage */
    out[0] = (int8_t)root; out[1] = (int8_t)(root + 7);
    switch (par[P_VOICING]) {
    case VO_POWER: out[2] = (int8_t)(root + 12); break;
    case VO_MINOR: out[2] = (int8_t)(root + 15); break;
    default: out[2] = (int8_t)(root + 14); break;
    }
    if (nheld > 1) {                           /* weitere Tasten: die Oberstimme */
        int top = -1;
        for (i = 0; i < nheld; i++) if (held[i] != base && held[i] > top) top = held[i];
        if (top >= 0) { while (top - 12 > root + 12) top -= 12; while (top - 12 < root + 9) top += 12; out[2] = (int8_t)(top - 12); }
    }
}

/* Die Gitarren rechnet ein Job (auf dem zweiten Kern, wenn er läuft), einen Block später als der Rest. Die Steuerung
 * (Uhr, Riffs, Anschläge) ändert deshalb keine Saite selbst: sie legt Ereignisse mit dem Sample im Block ab, der Job
 * führt sie genau dort aus. g->cur gehört der Steuerung, alles Klingende dem Job. */
#define BLK 256
#define NGEV 24
typedef struct {
    uint16_t at;                         /* Sample im Block */
    uint8_t kind;                        /* 0 Anschlag (weckt, art), 1 dämpfen */
    int8_t op[3];                        /* je Saite: 0 nichts, 1 nur loss, 2 anschlagen */
    float art, acc, loss[3], bright[3], note[3], cents[3], amp[3], keep[3], pb[3], bend[3];
    uint16_t nt[3], nc[3];               /* wo im Rauschen der Anschlag beginnt */
} gev_t;
static gev_t gev[2][3][NGEV] EN_POOL;
static int ngev[2][3];
static float gfb[2][2][BLK] EN_POOL;     /* Feedback und Pick-Slide in Gitarre L und R, je Sample */
static uint8_t gmute[2];                 /* Palm Mute im Block */
static float gbuf[3][BLK] EN_POOL;       /* was der Job gerechnet hat */
static int cb;                           /* der Block, den die Steuerung gerade füllt (0/1) */
static int cur_i;                        /* das Sample im Block, an dem die Steuerung gerade ist */
static gev_t *gev_new(int which, int kind)
{
    gev_t *e;
    if (ngev[cb][which] >= NGEV) return 0;
    e = &gev[cb][which][ngev[cb][which]++];
    e->at = (uint16_t)(cur_i < 0 ? 0 : cur_i >= BLK ? BLK - 1 : cur_i);
    e->kind = (uint8_t)kind;
    e->op[0] = e->op[1] = e->op[2] = 0;
    return e;
}
/* Akzente (0.8): Betonung je Anschlag aus der Lage im Takt und in der Phrase, ohne Zufall (die Songs bleiben gleich).
 * Im Takt: Eins > Zählzeiten > Achtel > 16tel. Über 4 Takte ein Bogen: Ankunft auf der Eins, zwei Takte ruhiger, im vierten
 * ein Anlauf zur nächsten Phrase (alle 8 Takte länger). In jeder zweiten Phrase spielt der dritte Takt versetzte Gruppen
 * (3+3+2 oder 3+3+3+3+4, je Song aus dem Seed; die Eins bleibt gemeinsam). acc_depth 0 aus, 1 deutlich (P_ACCENT: 0, 0,3, 0,6; bis 0.8 je Stil ST_ACC). */
static float acc_depth;
static uint8_t acc_group, acc_grpmode;     /* Muster des Songs (aus dem Seed); wie oft: ST_ACCGRP */
#if defined(EN_HOST) || defined(PLAT_HOST)
static float en_acc_force = -1.0f;      /* Hörproben: eine Tiefe für alle Stile */
#endif
static float acc_w(int s, int bar, int bl, int m, int fine, float norm)   /* norm: mittlere Betonung der Spur (bleibt gleich laut) */
{
    if (acc_depth <= 0.0f || bl <= 0) return 1.0f;
    int bt = beat_len(m), ph = bar & 3;
    float w, u = (float)s / (float)bl;
    int sync = ph == 2 && (acc_grpmode == 2 ? (bar >> 2 & 1) : acc_grpmode == 1 ? (bar >> 2 & 3) == 1 : 0);
    if (s == 0) w = ph == 0 && bar > 0 ? 1.08f : 1.0f;
    else if (sync) {
        int g = (acc_group & 1) == 0 ? (s % 8 == 0 || s % 8 == 3 || s % 8 == 6) : ((s % 3 == 0 && s <= bl - 4) || s == bl - 4);
        w = g ? 0.97f : 0.74f;
    }
    else if (s % bt == 0) w = s == bl / 2 && m != M_34 ? 0.93f : 0.88f;
    else w = s % 2 == 0 ? 0.79f : 0.72f;
    if (fine) w *= 0.92f;                                   /* ein Anschlag zwischen den 16teln (32tel, Sextolen) */
    float arc = ph == 0 ? 1.0f : ph == 3 ? ((bar & 7) == 7 ? 0.92f + 0.18f * u : 0.94f + 0.12f * u) : 0.95f;
    float r = w * arc / norm - 1.0f;
    float f = 1.0f + 1.6f * acc_depth * r;
    return f < 0.4f ? 0.4f : f;
}
static inline float acc_jit(void) { return 1.0f - 0.5f * acc_depth; }   /* die Zufallsstreuung wird mit den Akzenten kleiner */
static float gacc = 1.0f;               /* der Akzent für den nächsten pick_gtr (die Steuerung setzt ihn) */
static void pick_gtr(int which, int8_t notes[3], int ring, int pick_n)
{
    gtr_t *g = &gtr[which];
    int k;
#ifdef EN_HOST
    if (which < 2 && (notes[0] >= 0 || notes[1] >= 0 || notes[2] >= 0)) dbg_pick++;
#endif
    float mute = (fx_on & 1u << FX_MUTE) ? 1.0f : 0.0f;
    gev_t *e = gev_new(which, 0);
    if (!e) return;
    e->art = ring ? 0.3f : 0.38f + 0.1f * frand();
    e->acc = gacc;
    for (k = 0; k < g->nstr; k++) {
        if (notes[k] == -2) continue;                    /* Arpeggio: die Saite klingt weiter */
        if (notes[k] < 0) { e->op[k] = 1; e->loss[k] = 0.97f; g->cur[k] = -1; continue; }
        int changed = notes[k] != g->cur[k];
        g->cur[k] = notes[k];
        if (mute > 0.5f && !ring && which < 2 && k == 2) { e->op[k] = 1; e->loss[k] = 0.9f; g->cur[k] = -1; continue; }   /* Palm Mute: nur Grundton und Quinte */
        e->op[k] = 2;
        e->loss[k] = ring ? 0.9993f : (mute > 0.5f ? 0.9f : 0.996f);
        e->bright[k] = ring ? 0.6f : mute > 0.5f ? 0.3f : 0.5f;
        float dbl = (float)par[P_DOUBLE] * 0.01f;
        e->note[k] = (float)notes[k];
        e->cents[k] = g->cents * dbl + fnoise() * 1.5f;
        { float jd = acc_jit(); e->amp[k] = (ring ? 1.0f : 0.75f) * (1.0f - 0.2f * jd + 0.2f * jd * frand()) * ((pick_n & 1) ? 0.9f : 1.0f) * (0.5f + 0.5f * gacc); }
        e->keep[k] = changed ? 0.15f : (ring ? 0.2f : 0.4f);
        e->bend[k] = (ring ? 0.009f : 0.005f) * (0.7f + 0.6f * frand());   /* (diese Reihenfolge: wie bisher, gleiche Songs) */
        e->pb[k] = 0.4f + 0.3f * frand();
        noise_init();
        e->nt[k] = (uint16_t)(xrm(&rng) & (NTAB - 1)); e->nc[k] = (uint16_t)(xrm(&rng) & (NTAB - 1));
    }
}
static void mute_gtr(int which, float loss)
{
    int k;
    gev_t *e = gev_new(which, 1);
    for (k = 0; k < gtr[which].nstr; k++) { gtr[which].cur[k] = -1; if (e) { e->op[k] = 1; e->loss[k] = loss; } }
}
static void gev_apply(gtr_t *g, const gev_t *e)  /* (im Job) */
{
    int k;
    if (e->kind == 0) { g->sleep = 0; g->art = e->art; g->acc = e->acc; }   /* (der Akzent springt im Anschlag-Dip) */
    for (k = 0; k < g->nstr; k++) {
        ks_t *s = &g->str[k];
        if (e->op[k] == 1) s->loss = e->loss[k];
        else if (e->op[k] == 2) {
            s->loss = e->loss[k]; s->bright = e->bright[k];
            ks_note(s, e->note[k], e->cents[k]);
            ks_pick(s, e->amp[k], e->keep[k], e->pb[k], e->bend[k], e->nt[k], e->nc[k]);
        }
    }
}
static int gjob_n;                       /* die Länge des Blocks, den der Job rechnet */
static void gtr_job(uint32_t b)          /* die drei Gitarren eines Blocks: Ereignisse, Saiten, Verstärker, Box */
{
    int k, i, n = gjob_n;
    for (k = 0; k < 3; k++) {
        gtr_t *g = &gtr[k];
        const gev_t *e = gev[b][k];
        int ne = ngev[b][k], j = 0;
        float *o = gbuf[k], mute = (k < 2 && gmute[b]) ? 1.0f : 0.0f;
        for (i = 0; i < n; i++) {
            while (j < ne && e[j].at <= i) gev_apply(g, &e[j++]);
            if (k < 2) { g->fb_in = gfb[b][k][i]; if (g->fb_in != 0.0f) g->sleep = 0; }
            o[i] = g->sleep ? 0.0f : gtr_tick(g, mute);
        }
        while (j < ne) gev_apply(g, &e[j++]);
        if (!g->sleep && g->peak < 1e-5f && g->fb_in == 0.0f) gtr_sleep(g);   /* still: schlafen */
        g->peak = 0.0f;
    }
}
static int (*cpu2_run)(void (*)(uint32_t), uint32_t);
static int (*cpu2_wait)(void);
void en_cpu2(int (*run)(void (*)(uint32_t), uint32_t), int (*wait)(void)) { cpu2_run = run; cpu2_wait = wait; }

/* der Bass und die Fläche folgen dem Grundton */
static int root_now(int step)
{
    const riff_t *R = cur_riff();
    if (nheld && en_st.keys_own) { int8_t o[3]; key_voicing(o); return o[0]; }
    return low_root() + R->root[riff_ix(step)];
}

/* Drum-Raster je Taktart und Feel: Kick, Snare, Becken (Bits = 16tel im Takt) und ein Geister-Kick.
 * 4/4: wie gehabt. 3/4: Walzer (Kick 1, Snare 2 und 3). 6/8: zwei schwere Zählzeiten (1 und 4).
 * 7/8: 2+2+3, die Snare auf 2 und auf der letzten Achtel (das Hinken). */
typedef struct { uint16_t k, s, c; uint8_t ghost; } drow_t;
static const drow_t DROWS[4][FE_N] = {
    {{0, 0, 0, 0}, {0x5555, 0xAAAA, 0x5555, 0}, {0x1111, 0x4444, 0x1111, 0}, {0x4141, 0x1010, 0x5555, 0},
     {0xFFFF, 0x1010, 0x1111, 0}, {0x0001, 0x0100, 0x1111, 10}, {0x0101, 0x1010, 0x5555, 10}},
    {{0, 0, 0, 0}, {0x555, 0xAAA, 0x555, 0}, {0x111, 0x444, 0x111, 0}, {0x041, 0x110, 0x555, 0},
     {0xFFF, 0x110, 0x111, 0}, {0x001, 0x100, 0x111, 4}, {0x001, 0x110, 0x555, 10}},
    {{0, 0, 0, 0}, {0x555, 0xAAA, 0x555, 0}, {0x041, 0x410, 0x041, 0}, {0x105, 0x040, 0x555, 0},
     {0xFFF, 0x040, 0x041, 0}, {0x001, 0x040, 0x041, 10}, {0x011, 0x040, 0x555, 10}},
    {{0, 0, 0, 0}, {0x1555, 0x2AAA, 0x1555, 0}, {0x0111, 0x1444, 0x0111, 0}, {0x0141, 0x1010, 0x1555, 0},
     {0x3FFF, 0x1010, 0x0111, 0}, {0x0001, 0x0100, 0x0111, 10}, {0x0101, 0x1010, 0x1555, 10}}};
void en_drum_rows(int feel, int meter, uint16_t *k, uint16_t *sn, uint16_t *c)
{
    const drow_t *d = &DROWS[meter & 3][(unsigned)feel % FE_N];
    *k = d->k; *sn = d->s; *c = d->c;
}
static int meter_now(void) { return cur_riff()->meter & 3; }
static void drums_step(int s, int feel, int last_bar)
{
    float hv = 1.0f - (float)par[P_HUMAN] * 0.004f * acc_jit() * frand(), cym = (float)par[P_CYM] * 0.01f;
    int bl = blen_now, m = meter_now();
    float aw = acc_w(s & ~1, bar_i, bl, m, 0, 0.85f);    /* Akzent (ein 16tel erbt den des Achtels davor) */
    const drow_t *d = &DROWS[m][(unsigned)feel % FE_N];
    int kk = d->k >> s & 1u, ss = d->s >> s & 1u, cc = d->c >> s & 1u;
    int rid = feel == FE_BLAST || feel == FE_DOUBLE || feel == FE_HALF || feel == FE_SKANK, hush = 0;
    if (last_bar && !(rage_level() == 0 && feel == FE_NONE)) {   /* die Übergänge im letzten Takt des Teils (bei Frenzy 0 keine) */
        int tr = cur_part()->trans, bt = beat_len(m), h = bl / 2;
        float up = (float)s / (float)(bl > 1 ? bl - 1 : 1);
        switch (tr) {
        case TR_ROLL:                                 /* Snare-Wirbel mit Crescendo, nur die Eins mit Kick */
            kk = s == 0; ss = 0; cc = 0;
            snare_trig((0.28f + 0.7f * up) * hv);
            if (s >= bl - 4) snare_trig((0.4f + 0.6f * up) * hv);
            break;
        case TR_FILL1:                                /* Fill über den ganzen Takt: Snare in Achteln, dann Toms abwärts */
            kk = s % bt == 0; ss = 0; cc = 0;
            if (s < h) { if (!(s & 1)) snare_trig((0.55f + 0.3f * up) * hv); }
            else { tom_trig((0.65f + 0.3f * up) * hv, 118.0f - 48.0f * (float)(s - h) / (float)(h > 1 ? h : 1)); if (s == bl - 1) snare_trig(0.95f * hv); }
            break;
        case TR_FILLH:                                /* Fill über den halben Takt */
            if (s >= h) {
                kk = (s - h) % bt == 0; ss = 0; cc = 0;
                snare_trig((0.5f + 0.04f * (float)(s + 16 - bl)) * hv);
                if (s & 1) tom_trig(0.6f * hv, 110.0f - 3.0f * (float)(s + 16 - bl));
            }
            break;
        case TR_STOP: {                               /* Stopp: ein Schlag (Viertel; halber Takt mit Crash), dann Ruhe bis zur Eins;
                                                         die Achtel ohne Schlag: kurzes Luftholen */
            int g = stop_gap(bl), sl = cur_part()->slen;
            if (sl != SL_8 && s == g - 2) { kk = 1; ss = 1; cc = 0; if (sl == SL_HALF) crash.env = 1.0f; }
            else if (s >= (sl == SL_8 ? g : g - 1)) { kk = ss = cc = 0; hush = 1; }
            break;
        }
        default: break;
        }
    }
    int fill = (fx_on & 1u << FX_FILL) && s >= bl / 2;   /* der Fill-Effekt (die Fills im Song: die Übergänge) */
    if (d->ghost && s == d->ghost && frand() < (feel == FE_HALF ? 0.5f : 0.4f) && !hush) kk = 1;
    if (kk) kick_trig((feel == FE_DOUBLE && (s & 1) ? 0.8f : feel == FE_BLAST ? 0.95f : 0.95f) * hv * aw);
    if (ss) snare_trig((feel == FE_BLAST ? 0.72f : feel == FE_HALF ? 1.0f : feel == FE_SKANK ? 0.85f : 0.9f) * hv * aw);
    if (cc) { if (rid) ride.env = (feel == FE_SKANK ? 0.7f : 0.6f) * hv * cym * 1.6f * aw; else hat.env = 0.55f * hv * aw; }
    if (feel == FE_SKANK && ss) hat.env = 0.5f * hv;
    if (feel == FE_BLAST && (fx_on & 1u << FX_RAGE) && (s & 1)) kick_trig(0.85f * hv);
    if (fx_on & 1u << FX_TOMS) {                    /* Tom-Ritual: euklidisch 5 auf 16, Kick auf den Vierteln */
        static const uint16_t E516 = 0x4925;
        if (E516 >> s & 1u) tom_trig(0.9f * hv, s < bl / 2 ? 95.0f : 75.0f);
        if (s % 4 == 0) kick_trig(0.9f);
    }
    if (fill && feel != FE_NONE) { snare_trig(0.5f + 0.04f * (float)(s + 16 - bl)); if (s & 1) tom_trig(0.6f, 110.0f - 3.0f * (float)(s + 16 - bl)); }
    if ((fx_on & 1u << FX_CYMWALL) && s % 2 == 0) crash.env = 1.0f;
}

/* Titelsperre (0.8): ein neuer Song (Seed gewürfelt) bekommt keinen der letzten TL_N Titel. Ein gegebener Seed (Favorit, Album)
 * bleibt unberührt: Seed, Stil, Titel und Whisper-Zeilen gehören fest zusammen. */
static void fx_set(int i, int on);
static int auto_fx_pend = -1;                             /* eine Stimme wartet auf ihren Teil und die Eins */
static int auto_fx_beat = -1;                             /* (Songform 2) ein Effekt wartet auf die nächste Eins */
static uint32_t fx_once_on;                               /* angetippte Einmal-Effekte: enden von selbst (1.0) */
static int fx_once_bars;                                  /* Fill: so viele Einsen bis zum Ende */
#define TL_N 12
static uint32_t tl_hash[TL_N]; static uint8_t tl_i;
static uint32_t title_hash(uint32_t seed, int st)
{
    char t[40]; int i; uint32_t h = 2166136261u;
    en_title(seed, st, t, (int)sizeof t);
    for (i = 0; t[i]; i++) h = (h ^ (uint8_t)t[i]) * 16777619u;
    return h | 1u;
}
static int title_twice(uint32_t seed, int st)             /* ein Wort zweimal ("Moon of Moon", "Under the Moonless Moon") */
{
    char t[40]; int i, j, k;
    en_title(seed, st, t, (int)sizeof t);
    for (i = 0; t[i]; i++) if (i == 0 || t[i - 1] == ' ')
        for (j = i + 4; t[j]; j++) if (t[j - 1] == ' ') {
            for (k = 0; t[i + k] == t[j + k] && t[j + k] && t[j + k] != ' '; k++) ;
            if (k >= 4 && (!t[j + k] || t[j + k] == ' ')) return 1;
        }
    return 0;
}
static uint32_t new_seed_pick(void)
{
    int tries, k, st = par[P_STYLE] % EN_NSTYLES;
    if (entropy) { rng_a ^= entropy; entropy = 0; if (!rng_a) rng_a = 0x2545F491u; }   /* (1.0: bis 0.9.2 nach jedem Einschalten dieselbe Folge) */
    uint32_t sd = xr(&rng_a) | 1u;
    for (tries = 0; tries < 16; tries++) {
        uint32_t h = title_hash(sd, st);
        for (k = 0; k < TL_N && tl_hash[k] != h; k++) ;
        if (k == TL_N && !title_twice(sd, st)) break;
        sd = xr(&rng_a) | 1u;
    }
    return sd;
}
static void song_start(uint32_t seed)
{
    stop_q = 0;
    seed_now = seed ? seed : new_seed_pick();
    rng = (seed_now * 0x9E3779B1u) ^ 0x85EBCA6Bu; if (!rng) rng = 0x9E3779B9u;   /* gleicher Seed: gleiche Anschläge, Auto-FX, Reise */
    vox.trng = seed_now * 1664525u + 0x5EEDu;     /* und dieselben Whisper-Zeilen (bis 0.7: abhängig vom Song davor) */
    if (auto_fx_i >= 0) { fx_set(auto_fx_i, 0); auto_fx_i = -1; }   /* nichts vom Song davor läuft weiter (Stimme, Auto-FX) */
    if (fx_on & 1u << FX_WHISPER) fx_set(FX_WHISPER, 0);
    vox.speak = 0; vox.left = 0; auto_fx_pend = -1; auto_fx_beat = -1;
    auto_fx_next = form_ver >= 2 ? 2.5f + 4.5f * (float)((seed_now * 2654435761u) >> 22) * (1.0f / 1024.0f) : 4.0f;   /* (1.0: der erste Effekt nicht immer bei 0:20) */
    part_req = -1; next_req = 0; bann = 0;        /* ein neuer Song: keine Wünsche und kein LOOP vom Song davor (1.0) */
    en_st.vox_text[0] = 0;                        /* die Zeile des Songs davor verschwindet (bis 0.8 stand sie bis zur ersten neuen) */
    if (!nheld) en_st.keys_own = 0;               /* keine Taste gehalten: der neue Song gehört gleich dem Generator */
    acc_group = (uint8_t)((seed_now * 2654435761u >> 24) % 3u);   /* Akzent-Gruppen des Songs (ohne Zufall: gleiche Songs) */
    v2_lazy = 1; compose(seed_now); v2_lazy = 0;
    part_i = 0; bar_i = 0; step_i = 0; step_abs = -1; step_phase = 0.0f; part_start = 0;
    blen_now = riff_blen(cur_riff());
    song_no++;
    en_st.seed = seed_now; en_st.song_no = song_no; en_st.form = form_ver;
    en_st.cs_chaos = (uint8_t)cs_chaos; en_st.cs_lead = (uint8_t)cs_lead; en_st.cs_fills = (uint8_t)cs_fills;
    tl_hash[tl_i] = title_hash(seed_now, par[P_STYLE] % EN_NSTYLES); tl_i = (uint8_t)((tl_i + 1) % TL_N);   /* (auch Favoriten zählen als gehört) */
    int i;
    en_st.nparts = (uint8_t)nparts;
    for (i = 0; i < nparts; i++) {
        en_st.part_type[i] = parts[i].type; en_st.part_bars[i] = parts[i].bars; en_st.part_feel[i] = parts[i].feel;
        en_st.part_int[i] = parts[i].intens; en_st.part_trans[i] = parts[i].trans;
    }
    el_update();
    tr_fb = 0;
    for (i = 0; i < 3; i++) { gtr[i].next_pick = -1; gtr[i].pick_base = 0; arp_last[i] = -1; }
    rate_now = trem_rate(); ring_now = part_ring();
    bell_last = -1;
    keys_pick_idx = -1;
}

/* die Skala hat sich geändert: dieselbe Songform, die Riffs neu aus dem Seed in der neuen Skala */
static void riffs_refresh(void)
{
    int i;
    cs_hold = 1; v2_lazy = 1; compose(seed_now); v2_lazy = 0; cs_hold = 0;
    {                                                      /* die Teile neu aus dem Seed (dieselbe Form; die Phrasen */
        if (part_i >= nparts) part_i = nparts - 1;          /*  verweisen auf die neuen Varianten) */
        en_st.nparts = (uint8_t)nparts;
        for (i = 0; i < nparts; i++) {
            en_st.part_type[i] = parts[i].type; en_st.part_bars[i] = parts[i].bars; en_st.part_feel[i] = parts[i].feel;
            en_st.part_int[i] = parts[i].intens; en_st.part_trans[i] = parts[i].trans;
        }
    }
    el_update();
}

static void song_end(void)
{
    int j = par[P_JOURNEY];
    if (j == 0) { part_i = 0; bar_i = 0; bann = 0; return; }   /* Aus: der Song von vorn */
    if ((j == 2 && frand() < 0.3f) || (j == 3 && frand() < 0.75f)) {
        /* Manchmal / Oft: der neue Song in einer verwandten Tonart (Grundtonart, Quarte, Quinte, kleine Terz, Ganzton tiefer);
         * der Stil wechselt nie */
        static const int8_t MOD[5] = {0, 5, 7, 3, 10};
        int k;
        do k = MOD[(int)(frand() * 5.0f) % 5]; while (k == key_off);
        key_off = k;
    }
    form_ver = EN_FORM_NOW;                               /* (der nächste Song: die Form von heute, auch nach einem alten Favoriten) */
    song_start(0);
    step_abs = 0;                                          /* (wir sind schon auf der Eins des neuen Songs) */
}

/* Auto-FX wählt mit einem Zufallswert aus der Liste des Pools (P_POOL). All: die Liste von 0.8, der Platz von Growl ist
 * Whisper (so bleibt jede andere Wahl wie in 0.8). Band: was die Band spielt (nie eine Stimme). Sound: Klang, Raum, Stimmen. */
static const uint8_t FX_AUTO[] = {FX_FEEDBACK, FX_SLIDE, FX_FILL, FX_CYMWALL, FX_BELL, FX_REVERSE,   /* (Scream: abgeschaltet) */
                                  FX_WHISPER, FX_WHISPER, FX_CHOIR, FX_STORM, FX_TOMS, FX_DIVE};
static const uint8_t FX_AUTO_BAND[] = {FX_FEEDBACK, FX_SLIDE, FX_FILL, FX_CYMWALL, FX_TOMS, FX_DIVE};
static const uint8_t FX_AUTO_SOUND[] = {FX_BELL, FX_REVERSE, FX_WHISPER, FX_CHOIR, FX_STORM};
static int pool_ok(int i)                 /* gehört der Effekt zum Auto pool, der jetzt gilt? */
{
    const uint8_t *L = par[P_POOL] == 1 ? FX_AUTO_BAND : FX_AUTO_SOUND;
    int n = par[P_POOL] == 1 ? (int)sizeof FX_AUTO_BAND : (int)sizeof FX_AUTO_SOUND, k;
    if (par[P_POOL] == 0) return 1;
    for (k = 0; k < n; k++) if (L[k] == i) return 1;
    return 0;
}

static float auto_fx_wait;
static const vox_place_t *vox_place(int i)
{
    unsigned k;
    for (k = 0; k < sizeof VOX_PLACE / sizeof VOX_PLACE[0]; k++) if (VOX_PLACE[k].fx == i) return &VOX_PLACE[k];
    return 0;
}
static void fx_auto_start(int i)                          /* ein Auto-Effekt: wie von Hand (fx_set), 1 bzw. 2 Takte; Stimmen länger */
{
    fx_set(i, 1);                                         /* (Reverse, Glocke, Slide, Feedback-Ton) */
    if (!(fx_on & 1u << i)) return;
    const vox_place_t *vp = vox_place(i);
    float bars = vp ? (float)vp->bars : i == FX_FILL ? 1.0f : 2.0f;
    auto_fx_i = i;
    auto_fx_left = (float)par[P_TEMPO] > 0 ? 60.0f / tempo_now() * (float)blen_now * 0.25f * bars : 2.0f;
}
static void fx_auto(float dt)
{
    float a = (float)par[P_FXAUTO] * 0.01f;
    /* der Pool wurde umgeschaltet: was Auto-FX nicht mehr darf, endet oder startet nicht (von Hand gespielte Effekte bleiben) */
    if (auto_fx_pend >= 0 && !pool_ok(auto_fx_pend)) auto_fx_pend = -1;
    if (auto_fx_i >= 0 && !pool_ok(auto_fx_i)) { fx_set(auto_fx_i, 0); auto_fx_i = -1; }
    if (auto_fx_i >= 0) {
        auto_fx_left -= dt;
        if (auto_fx_left <= 0.0f) { fx_set(auto_fx_i, 0); auto_fx_i = -1; }
        return;
    }
    if (auto_fx_pend >= 0) {                              /* eine Stimme wartet auf einen passenden Teil, beginnt auf der Eins */
        const vox_place_t *vp = vox_place(auto_fx_pend);
        const part_t *p = cur_part();
        auto_fx_wait -= dt;
        if (!playing || a <= 0.0f || auto_fx_wait <= 0.0f || (fx_on & 1u << auto_fx_pend)) auto_fx_pend = -1;
        else if (step_i == 0 && (vp->types & 1u << p->type) && p->intens >= vp->imin && p->intens <= vp->imax) {
            int i = auto_fx_pend; auto_fx_pend = -1;
            if (!(i == FX_WHISPER && (vox.kind || par[P_VMODE] != 0)) && pool_ok(i)) fx_auto_start(i);   /* (vor dem Start erneut geprüft) */
        }
        return;
    }
    if (a <= 0.0f || !playing) { auto_fx_beat = -1; return; }
    if (auto_fx_beat >= 0) return;
    auto_fx_next -= dt * a;
    if (auto_fx_next > 0.0f) return;
    auto_fx_next = 6.0f + 20.0f * frand();
    const uint8_t *L = par[P_POOL] == 1 ? FX_AUTO_BAND : par[P_POOL] == 2 ? FX_AUTO_SOUND : FX_AUTO;
    int nl = par[P_POOL] == 1 ? (int)sizeof FX_AUTO_BAND : par[P_POOL] == 2 ? (int)sizeof FX_AUTO_SOUND : (int)sizeof FX_AUTO;
    int i = L[(int)(frand() * (float)nl) % nl], tries;
    if (form_ver >= 2) for (tries = 0; tries < 8 && en_fx_silent(i); tries++) i = L[(int)(frand() * (float)nl) % nl];   /* (Nightwatch: nur, was man hört) */
    if (form_ver >= 2 && en_fx_silent(i)) return;
    if (fx_on & 1u << i) return;
    if (i == FX_WHISPER && vox.kind) return;
    if (cpu_pct > 80 && i == FX_CHOIR) return;
    if (par[P_VMODE] != 0 && i == FX_WHISPER) return;     /* die Vocal-Ebene ist an: kein zusätzlicher Whisper; aus: Auto-FX darf flüstern (0.9) */
    if (vox_place(i)) { auto_fx_pend = i; auto_fx_wait = 30.0f; return; }   /* Stimmen nur, wo sie im Song hingehören */
    if (form_ver >= 2 && i != FX_REVERSE) { auto_fx_beat = i; return; }   /* (on_step startet ihn auf der Eins; Reverse endet auf ihr) */
    fx_auto_start(i);
}

int en_fx_once(int i) { return i == FX_FILL || i == FX_BELL || i == FX_SLIDE; }
int en_fx_silent(int i)
{
    return par[P_DLVL] == 0 && (i == FX_FILL || i == FX_CYMWALL || i == FX_TOMS || i == FX_BLAST || i == FX_HALF);
}
static void fx_set(int i, int on)
{
    if (i < 0 || i >= EN_NFX) return;
    if (on == 2 && en_fx_once(i)) {                       /* angetippt: einmal, dann von selbst aus */
        if (!(fx_on & 1u << i)) fx_set(i, 1);
        if (i == FX_BELL) { fx_on &= ~(1u << i); return; }   /* (der Schlag klingt weiter) */
        if (i == FX_FILL) fx_once_bars = step_i * 4 >= blen_now * 3 ? 2 : 1;   /* (im letzten Viertel getippt: der Fill kommt im nächsten Takt) */
        fx_once_on |= 1u << i;
        return;
    }
    fx_once_on &= ~(1u << i);
    if ((i == FX_SCREAM || i == FX_GROWL) && on) return;   /* Scream ist abgeschaltet (19.12.), Growl gestrichen (0.9) */
    if (on) {
        if (cpu_pct > 88 && (i == FX_WHISPER || i == FX_CHOIR)) { en_st.sheds++; return; }
        fx_on |= 1u << i; fx_t[i] = 0.0f;
        int lo = low_root();
        switch (i) {
        case FX_FEEDBACK: fb_note = (gtr[0].cur[0] >= 0 ? gtr[0].cur[0] : lo) + 31; fb_hz = mtof((float)fb_note); break;
        case FX_SLIDE: slide_env = 1.0f; slide_d = 40.0f; break;
        case FX_REVERSE: {
            float sp16 = 1.0f / steps_per_sample();                    /* Samples je 16tel */
            float frac = step_phase;
            float left = ((float)(blen_now - step_i) - frac) * sp16;   /* bis zur nächsten Eins */
            if (left < 0.25f * SR) left += (float)blen_now * sp16;
            rev_wait = 0;
            if (left > (float)(RBN - 2048)) { rev_wait = (int)left - (RBN - 2048); left = (float)(RBN - 2048); }   /* später anfangen, auf der Eins enden */
            rev_len = (int)left; rev_pos = 0; rev_start = -1;
            break;
        }
        case FX_SCREAM: vox_start(FX_SCREAM, (float)(lo + VX_SCREAM_NOTE)); break;
        case FX_WHISPER: vox_start(FX_WHISPER, (float)(lo + 24)); break;
        case FX_CHOIR: choir.tgt = 1.0f; break;
        case FX_BELL: bell_lead = 0; bell_trig((float)(lo + 24)); break;
        default: break;
        }
    } else {
        if (!(fx_on & 1u << i)) return;
        fx_on &= ~(1u << i);
        switch (i) {
        case FX_SCREAM: case FX_GROWL: case FX_WHISPER: if (vox.kind == i) { vox.kind = 0; vox.tgt = 0.0f; } break;
        case FX_CHOIR: choir.tgt = 0.0f; break;
        default: break;
        }
    }
}

static void do_cmds(void)
{
    while (cmd_r != cmd_w) {
        uint32_t c = cmd_ring[cmd_r % NCMD], t = c >> 24, a = (c >> 8) & 0xFFFFu, b = c & 0xFFu;
        BARRIER();
        cmd_r++;
        switch (t) {
        case C_PLAY:
            if (a) {                                      /* spielen (ein laufendes Ende wird abgebrochen) */
                if (!playing && nparts && step_abs >= 0) {   /* weiter nach STOP: der Takt von seiner Eins an, mit Kick und Crash (1.0) */
                    int i;
                    if (step_abs <= step_i) { step_abs = -1; bar_i = 0; step_i = 0; step_phase = 0.0f; }   /* (im ersten Takt: der Song von vorn) */
                    else { step_abs -= step_i + 1; bar_i--; step_i = blen_now - 1; step_phase = 1.0f; }
                    for (i = 0; i < 3; i++) { gtr[i].next_pick = -1; gtr[i].pick_base = part_start; arp_last[i] = -1; }
                    bell_last = -1; resume_hit = 1;
                }
                playing = 1; stop_pending = 0;
                if (nparts == 0) song_start(seed_now);
                sleep_fade = 1.0f; en_st.asleep = 0; sample_n = 0;
            } else if (playing && !stop_pending) {
                stop_pending = 1;                         /* erst den Takt zu Ende, dann der Schluss */
            } else {                                      /* zweimal STOP: sofort aus */
                int i;
                playing = 0; stop_pending = 0;
                for (i = 0; i < 3; i++) mute_gtr(i, 0.99f);
                bass.amp = 0.0f;
            }
            break;
        case C_NEW:
            key_off = new_key_req; key_home = par[P_ROOT] | par[P_STYLE] << 8;   /* (sonst fiele die Tonart gleich wieder auf die Grundtonart) */
            form_ver = new_form_req; song_start(new_seed); break;
        case C_NEXT: next_req = 1; part_req = -1; break;   /* (der letzte Wunsch gilt, 1.0) */
        case C_PREQ: part_req = (int)a; next_req = 0; break;
        case C_BANN: bann = (int)a; break;
        case C_KEY: {
            int note = (int)a, i, j;
            if (b) {
                for (i = 0; i < nheld; i++) if (held[i] == note) break;
                if (i == nheld && nheld < MAXHELD) held[nheld++] = (int8_t)note;
                if (par[P_KEYS] == KEYS_HOLD) { en_st.keys_own = 1; keys_own_bars = 1; keys_pick_idx = -1; }
            } else {
                for (i = 0; i < nheld; i++)
                    if (held[i] == note) { for (j = i; j < nheld - 1; j++) held[j] = held[j + 1]; nheld--; break; }
                if (!nheld && par[P_KEYS] == KEYS_HOLD) { mute_gtr(0, 0.9f); mute_gtr(1, 0.9f); }
                if (!nheld && par[P_KEYS] == KEYS_LEAD) mute_gtr(2, 0.95f);
            }
            break;
        }
        case C_KEYSOFF: nheld = 0; break;
        case C_FX: fx_set((int)a, (int)b); break;
        case C_FXOFF: { int i; for (i = 0; i < EN_NFX; i++) fx_set(i, 0); break; }
        case C_OUT: headphones = (int)a; break;
        case C_STAGE: if (b < P_NPARAMS) { par_stage[b] = (int16_t)(uint16_t)a; stage_mask[b >> 5] |= 1u << (b & 31); } break;
        case C_SWITCH: sw_armed = 1; en_st.sw_armed = 1; if (!playing && do_switch()) step_abs = -1; break;
        case C_SWCANCEL: { int i; sw_armed = 0; en_st.sw_armed = 0; for (i = 0; i < (int)(sizeof stage_mask / 4); i++) stage_mask[i] = 0; break; }
        case C_PANIC: { int i; for (i = 0; i < 3; i++) mute_gtr(i, 0.0f); playing = 0; nheld = 0; fx_on = 0; fx_once_on = 0; break; }
        default: break;
        }
    }
}

/* ein neuer 16tel: Teile, Drums, Bass, Fläche, Rekorder */
/* der vorgemerkte Wechsel: ist der Takt, der jetzt beginnt (bar_i), der Wechselpunkt? */
static int sw_bars_left(int bar_next)    /* ganze Takte nach dem laufenden bis zum Wechsel */
{
    int bars = cur_part()->bars, left;
    if (par[P_SWITCH] == 1) { left = (4 - bar_next % 4) % 4; if (bar_next + left > bars) left = bars - bar_next; }
    else if (par[P_SWITCH] == 2) left = bars - bar_next;
    else left = 0;
    return left < 0 ? 0 : left;
}
static int sw_due(void) { return par[P_SWITCH] == 0 || bar_i >= cur_part()->bars || sw_bars_left(bar_i) == 0; }
static int do_switch(void)                 /* 1: ein neuer Song, 0: nur neue Harmonien */
{
    int p, prog = 0, other = 0;
    for (p = 0; p < P_NPARAMS; p++)
        if (stage_mask[p >> 5] >> (p & 31) & 1u) {
            if (p == P_PROG) prog = 1; else if (par_stage[p] != par[p]) other = 1;
            par[p] = par_stage[p]; par_ui[p] = par_stage[p];
        }
    for (p = 0; p < (int)(sizeof stage_mask / 4); p++) stage_mask[p] = 0;
    sw_armed = 0; en_st.sw_armed = 0; en_st.sw_left = 0;
    en_st.sw_count++;
    if (prog && !other) {                                  /* nur die Folge: derselbe Song, neue Harmonien, das Riff von vorn */
        riffs_refresh();
        part_start = step_abs < 0 ? 0 : step_abs;
        return 0;
    }
    key_off = 0;
    form_ver = EN_FORM_NOW;                               /* (der nächste Song: die Form von heute, auch nach einem alten Favoriten) */
    song_start(0);
    step_abs = 0;                                          /* (wir sind schon auf der Eins des neuen Songs) */
    return 1;
}
/* ein Schlag der Band an einer Grenze (Teil, Durchlauf, Wechsel, Schluss): Crash, dazu vielleicht der Kick. Bei Frenzy 0
 * schweigt das Schlagzeug ganz (1.0), außer ein Effekt holt es. */
static int drums_off(void) { return rage_level() == 0 && !(fx_on & (1u << FX_BLAST | 1u << FX_HALF | 1u << FX_RAGE)); }
static void accent_hit(float cr, int kick)
{
    if (par[P_DLVL] > 0 && drums_off()) return;           /* (Drums 0, Nightwatch: ohnehin stumm; das Rauschen bleibt wie bei alten Songs) */
    crash.env = cr;
    if (kick) kick_trig(1.0f);
}
static void on_step(void)
{
    int lo = low_root(), feel;
    step_abs++;
    if (step_abs == 0) { step_i = 0; part_start = 0; el_update(); blen_now = riff_blen(cur_riff()); }
    else if (++step_i >= blen_now) {                      /* ein neuer Takt */
        step_i = 0;
        bar_i++;
        if (stop_pending) {                               /* der Schluss: Crash, Kick, Bass, ein klingender Akkord */
            int8_t fin[3];
            int k;
            fin[0] = (int8_t)lo; fin[1] = (int8_t)(lo + 7); fin[2] = (int8_t)(lo + 12 + third_of(0));
            accent_hit(1.0f, 1); snare.na = snare.ta = 0.0f;
            for (k = 0; k < 2; k++) pick_gtr(k, fin, 1, 0);
            mute_gtr(2, 0.99f);
            bass_trig((float)(lo - 12), 1);
            fx_on &= (1u << FX_FREEZE);                   /* Effekte aus (der ewige Hall darf weiterklingen) */
            stop_pending = 0;
            playing = 0;
            en_st.feel = FE_NONE;
            return;
        }
        if (sw_armed && sw_due()) { do_switch(); accent_hit(1.0f, 1); }   /* der vorgemerkte Wechsel: auf der Eins */
        if (en_st.keys_own && !nheld) { if (--keys_own_bars <= 0) en_st.keys_own = 0; }
        if (part_req >= 0) {                              /* Arrangeur */
            int k, found = -1;
            for (k = 0; k < nparts; k++) { int pi = (part_i + 1 + k) % nparts; if (parts[pi].type == part_req) { found = pi; break; } }
            if (found < 0 && nparts < MAXPARTS) {          /* den Teil gibt es nicht: er wird angehängt */
                static const uint8_t RIFF_OF[PT_N] = {R_A, R_A, R_B, R_C, R_D, R_A, R_D};
                add_part(part_req, 8, part_req == PT_BRIDGE ? FE_HALF : FEEL_OF[par[P_STYLE] % EN_NSTYLES][part_req == PT_CLIMAX ? 3 : 0], RIFF_OF[part_req], part_req == PT_CLIMAX);
                found = nparts - 1;
                en_st.nparts = (uint8_t)nparts;
                en_st.part_type[found] = parts[found].type; en_st.part_bars[found] = parts[found].bars; en_st.part_feel[found] = parts[found].feel;
            }
            part_i = found; bar_i = 0; part_req = -1;
            accent_hit(0.9f, 0);
        } else if (next_req == 1 || (!bann && bar_i >= cur_part()->bars)) {
            int tr_was = cur_part()->trans;
            next_req = 0;
            bar_i = 0;
            if (++part_i >= nparts) song_end();
            if (cur_part()->link) {                        /* jede Teilgrenze: ein Bogen nur mit dem leisen Crash wie jeder Durchlauf, */
                if (cur_part()->intens >= 3 && cur_part()->feel != FE_NONE) accent_hit(0.3f + 0.01f * (float)par[P_CYM], 0);
            } else if (cur_part()->type != PT_INTRO) accent_hit(cur_part()->type == PT_OUTRO ? 0.7f : 1.0f, tr_was != TR_DIRECT);   /* sonst Crash (nach dem Übergang mit Kick) */
        } else if (bann && bar_i >= cur_part()->bars) {
            if (cur_part()->trans != TR_DIRECT) accent_hit(1.0f, 1);
            bar_i = 0;
        } else if (resume_hit && cur_part()->feel != FE_NONE && cur_part()->type != PT_INTRO && cur_part()->type != PT_OUTRO) accent_hit(0.8f, 1);
        resume_hit = 0;
        lo = low_root();                                  /* (ein neuer Song oder eine neue Tonart: Fläche, Bass und Glocke ab hier darauf, 1.0) */
        if (bar_i == 0 && (en_scale_mask(par[P_SCALE]) != cur_mask || par[P_PROG] != prog_built || (par[P_MINOR] != 0) != min_built)) riffs_refresh();   /* Skala, Folge oder Moll geändert: neue Riffs ab diesem Teil */
        if (bar_i == 0) part_start = step_abs;            /* ein neuer Teil (oder der Bann von vorn): das Riff von vorn */
        el_update();
        blen_now = riff_blen(cur_riff());
        {                                                 /* der Feedback-Übergang (letzter Takt: die Gitarren schweigen) */
            int fb = tr_now() == TR_FB;
            if (fb && !tr_fb) { fb_note = (gtr[0].cur[0] >= 0 ? gtr[0].cur[0] : lo) + 31; fb_hz = mtof((float)fb_note); }
            tr_fb = fb;
        }
        {                                                 /* ein Crash am Anfang jedes Riff-Durchlaufs (ab Intensität 3) */
            const riff_t *B = &riffs[cur_part()->el[0] % R_N];
            int eb = B->bars < 4 ? 4 : B->bars;
            if (bar_i && B->bars && bar_i % eb == 0 && cur_part()->intens >= 3 && cur_part()->feel != FE_NONE)
                accent_hit(0.3f + 0.01f * (float)par[P_CYM], 0);
        }
        if (fx_once_on & 1u << FX_FILL && --fx_once_bars <= 0) fx_set(FX_FILL, 0);   /* angetippt: ein Fill, dann aus */
        if (auto_fx_beat >= 0) {                          /* (Songform 2) Auto-FX beginnt auf der Eins */
            int i2 = auto_fx_beat; auto_fx_beat = -1;
            if (pool_ok(i2) && !(fx_on & 1u << i2)) fx_auto_start(i2);
        }
        if ((fx_on & 1u << FX_BELL)) { bell_lead = 0; bell_trig((float)(lo + 24)); }
        en_st.lead_on = cur_part()->lead;
    }
    feel = playing ? feel_now() : FE_NONE;
    en_st.feel = (uint8_t)feel;
    if (playing && par[P_DLVL] > 0) drums_step(step_i, feel, bar_i == cur_part()->bars - 1);
    stop_q = playing && feel != FE_NONE && tr_now() == TR_STOP && stop_quiet(step_i, blen_now);
    /* Bass */
    if (stop_q) {
        if (step_i == stop_gap(blen_now) - (cur_part()->slen == SL_8 ? 0 : 1)) bass.adec = tc(0.03f);   /* Stopp: der Bass klingt kurz ab */
    } else if (playing && feel != FE_NONE) {
        int r = root_now(step_abs), ring = part_ring();
        while (r >= lo + 12) r -= 12;
        if (ring ? step_i == 0 : !(step_i & 1)) bass_trig((float)(r - 12), ring);
    } else if (playing && part_ring() && step_i == 0 && cur_part()->type != PT_INTRO) {
        int r = root_now(step_abs); while (r >= lo + 12) r -= 12;
        bass_trig((float)(r - 12), 1);
    }
    /* Fläche und Chor auf dem Grundton */
    {
        const part_t *p = cur_part();
        float a = (float)par[P_ATMO] * 0.01f, want;
        int lv = rage_level();
        want = p->type == PT_INTRO || p->type == PT_OUTRO ? 1.0f : p->type == PT_BRIDGE ? 0.9f : lv == 0 ? 1.0f : 0.75f;
        if (par[P_STYLE] == ST_SYMPH) want = want < 0.7f ? 0.7f : want;
        pad.tgt = playing ? a * want : 0.0f;
        {                                                 /* der Chor von selbst: wo der Stil ihn will */
            float cw = choir_style * a;
            if (p->gout && p->type == PT_OUTRO) cw = (cw > 0.5f * a ? cw : 0.5f * a) * 1.4f;   /* 0.9: das Outro gehört dem Chor (Symphonic) */
            else if (p->type == PT_INTRO || p->type == PT_OUTRO) cw *= 0.6f;
            else if (p->type == PT_A || p->type == PT_C) cw *= par[P_STYLE] == ST_NIGHT ? 0.8f : 0.0f;
            choir_auto = playing ? cw : 0.0f;
        }
        if (step_i == 0) {
            int r = root_now(step_abs) % 12, th = third_of((r - lo % 12 + 12) % 12), k;
            int nt[3] = {48 + r, 48 + r + th, 48 + r + fifth_of((r - lo % 12 + 12) % 12)};   /* (bis 19.12.: 52 + r, eine große Terz zu hoch) */
            if (nt[0] > 58) for (k = 0; k < 3; k++) nt[k] -= 12;
            for (k = 0; k < 3; k++) nt[k] += (int)pad_oct;
            for (k = 0; k < 3; k++) { pad.f[k * 2] = mtof((float)nt[k] - 0.07f); pad.f[k * 2 + 1] = mtof((float)nt[k] + 0.08f); }
            int cn[4] = {nt[0] - 12, nt[0] - 5, nt[0], nt[1]};
            for (k = 0; k < 4; k++) choir.f[k] = mtof((float)cn[k]);
            vox_root = 48 + r;
            if (bar_i % 2 == 0 && vtrand() < 0.5f) choir_vowel((int)(vtrand() * 3.0f));   /* der Chor wechselt den Vokal, langsam */
        }
        wind.tgt = playing ? ((float)par[P_WIND] * 0.01f) * (p->type == PT_INTRO || p->type == PT_OUTRO || lv == 0 ? 1.0f : 0.3f)
                             + ((fx_on & 1u << FX_STORM) ? 1.2f : 0.0f) : 0.0f;
    }
    /* Akkordanzeige */
    {
        const riff_t *R = cur_riff();
        int k, c = 0;
        int bl = riff_blen(R);
        if (sw_armed) en_st.sw_left = (uint16_t)(blen_now - step_i + sw_bars_left(bar_i + 1) * blen_now);
        if (R->nch) {                                      /* die Akkorde des Riffs (die Kernfolge), der jetzige */
            int kn = R->kshow ? R->kshow : R->nch, bar = riff_ix(step_abs) / bl, j, acc = 0;
            if (kn > 4) kn = 4;
            for (j = 0; j < R->nch - 1; j++) { acc += R->cd[j]; if (bar < acc) break; }
            for (k = 0; k < kn; k++)                       /* (der markierte: der Grundton, der jetzt klingt; am Ende einer Phrase weicht */
                en_st.chord_root[k] = (uint8_t)pc12(k == j % kn ? R->root[riff_ix(step_abs)] : R->ch[k]);   /*  die Variante von der Folge ab, 1.0) */
            en_st.chord_n = (uint8_t)kn; en_st.chord_i = (uint8_t)(j % kn);
        } else {
        for (k = 0; k < 4; k++) { en_st.chord_root[k] = (uint8_t)((R->root[(k * bl) % (R->bars * bl)] + 120) % 12); c++; }
        en_st.chord_n = (uint8_t)(R->bars == 2 ? 2 : 4);
        en_st.chord_i = (uint8_t)(riff_ix(step_abs) / bl);
        }
        en_st.blen = (uint8_t)bl; en_st.meter = (uint8_t)(R->meter & 3);
    }
    rate_now = trem_rate(); ring_now = part_ring();
    en_st.steps++;
}

/* die Uhr: ganze 16tel (step_abs) plus Bruchteil; bleibt über Stunden genau (kein großer Float-Zähler) */
static inline void clock_tick(float sps)
{
    if (step_abs < 0) on_step();                          /* die Eins des Songs sofort */
    else {
        step_phase += sps;
        if (step_phase >= 1.0f) { step_phase -= 1.0f; on_step(); }
    }
    sample_n++;
}

/* der Anschlag der Gitarren (je Gitarre mit eigenem Timing) */
static void guitars_pick(void)
{
    float sps = steps_per_sample();
    float pos16 = (float)(step_abs - part_start) + step_phase;   /* 16tel seit Beginn des Teils, gebrochen (bleibt klein) */
    int k;
    float rate = rate_now;
    int ring = ring_now;
    int keys = en_st.keys_own && nheld && par[P_KEYS] == KEYS_HOLD;
    int tr = tr_now();                                    /* Übergang im letzten Takt */
    if (cur_riff()->half || cur_part()->hrate) rate *= 0.5f;   /* Variante mit halbem Rhythmus; 0.9: Riff B mit eigener Rhythmik (Raw) */
    if (keys) { static const float KR[4] = {0.5f, 1.0f, 1.5f, 2.0f}; rate = KR[par[P_KRATE] & 3]; ring = 0; }   /* Anschläge je 16tel (bis 0.9.2: 32nd doppelt so schnell) */
    (void)sps;
    for (k = 0; k < 3; k++) {
        gtr_t *g = &gtr[k];
        int8_t notes[3];
        gacc = 1.0f;
        float jit = g->off + (float)par[P_DOUBLE] * 0.01f * g->jit;     /* Samples */
        float ppos = (pos16 - jit * sps) * rate;          /* Anschlagindex mit Versatz, ab dem Teilbeginn */
        if (g->pick_base != part_start) {                 /* ein neuer Teil: der letzte Index im neuen Maß */
            float sh = (float)(part_start - g->pick_base) * rate;
            g->next_pick -= (int)fm_floorf(sh + 0.5f);
            g->pick_base = part_start;
        }
        int pi = (int)fm_floorf(ppos);
        if (pi == g->next_pick) continue;
        if (pi < g->next_pick && g->next_pick - pi < 4) continue;
        g->next_pick = pi;
        int step = part_start + (int)fm_floorf((float)pi / rate);
        if (!playing) continue;
        if (k == 2) {                                     /* Lead */
            if (nheld && par[P_KEYS] == KEYS_LEAD) {
                int top = held[0], i;
                for (i = 1; i < nheld; i++) if (held[i] > top) top = held[i];
                notes[0] = (int8_t)(top + 12 * par[P_LOCT]); notes[1] = notes[2] = -1;
                pick_gtr(2, notes, 0, pi);
                continue;
            }
            if (fx_on & 1u << FX_DISSO) {                     /* Dissonanz: die Lead reibt oben, kleine None */
                notes[0] = (int8_t)(low_root() + 25 + ((step / 8) & 1)); notes[1] = notes[2] = -1;
                pick_gtr(2, notes, 0, pi);
                continue;
            }
            if (cur_part()->garp && par[P_LEAD] > 0) {    /* 0.9: die Lead spielt das Arpeggio-Motiv weiter (Blackgaze; Lead 0: nicht; Pegel und OCT wie die Lead) */
                const riff_t *A = &riffs[(cur_part()->garp - 1) & 3];
                int La = A->bars * riff_blen(A), ra;
                if (La > 0 && A->kind == RK_ARP) {
                    ra = (step - part_start) % La; if (ra < 0) ra += La;
                    if (A->ring[ra] && step != arp_last[2]) {
                        int lo = low_root(), top = -1, q;
                        for (q = 0; q < 3; q++) if (A->n[ra][q] >= 0 && A->n[ra][q] > top) top = A->n[ra][q];
                        arp_last[2] = step;
                        if (top >= 0) { notes[0] = (int8_t)(lo + A->lo_off + top + 12 + 12 * par[P_LOCT]); notes[1] = notes[2] = -1; pick_gtr(2, notes, 1, pi); }
                    }
                    continue;
                }
            }
            if (!cur_part()->lead || cur_part()->type == PT_INTRO) { if (g->cur[0] >= 0) mute_gtr(2, 0.985f); continue; }
            if (cur_part()->ldel) {                       /* 0.9: die Antwort einen Schlag später (DSBM), die Pausen bleiben */
                int d = (cur_riff()->meter & 3) == M_68 ? 6 : 4;
                if (step - part_start < d) { if (g->cur[0] >= 0) mute_gtr(2, 0.985f); continue; }
                step -= d;
            }
            if ((!(cur_part()->lmask >> en_st.el_i & 1u) || tr == TR_FB ||
                           (tr == TR_STOP && stop_quiet(riff_ix(step) % riff_blen(cur_riff()), riff_blen(cur_riff()))))) {
                if (g->cur[0] >= 0) mute_gtr(2, tr == TR_STOP && !STAB[st_now()].stop_ring ? 0.9f : 0.985f);   /* v2: die Lead spielt nur ganze Phrasen */
                continue;
            }
            if (!gtr_notes(step, 2, notes)) continue;
            if (st_now() == ST_NIGHT) {                   /* Nachtwache: die Melodie spielt die Glocke (Dungeon Synth) */
                const riff_t *R = cur_riff();
                int rs = riff_ix(step), L = R->bars * riff_blen(R), prev = R->lead[(rs + L - 1) % L];
                if (step != bell_last && (rs % riff_blen(R) == 0 || R->lead[rs] != prev)) {
                    bell_last = step; bell_lead = 1; bell_trig((float)notes[0]);
                }
                if (g->cur[0] >= 0) mute_gtr(2, 0.985f);
                continue;
            }
            if (STAB[st_now()].lead_ring) {                   /* lange klingende Töne (neuer Ton oder Taktbeginn) */
                static int lead_bar = -1;                 /* (der Takt, in dem zuletzt angeschlagen wurde: sein erster 16tel) */
                int bl3 = riff_blen(cur_riff()), bs = step - riff_ix(step) % bl3;
                if (notes[0] != g->cur[0] || bs != lead_bar) { lead_bar = bs; pick_gtr(2, notes, 1, pi); }
                continue;
            }
            pick_gtr(2, notes, ring && riff_ix(step) % riff_blen(cur_riff()) != 0 ? 0 : ring, pi);
            continue;
        }
        if (keys) {                                       /* Tremolo von Hand: dieselbe Betonung wie der Generator (0.8) */
            const riff_t *Rk = cur_riff(); int blk = riff_blen(Rk); float q = (float)pi / rate;
            gacc = acc_w(riff_ix(step) % blk, bar_i, blk, Rk->meter & 3, q - fm_floorf(q) > 0.01f, 0.80f);
            key_voicing(notes); pick_gtr(k, notes, 0, pi); gacc = 1.0f; continue;
        }
        if (en_st.keys_own) continue;                     /* nach dem Loslassen: Ruhe bis zur nächsten Eins */
        const part_t *p = cur_part();
        {                                                 /* das Intro baut sich auf; Übergänge Stopp und Feedback */
            int bl2 = riff_blen(cur_riff());
            if (tr == TR_STOP && stop_quiet(riff_ix(step) % bl2, bl2)) {   /* Stopp: abdämpfen oder ausklingen (stop_ring) */
                if (g->cur[0] >= 0) mute_gtr(k, STAB[st_now()].stop_ring ? 0.99f : 0.9f);
                continue;
            }
            if ((p->type == PT_INTRO && k == 1 && bar_i < p->bars / 2) || tr == TR_FB || (p->thin && k == 1 && bar_i >= p->bars - 2) ||
                (p->solo1 && k == 1) || (p->gout && (p->type != PT_OUTRO || par[P_ATMO] >= 25)))   /* (0.9: nur eine Gitarre; das Outro dem Chor,
                                                                 außer bei kaum Fläche und Chor: ATMO unter 25, sonst bliebe es still) */
                { if (g->cur[0] >= 0) mute_gtr(k, 0.9f); continue; }
        }
        const riff_t *R = cur_riff();
        int rs = riff_ix(step), bl = riff_blen(R);
        if (p->type == PT_OUTRO && R->kind != RK_ARP) {
            if (bar_i == 0 && rs % bl == 0) { int lo = low_root(); notes[0] = (int8_t)lo; notes[1] = (int8_t)(lo + 7); notes[2] = (int8_t)(lo + 12 + third_of(0)); pick_gtr(k, notes, 1, pi); }
            continue;
        }
        gtr_notes(step, k, notes);
        { float q = (float)pi / rate; gacc = acc_w(rs % bl, bar_i, bl, R->meter & 3, q - fm_floorf(q) > 0.01f, 0.80f); }
        if (R->kind == RK_ARP) {                          /* Arpeggio: je Ton ein Anschlag, die anderen klingen weiter */
            if (R->ring[rs] && step != arp_last[k]) { arp_last[k] = step; pick_gtr(k, notes, 1, pi); }
            continue;
        }
        if (ring) {
            if (R->ring[rs] || R->kind != RK_OPEN) {
                if (rs % bl == 0 || R->ring[rs]) pick_gtr(k, notes, 1, pi);
            }
            gacc = 1.0f;
            continue;
        }
        pick_gtr(k, notes, 0, pi);
        gacc = 1.0f;
    }
}

/* ================================================================== Init */
void en_init(void)
{
    int i, k;
    en_style_recipe(ST_RAW, (int16_t *)par);
    for (i = 0; i < P_NPARAMS; i++) par_ui[i] = par[i];
    noise_init();                                 /* gleich hier: sonst zieht sie 4096 Zufallszahlen erst im ersten Song (0.8) */
    body_now = -1.0f; carve_chw = 0.0f; carve_def_sty = -1;   /* (0.9: gleitende Regelung) */
    tone_char = tone_gain = tone_body = tone_carve = tone_sty = -1;
#if defined(EN_HOST) || defined(PLAT_HOST)
    { const char *e;                              /* Hörvergleich im Simulator: FROST_BODY, FROST_HOLD (0..2, auch 0,5), FROST_ACC (0..1,2), FROST_MUTE */
      if ((e = getenv("FROST_BODY"))) en_body_force = (float)atof(e);
      if ((e = getenv("FROST_HOLD"))) en_hold_force = (float)atof(e);
      if ((e = getenv("FROST_ACC"))) en_acc_force = (float)atof(e);
      if ((e = getenv("FROST_CARVE"))) body_carve = (float)atof(e);
      if ((e = getenv("FROST_MUTE"))) en_solo_off = (unsigned)atoi(e);
      if ((e = getenv("FROST_NOGLIDE"))) en_noglide = atoi(e);
      if ((e = getenv("FROST_FORM"))) en_form_force = atoi(e);
      if ((e = getenv("FROST_FORMOPS"))) form_ops = (uint32_t)strtoul(e, 0, 0);
      if ((e = getenv("FROST_BODYDEF"))) { float *f = &body_test.th0; int k; for (k = 0; k < 10 && *e; k++) { f[k] = (float)atof(e); while (*e && *e != ',') e++; if (*e) e++; } } }
#endif
    for (i = 0; i < 3; i++) {
        gtr_t *g = &gtr[i];
        g->nstr = i == 2 ? 1 : 3;
        g->acc = 1.0f;
        for (k = 0; k < g->nstr; k++) {
            ks_t *s = &g->str[k];
            s->buf = ksbuf[i * 3 + k];
            int j; for (j = 0; j < KSN; j++) s->buf[j] = 0.0f;
            s->w = 0; s->bright = 0.55f; s->apa = 0.25f; s->loss = 0.97f; s->lp = s->apx = s->apy = 0.0f; s->bend = 0.0f;
            ks_note(s, 40.0f, 0.0f);
            g->cur[k] = -1;
        }
        g->art = 1.0f;
        g->next_pick = -1;
    }
    gtr[0].cents = -4.0f; gtr[0].jit = 110.0f; gtr[0].off = 0.0f;
    gtr[1].cents = 6.0f;  gtr[1].jit = 155.0f; gtr[1].off = 90.0f;
    gtr[2].cents = 0.0f;  gtr[2].jit = 60.0f;  gtr[2].off = 40.0f;
    bq_set(&kick.chp, HP, 2500.0f, 0.7f, 0); bq_set(&kick.hpo, HP, 42.0f, 0.8f, 0);
    bq_set(&snare.bp, BP, 3000.0f, 0.6f, 0); bq_set(&snare.hp, HP, 600.0f, 0.7f, 0);
    metal_init(&ride, 1.9f, 0.55f, 5000.0f, 0.15f);
    metal_init(&hat, 2.2f, 0.035f, 7000.0f, 0.4f);
    metal_init(&crash, 1.6f, 1.5f, 3500.0f, 0.55f);
    bq_set(&bass.hp, HP, 38.0f, 0.7f, 0);
    bq_set(&pad.lp, LP, 1400.0f, 0.7f, 0);
    for (i = 0; i < 8; i++) choir.dt[i] = (i < 4 ? -0.0035f : 0.0035f) * (1.0f + 0.3f * (float)(i & 3));   /* je ±6..12 Cent */
    choir_vowel(0); for (i = 0; i < 3; i++) choir.fv[i] = choir.ft[i];
    choir_filters();
    for (i = 0; i < 2; i++) {
        bq_set(&cel_hp[i], HP, 450.0f, 0.8f, 0); bq_set(&cel_lp[i], LP, 2600.0f, 0.9f, 0);
        bq_set(&kv_lp[i], LP, 9000.0f, 0.7f, 0);
        bq_set(&spk_hp[i], HP, 140.0f, 0.7f, 0); bq_set(&spk_hp2[i], HP, 140.0f, 0.7f, 0); bq_set(&spk_lo[i], BP, 180.0f, 1.0f, 0);
    }
    rev_init();
    for (i = 0; i < RBN; i++) ring[i] = 0;
    en_st.part_next = 0xFF;
    en_st.bpm = (float)par[P_TEMPO];
    playing = 0;                                           /* nach dem Einschalten: Ruhe, PLAY startet */
    song_start(666u);
    en_st.playing = 0;
}

/* ================================================================== Render */
/* am Blockende: Filterzustände, die gegen null laufen, auf null (Denormal-Zahlen bremsen manche FPU um das 30-Fache) */
static void flush_states(void)
{
    static bq_t *const BQ[] = {&kick.chp, &kick.hpo, &snare.bp, &snare.hp, &ride.h1, &ride.h2, &hat.h1, &hat.h2, &crash.h1,
                               &crash.h2, &bass.lp, &bass.lp2, &bass.hp, &pad.lp, &wind.bp, &vox.f[0], &vox.f[1], &vox.f[2],
                               &vox.f[3], &vox.hp, &vox.lp, &vox.cf, &choir.fm[0], &choir.fm[1], &choir.fm[2], &choir.fs,
                               &cel_hp[0], &cel_hp[1],
                               &cel_lp[0], &cel_lp[1], &kv_lp[0], &kv_lp[1], &spk_hp[0], &spk_hp[1], &spk_hp2[0],
                               &spk_hp2[1], &spk_lo[0], &spk_lo[1]};
    int k, j;
    for (k = 0; k < (int)(sizeof BQ / sizeof BQ[0]); k++) { BQ[k]->z1 = fm_flush(BQ[k]->z1); BQ[k]->z2 = fm_flush(BQ[k]->z2); }
    for (k = 0; k < 3; k++) {
        gtr_t *g = &gtr[k];
        bq_t *f = &g->tight;
        for (j = 0; j < GTR_NBQ; j++) { f[j].z1 = fm_flush(f[j].z1); f[j].z2 = fm_flush(f[j].z2); }
        g->pv1 = fm_flush(g->pv1); g->pv2 = fm_flush(g->pv2); g->mute_lp = fm_flush(g->mute_lp); g->env = fm_flush(g->env);
        for (j = 0; j < 3; j++) { ks_t *s = &g->str[j]; s->lp = fm_flush(s->lp); s->apx = fm_flush(s->apx); s->apy = fm_flush(s->apy);
                                  s->bend = fm_flush(s->bend); }   /* (die Anschlag-Hüllkurve klingender Saiten; 1 - bend bleibt gleich) */
    }
    for (k = 0; k < 4; k++) { cL[k].s = fm_flush(cL[k].s); cR[k].s = fm_flush(cR[k].s); }
}
/* Ruhe: alles auf null (beim nächsten PLAY beginnt es sauber; vorher wird nichts gerechnet) */
static int idle;
static void silence_all(void)
{
    int k;
    for (k = 0; k < 3; k++) gtr_sleep(&gtr[k]);
    rev_init();
    kick.amp = kick.click = 0.0f; snare.na = snare.ta = 0.0f; ride.env = hat.env = crash.env = 0.0f; tom.amp = 0.0f;
    bass.amp = 0.0f; pad.lvl = 0.0f; wind.lvl = 0.0f; choir.amp = 0.0f; vox.amp = 0.0f; bell.amp = 0.0f;
    fb_amp = 0.0f; slide_env = 0.0f;
    flush_states();
}

static float pL[2][BLK] EN_POOL, pR[2][BLK] EN_POOL, pS[2][BLK] EN_POOL, pG[2][BLK] EN_POOL;   /* der Rest der Band, je Block */
static int pend_ok;                      /* der vorige Block wartet auf seine Gitarren */
static uint32_t pend_n;
static void render_blk(int32_t *out, uint32_t n, uint32_t gain_q12);
void en_render(int32_t *out, uint32_t n, uint32_t gain_q12)
{
    while (n > BLK) { render_blk(out, BLK, gain_q12); out += 2 * BLK; n -= BLK; }
    render_blk(out, n, gain_q12);
}
static void render_blk(int32_t *out, uint32_t n, uint32_t gain_q12)
{
    uint32_t i;
    cb ^= 1;                                              /* die Steuerung füllt jetzt diesen Block */
    ngev[cb][0] = ngev[cb][1] = ngev[cb][2] = 0;
    cur_i = 0;
    {   /* die Werte der Oberfläche: ein Satz für den ganzen Block */
        int p;
        for (p = 0; p < P_NPARAMS; p++) par[p] = par_ui[p];
    }
    do_cmds();
    if ((par[P_ROOT] | par[P_STYLE] << 8) != key_home) { key_home = par[P_ROOT] | par[P_STYLE] << 8; key_off = 0; }   /* Tonart oder Stil von Hand: die Reise beginnt in der Grundtonart */
    en_st.key_off = (uint8_t)key_off;
    if (sw_armed && !playing && do_switch()) step_abs = -1;     /* (nach einem STOP: sofort) */
    if (!playing && par[P_STYLE] % EN_NSTYLES == en_st.song_style && (par[P_PROG] != prog_built || (par[P_MINOR] != 0) != min_built)) riffs_refresh();   /* Folge oder Moll im Stopp gewählt: die Riffs gleich neu (nicht nach einer Stilwahl: da kommt gleich ein neuer Song) */
    v2_work_one();                                                /* ein Bauschritt je Block (Riffs, Varianten) */
    if (!playing && play_fade <= 0.0f) {                 /* Ruhe: nichts klingt, nichts wird gerechnet */
        if (!idle) { idle = 1; silence_all(); }
        for (i = 0; i < 2u * n; i++) out[i] = 0;
        en_st.out_level = 0.0f;
        en_st.playing = 0; en_st.stopping = 0; en_st.fx_on = fx_on; en_st.vox_on = 0; en_st.choir_on = 0;
        en_st.bann = (uint8_t)bann; en_st.bpm = tempo_now();
        en_st.part_next = (uint8_t)(part_req >= 0 ? part_req : 0xFF);
        en_st.kick_glow = en_st.snare_glow = en_st.crash_glow = en_st.gtr_glow = 0.0f;
        pend_ok = 0;
        return;
    }
    idle = 0;
    float sps = steps_per_sample();
    float dt = (float)n / SR;
    int k;
    /* Klangfarbe der Gitarren bei Änderung */
    int sty = par[P_STYLE] % EN_NSTYLES;
    int held = ring_now || cur_riff()->kind == RK_ARP || cur_part()->type == PT_OUTRO;   /* gehaltene Akkorde: eigene Stufe */
    float body = (float)(held ? ST_BODY_HOLD[sty] : ST_BODY[sty]) * 0.1f;   /* (in Zehnteln: 5 = AB) */
    int speaker = par[P_SPEAKER] == 2 || (par[P_SPEAKER] == 0 && !headphones);
    acc_depth = par[P_ACCENT] == 2 ? 0.6f : par[P_ACCENT] == 1 ? 0.3f : 0.0f; acc_grpmode = ST_ACCGRP[sty];   /* (Off, Light, On; bis 0.8 ST_ACC) */
#if defined(EN_HOST) || defined(PLAT_HOST)
    if (en_body_force >= 0.0f) body = en_body_force;
    if (en_hold_force >= 0.0f && held) body = en_hold_force;
    if (en_acc_force >= 0.0f) acc_depth = en_acc_force;
#endif
    if (speaker && body > 1.0f) body = 1.0f;              /* Lautsprecher: höchstens B (Audit 0.8 P1-1: der Körper drückte den Limiter) */
#if defined(EN_HOST) || defined(PLAT_HOST)
    if (en_noglide) body_now = body;                      /* Vergleich: Sprung wie bis 0.8 */
#endif
    if (body_now < 0.0f || body >= 3.0f) body_now = body; /* gleiten: eine ganze Stufe in 0,25 s */
    else { float d = body - body_now, mx = dt * 4.0f; body_now += d > mx ? mx : d < -mx ? -mx : d; }
    if (carve_def_sty != sty) { int16_t rc[P_NPARAMS]; en_style_recipe(sty, rc); carve_def = rc[P_ATMO]; carve_def_sty = sty; }
    {   /* Platz für den Mönchschor: sein wirksamer Pegel (Hüllkurve x FX-Pegel, voll ab dem Standard 70); FX 0 = kein Platz */
        float w = (fx_on & 1u << FX_CHOIR) ? choir.amp * (float)par[P_FXLVL] * (1.0f / 70.0f) : 0.0f;
        carve_chw += ((w > 1.0f ? 1.0f : w) - carve_chw) * 0.05f; }
    int cw = 0;
    if (carve_def < 90) {                                 /* nur oberhalb des Stil-Standards, weich (smoothstep) bis ATMO 100 */
        float x = par[P_ATMO] > carve_def ? (float)(par[P_ATMO] - carve_def) / (float)(100 - carve_def) : 0.0f;
        x = x * x * (3.0f - 2.0f * x);
        x += (1.0f - x) * carve_chw;
        cw = (int)(x * CARVE_Q + 0.5f);
    }
    int bq_ = (int)(body_now * BODY_Q + 0.5f);
    if (tone_char != par[P_CHAR] || tone_gain != par[P_GAIN] || tone_body != bq_ || tone_carve != cw || tone_sty != sty) {
        tone_char = par[P_CHAR]; tone_gain = par[P_GAIN]; tone_body = bq_; tone_carve = cw; tone_sty = sty;
        for (k = 0; k < 3; k++) gtr_tone(&gtr[k], tone_char, tone_gain, k == 2, tone_body, tone_carve);
    }
    rev_fb = 0.78f + 0.17f * (float)par[P_SIZE] * 0.01f;
    float rev_norm = (1.0f - rev_fb) * 6.0f * 0.28f;
    if (fx_on & 1u << FX_FREEZE) { rev_fb = 0.988f; rev_norm *= 2.5f; }
    rev_damp = 0.25f + 0.2f * (float)par[P_KVLT] * 0.01f;
    /* Dive: in einer Sekunde eine Oktave tiefer; zurück in 0,15 s */
    {
        float tgt = (fx_on & 1u << FX_DIVE) ? 2.6f : 1.0f;
        dive_mul += (tgt - dive_mul) * ((fx_on & 1u << FX_DIVE) ? dt * 3.0f : dt * 12.0f);
        if (dive_mul < 1.0f) dive_mul = 1.0f;
    }
    /* der Job: die Gitarren des vorigen Blocks, während hier der Rest dieses Blocks entsteht */
    int job = pend_ok && pend_n == n, on2 = 0;
    if (job) { gjob_n = (int)n; on2 = cpu2_run && cpu2_run(gtr_job, (uint32_t)(cb ^ 1)); }
    for (k = 0; k < EN_NFX; k++) if (fx_on & 1u << k) fx_t[k] += dt;
    if (vox.kind && !(fx_on & 1u << vox.kind)) { vox.kind = 0; vox.tgt = 0.0f; }   /* nie ohne ihren Effekt */
    if (!(fx_on & 1u << FX_CHOIR)) choir.tgt = playing ? choir_auto : 0.0f;   /* ohne Effekt nur der Chor des Stils */
    if (fx_once_on & 1u << FX_SLIDE && fx_t[FX_SLIDE] > 1.6f) fx_set(FX_SLIDE, 0);   /* angetippt: ein Slide, dann aus */
    fx_auto(dt);
    {                                                     /* Vocal-Ebene: in den Hauptteilen an (auf der Eins), sonst nach der Zeile aus */
        int was = vox_layer;
        vox_layer = par[P_VMODE] != 0 && playing;
        if (vox_layer) {
            int v = vox_layer_voice(), want = vox_layer_part();
            if (want && !(fx_on & 1u << v) && step_i == 0 && bar_i % 2 == 0 && vox_layer_slot()) fx_set(v, 1);
            else if (!want && (fx_on & 1u << v) && !vox.speak) fx_set(v, 0);
        } else if (was) fx_set(FX_WHISPER, 0);
    }
    /* Pegel */
    float glvl = (float)par[P_GLVL] * 0.01f * 0.42f, glvl2 = (float)par[P_GLVL2] * 0.01f * 0.42f, llvl = (float)par[P_LLVL] * 0.01f * 0.30f;
    float mp[8] = {0, 0, 0, 0, 0, 0, 0, 0};             /* Mixer: Spitzen je Kanal in diesem Block */
    float bell_lk = llvl * 3.0f * (cur_part()->lsoft ? 0.55f : 1.0f);   /* (die Glocke als Lead; 0.9: leise Wiederkehr in Nightwatch) */
    float blvl = (float)par[P_BLVL] * 0.01f * 0.6f, dlvl = (float)par[P_DLVL] * 0.01f * 2.3f;
    float kv = (float)par[P_KVLT] * 0.01f;
    float drums_g = dlvl * (1.0f - 0.35f * kv);
    float width = 1.0f - 0.3f * kv;
    float revs = (float)par[P_REV] * 0.01f;
    float fxl = (float)par[P_FXLVL] * 0.01f, voxl = (float)par[P_VOX] * 0.01f * 0.7f;   /* (Vocals unabhängig vom FX-Pegel; 0,7 = bisheriger Pegel bei FX 70) */
    float fxrev = (float)par[P_FXREV] * 0.01f;
    /* der Chor nach dem Effekt: nicht lauter als mit ihm (bei leisem FX-Regler sprang er beim Loslassen auf den Pegel des
     * Stilchors, 1.0); trägt der Stil einen eigenen Chor, gleitet er in etwa 1 s dorthin. Ab FX 46 ändert sich nichts. */
    static float ch_rel = 1.1f;
    if (fx_on & 1u << FX_CHOIR) ch_rel = 2.4f * fxl < 1.1f ? 2.4f * fxl : 1.1f;
    else if (ch_rel < 1.1f) {
        if (choir.amp < 1e-4f) ch_rel = 1.1f;
        else if (playing && choir_auto > 0.0f) { ch_rel += dt * 1.1f; if (ch_rel > 1.1f) ch_rel = 1.1f; }
    }
    float ceiling = speaker ? 0.5f : 0.95f;
    float gain = (float)gain_q12 * (1.0f / 4096.0f) * 8300000.0f;
    float ogain = gain * (par[P_OUTLVL] == 2 ? 0.25119f : par[P_OUTLVL] == 1 ? 0.50119f : 1.0f);
    float qstep = kv > 0.05f ? fm_exp2f(-(16.0f - 7.0f * kv)) * 2.0f : 0.0f;
    float sat_dr = 1.0f + 2.0f * (kv - 0.5f), sat_inv = kv > 0.5f ? 1.0f / sat_dr : 1.0f;   /* (einmal je Block; nur über KVLT 50 gebraucht, bei 0 wäre es 1/0) */
    float lvl_acc = en_st.out_level;
    kick_tune = (float)par[P_KTUNE];
    float qinv = qstep > 0.0f ? 1.0f / qstep : 0.0f;
    /* Feedback: ein Oberton schwillt an */
    float fb_tgt = (fx_on & 1u << FX_FEEDBACK) || tr_fb ? 0.45f : 0.0f;   /* (v2: auch der Feedback-Übergang) */
    if (!playing) {                                       /* Ruhe: alles läuft aus, nach etwa 6 s ist es still */
        fb_tgt = 0.0f;
        pad.tgt = 0.0f; wind.tgt = 0.0f; choir.tgt = 0.0f;
        if (vox.kind) { vox.kind = 0; vox.tgt = 0.0f; }
        play_fade *= fm_exp2f(-dt * 0.9f);
        if (play_fade < 0.0005f) play_fade = 0.0f;
    } else if (play_fade < 1.0f) {
        play_fade += dt * 8.0f;
        if (play_fade > 1.0f) play_fade = 1.0f;
    }
    /* Schlaf (Nachtwache): nach P_SLEEP Minuten ausblenden */
    if (par[P_SLEEP] && playing) {
        float lim = (float)par[P_SLEEP] * 30.0f * 60.0f;
        if ((float)sample_n / SR > lim) { sleep_fade *= fm_exp2f(-dt * 0.1f); if (sleep_fade < 0.001f) { playing = 0; en_st.asleep = 1; } }
        else if (sleep_fade < 1.0f) { sleep_fade += dt * 0.5f; if (sleep_fade > 1.0f) sleep_fade = 1.0f; }
    } else if (playing && sleep_fade < 1.0f) {            /* Sleep beim Ausblenden abgeschaltet oder verlängert: in 2 s zurück (1.0) */
        sleep_fade += dt * 0.5f; if (sleep_fade > 1.0f) sleep_fade = 1.0f;
    }
    float *bL = pL[cb], *bR = pR[cb], *bS = pS[cb], *bG = pG[cb];
    for (i = 0; i < n; i++) {
        cur_i = (int)i;
        /* Uhr */
        if (playing) clock_tick(sps);
        if ((i & 7) == 0) guitars_pick();
        /* Feedback und Pick-Slide in den Verstärker */
        fb_amp += (fb_tgt - fb_amp) * 0.00006f;
        float fbs = 0.0f;
        if (fb_amp > 1e-4f) {
            fb_ph += fb_hz * (1.0f / SR) * (1.0f + 0.003f * sin_t(fx_t[FX_FEEDBACK] * 5.5f));
            if (fb_ph >= 1.0f) fb_ph -= 1.0f;
            fbs = sin_t(fb_ph) * fb_amp;
        }
        float sl = 0.0f;
        if (slide_env > 1e-3f) {                          /* Pick-Slide: Rauschen in einem Kamm, der tiefer rutscht */
            slide_d += 0.012f;
            if (slide_d > 500.0f) slide_d = 500.0f;
            int rd = (slide_w - (int)slide_d + 512) & 511;
            float v = anoise() * 0.5f * slide_env + slide_buf[rd] * 0.85f;
            slide_buf[slide_w] = v; slide_w = (slide_w + 1) & 511;
            sl = v * 4.0f;
            slide_env *= 0.99998f;
            if (!(fx_on & 1u << FX_SLIDE)) slide_env *= 0.9995f;
        }
        gfb[cb][0][i] = fbs + sl; gfb[cb][1][i] = fbs * 0.6f + sl;
        /* Gate und Pumpen (Electronic BM) */
        float gg = 1.0f;
        if (!playing) stop_q = 0;
        if (stop_q || stop_duck < 1.0f) {                 /* Stopp: die Gitarren klingen aus (stop_ring, ca. 0,15 s) oder sind sofort weg */
            stop_duck += ((stop_q ? 0.0f : 1.0f) - stop_duck) * (!stop_q ? 0.011f : STAB[st_now()].stop_ring ? 0.00015f : 0.0045f);
            if (!stop_q && stop_duck > 0.9999f) stop_duck = 1.0f;
            gg = stop_duck;
        }
        if (fx_on & 1u << FX_STORM) gg *= 0.55f;
        bG[i] = gg;
        float kk = kick_tick(), sn = snare_tick(), rd = metal_tick(&ride) * 0.16f, ht = metal_tick(&hat) * 0.12f;
        float cr = metal_tick(&crash) * ((fx_on & 1u << FX_CYMWALL) ? 1.1f : 0.22f), tm = tom_tick() * 0.5f;
        float bs = bass_tick() * blvl;
        float pa = pad_tick() * 0.6f * gg, wi = wind_tick() * 0.7f;
        float bl = bell_tick() * 0.7f * (bell_lead ? bell_lk : fxl), vx = vox_tick() * voxl, vxr = vox.r * voxl;
        float chg = (fx_on & 1u << FX_CHOIR) ? 2.4f * fxl : ch_rel, ch = choir_tick() * chg, chr = choir.r * chg;
        float dr = (kk * 0.55f + sn * 0.42f + rd + ht + tm) * drums_g;
#if defined(EN_HOST) || defined(PLAT_HOST)
        if (en_solo_off) { dr *= SOLO_K(1); cr *= SOLO_K(1); sn *= SOLO_K(1); tm *= SOLO_K(1); bs *= SOLO_K(2); pa *= SOLO_K(4); wi *= SOLO_K(4);
                           ch *= SOLO_K(8); chr *= SOLO_K(8); vx *= SOLO_K(16); vxr *= SOLO_K(16); bl *= SOLO_K(32); }
#endif
        if ((i & 7) == 0) {                               /* (Pegelanzeige: jedes 8. Sample genügt) */
            float a;
            a = fm_fabsf(dr + cr * 0.5f * drums_g); if (a > mp[0]) mp[0] = a;
            a = fm_fabsf(bs); if (a > mp[1]) mp[1] = a;
            a = fm_fabsf(vx); if (a > mp[5]) mp[5] = a;
            if (bell_lead) { a = fm_fabsf(bl); if (a > mp[4]) mp[4] = a; }   /* (Nightwatch: die Glocke ist die Lead, 1.0) */
            {                                             /* (bis 20.12.: ATMO mit Wind, FX nur die Glocke) */
                int chfx = (fx_on & 1u << FX_CHOIR) != 0;
                a = fm_fabsf(pa + (chfx ? 0.0f : ch)); if (a > mp[6]) mp[6] = a;
                a = fm_fabsf((bell_lead ? 0.0f : bl) + (chfx ? ch : 0.0f)); if (a > mp[7]) mp[7] = a;
            }
        }
        bL[i] = dr + cr * 0.6f * drums_g + bs + pa * 0.8f + wi * 0.7f + bl * 0.6f + vx + ch;
        bR[i] = dr + cr * 0.4f * drums_g + bs + pa * 0.6f + wi * 0.9f + bl * 0.4f + vxr + chr;
        bS[i] = (sn * 0.42f + cr + tm) * 0.5f * drums_g * revs + pa * 0.5f + wi * 0.2f + (bl + 0.5f * (vx + vxr + ch + chr)) * (0.2f + fxrev);
    }
    gmute[cb] = (uint8_t)((fx_on & 1u << FX_MUTE) != 0);
    cur_i = 0;
    /* die Gitarren des vorigen Blocks: fertig? (sonst hier rechnen) */
    if (job && (!on2 || cpu2_wait() != 0)) gtr_job((uint32_t)(cb ^ 1));   /* (kein zweiter Kern, oder er hat den Job fallen lassen) */
    pend_ok = 1; pend_n = n;
    if (!job) { for (i = 0; i < 2u * n; i++) out[i] = 0; en_st.gtr_glow = gtr[0].env; return; }
    /* der zweite Durchgang: der vorige Block mit seinen Gitarren, Hall, KVLT, Effekte, Limiter */
    {
    const int pb = cb ^ 1;
    const float *qL = pL[pb], *qR = pR[pb], *qS = pS[pb], *qG = pG[pb];
    float frz = revs + ((fx_on & 1u << FX_FREEZE) ? 0.6f : 0.0f);
    for (i = 0; i < n; i++) {
        float gg = qG[i], gL = gbuf[0][i] * gg * SOLO_K(64), gR = gbuf[1][i] * gg * SOLO_K(64), gD = gbuf[2][i] * SOLO_K(128);
        float L = qL[i] + gL * glvl + gD * llvl * 0.8f;
        float R = qR[i] + gR * glvl2 + gD * llvl * 1.0f;
        float send = qS[i] + (gL * glvl + gR * glvl2) * 0.5f * frz + gD * llvl * 0.9f * (0.3f + revs);
        if ((i & 7) == 0) {
            float a;
            a = fm_fabsf(gL * glvl); if (a > mp[2]) mp[2] = a;
            a = fm_fabsf(gR * glvl2); if (a > mp[3]) mp[3] = a;
            a = fm_fabsf(gD * llvl); if (a > mp[4]) mp[4] = a;
        }
        float rl, rr;
        float rin = send * rev_norm;
        if (rev_sleep && fm_fabsf(rin) > 1e-6f) rev_sleep = 0;
        if (!rev_sleep) {
            rev_tick(rin + 1e-18f, &rl, &rr);             /* (der winzige Gleichanteil hält die Puffer aus dem Denormal-Bereich) */
            float a = fm_fabsf(rin) + fm_fabsf(rl) + fm_fabsf(rr);
            if (a > rev_peak) rev_peak = a;
        } else rl = rr = 0.0f;
        L += rl; R += rr;
        L *= 0.42f; R *= 0.42f;                           /* Luft für KVLT und die Effekte; nach dem Ring wieder aufgeholt */
        /* KVLT */
        float M = 0.5f * (L + R), S = 0.5f * (L - R) * width;
        L = M + S; R = M - S;
        if (kv > 0.5f) { L = ftanh(bq(&kv_lp[0], L) * sat_dr) * sat_inv; R = ftanh(bq(&kv_lp[1], R) * sat_dr) * sat_inv; }
        if (kv > 0.0f) { L += hnoise() * 0.004f * kv; R += hnoise() * 0.004f * kv; }
        if (fx_on & 1u << FX_CELLAR) {                    /* Keller: altes Demo, Radio */
            L = ftanh(bq(&cel_lp[0], bq(&cel_hp[0], L)) * 2.5f) * 0.6f;
            R = ftanh(bq(&cel_lp[1], bq(&cel_hp[1], R)) * 2.5f) * 0.6f;
        }
        if (qstep > 0.0f) { L = (float)(int)(L * qinv) * qstep; R = (float)(int)(R * qinv) * qstep; }
        /* Ringpuffer (mono): schreiben, dann Reverse lesen */
        {
            float m = 0.5f * (L + R);
            m = m < -1.9f ? -1.9f : m > 1.9f ? 1.9f : m;
            ring[ring_w] = (int16_t)(m * 16000.0f);
            ring_w = (ring_w + 1) % RBN;
        }
        if (fx_on & 1u << FX_REVERSE) {
            if (rev_wait > 0) rev_wait--;
            else {
                if (rev_start < 0) rev_start = ring_w;
                if (rev_pos < rev_len) {
                    int idx = ((rev_start - 1 - rev_pos) % RBN + RBN) % RBN;
                    float g = (float)rev_pos / (float)rev_len; g *= g;
                    float r = (float)ring[idx] * (1.0f / 16000.0f) * g * 1.5f;
                    L = L * (1.0f - 0.7f * g) + r; R = R * (1.0f - 0.7f * g) + r;
                    if (++rev_pos >= rev_len) { fx_on &= ~(1u << FX_REVERSE); crash.env = 1.0f; kick_trig(1.0f); }
                }
            }
        }
        L *= 1.7f; R *= 1.7f;
        /* Lautsprecher-Modus: Tiefen raus, ihre Obertöne rein (man hört den Bass trotzdem) */
        if (speaker) {
            float lo2 = bq(&spk_lo[0], 0.5f * (L + R));
            float h = ftanh(lo2 * 3.0f) * 0.35f;
            L = bq(&spk_hp2[0], bq(&spk_hp[0], L) + h);
            R = bq(&spk_hp2[1], bq(&spk_hp[1], R) + h);
        }
        /* Limiter */
        float pk = fm_fabsf(L) > fm_fabsf(R) ? fm_fabsf(L) : fm_fabsf(R);
        float want = pk * lim_g > ceiling ? ceiling / pk : 1.0f;
        if (want < lim_g) lim_g = want; else lim_g += (1.0f - lim_g) * 0.00008f;
        float f = lim_g * sleep_fade * play_fade;
        L = ftanh(L * f); R = ftanh(R * f);
        out[2 * i] = (int32_t)(L * ogain);                /* (Out level: nach dem Limiter, 0 / -6 / -12 dB) */
        out[2 * i + 1] = (int32_t)(R * ogain);
        lvl_acc += (pk - lvl_acc) * 0.001f;
    }
    }
    en_st.out_level = lvl_acc;
    /* der Hall schläft, wenn nichts hinein- und nichts herausgeht (die Gitarren legen sich im Job schlafen) */
    if (!rev_sleep && rev_peak < 1e-6f) { rev_sleep = 1; rev_init(); }
    rev_peak = 0.0f;
    flush_states();
    /* Zustand für den Bildschirm */
    {
        const part_t *p = cur_part();
        en_st.part_i = (uint8_t)part_i; en_st.bar_in_part = (uint16_t)bar_i;
        float fr = step_phase;
        if (fr < 0.0f) fr = 0.0f;
        if (fr > 1.0f) fr = 1.0f;
        en_st.beat_frac = ((float)step_i + fr) / (float)(blen_now > 0 ? blen_now : 16);
        en_st.playing = (uint8_t)playing; en_st.stopping = (uint8_t)stop_pending; en_st.bann = (uint8_t)bann;
        en_st.fx_on = fx_on; en_st.bpm = tempo_now();
        en_st.part_next = (uint8_t)(part_req >= 0 ? part_req : 0xFF);
        en_st.kick_glow = kick.amp; en_st.snare_glow = snare.na; en_st.crash_glow = crash.env;
        en_st.gtr_glow = gtr[0].env; en_st.lim_gr = lim_g;
        en_st.vox_on = (uint8_t)(vox.amp > 0.003f); en_st.choir_on = (uint8_t)(choir.amp > 0.003f);
        {                                                 /* Mixer: Pegel je Kanal, schnell rauf, langsam runter */
            static float ml[8];
            int k;
            for (k = 0; k < 8; k++) {
                float v = fm_sqrtf(mp[k] * (1.0f / 1.2f));
                ml[k] = v > ml[k] ? v : ml[k] * 0.93f;
                en_st.mix_lvl[k] = (uint8_t)(ml[k] > 1.0f ? 255 : (int)(ml[k] * 255.0f));
            }
        }
        (void)p;
    }
}
