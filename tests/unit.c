/* SPDX-License-Identifier: MPL-2.0 */
/* FROST-1: Einzeltests der Engine, die im dichten Mix schwer messbar sind (Tonhöhe, Noten der Effekte).
 *   cc -O2 -DEN_HOST -Iapp/dsp -Ibase/include -o unit tests/unit.c -lm && ./unit */
#include <string.h>
#include <time.h>
#include <stdlib.h>
#include "../app/dsp/frost.c"
#include <stdio.h>
#include <math.h>
static int fails;
static void check(int ok, const char *what) { printf("%s %s\n", ok ? "OK  " : "FAIL", what); if (!ok) fails++; }
static float pitch_of(float mul)
{
    static float buf[KSN];
    ks_t s; int i;
    for (i = 0; i < (int)sizeof s; i++) ((char *)&s)[i] = 0;
    s.buf = buf; for (i = 0; i < KSN; i++) buf[i] = 0;
    s.bright = 0.55f; s.apa = 0.25f; s.loss = 0.999f; ks_note(&s, 40.0f, 0.0f); noise_init(); ks_pick(&s, 1.0f, 0.0f, 0.5f, 0.0f, 0u, 0u);
    dive_mul = mul;
    static float y[44100]; for (i = 0; i < 44100; i++) y[i] = ks_tick(&s);
    int best = 100; double bv = -1e30;
    for (int L = 100; L < 2000; L++) { double acc = 0; for (i = 20000; i < 30000; i++) acc += y[i] * y[i + L]; if (acc > bv) { bv = acc; best = L; } }
    dive_mul = 1.0f;
    return 44100.0f / (float)best;
}
/* ------------------------------------------------------------ Musiktheorie je Stil */
static void style_set(int st) { int16_t q[P_NPARAMS]; int i; en_style_recipe(st, q); for (i = 0; i < P_NPARAMS; i++) en_set(i, q[i]); }
static int quality(int r) { return en_chord_quality(r); }   /* 0 Moll, 1 Dur, 2 vermindert */
static void theory_tests(void)
{
    char t[128];
    int st, sd, i, s, k;
    /* Taktarten: welche je Stil vorkommen (über 40 Seeds) */
    int meters[EN_NSTYLES][4] = {{0}};
    int kinds[EN_NSTYLES][16] = {{0}};
    int blastparts[EN_NSTYLES] = {0}, feelparts[EN_NSTYLES] = {0}, bars[EN_NSTYLES] = {0}, tvar[EN_NSTYLES] = {0};
    for (st = 0; st < EN_NSTYLES; st++) {
        style_set(st);
        for (sd = 1; sd <= 40; sd++) {
            compose((uint32_t)sd * 7919u);
            for (i = 0; i < R_N; i++) { meters[st][riffs[i].meter & 3]++; kinds[st][riffs[i].kind & 15]++; }
            for (i = 0; i < nparts; i++) {
                bars[st] += parts[i].bars;
                if (parts[i].feel == FE_BLAST) blastparts[st]++;
                if (parts[i].feel != FE_NONE) feelparts[st]++;
                if (parts[i].tmul != 100) tvar[st]++;
            }
        }
    }
    check(meters[ST_RAW][1] + meters[ST_RAW][2] + meters[ST_RAW][3] == 0, "Raw: immer 4/4");
    check(meters[ST_ATMO][2] > 0, "Atmo: auch 6/8 (Folk)");
    check(meters[ST_DSBM][1] > 0 && meters[ST_DSBM][2] > 0, "DSBM: auch 3/4 und 6/8");
    check(meters[ST_ORTHO][3] > 0, "Dissonant: auch 7/8");
    check(meters[ST_NIGHT][1] > 0, "Nachtwache: auch 3/4");
    check(kinds[ST_DSBM][RK_ARP] >= 40, "DSBM: Arpeggien in jedem Song");
    check(kinds[ST_GAZE][RK_ARP] >= 40, "Blackgaze: Arpeggien in jedem Song");
    check(kinds[ST_NIGHT][RK_ARP] >= 40 && kinds[ST_NIGHT][RK_FOLK] >= 40, "Nachtwache: Arpeggio und Volksweise");
    check(kinds[ST_ORTHO][RK_DISSO] >= 80, "Dissonant: dissonante Zellen");
    check(kinds[ST_ATMO][RK_FOLK] >= 40, "Atmo: Volksweise ueber Bordun");
    check(kinds[ST_SYMPH][RK_NEO] >= 40, "Symph: neoklassische Arpeggien");
    check(blastparts[ST_DSBM] == 0, "DSBM: kein Blast");
    check(feelparts[ST_NIGHT] == 0, "Nachtwache: keine Drums");
    check(tvar[ST_ORTHO] > 0, "Dissonant: Tempowechsel zwischen Teilen");
    snprintf(t, sizeof t, "Songlaenge: Raw kuerzer (%d Takte), Atmo laenger (%d)", bars[ST_RAW] / 40, bars[ST_ATMO] / 40);
    check(bars[ST_RAW] < bars[ST_ATMO], t);
    /* Harmonik */
    {
        int maj = 0, all = 0, V = 0, dim = 0, tri = 0, sec = 0;
        style_set(ST_GAZE);
        for (sd = 1; sd <= 40; sd++) { compose((uint32_t)sd * 31u); for (i = 0; i < 4; i++) { all++; if (quality(riffs[R_A].root[i * riff_blen(&riffs[R_A])]) == 1) maj++; } }
        snprintf(t, sizeof t, "Blackgaze: ueberwiegend Dur-Akkorde (%d von %d)", maj, all);
        check(maj * 2 > all, t);
        style_set(ST_GAZE); check(in_scale(4) && in_scale(11) && !in_scale(3), "Blackgaze: Dur-Skala (gr. Terz, gr. Septime)");
        style_set(ST_SYMPH);
        for (sd = 1; sd <= 40; sd++) {
            compose((uint32_t)sd * 31u);
            for (i = 0; i < R_N; i++) for (s = 0; s < riffs[i].bars * riff_blen(&riffs[i]); s += riff_blen(&riffs[i])) {
                int r = (riffs[i].root[s] % 12 + 12) % 12;
                if (r == 7 && quality(r) == 1) V++;
                if (quality(r) == 2) dim++;
            }
        }
        snprintf(t, sizeof t, "Symph: Dur-Dominante (%d) und verminderte Akkorde (%d)", V, dim);
        check(V > 10 && dim > 3, t);
        style_set(ST_ORTHO);
        for (sd = 1; sd <= 20; sd++) {
            compose((uint32_t)sd * 31u);
            for (s = 0; s < riffs[R_A].bars * riff_blen(&riffs[R_A]); s++)
                for (k = 1; k < 3; k++) {
                    int iv = ((riffs[R_A].n[s][k] - riffs[R_A].n[s][0]) % 12 + 12) % 12;
                    if (iv == 6) tri++;
                    if (iv == 1 || iv == 11) sec++;
                }
        }
        snprintf(t, sizeof t, "Dissonant: Tritonus (%d) und kleine Sekunden/gr. Septimen (%d)", tri, sec);
        check(tri > 50 && sec > 50, t);
    }
    /* Taktzaehlung: ein 7/8-Song spielt Takte zu 14 Schritten */
    {
        int bars0, n = 0;
        style_set(ST_ORTHO);
        for (sd = 1; sd < 200; sd++) { compose((uint32_t)sd); if (riffs[R_A].meter == M_78) break; }
        song_start((uint32_t)sd);
        playing = 1;
        part_i = 1; bar_i = 0;
        on_step(); part_i = 1; bar_i = 0; part_start = step_abs; blen_now = riff_blen(cur_riff());
        bars0 = bar_i;
        for (n = 0; n < 14 * 3; n++) { on_step(); if (part_i != 1) break; }
        snprintf(t, sizeof t, "7/8: drei Takte = 42 Schritte (Takt %d, Schritt %d)", bar_i - bars0, step_i);
        check(bar_i - bars0 == 3 && step_i == 0 && en_st.blen == 14, t);
        playing = 0;
    }
    /* der vorgemerkte Wechsel: mitten im Takt scharf geschaltet, kommt genau auf der nächsten Eins */
    {
        int n = 0, mid, ok;
        uint16_t c0;
        style_set(ST_RAW); par[P_SWITCH] = 0;
        song_start(77u); playing = 1;
        for (i = 0; i < 16 + 5; i++) on_step();
        mid = step_i;
        en_stage(P_STYLE, ST_WAR); en_stage(P_TEMPO, 222);
        en_switch(); do_cmds();
        c0 = en_st.sw_count;
        while (en_st.sw_count == c0 && n < 200) { on_step(); n++; }
        ok = en_st.sw_count != c0 && step_i == 0 && n == blen_now - mid && par[P_STYLE] == ST_WAR && par[P_TEMPO] == 222 && !en_st.sw_armed;
        snprintf(t, sizeof t, "Wechsel: auf der naechsten Eins (nach %d Schritten, Takt bei %d)", n, mid);
        check(ok, t);
        par[P_SWITCH] = 2;                                    /* am Teilende */
        song_start(78u);
        for (i = 0; i < 3; i++) on_step();
        en_stage(P_STYLE, ST_RAW); en_switch(); do_cmds();
        c0 = en_st.sw_count; n = 0;
        int bars = parts[part_i].bars * riff_blen(cur_riff());
        while (en_st.sw_count == c0 && n < 2000) { on_step(); n++; }
        snprintf(t, sizeof t, "Wechsel am Teilende: auf Schritt %d (Teil: %d Schritte)", n + 2, bars);
        check(n + 3 == bars + 1, t);                         /* (der erste Aufruf ist Schritt 0) */
        en_switch_cancel(); do_cmds();
        playing = 0; par[P_SWITCH] = 0;
    }
    /* die Custom-Skala */
    {
        uint16_t m, m2;
        int r1, r2, r3, bad = 0, sd2, pcs_ok = 1;
        r1 = en_scale_toggle(0x5AB, 2, &m);                    /* Phrygisch + große Sekunde */
        check(r1 == 0 && m == (0x5AB | 4), "Custom: Ton einschalten");
        r1 = en_scale_toggle(m, 2, &m2);
        check(r1 == 0 && m2 == 0x5AB, "Custom: Ton ausschalten");
        r2 = en_scale_toggle(0x5AB, 0, &m);
        check(r2 == 1 && m == 0x5AB, "Custom: der Grundton laesst sich nicht abschalten");
        r3 = en_scale_toggle(0x091, 4, &m);                    /* 0 4 7: nur noch drei Töne */
        check(r3 == 2 && m == 0x091, "Custom: mindestens 3 Toene bleiben an");
        r3 = en_scale_toggle(0x091, 2, &m);
        check(r3 == 0 && m == 0x095, "Custom: bei 3 Toenen darf einer dazu");
        check(PARAMS[P_SCALE].hi == SC_CUSTOM && !strcmp(EN_SCALE_NAME[SC_CUSTOM], "Custom"), "Custom: Custom ist der letzte Skalenwert");
        par[P_CMASK] = 0x0A1; par[P_SCALE] = SC_CUSTOM;
        check(en_scale_mask(SC_CUSTOM) == 0x0A1, "Custom: die Maske speist die Skala");
        {
            int16_t q[P_NPARAMS];
            en_style_recipe(ST_GAZE, q);
            check(q[P_CMASK] == (int16_t)SCALE_MASK[q[P_SCALE]], "Custom: Rezept setzt die Maske der Stil-Skala");
        }
        /* ohne Terz: Powerchord (0 5 7), mit Moll-Zwang trotzdem Moll */
        style_set(ST_RAW); par[P_SCALE] = SC_CUSTOM; par[P_CMASK] = 0x0A1; par[P_MINOR] = 0;
        compose(5u);
        check(third_of(0) == 0 && en_chord_quality(0) == 3, "Custom ohne Terz: Powerchord");
        par[P_MINOR] = 1;
        check(third_of(0) == 3, "Custom ohne Terz, Moll-Zwang an: Moll");
        par[P_MINOR] = 0;
        for (st = 0; st < EN_NSTYLES; st++) {                  /* drei Töne in jedem Stil: alle Riffs bauen sauber */
            style_set(st); par[P_SCALE] = SC_CUSTOM; par[P_CMASK] = 0x0A1;
            for (sd2 = 1; sd2 <= 30; sd2++) {
                compose((uint32_t)sd2 * 101u);
                for (i = 0; i < R_N; i++)
                    for (s = 0; s < riffs[i].bars * riff_blen(&riffs[i]); s++)
                        for (k = 0; k < 3; k++) if (riffs[i].n[s][k] < -2 || riffs[i].n[s][k] > 60) { if (!bad) printf("  (Stil %d Riff %d Art %d: %d)\n", st, i, riffs[i].kind, riffs[i].n[s][k]); bad++; }
                for (s = 0; s < riffs[R_B].bars * riff_blen(&riffs[R_B]); s++)   /* der Pedalton: Melodie aus der Skala */
                    if (riffs[R_B].kind == RK_PEDAL && riffs[R_B].n[s][1] >= 0 && !((0x0A1 >> (riffs[R_B].n[s][1] % 12)) & 1)) pcs_ok = 0;
            }
        }
        check(!bad, "Custom mit 3 Toenen: alle Riffs in allen Stilen gueltig");
        check(pcs_ok, "Custom mit 3 Toenen: Pedalton-Melodie nur aus Skalentoenen");
        /* Wirkung ab dem nächsten Teil: dieselbe Songform, neue Riffs */
        {
            int np, typ0, b0, chg = 0, steps = 0, at_bar0 = 1;
            uint16_t before;
            style_set(ST_RAW); par[P_SWITCH] = 0;
            song_start(4242u); playing = 1;
            np = nparts; typ0 = parts[1].type; b0 = parts[1].bars;
            for (i = 0; i < 5; i++) on_step();
            before = cur_mask;
            par[P_SCALE] = SC_CUSTOM; par[P_CMASK] = 0x0A1;
            on_step();
            check(cur_mask == before, "Custom: kein Sprung mitten im Teil");
            while (steps < 3000 && !chg) { on_step(); steps++; if (cur_mask != before) { chg = 1; at_bar0 = bar_i == 0 && step_i == 0; } }
            check(chg && at_bar0 && part_i == 1, "Custom: neue Skala ab dem naechsten Songteil");
            check(nparts == np && parts[1].type == typ0 && parts[1].bars == b0, "Custom: die Songform bleibt (kein neuer Song)");
            playing = 0;
        }
    }
    /* D1: die Uhr über 15 Minuten (Reise aus, Bann, 60 und 260 BPM): 16tel je Minute genau */
    {
        static const int TEMPI[3] = {190, 60, 260};
        int ti, mode;
        for (mode = 0; mode < 2; mode++)
            for (ti = 0; ti < 3; ti++) {
                int m, worst = 0, ok = 1;
                long smp, total = 0;
                style_set(ST_RAW); par[P_JOURNEY] = 0; par[P_TEMPO] = (int16_t)TEMPI[ti];
                song_start(99u); playing = 1; bann = mode;
                for (m = 0; m < 15; m++) {
                    uint32_t s0 = en_st.steps;
                    for (smp = 0; smp < 60L * 44100L; smp++) clock_tick(steps_per_sample());
                    int got = (int)(en_st.steps - s0), want = TEMPI[ti] * 4, d = got > want ? got - want : want - got;
                    if (d > worst) worst = d;
                    if (d > 1) ok = 0;                        /* je Minute höchstens ein 16tel (die Grenze der Minute) */
                    total += got;
                }
                if (labs(total - 15L * TEMPI[ti] * 4) * 1000 > 15L * TEMPI[ti] * 4) ok = 0;   /* insgesamt unter 0,1 % */
                snprintf(t, sizeof t, "Uhr: 15 min bei %d BPM%s, 16tel je Minute genau (groesste Abweichung %d je Minute)", TEMPI[ti],
                         mode ? " mit Bann" : ", Reise aus", worst);
                check(ok, t);
                playing = 0; bann = 0;
            }
    }
    /* D3: Denormal-Zahlen: nach dem Ausklingen nicht langsamer als beim Spielen */
    {
        static int32_t buf[512];
        clock_t c0, c1;
        double t_play, t_late;
        int j;
        style_set(ST_NIGHT); song_start(4711u); playing = 1;
        for (j = 0; j < 100; j++) en_render(buf, 256, 4096);
        c0 = clock(); for (j = 0; j < 400; j++) en_render(buf, 256, 4096); c1 = clock();
        t_play = (double)(c1 - c0);
        en_play(0); en_play(0);                               /* sofort aus: alles klingt aus */
        for (j = 0; j < 5200; j++) en_render(buf, 256, 4096);     /* 30 s */
        en_play(1);
        for (j = 0; j < 40; j++) en_render(buf, 256, 4096);
        en_play(0); en_play(0);
        int16_t keep = par_ui[P_REV];
        en_set(P_REV, 100);                                   /* der Hall klingt am längsten nach */
        c0 = clock(); for (j = 0; j < 400; j++) en_render(buf, 256, 4096); c1 = clock();
        t_late = (double)(c1 - c0);
        en_set(P_REV, keep);
        snprintf(t, sizeof t, "Denormals: Ausklingen %.0f%% der Spielzeit (hoechstens 200%%)", 100.0 * t_late / (t_play > 0 ? t_play : 1));
        check(t_late <= 2.0 * t_play + 1, t);
        playing = 0;
    }
    /* jeder Stil klingt ohne NaN */
    for (st = 0; st < EN_NSTYLES; st++) {
        static int32_t buf[512];
        int bad = 0, j;
        double e = 0.0;
        style_set(st); song_start(1234u); playing = 1;
        for (j = 0; j < 400; j++) {
            en_render(buf, 256, 4096);
            for (i = 0; i < 512; i++) { if (buf[i] > 8400000 || buf[i] < -8400000) bad = 1; e += (double)buf[i] * buf[i]; }
        }
        if (!(e > 1e9) || pad.lp.b0 != pad.lp.b0) bad = 1;
        snprintf(t, sizeof t, "%s: 2,3 s spielen ohne Fehler (%u Schritte)", EN_STYLE_SHORT[st], (unsigned)en_st.steps);
        check(!bad, t);
        playing = 0;
    }
}

