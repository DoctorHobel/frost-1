/* SPDX-License-Identifier: MPL-2.0 */
/* FROST-1: Einzeltests der Engine, die im dichten Mix schwer messbar sind (Tonhöhe, Noten der Effekte).
 *   cc -O2 -DEN_HOST -Iapp/dsp -Ibase/include -o unit tests/unit.c -lm && ./unit */
#include "../app/dsp/frost.c"
#include <stdio.h>
static int fails;
static void check(int ok, const char *what) { printf("%s %s\n", ok ? "OK  " : "FAIL", what); if (!ok) fails++; }
static float pitch_of(float mul)
{
    static float buf[KSN];
    ks_t s; int i;
    for (i = 0; i < (int)sizeof s; i++) ((char *)&s)[i] = 0;
    s.buf = buf; for (i = 0; i < KSN; i++) buf[i] = 0;
    s.bright = 0.55f; s.apa = 0.25f; s.loss = 0.999f; ks_note(&s, 40.0f, 0.0f); ks_pick(&s, 1.0f, 0.0f, 0.5f, 0.0f);
    dive_mul = mul;
    static float y[44100]; for (i = 0; i < 44100; i++) y[i] = ks_tick(&s);
    int best = 100; double bv = -1e30;
    for (int L = 100; L < 2000; L++) { double acc = 0; for (i = 20000; i < 30000; i++) acc += y[i] * y[i + L]; if (acc > bv) { bv = acc; best = L; } }
    dive_mul = 1.0f;
    return 44100.0f / (float)best;
}
/* ------------------------------------------------------------ Musiktheorie je Stil */
static void style_set(int st) { int16_t q[P_NPARAMS]; int i; en_style_recipe(st, q); for (i = 0; i < P_NPARAMS; i++) par[i] = q[i]; }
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
    check(meters[ST_WAR][1] + meters[ST_WAR][2] + meters[ST_WAR][3] == 0, "War: immer 4/4");
    check(meters[ST_ATMO][2] > 0, "Atmo: auch 6/8 (Folk)");
    check(meters[ST_DSBM][1] > 0 && meters[ST_DSBM][2] > 0, "DSBM: auch 3/4 und 6/8");
    check(meters[ST_ORTHO][3] > 0, "Dissonant: auch 7/8");
    check(meters[ST_NIGHT][1] > 0, "Nachtwache: auch 3/4");
    check(kinds[ST_DSBM][RK_ARP] >= 40, "DSBM: Arpeggien in jedem Song");
    check(kinds[ST_GAZE][RK_ARP] >= 40, "Blackgaze: Arpeggien in jedem Song");
    check(kinds[ST_NIGHT][RK_ARP] >= 40 && kinds[ST_NIGHT][RK_FOLK] >= 40, "Nachtwache: Arpeggio und Volksweise");
    check(kinds[ST_WAR][RK_CHROM] >= 80, "War: chromatische Laeufe");
    check(kinds[ST_ORTHO][RK_DISSO] >= 80, "Dissonant: dissonante Zellen");
    check(kinds[ST_ATMO][RK_FOLK] >= 40, "Atmo: Volksweise ueber Bordun");
    check(kinds[ST_SYMPH][RK_NEO] >= 40, "Symph: neoklassische Arpeggien");
    check(blastparts[ST_DSBM] == 0, "DSBM: kein Blast");
    check(feelparts[ST_NIGHT] == 0, "Nachtwache: keine Drums");
    check(tvar[ST_ORTHO] > 0, "Dissonant: Tempowechsel zwischen Teilen");
    snprintf(t, sizeof t, "Songlaenge: War kurz (%d), Atmo lang (%d)", bars[ST_WAR] / 40, bars[ST_ATMO] / 40);
    check(bars[ST_WAR] * 2 < bars[ST_ATMO], t);
    /* Harmonik */
    {
        int maj = 0, all = 0, V = 0, dim = 0, tri = 0, sec = 0, chrom = 0;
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
        style_set(ST_WAR);
        for (sd = 1; sd <= 20; sd++) {
            compose((uint32_t)sd * 31u);
            for (s = 2; s < 64; s += 2) { int d = riffs[R_A].n[s][0] - riffs[R_A].n[s - 2][0]; if (d == 1 || d == -1) chrom++; }
        }
        snprintf(t, sizeof t, "War: Halbtonschritte im Riff (%d)", chrom);
        check(chrom > 100, t);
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
    return fails ? 1 : 0;
}
