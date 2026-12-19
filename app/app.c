/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 DoctorHobel (FROST-1) */
/* FROST-1 auf fm1-base: der Unity-Teil der App (nach der Plattform kompiliert) und der Leim zwischen dem Vertrag
 * (app.h) und den Teilen: Projekt (project.c), Oberfläche (ui.c), Engine (dsp/frost.c, eigene Einheit, -O2). */
#include "fastmath.h"
#include "project.c"
#include "ui.c"

/* der zweite Kern rechnet die Gitarren (fm1-base, docs/SECOND-CORE.md); fällt er aus, rechnet sie der erste */
static int cpu2_take(void (*fn)(uint32_t), uint32_t arg) { return plat_cpu2_on() && plat_cpu2_run(fn, arg); }

void app_init(void)
{
    en_init();
    if (plat_cpu2_set(1) == 0) en_cpu2(cpu2_take, plat_cpu2_wait);
    project_load();
    project_apply();
    en_new_song(666u);
}
void app_render(int32_t *lr, uint32_t n, uint32_t gain_q12) { en_render(lr, n, gain_q12); }
void app_panic(void) { en_panic(); }
void app_ui_init(void) { ui_init(); }
void app_frame(void) { ui_frame(); }
void app_input_only(void) { ui_input_only(); }
void app_say(const char *a, const char *b) { ui_say(a, b); }

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "view")) *got = ui.view;
    else if (!strcmp(what, "splash")) *got = ui.splash;
    else if (!strcmp(what, "scale")) *got = proj.par[P_SCALE];
    else if (!strcmp(what, "prog")) *got = proj.par[P_PROG];
    else if (!strcmp(what, "gain")) *got = proj.par[P_GAIN];
    else if (!strcmp(what, "root")) *got = proj.par[P_ROOT];
    else if (!strcmp(what, "dlvl")) *got = proj.par[P_DLVL];
    else if (!strcmp(what, "faces_2to3")) {              /* Mood-Screen: 2 bis 3 Blitze je 10 s (seit er steht) */
        uint32_t t = plat_ms() - ui.pic_t0;
        float r = t ? (float)ui.face_n * 10000.0f / (float)t : 0.0f;
        printf("  Mood-Blitze: %u in %u ms (%.1f je 10 s)\n", (unsigned)ui.face_n, (unsigned)t, r);
        *got = r >= 1.8f && r <= 3.2f;
    }
    else if (!strcmp(what, "cmask")) *got = proj.par[P_CMASK];
    else if (!strcmp(what, "keysmode")) *got = proj.par[P_KEYS];
    else if (!strcmp(what, "keynotes")) { int k, n = 0; for (k = 0; k < NKEYS; k++) n += ui.key_note[k] != 0; *got = n; }   /* Tasten, die gerade einen Ton halten */
    else if (!strcmp(what, "msg_riff")) *got = ui.msg[0][0] == 'R' && ui.msg[0][5] == 'S';   /* "RIFF SAVED" steht da */
    else if (!strcmp(what, "migrate_v1")) {              /* ein Speicherstand von 0.1-beta: lädt er? (stellt danach zurück) */
        static project_v1_t o;
        project_t keep = proj;
        int p, s, ok;
        o.magic = PROJ_MAGIC; o.format = 1u; o.pic_after = 2; o.leds = 1;
        { int16_t r[P_NPARAMS]; en_style_recipe(ST_SYMPH, r); for (p = 0; p < V1_NP; p++) o.par[p] = r[p]; }
        o.par[P_STYLE] = ST_SYMPH; o.par[P_TEMPO] = 123; o.par[P_SCALE] = 2; o.par[P_GLVL] = 44;
        for (s = 0; s < EN_NSTYLES; s++) { int16_t r[P_NPARAMS]; en_style_recipe(s, r); for (p = 0; p < V1_NP; p++) o.slot[s][p] = r[p]; }
        ok = project_from_v1(&o) == 0 && proj.par[P_TEMPO] == 123 && proj.par[P_STYLE] == ST_SYMPH &&
             proj.par[P_CMASK] == (int16_t)en_scale_mask(2) && proj.par[P_SWITCH] == 0 && proj.pic_after == 3 &&
             proj.slot[ST_GAZE][P_CMASK] == (int16_t)en_scale_mask(proj.slot[ST_GAZE][P_SCALE]) &&
             proj.par[P_GLVL2] == 44;                        /* (Gitarre 2 = der alte Gitarrenpegel, nicht 75) */
        o.format = 7u;
        ok = ok && project_from_v1(&o) != 0;                 /* ein fremdes Format: nicht übernommen */
        proj = keep;
        *got = ok;
    }
    else if (!strcmp(what, "migrate_v2")) {              /* ein Speicherstand von 0.2-beta: alles bleibt, die Folge wird Auto */
        static project_v2_t o;
        project_t keep = proj;
        int p, s, ok;
        o.magic = PROJ_MAGIC; o.format = 2u; o.pic_after = 3; o.leds = 0;
        { int16_t r[P_NPARAMS]; en_style_recipe(ST_DSBM, r); for (p = 0; p < V2_NP; p++) o.par[p] = r[p]; }
        o.par[P_STYLE] = ST_DSBM; o.par[P_TEMPO] = 77; o.par[P_SCALE] = SC_CUSTOM; o.par[P_CMASK] = 0x0A9; o.par[P_SWITCH] = 2;
        for (s = 0; s < EN_NSTYLES; s++) { int16_t r[P_NPARAMS]; en_style_recipe(s, r); for (p = 0; p < V2_NP; p++) o.slot[s][p] = r[p]; }
        o.slot[ST_GAZE][P_TEMPO] = 141;
        ok = project_from_v2(&o) == 0 && proj.par[P_TEMPO] == 77 && proj.par[P_STYLE] == ST_DSBM && proj.par[P_CMASK] == 0x0A9 &&
             proj.par[P_SWITCH] == 2 && proj.par[P_PROG] == 0 && proj.slot[ST_GAZE][P_TEMPO] == 141 && proj.slot[ST_GAZE][P_PROG] == 0 &&
             proj.pic_after == 3 && proj.leds == 0;
        o.format = 1u;
        ok = ok && project_from_v2(&o) != 0;
        proj = keep;
        *got = ok;
    }
    else if (!strcmp(what, "migrate_v3")) {              /* ein Speicherstand von 0.3.1-beta: alles bleibt */
        static project_v3_t o;
        project_t keep = proj;
        int p, s, ok;
        o.magic = PROJ_MAGIC; o.format = 3u; o.pic_after = 2; o.leds = 1;
        { int16_t r[P_NPARAMS]; en_style_recipe(ST_ATMO, r); for (p = 0; p < V3_NP; p++) o.par[p] = r[p]; }
        o.par[P_STYLE] = ST_ATMO; o.par[P_TEMPO] = 151; o.par[P_PROG] = 3; o.par[P_SWITCH] = 1;
        for (s = 0; s < EN_NSTYLES; s++) { int16_t r[P_NPARAMS]; en_style_recipe(s, r); for (p = 0; p < V3_NP; p++) o.slot[s][p] = r[p]; }
        o.slot[ST_RAW][P_PROG] = 5;
        ok = project_from_v3(&o) == 0 && proj.par[P_TEMPO] == 151 && proj.par[P_STYLE] == ST_ATMO && proj.par[P_PROG] == 3 &&
             proj.par[P_SWITCH] == 1 && proj.slot[ST_RAW][P_PROG] == 5 && proj.pic_after == 2 && proj.leds == 1;
        o.format = 2u;
        ok = ok && project_from_v3(&o) != 0;
        proj = keep;
        *got = ok;
    }
    else if (!strcmp(what, "migrate_v5")) {              /* ein Speicherstand von 0.6-beta: alles bleibt, Gitarre 2 = Gitarren, Vocals neu */
        static project_v3_t o;
        project_t keep = proj;
        int p, s, ok;
        o.magic = PROJ_MAGIC; o.format = 5u; o.pic_after = 1; o.leds = 1;
        { int16_t r[P_NPARAMS]; en_style_recipe(ST_RAW, r); for (p = 0; p < V3_NP; p++) o.par[p] = r[p]; }
        o.par[P_GLVL] = 41; o.par[P_TEMPO] = 201;
        for (s = 0; s < EN_NSTYLES; s++) { int16_t r[P_NPARAMS]; en_style_recipe(s, r); for (p = 0; p < V3_NP; p++) o.slot[s][p] = r[p]; }
        o.slot[ST_ATMO][P_GLVL] = 33;
        ok = project_from_v3(&o) == 0 && proj.par[P_TEMPO] == 201 && proj.par[P_GLVL] == 41 && proj.par[P_GLVL2] == 41 &&
             proj.slot[ST_ATMO][P_GLVL2] == 33 && proj.par[P_VMODE] == 1 && proj.slot[ST_NIGHT][P_VMODE] == 0;
        o.par[P_STYLE] = ST_NIGHT;                           /* aktiv Nightwatch: die neuen Werte von Nightwatch (Vocals aus), nicht von Raw */
        ok = ok && project_from_v3(&o) == 0 && proj.par[P_VMODE] == 0 && proj.par[P_STYLE] == ST_NIGHT;
        proj = keep;
        *got = ok;
    }
    else if (!strcmp(what, "migrate_v4")) {              /* ein Speicherstand von 0.4-beta: alles bleibt, der Generator-Schalter fällt weg */
        static project_v4_t o;
        project_t keep = proj;
        int p, s, ok;
        o.magic = PROJ_MAGIC; o.format = 4u; o.pic_after = 3; o.leds = 0;
        { int16_t r[P_NPARAMS]; en_style_recipe(ST_GAZE, r); for (p = 0; p < V3_NP; p++) o.par[p] = r[p]; }
        o.par[P_STYLE] = ST_GAZE; o.par[P_TEMPO] = 162; o.par[P_PROG] = 2; o.par[P_SLEEP] = 2; o.par[V4_NP - 1] = 0;
        for (s = 0; s < EN_NSTYLES; s++) { int16_t r[P_NPARAMS]; en_style_recipe(s, r); for (p = 0; p < V3_NP; p++) o.slot[s][p] = r[p]; o.slot[s][V4_NP - 1] = 1; }
        o.slot[ST_DSBM][P_TEMPO] = 71; o.slot[ST_NIGHT][P_PROG] = 4;
        ok = project_from_v4(&o) == 0 && proj.par[P_TEMPO] == 162 && proj.par[P_STYLE] == ST_GAZE && proj.par[P_PROG] == 2 &&
             proj.par[P_SLEEP] == 2 && proj.slot[ST_DSBM][P_TEMPO] == 71 && proj.slot[ST_NIGHT][P_PROG] == 4 &&
             proj.slot[ST_NIGHT][P_TEMPO] == o.slot[ST_NIGHT][P_TEMPO] && proj.pic_after == 3 && proj.leds == 0;
        o.format = 3u;
        ok = ok && project_from_v4(&o) != 0;
        proj = keep;
        *got = ok;
    }
    else if (!strcmp(what, "pending")) *got = pend_any() ? 1 + ui.pend_armed : 0;
    else if (!strcmp(what, "playing")) *got = en_st.playing;
    else if (!strcmp(what, "stopping")) *got = en_st.stopping;
    else if (!strcmp(what, "style")) *got = proj.par[P_STYLE];
    else if (!strcmp(what, "tempo")) *got = proj.par[P_TEMPO];
    else if (!strcmp(what, "keys_own")) *got = en_st.keys_own;
    else if (!strcmp(what, "fx")) *got = (int)en_st.fx_on;
    else if (!strcmp(what, "part")) *got = en_st.part_i;
    else if (!strcmp(what, "bann")) *got = en_st.bann;
    else if (!strcmp(what, "dirty")) *got = ui.dirty;
    else if (!strcmp(what, "own0")) *got = en_own[0].bars;
    else if (!strcmp(what, "seed")) *got = (int)en_st.seed;
    else if (!strcmp(what, "steps")) *got = (int)en_st.steps;
    else if (!strcmp(what, "loct")) *got = proj.par[P_LOCT];
    else if (!strcmp(what, "vox")) *got = en_st.vox_on;
    else if (!strcmp(what, "choir")) *got = en_st.choir_on;
    else if (!strcmp(what, "ptype")) *got = en_st.part_type[en_st.part_i % 16];
    else return 0;
    return 1;
}
#endif