static void prog_tests(void)                     /* ALGORITHM: die Akkordfolge des Stils */
{
    char t[120];
    int st, v, r, s;
    static riff_t keep[R_N];
    {   /* die feste Folge ist der Kern: jedes Riff auf dem Kern (nicht die verwandte Folge, kein Bordun) spielt
         * genau ihre Akkorde, in dieser Folge */
        int ok2 = 1, same2 = 1, n2 = 0;
        for (st = 0; st < EN_NSTYLES; st++) {
            style_set(st); do_cmds();
            par[P_PROG] = 0; compose(4242u);
            for (r = 0; r < R_N; r++) keep[r] = riffs[r];
            for (v = 1; v <= en_prog_count(st); v++) {
                par[P_PROG] = v; compose(4242u);
                for (r = R_A; r <= R_D; r++) {
                    const riff_t *R = &riffs[r];
                    if (R->kind == RK_OWN || R->kind == RK_FOLK || STAB[st].rrel[r]) continue;
                    if (R->kshow != 4) ok2 = 0;
                    for (s = 0; s < R->nch; s++) if (pc12(R->ch[s]) != PROGS[st][v - 1][s % 4]) ok2 = 0;
                    n2++;
                }
            }
            par[P_PROG] = 0; compose(4242u);
            for (r = 0; r < R_N; r++)                        /* (die gebauten Fächer; ungenutzte Variantenfächer sind leer markiert) */
                if ((keep[r].base != 0xFF || riffs[r].base != 0xFF) && memcmp(&keep[r], &riffs[r], sizeof keep[r])) same2 = 0;
        }
        snprintf(t, sizeof t, "Folge fest: sie ist der Kern (die Riffs auf dem Kern spielen genau sie, alle Stile, %d Riffs)", n2);
        check(ok2 && n2 > 0, t);
        check(same2, "Folge Auto: derselbe Song wie vorher (Seed gibt dieselben Riffs)");
    }
    {
        char b[40];
        en_prog_text(ST_RAW, 1, en_scale_mask(0), 1, 4, b, sizeof b);
        snprintf(t, sizeof t, "Folge als Akkorde: Raw 1 in E = \"%s\" (soll Em Fm Em Dm)", b);
        check(!strcmp(b, "Em Fm Em Dm"), t);
        en_prog_text(ST_GAZE, 1, en_scale_mask(7), 0, 6, b, sizeof b);
        snprintf(t, sizeof t, "Folge als Akkorde: Blackgaze 1 in F# Dur = \"%s\" (soll F# C# D#m B)", b);
        check(!strcmp(b, "F# C# D#m B") || !strcmp(b, "F# C# Ebm B"), t);
    }
    /* vorgemerkt: nur die Folge wechselt, der Song bleibt */
    style_set(ST_RAW); do_cmds(); song_start(777u);
    {
        uint32_t sd = seed_now; int np = nparts, pi = part_i;
        en_stage(P_PROG, 3); en_switch(); do_cmds();
        playing = 1; if (sw_armed) do_switch();
        check(seed_now == sd && nparts == np && part_i == pi && par[P_PROG] == 3 && prog_built == 3,
              "Folge vorgemerkt: auf der Eins neue Riffs, derselbe Song (Seed, Form, Teil)");
        playing = 0;
    }
    en_set(P_PROG, 0); do_cmds();
}

