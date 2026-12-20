/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 DoctorHobel (FROST-1) */
/* FROST-1 Generator v2: alle Musikwerte je Stil an EINER Stelle. Später ersetzen Daten aus Song-Analysen diese Werte
 * (siehe Projekt-Doku „Musik-Datenmodell“, Analyse-Vorlage). Gewichte sind relativ (0 = nie).
 *
 * Nur in frost.c eingebunden (nach den Rifftypen RK_ und den Riff-Fächern R_). Seit 0.5 der einzige Generator. */
#pragma once
#include <stdint.h>

/* Konturen der Oberstimme und der Melodien */
enum { CT_FALL, CT_WAVE, CT_PEND, CT_HOLD, CT_N };            /* fallend, Welle, Pendel, liegend */
/* Phrasenmuster eines Teils (bei 4 Riff-Durchläufen; bei 2: A A', bei 3: A A A') */
enum { PH_AAAB, PH_AABA, PH_AA1AA2, PH_N };
/* Varianten-Operatoren (B, A', A'') */
enum { OP_TURN, OP_CELL, OP_INV, OP_OCT, OP_HALF, OP_N };      /* Turnaround zur i, letzte Zelle, Oberstimme umkehren,
                                                                  Oktave, Rhythmus halbieren */
/* Übergänge an jeder Teilgrenze (im letzten Takt des Teils, Crash auf die Eins des nächsten) */
enum { TR_DIRECT, TR_FILL1, TR_FILLH, TR_STOP, TR_ROLL, TR_HALF, TR_FB, TR_N };
#define TR_NAMES {"direkt", "Fill 1 Takt", "Fill halber Takt", "Stopp", "Snare-Wirbel", "Halftime-Takt", "Feedback"}
/* Stopp (0.5.1): Band schlägt an und schweigt bis zur Eins; Länge der Pause: Achtel, Viertel, halber Takt */
enum { SL_8, SL_4, SL_HALF, SL_N };

typedef struct { int8_t ch[4]; uint8_t n, w; } stp_prog_t;    /* eine Kernfolge: Stufen (Halbtöne über der Tonart), Gewicht */
typedef struct { uint8_t type, bars, feel, riff, intens, lead, link, tmul; } stp_part_t;   /* bars 0: das Intro (intro_g);
                                                                                    lead: % von P_LEAD; link 1: setzt den Teil
                                                                                    davor mit demselben Riff fort (ein Bogen,
                                                                                    direkt); tmul: Tempo in % (0 = 100) */
typedef struct { uint8_t n; stp_part_t p[14]; } stp_form_t;

typedef struct {
    uint8_t cdur_w[3];              /* harmonischer Rhythmus: Akkorddauer 1, 2, 4 Takte */
    uint8_t rbars_w[3];             /* Rifflänge 2, 4, 8 Takte (wo die Folge es erlaubt; ein 2-Takt-Riff spielt je Durchlauf
                                       der Phrase zweimal, ein Durchlauf hat mindestens 4 Takte) */
    uint8_t nprog;
    const stp_prog_t *prog;         /* der Folgen-Vorrat für Auto: EINE Kernfolge je Song */
    uint8_t rel_w[3];               /* Riff C ist verwandt: Quarte höher, kleine Terz höher, zwei Akkorde getauscht */
    uint8_t rk[4], rk_alt[4], rk_alt_p[4];   /* Rifftyp je Fach A..D, Alternative und ihre Wahrscheinlichkeit (%) */
    uint8_t rrel[4];                /* 1: das Fach spielt die verwandte Folge (C) */
    uint8_t rmeter[4];              /* 0: Taktart des Songs, 1: die zweite, 2: immer 4/4, 3: eine andere als die des Songs */
    uint8_t rmin_cdur[4];           /* kürzeste Akkorddauer je Fach (Bridge: lang) */
    uint8_t phrase_w[PH_N];         /* Phrasenmuster (Chaos verschiebt zu A A' A A'') */
    uint8_t phr4_p;                 /* % der Hauptteile mit 8-Takt-Riff, die vier Durchläufe spielen (sonst zwei: A A') */
    uint8_t op_w[OP_N];             /* Varianten-Operatoren */
    uint8_t diss, diss_chaos;       /* Reibungstöne (kl. Sekunde, Tritonus) in % der schwachen Motivtöne; + bei Chaos 100 */
    uint8_t contour_w[CT_N];        /* Konturen */
    uint8_t trans_w[TR_N];          /* Übergänge */
    uint8_t nform;
    const stp_form_t *form;         /* Formvorlagen mit Intensität 1..5 */
    uint8_t blast_max;              /* höchstens so viel % der Takte mit Drums sind Blast */
    uint8_t intro_g[2];             /* das Intro: so viele Takte nur Gitarre (von, bis; gerade) */
    uint8_t lead_ring;              /* Lead: 1 klingende lange Töne, 0 Tremolo */
    /* 0.5 (Prüfung der 0.4-Demos gegen die Referenzen): je Song gewürfelt, Angaben in % der Songs */
    uint8_t bcon;                   /* B auf dem Kern: Akkordzyklus doppelt oder halb so lang wie in A (A bleibt vertraut,
                                       B wird eigenständig; wie die Demos 09 und 10) */
    uint8_t pre_thin;               /* die 2 Takte vor dem Höhepunkt ausgedünnt (Halftime, eine Gitarre), im Höhepunkt die
                                       rechte Gitarre in Terzen (Gegenstimme, gleicher Pegel) */
    uint8_t end_fade;               /* Schluss: die Drums bauen im letzten Höhepunkt stufenweise ab (4 Takte Halftime,
                                       2 ohne Drums), sonst endet der Blast direkt im Outro */
    uint8_t short3;                 /* ein Hauptteil mit drei statt vier Durchläufen (12 oder 24 Takte) */
    /* 0.5.1: der Stopp gezielt statt zufällig. Erlaubt nur vor einem anderen Riff (nie zwischen Wiederholungen desselben
     * Riffs, nie in einem Bogen), dreifach nach 32 und mehr Takten Blast; vor dem Höhepunkt eine eigene Regel (stop_cx).
     * Gitarren, Bass und Drums pausieren gemeinsam; Hall und Fläche klingen weiter. Achtel: ohne Schlag (Luftholen),
     * Viertel: mit Schlag, halber Takt: mit Schlag und Crash. */
    uint8_t stop_len[SL_N];         /* Länge der Pause: Gewichte Achtel, Viertel, halber Takt */
    uint8_t stop_len_cx[SL_N];      /* dasselbe vor dem Höhepunkt */
    uint8_t stop_cx;                /* % der Songs mit Stopp vor dem Höhepunkt (auch nach den ausgedünnten 2 Takten) */
    uint8_t stop_ring;              /* 1: die Gitarren klingen in der Pause aus; 0: hart abgedämpft (Raw, Dissonant) */
} style_tab_t;

