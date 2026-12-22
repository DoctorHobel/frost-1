/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 DoctorHobel (FROST-1) */
/* FROST-1 auf fm1-base: das Projekt (was gespeichert wird), die Einstiegspunkte und die Hälfte des Vertrags mit
 * fm1-base (device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"
#include "frost.h"

#define APP_NAME "FROST-1"
#define APP_SPLASH_RGB RGB(220, 228, 240)
#define APP_BLOCK 256u                   /* Frames je Audioblock: 5,8 ms bei 44,1 kHz */
#define APP_CANVAS_PX (240u * 96u)       /* die Zeichenfläche: Bänder zu 96 Zeilen */
#define FM1B_ERASE_SLICED 1              /* Speichern löscht den Flash in Fenstern von 1 ms: der Ton läuft weiter */
#ifdef APP_VERSION
#define FR_VERSION APP_VERSION
#else
#define FR_VERSION "1.0-DEV"
#endif

/* der Speicher: die Einstellungen, die Kalibrierung des Panels (der Plattform), die eigenen Riffs und Favoriten */
enum { OBJ_PROJ, OBJ_PANEL, OBJ_RIFFS, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u}
#define PROJ_MAGIC 0x3154524Fu           /* "ORT1" */
#define PROJ_FORMAT 7u                  /* 2: Stilprofile (Tonart je Stil, neue Rezepte); 3: Akkordfolge (P_PROG); 4: Generator (P_GEN);
                                           5: nur noch Generator v2 (ohne P_GEN, dieselben Werte wie 3);
                                           6: Mixer (Gitarre 2) und Vocals (Stimme, Tempo, Dichte, Text);
                                           7: Akzente, Auto pool, Out level, Click; Stimme nur noch Aus / Whisper */
#define RIFFS_MAGIC 0x31464952u          /* "RIF1" */
#define NFAV 8

typedef struct {
    uint32_t magic, format;
    int16_t par[P_NPARAMS];              /* der Stil, wie er jetzt spielt */
    int16_t slot[EN_NSTYLES][P_NPARAMS]; /* jeder Stil, wie man ihn verlassen hat */
    uint8_t pic_after;                   /* der Mood-Screen kommt nach: 0 nie, 1 10 s, 2 30 s, 3 1 min, 4 3 min */
    uint8_t leds;                        /* Lichter: 0 aus, 1 an */
    uint8_t rsv[14];
} project_t;

typedef struct {
    uint32_t seed;
    uint8_t style, used, rsv[2];         /* rsv[0] (0.9): die Songform (0: bis 0.8, alte Favoriten behalten ihre Form) */
} fav_t;
typedef struct {
    uint32_t magic;
    en_riff_t own[EN_NOWN];              /* 0..6: Riffs des entfernten Rekorders, unverändert; 7: fav_bank_t (seit 1.0) */
    fav_t fav[NFAV];
} riffs_t;
/* Was einen Song außer Seed, Stil und Songform bestimmt (1.0): die Werte, mit denen er gebaut ist, und seine Tonart. Ein
 * Favorit bringt sie beim Laden mit; tag passt zu Seed und Stil (0 oder falsch: ein Favorit bis 0.9.2, er lädt wie damals). */
typedef struct { uint8_t tag, chaos, lead, fills, scale, prog, tune_min, root, key_off, mask_lo, mask_hi; } fav_ext_t;
typedef struct { uint8_t mark, ver; fav_ext_t e[NFAV]; } fav_bank_t;
#define FAV_BANK_MARK 0xF5               /* (ein Riff hat hier 0, 2 oder 4 Takte) */
typedef char fav_bank_fits[sizeof(fav_bank_t) <= sizeof(en_riff_t) ? 1 : -1];
typedef struct { fav_t f; fav_ext_t x; } song_t;   /* ein Song, wie ihn Album und "Song zurück" merken */

extern project_t proj;
extern riffs_t riffs_store;

void project_defaults(void);
int project_load(void);
int project_save(void);
int riffs_save(void);
uint8_t song_tag(uint32_t seed, int style);
void fav_get(int slot, song_t *s);       /* ein Albumplatz mit seinen Werten (x.tag 0: keine) */
void fav_put(int slot, const song_t *s);
void project_apply(void);
void project_style(int st);              /* Stil wechseln: der jetzige wird gemerkt, der neue wie verlassen */
int style_step(int st, int dir);         /* der nächste wählbare Stil in Richtung dir (War ist abgeschaltet) */
void project_style_reset(void);          /* der Stil zurück zu seinem Rezept */
int global_par(int p);                   /* gilt für alle Stile (nicht je Stil gemerkt) */

void ui_init(void);
void ui_frame(void);
void ui_input_only(void);
void ui_say(const char *a, const char *b);

/* der Vertrag: die Plattform ruft diese */
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t gain_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