static void journey_tests(void)                 /* Reise: der Stil bleibt immer, Manchmal/Oft verschieben nur die Tonart */
{
    char t[120];
    int k, seen = 0, ok = 1, home;
    style_set(ST_DSBM); en_set(P_JOURNEY, 3); do_cmds();
    home = par[P_ROOT];
    for (k = 0; k < 60; k++) {
        song_end();
        if (st_now() != ST_DSBM) ok = 0;
        if (key_off != 0 && key_off != 3 && key_off != 5 && key_off != 7 && key_off != 10) ok = 0;
        if (low_root() % 12 != (home + key_off) % 12) ok = 0;
        seen |= 1 << key_off;
    }
    snprintf(t, sizeof t, "Reise Oft, 60 Songs: Stil bleibt DSBM, Tonart nur verwandt (gesehen 0x%x)", seen);
    check(ok && __builtin_popcount((unsigned)seen) >= 4, t);
    key_off = 5; en_new_song(0); do_cmds();
    check(key_off == 0, "Reise: ein neuer Song von Hand beginnt in der Grundtonart");
    key_off = 7; en_set(P_ROOT, (home + 2) % 12); { int32_t o[512]; en_play(0); en_render(o, 256, 4096); }
    check(key_off == 0, "Reise: Tonart von Hand gesetzt, die Verschiebung ist weg");
    en_set(P_JOURNEY, 2);
}

