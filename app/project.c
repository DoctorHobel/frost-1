/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 DoctorHobel (FROST-1) */
/* Das Projekt: zwei Objekte im Flash. OBJ_PROJ: die Einstellungen, je Stil gemerkt; OBJ_RIFFS: die eigenen Riffs
 * und die gemerkten Songs. Ein anderes Format oder keins: die Standardwerte. Teil des Unity-Builds, nach app.h. */
project_t proj;
riffs_t riffs_store;

int global_par(int p)
{
    return p == P_STYLE || p == P_KEYS || p == P_VOICING || p == P_KRATE || p == P_OWN ||
           p == P_RECLEN || p == P_FXLVL || p == P_FXAUTO || p == P_VOX || p == P_FXREV || p == P_JOURNEY ||
           p == P_SPEAKER || p == P_SLEEP || p == P_LOCT || p == P_SWITCH || p == P_POOL || p == P_OUTLVL || p == P_CLICK;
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

/* Speicherstand von 0.1-beta (Format 1): 45 Werte, ohne Wechsel und Custom-Maske, Mood-Zeiten 30 s .. 3 min.
 * Übernimmt alles, was es schon gab; die Maske wird die der Skala des Stils. 0: übernommen */
#define V1_NP 45
typedef struct {
    uint32_t magic, format;
    int16_t par[V1_NP];
    int16_t slot[EN_NSTYLES][V1_NP];
    uint8_t pic_after, leds, rsv[14];
} project_v1_t;
/* Speicherstand von 0.2-beta (Format 2): 47 Werte, ohne die Akkordfolge (die wird Auto) */
#define V2_NP 47
typedef struct {
    uint32_t magic, format;
    int16_t par[V2_NP];
    int16_t slot[EN_NSTYLES][V2_NP];
    uint8_t pic_after, leds, rsv[14];
} project_v2_t;
typedef char v2_np_ok[P_PROG == V2_NP ? 1 : -1];        /* Format 2 endet genau vor der Akkordfolge */
/* Speicherstand von 0.3-beta / 0.3.1-beta (Format 3) und von 0.5-beta / 0.6-beta (Format 5): 48 Werte, bis zur Akkordfolge
 * dieselben wie heute; Gitarre 2 bekommt den Pegel der Gitarren, Vocals das Rezept des Stils */
#define V3_NP 48
typedef struct {
    uint32_t magic, format;
    int16_t par[V3_NP];
    int16_t slot[EN_NSTYLES][V3_NP];
    uint8_t pic_after, leds, rsv[14];
} project_v3_t;
typedef char v3_np_ok[P_GLVL2 == V3_NP ? 1 : -1];       /* Format 3 und 5 enden genau vor dem Mixer */
/* Speicherstand von 0.4-beta (Format 4): 49 Werte, der letzte war der Generator-Schalter (fällt weg) */
#define V4_NP 49
typedef struct {
    uint32_t magic, format;
    int16_t par[V4_NP];
    int16_t slot[EN_NSTYLES][V4_NP];
    uint8_t pic_after, leds, rsv[14];
} project_v4_t;
/* Speicherstand von 0.7 / 0.8-beta (Format 6): 53 Werte, bis zu den Vocals dieselben wie heute; Stimme Growl -> Aus,
 * Wechsel -> Whisper (0.9: Growl ist gestrichen); Akzente vom Rezept des Stils, Auto pool, Out level, Click wie neu */
#define V6_NP 53
typedef struct {
    uint32_t magic, format;
    int16_t par[V6_NP];
    int16_t slot[EN_NSTYLES][V6_NP];
    uint8_t pic_after, leds, rsv[14];
} project_v6_t;
typedef char v6_np_ok[P_ACCENT == V6_NP ? 1 : -1];      /* Format 6 endet genau vor den Akzenten */
static int16_t mask_of(const int16_t *p) { return (int16_t)en_scale_mask(p[P_SCALE] == SC_CUSTOM ? 0 : p[P_SCALE]); }
static void take_old(const int16_t *par, const int16_t *slot, int np)   /* die ersten np Werte übernehmen, der Rest wie neu */
{
    int p, s;
    project_defaults();
    for (p = 0; p < np; p++) {
        proj.par[p] = par[p];
        for (s = 0; s < EN_NSTYLES; s++) proj.slot[s][p] = slot[s * np + p];
    }
}
static void glvl2_from_glvl(void);
static void new_from_style(int np)                      /* Werte, die das alte Format nicht kannte: vom aktiven Stil (bis 20.12.: von Raw) */
{
    int p, st = ((proj.par[P_STYLE] % EN_NSTYLES) + EN_NSTYLES) % EN_NSTYLES;
    for (p = np; p < P_NPARAMS; p++) if (!global_par(p)) proj.par[p] = proj.slot[st][p];
}
static int old_ok(void)
{
    int p, s;
    if (!proj_ok()) { project_defaults(); return -1; }
    for (s = 0; s < EN_NSTYLES; s++)                         /* (die Fächer prüft proj_ok nicht: hier) */
        for (p = 0; p < P_NPARAMS; p++) {
            const en_param_t *q = en_param_info(p);
            if (proj.slot[s][p] < q->lo || proj.slot[s][p] > q->hi) { project_defaults(); return -1; }
        }
    return 0;
}
static int project_from_v1(const project_v1_t *o)
{
    int s;
    if (o->magic != PROJ_MAGIC || o->format != 1u) return -1;
    take_old(o->par, &o->slot[0][0], V1_NP);
    new_from_style(V1_NP);
    glvl2_from_glvl();                                   /* (bis 20.12.: Gitarre 2 auf 75) */
    proj.par[P_CMASK] = mask_of(proj.par);
    for (s = 0; s < EN_NSTYLES; s++) proj.slot[s][P_CMASK] = mask_of(proj.slot[s]);
    proj.pic_after = (uint8_t)(o->pic_after ? (o->pic_after > 3 ? 4 : o->pic_after + 1) : 0);
    proj.leds = o->leds;
    return old_ok();
}
static int project_from_v2(const project_v2_t *o)
{
    if (o->magic != PROJ_MAGIC || o->format != 2u) return -1;
    take_old(o->par, &o->slot[0][0], V2_NP);
    new_from_style(V2_NP);
    glvl2_from_glvl();
    proj.pic_after = o->pic_after;
    proj.leds = o->leds;
    return old_ok();
}

static void glvl2_from_glvl(void)                       /* (Format 1..5: ein Pegel für beide Gitarren) */
{
    int s;
    proj.par[P_GLVL2] = proj.par[P_GLVL];
    for (s = 0; s < EN_NSTYLES; s++) proj.slot[s][P_GLVL2] = proj.slot[s][P_GLVL];
}
static int project_from_v3(const project_v3_t *o)
{
    if (o->magic != PROJ_MAGIC || (o->format != 3u && o->format != 5u)) return -1;
    take_old(o->par, &o->slot[0][0], V3_NP);
    new_from_style(V3_NP);
    glvl2_from_glvl();
    proj.pic_after = o->pic_after;
    proj.leds = o->leds;
    return old_ok();
}

static int project_from_v4(const project_v4_t *o)
{
    int p, s;
    if (o->magic != PROJ_MAGIC || o->format != 4u) return -1;
    project_defaults();
    for (p = 0; p < V3_NP; p++) {                            /* die ersten 48 Werte; der Generator-Schalter fällt weg */
        proj.par[p] = o->par[p];
        for (s = 0; s < EN_NSTYLES; s++) proj.slot[s][p] = o->slot[s][p];
    }
    new_from_style(V3_NP);
    glvl2_from_glvl();
    proj.pic_after = o->pic_after;
    proj.leds = o->leds;
    return old_ok();
}

static int16_t vmode_from_v6(int16_t v) { return (int16_t)(v == 1 || v == 3 ? 1 : 0); }   /* Whisper, Wechsel -> Whisper; Growl, Aus -> Aus */
static int project_from_v6(const project_v6_t *o)
{
    int s;
    if (o->magic != PROJ_MAGIC || o->format != 6u) return -1;
    take_old(o->par, &o->slot[0][0], V6_NP);
    new_from_style(V6_NP);
    proj.par[P_VMODE] = vmode_from_v6(proj.par[P_VMODE]);
    for (s = 0; s < EN_NSTYLES; s++) proj.slot[s][P_VMODE] = vmode_from_v6(proj.slot[s][P_VMODE]);
    proj.pic_after = o->pic_after;
    proj.leds = o->leds;
    return old_ok();
}

static void prog_fix(void)               /* eine Akkordfolge, die der Stil nicht hat (bis 0.9.2 möglich): Auto */
{
    int s;
    if (proj.par[P_PROG] > en_prog_count(proj.par[P_STYLE])) proj.par[P_PROG] = 0;
    for (s = 0; s < EN_NSTYLES; s++) if (proj.slot[s][P_PROG] > en_prog_count(s)) proj.slot[s][P_PROG] = 0;
}
int project_load(void)
{
    static union { project_t now; project_v1_t v1; project_v2_t v2; project_v3_t v3; project_v4_t v4; project_v6_t v6; } buf;
    int rc = 0, i, n = plat_store_load(OBJ_PROJ, &buf, sizeof buf);
    if (n == (int)sizeof(project_v1_t) && buf.v1.format == 1u) rc = project_from_v1(&buf.v1);
    else if (n == (int)sizeof(project_v2_t) && buf.v2.format == 2u) rc = project_from_v2(&buf.v2);
    else if (n == (int)sizeof(project_v3_t) && (buf.v3.format == 3u || buf.v3.format == 5u)) rc = project_from_v3(&buf.v3);
    else if (n == (int)sizeof(project_v4_t) && buf.v4.format == 4u) rc = project_from_v4(&buf.v4);
    else if (n == (int)sizeof(project_v6_t) && buf.v6.format == 6u) rc = project_from_v6(&buf.v6);
    else {
        proj = buf.now;
        if (n != (int)sizeof proj || !proj_ok()) { project_defaults(); rc = -1; }
    }
    if (plat_store_load(OBJ_RIFFS, &riffs_store, sizeof riffs_store) != (int)sizeof riffs_store ||
        riffs_store.magic != RIFFS_MAGIC)
        riffs_defaults();
    for (i = 0; i < EN_NOWN; i++) en_own[i] = riffs_store.own[i];
    prog_fix();
    if (!EN_STYLE_ON(proj.par[P_STYLE] % EN_NSTYLES)) project_style(ST_RAW);   /* ein abgeschalteter Stil (War) im Speicher: Raw */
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
    for (i = 0; i < EN_NOWN - 1; i++) riffs_store.own[i] = en_own[i];   /* (der letzte Platz gehört den Favoriten: fav_put) */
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
    if (!EN_STYLE_ON(st)) st = ST_RAW;
    for (p = 0; p < P_NPARAMS; p++) if (!global_par(p)) proj.slot[old][p] = proj.par[p];
    for (p = 0; p < P_NPARAMS; p++) if (!global_par(p)) proj.par[p] = proj.slot[st][p];
    proj.par[P_STYLE] = (int16_t)st;
    project_apply();
}

int style_step(int st, int dir)          /* der nächste wählbare Stil (überspringt abgeschaltete) */
{
    int i;
    for (i = 0; i < EN_NSTYLES; i++) {
        st = ((st + dir) % EN_NSTYLES + EN_NSTYLES) % EN_NSTYLES;
        if (EN_STYLE_ON(st)) break;
    }
    return st;
}

void project_style_reset(void)
{
    int16_t r[P_NPARAMS];
    int p, st = proj.par[P_STYLE] % EN_NSTYLES;
    en_style_recipe(st, r);
    for (p = 0; p < P_NPARAMS; p++) if (!global_par(p)) proj.par[p] = r[p];
    project_apply();
}

/* die Werte zu den Favoriten: im letzten Riff-Platz, das Speicherformat bleibt 7 */
uint8_t song_tag(uint32_t seed, int style) { return (uint8_t)(((seed * 2654435761u) >> 24 ^ (uint32_t)style * 37u) | 1u); }
void fav_get(int slot, song_t *s)
{
    const fav_bank_t *b = (const fav_bank_t *)&riffs_store.own[EN_NOWN - 1];
    s->f = riffs_store.fav[slot];
    s->x = b->e[slot];
    if (b->mark != FAV_BANK_MARK || s->x.tag != song_tag(s->f.seed, s->f.style)) s->x.tag = 0;
}
void fav_put(int slot, const song_t *s)
{
    fav_bank_t *b = (fav_bank_t *)&riffs_store.own[EN_NOWN - 1];
    unsigned k;
    if (b->mark != FAV_BANK_MARK) {
        for (k = 0; k < sizeof(en_riff_t); k++) ((uint8_t *)b)[k] = 0;
        b->mark = FAV_BANK_MARK; b->ver = 1;
    }
    riffs_store.fav[slot] = s->f;
    b->e[slot] = s->x;
}
