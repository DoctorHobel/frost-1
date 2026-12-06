/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Jaroslaw Kollar (FROST-1) */
/* Das Projekt: zwei Objekte im Flash. OBJ_PROJ: die Einstellungen, je Stil gemerkt; OBJ_RIFFS: die eigenen Riffs
 * und die gemerkten Songs. Ein anderes Format oder keins: die Standardwerte. Teil des Unity-Builds, nach app.h. */
project_t proj;
riffs_t riffs_store;

int global_par(int p)
{
    return p == P_STYLE || p == P_KEYS || p == P_VOICING || p == P_KRATE || p == P_OWN ||
           p == P_RECLEN || p == P_FXLVL || p == P_FXAUTO || p == P_VOX || p == P_FXREV || p == P_JOURNEY ||
           p == P_SPEAKER || p == P_SLEEP || p == P_LOCT || p == P_SWITCH;
}

void project_defaults(void)
{
    int s;
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    for (s = 0; s < EN_NSTYLES; s++) en_style_recipe(s, proj.slot[s]);
    en_style_recipe(ST_RAW, proj.par);
    proj.pic_after = 1;                                      /* der Mood-Screen nach 10 s */
    proj.leds = 1;
}

static void riffs_defaults(void)
{
    int i;
    for (i = 0; i < (int)sizeof riffs_store; i++) ((uint8_t *)&riffs_store)[i] = 0;
    riffs_store.magic = RIFFS_MAGIC;
}

static int proj_ok(void)
{
    int p;
    if (proj.magic != PROJ_MAGIC || proj.format != PROJ_FORMAT) return 0;
    for (p = 0; p < P_NPARAMS; p++) {
        const en_param_t *q = en_param_info(p);
        if (proj.par[p] < q->lo || proj.par[p] > q->hi) return 0;
    }
    return 1;
}

int project_load(void)
{
    int rc = 0, i;
    if (plat_store_load(OBJ_PROJ, &proj, sizeof proj) != (int)sizeof proj || !proj_ok()) {
        project_defaults();
        rc = -1;
    }
    if (plat_store_load(OBJ_RIFFS, &riffs_store, sizeof riffs_store) != (int)sizeof riffs_store ||
        riffs_store.magic != RIFFS_MAGIC)
        riffs_defaults();
    for (i = 0; i < EN_NOWN; i++) en_own[i] = riffs_store.own[i];
    return rc;
}

int project_save(void)
{
    int p;
    for (p = 0; p < P_NPARAMS; p++)              /* der Stil, der spielt, in sein Fach */
        if (!global_par(p)) proj.slot[proj.par[P_STYLE] % EN_NSTYLES][p] = proj.par[p];
    return plat_store_save(OBJ_PROJ, &proj, sizeof proj);
}

int riffs_save(void)
{
    int i;
    for (i = 0; i < EN_NOWN; i++) riffs_store.own[i] = en_own[i];
    return plat_store_save(OBJ_RIFFS, &riffs_store, sizeof riffs_store);
}

void project_apply(void)
{
    int p;
    for (p = 0; p < P_NPARAMS; p++) en_set(p, proj.par[p]);
}

void project_style(int st)
{
    int p, old = proj.par[P_STYLE] % EN_NSTYLES;
    st = ((st % EN_NSTYLES) + EN_NSTYLES) % EN_NSTYLES;
    for (p = 0; p < P_NPARAMS; p++) if (!global_par(p)) proj.slot[old][p] = proj.par[p];
    for (p = 0; p < P_NPARAMS; p++) if (!global_par(p)) proj.par[p] = proj.slot[st][p];
    proj.par[P_STYLE] = (int16_t)st;
    project_apply();
}

void project_style_reset(void)
{
    int16_t r[P_NPARAMS];
    int p, st = proj.par[P_STYLE] % EN_NSTYLES;
    en_style_recipe(st, r);
    for (p = 0; p < P_NPARAMS; p++) if (!global_par(p)) proj.par[p] = r[p];
    project_apply();
}
