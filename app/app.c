/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Jaroslaw Kollar (FROST-1) */
/* FROST-1 auf fm1-base: der Unity-Teil der App (nach der Plattform kompiliert) und der Leim zwischen dem Vertrag
 * (app.h) und den Teilen: Projekt (project.c), Oberfläche (ui.c), Engine (dsp/frost.c, eigene Einheit, -O2). */
#include "fastmath.h"
#include "project.c"
#include "ui.c"

void app_init(void)
{
    en_init();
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
