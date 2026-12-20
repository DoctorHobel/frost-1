/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 DoctorHobel (FROST-1)
 * Erzeugt tests/rec08.h: gegen den Stand 0.8-beta (38bcb4e) bauen: cc -DEN_HOST -I<0.8>/app/dsp -Ibase/include tests/rec08.c -lm */
/* Echte Exact-Aufnahmen mit 0.8 (38bcb4e): F3 gehalten, im 2. Takt Pause; je Taktart 6/8 und 3/4 (und 4/4).
 * Ausgabe: C-Kopf mit den en_riff_t-Bytes und den Erwartungen (gespielter Ton, Taktart). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "frost.c"
int main(void)
{
    static const int ST[] = {ST_DSBM, ST_GAZE, ST_NIGHT, ST_ATMO, ST_RAW, ST_SYMPH};
    int want[3] = {M_68, M_34, M_44}, w, found = 0;
    printf("/* erzeugt mit tests/rec08.c gegen 38bcb4e (0.8-beta): echte Exact-Aufnahmen, F3, Pause im 2. Takt */\n");
    printf("typedef struct { int8_t live; uint8_t meter; uint8_t bytes[sizeof(en_riff_t)]; } rec08_t;\nstatic const rec08_t REC08[] = {\n");
    for (w = 0; w < 3; w++) {
        int si, ok = 0; uint32_t seed;
        for (si = 0; si < 6 && !ok; si++) for (seed = 1; seed < 400 && !ok; seed++) {
            int16_t q[P_NPARAMS]; int32_t buf[512]; int i;
            en_init(); en_style_recipe(ST[si], q); for (i = 0; i < P_NPARAMS; i++) en_set(i, q[i]);
            en_set(P_FXAUTO, 0); en_set(P_VMODE, 0); en_set(P_KEYS, KEYS_HOLD); en_set(P_VOICING, VO_EXACT); en_set(P_RECLEN, 0);
            memset(en_own, 0, sizeof en_own); en_own_new = 0;
            en_new_song(seed); en_play(1);
            for (i = 0; i < 44100 * 3 / 256; i++) en_render(buf, 256, 4096);
            if (en_st.meter != (want[w] == M_68 ? 2 : want[w] == M_34 ? 1 : 0)) continue;
            en_key(53, 1); en_rec(1);
            int8_t live[3] = {-1, -1, -1}; int got = 0, rel = 0; long nf = 0;
            while (nf < 44100L * 20 && !en_own_new) {
                en_render(buf, 256, 4096); nf += 256;
                if (rec_state == 2 && !got) { key_voicing(live); got = 1; }
                if (rec_state == 2 && !rel && rec_step >= rec_len / 2 + 2) { en_key(53, 0); rel = 1; }
            }
            if (!(en_own_new > 0 && en_own_new != 0xFF)) continue;
            const en_riff_t *o = &en_own[en_own_new - 1];
            if (((o->rsv >> 5) & 3) != want[w] || (o->rsv & 0x81) != 0x81) continue;
            ok = 1; found++;
            printf("    {%d, %d, {", live[0], want[w]);
            for (i = 0; i < (int)sizeof(en_riff_t); i++) printf("%s%u", i ? "," : "", ((const uint8_t *)o)[i]);
            printf("}},   /* %s Seed %u, rsv 0x%02x, Taktart %d */\n", EN_STYLE_NAME[ST[si]], seed, o->rsv, want[w]);
        }
    }
    printf("};\n");
    fprintf(stderr, "%d Aufnahmen\n", found);
    return 0;
}