/* 0.5: der Höhepunkt als Ereignis (2 Takte ausgedünnt, Gegenstimme) und der Schluss mit Abbau der Drums */
static void climax_tests(void)
{
    char t[200];
    int sd, i, ok_thin = 0, ok_harm = 0, ok_fade = 0, n_thin = 0, n_fade = 0;
    style_set(ST_RAW); do_cmds();
    for (sd = 1; sd <= 40; sd++) {
        compose((uint32_t)sd * 7919u);
        for (i = 0; i < nparts; i++) {
            part_t *p = &parts[i];
            if (p->thin && n_thin < 5) {
                int f_in, f_end, third;
                n_thin++;
                part_i = i; bar_i = 0; f_in = feel_now(); bar_i = p->bars - 1; f_end = feel_now();
                ok_thin += f_end == FE_HALF && f_in != FE_NONE && parts[i + 1].type == PT_CLIMAX && parts[i + 1].harm;
                {   /* im Höhepunkt: die rechte Gitarre eine Terz über der linken (gleiche Stelle im Riff) */
                    int8_t b[3], c[3], s0 = 0;
                    part_i = i + 1; bar_i = 0; el_part = -1;
                    gtr_notes(s0, 1, b);
                    parts[i + 1].harm = 0; gtr_notes(s0, 1, c); parts[i + 1].harm = 1;
                    third = b[0] >= 0 && c[0] >= 0 && b[0] - c[0] >= 3 && b[0] - c[0] <= 4;
                    ok_harm += third;
                }
            }
            if (p->fade && n_fade < 5) {
                int f4, f2, f0;
                n_fade++;
                part_i = i; bar_i = 0; f0 = feel_now(); bar_i = p->bars - 4; f4 = feel_now(); bar_i = p->bars - 1; f2 = feel_now();
                ok_fade += f0 != FE_NONE && f4 == FE_HALF && f2 == FE_NONE && i + 1 == nparts - 1 && parts[nparts - 1].type == PT_OUTRO;
            }
        }
    }
    part_i = 0; bar_i = 0; el_part = -1;
    snprintf(t, sizeof t, "Raw: vor dem Hoehepunkt 2 Takte Halftime, dann der Hoehepunkt mit Gegenstimme (%d von %d)", ok_thin, n_thin);
    check(n_thin > 0 && ok_thin == n_thin, t);
    snprintf(t, sizeof t, "Raw: Gegenstimme im Hoehepunkt: rechte Gitarre eine Terz hoeher (%d von %d)", ok_harm, n_thin);
    check(n_thin > 0 && ok_harm == n_thin, t);
    snprintf(t, sizeof t, "Raw: Schluss mit Abbau: Blast, 2 Takte Halftime ... , 2 Takte ohne Drums, Outro (%d von %d)", ok_fade, n_fade);
    check(n_fade > 0 && ok_fade == n_fade, t);
}