/* Übergang je Intensitätssprung (nächster Teil minus dieser): <= -2, -1, 0, +1, >= +2. Wird mit trans_w multipliziert.
 * Analyse (FLAC, Kernauswahl 134 Songs): 69–83 % der Teilwechsel sind direkt, auch große Sprünge (Einsatz, Rücknahme);
 * Fills 6–16 % (im Mix eher unterschätzt), Stopps um 1 %. Darum ist „direkt“ in jeder Zeile möglich. */
static const uint8_t TR_AFF[5][TR_N] = {
    /*  direkt Fill1 FillH Stopp Wirbel Half Feedback */
    {3, 1, 1, 4, 0, 3, 1},
    {3, 1, 2, 3, 0, 3, 1},
    {3, 2, 4, 1, 1, 1, 1},
    {2, 3, 3, 2, 2, 1, 2},
    {2, 3, 1, 2, 4, 0, 3}};

/* ------------------------------------------------------------------ Raw / Second Wave (E Phrygisch, Moll-Zwang)
 * Nach dem Gitarren-Intro setzt die Band mit Blast ein; danach Skank, D-Beat, Halftime im Wechsel (Blast höchstens 50 %). */
static const stp_prog_t SP_RAW[] = {
    {{0, 10, 8, 1}, 4, 3},          /* i bVII bVI bII: bII als Spannung am Ende */
    {{0, 3, 10, 1}, 4, 2},          /* i bIII bVII bII */
    {{0, 1, 0, 0}, 2, 2},           /* i bII */
    {{0, 0, 8, 10}, 4, 3},          /* i i bVI bVII (ohne bII) */
    {{0, 8, 10, 0}, 3, 2},          /* i bVI bVII */
    {{0, 5, 8, 10}, 4, 2}};         /* i iv bVI bVII */
/* Formen nach der Analyse (Raw, 42 Songs): Median 9 Teile (7–12), Teile um 16–18 Takte, Riff meist 4 Takte × 4 Durchläufe.
 * A kehrt früh zurück (A B A, erste Rückkehr meist im 3. oder 4. Teil) und zwar unverändert; erst der dritte Einsatz
 * ändert eine Ebene (Lead am Höhepunkt). Lange Bögen als zwei verbundene 16er-Teile (link). Intensität meist 0 oder ±1. */
#define P_(t, b, f, r, i, l) {t, b, f, r, i, l, 0, 0}
#define LK(t, b, f, r, i, l) {t, b, f, r, i, l, 1, 0}
static const stp_form_t SF_RAW[] = {
    {11, {P_(PT_INTRO, 0, FE_NONE, R_A, 1, 0), P_(PT_A, 16, FE_BLAST, R_A, 4, 0), P_(PT_B, 16, FE_SKANK, R_B, 3, 0),
          P_(PT_A, 16, FE_BLAST, R_A, 4, 0), P_(PT_C, 16, FE_DBEAT, R_C, 3, 60), LK(PT_C, 16, FE_BLAST, R_C, 4, 60),
          P_(PT_BRIDGE, 8, FE_HALF, R_D, 2, 100), P_(PT_B, 16, FE_SKANK, R_B, 3, 0), P_(PT_A, 16, FE_BLAST, R_A, 4, 0),
          LK(PT_CLIMAX, 16, FE_BLAST, R_A, 5, 140), P_(PT_OUTRO, 4, FE_NONE, R_D, 1, 0)}},
    {12, {P_(PT_INTRO, 0, FE_NONE, R_A, 1, 0), P_(PT_A, 16, FE_BLAST, R_A, 4, 0), P_(PT_B, 16, FE_DBEAT, R_B, 3, 0),
          LK(PT_B, 16, FE_SKANK, R_B, 3, 0), P_(PT_A, 16, FE_BLAST, R_A, 4, 0), P_(PT_C, 16, FE_SKANK, R_C, 3, 60),
          P_(PT_BRIDGE, 8, FE_HALF, R_D, 2, 100), LK(PT_BRIDGE, 8, FE_NONE, R_D, 1, 80), P_(PT_A, 16, FE_DBEAT, R_A, 3, 0),
          P_(PT_C, 16, FE_BLAST, R_C, 4, 60), P_(PT_CLIMAX, 16, FE_BLAST, R_A, 5, 140), P_(PT_OUTRO, 4, FE_NONE, R_D, 1, 0)}},
    {10, {P_(PT_INTRO, 0, FE_NONE, R_A, 1, 0), P_(PT_A, 16, FE_BLAST, R_A, 4, 0), P_(PT_B, 16, FE_SKANK, R_B, 3, 0),
          P_(PT_A, 16, FE_BLAST, R_A, 4, 0), P_(PT_C, 16, FE_DBEAT, R_C, 3, 60), P_(PT_BRIDGE, 8, FE_HALF, R_D, 2, 100),
          P_(PT_B, 16, FE_SKANK, R_B, 3, 50), P_(PT_CLIMAX, 16, FE_BLAST, R_A, 5, 140), LK(PT_CLIMAX, 16, FE_BLAST, R_A, 5, 140),
          P_(PT_OUTRO, 4, FE_NONE, R_D, 1, 0)}}};

