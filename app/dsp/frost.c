/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Jaroslaw Kollar (FROST-1) */
/* FROST-1: die Engine (frost.h). Eine Übersetzungseinheit, -O2. */
#include "frost.h"
#include "fastmath.h"
#include <stddef.h>

#if defined EN_HOST || defined PLAT_HOST
#define EN_POOL
#define EN_C1
#else
#define EN_POOL __attribute__((section(".pool")))
#define EN_C1 __attribute__((section(".c1_text")))   /* im RAM: der Job des zweiten Kerns, ohne Cache-Fehlgriffe */
#endif
#define BARRIER() __asm__ volatile("" ::: "memory")
#define SR EN_SR
#define PI 3.14159265f
#define TWO_PI 6.2831853f

/* ================================================================== Tabellen */
const char *const EN_STYLE_NAME[EN_NSTYLES] = {"Raw", "Atmospheric", "Depressive", "Symphonic",
                                               "Blackgaze", "Dissonant", "War", "Nachtwache"};
const char *const EN_STYLE_SHORT[EN_NSTYLES] = {"RAW", "ATMO", "DSBM", "SYMPH", "GAZE", "DISSO", "WAR", "NACHT"};
const char *const EN_SCALE_NAME[EN_NSCALES] = {"Phrygisch", "Aeolisch", "Harm. Moll", "Phryg.-Dom.",
                                               "Lokrisch", "Dorisch", "Dissonant", "Dur", "Lydisch", "Custom"};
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
const char *const EN_PART_NAME[PT_N] = {"Intro", "Riff A", "Riff B", "Riff C", "Bridge", "Hoehepunkt", "Outro"};
const char *const EN_PART_SHORT[PT_N] = {"IN", "A", "B", "C", "BR", "HP", "OUT"};
const char *const EN_FEEL_NAME[FE_N] = {"STILLE", "BLAST", "SKANK", "D-BEAT", "DOUBLE", "HALFTIME", "MID"};

enum {
    FX_BLAST, FX_HALF, FX_RAGE, FX_STOP, FX_FEEDBACK, FX_SLIDE, FX_DIVE, FX_DISSO, FX_HARM, FX_MUTE,
    FX_FILL, FX_CYMWALL, FX_TOMS, FX_BELL,
    FX_TAPESTOP, FX_REVERSE, FX_FREEZE, FX_CELLAR, FX_DECAY, FX_STUTTER, FX_PUMP, FX_GATE,
    FX_SCREAM, FX_GROWL, FX_WHISPER, FX_CHOIR, FX_STORM
};
const char *const EN_FX_NAME[EN_NFX] = {
    "Blast jetzt", "Halftime", "Raserei", "Stopp", "Feedback", "Pick-Slide", "Dive", "Dissonanz", "Harmonie",
    "Palm Mute", "Fill", "Becken-Wand", "Tom-Ritual", "Glocke",
    "Tape-Stop", "Reverse", "Ewiger Hall", "Keller", "Zerfall", "Stutter", "Pumpen", "Gate",
    "Schrei", "Growl", "Fluestern", "Moenchschor", "Sturm"};
const char *const EN_FX_SHORT[EN_NFX] = {
    "BLST", "HALF", "RAGE", "STOP", "FDBK", "SLID", "DIVE", "DISS", "HARM", "MUTE",
    "FILL", "CYMB", "TOMS", "BELL",
    "TAPE", "REV", "FREZ", "KELL", "ZERF", "STUT", "PUMP", "GATE",
    "SCHR", "GROW", "FLUE", "CHOR", "STRM"};

static const en_param_t PARAMS[P_NPARAMS] = {
    {"Stil", 0, EN_NSTYLES - 1, 0},
    {"Tempo", 50, 260, 190}, {"Raserei", 0, 100, 50}, {"KVLT", 0, 100, 80}, {"Chaos", 0, 100, 35},
    {"Skala", 0, EN_NSCALES - 1, 0}, {"Tonart", 0, 11, 4}, {"Stimmung", 0, 3, 0}, {"Moll-Zwang", 0, 1, 1},
    {"Gain", 0, 100, 70}, {"Charakter", 0, 100, 25}, {"Tremolo", 0, 3, 1}, {"Doppelung", 0, 100, 70},
    {"Gitarren", 0, 100, 75}, {"Lead", 0, 100, 40}, {"Lead-Pegel", 0, 100, 60}, {"Lead-Okt.", -1, 1, 0},
    {"Bass", 0, 100, 60}, {"Ausklang", 20, 400, 70}, {"Filter", 0, 100, 25}, {"Biss", 0, 100, 60},
    {"Drums", 0, 100, 70}, {"Kick Ton", 35, 80, 54}, {"Kick Lang", 20, 300, 65}, {"Kick Klick", 0, 100, 65},
    {"Snare", 0, 100, 50}, {"Becken", 0, 100, 50}, {"Fills", 0, 100, 50}, {"Human", 0, 100, 40},
    {"Hall", 0, 100, 35}, {"Raum", 0, 100, 60}, {"Atmo", 0, 100, 40}, {"Wind", 0, 100, 30},
    {"Tasten", 0, KEYS_N - 1, 0}, {"Voicing", 0, VO_N - 1, 0}, {"Raster", 0, 3, 1}, {"Eigene", 0, 100, 50},
    {"Rec-Takte", 0, 1, 1},
    {"FX-Pegel", 0, 100, 70}, {"Auto-FX", 0, 100, 20}, {"Stimmen", 0, 100, 70}, {"FX-Hall", 0, 100, 50},
    {"Reise", 0, 3, 2}, {"Lautspr.", 0, 2, 0}, {"Schlaf", 0, 3, 0}, {"Wechsel", 0, 2, 0}, {"Maske", 1, 4095, 0x5AB},
    {"Folge", 0, 8, 0},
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
    static const char *const KEYSN[KEYS_N] = {"Halten", "Lead", "Arrangeur", "Skala"};
    static const char *const VON[VO_N] = {"Power", "Moll", "Offen", "Exakt"};
    static const char *const RATEN[4] = {"8tel", "16tel", "Sextol", "32tel"};
    static const char *const TUNEN[4] = {"E", "D", "C", "B"};
    static const char *const JOURN[4] = {"Aus", "Bleiben", "Manchmal", "Oft"};
    static const char *const SPKN[3] = {"Auto", "Aus", "An"};
    static const char *const SLEEPN[4] = {"Aus", "30 min", "60 min", "90 min"};
    switch (i) {
    case P_STYLE: s_cpy(b, EN_STYLE_NAME[v % EN_NSTYLES], 12); break;
    case P_TEMPO: s_int(b, v, " BPM"); break;
    case P_SCALE: s_cpy(b, EN_SCALE_NAME[v % EN_NSCALES], 12); break;
    case P_ROOT: s_cpy(b, NOTE_NAME[v % 12], 12); break;
    case P_TUNING: s_cpy(b, TUNEN[v & 3], 12); break;
    case P_MINOR: s_cpy(b, v ? "An" : "Aus", 12); break;
    case P_TREM: case P_KRATE: s_cpy(b, RATEN[v & 3], 12); break;
    case P_LOCT: s_int(b, v, v ? "" : ""); if (v > 0) { b[0] = '+'; b[1] = '1'; b[2] = 0; } break;
    case P_BDEC: case P_KDEC: s_int(b, v, " ms"); break;
    case P_KTUNE: s_int(b, v, " Hz"); break;
    case P_KEYS: s_cpy(b, KEYSN[v % KEYS_N], 12); break;
    case P_VOICING: s_cpy(b, VON[v % VO_N], 12); break;
    case P_RECLEN: s_cpy(b, v ? "4 Takte" : "2 Takte", 12); break;
    case P_JOURNEY: s_cpy(b, JOURN[v & 3], 12); break;
    case P_PROG: if (v <= 0) s_cpy(b, "Auto", 12); else { b[0] = 'F'; b[1] = 'o'; b[2] = 'l'; b[3] = 'g'; b[4] = 'e'; b[5] = ' '; b[6] = (char)('0' + v % 10); b[7] = 0; } break;
    case P_SPEAKER: s_cpy(b, SPKN[v % 3], 12); break;
    case P_SLEEP: s_cpy(b, SLEEPN[v & 3], 12); break;
    case P_SWITCH: s_cpy(b, v == 2 ? "Teilende" : v == 1 ? "4 Takte" : "Taktende", 12); break;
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
        p[P_KDEC] = 120; break;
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
        p[P_BLVL] = 90; p[P_BCUT] = 60; break;
    case ST_NIGHT:
        p[P_TEMPO] = 66; p[P_KVLT] = 30; p[P_SCALE] = 5; p[P_MINOR] = 0; p[P_ROOT] = 9; p[P_RAGE] = 0; p[P_LEAD] = 50; p[P_REV] = 85;
        p[P_SIZE] = 95; p[P_ATMO] = 100; p[P_WIND] = 60; p[P_GLVL] = 70; p[P_GAIN] = 35; p[P_DLVL] = 0; p[P_TREM] = 0; break;
    }
    p[P_CMASK] = (int16_t)SCALE_MASK[p[P_SCALE] % SC_CUSTOM];   /* Custom beginnt als die Skala des Stils */
}

/* ================================================================== Zustand, Befehle */
volatile en_state_t en_st;
en_riff_t en_own[EN_NOWN];
volatile uint8_t en_own_new;

enum { C_PLAY = 1, C_NEW, C_NEXT, C_PREQ, C_BANN, C_KEY, C_KEYSOFF, C_FX, C_FXOFF, C_REC, C_OUT, C_PANIC, C_SWITCH, C_SWCANCEL,
       C_STAGE };
#define NCMD 128u
static volatile uint32_t cmd_ring[NCMD];
static volatile uint32_t cmd_w, cmd_r;
static volatile uint32_t new_seed;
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
void en_new_song(uint32_t seed) { new_seed = seed; post(C_NEW, 0, 0); }
void en_next_part(void) { post(C_NEXT, 0, 0); }
void en_part_req(int part) { post(C_PREQ, (uint32_t)part, 0); }
void en_bann(int on) { post(C_BANN, (uint32_t)on, 0); }
void en_key(int note, int on) { post(C_KEY, (uint32_t)note, (uint32_t)on); }
void en_keys_off(void) { post(C_KEYSOFF, 0, 0); }
void en_fx(int i, int on) { post(C_FX, (uint32_t)i, (uint32_t)on); }
void en_fx_off(void) { post(C_FXOFF, 0, 0); }
void en_rec(int on) { post(C_REC, (uint32_t)on, 0); }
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
static uint32_t rng = 0x9E3779B9u;   /* für den Klang (Rauschen, Streuung) */
static uint32_t srng = 1u;           /* für die Komposition (aus dem Seed: ein Song ist wiederholbar) */
static inline uint32_t xr(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x; }
static inline float frand(void) { return (float)(xr(&rng) >> 8) * (1.0f / 16777216.0f); }
static inline float fnoise(void) { return frand() * 2.0f - 1.0f; }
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
} gtr_t;
static gtr_t gtr[3];                    /* 0 links, 1 rechts, 2 Lead */
static int tone_char = -1, tone_gain = -1;