/* Auto-FX: kein Effekt macht die Musik still (0.4-beta: Stutter ohne Länge spielte 2 Takte Stille) */
static void fx_auto_tests(void)
{
    static const int ST[] = {ST_RAW, ST_DSBM};
    static int32_t buf[512];
    char t[160];
    int si, k, j, i;
    int16_t keep = par[P_FXAUTO];
    par[P_FXAUTO] = 0;
    for (si = 0; si < 2; si++) {
        int worst_fx = -1; float worst = 0.0f;
        for (k = 0; k < (int)sizeof FX_AUTO; k++) {
            style_set(ST[si]); song_start(777u); playing = 1; fx_on = 0; auto_fx_i = -1;
            for (j = 0; j < 1000; j++) en_render(buf, 256, 4096);          /* 5,8 s: mitten im Song */
            fx_auto_start(FX_AUTO[k]);
            double acc = 0.0; long n = 0; float quiet = 0.0f, longest = 0.0f;
            for (j = 0; j < 3000 && auto_fx_i >= 0; j++) {
                en_render(buf, 256, 4096);
                for (i = 0; i < 512; i++) { double v = buf[i] / 8388608.0; acc += v * v; }
                n += 512;
                if (n >= 8820) {                                            /* 0,1 s */
                    if (10.0 * log10(acc / (double)n + 1e-20) < -45.0) { quiet += 0.1f; if (quiet > longest) longest = quiet; }
                    else quiet = 0.0f;
                    acc = 0.0; n = 0;
                }
            }
            if (longest > worst) { worst = longest; worst_fx = FX_AUTO[k]; }
        }
        snprintf(t, sizeof t, "%s: Auto-FX (%d Effekte) nie still (laengste Stille %.1f s%s%s)", EN_STYLE_SHORT[ST[si]], (int)sizeof FX_AUTO,
                 worst, worst_fx >= 0 ? ", " : "", worst_fx >= 0 ? EN_FX_NAME[worst_fx] : "");
        check(worst < 0.4f, t);
        playing = 0; fx_on = 0; auto_fx_i = -1;
    }
    par[P_FXAUTO] = keep;
}

