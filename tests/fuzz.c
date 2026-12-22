/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 DoctorHobel (FROST-1) */
/* Zufallsbedienung der Engine unter AddressSanitizer und UBSan: alle Befehle mit gültigen und ungültigen Werten, dazwischen
 * Ton. Findet Lesen und Schreiben daneben, Überläufe, NaN. (So fiel vor 1.0 der Lesefehler der Flüsterstimme auf.)
 *   cc -g -O1 -ffp-contract=off -fsanitize=address,undefined,float-divide-by-zero -fno-sanitize-recover=all -w -DEN_HOST \
 *      -Iapp/dsp -Ibase/include -o fuzz tests/fuzz.c -lm && ./fuzz 40 1500 [SEED] */
#include <stdio.h>
#include <stdlib.h>
#include "../app/dsp/frost.c"
static uint32_t zs = 1;
static int Z(int n) { zs ^= zs << 13; zs ^= zs >> 17; zs ^= zs << 5; return (int)(zs % (uint32_t)n); }
int main(int c, char **v)
{
    int runs = c > 1 ? atoi(v[1]) : 40, blocks = c > 2 ? atoi(v[2]) : 1500, q, k, i, over = 0;
    for (q = 0; q < runs; q++) {
        static int32_t b[1024]; int16_t r[P_NPARAMS]; int st = Z(8);
        zs = (uint32_t)(q + 1) * 7919u + (c > 3 ? (uint32_t)atoi(v[3]) : 0u);
        en_init(); en_style_recipe(st, r); for (i = 0; i < P_NPARAMS; i++) en_set(i, r[i]);
        en_play(1);
        if (q & 1) { en_set(P_VMODE, 1); en_set(P_VDENS, 3); }
        for (k = 0; k < blocks; k++) {
            int m = Z(100);
            if (m < 18) en_set(Z(P_NPARAMS), Z(5000) - 200);
            else if (m < 20) en_new_song_key((uint32_t)Z(1 << 30), Z(3), Z(12));
            else if (m < 22) { en_entropy((uint32_t)Z(1 << 30)); en_new_song(0); }
            else if (m < 30) en_part_req(Z(7));
            else if (m < 36) en_next_part();
            else if (m < 39) en_bann(Z(2));
            else if (m < 50) en_key(53 + Z(27), Z(2));
            else if (m < 62) en_fx(Z(EN_NFX), Z(3));
            else if (m < 63) en_play(Z(2));
            else if (m < 65) en_play(1);
            else if (m < 67) { int j; for (j = 0; j < Z(6); j++) en_stage(Z(P_NPARAMS), Z(300)); en_switch(); }
            else if (m < 68) en_switch_cancel();
            else if (m < 69) en_out(Z(2));
            else if (m < 70) en_cpu(Z(120));
            else if (m < 71) en_keys_off();
            else if (m == 71 && Z(50) == 0) en_panic();
            en_render(b, Z(40) == 0 ? (uint32_t)(1 + Z(512)) : 256u, 4096);
            for (i = 0; i < 512; i++) if (b[i] > 8388607 || b[i] < -8388608) over++;
            if (part_i < 0 || part_i >= nparts || nparts > MAXPARTS || bar_i < 0) { printf("FAIL fuzz: Lauf %d Block %d: Teil %d von %d, Takt %d\n", q, k, part_i, nparts, bar_i); return 1; }
            if (!(lim_g == lim_g) || !(gtr[0].env == gtr[0].env) || !(bass.amp == bass.amp) || !(choir.amp == choir.amp)) { printf("FAIL fuzz: NaN in Lauf %d Block %d\n", q, k); return 1; }
        }
    }
    printf("%s fuzz: %d Laeufe, %.0f Minuten Ton, %d Werte ueber 24 Bit\n", over ? "FAIL" : "OK  ", runs, runs * (double)blocks * 256 / 44100 / 60, over);
    return over != 0;
}