/* ------------------------------------------------------------------ Atmospheric (D Äolisch, Dur-VI/III/VII) */
static const stp_prog_t SP_ATMO[] = {
    {{0, 8, 3, 10}, 4, 3},          /* i VI III VII: episch */
    {{0, 10, 8, 10}, 4, 2},         /* i VII VI VII */
    {{0, 3, 10, 5}, 4, 2},          /* i III VII iv */
    {{0, 8, 5, 10}, 4, 2},          /* i VI iv VII */
    {{0, 8, 0, 0}, 2, 2},           /* i VI */
    {{0, 10, 0, 0}, 2, 1},          /* i VII */
    {{0, 3, 10, 0}, 3, 1}};         /* i III VII */
/* Formen nach der Analyse (Atmospheric, 39 Songs): Median 12 Teile (11–14), Teile um 16 Takte (8–32), Riff meist 4, oft 8 Takte.
 * Zwei 16er-Teile mit demselben Riff als Bogen, nur das Drum-Feel wechselt. Absenkung (Bridge ohne Drums) abrupt,
 * Steigerung stufenweise. */
static const stp_form_t SF_ATMO[] = {
    {11, {P_(PT_INTRO, 0, FE_NONE, R_D, 1, 0), P_(PT_A, 16, FE_HALF, R_A, 3, 0), LK(PT_A, 16, FE_BLAST, R_A, 4, 40),
          P_(PT_C, 16, FE_BLAST, R_C, 4, 100), P_(PT_B, 16, FE_HALF, R_B, 3, 50), P_(PT_A, 16, FE_BLAST, R_A, 4, 0),
          P_(PT_BRIDGE, 16, FE_NONE, R_D, 1, 80), P_(PT_C, 16, FE_HALF, R_C, 3, 100), LK(PT_C, 16, FE_BLAST, R_C, 4, 100),
          LK(PT_CLIMAX, 16, FE_BLAST, R_C, 5, 120), P_(PT_OUTRO, 8, FE_NONE, R_D, 1, 0)}},
    {12, {P_(PT_INTRO, 0, FE_NONE, R_D, 1, 0), P_(PT_A, 16, FE_MID, R_A, 2, 0), LK(PT_A, 16, FE_DOUBLE, R_A, 3, 0),
          P_(PT_B, 16, FE_BLAST, R_B, 4, 50), P_(PT_BRIDGE, 8, FE_NONE, R_D, 1, 80), P_(PT_C, 16, FE_MID, R_C, 3, 100),
          P_(PT_A, 16, FE_DOUBLE, R_A, 3, 0), P_(PT_C, 16, FE_BLAST, R_C, 4, 100), P_(PT_B, 16, FE_HALF, R_B, 3, 50),
          P_(PT_CLIMAX, 16, FE_BLAST, R_A, 5, 120), LK(PT_CLIMAX, 16, FE_BLAST, R_A, 5, 120), P_(PT_OUTRO, 8, FE_NONE, R_D, 1, 0)}},
    {10, {P_(PT_INTRO, 0, FE_NONE, R_D, 1, 0), P_(PT_A, 16, FE_BLAST, R_A, 4, 40), P_(PT_C, 16, FE_BLAST, R_C, 4, 100),
          P_(PT_B, 16, FE_HALF, R_B, 3, 50), P_(PT_A, 16, FE_BLAST, R_A, 4, 0), P_(PT_BRIDGE, 16, FE_NONE, R_D, 1, 80),
          P_(PT_B, 16, FE_HALF, R_B, 2, 50), LK(PT_B, 16, FE_MID, R_B, 3, 50), P_(PT_CLIMAX, 16, FE_BLAST, R_C, 5, 120),
          P_(PT_OUTRO, 8, FE_NONE, R_D, 1, 0)}}};

/* ------------------------------------------------------------------ Depressive / DSBM (A Äolisch, langsam)
 * Keine Analyse-Daten: die allgemeinen Regeln (9–13 Teile, meist direkt, Intensität in kleinen Schritten, A kehrt früh
 * unverändert zurück, Bögen). Arpeggien statt Tremolo, lange Akkorde, kein Blast; Teile kurz, weil das Tempo langsam ist. */
static const stp_prog_t SP_DSBM[] = {
    {{0, 8, 3, 10}, 4, 3},          /* i VI III VII */
    {{0, 7, 8, 5}, 4, 2},           /* i v VI iv: schwer */
    {{0, 8, 0, 0}, 2, 3},           /* i VI */
    {{0, 5, 0, 0}, 2, 2},           /* i iv */
    {{0, 3, 8, 10}, 4, 2},          /* i III VI VII */
    {{0, 8, 5, 3}, 4, 2}};          /* i VI iv III */
