/* FROST-1: die Engine ohne Oberfläche als WAV (Hörproben, Pegel, Rechenzeit).
 *   cc -O2 -DEN_HOST -Iapp/dsp -Ibase/include -o sketch tools/sketch.c app/dsp/frost.c
 *   ./sketch STYLE SECONDS out.wav [SEED] ["t=SEC cmd" ...] (Befehle: fxon=N, fxoff=N, keyon=NOTE, keyoff=NOTE,
 *   part=P, set=P:V, rec, next, vocals) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include "frost.h"
static void wr16(FILE *f, int v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); }
static void wr32(FILE *f, int v) { wr16(f, v & 0xFFFF); wr16(f, (v >> 16) & 0xFFFF); }
int main(int argc, char **argv)
{
    int style = argc > 1 ? atoi(argv[1]) : 0;
    float secs = argc > 2 ? (float)atof(argv[2]) : 30.0f;
    const char *out = argc > 3 ? argv[3] : "frost.wav";
    unsigned seed = argc > 4 ? (unsigned)strtoul(argv[4], 0, 10) : 666u;
    int16_t p[P_NPARAMS];
    int i, a;
    en_init();
    en_style_recipe(style, p);
    for (i = 0; i < P_NPARAMS; i++) en_set(i, p[i]);
    en_out(1);                                        /* Kopfhörer: voller Klang */
    en_new_song(seed);
    en_play(1);                                       /* (seit 0.2: nichts spielt von selbst) */
    long total = (long)(secs * 44100.0f), done = 0;
    FILE *f = fopen(out, "wb");
    fwrite("RIFF", 1, 4, f); wr32(f, 36 + (int)total * 4); fwrite("WAVEfmt ", 1, 8, f);
    wr32(f, 16); wr16(f, 1); wr16(f, 2); wr32(f, 44100); wr32(f, 44100 * 4); wr16(f, 4); wr16(f, 16);
    fwrite("data", 1, 4, f); wr32(f, (int)total * 4);
    int32_t buf[512];
    double peak = 0;
    clock_t c0 = clock();
    int ev = 5;
    while (done < total) {
        float t = (float)done / 44100.0f;
        for (a = ev; a < argc; a++) {                 /* "t=SEC cmd=..." einmal */
            float at; char cmd[64];
            if (argv[a][0] == '!' ) continue;
            if (sscanf(argv[a], "t=%f %63s", &at, cmd) == 2 && t >= at) {
                int x, y;
                if (sscanf(cmd, "fxon=%d", &x) == 1) en_fx(x, 1);
                else if (sscanf(cmd, "fxoff=%d", &x) == 1) en_fx(x, 0);
                else if (sscanf(cmd, "keyon=%d", &x) == 1) en_key(x, 1);
                else if (sscanf(cmd, "keyoff=%d", &x) == 1) en_key(x, 0);
                else if (sscanf(cmd, "part=%d", &x) == 1) en_part_req(x);
                else if (sscanf(cmd, "set=%d:%d", &x, &y) == 2) en_set(x, y);
                else if (!strcmp(cmd, "rec")) en_rec(1);
                else if (!strcmp(cmd, "next")) en_next_part();
                else if (!strcmp(cmd, "vocals")) en_vocals(1);
                argv[a][0] = '!';
            }
        }
        long n = total - done > 256 ? 256 : total - done;
        en_render(buf, (uint32_t)n, 4096);
        for (i = 0; i < n * 2; i++) {
            double v = buf[i] / 8388608.0; if (v < 0 ? -v : v) {} if ((v < 0 ? -v : v) > peak) peak = v < 0 ? -v : v;
            int s = (int)(v * 32767.0); if (s > 32767) s = 32767; if (s < -32768) s = -32768; wr16(f, s);
        }
        done += n;
        { static double gr_sum; static long gr_n; static float gr_min = 1; gr_sum += en_st.lim_gr; gr_n++; if (en_st.lim_gr < gr_min) gr_min = en_st.lim_gr; if (done >= total) printf("Limiter: Mittel %.1f dB, Maximum %.1f dB Absenkung\n", 20*log10(gr_sum/gr_n), 20*log10(gr_min)); }
    }
    fclose(f);
    double cpu = (double)(clock() - c0) / CLOCKS_PER_SEC;
    if (en_own_new) { int s2; printf("Rekorder: Slot %d, %d Takte, Schritte:", en_own_new, en_own[en_own_new - 1].bars); for (s2 = 0; s2 < 64; s2 += 8) printf(" %d/%d/%d", en_own[en_own_new - 1].n[s2][0], en_own[en_own_new - 1].n[s2][1], en_own[en_own_new - 1].n[s2][2]); printf("\n"); }
    printf("%s: %.1f s, Stil %d, Seed %u, Peak %.3f, Titel \"%s\", Teile %d, Rechenzeit %.2f s (%.1f%% Echtzeit)\n",
           out, secs, style, seed, peak, (const char *)en_st.title, en_st.nparts, cpu, 100.0 * cpu / secs);
    return 0;
}