/* 0.5.1: der Stopp. Länge der Pause (Achtel, Viertel, halber Takt), in der Pause keine Anschläge von Gitarren, Bass und
 * Drums, davor ein Schlag (Viertel, halber Takt), Gitarren je Stil hart abgedämpft oder ausklingend */
static void stop_tests(void)
{
    static const int ST[] = {ST_RAW, ST_SYMPH, ST_ATMO};
    static int32_t buf[512];
    char t[200];
    int si;
    int16_t keep = par[P_FXAUTO];
    for (si = 0; si < 3; si++) {
        int sd, done[SL_N] = {0, 0, 0}, ok_len = 0, ok_quiet = 0, ok_stab = 0, ok_ring = 0, n = 0;
        style_set(ST[si]); do_cmds(); par[P_FXAUTO] = 0;
        for (sd = 1; sd <= 400 && n < 6; sd++) {
            int i, sp = -1;
            float tsec = 0.0f;
            compose((uint32_t)sd);
            for (i = 0; i + 1 < nparts && sp < 0; i++) {
                int tm = parts[i].tmul ? parts[i].tmul : 100;
                tsec += (float)parts[i].bars * (float)riff_blen(&riffs[parts[i].riff % R_N]) * 15.0f / ((float)par[P_TEMPO] * (float)tm * 0.01f);
                if (parts[i].trans == TR_STOP && !done[parts[i].slen] && tsec < 150.0f) sp = i;
            }
            if (sp < 0) continue;
            {
                int sl = parts[sp].slen, j, g = -1, bl = 0, pre = 0, quiet = 0, trig = 0, stab = 0, sounding = 0, lastp = -1;
                int kpre, bpre, spre, gpre;
                float loss = 0.0f, duck = -1.0f;
                done[sl] = 1; n++;
                song_start((uint32_t)sd); playing = 1; fx_on = 0;
                for (j = 0; j < 40000; j++) {
                    int in_last = part_i == sp && bar_i == parts[sp].bars - 1, st = step_i;
                    if (in_last && g < 0) { bl = blen_now; g = stop_gap(bl); }
                    if (lastp == sp && part_i != sp) break;
                    lastp = part_i;
                    kpre = dbg_kick; bpre = dbg_bass; spre = dbg_snare; gpre = dbg_pick;
                    en_render(buf, 256, 4096);
                    if (in_last && part_i == sp) {
                        /* ein Anschlag gehört zum 16tel, der im Block beginnt (sonst zu dem, der läuft) */
                        int ts = step_i != st && bar_i == parts[sp].bars - 1 ? step_i : st;
                        int kt = dbg_kick > kpre, bt = dbg_bass > bpre, stt = dbg_snare > spre, gt = dbg_pick > gpre;
                        if (bar_i != parts[sp].bars - 1) ts = -1;          /* (die Eins des nächsten Teils) */
                        if (st >= g) quiet += 256;
                        else if (st < g - 2) pre += 256;
                        if (ts >= g && (kt || bt || stt || gt)) trig++;
                        if (sl != SL_8 && ts == g - 1 && (kt || stt || bt || gt)) trig++;
                        if (ts == g - 2 && kt && stt) stab = 1;
                        if (st >= g + 1 && (gtr[0].cur[0] >= 0 || gtr[1].cur[0] >= 0)) sounding++;
                        if (st >= g + 1 && !loss) loss = gtr[0].str[0].loss;
                        if (st >= g && quiet == 4 * 256) duck = stop_duck;   /* (gut 20 ms in der Pause) */
                    }
                }
                {
                    float sps = g > 2 ? (float)pre / (float)(g - 2) : 1.0f, want = (float)(bl - g) * sps;
                    ok_len += fabsf((float)quiet - want) <= 2.5f * 256.0f + 0.02f * want;
                    ok_quiet += trig == 0 && sounding == 0;
                    ok_stab += sl == SL_8 ? 1 : stab;
                    ok_ring += STAB[ST[si]].stop_ring ? loss > 0.95f && duck > 0.3f && duck < 0.95f : (loss > 0.0f && loss < 0.95f && duck >= 0.0f && duck < 0.05f);
                    if (getenv("STOP_DEBUG")) printf("  %s seed %d Teil %d slen %d: Pause %.0f ms (soll %.0f), Anschlaege %d, klingt %d, Schlag %d, loss %.3f, Pegel nach 23 ms %.2f\n",
                        EN_STYLE_SHORT[ST[si]], sd, sp, sl, quiet / 44.1f, want / 44.1f, trig, sounding, stab, loss, duck);
                }
            }
            if (done[0] && done[1] && done[2]) break;
        }
        playing = 0;
        snprintf(t, sizeof t, "%s: Stopp-Pause so lang wie gewuerfelt (Achtel/Viertel/halber Takt; %d von %d)", EN_STYLE_SHORT[ST[si]], ok_len, n);
        check(n >= 3 && ok_len == n, t);
        snprintf(t, sizeof t, "%s: in der Stopp-Pause keine Anschlaege (Gitarren, Bass, Drums; %d von %d)", EN_STYLE_SHORT[ST[si]], ok_quiet, n);
        check(n >= 3 && ok_quiet == n, t);
        snprintf(t, sizeof t, "%s: Schlag vor der Pause (Viertel, halber Takt; %d von %d)", EN_STYLE_SHORT[ST[si]], ok_stab, n);
        check(n >= 3 && ok_stab == n, t);
        snprintf(t, sizeof t, "%s: Gitarren in der Pause %s (%d von %d)", EN_STYLE_SHORT[ST[si]], STAB[ST[si]].stop_ring ? "klingen aus" : "hart abgedaempft", ok_ring, n);
        check(n >= 3 && ok_ring == n, t);
    }
    par[P_FXAUTO] = keep;
    part_i = 0; bar_i = 0; el_part = -1;
}