static const stp_form_t SF_DSBM[] = {
    {11, {P_(PT_INTRO, 0, FE_NONE, R_A, 1, 0), P_(PT_A, 16, FE_MID, R_A, 2, 0), P_(PT_B, 8, FE_HALF, R_B, 2, 0),
          P_(PT_A, 16, FE_MID, R_A, 3, 0), P_(PT_C, 8, FE_MID, R_C, 3, 60), LK(PT_C, 8, FE_DOUBLE, R_C, 4, 60),
          P_(PT_BRIDGE, 8, FE_NONE, R_D, 1, 80), P_(PT_B, 8, FE_HALF, R_B, 2, 50), P_(PT_A, 16, FE_MID, R_A, 3, 60),
          P_(PT_CLIMAX, 16, FE_DOUBLE, R_C, 4, 100), P_(PT_OUTRO, 8, FE_NONE, R_A, 1, 0)}},
    {10, {P_(PT_INTRO, 0, FE_NONE, R_A, 1, 0), P_(PT_A, 16, FE_HALF, R_A, 2, 0), P_(PT_B, 16, FE_MID, R_B, 3, 0),
          P_(PT_A, 16, FE_HALF, R_A, 2, 0), P_(PT_BRIDGE, 8, FE_NONE, R_D, 1, 80), P_(PT_C, 8, FE_MID, R_C, 2, 60),
          LK(PT_C, 8, FE_DOUBLE, R_C, 3, 60), P_(PT_B, 16, FE_MID, R_B, 3, 60), P_(PT_CLIMAX, 16, FE_DOUBLE, R_A, 4, 100),
          P_(PT_OUTRO, 8, FE_NONE, R_A, 1, 0)}}};

/* ------------------------------------------------------------------ Symphonic (D harmonisch Moll, Dur-Dominante)
 * Analyse (Symphonic): Median 11 Teile, Teile um 16 Takte, Riffs oft 2 oder 4 Takte (ein Akkord je Takt), A und B als Paar
 * wiederholt, A nach der Bridge als Schlussziel (Höhepunkt auf A). A: Neoklassik über Double-Bass, B: Tremolo über Blast. */
static const stp_prog_t SP_SYMPH[] = {
    {{0, 7, 0, 0}, 2, 3},           /* i V */
    {{0, 8, 2, 7}, 4, 3},           /* i VI ii° V */
    {{0, 5, 7, 0}, 3, 3},           /* i iv V */
    {{0, 8, 5, 7}, 4, 2},           /* i VI iv V */
    {{0, 11, 0, 7}, 4, 2},          /* i vii° i V */
    {{0, 1, 7, 0}, 3, 1}};          /* i bII V (neapolitanisch) */
static const stp_form_t SF_SYMPH[] = {
    {11, {P_(PT_INTRO, 0, FE_NONE, R_D, 1, 0), P_(PT_A, 16, FE_DOUBLE, R_A, 3, 0), P_(PT_B, 16, FE_BLAST, R_B, 4, 0),
          P_(PT_A, 16, FE_DOUBLE, R_A, 3, 0), P_(PT_B, 16, FE_BLAST, R_B, 4, 0), P_(PT_C, 16, FE_SKANK, R_C, 3, 50),
          LK(PT_C, 16, FE_BLAST, R_C, 4, 50), P_(PT_BRIDGE, 16, FE_HALF, R_D, 2, 80), P_(PT_A, 16, FE_DOUBLE, R_A, 4, 0),
          LK(PT_CLIMAX, 16, FE_BLAST, R_A, 5, 100), P_(PT_OUTRO, 8, FE_NONE, R_D, 1, 0)}},
    {12, {P_(PT_INTRO, 0, FE_NONE, R_D, 1, 0), P_(PT_A, 16, FE_SKANK, R_A, 3, 0), LK(PT_A, 16, FE_DOUBLE, R_A, 4, 0),
          P_(PT_B, 16, FE_BLAST, R_B, 4, 0), P_(PT_A, 16, FE_DOUBLE, R_A, 4, 0), P_(PT_B, 16, FE_BLAST, R_B, 4, 40),
          P_(PT_BRIDGE, 8, FE_HALF, R_D, 2, 80), LK(PT_BRIDGE, 8, FE_NONE, R_D, 1, 80), P_(PT_C, 16, FE_SKANK, R_C, 2, 50),
          P_(PT_A, 16, FE_BLAST, R_A, 4, 0), LK(PT_CLIMAX, 16, FE_BLAST, R_A, 5, 100), P_(PT_OUTRO, 8, FE_NONE, R_D, 1, 0)}}};

/* ------------------------------------------------------------------ Blackgaze (F# Dur, maj7/add9)
 * Keine Analyse-Daten: die allgemeinen Regeln. Lange Bögen, Höhepunkt als verbundener Doppelteil. */
static const stp_prog_t SP_GAZE[] = {
    {{0, 7, 9, 5}, 4, 3},           /* I V vi IV */
    {{0, 4, 9, 5}, 4, 2},           /* I iii vi IV */
    {{0, 9, 5, 7}, 4, 2},           /* I vi IV V */
    {{0, 2, 9, 5}, 4, 2},           /* I II vi IV (lydisch) */
    {{0, 5, 0, 0}, 2, 2},           /* I IV */
    {{0, 9, 5, 0}, 3, 1}};          /* I vi IV */