static void gtr_tone(gtr_t *g, int ch, int gain, int lead)
{
    float c = (float)ch * 0.01f, gn = (float)gain * 0.01f;
    bq_set(&g->tight, HP, 700.0f - 480.0f * c, 0.6f, 0);
    bq_set(&g->mid_in, PK, 1000.0f, 0.7f, 6.0f - 2.0f * c);
    bq_set(&g->is1lp, LP, 6500.0f, 0.7f, 0);
    bq_set(&g->is1hp, HP, 140.0f, 0.7f, 0);
    bq_set(&g->is2lp, LP, 7500.0f, 0.7f, 0);
    bq_set(&g->c_hp, HP, 150.0f - 80.0f * c, 1.0f, 0);
    bq_set(&g->c_lo, PK, 115.0f, 1.2f, -2.0f + 7.0f * c);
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
    x *= g->art * g->makeup;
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

static void kick_trig(float v)
{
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
    if (kick.click > 1e-4f) { y += bq(&kick.chp, fnoise() * kick.click) * 0.9f; kick.click *= 0.985f; }
    return bq(&kick.hpo, ftanh(y * 1.6f));
}
static void snare_trig(float v)
{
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
    float n = bq(&snare.hp, bq(&snare.bp, fnoise())) * snare.na;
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
    s = s * (1.0f / 6.0f) * (1.0f - m->noise) + fnoise() * m->noise;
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
    float y = sin_t(tom.ph) * tom.amp + fnoise() * tom.amp * 0.08f * tom.fenv;
    tom.amp *= tom.dec;
    return ftanh(y * 1.4f);
}

/* ================================================================== Bass */
typedef struct { float ph, f, amp, fenv, adec, fdec, click; int cnt; bq_t lp, lp2, hp; } bass_t;
static bass_t bass;
static void bass_trig(float midi, int ring)
{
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
    float s = 2.0f * bass.ph - 1.0f + fnoise() * 0.6f * bass.click;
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
    return bq(&wind.bp, fnoise()) * wind.lvl;
}

/* ================================================================== Stimmen (Formantsynthese) */
static const float VOWEL[5][3] = {{800, 1150, 2900}, {400, 1700, 2600}, {300, 2200, 3000}, {450, 800, 2830}, {325, 700, 2530}};
enum { V_A, V_E, V_I, V_O, V_U };
typedef struct {
    int kind;                            /* 0 aus, FX_SCREAM, FX_GROWL, FX_WHISPER */
    float ph, f0, amp, tgt, jit, sub;
    float fv[3], ft[3];
    bq_t f[3], hp, lp;
    int cnt, syl;
} vox_t;
static vox_t vox;
static void vox_vowel(int v, int snap)
{
    int k;
    for (k = 0; k < 3; k++) { vox.ft[k] = VOWEL[v][k]; if (snap) vox.fv[k] = vox.ft[k]; }
}
static void vox_start(int kind, float midi)
{
    vox.kind = kind; vox.f0 = mtof(midi); vox.tgt = 1.0f; vox.cnt = 0; vox.syl = 0;
    vox_vowel(kind == FX_GROWL ? V_O : V_A, vox.amp < 0.01f);
    bq_set(&vox.hp, HP, kind == FX_GROWL ? 80.0f : kind == FX_WHISPER ? 900.0f : 260.0f, 0.7f, 0);
    bq_set(&vox.lp, LP, kind == FX_GROWL ? 3500.0f : 6500.0f, 0.7f, 0);
}
static inline float vox_tick(void)
{
    if (!vox.kind && vox.amp < 1e-4f) return 0.0f;
    vox.amp += (vox.tgt - vox.amp) * (vox.tgt > vox.amp ? 0.0015f : 0.0004f);
    if ((vox.cnt++ & 31) == 0) {                       /* Formanten gleiten, Filter neu */
        int k;
        static const float Q[3] = {6.0f, 8.0f, 9.0f};
        for (k = 0; k < 3; k++) {
            vox.fv[k] += (vox.ft[k] - vox.fv[k]) * 0.08f;
            bq_set(&vox.f[k], BP, vox.fv[k] * (vox.kind == FX_GROWL ? 0.8f : 1.05f), Q[k], 0);
        }
        vox.jit += (fnoise() - vox.jit) * 0.3f;
    }
    float src, f = vox.f0 * (1.0f + 0.025f * vox.jit);
    vox.ph += f * (1.0f / SR);
    if (vox.ph >= 2.0f) vox.ph -= 2.0f;
    float saw = 2.0f * (vox.ph - (float)(int)vox.ph) - 1.0f;
    float fry = vox.ph < 1.0f ? 1.0f : 0.35f;           /* Subharmonische: jede zweite Periode leiser (Vocal Fry) */
    if (vox.kind == FX_WHISPER) src = fnoise();
    else if (vox.kind == FX_GROWL) src = (saw * (0.4f + 0.6f * fry) + fnoise() * 0.5f) * (0.6f + 0.4f * fry);
    else src = saw * (0.55f + 0.45f * fry) + fnoise() * 0.55f;
    float y = bq(&vox.f[0], src) + 0.8f * bq(&vox.f[1], src) + 0.5f * bq(&vox.f[2], src);
    y = ftanh(y * (vox.kind == FX_WHISPER ? 4.0f : 5.0f));
    if (vox.kind == FX_WHISPER) {                     /* Silben: Rauschen im Achtelrhythmus, Vokal je Silbe neu */
        float ph8 = ((float)(step_abs & 1) + step_phase) * 0.5f;
        y *= ph8 < 0.6f ? 1.0f : 0.15f;
        if (ph8 < 0.01f && (vox.cnt & 1)) vox_vowel((int)(frand() * 4.99f), 0);
    }
    y = bq(&vox.lp, bq(&vox.hp, y));
    if (vox.kind == FX_WHISPER) y *= 2.5f;
    return y * vox.amp;
}
/* Mönchschor: vier Sägezähne auf dem Akkord durch die Formanten von "o" */
typedef struct { float ph[4], f[4], amp, tgt, vib; bq_t f1, f2, f3, lp; int on; } choir_t;
static choir_t choir;
static inline float choir_tick(void)
{
    choir.amp += (choir.tgt - choir.amp) * 0.00008f;
    if (choir.amp < 1e-4f) return 0.0f;
    choir.vib += 5.1f / SR; if (choir.vib >= 1.0f) choir.vib -= 1.0f;
    float s = 0.0f, v = 1.0f + 0.004f * sin_t(choir.vib);
    int i;
    for (i = 0; i < 4; i++) {
        choir.ph[i] += choir.f[i] * v * (1.0f + 0.002f * (float)i) * (1.0f / SR);
        if (choir.ph[i] >= 1.0f) choir.ph[i] -= 1.0f;
        s += 2.0f * choir.ph[i] - 1.0f;
    }
    s *= 0.25f;
    float y = bq(&choir.f1, s) + 0.7f * bq(&choir.f2, s) + 0.25f * bq(&choir.f3, s) + 0.15f * bq(&choir.lp, s);
    return y * choir.amp;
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

/* ================================================================== Ringpuffer (Tape-Stop, Stutter, Reverse) */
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
typedef struct {
    uint8_t bars;                        /* 2 oder 4 */
    uint8_t kind;                        /* RK_... */
    uint8_t blen, meter;                 /* Schritte je Takt, Taktart */
    int8_t n[EN_RIFF_STEPS][3];          /* Saiten relativ zum tiefen Grundton; -1 aus, -2 klingen lassen (Arpeggio) */
    int8_t lead[EN_RIFF_STEPS];          /* Lead relativ, -1 aus */
    int8_t root[EN_RIFF_STEPS];          /* Grundton relativ (Bass, Fläche) */
    uint8_t ring[EN_RIFF_STEPS];         /* 1: hier anschlagen und klingen lassen */
} riff_t;
enum { R_A, R_B, R_C, R_D, R_N };
static riff_t riffs[R_N];
typedef struct { uint8_t type, bars, feel, riff, lead, tmul; } part_t;   /* tmul: Tempo des Teils in Prozent */
#define MAXPARTS 16
static part_t parts[MAXPARTS];
static int nparts;
static int part_start;                   /* der erste 16tel des Teils (die Riffs zählen ab hier) */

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
static int in_scale(int r) { r %= 12; if (r < 0) r += 12; return (cur_mask >> r) & 1u; }
static int third_of(int r)               /* 3 Moll, 4 Dur, 0 keine Terz in der Skala: Powerchord */
{
    if (par[P_MINOR]) return 3;
    return in_scale(r + 3) ? 3 : in_scale(r + 4) ? 4 : 0;
}
static int fifth_of(int r)
{
    if (par[P_MINOR]) return 7;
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
static const int8_t *prog_pick(void)     /* Auto: je Riff eine gewürfelte Folge; sonst die gewählte (der Würfel rollt trotzdem: */
{                                        /*  der Rest des Songs bleibt derselbe) */
    int st = st_now(), k = cpick(NPROG[st]), f = par[P_PROG];
    if (f >= 1 && f <= NPROG[st]) k = f - 1;
    return PROGS[st][k];
}
int en_prog_count(int style) { return NPROG[((style % EN_NSTYLES) + EN_NSTYLES) % EN_NSTYLES]; }
void en_prog_text(int style, int v, uint16_t mask, int minor, char *buf, int n)
{
    static const char *const UP[12] = {"I", "bII", "II", "bIII", "III", "IV", "bV", "V", "bVI", "VI", "bVII", "VII"};
    static const char *const LO[12] = {"i", "bii", "ii", "biii", "iii", "iv", "bv", "v", "bvi", "vi", "bvii", "vii"};
    int st = ((style % EN_NSTYLES) + EN_NSTYLES) % EN_NSTYLES, b, k = 0;
    if (n < 1) return;
    buf[0] = 0;
    if (v < 1 || v > NPROG[st]) { s_cpy(buf, "Auto", n); return; }
    for (b = 0; b < 4; b++) {
        int r = PROGS[st][v - 1][b], th, fi, i;
        if (minor) { th = 3; fi = 7; }
        else {
            th = (mask >> ((r + 3) % 12) & 1u) ? 3 : (mask >> ((r + 4) % 12) & 1u) ? 4 : 0;
            fi = (mask >> ((r + 7) % 12) & 1u) ? 7 : (mask >> ((r + 6) % 12) & 1u) ? 6 : 7;
        }
        const char *name = th == 4 ? UP[r] : th == 3 ? LO[r] : UP[r];
        char t[8];
        i = 0; while (name[i] && i < 5) { t[i] = name[i]; i++; }
        if (th == 0) t[i++] = '5'; else if (fi == 6 && th == 3) { t[i++] = 'o'; }
        t[i] = 0;
        if (b && k < n - 1) buf[k++] = ' ';
        for (i = 0; t[i] && k < n - 1; i++) buf[k++] = t[i];
        buf[k] = 0;
    }
}
static int meter_pick(void) { return wpick(METER_W[st_now()], 4); }
static int beat_len(int meter) { return meter == M_68 ? 6 : 4; }

/* die Oberstimme: Akkordton (Grundton, Terz, Quinte), je nach Stil eine Farbe (None, große Septime, Reibung) */
static int pick_top(int r, int prev, int avoid)
{
    float chaos = (float)par[P_CHAOS] * 0.01f;
    int st = st_now();
    int pcs[4] = {r, r + third_of(r), r + fifth_of(r), r + (crand() < 0.5f ? 1 : 6)};
    int npc = crand() < 0.1f + 0.3f * chaos ? 4 : 3;
    if (st == ST_GAZE) { pcs[3] = r + (crand() < 0.5f ? 2 : 11); if (!in_scale(pcs[3])) pcs[3] = r + 2; npc = 4; }   /* add9, maj7 */
    if (st == ST_DSBM || st == ST_ATMO) { if (crand() < 0.4f) { pcs[3] = r + 2; npc = 4; } }                         /* add9 */
    if (st == ST_SYMPH) npc = 3;                                    /* rein: die Harmonik trägt */
    if (st == ST_RAW && crand() < 0.35f) { pcs[3] = r + 1; npc = 4; }  /* Raw: die kleine Sekunde reibt oben */
    int best = prev, p, k;
    float bs = 1e9f;
    for (p = 12; p <= 24; p++) {
        int ok = 0;
        for (k = 0; k < npc; k++) if (((p - pcs[k]) % 12 + 12) % 12 == 0) ok = 1;
        if (!ok || (avoid && p == prev)) continue;
        float sc = fm_fabsf((float)(p - prev)) + crand() * (3.0f + 4.0f * chaos);
        if (sc < bs) { bs = sc; best = p; }
    }
    return best;
}
static int scale_list(int lo, int hi, int *out)
{
    int n = 0, p;
    for (p = lo; p <= hi; p++) if (in_scale(p) && n < 32) out[n++] = p;
    return n;
}
static void riff_clear(riff_t *R, int bars, int meter)
{
    int s, k;
    R->bars = (uint8_t)bars; R->meter = (uint8_t)meter; R->blen = METER_BLEN[meter & 3];
    for (s = 0; s < EN_RIFF_STEPS; s++) {
        for (k = 0; k < 3; k++) R->n[s][k] = -1;
        R->lead[s] = -1; R->root[s] = 0; R->ring[s] = 0;
    }
}
/* wo die Oberstimme wechselt: je Taktart drei Muster (Schritte im Takt) */
static const uint8_t SEGS[4][3][4] = {
    {{0, 8, 99, 99}, {0, 6, 12, 99}, {0, 4, 8, 12}},       /* 4/4: Halbe, 3+3+2, Viertel */
    {{0, 4, 8, 99}, {0, 8, 99, 99}, {0, 6, 99, 99}},       /* 3/4 */
    {{0, 6, 99, 99}, {0, 6, 9, 99}, {0, 3, 6, 9}},         /* 6/8 */
    {{0, 4, 8, 99}, {0, 6, 10, 99}, {0, 8, 99, 99}}};      /* 7/8: 2+2+3, 3+2+2 */

/* Akkord-Tremolo: drei Saiten (Grundton, Quinte, Oberstimme), die Oberstimme wandert */
static void gen_chord_riff(riff_t *R, int meter)
{
    const int8_t *pr = prog_pick();
    int sg = cpick(3), b, s, prev = 15, k, blen = METER_BLEN[meter], bl = beat_len(meter);
    int top[4][4], war = st_now() == ST_WAR;
    riff_clear(R, 4, meter);
    R->kind = RK_CHORD;
    for (b = 0; b < 4; b++)
        for (k = 0; k < 4; k++) { top[b][k] = pick_top(pr[b], prev, k > 0 && crand() < 0.8f); prev = top[b][k]; }
    for (b = 0; b < 4; b++) {
        int r = pr[b];
        for (s = 0; s < blen; s++) {
            int seg = 0, st = b * blen + s, rr = r;
            while (seg < 3 && s >= SEGS[meter][sg][seg + 1]) seg++;
            if (war && s >= blen / 2) rr = pr[(b + 1) & 3];          /* War: zwei Akkorde je Takt */
            R->n[st][0] = (int8_t)rr; R->n[st][1] = (int8_t)(rr + fifth_of(rr)); R->n[st][2] = (int8_t)top[b][seg];
            R->root[st] = (int8_t)rr;
            int t = top[b][seg] + 12;
            if ((s / bl) & 1) { int u = t + 1; while (!in_scale(u) && u < t + 3) u++; t = u; }
            R->lead[st] = (int8_t)t;
        }
    }
}
/* Pedalton: der tiefe Grundton schlägt mit, darüber eine Melodie in Achteln, als Sequenz abwärts */
static void gen_pedal_riff(riff_t *R, int meter)
{
    int sn[32], n = scale_list(12, 29, sn), cell[8], i, idx, blen = METER_BLEN[meter];
    if (n < 6) n = scale_list(12, 41, sn);                         /* wenige Töne (Custom): weiter hinauf */
    int E = 2 * blen / 2, cl = meter == M_78 ? 7 : meter == M_44 ? 4 : 3, e, s;
    riff_clear(R, 2, meter);
    R->kind = RK_PEDAL;
    if (n < 6) n = 6;
    idx = n - 3 - cpick(3);
    cell[0] = idx;
    for (i = 1; i < cl; i++) {
        float r = crand();
        idx += r < 0.6f ? -1 : r < 0.8f ? 1 : -2;
        if (idx < 2) idx = 2;
        if (idx > n - 1) idx = n - 1;
        cell[i] = idx;
    }
    for (e = 0; e < E; e++) {
        int c = e / cl, a = cell[e % cl] - c;
        if (e == E - 1) a = 0;                                      /* am Ende auf den Grundton */
        if (a < 0) a = 0;
        if (a > n - 1) a = n - 1;
        for (s = 0; s < 2; s++) {
            int st = e * 2 + s;
            R->n[st][0] = 0; R->n[st][1] = (int8_t)sn[a]; R->n[st][2] = -1;
            R->root[st] = 0; R->lead[st] = (int8_t)(sn[a] + 12);
        }
    }
}
/* Melodie über zwei Akkorden: Grundton und Quinte bleiben, oben läuft eine Tremolo-Melodie in Achteln */
static void gen_melody_riff(riff_t *R, int meter)
{
    const int8_t *pr = prog_pick();
    int sn[32], n, s, idx, blen = METER_BLEN[meter];
    riff_clear(R, 4, meter);
    R->kind = RK_MELODY;
    n = scale_list(14, 31, sn);
    if (n < 5) n = scale_list(14, 43, sn);
    idx = n / 2;
    for (s = 0; s < 4 * blen; s++) {
        int ch = pr[(s / (2 * blen)) * 2];
        if ((s & 1) == 0 && s) {
            float r = crand();
            idx += r < 0.4f ? -1 : r < 0.75f ? 1 : r < 0.88f ? -2 : 2;
            if (idx < 0) idx = 1;
            if (idx > n - 1) idx = n - 2;
        }
        R->n[s][0] = (int8_t)ch; R->n[s][1] = (int8_t)(ch + fifth_of(ch)); R->n[s][2] = (int8_t)sn[idx];
        R->root[s] = (int8_t)ch;
    }
}
/* offene Akkorde: anschlagen und klingen lassen (Bridge, Outro); je Stil die passende Farbe */
static void gen_open_riff(riff_t *R, int meter)
{
    const int8_t *pr = prog_pick();
    int s, st = st_now(), blen = METER_BLEN[meter];
    riff_clear(R, 4, meter);
    R->kind = RK_OPEN;
    for (s = 0; s < 4 * blen; s++) {
        int r = pr[s / blen], th = third_of(r), bs = s % blen;
        int top = 12 + r + th;
        if (st == ST_GAZE || st == ST_DSBM) top = 12 + r + 2;                    /* sus2/add9 */
        if (st == ST_ORTHO) top = 12 + r + (crand() < 0.5f ? 1 : 6);             /* Cluster */
        if (top > 26) top -= 12;
        R->n[s][0] = (int8_t)r; R->n[s][1] = (int8_t)(r + (st == ST_ORTHO ? 6 : fifth_of(r))); R->n[s][2] = (int8_t)top;
        R->root[s] = (int8_t)r;
        R->ring[s] = bs == 0 || (bs == beat_len(meter) * (meter == M_68 ? 1 : 2) && crand() < 0.35f);
        R->lead[s] = (int8_t)(top + 12 + ((s / 4) % 3 == 1 ? 2 : 0));
    }
}
/* Arpeggio: die Töne des Akkords nacheinander, jeder klingt weiter (DSBM, Blackgaze, Nachtwache) */
static void gen_arp_riff(riff_t *R, int meter)
{
    static const uint8_t PAT[4][6] = {{0, 2, 3, 4, 3, 2}, {0, 1, 2, 3, 2, 1}, {0, 3, 2, 4, 2, 3}, {0, 2, 4, 2, 3, 2}};
    const int8_t *pr = prog_pick();
    int pi = cpick(4), b, e, s, k, blen = METER_BLEN[meter], st = st_now();
    riff_clear(R, 4, meter);
    R->kind = RK_ARP;
    for (b = 0; b < 4; b++) {
        int r = pr[b], th = third_of(r);
        int col = st == ST_GAZE ? (in_scale(r + 11) ? 11 : 14) : 14;            /* maj7 oder None */
        int v[5] = {r, r + fifth_of(r), r + 12, r + 12 + th, r + 12 + col};
        for (e = 0; e < blen / 2; e++) {
            int idx = PAT[pi][(b * (blen / 2) + e) % 6];
            int str = idx < 2 ? 0 : idx == 2 ? 1 : 2;
            int st0 = b * blen + e * 2;
            for (s = 0; s < 2; s++) {
                for (k = 0; k < 3; k++) R->n[st0 + s][k] = -2;              /* die anderen klingen weiter */
                R->root[st0 + s] = (int8_t)r;
            }
            R->n[st0][str] = (int8_t)v[idx];
            R->ring[st0] = 1;
            R->lead[st0] = (int8_t)(e == 0 ? r + 24 + th : -1);
            R->lead[st0 + 1] = -1;
        }
        for (s = 0; s < blen; s++) if (R->lead[b * blen + s] < 0 && s) R->lead[b * blen + s] = R->lead[b * blen + s - 1];
    }
}
/* War: chromatische Tremolo-Läufe auf Powerchords, der Grundton rückt in Halbtönen */
static void gen_chrom_riff(riff_t *R)
{
    const int8_t *pr = prog_pick();
    int run = 0, b, s, e;
    riff_clear(R, 4, M_44);
    R->kind = RK_CHROM;
    for (b = 0; b < 4; b++)
        for (e = 0; e < 8; e++) {
            float r = crand();
            run += r < 0.35f ? 1 : r < 0.7f ? -1 : r < 0.8f ? 0 : r < 0.9f ? 3 : -3;
            if (run > 4) run = 3;
            if (run < -3) run = -2;
            if (e == 0) run = 0;
            int root = pr[b] + (e >= 4 ? pr[(b + 1) & 3] - pr[b] : 0) * (crand() < 0.3f);
            for (s = 0; s < 2; s++) {
                int st = b * 16 + e * 2 + s;
                int nr = root + run < 0 ? root + run + 12 : root + run;     /* (unter dem tiefen Grundton: eine Oktave höher) */
                R->n[st][0] = (int8_t)nr; R->n[st][1] = (int8_t)(nr + 7); R->n[st][2] = -1;
                R->root[st] = (int8_t)root;
                R->lead[st] = (int8_t)(nr + 25);
            }
        }
}
/* Dissonant: Zellen aus kleiner Sekunde, Tritonus, großer Septime; in ungeraden Gruppen, Grundton auf der Tritonus-Achse */
static void gen_disso_riff(riff_t *R, int meter)
{
    static const int8_t SH[6][3] = {{0, 1, 6}, {0, 6, 11}, {0, 1, 13}, {0, 5, 6}, {0, 6, 7}, {0, 3, 6}};
    static const int8_t AX[6] = {0, 6, 3, 9, 1, 7};
    static const uint8_t GR[4][3] = {{6, 6, 4}, {4, 4, 4}, {6, 6, 0}, {4, 4, 6}};   /* Gruppen in 16teln je Taktart */
    int b, g, s, pos, blen = METER_BLEN[meter], k, ax = 0;
    riff_clear(R, 2, meter);
    R->kind = RK_DISSO;
    for (b = 0; b < 2; b++) {
        pos = 0;
        for (g = 0; g < 3 && pos < blen; g++) {
            int len = GR[meter][g];
            if (!len) continue;
            if (pos + len > blen || g == 2) len = blen - pos;
            const int8_t *sh = SH[cpick(6)];
            int r = AX[(ax + cpick(3)) % 6];
            ax++;
            for (s = 0; s < len; s++) {
                int st = b * blen + pos + s;
                for (k = 0; k < 3; k++) R->n[st][k] = (int8_t)(r + sh[k]);
                R->root[st] = (int8_t)r;
                R->lead[st] = (int8_t)(r + 24 + (s < len / 2 ? 11 : 13));
            }
            pos += len;
        }
    }
}
/* Volksweise über Bordun: Grundton und Quinte liegen, oben eine Melodie in Moll-Pentatonik (Frage, Antwort) */
static void gen_folk_riff(riff_t *R, int meter)
{
    static const int8_t PENT[] = {12, 15, 17, 19, 22, 24, 27};
    int blen = METER_BLEN[meter], bl = beat_len(meter), b, s, idx = 2 + cpick(3), note = PENT[idx];
    riff_clear(R, 2, meter);
    R->kind = RK_FOLK;
    for (b = 0; b < 2; b++)
        for (s = 0; s < blen; s++) {
            int st = b * blen + s;
            if (s % (bl / 2 > 0 ? bl / 2 : 2) == 0 && st) {
                float r = crand();
                idx += r < 0.45f ? -1 : r < 0.85f ? 1 : 0;
                if (idx < 0) idx = 1;
                if (idx > 6) idx = 5;
                note = PENT[idx];
            }
            if (s >= blen - bl) note = b ? 12 : 19;                    /* Frage endet auf der Quinte, Antwort auf dem Grundton */
            R->n[st][0] = 0; R->n[st][1] = 7; R->n[st][2] = (int8_t)note;
            R->root[st] = 0; R->lead[st] = (int8_t)(note + 12);
            R->ring[st] = (uint8_t)(st == 0 || R->n[st - 1][2] != note);      /* klingend: je neuer Ton ein Anschlag */
        }
}
/* Neoklassisch (Symph): Powerchord unten, oben 16tel-Arpeggien durch den Akkord, harmonisch Moll */
static void gen_neo_riff(riff_t *R, int meter)
{
    const int8_t *pr = prog_pick();
    int blen = METER_BLEN[meter], b, s;
    riff_clear(R, 4, meter);
    R->kind = RK_NEO;
    for (b = 0; b < 4; b++) {
        int r = pr[b], th = third_of(r), fi = fifth_of(r);
        int arp[6] = {r + 12, r + 12 + th, r + 12 + fi, r + 24, r + 12 + fi, r + 12 + th};
        for (s = 0; s < blen; s++) {
            int st = b * blen + s;
            R->n[st][0] = (int8_t)r; R->n[st][1] = (int8_t)(r + fi); R->n[st][2] = (int8_t)arp[s % 6];
            R->root[st] = (int8_t)r; R->lead[st] = (int8_t)(arp[s % 6] + 12);
        }
    }
}
static void own_into(riff_t *R, const en_riff_t *o)
{
    int s, k, blen = o->rsv == 12 || o->rsv == 14 ? o->rsv : 16;
    riff_clear(R, o->bars, blen == 14 ? M_78 : blen == 12 ? M_34 : M_44);
    R->kind = RK_OWN;
    for (s = 0; s < EN_RIFF_STEPS; s++) {
        int lo = 99;
        for (k = 0; k < 3; k++) { R->n[s][k] = o->n[s][k]; if (o->n[s][k] >= 0 && o->n[s][k] < lo) lo = o->n[s][k]; }
        R->root[s] = (int8_t)(lo == 99 ? 0 : lo % 12);
        R->lead[s] = o->n[s][2] >= 0 ? (int8_t)(o->n[s][2] + 12) : -1;
    }
}

/* Feels je Stil für die Teile A, B, C, Höhepunkt (der Arrangeur braucht sie) */
static const uint8_t FEEL_OF[EN_NSTYLES][4] = {
    {FE_BLAST, FE_SKANK, FE_DBEAT, FE_BLAST},  {FE_BLAST, FE_HALF, FE_BLAST, FE_BLAST},
    {FE_MID, FE_HALF, FE_MID, FE_DOUBLE},      {FE_BLAST, FE_DOUBLE, FE_SKANK, FE_BLAST},
    {FE_BLAST, FE_HALF, FE_DOUBLE, FE_BLAST},  {FE_BLAST, FE_MID, FE_DOUBLE, FE_BLAST},
    {FE_BLAST, FE_BLAST, FE_SKANK, FE_BLAST},  {FE_NONE, FE_NONE, FE_NONE, FE_NONE}};

static void add_part_t(int type, int bars, int feel, int riff, int lead, int tmul)
{
    if (nparts >= MAXPARTS) return;
    part_t *p = &parts[nparts++];
    p->type = (uint8_t)type; p->bars = (uint8_t)bars; p->feel = (uint8_t)feel; p->riff = (uint8_t)riff;
    p->lead = (uint8_t)lead; p->tmul = (uint8_t)tmul;
}
static void add_part(int type, int bars, int feel, int riff, int lead) { add_part_t(type, bars, feel, riff, lead, 100); }
static void own_pick(int slot_into)
{
    int cand[EN_NOWN], n = 0, i;
    for (i = 0; i < EN_NOWN; i++) if (en_own[i].bars == 2 || en_own[i].bars == 4) cand[n++] = i;
    if (n && crand() * 100.0f < (float)par[P_OWN]) own_into(&riffs[slot_into], &en_own[cand[cpick(n)]]);
}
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
static void compose(uint32_t seed)
{
    int st = st_now(), i;
    float lead = (float)par[P_LEAD] * 0.01f, chaos = (float)par[P_CHAOS] * 0.01f;
    srng = seed ? seed : 1u;
    for (i = 0; i < 4; i++) xr(&srng);
    cur_mask = en_scale_mask(par[P_SCALE]);
    prog_built = par[P_PROG];
    int m = meter_pick(), m2 = crand() < 0.3f + 0.4f * chaos ? meter_pick() : m;
#define L(x) (crand() < (x) * lead)
    nparts = 0;
    switch (st) {
    case ST_ATMO:                                       /* lang, episch: Folk-Melodie, Arpeggio-Brücke */
        gen_chord_riff(&riffs[R_A], m); gen_pedal_riff(&riffs[R_B], m); gen_folk_riff(&riffs[R_C], m2); gen_arp_riff(&riffs[R_D], m2);
        add_part(PT_INTRO, 8, FE_NONE, R_D, 0);
        add_part(PT_A, 8, FE_BLAST, R_A, L(0.4f));
        add_part(PT_C, 16, FE_BLAST, R_C, L(1.0f));
        add_part(PT_B, 8, FE_HALF, R_B, L(0.5f));
        add_part(PT_BRIDGE, 8, FE_NONE, R_D, L(0.8f));
        add_part(PT_CLIMAX, 16, FE_BLAST, R_C, 1);
        add_part(PT_OUTRO, 8, FE_NONE, R_D, 0);
        break;
    case ST_DSBM:                                       /* langsam, Arpeggien, kein Blast */
        gen_arp_riff(&riffs[R_A], m); gen_melody_riff(&riffs[R_B], m); gen_chord_riff(&riffs[R_C], m2); gen_open_riff(&riffs[R_D], m2);
        add_part(PT_INTRO, 4, FE_NONE, R_A, 0);
        add_part(PT_A, 8, FE_MID, R_A, L(0.6f));
        add_part(PT_B, 8, FE_HALF, R_B, 0);
        add_part(PT_A, 8, FE_MID, R_A, L(0.8f));
        add_part(PT_BRIDGE, 8, FE_NONE, R_D, L(0.7f));
        add_part(PT_CLIMAX, 8, FE_DOUBLE, R_C, L(1.0f));
        add_part(PT_OUTRO, 8, FE_NONE, R_A, 0);
        break;
    case ST_SYMPH:                                      /* Orchester: Chor, neoklassische Arpeggien, Dur-Dominante */
        gen_chord_riff(&riffs[R_A], m); gen_neo_riff(&riffs[R_B], m); gen_pedal_riff(&riffs[R_C], m2); gen_open_riff(&riffs[R_D], m2);
        add_part(PT_INTRO, 4, FE_NONE, R_D, 0);
        add_part(PT_A, 8, FE_BLAST, R_A, L(0.4f));
        add_part(PT_B, 8, FE_DOUBLE, R_B, 0);
        add_part(PT_C, 8, FE_SKANK, R_C, L(0.5f));
        add_part(PT_BRIDGE, 8, FE_HALF, R_D, L(0.8f));
        add_part(PT_CLIMAX, 8, FE_BLAST, R_B, 1);
        add_part(PT_OUTRO, 4, FE_NONE, R_D, 0);
        break;
    case ST_GAZE:                                       /* Dur, Shimmer, langer Bogen */
        gen_chord_riff(&riffs[R_A], m); gen_arp_riff(&riffs[R_B], m); gen_melody_riff(&riffs[R_C], m2); gen_open_riff(&riffs[R_D], m);
        add_part(PT_INTRO, 4, FE_NONE, R_B, 0);
        add_part(PT_A, 8, FE_BLAST, R_A, L(0.5f));
        add_part(PT_B, 8, FE_HALF, R_B, L(0.6f));
        add_part(PT_C, 8, FE_DOUBLE, R_C, 0);
        add_part(PT_BRIDGE, 8, FE_HALF, R_D, L(0.8f));
        add_part(PT_CLIMAX, 16, FE_BLAST, R_A, 1);
        add_part(PT_OUTRO, 8, FE_NONE, R_B, 0);
        break;
    case ST_ORTHO:                                      /* kurze Teile, ungerade Takte, Tempowechsel */
        gen_disso_riff(&riffs[R_A], m); gen_disso_riff(&riffs[R_B], m2 == m ? (m == M_78 ? M_44 : M_78) : m2);
        gen_chord_riff(&riffs[R_C], M_44); gen_open_riff(&riffs[R_D], M_44);
        add_part(PT_INTRO, 1, FE_NONE, R_D, 0);
        add_part_t(PT_A, 4, FE_BLAST, R_A, L(0.5f), 100);
        add_part_t(PT_B, 4, FE_MID, R_B, 0, 75);
        add_part_t(PT_A, 4, FE_BLAST, R_A, L(0.5f), 100);
        add_part_t(PT_C, 4, FE_DOUBLE, R_C, 0, 115);
        if (crand() < 0.5f) add_part_t(PT_B, 2, FE_MID, R_B, 0, 75);
        add_part_t(PT_BRIDGE, 4, FE_HALF, R_D, 0, 70);
        add_part_t(PT_CLIMAX, 4, FE_BLAST, R_A, 1, 105);
        add_part(PT_OUTRO, 2, FE_NONE, R_D, 0);
        break;
    case ST_WAR:                                        /* kurz, Dauer-Blast, chromatisch */
        gen_chrom_riff(&riffs[R_A]); gen_chord_riff(&riffs[R_B], M_44); gen_chrom_riff(&riffs[R_C]); gen_open_riff(&riffs[R_D], M_44);
        add_part(PT_INTRO, 1, FE_NONE, R_D, 0);
        add_part(PT_A, 4, FE_BLAST, R_A, 0);
        add_part(PT_B, 4, FE_BLAST, R_B, 0);
        add_part(PT_A, 4, FE_BLAST, R_A, 0);
        add_part(PT_C, 4, FE_SKANK, R_C, 0);
        add_part(PT_CLIMAX, 4, FE_BLAST, R_A, L(0.5f));
        add_part(PT_OUTRO, 1, FE_NONE, R_D, 0);
        break;
    case ST_NIGHT:                                      /* Dungeon Synth: Arpeggien, Glocken-Melodie, Chor */
        gen_arp_riff(&riffs[R_A], m); gen_folk_riff(&riffs[R_B], m); gen_open_riff(&riffs[R_C], m2); gen_open_riff(&riffs[R_D], m);
        add_part(PT_INTRO, 4, FE_NONE, R_D, 0);
        add_part(PT_A, 16, FE_NONE, R_A, 1);
        add_part(PT_B, 8, FE_NONE, R_B, 1);
        add_part(PT_BRIDGE, 16, FE_NONE, R_C, L(0.8f));
        add_part(PT_A, 8, FE_NONE, R_A, 1);
        add_part(PT_OUTRO, 4, FE_NONE, R_D, 0);
        break;
    default:                                            /* Raw: Tremolo, Pedalton, D-Beat, viel Wiederholung */
        gen_chord_riff(&riffs[R_A], m); gen_pedal_riff(&riffs[R_B], m);
        if (crand() < 0.5f) gen_chord_riff(&riffs[R_C], m); else gen_melody_riff(&riffs[R_C], m);
        gen_open_riff(&riffs[R_D], m);
        {
            int len = chaos > 0.6f && crand() < 0.5f ? 4 : 8;
            add_part(PT_INTRO, crand() < 0.5f ? 2 : 4, FE_NONE, R_A, 0);
            add_part(PT_A, len, FE_BLAST, R_A, L(0.5f));
            add_part(PT_B, 8, FE_SKANK, R_B, L(0.5f));
            if (crand() < 0.5f) add_part(PT_A, len, FE_BLAST, R_A, L(1.0f));
            add_part(PT_C, 8, FE_DBEAT, R_C, L(0.6f));
            if (crand() < 0.3f + 0.3f * chaos) add_part(PT_B, 4, FE_SKANK, R_B, 0);
            add_part(PT_BRIDGE, 8, FE_HALF, R_D, L(1.0f));
            add_part(PT_CLIMAX, 8, FE_BLAST, R_A, L(1.4f));
            add_part(PT_OUTRO, 2, FE_NONE, R_D, 0);
        }
        break;
    }
#undef L
    own_pick(R_A);
    own_pick(R_C);
    style_sound(st);
    en_st.song_style = (uint8_t)st;               /* (den Titel macht die Oberfläche: en_title aus Seed und Stil) */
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
static int headphones = 0;                /* bis die Buchse gelesen ist: Lautsprecher (der leise, sichere Weg) */
static float play_fade = 1.0f;
static uint32_t song_no;
static int key_off, key_home = -1;     /* die Reise: die Tonart des Songs, Halbtöne über P_ROOT (der Stil bleibt immer) */

/* Tasten */
#define MAXHELD 8
static int8_t held[MAXHELD]; static int nheld;
static int keys_own_bars;                /* Takte, die die Gitarren noch den Tasten gehören (nach dem Loslassen) */
static int keys_pick_idx = -1;
/* Rekorder */
static int rec_state;                    /* 0 aus, 1 scharf (wartet auf die Eins), 2 nimmt auf */
static int rec_step, rec_len, rec_blen = 16;
static en_riff_t rec_buf;
/* Effekte */
static uint32_t fx_on;
static float fx_t[EN_NFX];               /* Sekunden seit dem Start des Effekts */
static int fb_note = 64;
static float fb_hz = 330.0f;             /* mtof(fb_note), beim Auslösen bestimmt */
static float fb_ph, fb_amp;
static float slide_env, slide_d;
static float slide_buf[512]; static int slide_w;
static float tape_rate = 1.0f, tape_rp;
static int stut_len, stut_pos, stut_start;
static int rev_len, rev_pos, rev_start, rev_wait;
static float crush_bits = 16.0f; static int crush_hold = 1, crush_cnt; static float chl, chr;
static float pump_env;
static float gate_phase;
static float auto_fx_next = 4.0f;
static int auto_fx_i = -1; static float auto_fx_left;
static bq_t cel_hp[2], cel_lp[2];
static bq_t kv_lp[2];                    /* KVLT: Band-Tiefpass */
static bq_t spk_hp[2], spk_hp2[2], spk_lo[2];  /* Lautsprecher-Modus */
static float lim_g = 1.0f;
static uint32_t sample_n;
static float sleep_fade = 1.0f;

static int low_root(void)                /* der tiefe Grundton (MIDI): die tiefste Lage der Tonart auf der Gitarre */
{
    static const int TUNE_LOW[4] = {40, 38, 36, 35};
    int lo = TUNE_LOW[par[P_TUNING] & 3], r = lo;
    while ((r % 12) != ((par[P_ROOT] + key_off) % 12)) r++;
    return r;
}
static const part_t *cur_part(void) { return &parts[part_i < nparts ? part_i : 0]; }
static const riff_t *cur_riff(void) { return &riffs[cur_part()->riff % R_N]; }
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
static int rage_level(void)
{
    float r = (float)par[P_RAGE] * 0.01f;
    en_st.rage_now = r;
    return r < 0.12f ? 0 : r < 0.32f ? 1 : r < 0.68f ? 2 : r < 0.88f ? 3 : 4;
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
    if (fx_on & 1u << FX_BLAST) f = FE_BLAST;
    if (fx_on & 1u << FX_HALF) f = FE_HALF;
    if (fx_on & 1u << FX_RAGE) f = FE_BLAST;
    if (fx_on & 1u << FX_STOP) f = FE_NONE;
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
    return p->type == PT_BRIDGE || p->type == PT_OUTRO || rage_level() == 0 || par[P_STYLE] == ST_NIGHT ||
           (p->type == PT_INTRO && p->bars > 2 && bar_i < 2);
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
    for (k = 0; k < 3; k++) out[k] = R->n[st][k] >= 0 ? (int8_t)(lo + R->n[st][k]) : R->n[st][k];   /* -2: klingen lassen */
    if ((fx_on & 1u << FX_DISSO) && out[0] >= 0) {
        if (out[1] >= 0) out[1] = (int8_t)(out[0] + 6);
        if (out[2] >= 0) out[2] = (int8_t)(out[2] + (which ? 6 : 1));
        else out[2] = (int8_t)(out[0] + (which ? 13 : 18));
    }
    if (which == 1 && (fx_on & 1u << FX_HARM)) {          /* zweite Gitarre: alles eine Terz (der Skala) höher, oben eine Oktave */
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
    float art, loss[3], bright[3], note[3], cents[3], amp[3], keep[3], pb[3], bend[3];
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
static void pick_gtr(int which, int8_t notes[3], int ring, int pick_n)
{
    gtr_t *g = &gtr[which];
    int k;
    float mute = (fx_on & 1u << FX_MUTE) ? 1.0f : 0.0f;
    gev_t *e = gev_new(which, 0);
    if (!e) return;
    e->art = ring ? 0.3f : 0.38f + 0.1f * frand();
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
        e->amp[k] = (ring ? 1.0f : 0.75f) * (0.8f + 0.2f * frand()) * ((pick_n & 1) ? 0.9f : 1.0f);
        e->keep[k] = changed ? 0.15f : (ring ? 0.2f : 0.4f);
        e->bend[k] = (ring ? 0.009f : 0.005f) * (0.7f + 0.6f * frand());   /* (diese Reihenfolge: wie bisher, gleiche Songs) */
        e->pb[k] = 0.4f + 0.3f * frand();
        noise_init();
        e->nt[k] = (uint16_t)(xr(&rng) & (NTAB - 1)); e->nc[k] = (uint16_t)(xr(&rng) & (NTAB - 1));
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
    if (e->kind == 0) { g->sleep = 0; g->art = e->art; }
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
EN_C1 static void gtr_job(uint32_t b)    /* die drei Gitarren eines Blocks: Ereignisse, Saiten, Verstärker, Box */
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
    float hv = 1.0f - (float)par[P_HUMAN] * 0.004f * frand(), cym = (float)par[P_CYM] * 0.01f;
    int bl = blen_now, m = meter_now();
    int fill = last_bar && s >= bl - 4 && frand() * 100.0f < (float)par[P_FILLS];
    const drow_t *d = &DROWS[m][(unsigned)feel % FE_N];
    int kk = d->k >> s & 1u, ss = d->s >> s & 1u, cc = d->c >> s & 1u;
    int rid = feel == FE_BLAST || feel == FE_DOUBLE || feel == FE_HALF || feel == FE_SKANK;
    if (fx_on & 1u << FX_FILL) fill = s >= bl / 2;
    if (d->ghost && s == d->ghost && frand() < (feel == FE_HALF ? 0.5f : 0.4f)) kk = 1;
    if (kk) kick_trig((feel == FE_DOUBLE && (s & 1) ? 0.8f : feel == FE_BLAST ? 0.95f : 0.95f) * hv);
    if (ss) snare_trig((feel == FE_BLAST ? 0.72f : feel == FE_HALF ? 1.0f : feel == FE_SKANK ? 0.85f : 0.9f) * hv);
    if (cc) { if (rid) ride.env = (feel == FE_SKANK ? 0.7f : 0.6f) * hv * cym * 1.6f; else hat.env = 0.55f * hv; }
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

static void song_start(uint32_t seed)
{
    seed_now = seed ? seed : (xr(&rng) | 1u);
    compose(seed_now);
    part_i = 0; bar_i = 0; step_i = 0; step_abs = -1; step_phase = 0.0f; part_start = 0;
    blen_now = riff_blen(cur_riff());
    song_no++;
    en_st.seed = seed_now; en_st.song_no = song_no;
    int i;
    en_st.nparts = (uint8_t)nparts;
    for (i = 0; i < nparts; i++) {
        en_st.part_type[i] = parts[i].type; en_st.part_bars[i] = parts[i].bars; en_st.part_feel[i] = parts[i].feel;
    }
    for (i = 0; i < 3; i++) { gtr[i].next_pick = -1; gtr[i].pick_base = 0; arp_last[i] = -1; }
    rate_now = trem_rate(); ring_now = part_ring();
    bell_last = -1;
    keys_pick_idx = -1;
}

/* die Skala hat sich geändert: dieselbe Songform, die Riffs neu aus dem Seed in der neuen Skala */
static void riffs_refresh(void)
{
    static part_t keep[MAXPARTS];
    int n = nparts, i;
    for (i = 0; i < n; i++) keep[i] = parts[i];
    compose(seed_now);
    for (i = 0; i < n; i++) parts[i] = keep[i];
    nparts = n;
}

static void song_end(void)
{
    int j = par[P_JOURNEY];
    if (j == 0) { part_i = 0; bar_i = 0; return; }        /* Aus: der Song von vorn */
    if ((j == 2 && frand() < 0.3f) || (j == 3 && frand() < 0.75f)) {
        /* Manchmal / Oft: der neue Song in einer verwandten Tonart (Grundtonart, Quarte, Quinte, kleine Terz, Ganzton tiefer);
         * der Stil wechselt nie */
        static const int8_t MOD[5] = {0, 5, 7, 3, 10};
        int k;
        do k = MOD[(int)(frand() * 5.0f) % 5]; while (k == key_off);
        key_off = k;
    }
    song_start(0);
    step_abs = 0;                                          /* (wir sind schon auf der Eins des neuen Songs) */
}

static void fx_set(int i, int on);
static void fx_auto(float dt)
{
    static const uint8_t AUTO[] = {FX_FEEDBACK, FX_SLIDE, FX_FILL, FX_CYMWALL, FX_BELL, FX_REVERSE, FX_SCREAM,
                                   FX_GROWL, FX_WHISPER, FX_CHOIR, FX_STORM, FX_STUTTER, FX_TOMS, FX_DIVE};
    float a = (float)par[P_FXAUTO] * 0.01f;
    if (auto_fx_i >= 0) {
        auto_fx_left -= dt;
        if (auto_fx_left <= 0.0f) { fx_set(auto_fx_i, 0); auto_fx_i = -1; }
        return;
    }
    if (a <= 0.0f || !playing) return;
    auto_fx_next -= dt * a;
    if (auto_fx_next > 0.0f) return;
    auto_fx_next = 6.0f + 20.0f * frand();
    int i = AUTO[(int)(frand() * (float)sizeof AUTO) % (int)sizeof AUTO];
    if (fx_on & 1u << i) return;
    if (i == FX_SCREAM || i == FX_GROWL || i == FX_WHISPER) { if (vox.kind) return; }
    if (cpu_pct > 80 && (i == FX_SCREAM || i == FX_GROWL || i == FX_CHOIR)) return;
    fx_on |= 1u << i; fx_t[i] = 0.0f; auto_fx_i = i;
    auto_fx_left = (float)par[P_TEMPO] > 0 ? 60.0f / (float)par[P_TEMPO] * 4.0f * (i == FX_FILL ? 1.0f : 2.0f) : 2.0f;
    if (i == FX_SCREAM || i == FX_GROWL || i == FX_WHISPER) vox_start(i, (float)(low_root() + (i == FX_GROWL ? 0 : 24) + 12));
    if (i == FX_CHOIR) choir.tgt = 1.0f;
}

static void fx_set(int i, int on)
{
    if (i < 0 || i >= EN_NFX) return;
    if (on) {
        if (cpu_pct > 88 && (i == FX_SCREAM || i == FX_GROWL || i == FX_WHISPER || i == FX_CHOIR)) { en_st.sheds++; return; }
        fx_on |= 1u << i; fx_t[i] = 0.0f;
        int lo = low_root();
        switch (i) {
        case FX_FEEDBACK: fb_note = (gtr[0].cur[0] >= 0 ? gtr[0].cur[0] : lo) + 31; fb_hz = mtof((float)fb_note); break;
        case FX_SLIDE: slide_env = 1.0f; slide_d = 40.0f; break;
        case FX_TAPESTOP: tape_rate = 1.0f; tape_rp = (float)ring_w; break;
        case FX_STUTTER: {
            int L = (int)(SR * 60.0f / (float)par[P_TEMPO] / 4.0f);
            if (L > RBN - 64) L = RBN - 64;  /* (eine 16tel passt immer) */
            stut_len = L; stut_start = (ring_w - L + RBN) % RBN; stut_pos = 0; break;
        }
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
        case FX_DECAY: crush_bits = 16.0f; crush_hold = 1; break;
        case FX_SCREAM: vox_start(FX_SCREAM, (float)(lo + 36)); break;
        case FX_GROWL: vox_start(FX_GROWL, (float)(lo + 7)); break;
        case FX_WHISPER: vox_start(FX_WHISPER, (float)(lo + 24)); break;
        case FX_CHOIR: choir.tgt = 1.0f; break;
        case FX_BELL: bell_lead = 0; bell_trig((float)(lo + 24)); break;
        case FX_STOP: crash.env = 0.0f; fb_note = (gtr[0].cur[0] >= 0 ? gtr[0].cur[0] : lo) + 31; fb_hz = mtof((float)fb_note); break;
        default: break;
        }
    } else {
        if (!(fx_on & 1u << i)) return;
        fx_on &= ~(1u << i);
        switch (i) {
        case FX_SCREAM: case FX_GROWL: case FX_WHISPER: if (vox.kind == i) { vox.kind = 0; vox.tgt = 0.0f; } break;
        case FX_CHOIR: choir.tgt = 0.0f; break;
        case FX_STOP: next_req = 2; break;               /* Wiedereinstieg auf die nächste Eins mit Crash */
        case FX_DECAY: crush_bits = 16.0f; crush_hold = 1; break;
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
        case C_NEW: key_off = 0; song_start(new_seed); break;
        case C_NEXT: next_req = 1; break;
        case C_PREQ: part_req = (int)a; break;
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
        case C_REC:
            if (a) { rec_state = 1; rec_step = 0; rec_len = blen_now * (par[P_RECLEN] ? 4 : 2); }
            else rec_state = 0;
            break;
        case C_OUT: headphones = (int)a; break;
        case C_STAGE: if (b < P_NPARAMS) { par_stage[b] = (int16_t)(uint16_t)a; stage_mask[b >> 5] |= 1u << (b & 31); } break;
        case C_SWITCH: sw_armed = 1; en_st.sw_armed = 1; if (!playing && do_switch()) step_abs = -1; break;
        case C_SWCANCEL: { int i; sw_armed = 0; en_st.sw_armed = 0; for (i = 0; i < (int)(sizeof stage_mask / 4); i++) stage_mask[i] = 0; break; }
        case C_PANIC: { int i; for (i = 0; i < 3; i++) mute_gtr(i, 0.0f); playing = 0; nheld = 0; fx_on = 0; break; }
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
    song_start(0);
    step_abs = 0;                                          /* (wir sind schon auf der Eins des neuen Songs) */
    return 1;
}
static void on_step(void)
{
    int lo = low_root(), feel, i;
    step_abs++;
    if (step_abs == 0) { step_i = 0; part_start = 0; blen_now = riff_blen(cur_riff()); }
    else if (++step_i >= blen_now) {                      /* ein neuer Takt */
        step_i = 0;
        bar_i++;
        if (stop_pending) {                               /* der Schluss: Crash, Kick, Bass, ein klingender Akkord */
            int8_t fin[3];
            int k;
            fin[0] = (int8_t)lo; fin[1] = (int8_t)(lo + 7); fin[2] = (int8_t)(lo + 12 + third_of(0));
            crash.env = 1.0f; kick_trig(1.0f); snare.na = snare.ta = 0.0f;
            for (k = 0; k < 2; k++) pick_gtr(k, fin, 1, 0);
            mute_gtr(2, 0.99f);
            bass_trig((float)(lo - 12), 1);
            fx_on &= (1u << FX_FREEZE);                   /* Effekte aus (der ewige Hall darf weiterklingen) */
            stop_pending = 0;
            playing = 0;
            en_st.feel = FE_NONE;
            return;
        }
        if (sw_armed && sw_due()) { do_switch(); crash.env = 1.0f; kick_trig(1.0f); }   /* der vorgemerkte Wechsel: auf der Eins */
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
            crash.env = 0.9f;
        } else if (next_req == 1 || (!bann && bar_i >= cur_part()->bars)) {
            next_req = 0;
            bar_i = 0;
            if (++part_i >= nparts) song_end();
            if (cur_part()->type != PT_INTRO && cur_part()->type != PT_OUTRO && frand() * 100.0f < 60.0f + (float)par[P_CYM] * 0.4f) crash.env = 1.0f;
        } else if (bann && bar_i >= cur_part()->bars) bar_i = 0;
        if (next_req == 2) { next_req = 0; crash.env = 1.0f; kick_trig(1.0f); }
        if (bar_i == 0 && (en_scale_mask(par[P_SCALE]) != cur_mask || par[P_PROG] != prog_built)) riffs_refresh();   /* Skala oder Folge geändert: neue Riffs ab diesem Teil */
        if (bar_i == 0) part_start = step_abs;            /* ein neuer Teil (oder der Bann von vorn): das Riff von vorn */
        blen_now = riff_blen(cur_riff());
        if (cur_part()->bars && bar_i % 4 == 0 && bar_i && frand() < (float)par[P_CYM] * 0.008f) crash.env = 0.8f;
        if ((fx_on & 1u << FX_BELL)) { bell_lead = 0; bell_trig((float)(lo + 24)); }
        en_st.lead_on = cur_part()->lead;
        if (rec_state == 1) {
            int s, k;
            rec_state = 2; rec_step = 0;
            rec_blen = blen_now; rec_len = blen_now * (par[P_RECLEN] ? 4 : 2);
            for (s = 0; s < EN_RIFF_STEPS; s++) for (k = 0; k < 3; k++) rec_buf.n[s][k] = -1;
        }
    }
    /* Rekorder: was die Gitarren spielen, je 16tel */
    if (rec_state == 2) {
        int8_t o[3] = {-1, -1, -1};
        if (nheld) key_voicing(o);
        for (i = 0; i < 3; i++) rec_buf.n[rec_step][i] = (int8_t)(o[i] >= 0 ? o[i] - lo : -1);
        if (++rec_step >= rec_len) {
            int slot, empty = -1, oldest = 0;
            for (slot = 0; slot < EN_NOWN; slot++) if (en_own[slot].bars == 0) { empty = slot; break; }
            static int rr;
            if (empty < 0) { empty = rr; rr = (rr + 1) % EN_NOWN; }
            (void)oldest;
            int any = 0, s2, k2;
            for (s2 = 0; s2 < rec_len; s2++) for (k2 = 0; k2 < 3; k2++) if (rec_buf.n[s2][k2] >= 0) any = 1;
            if (!any) en_own_new = 0xFF;                       /* nichts gespielt: nichts ablegen */
            else {
            rec_buf.bars = (uint8_t)(rec_len / rec_blen);
            rec_buf.rsv = (uint8_t)(rec_len / rec_buf.bars);  /* 16tel je Takt (Taktart der Aufnahme) */
            if (rec_buf.bars == 2) { int s, k; for (s = rec_len; s < 2 * rec_len && s < EN_RIFF_STEPS; s++) for (k = 0; k < 3; k++) rec_buf.n[s][k] = rec_buf.n[s - rec_len][k]; }
            en_own[empty] = rec_buf;
            en_own_new = (uint8_t)(empty + 1);
            }
            rec_state = 0;
        }
    }
    feel = playing ? feel_now() : FE_NONE;
    en_st.feel = (uint8_t)feel;
    if (playing && par[P_DLVL] > 0) drums_step(step_i, feel, bar_i == cur_part()->bars - 1);
    /* Bass */
    if (playing && feel != FE_NONE && !(fx_on & 1u << FX_STOP)) {
        int r = root_now(step_abs), ring = part_ring();
        while (r >= lo + 12) r -= 12;
        if (ring ? step_i == 0 : !(step_i & 1)) bass_trig((float)(r - 12), ring);
    } else if (playing && part_ring() && step_i == 0 && cur_part()->type != PT_INTRO && !(fx_on & 1u << FX_STOP)) {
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
        pad.tgt = playing && !(fx_on & 1u << FX_STOP) ? a * want : 0.0f;
        {                                                 /* der Chor von selbst: wo der Stil ihn will */
            float cw = choir_style * a;
            if (p->type == PT_INTRO || p->type == PT_OUTRO) cw *= 0.6f;
            else if (p->type == PT_A || p->type == PT_C) cw *= par[P_STYLE] == ST_NIGHT ? 0.8f : 0.0f;
            choir_auto = playing && !(fx_on & 1u << FX_STOP) ? cw : 0.0f;
        }
        if (step_i == 0) {
            int r = root_now(step_abs) % 12, th = third_of((r - lo % 12 + 12) % 12), k;
            int nt[3] = {52 + r, 52 + r + th, 52 + r + fifth_of((r - lo % 12 + 12) % 12)};
            if (nt[0] > 58) for (k = 0; k < 3; k++) nt[k] -= 12;
            for (k = 0; k < 3; k++) nt[k] += (int)pad_oct;
            for (k = 0; k < 3; k++) { pad.f[k * 2] = mtof((float)nt[k] - 0.07f); pad.f[k * 2 + 1] = mtof((float)nt[k] + 0.08f); }
            int cn[4] = {nt[0] - 12, nt[0] - 5, nt[0], nt[1]};
            for (k = 0; k < 4; k++) choir.f[k] = mtof((float)cn[k]);
        }
        wind.tgt = playing && !(fx_on & 1u << FX_STOP) ? ((float)par[P_WIND] * 0.01f) * (p->type == PT_INTRO || p->type == PT_OUTRO || lv == 0 ? 1.0f : 0.3f)
                             + ((fx_on & 1u << FX_STORM) ? 1.2f : 0.0f) : 0.0f;
    }
    /* Akkordanzeige */
    {
        const riff_t *R = cur_riff();
        int k, c = 0;
        int bl = riff_blen(R);
        if (sw_armed) en_st.sw_left = (uint16_t)(blen_now - step_i + sw_bars_left(bar_i + 1) * blen_now);
        for (k = 0; k < 4; k++) { en_st.chord_root[k] = (uint8_t)((R->root[(k * bl) % (R->bars * bl)] + 120) % 12); c++; }
        en_st.chord_n = (uint8_t)(R->bars == 2 ? 2 : 4);
        en_st.chord_i = (uint8_t)(riff_ix(step_abs) / bl);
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
    if (keys) { rate = (float)(0.5f * (float)(1 << (par[P_KRATE] & 3))); if ((par[P_KRATE] & 3) == 2) rate = 1.5f; ring = 0; }
    (void)sps;
    for (k = 0; k < 3; k++) {
        gtr_t *g = &gtr[k];
        int8_t notes[3];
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
        if (fx_on & 1u << FX_STOP) { if (k < 2) mute_gtr(k, 0.9f); continue; }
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
            if (!cur_part()->lead || cur_part()->type == PT_INTRO) { if (g->cur[0] >= 0) mute_gtr(2, 0.985f); continue; }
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
            pick_gtr(2, notes, ring && riff_ix(step) % riff_blen(cur_riff()) != 0 ? 0 : ring, pi);
            continue;
        }
        if (keys) { key_voicing(notes); pick_gtr(k, notes, 0, pi); continue; }
        if (en_st.keys_own) continue;                     /* nach dem Loslassen: Ruhe bis zur nächsten Eins */
        const part_t *p = cur_part();
        if (p->type == PT_INTRO && (k == 1 || p->riff == R_D || bar_i < (p->bars > 2 ? 2 : 0))) {
            if (p->bars > 2 && bar_i < 2) { if (g->cur[0] >= 0) mute_gtr(k, 0.99f); continue; }   /* Intro: erst Atmo */
            if (k == 1) { if (g->cur[0] >= 0) mute_gtr(k, 0.99f); continue; }                    /* dann eine Gitarre allein */
        }
        const riff_t *R = cur_riff();
        int rs = riff_ix(step), bl = riff_blen(R);
        if (p->type == PT_OUTRO && R->kind != RK_ARP) {
            if (bar_i == 0 && rs % bl == 0) { int lo = low_root(); notes[0] = (int8_t)lo; notes[1] = (int8_t)(lo + 7); notes[2] = (int8_t)(lo + 12 + third_of(0)); pick_gtr(k, notes, 1, pi); }
            continue;
        }
        gtr_notes(step, k, notes);
        if (R->kind == RK_ARP) {                          /* Arpeggio: je Ton ein Anschlag, die anderen klingen weiter */
            if (R->ring[rs] && step != arp_last[k]) { arp_last[k] = step; pick_gtr(k, notes, 1, pi); }
            continue;
        }
        if (ring) {
            if (R->ring[rs] || R->kind != RK_OPEN) {
                if (rs % bl == 0 || R->ring[rs]) pick_gtr(k, notes, 1, pi);
            }
            continue;
        }
        pick_gtr(k, notes, 0, pi);
    }
}

/* ================================================================== Init */
void en_init(void)
{
    int i, k;
    en_style_recipe(ST_RAW, (int16_t *)par);
    for (i = 0; i < P_NPARAMS; i++) par_ui[i] = par[i];
    for (i = 0; i < 3; i++) {
        gtr_t *g = &gtr[i];
        g->nstr = i == 2 ? 1 : 3;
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
    bq_set(&choir.f1, BP, 450.0f, 5.0f, 0); bq_set(&choir.f2, BP, 800.0f, 6.0f, 0); bq_set(&choir.f3, BP, 2830.0f, 8.0f, 0);
    bq_set(&choir.lp, LP, 900.0f, 0.7f, 0);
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
                               &vox.hp, &vox.lp, &choir.f1, &choir.f2, &choir.f3, &choir.lp, &cel_hp[0], &cel_hp[1],
                               &cel_lp[0], &cel_lp[1], &kv_lp[0], &kv_lp[1], &spk_hp[0], &spk_hp[1], &spk_hp2[0],
                               &spk_hp2[1], &spk_lo[0], &spk_lo[1]};
    int k, j;
    for (k = 0; k < (int)(sizeof BQ / sizeof BQ[0]); k++) { BQ[k]->z1 = fm_flush(BQ[k]->z1); BQ[k]->z2 = fm_flush(BQ[k]->z2); }
    for (k = 0; k < 3; k++) {
        gtr_t *g = &gtr[k];
        bq_t *f = &g->tight;
        for (j = 0; j < GTR_NBQ; j++) { f[j].z1 = fm_flush(f[j].z1); f[j].z2 = fm_flush(f[j].z2); }
        g->pv1 = fm_flush(g->pv1); g->pv2 = fm_flush(g->pv2); g->mute_lp = fm_flush(g->mute_lp); g->env = fm_flush(g->env);
        for (j = 0; j < 3; j++) { ks_t *s = &g->str[j]; s->lp = fm_flush(s->lp); s->apx = fm_flush(s->apx); s->apy = fm_flush(s->apy); }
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
    if (!playing && par[P_PROG] != prog_built) riffs_refresh();   /* Folge im Stopp gewählt: die Riffs gleich neu */
    if (!playing && play_fade <= 0.0f) {                 /* Ruhe: nichts klingt, nichts wird gerechnet */
        if (!idle) { idle = 1; silence_all(); }
        for (i = 0; i < 2u * n; i++) out[i] = 0;
        en_st.out_level = 0.0f;
        en_st.playing = 0; en_st.stopping = 0; en_st.fx_on = fx_on; en_st.vox_on = 0; en_st.choir_on = 0;
        en_st.rec = 0; en_st.rec_armed = (uint8_t)(rec_state == 1); en_st.bann = (uint8_t)bann; en_st.bpm = tempo_now();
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
    if (tone_char != par[P_CHAR] || tone_gain != par[P_GAIN]) {
        tone_char = par[P_CHAR]; tone_gain = par[P_GAIN];
        for (k = 0; k < 3; k++) gtr_tone(&gtr[k], tone_char, tone_gain, k == 2);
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
    fx_auto(dt);
    /* Pegel */
    float glvl = (float)par[P_GLVL] * 0.01f * 0.42f, llvl = (float)par[P_LLVL] * 0.01f * 0.30f;
    float blvl = (float)par[P_BLVL] * 0.01f * 0.6f, dlvl = (float)par[P_DLVL] * 0.01f * 2.3f;
    float kv = (float)par[P_KVLT] * 0.01f;
    float drums_g = dlvl * (1.0f - 0.35f * kv);
    float width = 1.0f - 0.3f * kv;
    float revs = (float)par[P_REV] * 0.01f;
    float fxl = (float)par[P_FXLVL] * 0.01f, voxl = (float)par[P_VOX] * 0.01f * fxl;
    float fxrev = (float)par[P_FXREV] * 0.01f;
    int speaker = par[P_SPEAKER] == 2 || (par[P_SPEAKER] == 0 && !headphones);
    float ceiling = speaker ? 0.5f : 0.95f;
    float gain = (float)gain_q12 * (1.0f / 4096.0f) * 8300000.0f;
    float qstep = kv > 0.05f ? fm_exp2f(-(16.0f - 7.0f * kv)) * 2.0f : 0.0f;
    float sat_dr = 1.0f + 2.0f * (kv - 0.5f), sat_inv = 1.0f / sat_dr;     /* (die Divisionen einmal je Block) */
    float lvl_acc = en_st.out_level;
    kick_tune = (float)par[P_KTUNE];
    if (fx_on & 1u << FX_DECAY) {                         /* Zerfall: Bits und Abtastrate fallen */
        float t = fx_t[FX_DECAY];
        crush_bits = 16.0f - 11.0f * (t > 3.0f ? 1.0f : t / 3.0f);
        crush_hold = 1 + (int)(7.0f * (t > 3.0f ? 1.0f : t / 3.0f));
        qstep = fm_exp2f(-crush_bits) * 2.0f;
    }
    float qinv = qstep > 0.0f ? 1.0f / qstep : 0.0f;
    /* Feedback: ein Oberton schwillt an */
    float fb_tgt = (fx_on & 1u << FX_FEEDBACK) ? 0.45f : 0.0f;
    if (fx_on & 1u << FX_STOP) {                          /* Stopp: Feedback schwillt an, nach 2,5 s klingt es aus */
        float t = fx_t[FX_STOP];
        fb_tgt = t < 2.5f ? 0.45f : 0.45f * fm_exp2f(-(t - 2.5f) * 1.2f);
    }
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
            float v = fnoise() * 0.5f * slide_env + slide_buf[rd] * 0.85f;
            slide_buf[slide_w] = v; slide_w = (slide_w + 1) & 511;
            sl = v * 4.0f;
            slide_env *= 0.99998f;
            if (!(fx_on & 1u << FX_SLIDE)) slide_env *= 0.9995f;
        }
        gfb[cb][0][i] = fbs + sl; gfb[cb][1][i] = fbs * 0.6f + sl;
        /* Gate und Pumpen (Electronic BM) */
        float gg = 1.0f;
        if (fx_on & 1u << FX_GATE) {
            float ph = step_phase;
            float tgt = ph < 0.55f ? 1.0f : 0.0f;
            gate_phase += (tgt - gate_phase) * 0.08f;
            gg = gate_phase;
        }
        if (fx_on & 1u << FX_PUMP) {
            float ph = ((float)(step_abs & 3) + step_phase) * 0.25f;
            if (ph < 0.01f) pump_env = 1.0f;
            pump_env *= 0.99983f;
            gg *= 1.0f - 0.92f * pump_env;
        }
        if (fx_on & 1u << FX_STORM) gg *= 0.55f;
        bG[i] = gg;
        float kk = kick_tick(), sn = snare_tick(), rd = metal_tick(&ride) * 0.16f, ht = metal_tick(&hat) * 0.12f;
        float cr = metal_tick(&crash) * ((fx_on & 1u << FX_CYMWALL) ? 1.1f : 0.22f), tm = tom_tick() * 0.5f;
        float bs = bass_tick() * blvl * (fx_on & 1u << FX_PUMP ? 1.0f - 0.8f * pump_env : 1.0f);
        float pa = pad_tick() * 0.6f * gg, wi = wind_tick() * 0.7f;
        float bl = bell_tick() * 0.7f * (bell_lead ? llvl * 3.0f : fxl), vx = vox_tick() * 1.0f * voxl;
        float ch = choir_tick() * ((fx_on & 1u << FX_CHOIR) ? 2.4f * fxl : 1.1f);
        float dr = (kk * 0.55f + sn * 0.42f + rd + ht + tm) * drums_g;
        bL[i] = dr + cr * 0.6f * drums_g + bs + pa * 0.8f + wi * 0.7f + bl * 0.6f + vx * 0.9f + ch * 0.8f;
        bR[i] = dr + cr * 0.4f * drums_g + bs + pa * 0.6f + wi * 0.9f + bl * 0.4f + vx * 1.0f + ch * 1.0f;
        bS[i] = (sn * 0.42f + cr + tm) * 0.5f * drums_g * revs + pa * 0.5f + wi * 0.2f + (bl + vx + ch) * (0.2f + fxrev);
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
        float gg = qG[i], gL = gbuf[0][i] * gg, gR = gbuf[1][i] * gg, gD = gbuf[2][i];
        float L = qL[i] + gL * glvl + gD * llvl * 0.8f;
        float R = qR[i] + gR * glvl + gD * llvl * 1.0f;
        float send = qS[i] + (gL + gR) * glvl * 0.5f * frz + gD * llvl * 0.9f * (0.3f + revs);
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
        if (crush_hold > 1) { if (++crush_cnt >= crush_hold) { crush_cnt = 0; chl = L; chr = R; } L = chl; R = chr; }
        if (qstep > 0.0f) { L = (float)(int)(L * qinv) * qstep; R = (float)(int)(R * qinv) * qstep; }
        /* Ringpuffer (mono): schreiben, dann Tape-Stop / Stutter / Reverse lesen */
        {
            float m = 0.5f * (L + R);
            m = m < -1.9f ? -1.9f : m > 1.9f ? 1.9f : m;
            ring[ring_w] = (int16_t)(m * 16000.0f);
            ring_w = (ring_w + 1) % RBN;
        }
        if (fx_on & 1u << FX_TAPESTOP) {
            tape_rate *= 0.99985f;
            tape_rp += tape_rate;
            if (tape_rp >= (float)RBN) tape_rp -= (float)RBN;
            int i0 = (int)tape_rp; float fr = tape_rp - (float)i0; int i1 = (i0 + 1) % RBN;
            float a = tape_rate > 0.02f ? 1.0f : tape_rate * 50.0f;
            L = R = ((float)ring[i0] + fr * (float)(ring[i1] - ring[i0])) * (1.0f / 16000.0f) * a;
        } else if (fx_on & 1u << FX_STUTTER) {
            int idx = (stut_start + stut_pos) % RBN;
            float e = stut_pos < 64 ? (float)stut_pos / 64.0f : stut_pos > stut_len - 64 ? (float)(stut_len - stut_pos) / 64.0f : 1.0f;
            L = R = (float)ring[idx] * (1.0f / 16000.0f) * e;
            if (++stut_pos >= stut_len) stut_pos = 0;
        } else if (fx_on & 1u << FX_REVERSE) {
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
        out[2 * i] = (int32_t)(L * gain);
        out[2 * i + 1] = (int32_t)(R * gain);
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
        en_st.playing = (uint8_t)playing; en_st.stopping = (uint8_t)stop_pending; en_st.bann = (uint8_t)bann; en_st.rec = (uint8_t)(rec_state == 2);
        en_st.rec_armed = (uint8_t)(rec_state == 1); en_st.fx_on = fx_on; en_st.bpm = tempo_now();
        en_st.part_next = (uint8_t)(part_req >= 0 ? part_req : 0xFF);
        en_st.kick_glow = kick.amp; en_st.snare_glow = snare.na; en_st.crash_glow = crash.env;
        en_st.gtr_glow = gtr[0].env; en_st.lim_gr = lim_g;
        en_st.vox_on = (uint8_t)(vox.amp > 0.003f); en_st.choir_on = (uint8_t)(choir.amp > 0.003f);
        (void)p;
    }
}
