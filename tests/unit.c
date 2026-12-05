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
int main(void)
{
    float p1 = pitch_of(1.0f), p2 = pitch_of(2.6f);
    char t[96];
    snprintf(t, sizeof t, "Saite E2 stimmt (%.1f Hz, soll 82,4)", p1); check(p1 > 81.5f && p1 < 83.3f, t);
    snprintf(t, sizeof t, "Dive: E2 faellt gut 16 Halbtoene (%.1f Hz, soll 31,7)", p2); check(p2 > 30.5f && p2 < 33.0f, t);
    en_init();
    int16_t p[P_NPARAMS]; en_style_recipe(ST_RAW, p); for (int i = 0; i < P_NPARAMS; i++) en_set(i, p[i]);
    do_cmds();
    smask = 0x5AB;
    int8_t a[3], b[3];
    part_i = 1;
    fx_on = 0; gtr_notes(0, 1, a);
    fx_on = 1u << FX_HARM; gtr_notes(0, 1, b);
    snprintf(t, sizeof t, "Harmonie: rechte Gitarre eine Terz hoeher (%d/%d/%d -> %d/%d/%d)", a[0], a[1], a[2], b[0], b[1], b[2]);
    check(b[0] - a[0] >= 3 && b[0] - a[0] <= 4 && b[2] - a[2] >= 15, t);
    fx_on = 1u << FX_DISSO; gtr_notes(0, 0, b);
    snprintf(t, sizeof t, "Dissonanz: Quinte wird Tritonus (%d -> %d)", a[1] - a[0], b[1] - b[0]);
    check(b[1] - b[0] == 6, t);
    return fails ? 1 : 0;
}