static const stp_form_t SF_GAZE[] = {
    {12, {P_(PT_INTRO, 0, FE_NONE, R_B, 1, 0), P_(PT_A, 16, FE_DOUBLE, R_A, 2, 0), LK(PT_A, 16, FE_BLAST, R_A, 3, 40),
          P_(PT_B, 16, FE_HALF, R_B, 3, 60), P_(PT_A, 16, FE_HALF, R_A, 2, 0), P_(PT_C, 16, FE_DOUBLE, R_C, 3, 0),
          P_(PT_BRIDGE, 16, FE_HALF, R_D, 2, 80), P_(PT_B, 16, FE_HALF, R_B, 3, 60), P_(PT_C, 16, FE_DOUBLE, R_C, 4, 0),
          P_(PT_CLIMAX, 16, FE_BLAST, R_A, 5, 100), LK(PT_CLIMAX, 16, FE_BLAST, R_A, 5, 100), P_(PT_OUTRO, 8, FE_NONE, R_B, 1, 0)}},
    {10, {P_(PT_INTRO, 0, FE_NONE, R_B, 1, 0), P_(PT_A, 16, FE_DOUBLE, R_A, 3, 40), P_(PT_B, 16, FE_HALF, R_B, 2, 60),
          P_(PT_A, 16, FE_BLAST, R_A, 3, 40), P_(PT_BRIDGE, 16, FE_NONE, R_D, 1, 80), P_(PT_C, 16, FE_HALF, R_C, 2, 0),
          LK(PT_C, 16, FE_DOUBLE, R_C, 3, 0), P_(PT_B, 16, FE_DOUBLE, R_B, 4, 60), P_(PT_CLIMAX, 16, FE_BLAST, R_A, 5, 100),
          P_(PT_OUTRO, 8, FE_NONE, R_B, 1, 0)}}};

/* ------------------------------------------------------------------ Dissonant / Orthodox (H, Tritonus-Achse, ungerade)
 * Keine Analyse-Daten: die allgemeinen Regeln. Zellen aus kleiner Sekunde und Tritonus als Motiv über der Achse, B in
 * einer anderen Taktart, Tempowechsel zwischen den Teilen (tmul). Reibung ist hier gewollt (auch auf schweren Zählzeiten). */
#define PT(t, b, f, r, i, l, tm) {t, b, f, r, i, l, 0, tm}
#define LT(t, b, f, r, i, l, tm) {t, b, f, r, i, l, 1, tm}
static const stp_prog_t SP_ORTHO[] = {
    {{0, 6, 1, 7}, 4, 3},           /* Tritonus-Achse */
    {{0, 1, 6, 5}, 4, 2},
    {{0, 3, 6, 9}, 4, 2},           /* verminderte Achse */
    {{0, 11, 6, 5}, 4, 2},
    {{0, 6, 0, 0}, 2, 3},           /* i bV */
    {{0, 1, 0, 0}, 2, 2}};          /* i bII */
static const stp_form_t SF_ORTHO[] = {
    {11, {PT(PT_INTRO, 0, FE_NONE, R_D, 1, 0, 100), PT(PT_A, 16, FE_BLAST, R_A, 4, 50, 100), PT(PT_B, 8, FE_MID, R_B, 3, 0, 75),
          PT(PT_A, 16, FE_BLAST, R_A, 4, 50, 100), LT(PT_A, 16, FE_DOUBLE, R_A, 4, 0, 100), PT(PT_C, 16, FE_DOUBLE, R_C, 3, 0, 115),
          PT(PT_B, 8, FE_MID, R_B, 3, 0, 75), PT(PT_BRIDGE, 8, FE_HALF, R_D, 2, 0, 70), PT(PT_A, 16, FE_BLAST, R_A, 4, 50, 100),
          PT(PT_CLIMAX, 16, FE_BLAST, R_A, 5, 100, 105), PT(PT_OUTRO, 4, FE_NONE, R_D, 1, 0, 100)}},
    {12, {PT(PT_INTRO, 0, FE_NONE, R_D, 1, 0, 100), PT(PT_A, 16, FE_DOUBLE, R_A, 3, 0, 100), LT(PT_A, 16, FE_BLAST, R_A, 4, 50, 100),
          PT(PT_B, 8, FE_MID, R_B, 3, 0, 75), PT(PT_A, 16, FE_DOUBLE, R_A, 3, 0, 100), PT(PT_C, 16, FE_BLAST, R_C, 4, 0, 115),
          PT(PT_B, 8, FE_MID, R_B, 3, 0, 75), PT(PT_BRIDGE, 8, FE_HALF, R_D, 2, 0, 70), LT(PT_BRIDGE, 8, FE_NONE, R_D, 1, 0, 70),
          PT(PT_C, 16, FE_DOUBLE, R_C, 3, 0, 115), PT(PT_CLIMAX, 16, FE_BLAST, R_A, 5, 100, 105), PT(PT_OUTRO, 4, FE_NONE, R_D, 1, 0, 100)}}};
#undef PT
#undef LT

/* ------------------------------------------------------------------ Nachtwache (A Dorisch, Dungeon Synth, ohne Drums)
 * Keine Analyse-Daten: die allgemeinen Regeln. Nur direkte Übergänge (es gibt keine Drums), die Glocke spielt die Lead-Linie. */
