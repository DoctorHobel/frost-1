/* SPDX-License-Identifier: MPL-2.0 */
/* FROST-1: die Songstruktur des Generators als JSON (für tests/audit.py): Teile, Phrasen, Übergänge, Riffs je 16tel.
 *   cc -O2 -DEN_HOST -Iapp/dsp -Ibase/include -o gen_probe tests/gen_probe.c -lm
 *   ./gen_probe STYLE SEED [SEED ...] [chaos=N]
 *   ./gen_probe cost STYLE N     N Songstarts wie im Render (für Callgrind: --toggle-collect=gp_starts, gp_steps)
 * Mit -DGP_OLD baut es gegen einen alten Stand ohne Generator v2 (0.3.1, nur der Kostenmodus). */
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#ifdef GP_SRC
#include GP_SRC                           /* (ein anderer Stand der Engine, für den Vergleich) */
#else
#include "../app/dsp/frost.c"
#endif

#ifndef GP_OLD
static void riff_json(int i)
{
    const riff_t *R = &riffs[i];
    int s, L = R->bars * (R->blen ? R->blen : 16), k;
    if (L > RIFF_STEPS) L = RIFF_STEPS;
    printf("{\"slot\":%d,\"kind\":%d,\"bars\":%d,\"blen\":%d,\"meter\":%d,\"base\":%d,\"ops\":%d,\"half\":%d,\"kshow\":%d,\"ch\":[",
           i, R->kind, R->bars, R->blen, R->meter, R->base, R->ops, R->half, R->kshow);
    for (k = 0; k < R->nch; k++) printf("%s%d", k ? "," : "", R->ch[k]);
    printf("],\"cd\":[");
    for (k = 0; k < R->nch; k++) printf("%s%d", k ? "," : "", R->cd[k]);
    printf("],\"root\":[");
    for (s = 0; s < L; s++) printf("%s%d", s ? "," : "", R->root[s]);
    for (k = 0; k < 3; k++) {
        printf("],\"n%d\":[", k);
        for (s = 0; s < L; s++) printf("%s%d", s ? "," : "", R->n[s][k]);
    }
    printf("],\"lead\":[");
    for (s = 0; s < L; s++) printf("%s%d", s ? "," : "", R->lead[s]);
    printf("],\"ring\":[");
    for (s = 0; s < L; s++) printf("%s%d", s ? "," : "", R->ring[s]);
    printf("]}");
}
#endif

/* die Kosten: der Songstart (Struktur und das erste Riff) und die Bauschritte danach (je einer pro Audioblock) */
__attribute__((noinline)) void gp_starts(int n) { int i; for (i = 0; i < n; i++) song_start(1u + (unsigned)i * 7919u); }
#ifndef GP_OLD
__attribute__((noinline)) int gp_step(void) { return v2_work_one(); }
__attribute__((noinline)) int gp_steps(int n) { int i, k = 0; for (i = 0; i < n; i++) { song_start(1u + (unsigned)i * 7919u); while (gp_step()) k++; } return k; }
#endif
static int cost_main(int argc, char **argv)
{
    int st = argc > 2 ? atoi(argv[2]) : 0, n = argc > 3 ? atoi(argv[3]) : 50, i;
    int16_t q[P_NPARAMS];
    en_init();
    en_style_recipe(st, q);
    for (i = 0; i < P_NPARAMS; i++) en_set(i, q[i]);
    gp_starts(n);
#ifndef GP_OLD
    printf("steps %d\n", gp_steps(n));
#endif
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "cost")) return cost_main(argc, argv);
#ifdef GP_OLD
    return 1;
}
#else
    int st = argc > 1 ? atoi(argv[1]) : 0, a, i, k, first = 1, chaos = -1;
    int16_t q[P_NPARAMS];
    for (a = 2; a < argc; a++) sscanf(argv[a], "chaos=%d", &chaos);
    en_init();
    en_style_recipe(st, q);
    for (i = 0; i < P_NPARAMS; i++) en_set(i, q[i]);
    if (chaos >= 0) en_set(P_CHAOS, chaos);
    do_cmds();
    for (i = 0; i < P_NPARAMS; i++) par[i] = par_ui[i];
    printf("[");
    for (a = 2; a < argc; a++) {
        uint32_t seed;
        if (!strncmp(argv[a], "chaos=", 6)) continue;
        seed = (uint32_t)strtoul(argv[a], 0, 10);
        compose(seed);
        printf("%s{\"seed\":%u,\"style\":%d,\"diss\":%.3f,\"dim\":[", first ? "" : ",\n", seed, st, v2_diss);
        for (i = 0, k = 0; i < 12; i++) if (en_chord_quality(i) == 2) printf("%s%d", k++ ? "," : "", i);   /* verminderte Akkorde */
        printf("],\"parts\":[");
        first = 0;
        for (i = 0; i < nparts; i++) {
            const part_t *p = &parts[i];
            { int tm = p->tmul ? p->tmul : 100; float secs = (float)p->bars * (float)riff_blen(&riffs[p->riff % R_N]) * 15.0f / ((float)par[P_TEMPO] * (float)tm * 0.01f);
            printf("%s{\"type\":%d,\"bars\":%d,\"feel\":%d,\"riff\":%d,\"lead\":%d,\"intens\":%d,\"trans\":%d,\"nel\":%d,\"lmask\":%d,\"link\":%d,\"thin\":%d,\"fade\":%d,\"harm\":%d,\"slen\":%d,\"blen\":%d,\"secs\":%.2f,\"el\":[%d,%d,%d,%d]}",
                   i ? "," : "", p->type, p->bars, p->feel, p->riff, p->lead, p->intens, p->trans,
                   p->nel, p->lmask, p->link, p->thin, p->fade, p->harm, p->slen, riff_blen(&riffs[p->riff % R_N]), secs, p->el[0], p->el[1], p->el[2], p->el[3]); }
        }
        printf("],\"riffs\":[");
        for (i = 0, k = 0; i < R_N; i++) {
            if (riffs[i].base == 0xFF) continue;
            printf("%s", k++ ? "," : "");
            riff_json(i);
        }
        printf("]}");
    }
    printf("]\n");
    return 0;
}
#endif
