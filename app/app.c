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
#include "../tests/rec08.h"                  /* echte Exact-Aufnahmen aus 0.8 (6/8, 3/4, 4/4) für den Lade-Test */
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
             proj.slot[ST_ATMO][P_GLVL2] == 33 && proj.par[P_VMODE] == 0 && proj.slot[ST_NIGHT][P_VMODE] == 0 &&   /* (0.9: Vocal-Ebene aus) */
             proj.par[P_ACCENT] == 2 && proj.slot[ST_DSBM][P_ACCENT] == 1 && proj.slot[ST_NIGHT][P_ACCENT] == 0 && proj.par[P_POOL] == 0;
        o.par[P_STYLE] = ST_NIGHT;                           /* aktiv Nightwatch: die neuen Werte von Nightwatch (Vocals aus), nicht von Raw */
        ok = ok && project_from_v3(&o) == 0 && proj.par[P_VMODE] == 0 && proj.par[P_STYLE] == ST_NIGHT;
        proj = keep;
        *got = ok;
    }
    else if (!strcmp(what, "migrate_v6")) {              /* ein Speicherstand von 0.8-beta: Growl -> Aus, Wechsel -> Whisper, Akzente vom Stil */
        static project_v6_t o;
        project_t keep = proj;
        int p, s, ok;
        o.magic = PROJ_MAGIC; o.format = 6u; o.pic_after = 4; o.leds = 1;
        { int16_t r[P_NPARAMS]; en_style_recipe(ST_RAW, r); for (p = 0; p < V6_NP; p++) o.par[p] = r[p]; }
        o.par[P_VMODE] = 2; o.par[P_TEMPO] = 203; o.par[P_GLVL2] = 52;
        for (s = 0; s < EN_NSTYLES; s++) { int16_t r[P_NPARAMS]; en_style_recipe(s, r); for (p = 0; p < V6_NP; p++) o.slot[s][p] = r[p]; o.slot[s][P_VMODE] = (int16_t)(s & 3); }
        ok = project_from_v6(&o) == 0 && proj.par[P_TEMPO] == 203 && proj.par[P_GLVL2] == 52 && proj.par[P_VMODE] == 0 &&
             proj.slot[0][P_VMODE] == 0 && proj.slot[1][P_VMODE] == 1 && proj.slot[2][P_VMODE] == 0 && proj.slot[3][P_VMODE] == 1 &&
             proj.par[P_ACCENT] == 2 && proj.slot[ST_DSBM][P_ACCENT] == 1 && proj.slot[ST_NIGHT][P_ACCENT] == 0 &&
             proj.par[P_POOL] == 0 && proj.par[P_OUTLVL] == 0 && proj.par[P_CLICK] == 0 && proj.pic_after == 4;
        o.format = 5u;
        ok = ok && project_from_v6(&o) != 0;
        proj = keep;
        *got = ok;
    }
    else if (!strcmp(what, "migrate_matrix")) {          /* Testmatrix (Audit 0.8): 0.6 (Format 5) und 0.8 (Format 6) aus dem Speicher laden,
                                                            alle Stilplätze verschieden, volle Riffbank mit Exact-Riffs, Favoriten */
        static union { project_v3_t v5; project_v6_t v6; } o;
        static riffs_t rk;
        project_t keep = proj; riffs_t rkeep = riffs_store; en_riff_t okeep[EN_NOWN];
        int p, s, f, i, ok = 1;
        for (i = 0; i < EN_NOWN; i++) okeep[i] = en_own[i];
        rk.magic = RIFFS_MAGIC;
        for (i = 0; i < EN_NOWN; i++) {                      /* volle Bank: 4 Takte, tiefe Exact-Riffs (rsv: Bit 0 + Oktaven) */
            int st; rk.own[i].bars = (uint8_t)(i & 1 ? 2 : 4); rk.own[i].rsv = (uint8_t)(i & 1 ? 0 : 0x81 | (i % 3) << 1 | (i % 3) << 5);   /* (Exact wie 0.8: 0x80 Taktart, Bit 0, Oktaven) */
            for (st = 0; st < EN_RIFF_STEPS; st++) { rk.own[i].n[st][0] = (int8_t)(st % 5 == 4 ? -1 : 40 + (st + i) % 12); rk.own[i].n[st][1] = -1; rk.own[i].n[st][2] = (int8_t)(52 + i); }
        }
        for (i = 0; i < NFAV; i++) { rk.fav[i].seed = 5000u + (uint32_t)i * 77u; rk.fav[i].style = (uint8_t)(i % 6); rk.fav[i].used = (uint8_t)(i != 3); }
        for (f = 5; f <= 6; f++) {
            int np = f == 5 ? V3_NP : V6_NP, n = f == 5 ? (int)sizeof(project_v3_t) : (int)sizeof(project_v6_t);
            int16_t *par = f == 5 ? o.v5.par : o.v6.par, *slot = f == 5 ? &o.v5.slot[0][0] : &o.v6.slot[0][0];
            if (f == 5) { o.v5.magic = PROJ_MAGIC; o.v5.format = 5u; o.v5.pic_after = 2; o.v5.leds = 1; }
            else { o.v6.magic = PROJ_MAGIC; o.v6.format = 6u; o.v6.pic_after = 2; o.v6.leds = 1; }
            for (s = 0; s < EN_NSTYLES; s++) {
                int16_t r[P_NPARAMS]; en_style_recipe(s, r);
                for (p = 0; p < np; p++) slot[s * np + p] = r[p];
                slot[s * np + P_TEMPO] = (int16_t)(100 + s); slot[s * np + P_GAIN] = (int16_t)(10 + s); slot[s * np + P_ROOT] = (int16_t)s;
                if (f == 6) slot[s * np + P_VMODE] = (int16_t)(s & 3);
            }
            for (p = 0; p < np; p++) par[p] = slot[ST_ATMO * np + p];
            par[P_STYLE] = ST_ATMO; par[P_FXAUTO] = 33;
            plat_store_save(OBJ_PROJ, &o, n);
            plat_store_save(OBJ_RIFFS, &rk, sizeof rk);
            if (project_load() != 0) { ok = 0; printf("  Matrix Format %d: nicht geladen\n", f); }
            for (s = 0; s < EN_NSTYLES; s++) {
                int16_t want = f == 6 ? (int16_t)((s & 3) == 1 || (s & 3) == 3) : 0;
                if (proj.slot[s][P_TEMPO] != 100 + s || proj.slot[s][P_GAIN] != 10 + s || proj.slot[s][P_ROOT] != s || proj.slot[s][P_VMODE] != want) {
                    ok = 0; printf("  Matrix Format %d: Stilplatz %d falsch\n", f, s);
                }
            }
            if (proj.par[P_STYLE] != ST_ATMO || proj.par[P_FXAUTO] != 33 || proj.par[P_TEMPO] != 100 + ST_ATMO) { ok = 0; printf("  Matrix Format %d: aktiver Stil falsch\n", f); }
            for (i = 0; i < EN_NOWN; i++) {
                const uint8_t *a = (const uint8_t *)&en_own[i], *b = (const uint8_t *)&rk.own[i]; unsigned k;
                for (k = 0; k < sizeof(en_riff_t); k++) if (a[k] != b[k]) { ok = 0; printf("  Matrix Format %d: Riff %d verändert\n", f, i); break; }
            }
            for (i = 0; i < NFAV; i++) if (riffs_store.fav[i].seed != rk.fav[i].seed || riffs_store.fav[i].used != rk.fav[i].used) { ok = 0; printf("  Matrix: Favorit %d verändert\n", i); }
        }
        proj = keep; riffs_store = rkeep; for (i = 0; i < EN_NOWN; i++) en_own[i] = okeep[i];
        project_save(); riffs_save();
        *got = ok;
    }
    else if (!strcmp(what, "exact08_store")) {           /* Speicherstand 0.8 (Format 6) mit echten Exact-Riffs in den Speicher legen */
        static project_v6_t o; static riffs_t rk;
        int p, s, i;
        o.magic = PROJ_MAGIC; o.format = 6u; o.pic_after = 1; o.leds = 1;
        for (s = 0; s < EN_NSTYLES; s++) { int16_t r[P_NPARAMS]; en_style_recipe(s, r); for (p = 0; p < V6_NP; p++) o.slot[s][p] = r[p]; }
        for (p = 0; p < V6_NP; p++) o.par[p] = o.slot[ST_DSBM][p];
        memset(&rk, 0, sizeof rk); rk.magic = RIFFS_MAGIC;
        for (i = 0; i < (int)(sizeof REC08 / sizeof REC08[0]); i++) memcpy(&rk.own[i], REC08[i].bytes, sizeof(en_riff_t));
        *got = plat_store_save(OBJ_PROJ, &o, sizeof o) == 0 && plat_store_save(OBJ_RIFFS, &rk, sizeof rk) == 0;
    }
    else if (!strcmp(what, "exact08_check")) {           /* nach dem Neustart: Riffs Byte für Byte wie aufgenommen (Tonhöhe, Pausen, Taktart) */
        int i, ok = proj.format == PROJ_FORMAT;
        for (i = 0; i < (int)(sizeof REC08 / sizeof REC08[0]); i++) if (memcmp(&en_own[i], REC08[i].bytes, sizeof(en_riff_t))) ok = 0;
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
    else if (!strcmp(what, "dimmed")) {                  /* abgedunkelte Regler der Seite (Bits K1..K4) */
        int k, m = 0;
        for (k = 0; k < 4; k++) { int p = PAGE_PAR[ui.view][k]; if (p >= 0 && knob_hint(p)) m |= 1 << k; }
        *got = m;
    }
    else if (!strcmp(what, "slot")) *got = ui.fav_slot;
    else if (!strcmp(what, "favs")) { int k, m = 0; for (k = 0; k < NFAV; k++) if (riffs_store.fav[k].used) m |= 1 << k; *got = m; }
    else if (!strcmp(what, "keyoff")) *got = en_st.key_off;
    else if (!strcmp(what, "chaos")) *got = proj.par[P_CHAOS];
    else if (!strcmp(what, "minor")) *got = proj.par[P_MINOR];
    else if (!strcmp(what, "form")) *got = en_st.form;
    else if (!strcmp(what, "bars")) { int k, n = 0; for (k = 0; k < en_st.nparts; k++) n += en_st.part_bars[k]; *got = n; }   /* Takte des Songs */
    else if (!strcmp(what, "dark")) *got = ui.dark;
    else if (!strcmp(what, "rev")) *got = proj.par[P_REV];
    else if (!strcmp(what, "own7mark")) *got = riffs_store.own[EN_NOWN - 1].bars;
    else if (!strcmp(what, "logo_ok")) *got = logo_seed == en_st.seed && logo_style == en_st.song_style;
    else if (!strcmp(what, "song_other")) *got = en_st.seed != 666u;   /* nicht mehr der erste Song */
    else if (!strcmp(what, "mark_seed") || !strcmp(what, "seed_marked")) {   /* den Seed merken, später vergleichen */
        static uint32_t m;
        if (what[0] == 'm') m = en_st.seed;
        *got = m == en_st.seed;
    }
    else if (!strcmp(what, "print_seed")) { printf("  seed %08x\n", (unsigned)en_st.seed); *got = 1; }
    else if (!strcmp(what, "steady_songs")) { extern int en_entropy_off; en_entropy_off = 1; *got = 1; }   /* Klangvergleiche: immer dieselbe Songfolge */
    else if (!strcmp(what, "consistent")) {               /* Oberfläche und Engine haben dieselben Werte, der Song gehört zum Stil */
        int k, ok = proj.par[P_STYLE] == en_st.song_style;
        for (k = 0; k < P_NPARAMS; k++) if (en_get(k) != proj.par[k]) ok = 0;
        *got = ok;
    }
    else if (!strcmp(what, "bad_prog")) { proj.par[P_PROG] = 8; *got = 1; }   /* (eine Folge, die nur Raw hat) */
    else if (!strcmp(what, "old_fav")) {                  /* Platz 1 wie von 0.9.2: Seed, Stil, Songform 1, keine Werte dazu */
        riffs_store.fav[0].seed = 666u; riffs_store.fav[0].style = 0; riffs_store.fav[0].used = 1;
        riffs_store.fav[0].rsv[0] = 1; riffs_store.fav[0].rsv[1] = 0;
        *got = riffs_save() == 0;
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