static const stp_prog_t SP_NIGHT[] = {
    {{0, 10, 0, 0}, 2, 3},          /* i VII */
    {{0, 3, 10, 0}, 3, 2},          /* i III VII */
    {{0, 5, 10, 0}, 3, 2},          /* i IV VII (dorisch) */
    {{0, 5, 0, 0}, 2, 2},           /* i IV */
    {{0, 10, 5, 0}, 3, 1}};         /* i VII IV */
static const stp_form_t SF_NIGHT[] = {
    {10, {P_(PT_INTRO, 0, FE_NONE, R_D, 1, 0), P_(PT_A, 8, FE_NONE, R_A, 2, 100), P_(PT_B, 8, FE_NONE, R_B, 2, 100),
          P_(PT_A, 8, FE_NONE, R_A, 2, 100), P_(PT_BRIDGE, 8, FE_NONE, R_C, 1, 80), P_(PT_B, 8, FE_NONE, R_B, 2, 100),
          LK(PT_B, 8, FE_NONE, R_B, 2, 100), P_(PT_A, 8, FE_NONE, R_A, 2, 100), LK(PT_CLIMAX, 8, FE_NONE, R_A, 3, 100),
          P_(PT_OUTRO, 8, FE_NONE, R_D, 1, 0)}},
    {11, {P_(PT_INTRO, 0, FE_NONE, R_D, 1, 0), P_(PT_A, 8, FE_NONE, R_A, 2, 100), LK(PT_A, 8, FE_NONE, R_A, 2, 100),
          P_(PT_B, 8, FE_NONE, R_B, 2, 100), P_(PT_A, 8, FE_NONE, R_A, 2, 100), P_(PT_BRIDGE, 8, FE_NONE, R_C, 1, 80),
          P_(PT_C, 8, FE_NONE, R_C, 2, 0), P_(PT_B, 8, FE_NONE, R_B, 2, 100), P_(PT_A, 8, FE_NONE, R_A, 2, 100),
          LK(PT_CLIMAX, 8, FE_NONE, R_A, 3, 100), P_(PT_OUTRO, 8, FE_NONE, R_D, 1, 0)}}};
#undef P_
#undef LK

/* Werte aus der Analyse (v2.1): Rifflänge 4 : 8 Takte (Raw 20 : 7, Atmo 24 : 9 Fundstellen), Übergänge (direkt zuerst) */
#ifndef RAW_RB4
#define RAW_RB4 7
#define RAW_RB8 3
#define RAW_PH4 30
#define RAW_TR {12, 2, 3, 1, 1, 1, 1}
#define ATMO_RB4 5
#define ATMO_RB8 5
#define ATMO_PH4 100                    /* 0.5: 6/8-Takte sind kurz (1,1 s bei 165): Hauptteile mit 8-Takt-Riff spielen
                                           vier Durchläufe (32 Takte, so lang wie 24 in 4/4); echte Länge im Median 5,2 min */