/* ------------------------------------------------------------ Stimmen: das Flüstern kennt jedes Titelwort, Auto-FX setzt sie passend */
static void vox_tests(void)
{
    const char *const *L[3] = {W_ADJ, W_NOUN, W_DE};
    const int N[3] = {(int)(sizeof W_ADJ / sizeof W_ADJ[0]), (int)(sizeof W_NOUN / sizeof W_NOUN[0]), (int)(sizeof W_DE / sizeof W_DE[0])};
    static const char *const F[] = {"of", "the", "The", "Under", "In", "Moon", "Eternal"};
    int i, k, miss = 0;
    char t[96];
    for (k = 0; k < 3; k++) for (i = 0; i < N[k]; i++) miss += vword_find(L[k][i], (int)strlen(L[k][i])) < 0;
    for (i = 0; i < (int)(sizeof F / sizeof F[0]); i++) miss += vword_find(F[i], (int)strlen(F[i])) < 0;
    snprintf(t, sizeof t, "Fluestern: jedes Wort der Songtitel hat eine Aussprache (%d fehlen)", miss);
    check(miss == 0, t);
    int bad = 0;
    for (i = 0; i < (int)(sizeof VWORDS / sizeof VWORDS[0]); i++) for (k = 0; VWORDS[i].ph[k] != 0xFF; k++) bad += (VWORDS[i].ph[k] & 0x7F) >= VP_COUNT;
    check(bad == 0, "Fluestern: alle Laute in der Lauttabelle");
}
static void rec_tests(void)                     /* Rekorder (20.12.): Taktart mitgespeichert, Zielplatz sichtbar */
{
    static riff_t R; en_riff_t o; int i;
    memset(&o, 0, sizeof o); o.bars = 2;
    for (i = 0; i < EN_RIFF_STEPS; i++) o.n[i][0] = o.n[i][1] = o.n[i][2] = -1;
    o.rsv = 12; own_into(&R, &o);
    check((R.meter & 3) == M_34, "Rekorder: altes Riff mit 12 Sechzehnteln bleibt 3/4");
    o.rsv = (uint8_t)(0x80 | (M_68 << 5) | 12); own_into(&R, &o);
    check((R.meter & 3) == M_68 && R.blen == 12, "Rekorder: neues Riff merkt 6/8");
    o.rsv = (uint8_t)(0x80 | (M_34 << 5) | 12); own_into(&R, &o);
    check((R.meter & 3) == M_34, "Rekorder: neues Riff merkt 3/4");
    en_riff_t keep[EN_NOWN]; memcpy(keep, en_own, sizeof keep);
    memset(en_own, 0, sizeof en_own); en_own[0].bars = 2;
    check(en_rec_target() == 1, "Rekorder: Ziel ist der erste freie Platz");
    for (i = 0; i < EN_NOWN; i++) en_own[i].bars = 2;
    own_rr = 5;
    check(en_rec_target() == 5, "Rekorder: alle belegt, Ziel ist der naechste zum Ueberschreiben");
    memcpy(en_own, keep, sizeof keep); own_rr = 0;
}
/* ------------------------------------------------------------ 0.8: Exact, Reproduzierbarkeit, Titelsperre */
static uint32_t log_hash;                       /* Zeilen der Vocal-Ebene und Effekt-Wechsel, als Prüfsumme */
static void play_log(int st, uint32_t seed, float acc, uint32_t pre_seed, float secs)
{
    int16_t q[P_NPARAMS]; int32_t buf[512]; int i; long nf; char last[32] = ""; uint32_t fx = 0;
    en_init(); en_acc_force = acc; en_style_recipe(st, q); for (i = 0; i < P_NPARAMS; i++) en_set(i, q[i]);
    en_set(P_FXAUTO, 20); en_set(P_JOURNEY, 1); en_out(1);
    fx_on = 0; en_fx_off();                     /* (die Tests davor setzen Effekte direkt; von Hand eingerastete Effekte gelten als Einstellung) */
    if (pre_seed) { en_new_song(pre_seed); en_play(1); for (nf = 0; nf < 44100L * 60; nf += 256) en_render(buf, 256, 4096); }
    en_new_song(seed); en_play(1); log_hash = 2166136261u;
    for (nf = 0; nf < (long)(44100.0f * secs); nf += 256) {
        en_render(buf, 256, 4096);
        if (strcmp(last, (const char *)en_st.vox_text)) { strcpy(last, (const char *)en_st.vox_text); for (i = 0; last[i]; i++) log_hash = (log_hash ^ (uint8_t)last[i]) * 16777619u; }
        if (en_st.fx_on != fx) { fx = en_st.fx_on; log_hash = (log_hash ^ fx) * 16777619u; }
    }
    en_acc_force = -1.0f;
}
static void v08_tests(void)
{
    int16_t q[P_NPARAMS]; int32_t buf[512]; int i, k; char t[120];
    /* Exact: F3 gehalten, Aufnahme, Wiedergabe in derselben Tonhöhe (bis 0.8: eine Oktave höher); Pause bleibt Pause */
    static const int ST[3] = {ST_DSBM, ST_GAZE, ST_NIGHT};
    for (k = 0; k < 3; k++) {
        en_init(); en_style_recipe(ST[k], q); for (i = 0; i < P_NPARAMS; i++) en_set(i, q[i]);
        en_set(P_FXAUTO, 0); en_set(P_VMODE, 0); en_set(P_KEYS, KEYS_HOLD); en_set(P_VOICING, VO_EXACT); en_set(P_RECLEN, 0);
        memset(en_own, 0, sizeof en_own); en_own_new = 0;
        en_new_song(666); en_play(1);
        for (i = 0; i < 44100 * 3 / 256; i++) en_render(buf, 256, 4096);
        en_key(53, 1); en_rec(1);
        int8_t live[3] = {-1, -1, -1}; int got = 0, rel = 0; long nf = 0;
        while (nf < 44100L * 20 && !en_own_new) {
            en_render(buf, 256, 4096); nf += 256;
            if (rec_state == 2 && !got) { key_voicing(live); got = 1; }
            if (rec_state == 2 && !rel && rec_step >= rec_len / 2 + 2) { en_key(53, 0); rel = 1; }
        }
        static riff_t R; int ok = en_own_new > 0 && en_own_new != 0xFF, rests = 0, lo = low_root();
        if (ok) {
            own_into(&R, &en_own[en_own_new - 1]);
            for (i = 0; i < 3; i++) if ((live[i] >= 0) != (R.n[0][i] >= 0) || (live[i] >= 0 && live[i] != lo + R.lo_off + R.n[0][i])) ok = 0;
            for (i = rec_len / 2 + 4; i < rec_len; i++) if (R.n[i][0] < 0) rests++;
        }
        snprintf(t, sizeof t, "Exact (%s, Seed 666, F3): gespielter Ton %d, Wiedergabe %d, Pausen im 2. Takt %d", EN_STYLE_NAME[ST[k]], live[0],
                 ok ? lo + R.lo_off + R.n[0][0] : -99, rests);
        check(ok && rests > 0, t);
        memset(en_own, 0, sizeof en_own); en_own_new = 0;
    }
    /* Whisper-Zeilen und Auto-FX: gleich über alle Akzentstufen (bis 0.8 verschob jeder leisere Anschlag die Zufallsfolge) */
    uint32_t h[3]; float A[3] = {0.0f, 0.6f, 1.2f};
    for (k = 0; k < 3; k++) { play_log(ST_ATMO, 7335, A[k], 0, 120.0f); h[k] = log_hash; }
    check(h[0] == h[1] && h[1] == h[2], "Atmospheric 7335: Whisper-Zeilen und Auto-FX gleich bei Akzenten 0, 0,6 und 1,2 (120 s)");
    /* Favorit: frisch nach dem Start wie nach einem anderen Song */
    play_log(ST_ATMO, 7335, -1.0f, 0, 90.0f); h[0] = log_hash;
    play_log(ST_ATMO, 7335, -1.0f, 4242, 90.0f); h[1] = log_hash;
    check(h[0] == h[1], "Favorit 7335: dieselben Whisper-Zeilen und Auto-FX, auch nach einem anderen Song");
    /* Titelsperre: neue Songs ohne Titel aus den letzten 12; ein Seed behält seinen Titel */
    en_init(); en_style_recipe(ST_RAW, q); for (i = 0; i < P_NPARAMS; i++) en_set(i, q[i]);
    char tt[40][40]; int rep = 0, j;
    for (i = 0; i < 40; i++) { en_new_song(0); en_render(buf, 256, 4096); en_title(en_st.seed, ST_RAW, tt[i], 40);
        for (j = i > 12 ? i - 12 : 0; j < i; j++) if (!strcmp(tt[i], tt[j])) rep++; }
    snprintf(t, sizeof t, "Titelsperre: 40 neue Raw-Songs, Wiederholungen unter den letzten 12: %d", rep); check(rep == 0, t);
    en_title(5984, ST_DSBM, tt[0], 40);
    snprintf(t, sizeof t, "Titelsperre: Seed 5984 heisst in DSBM weiter \"%s\" (Crypt of Moon)", tt[0]); check(!strcmp(tt[0], "Crypt of Moon"), t);
}
int main(void)
{
    float p1 = pitch_of(1.0f), p2 = pitch_of(2.6f);
    char t[96];
    snprintf(t, sizeof t, "Saite E2 stimmt (%.1f Hz, soll 82,4)", p1); check(p1 > 81.5f && p1 < 83.3f, t);
    snprintf(t, sizeof t, "Dive: E2 faellt gut 16 Halbtoene (%.1f Hz, soll 31,7)", p2); check(p2 > 30.5f && p2 < 33.0f, t);
    en_init();
    int16_t p[P_NPARAMS]; en_style_recipe(ST_RAW, p); for (int i = 0; i < P_NPARAMS; i++) en_set(i, p[i]);
    do_cmds();
    int8_t a[3], b[3];
    part_i = 1;
    fx_on = 0; gtr_notes(0, 1, a);
    fx_on = 1u << FX_HARM; gtr_notes(0, 1, b);
    snprintf(t, sizeof t, "Harmonie: rechte Gitarre eine Terz hoeher (%d/%d/%d -> %d/%d/%d)", a[0], a[1], a[2], b[0], b[1], b[2]);
    check(b[0] - a[0] >= 3 && b[0] - a[0] <= 4 && b[2] - a[2] >= 15, t);
    fx_on = 1u << FX_DISSO; gtr_notes(0, 0, b);
    snprintf(t, sizeof t, "Dissonanz: Quinte wird Tritonus (%d -> %d)", a[1] - a[0], b[1] - b[0]);
    check(b[1] - b[0] == 6, t);
    theory_tests();
    journey_tests();
    prog_tests();
    fx_auto_tests();
    climax_tests();
    stop_tests();
    vox_tests();
    rec_tests();
    v08_tests();
    return fails ? 1 : 0;
}