#define ATMO_TR {27, 9, 9, 1, 6, 3, 6}             /* 0.5.1: dreifach, damit der Stopp selten kommt */
#endif
/* ------------------------------------------------------------------ die Stile (Reihenfolge wie ST_...) */
static const style_tab_t STAB[EN_NSTYLES] = {
    /* Raw: meist 2 Takte je Akkord, bII etwa in der Hälfte der Folgen, wenig Reibung, höchstens die Hälfte Blast */
    {{1, 7, 2}, {0, RAW_RB4, RAW_RB8}, sizeof SP_RAW / sizeof SP_RAW[0], SP_RAW, {3, 2, 3},
     {RK_CHORD, RK_PEDAL, RK_CHORD, RK_OPEN}, {RK_CHORD, RK_PEDAL, RK_MELODY, RK_OPEN}, {0, 0, 50, 0},
     {0, 0, 1, 0}, {0, 0, 0, 0}, {1, 1, 1, 2},
     {4, 3, 3}, RAW_PH4, {3, 3, 2, 2, 2}, 11, 8, {4, 2, 3, 2}, RAW_TR,
     sizeof SF_RAW / sizeof SF_RAW[0], SF_RAW, 50, {2, 4}, 0, 70, 70, 40, 40,
     {65, 30, 5}, {35, 45, 20}, 25, 0},
    /* Atmospheric: lange Akkorde, lange Riffs, Volksweise über der verwandten Folge, klingende Lead */
    {{1, 5, 3}, {0, ATMO_RB4, ATMO_RB8}, sizeof SP_ATMO / sizeof SP_ATMO[0], SP_ATMO, {2, 1, 3},
     {RK_CHORD, RK_PEDAL, RK_FOLK, RK_ARP}, {RK_CHORD, RK_PEDAL, RK_FOLK, RK_ARP}, {0, 0, 0, 0},
     {0, 0, 1, 0}, {0, 0, 1, 1}, {1, 1, 1, 2},
     {3, 2, 4}, ATMO_PH4, {3, 3, 2, 3, 1}, 5, 5, {2, 4, 1, 2}, ATMO_TR,
     sizeof SF_ATMO / sizeof SF_ATMO[0], SF_ATMO, 100, {4, 4}, 1, 70, 70, 60, 40,
     {55, 30, 15}, {30, 40, 30}, 15, 1},
    /* DSBM: lange Akkorde, Arpeggien, Melodie, kein Blast, klingende Lead, fallende und liegende Linien */
    {{0, 4, 5}, {0, 5, 5}, sizeof SP_DSBM / sizeof SP_DSBM[0], SP_DSBM, {2, 1, 3},
     {RK_ARP, RK_MELODY, RK_CHORD, RK_OPEN}, {RK_ARP, RK_MELODY, RK_CHORD, RK_OPEN}, {0, 0, 0, 0},
     {0, 0, 1, 0}, {0, 0, 1, 1}, {1, 1, 1, 2},
     {3, 3, 2}, 40, {3, 2, 2, 3, 2}, 6, 4, {4, 1, 1, 3}, {14, 1, 1, 1, 1, 2, 1},
     sizeof SF_DSBM / sizeof SF_DSBM[0], SF_DSBM, 0, {2, 4}, 1, 50, 50, 60, 30,
     {45, 35, 20}, {25, 40, 35}, 20, 1},
    /* Symphonic: ein Akkord je Takt, Riffs 2 oder 4 Takte, neoklassische Arpeggien als Hauptriff (A), Akkord-Tremolo (B),
     * Pedalton über der verwandten Folge */
    {{6, 3, 1}, {4, 5, 1}, sizeof SP_SYMPH / sizeof SP_SYMPH[0], SP_SYMPH, {2, 1, 3},
     {RK_NEO, RK_CHORD, RK_PEDAL, RK_OPEN}, {RK_NEO, RK_CHORD, RK_PEDAL, RK_OPEN}, {0, 0, 0, 0},
     {0, 0, 1, 0}, {0, 0, 1, 1}, {1, 1, 1, 2},
     {3, 3, 3}, 30, {3, 3, 2, 3, 1}, 3, 3, {2, 4, 2, 1}, {10, 3, 2, 1, 2, 1, 1},
     sizeof SF_SYMPH / sizeof SF_SYMPH[0], SF_SYMPH, 100, {2, 4}, 0, 50, 70, 40, 40,
     {55, 30, 15}, {10, 30, 60}, 40, 1},
    /* Blackgaze: Dur, lange Bögen, Arpeggio (B), Melodie über der verwandten Folge (C), klingende Lead */
    {{1, 5, 4}, {0, 4, 6}, sizeof SP_GAZE / sizeof SP_GAZE[0], SP_GAZE, {2, 1, 3},
     {RK_CHORD, RK_ARP, RK_MELODY, RK_OPEN}, {RK_CHORD, RK_ARP, RK_MELODY, RK_OPEN}, {0, 0, 0, 0},
     {0, 0, 1, 0}, {0, 0, 1, 0}, {1, 1, 1, 2},
     {3, 2, 3}, 50, {3, 3, 2, 3, 1}, 3, 3, {1, 4, 2, 3}, {16, 3, 2, 1, 3, 1, 2},
     sizeof SF_GAZE / sizeof SF_GAZE[0], SF_GAZE, 100, {4, 4}, 1, 60, 60, 60, 30,
     {55, 30, 15}, {25, 40, 35}, 20, 1},
    /* Dissonant: Zellen auf der Tritonus-Achse (A, B in anderer Taktart), Akkord-Riff in 4/4 (C), viel Reibung, Stopps */
    {{6, 3, 1}, {4, 5, 1}, sizeof SP_ORTHO / sizeof SP_ORTHO[0], SP_ORTHO, {2, 1, 3},
     {RK_DISSO, RK_DISSO, RK_CHORD, RK_OPEN}, {RK_DISSO, RK_DISSO, RK_CHORD, RK_OPEN}, {0, 0, 0, 0},
     {0, 1, 0, 0}, {0, 3, 2, 2}, {1, 1, 1, 2},
     {3, 4, 3}, 40, {2, 4, 3, 2, 2}, 40, 10, {2, 2, 3, 1}, {15, 2, 3, 2, 1, 2, 2},
     sizeof SF_ORTHO / sizeof SF_ORTHO[0], SF_ORTHO, 100, {2, 2}, 0, 0, 50, 30, 50,
     {55, 30, 15}, {30, 40, 30}, 30, 0},
    /* War: abgeschaltet (nicht wählbar); falls doch gespielt: wie Raw */
    {{1, 7, 2}, {0, RAW_RB4, RAW_RB8}, sizeof SP_RAW / sizeof SP_RAW[0], SP_RAW, {3, 2, 3},
     {RK_CHORD, RK_PEDAL, RK_CHORD, RK_OPEN}, {RK_CHORD, RK_PEDAL, RK_MELODY, RK_OPEN}, {0, 0, 50, 0},
     {0, 0, 1, 0}, {0, 0, 0, 0}, {1, 1, 1, 2},
     {4, 3, 3}, RAW_PH4, {3, 3, 2, 2, 2}, 11, 8, {4, 2, 3, 2}, RAW_TR,
     sizeof SF_RAW / sizeof SF_RAW[0], SF_RAW, 50, {2, 4}, 0, 70, 70, 40, 40,
     {65, 30, 5}, {35, 45, 20}, 25, 0},
    /* Nachtwache: ohne Drums, nur direkt, Arpeggio (A), Volksweise über dem Bordun der verwandten Folge (B), offen (C, D) */
    {{0, 3, 6}, {0, 4, 6}, sizeof SP_NIGHT / sizeof SP_NIGHT[0], SP_NIGHT, {2, 1, 3},
     {RK_ARP, RK_FOLK, RK_OPEN, RK_OPEN}, {RK_ARP, RK_FOLK, RK_OPEN, RK_OPEN}, {0, 0, 0, 0},
     {0, 1, 0, 0}, {0, 0, 1, 0}, {1, 1, 2, 2},
     {4, 3, 2}, 50, {3, 2, 2, 3, 0}, 2, 2, {2, 3, 2, 3}, {1, 0, 0, 0, 0, 0, 0},
     sizeof SF_NIGHT / sizeof SF_NIGHT[0], SF_NIGHT, 100, {4, 4}, 1, 0, 0, 0, 30,
     {0, 0, 0}, {0, 0, 0}, 0, 1}};

/* ------------------------------------------------------------------ Gesang (Effekte Scream, Growl, Whisper)
 * Phrasen als Silbenlängen in 16teln, negativ: Pause (Atem), 0: Ende der Phrase. Nach jeder Phrase wird neu gewählt.
 * Stimmen: 0 Schrei, 1 Growl, 2 Flüstern. */
static const int8_t VOX_RHY[3][6][10] = {
    /* Schrei: lang gehaltene Schreie und rhythmische Phrasen auf den Achteln des Riffs */
    {{8, 8, -8, 0}, {16, -8, 0}, {12, 4, -16, 0}, {2, 2, 2, 2, 4, 4, -8, 0}, {4, 4, 4, 4, 8, -8, 0}, {2, 2, 4, 2, 2, 12, -8, 0}},
    /* Growl: kürzer, auf den Vierteln */
    {{4, 4, 8, -8, 0}, {8, 8, -16, 0}, {2, 2, 2, 2, 8, -8, 0}, {6, 2, 8, -8, 0}, {4, 4, 4, 4, -16, 0}, {12, 4, -8, 0}},
    /* Flüstern: kurze Silben, unregelmäßig wie gesprochen */
    {{1, 1, 2, 1, 1, 2, -4, 0}, {2, 1, 1, 2, 2, -6, 0}, {1, 2, 1, 2, 4, -8, 0}, {1, 1, 1, 1, 2, 2, -4, 0}, {2, 2, 1, 1, 4, -6, 0},
     {3, 1, 2, 2, -8, 0}}};
/* Vokale je Stimme (Gewichte a e i o u ä) und Konsonanten am Silbenanfang (Gewichte keiner h s sch f t k) */
static const uint8_t VOX_VW[3][6] = {{4, 3, 1, 1, 0, 5}, {2, 0, 0, 5, 4, 1}, {3, 3, 2, 2, 2, 1}};
static const uint8_t VOX_CW[3][7] = {{6, 2, 0, 1, 0, 1, 1}, {5, 3, 0, 0, 0, 1, 2}, {2, 3, 3, 2, 2, 2, 2}};
/* Tonhöhe je Silbe (Halbtöne über der Lage der Stimme), Ansatz von unten, Fall auf der letzten langen Silbe */
static const int8_t VOX_PITCH[3][4] = {{0, 2, 1, -2}, {0, 0, -1, 1}, {0, 0, 0, 0}};
static const int8_t VOX_SCOOP[3] = {-2, -1, 0}, VOX_FALL[3] = {-5, -3, 0};
/* Wo Auto-FX die Stimmen einsetzt: Teiltypen (Bit je PT_), Intensität von..bis, Länge in Takten. Sie beginnen auf der
 * Eins. Schrei und Growl in den lauten Hauptteilen, Flüstern in den ruhigeren Stellen, der Chor in Intro, C, Bridge,
 * Höhepunkt und Outro. Passt der Teil gerade nicht, wartet die Stimme bis zu 30 s auf einen passenden. Von Hand gehen alle Effekte immer. */
typedef struct { uint8_t fx, types, imin, imax, bars; } vox_place_t;
#define PTB(t) (1u << (t))
static const vox_place_t VOX_PLACE[] = {
    {FX_GROWL, PTB(PT_A) | PTB(PT_B) | PTB(PT_C), 3, 5, 4},
    {FX_WHISPER, PTB(PT_INTRO) | PTB(PT_B) | PTB(PT_C) | PTB(PT_BRIDGE) | PTB(PT_OUTRO), 0, 3, 4},
    {FX_CHOIR, PTB(PT_INTRO) | PTB(PT_C) | PTB(PT_BRIDGE) | PTB(PT_CLIMAX) | PTB(PT_OUTRO), 0, 5, 4}};

/* Gitarrenklang und Akzente (0.8, Hörtest und Übergabe vom 20.12.): zwei getrennte Einstellungen je Stil.
 *   ST_BODY       Körper (Tiefmitten) beim Tremolo, in Zehnteln: 0 wie bis 0.7 (A), 10 moderat (B), 20 deutlich (C) (BODY in frost.c)
 *   ST_BODY_HOLD  Körper bei gehaltenen Akkorden, Arpeggien und im Outro (dort baut sich der Grundton um 220 Hz auf);
 *                 Zwischenwerte mischen die Nachbarstufen: 5 = AB (0.9: Symphonic und Blackgaze, Hörurteil 20.12.)
 *   (Akzenttiefe: seit 0.9 der Regler Accents, P_ACCENT im Rezept: On 60 % = Stufe B des Hörtests, Light 30 %, Off)
 *   ST_ACCGRP     versetzte Gruppen (3+3+2 / 3+3+3+3+4): 0 aus, 1 sparsam (alle 16 Takte), 2 erlaubt (alle 8 Takte)
 * Reihenfolge: Raw, Atmo, DSBM, Symph, Gaze, Dissonant, War (aus), Nightwatch */
static const uint8_t ST_BODY[EN_NSTYLES]      = {20, 10, 10, 10, 10, 20, 0, 0};
static const uint8_t ST_BODY_HOLD[EN_NSTYLES] = {10, 10, 10, 5, 5, 10, 0, 0};
static const uint8_t ST_ACCGRP[EN_NSTYLES]    = {1, 0, 0, 1, 0, 2, 0, 0};
