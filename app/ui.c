/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 DoctorHobel (FROST-1) */
/* FROST-1: die Oberfläche. Teil des Unity-Builds (nach der Plattform: gfx.c, announce.c sind in Reichweite).
 *
 * Bildschirm 240 x 240: Kopf (28), Seite (144), Regler (68).
 * HOME Song -> Album -> Bild (beim Loslassen; HOME halten + SELECT: Tempo) | ENV Gitarren 1/2 | ARP Spielen | LFO Bass, Tonart
 * SEQ Drums 1/2 | SEL Mixer 1/2, Raum | GLO Setup 1/2, Anleitung | FX Effekte (Tasten = Effekte), Vocals
 * ALGORITHM Akkordfolge | PRESETS Stil | SELECT Seite | PLAY spielt, ruht | REC ohne Funktion
 * EDIT tippen: LOOP, halten: neuer Song (im Album: laden) | SAVE tippen: speichern (im Album: auf den Platz), halten: Stil zurück
 * OCT-/OCT+ Oktave der Lead (im Album: Song zurück, vor) */

enum { V_SONG, V_ALBUM, V_PIC, V_GTR, V_GTR2, V_PLAY, V_REC, V_BASS, V_TONE, V_DRUM, V_DRUM2, V_ROOM, V_SETUP, V_SETUP2,
       V_GUIDE, V_FX, V_MIX, V_MIX2, V_VOX, V_N };
#define UP_PIC (-1)                      /* Einstellungen der Oberfläche (nicht der Engine) */
#define UP_LEDS (-2)
#define UP_SLOT (-3)
#define UP_NONE (-9)
static const int8_t PAGE_PAR[V_N][4] = {
    {P_TEMPO, P_RAGE, P_KVLT, P_CHAOS},          /* Song */
    {P_JOURNEY, UP_SLOT, UP_NONE, UP_NONE},      /* Album */
    {UP_NONE, UP_NONE, UP_NONE, UP_NONE},        /* Bild */
    {P_GAIN, P_CHAR, P_TREM, P_DOUBLE},          /* Gitarren */
    {P_GLVL, P_GLVL2, P_LEAD, P_LLVL},           /* Gitarren 2: die Pegel wie im Mixer (0.9); die Lead-Oktave: OCT- / OCT+ */
    {P_KEYS, P_VOICING, P_KRATE, UP_NONE},       /* Spielen (K4 frei; bis 0.9 Own riffs) */
    {UP_NONE, UP_NONE, UP_NONE, UP_NONE},        /* (bis 0.9 Rekorder; die Seite gibt es nicht mehr, die Nummern der Seiten bleiben) */
    {P_BLVL, P_BDEC, P_BCUT, P_BENV},            /* Bass (der Pegel wie im Mixer) */
    {P_ROOT, P_TUNING, P_MINOR, P_SCALE},        /* Tonart (LFO, zweite Seite; je Stil gemerkt) */
    {P_ACCENT, P_KTUNE, P_KDEC, P_KCLICK},       /* Drums (Akzente: 0.9) */
    {P_SNARE, P_CYM, P_FILLS, P_HUMAN},          /* Drums 2 */
    {P_REV, P_SIZE, P_ATMO, P_WIND},             /* Raum (Atmo wie im Mixer) */
    {P_SPEAKER, P_SWITCH, UP_PIC, UP_LEDS},      /* Setup (nur das Gerät) */
    {P_SLEEP, P_OUTLVL, UP_NONE, UP_NONE},       /* Setup 2 (Out level: 0.9) */
    {UP_NONE, UP_NONE, UP_NONE, UP_NONE},        /* Anleitung */
    {P_FXLVL, P_FXAUTO, P_POOL, P_FXREV},        /* Effekte (FX-Pegel wie im Mixer, Auto pool: 0.9) */
    {P_DLVL, P_BLVL, P_GLVL, P_GLVL2},           /* Mixer 1-4 (SEL) */
    {P_LLVL, P_VOX, P_ATMO, P_FXLVL},            /* Mixer 5-8 (SEL, zweimal) */
    {P_VMODE, P_VRATE, P_VDENS, P_VTEXT},        /* Vocals (FX, zweimal) */
};
static const char *const PAGE_NAME[V_N] = {"SONG", "ALBUM", "MOOD", "GUITARS", "GUITARS 2", "PERFORM", "",
    "BASS", "KEY", "DRUMS", "DRUMS 2", "ROOM", "SETUP", "SETUP 2", "GUIDE", "EFFECTS", "MIXER", "MIXER", "VOCALS"};
/* SELECT blättert durch diese */
static const uint8_t PAGE_ORDER[] = {V_SONG, V_ALBUM, V_GTR, V_GTR2, V_PLAY, V_BASS, V_TONE, V_DRUM, V_DRUM2, V_MIX,
                                     V_MIX2, V_ROOM, V_SETUP, V_SETUP2, V_FX, V_VOX};

static const char *help_of(int p);
static const char *vmode_help(void)          /* der Whisper-Hinweis nur, wenn Auto-FX und Pool ihn erlauben */
{
    if (proj.par[P_VMODE]) return "Vocal layer: Whisper speaks lines in the verses. Auto-FX adds no extra whisper.";
    return proj.par[P_FXAUTO] > 0 && proj.par[P_POOL] != 1 ? "Vocal layer Off. Auto-FX may still whisper. To stop it: Auto pool Band."
                                                           : "Vocal layer Off. No voice.";
}
static const char *keys_help(void)           /* PERFORM: was als Nächstes passiert, je Tasten-Modus */
{
    switch (proj.par[P_KEYS]) {
    case KEYS_LEAD: return "Keys play the lead over the band. OCT- / OCT+: octave.";
    case KEYS_ARR: return "White keys from the left: Intro, Riff A, B, C, Bridge, Climax, Outro. Comes at the bar end.";
    case KEYS_SCALE: return "No sound: a key turns its note on or off. The riffs follow with the next part.";
    default: return "Hold a key: the guitars pick your chord. Let go: the riff is back on the next bar.";
    }
}
static const char *help_of(int p)
{
    switch (p) {
    case P_TEMPO: return "Beats per minute. Hold HOME + SELECT works anywhere.";
    case P_RAGE: return "One knob for all: no drums, calm, as the song, harder, frenzy.";
    case P_KVLT: return "From clean production to basement demo: tape, bits, noise.";
    case P_CHAOS: return "How wildly riffs and songs change. From the next song.";
    case P_GAIN: return "Distortion of the rhythm guitars.";
    case P_CHAR: return "Thin and shrieking (left) to full and wide (right).";
    case P_TREM: return "How fast the generator picks.";
    case P_DOUBLE: return "How differently the left and right guitars play.";
    case P_GLVL: return "Volume of guitar 1 (left). Same as in the mixer.";
    case P_GLVL2: return "Volume of guitar 2 (right). Same as in the mixer.";
    case P_VMODE: return "Vocal layer: Whisper speaks lines in the verses.";
    case P_VRATE: return "How fast the words come. Sync: one sound per 16th of the song.";
    case P_VDENS: return "How many lines per part. Intro, bridge and outro stay instrumental.";
    case P_VTEXT: return "The song title as chorus, new lines from its words, or both.";
    case P_LEAD: return "How often the lead guitar plays a melody. From the next song.";
    case P_LLVL: return "Volume of the lead guitar. Same as in the mixer.";
    case P_LOCT: return "Octave of the lead. Also OCT- / OCT+.";
    case P_KEYS: return keys_help();
    case P_SCALE: return "Scale of the riffs (part of the style). Custom: your own notes (key mode Scale).";
    case P_PROG: return "ALGORITHM: chord progression of the style. Auto = each song its own.";
    case P_VOICING: return "One finger = one chord: power, minor, open (sus2). Exact: just the keys.";
    case P_KRATE: return "Picking speed while holding.";
    case P_BLVL: return "Volume of the bass. Same as in the mixer.";
    case P_BDEC: return "How fast each bass note fades.";
    case P_BCUT: return "Base brightness of the bass.";
    case P_BENV: return "How far the filter opens on the attack: the snap.";
    case P_DLVL: return "Volume of the drums.";
    case P_KTUNE: return "Kick tuning. Lower = more punch, more boom.";
    case P_KDEC: return "Kick length. Short = dry and fast.";
    case P_KCLICK: return "The kick's click (triggered metal sound).";
    case P_SNARE: return "Snare: noisy (left) to tonal (right).";
    case P_CYM: return "How much cymbal: ride, crashes.";
    case P_FILLS: return "How often a fill comes at the end of a part. From the next song.";
    case P_HUMAN: return "How human the hit strength varies.";
    case P_REV: return "Reverb on guitars and drums.";
    case P_SIZE: return "Size of the room. Small = rehearsal room, large = cathedral.";
    case P_ATMO: return "Synth pad and choir in intros, bridges and quiet parts. Same as in the mixer.";
    case P_WIND: return "Wind in the background.";
    case P_ROOT: return "Key of the riffs (per style).";
    case P_MINOR: return "On: every chord is minor. Off: chords from the scale. From the next part.";
    case P_TUNING: return "Guitars tuned down: E, D, C, B.";
    case P_SPEAKER: return "Auto: own sound for the speaker, full on headphones.";
    case P_SLEEP: return "All styles: the music fades out after this time, the screen goes dark.";
    case P_JOURNEY: return "After the song: Off = from the top, Stay = new song, Sometimes/Often = also a new key. The style stays.";
    case P_FXLVL: return "Volume of the effects. Same as in the mixer.";
    case P_FXAUTO: return "How often effects come by themselves.";
    case P_POOL: return "What Auto-FX picks from. All, Band (white keys, never a voice) or Sound (black keys).";
    case P_ACCENT: return "Accents of kick, snare, cymbals and rhythm guitars over the bar and the phrase.";
    case P_OUTLVL: return "Output after the limiter. Lower = more range on the volume knob, same sound.";
    case P_VOX: return "Mixer: volume of the vocals (whisper).";
    case P_FXREV: return "Reverb on effects and voices.";
    case UP_PIC: return "The mood screen appears when nothing is touched.";
    case P_SWITCH: return "When a new style or progression comes: at the bar end, or up to a whole part later.";
    case UP_LEDS: return "Lights of the keys and buttons.";
    case UP_SLOT: return "Slot for stored songs. SAVE stores, EDIT loads.";
    default: return "";
    }
}

/* ================================================================== Zustand */
#define NHIST 9                          /* der Song jetzt und die acht davor */
static struct {
    int view, last_main;
    char msg[2][28];
    uint32_t msg_until;
    uint32_t keys, btn;
    uint32_t edit_t, save_t, fx_t;           /* wann gedrückt (0: nicht oder schon gehandelt) */
    uint32_t page_t; int page_btn, page_from; /* eine Seitentaste: wann gedrückt, welche, die Seite davor (halten: zurück) */
    int fx_used, fx_last;                    /* FX: zuletzt gedrückte Effekt-Taste (+1), 0 keine */
    uint32_t key_t[NKEYS];                   /* FX: wann die Taste kam */
    uint32_t fx_latched;                     /* FX: eingerastet */
    uint8_t key_fx[NKEYS];                   /* FX: die Taste hält diesen Effekt (+1), 0 keiner */
    uint8_t key_unlatch[NKEYS];
    uint8_t key_note[NKEYS];                   /* die Taste spielt einen Ton (beim Drücken gemerkt: das Loslassen gehört dazu) */
    int knob_hi, knob_hi_par;                /* zuletzt gedrehter Regler (für die Hilfe) */
    uint32_t knob_t[4];
    uint32_t enc_t[4];
    int dirty, riffs_dirty;
    uint32_t touch_t;                        /* zuletzt berührt (das Bild kommt danach) */
    uint32_t style_t;                        /* PRESETS gedreht: der neue Song kommt kurz danach */
    uint32_t stop_t;                         /* STOP gedrückt (ein zweiter Druck kurz danach startet nicht neu) */
    uint16_t stop_len;                       /* wie lange PLAY nach dem STOP nicht neu startet */
    int fav_slot;
    int fav_auto;                            /* 1: der Platz rückt bei einem neuen Song auf den ersten freien */
    int fav_fail;                            /* Speichern schlug fehl: dieser Platz (+1) wartet, bis es gelingt */
    song_t ovr; uint32_t ovr_t; int ovr_slot;   /* REPLACE?: dieser Song wartet auf das zweite SAVE */
    int home_t;                              /* HOME gedrückt (die Seite wechselt beim Loslassen, wenn SELECT nicht gedreht wurde) */
    song_t hist[NHIST]; int hist_n, hist_i;  /* Song zurück: die letzten Songs, der jetzige */
    int hist_mine, hist_heard, song_wait;    /* der neue Song kommt aus der Liste; der jetzige wurde gespielt; ein Laden läuft */
    uint32_t song_seen, hist_steps;
    int dark, slept;                         /* nach Sleep: Bild und Lichter aus */
    int arm_style, arm_prog;                 /* zuletzt scharf geschaltet (falls die Engine kurz vor dem Abbruch schon wechselte) */
    uint32_t batt_t; int batt_low;
    uint32_t seed_shown;
    int redraw;
    uint32_t last_draw;
    int hp;
    int splash;                              /* der Splash läuft */
    uint32_t splash_t0, splash_fade_t, splash_fade_len;
    uint32_t face_t, face_next;              /* Mood-Screen: der letzte Blitz, der nächste */
    uint32_t pic_t0, face_n;                 /* (Test) seit wann der Mood-Screen steht, wie viele Blitze seitdem */
    int pend_style, pend_prog, pend_new;     /* vorgemerkt (-1 / 0: nichts) */
    uint32_t pend_t;                         /* zuletzt gewählt (nach 1,5 s Ruhe wird scharf geschaltet) */
    int pend_armed;
    int pic_from;                            /* aus welcher Seite der Mood-Screen kam (FX: die Tasten bleiben Effekte) */
    uint8_t splash_play;
    uint32_t arr_new_t;
    uint8_t wake_enc;
    uint32_t wake_t;                         /* der Mood-Screen wurde mit einem Dreh geweckt */                      /* Arrangeur: A4 einmal gedrückt (zweimal: neuer Song) */                     /* PLAY im Splash gedrückt */                    /* die Nummer des wartenden Riffs (Zeichen) */                   /* ein neues Riff wartet aufs Speichern (0: keins) */
    uint32_t cpu_peak, cpu_now, cpu_t;       /* Rechenlast: jetzt, Spitze seit dem Start */
    uint16_t sw_seen, sw_total;              /* Wechsel der Engine, die die Oberfläche schon kennt; 16tel beim Scharfschalten */
} ui;

static void t_cat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; }
static void t_int(char *b, int v)
{
    char t[12]; int n = 0; unsigned u = (unsigned)(v < 0 ? -v : v);
    do t[n++] = (char)('0' + u % 10u); while ((u /= 10u) && n < 11);
    if (v < 0) *b++ = '-';
    while (n) *b++ = t[--n];
    *b = 0;
}

void ui_say(const char *a, const char *b)
{
    int i;
    for (i = 0; i < 27 && a && a[i]; i++) ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 27 && b && b[i]; i++) ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1500u;
    ui.redraw = 1;
    if (ann_on()) ann_say(ui.msg[0], ui.msg[1], ANN_NOW);
}

static int par_get(int p)
{
    if (p >= 0) return proj.par[p];
    if (p == UP_PIC) return proj.pic_after;
    if (p == UP_LEDS) return proj.leds;
    if (p == UP_SLOT) return ui.fav_slot;
    return 0;
}
static void par_range(int p, int *lo, int *hi)
{
    if (p >= 0) { *lo = en_param_info(p)->lo; *hi = en_param_info(p)->hi; return; }
    *lo = 0;
    *hi = p == UP_PIC ? 4 : p == UP_LEDS ? 1 : p == UP_SLOT ? NFAV - 1 : 0;
}
static const char *par_name(int p)
{
    if (p >= 0) return en_param_info(p)->name;
    return p == UP_PIC ? "Mood after" : p == UP_LEDS ? "Lights" : p == UP_SLOT ? "Slot" : "";
}
static void par_text(int p, int v, char *b)
{
    static const char *const PIC[5] = {"Never", "10 s", "30 s", "1 min", "3 min"};
    if (p >= 0) { en_param_text(p, v, b); return; }
    b[0] = 0;
    if (p == UP_PIC) t_cat(b, PIC[v % 5]);
    else if (p == UP_LEDS) t_cat(b, v ? "On" : "Off");
    else if (p == UP_SLOT) t_int(b, v + 1);
}
static const char *knob_hint(int p);   /* (unten, nach der Tonart) */
static void par_set(int p, int v)
{
    int lo, hi;
    par_range(p, &lo, &hi);
    v = v < lo ? lo : v > hi ? hi : v;
    if (p >= 0) {
        if (proj.par[p] == v) return;
        proj.par[p] = (int16_t)v;
        en_set(p, v);
        if (p == P_KEYS) en_keys_off();
    } else if (p == UP_PIC) proj.pic_after = (uint8_t)v;
    else if (p == UP_LEDS) proj.leds = (uint8_t)v;
    else if (p == UP_SLOT) { ui.fav_slot = v; ui.fav_auto = 0; ui.ovr_t = 0; }
    if (p != UP_SLOT) ui.dirty = 1;
    ui.redraw = 1;
}

static const char *const ARR_NAME[10] = {"Intro", "Riff A", "Riff B", "Riff C", "Bridge", "Climax", "Outro",
                                         "Next", "Loop", "New song"};

/* ================================================================== Logo-Generator */
/* der Songtitel in Dornen: der Text, dann Stacheln nach oben und unten, symmetrisch zur Mitte, aus dem Seed */
#define LOGO_W 240
#define LOGO_H 96
static uint8_t logo_bits[LOGO_H][LOGO_W / 8];
static uint32_t logo_seed = 0xFFFFFFFFu;
static int logo_style = -1;              /* (das Logo gehört zu Seed und Stil: zwei Stile können denselben Seed haben) */
static int logo_px(int x, int y) { return (unsigned)x < LOGO_W && (unsigned)y < LOGO_H && (logo_bits[y][x >> 3] >> (x & 7) & 1); }
static void logo_set(int x, int y) { if ((unsigned)x < LOGO_W && (unsigned)y < LOGO_H) logo_bits[y][x >> 3] |= (uint8_t)(1u << (x & 7)); }
static void logo_line(int x0, int y0, int x1, int y1)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1, dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, guard = 400;
    while (guard--) {
        logo_set(x0, y0);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
static uint32_t lrng;
static int lr(int n) { lrng ^= lrng << 13; lrng ^= lrng >> 17; lrng ^= lrng << 5; return n > 0 ? (int)(lrng % (uint32_t)n) : 0; }
/* ein Dorn: unten breit, oben spitz, leicht geneigt; manchmal mit Seitenast */
static void logo_spike(int x, int y, int len, int dir, int lean, int thick)
{
    int k, j;
    for (k = 0; k < len; k++) {
        int xx = x + (lean * k) / (len > 0 ? len : 1), yy = y + dir * k;
        int w = thick - (thick * k) / (len > 0 ? len : 1);
        if (w < 1) w = 1;
        for (j = 0; j < w; j++) logo_set(xx - w / 2 + j, yy);
    }
    if (len > 10 && lr(3) == 0) {
        int b = len / 2 + lr(len / 4 + 1), bx = x + (lean * b) / len, by = y + dir * b, side = lr(2) ? 1 : -1;
        logo_line(bx, by, bx + side * (3 + lr(4)), by + dir * (3 + lr(4)));
    }
}
static int logo_col(int x, int *top, int *bot)
{
    int y;
    *top = *bot = -1;
    for (y = 0; y < LOGO_H; y++) if (logo_px(x, y)) { if (*top < 0) *top = y; *bot = y; }
    return *top >= 0;
}
static void logo_make(const char *title, uint32_t seed)
{
    const felucca_font_t *f = &FONT_L;
    char l1[28], l2[28];
    int x, y, i, n = 0, cx = LOGO_W / 2;
    for (y = 0; y < LOGO_H; y++) for (x = 0; x < LOGO_W / 8; x++) logo_bits[y][x] = 0;
    while (title[n] && n < 27) n++;
    for (i = 0; i < n; i++) l1[i] = title[i];
    l1[n] = 0; l2[0] = 0;
    if (text_w(f, l1) > 216) {                         /* zu lang: zwei Zeilen, an der Lücke nahe der Mitte */
        int best = -1, k;
        for (k = 1; k < n - 1; k++) if (title[k] == ' ' && (best < 0 || (k > n / 2 ? k - n / 2 : n / 2 - k) < (best > n / 2 ? best - n / 2 : n / 2 - best))) best = k;
        if (best > 0) {
            for (k = 0; k < best; k++) l1[k] = title[k];
            l1[best] = 0;
            for (k = best + 1; k < n; k++) l2[k - best - 1] = title[k];
            l2[n - best - 1] = 0;
        }
        if (text_w(f, l1) > 216 || text_w(f, l2) > 216) f = &FONT_M;
    }
    int lines = l2[0] ? 2 : 1, lh = (int)f->h, gap = 2;
    int ty = (LOGO_H - lines * lh - (lines - 1) * gap) / 2;
    cv_begin(LOGO_W, LOGO_H, C_BLACK);
    cv_text((LOGO_W - text_w(f, l1)) / 2, ty, f, l1, C_WHITE);
    if (lines == 2) cv_text((LOGO_W - text_w(f, l2)) / 2, ty + lh + gap, f, l2, C_WHITE);
    for (y = 0; y < LOGO_H; y++)
        for (x = 0; x < LOGO_W - 1; x++)                /* fetter: jeder Pixel auch einen rechts daneben */
            if (cv_px[y * LOGO_W + x] != swap16(C_BLACK)) { logo_set(x, y); logo_set(x + 1, y); }
    lrng = seed * 2654435761u + 12345u;
    int x0 = LOGO_W, x1 = 0, t0, b0;
    for (x = 0; x < LOGO_W; x++) if (logo_col(x, &t0, &b0)) { if (x < x0) x0 = x; x1 = x; }
    if (x1 <= x0) { logo_seed = seed; return; }
    /* Zacken an den Kanten der Striche: das Ausgefranste */
    for (y = 1; y < LOGO_H - 1; y++)
        for (x = x0; x <= cx; x++)
            if (logo_px(x, y) && !logo_px(x - 1, y) && lr(100) < 9) {
                int mx = 2 * cx - x;
                logo_set(x - 1, y); logo_set(x - 2, y - 1);
                if (logo_px(mx, y)) { logo_set(mx + 1, y); logo_set(mx + 2, y - 1); }
            }
    /* Dornen nach oben und unten: links gewürfelt, rechts gespiegelt; außen länger, in der Mitte eine Krone */
    for (x = x0; x <= cx; x += 2) {
        int top, bot, k;
        if (!logo_col(x, &top, &bot) || lr(100) > 55) continue;
        float edge = (float)(cx - x) / (float)(cx - x0 + 1);
        int up_len = 5 + lr(9) + (int)(26.0f * edge * edge) + (cx - x < 10 ? 10 : 0);
        int dn_len = 3 + lr(7) + (int)(14.0f * edge);
        int lean = -(lr(4) + (int)(5.0f * edge));
        int up = lr(100) < 75, dn = lr(100) < 40, thick = 2 + lr(2);
        for (k = 0; k < 2; k++) {
            int xx = k ? 2 * cx - x : x, ll = k ? -lean : lean, tt, bb;
            if (k && !logo_col(xx, &tt, &bb)) continue;
            if (k) { top = tt; bot = bb; }
            if (up) logo_spike(xx, top - 1, up_len, -1, ll, thick);
            if (dn) logo_spike(xx, bot + 1, dn_len, 1, ll / 2, thick);
        }
    }
    /* Speere zu beiden Seiten aus der Mitte der Schrift */
    {
        int ym = ty + lh / 2, len = 10 + lr(14), k;
        for (k = 0; k < len; k++) { logo_set(x0 - k, ym); logo_set(x1 + k, ym); if (k < len / 2) { logo_set(x0 - k, ym + 1); logo_set(x1 + k, ym + 1); } }
        logo_spike(x0 - len, ym, 6, -1, -3, 2); logo_spike(x0 - len, ym + 1, 5, 1, -3, 2);
        logo_spike(x1 + len, ym, 6, -1, 3, 2); logo_spike(x1 + len, ym + 1, 5, 1, 3, 2);
    }
    logo_seed = seed;
}
static void logo_draw(int oy, uint16_t c)
{
    int x, y;
    for (y = 0; y < LOGO_H; y++)
        for (x = 0; x < LOGO_W; x++)
            if (logo_bits[y][x >> 3] >> (x & 7) & 1) cv_pset(x, oy + y, c);
}

/* das Logo doppelt so groß, um die Mitte (cy: wohin die Mitte des Logos kommt) */
static void logo_draw2(int cy, uint16_t c)
{
    int x, y;
    for (y = 0; y < LOGO_H; y++)
        for (x = 0; x < LOGO_W; x++)
            if (logo_bits[y][x >> 3] >> (x & 7) & 1) {
                int sx = 120 + (x - LOGO_W / 2) * 2, sy = cy + (y - LOGO_H / 2) * 2;
                cv_pset(sx, sy, c); cv_pset(sx + 1, sy, c); cv_pset(sx, sy + 1, c); cv_pset(sx + 1, sy + 1, c);
            }
}

/* ================================================================== Mood-Screen und Splash: gefrorener Wald */
/* Schnee, Mond, Wald. Ab und an blitzt ein Corpse-Paint-Gesicht auf (eine zufällige der Figuren, faces.h) und blendet aus.
 * Der Splash nach dem Einschalten ist dieselbe Szene mit dem FROST-Logo, Doctor Hobel und der Version. */
#include "faces.h"
#define NSNOW 90
static struct { int16_t x, y; uint8_t s; } snow[NSNOW];
static uint32_t pic_frame;
static uint8_t ridge[240], trees[240];
static int sc_gain = 256;                /* Helligkeit der ganzen Szene (Ein- und Ausblenden), 0..256 */
static uint16_t gc(int r, int g, int b) { return RGB(r * sc_gain >> 8, g * sc_gain >> 8, b * sc_gain >> 8); }
static void pic_init(void)
{
    int i, x;
    lrng = 777u;
    for (i = 0; i < NSNOW; i++) { snow[i].x = (int16_t)lr(240); snow[i].y = (int16_t)lr(240); snow[i].s = (uint8_t)(1 + lr(3)); }
    int h = 120;
    for (x = 0; x < 240; x++) { h += lr(7) - 3; if (h < 95) h = 95; if (h > 150) h = 150; ridge[x] = (uint8_t)h; }
    for (x = 0; x < 240; x++) trees[x] = 0;
    for (i = 0; i < 26; i++) {                         /* Tannen: Dreiecke aus Stufen */
        int tx = lr(240), th = 34 + lr(56), k, tier = 7 + lr(4);
        for (k = 0; k < th; k++) {                     /* eine Tanne: Stufen, jede unten breiter, oben spitz */
            int t2 = k % tier;
            int half = (int)((float)(th - k) * 0.26f * (1.0f - 0.5f * (float)t2 / (float)tier)) + (k < 4 ? 1 : 0);
            int xx;
            for (xx = tx - half; xx <= tx + half; xx++) if ((unsigned)xx < 240 && k + 1 > trees[xx]) trees[xx] = (uint8_t)(k + 1);
        }
    }
}
/* eine Figur in das Band (Zeilen y0 .. y0+hh), über das, was schon da ist: a 0..256 (4 Bit je Pixel, 0 durchsichtig) */
static void face_band(int fi, int a, int fx, int fy, int y0, int hh)
{
    int y, x;
    if (a <= 0 || fi < 0 || fi >= FACE_N) return;
    for (y = 0; y < hh; y++) {
        int fyy = y0 + y - fy;
        if (fyy < 0 || fyy >= FACE_H) continue;
        for (x = 0; x < FACE_W; x++) {
            int q = FACES[fi][fyy][x >> 1] >> ((x & 1) * 4) & 15, sx = fx + x;
            if (!q || (unsigned)sx >= 240u) continue;
            uint16_t c = swap16(cv_px[y * 240 + sx]);
            int br = (c >> 11) << 3, bg = ((c >> 5) & 63) << 2, bb = (c & 31) << 3, v = ((q - 1) * 255 / 14) * sc_gain >> 8;
            int r = br + ((v - br) * a >> 8), g = bg + ((v - bg) * a >> 8), b = bb + ((v + (q > 12 ? 6 : 0) - bb) * a >> 8);
            cv_pset(sx, y, RGB(r < 0 ? 0 : r > 255 ? 255 : r, g < 0 ? 0 : g > 255 ? 255 : g, b < 0 ? 0 : b > 255 ? 255 : b));
        }
    }
}
/* der Blitz eines Gesichts: schnell da, kurz stehen, langsam weg (ms seit dem Blitz) */
static int flash_a(uint32_t dt)
{
    if (dt < 40u) return (int)(dt * 256u / 40u);
    if (dt < 220u) return 256;
    if (dt < 1500u) return 256 - (int)((dt - 220u) * 256u / 1280u);
    return 0;
}
/* die Szene: face (-1 keins) mit Stärke fa, splash: Logo und Text */
static void scene_draw(int face, int fa, int splash)
{
    int band, x, y, i;
    float lvl = en_st.out_level, flash = en_st.crash_glow;
    int storm = splash ? 2 : en_st.feel == FE_BLAST ? 3 : en_st.feel == FE_NONE ? 1 : 2;
    pic_frame++;
    for (i = 0; i < NSNOW; i++) {                      /* Schnee: dichter und schneller, je wilder die Musik */
        snow[i].y = (int16_t)(snow[i].y + snow[i].s * storm);
        snow[i].x = (int16_t)(snow[i].x + (storm > 2 ? 2 : (int)(pic_frame & 1)));
        if (snow[i].y >= 240) { snow[i].y = 0; snow[i].x = (int16_t)lr(240); }
        if (snow[i].x >= 240) snow[i].x = 0;
    }
    int lit = flash > 0.3f || fa > 230;                /* Becken oder der Blitz des Gesichts: der Himmel hellt auf */
    uint16_t sky = lit ? gc(60, 64, 78) : gc(8, 10, 16);
    for (band = 0; band < 3; band++) {
        int y0 = band * 96, hh = band == 2 ? 48 : 96;
        cv_begin(240, (uint32_t)hh, sky);
        for (y = 0; y < hh && !splash; y++) {          /* Mond (nicht hinter dem Logo des Splash) */
            int yy = y0 + y, dy = yy - 52;
            for (x = 160; x < 216; x++) { int dx = x - 188; if (dx * dx + dy * dy < 22 * 22) cv_pset(x, y, gc(214, 218, 226)); }
        }
        for (y = 0; y < hh; y++) {                     /* Nebel: ein helles Band, das wandert */
            int yy = y0 + y;
            if (yy > 118 && yy < 150 && ((yy + (int)(pic_frame / 3)) & 3) == 0)
                for (x = (int)(pic_frame % 9); x < 240; x += 9) cv_pset(x, y, gc(70, 76, 90));
        }
        for (x = 0; x < 240; x++) {                    /* Berge und Wald */
            int r = ridge[x], tt = 240 - trees[x];
            for (y = 0; y < hh; y++) {
                int yy = y0 + y;
                if (yy >= tt) cv_pset(x, y, gc(2, 3, 5));
                else if (yy >= r) cv_pset(x, y, gc(22, 26, 36));
            }
        }
        if (face >= 0) face_band(face, fa, (240 - FACE_W) / 2, 240 - FACE_H, y0, hh);   /* die Figur steht unten in der Mitte */
        for (i = 0; i < NSNOW; i++) {                  /* Schnee (vor dem Gesicht) */
            int yy = snow[i].y - y0;
            if (yy >= 0 && yy < hh) { cv_pset(snow[i].x, yy, gc(255, 255, 255)); if (snow[i].s > 2) cv_pset(snow[i].x + 1, yy, gc(180, 184, 196)); }
        }
        if (splash) {
            logo_draw2(54 - y0, gc(236, 238, 244));
            if (band == 2) {
                static const char *const L1 = "DOCTOR HOBEL";
                char v[24] = "VERSION ";
                t_cat(v, FR_VERSION);
                cv_text((240 - text_w(&FONT_S, L1)) / 2, 14, &FONT_S, L1, gc(220, 224, 232));
                cv_text((240 - text_w(&FONT_XS, v)) / 2, 32, &FONT_XS, v, gc(120, 126, 140));
            }
        } else if (band == 2) {                        /* Pegel als dünne Linie ganz unten */
            int w = (int)(lvl * 240.0f);
            cv_rect(0, 46, w > 240 ? 240 : w, 2, gc(90, 96, 110));
        }
        cv_blit(0, (uint32_t)y0);
    }
}
static void pic_draw(void)                       /* der Mood-Screen */
{
    uint32_t now = plat_ms();
    static int face = 1;
    /* 2 bis 3 Blitze in 10 s: alle 3,3 bis 5 s (ein Blitz dauert 1,5 s); ein Crash darf ihn vorziehen */
    if (!ui.face_next) { ui.face_next = now + 800u + (uint32_t)lr(1200); ui.pic_t0 = now; ui.face_n = 0; }
    if (now >= ui.face_next || (en_st.crash_glow > 0.85f && now - ui.face_t > 3300u && lr(100) < 40)) {
        int f = 1 + lr(FACE_N - 1);                          /* ein Blitz: irgendeine Figur (nicht die vom letzten Mal) */
        if (f == face) f = f % (FACE_N - 1) + 1;
        face = f;
        ui.face_t = now; ui.face_n++;
        ui.face_next = now + 3300u + (uint32_t)lr(1700);
    }
    sc_gain = 256;
    scene_draw(face, ui.face_t ? flash_a(now - ui.face_t) : 0, 0);
}
/* der Splash: einblenden, zwei Blitze, nach 4,6 s ausblenden (eine Taste: sofort, schnell) */
#define SPLASH_MS 4600u
static void splash_draw(void)
{
    uint32_t now = plat_ms(), t = now - ui.splash_t0;
    int g = t < 500u ? (int)(t * 256u / 500u) : 256, fa = 0;
    if (ui.splash_fade_t) {
        uint32_t f = now - ui.splash_fade_t;
        g = f >= ui.splash_fade_len ? 0 : g * (int)(ui.splash_fade_len - f) / (int)ui.splash_fade_len;
    }
    if (t >= 1300u) fa = flash_a(t - 1300u);
    if (t >= 3300u) fa = flash_a(t - 3300u) * 3 / 4;
    sc_gain = g;
    scene_draw(0, fa, 1);
    sc_gain = 256;
}

/* der Songtitel: aus Seed und Stil des Songs, hier gemacht (die Engine schreibt ihn nicht, kein halber Titel) */
static const char *song_title(void)
{
    static char t[32];
    static uint32_t seed = 0xFFFFFFFFu;
    static int st = -1;
    if (en_st.seed != seed || en_st.song_style != st) {
        seed = en_st.seed; st = en_st.song_style;
        en_title(seed, st, t, sizeof t);
    }
    return t;
}

/* ================================================================== der vorgemerkte Wechsel */
/* PRESETS (Stil) und ALGORITHM (Akkordfolge) während der Wiedergabe: erst vormerken, nach 1,5 s ohne weiteres Drehen scharf
 * schalten, die Engine wechselt am Wechselpunkt (Setup: Switch) auf der Eins. Zurückgedreht: kein Wechsel. Ein neuer Song
 * (EDIT halten, Arrangeur A4) kommt sofort. */
static int pend_any(void) { return ui.pend_style >= 0 || ui.pend_prog >= 0 || ui.pend_new; }
static void pend_clear(void) { ui.pend_style = -1; ui.pend_prog = -1; ui.pend_new = 0; ui.pend_armed = 0; }
static int ui_root(void);
/* die Folge v des Stils st als Akkordnamen ("Em Fm Em Dm"), mit Dur/Moll aus der Skala des Stils */
static void prog_label(int st, int v, char *b, int n)
{
    const int16_t *q = st == proj.par[P_STYLE] % EN_NSTYLES ? proj.par : proj.slot[st % EN_NSTYLES];
    uint16_t m = q[P_SCALE] == SC_CUSTOM ? (uint16_t)q[P_CMASK] : en_scale_mask(q[P_SCALE]);
    int root = st == proj.par[P_STYLE] % EN_NSTYLES ? ui_root() : q[P_ROOT] % 12;   /* (die klingende Tonart) */
    en_prog_text(st, v, m, q[P_MINOR], root, b, n);
}
static void prog_say(int st, int v)
{
    char a[12], b[28];
    a[0] = 0;
    if (v <= 0) t_cat(a, "PROG"); else { char n[4]; t_cat(a, "PROG "); t_int(n, v); t_cat(a, n); }
    if (v <= 0) { b[0] = 0; t_cat(b, "AUTO"); } else prog_label(st, v, b, sizeof b);
    ui_say(a, b);
}
static void pend_cancel(void) { if (ui.pend_armed) en_switch_cancel(); pend_clear(); }
static void pend_touch(void)             /* gewählt: (wieder) warten */
{
    if (ui.pend_armed) { en_switch_cancel(); ui.pend_armed = 0; }
    ui.pend_t = plat_ms();
    ui.redraw = 1;
}
static void pend_arm(void)
{
    int16_t t[P_NPARAMS];
    int p, st = ui.pend_style;
    for (p = 0; p < P_NPARAMS; p++) t[p] = proj.par[p];
    if (st >= 0 && st != proj.par[P_STYLE] % EN_NSTYLES)
        for (p = 0; p < P_NPARAMS; p++) if (!global_par(p)) t[p] = proj.slot[st][p];
    if (st >= 0) t[P_STYLE] = (int16_t)st;
    if (ui.pend_prog >= 0) t[P_PROG] = (int16_t)ui.pend_prog;
    for (p = 0; p < P_NPARAMS; p++) if (t[p] != proj.par[p]) en_stage(p, t[p]);
    en_switch();
    ui.arm_style = ui.pend_style; ui.arm_prog = ui.pend_prog;
    ui.pend_armed = 1;
    ui.sw_total = 0;
    ui.redraw = 1;
}
static void pend_done(void)              /* die Engine hat gewechselt: die Oberfläche übernimmt die Werte */
{
    if (ui.pend_style >= 0 && ui.pend_style != proj.par[P_STYLE] % EN_NSTYLES) project_style(ui.pend_style);
    if (ui.pend_prog >= 0) { proj.par[P_PROG] = (int16_t)ui.pend_prog; en_set(P_PROG, ui.pend_prog); }
    if (ui.pend_prog >= 0 && ui.pend_style < 0) { ui.dirty = 1; prog_say(proj.par[P_STYLE] % EN_NSTYLES, proj.par[P_PROG]); }
    else if (ui.pend_style >= 0) { ui.dirty = 1; ui_say(EN_STYLE_NAME[proj.par[P_STYLE] % EN_NSTYLES], ""); }
    else ui_say("NEW SONG", "");
    pend_clear();
}

/* ================================================================== Zeichnen */
static void draw_header(void)
{
    char t[40];
    uint32_t now = plat_ms();
    cv_begin(240, 28, C_BLACK);
    if (pend_any()) {                                    /* vorgemerkt: was kommt, und der Countdown */
        int st = ui.pend_style >= 0 ? ui.pend_style : proj.par[P_STYLE] % EN_NSTYLES;
        int x = cv_text(6, 6, &FONT_B, ui.pend_new && ui.pend_style < 0 && ui.pend_prog < 0 ? "NEW" : EN_STYLE_SHORT[st], C_WHITE);
        if (ui.pend_prog >= 0) { char pl[28]; prog_label(st, ui.pend_prog, pl, sizeof pl); x = cv_text(x + 6, 9, &FONT_S, pl, C_HI); }
        else if (ui.pend_new && ui.pend_style < 0) x = cv_text(x + 6, 9, &FONT_S, "SONG", C_HI);
        if (!ui.pend_armed) {                            /* noch am Wählen: der Balken füllt sich in 1,5 s */
            uint32_t d = now - ui.pend_t;
            int w = d >= 1500u ? 228 : (int)(d * 228u / 1500u);
            cv_text(236 - text_w(&FONT_XS, "PICK"), 9, &FONT_XS, "PICK", C_GRAY);
            cv_rect(6, 24, w, 2, C_DIM);
        } else {                                         /* scharf: Schläge bis zum Wechsel */
            char t[8];
            int left = en_st.sw_left, beats = (left + 3) / 4, tot = ui.sw_total ? ui.sw_total : 1;
            if (!en_st.playing) beats = 0;
            t[0] = 0; t_int(t, beats);
            int w = text_w(&FONT_B, t);
            cv_text(236 - w, 5, &FONT_B, t, (beats <= 1 && (now / 120u & 1u)) ? C_WHITE : C_HI);
            cv_text(236 - w - 6 - text_w(&FONT_XS, "IN"), 10, &FONT_XS, "IN", C_GRAY);
            int done = tot - left; if (done < 0) done = 0;
            cv_rect(6, 24, 228 * done / tot, 3, C_HI);
        }
        cv_rect(0, 27, 240, 1, C_LINE);
        cv_blit(0, 0);
        return;
    }
    if (now < ui.msg_until) {
        int x = cv_text(6, 6, &FONT_B, ui.msg[0], C_WHITE);
        cv_text(x + 8, 6, &FONT_B, ui.msg[1], C_HI);
    } else {
        int x = cv_text(6, 6, &FONT_B, EN_STYLE_SHORT[proj.par[P_STYLE] % EN_NSTYLES], C_HI);
        const char *ti = song_title();
        int maxw = (en_st.bann ? 134 : 160) - x, i;       /* (LOOP steht rechts vom Titel) */
        for (i = 0; i < 39 && ti[i]; i++) t[i] = ti[i];
        t[i] = 0;
        while (i > 0 && text_w(&FONT_S, t) > maxw) { t[--i] = 0; if (i > 2) { t[i - 1] = '.'; } }
        cv_text(x + 8, 7, &FONT_S, t, C_GRAY);
        t[0] = 0;
        t_int(t, proj.par[P_TEMPO]);
        cv_text(236 - text_w(&FONT_XS, t), 3, &FONT_XS, t, C_GRAY);
        x = 236 - text_w(&FONT_XS, "BPM");
        cv_text(x, 14, &FONT_XS, "BPM", C_DIM);
        /* Zustand: Play-Dreieck / Pause, BANN */
        int sx = 192;
        if (en_st.stopping) cv_text(sx - 6, 9, &FONT_XS, "END", (plat_ms() / 250u & 1u) ? C_WHITE : C_GRAY);
        else if (en_st.playing) { int k; for (k = 0; k < 7; k++) cv_rect(sx + k, 9 + k / 2, 1, 10 - (k / 2) * 2, C_HI); }
        else { cv_rect(sx, 9, 3, 10, C_GRAY); cv_rect(sx + 5, 9, 3, 10, C_GRAY); }
        if (en_st.bann) cv_text(sx - 46, 9, &FONT_XS, "LOOP", C_WHITE);
    }
    cv_rect(0, 27, 240, 1, C_LINE);
    cv_blit(0, 0);
}

static const char *knob_word(int p, const char *nm)
{
    static const char *const RAGEN[5] = {"No drums", "Calm", "As song", "Harder", "Frenzy!"};
    int v = proj.par[p < 0 ? 0 : p];
    if (p == P_RAGE) return RAGEN[en_rage_step(v)];
    if (p == P_KVLT) return v < 34 ? "Clean" : v < 67 ? "Tape" : "Demo";
    if (en_st.playing && (p == P_CHAOS || p == P_LEAD || p == P_FILLS)) return "next song";
    if (en_st.playing && (p == P_MINOR || p == P_SCALE)) return "next part";
    return nm;
}
static void draw_knobs(void)
{
    int i;
    uint32_t now = plat_ms();
    cv_begin(240, 68, C_BLACK);
    cv_rect(0, 0, 240, 1, C_LINE);
    for (i = 0; i < 4; i++) {
        int p = PAGE_PAR[ui.view][i], x = i * 60, lo, hi, v;
        char t[16];
        if (p == UP_NONE) continue;
        int lit = now - ui.knob_t[i] < 1200u, dim = knob_hint(p) != 0;
        const char *nm = par_name(p);
        if (lit && !dim && ui.knob_hi_par == p) nm = knob_word(p, nm);            /* beim Drehen: die Stufe, oder wann der Wert wirkt */
        cv_text(x + (60 - text_w(&FONT_XS, nm)) / 2, 8, &FONT_XS, nm, dim ? C_DIM : lit ? C_WHITE : C_GRAY);
        v = par_get(p);
        par_text(p, v, t);
        const felucca_font_t *f = text_w(&FONT_B, t) > 58 ? &FONT_XS : &FONT_B;
        cv_text(x + (60 - text_w(f, t)) / 2, 26, f, t, dim ? C_DIM : lit ? C_WHITE : C_HI);
        par_range(p, &lo, &hi);
        int w = hi > lo ? (v - lo) * 48 / (hi - lo) : 0;
        cv_rect(x + 6, 50, 48, 3, C_LINE);
        cv_rect(x + 6, 50, w, 3, dim ? C_LINE : lit ? C_WHITE : C_AMB);
        if (i < 3) cv_rect(x + 59, 8, 1, 50, C_LINE);
    }
    cv_blit(0, 172);
}

static void text_wrap(int x, int y, int w, const char *s, uint16_t c)
{
    char line[64];
    int n = 0, last_sp = -1, row = 0;
    const char *p = s;
    while (*p && row < 3) {
        line[n] = *p; line[n + 1] = 0;
        if (*p == ' ') last_sp = n;
        if (text_w(&FONT_XS, line) > w && last_sp > 0) {
            line[last_sp] = 0;
            cv_text(x, y + row * 14, &FONT_XS, line, c);
            row++;
            p -= (n - last_sp) - 1;
            n = 0; last_sp = -1;
            continue;
        }
        n++; p++;
        if (n >= 62) break;
    }
    if (n && row < 3) { line[n] = 0; cv_text(x, y + row * 14, &FONT_XS, line, c); }
}

static const char *const NOTE_NAME[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
static int ui_root(void) { return (proj.par[P_ROOT] + en_st.key_off) % 12; }   /* die Tonart, die gerade klingt (die Reise kann sie verschieben) */
/* Regler ohne Wirkung (0.9, nach Messung und Audit): abgedunkelt mit kurzem Hinweis. Der Wert bleibt, er wirkt wieder,
 * sobald der Zustand es erlaubt; das Abdunkeln erklärt nur, was gerade wirkt. Chaos bleibt überall aktiv. */
static const char *knob_hint(int p)
{
    static char t[32];
    int st = proj.par[P_STYLE] % EN_NSTYLES, k, lo0;
    switch (p) {
    case P_POOL: return proj.par[P_FXAUTO] == 0 ? "Auto-FX is 0" : 0;
    case P_VRATE: case P_VDENS: case P_VTEXT: return proj.par[P_VMODE] == 0 ? "Voice is Off" : 0;
    case P_BDEC: case P_FILLS: return st == ST_NIGHT ? "no effect in Nightwatch" : 0;
    case P_KTUNE: case P_KDEC: case P_KCLICK: case P_SNARE: case P_CYM: case P_HUMAN:
        return st == ST_NIGHT && proj.par[P_DLVL] == 0 ? "Drums are at 0" : 0;   /* (Drums hoch: Blast, Halftime, Tom ritual spielen) */
    case P_TUNING:                                       /* alle vier Stimmungen ergeben denselben tiefsten Ton (Tonart, wie sie klingt) */
        lo0 = en_low_note(0, ui_root());
        for (k = 1; k < 4; k++) if (en_low_note(k, ui_root()) != lo0) return 0;
        t[0] = 0; t_cat(t, "no effect in key "); t_cat(t, NOTE_NAME[ui_root()]);
        return t;
    default: return 0;
    }
}
static const char *chord_name(int rel, char *b)
{
    int pc = (rel + ui_root()) % 12;
    b[0] = 0;
    t_cat(b, (const char *[]){"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"}[pc]);
    {
        int q = en_chord_quality(rel);
        t_cat(b, q == 3 ? "5" : q == 2 ? "dim" : q == 0 ? "m" : "");
    }
    return b;
}

/* der Song: Logo, Teile, Akkorde */
static void draw_song(void)
{
    int i, x;
    if (logo_seed != en_st.seed || logo_style != en_st.song_style) { logo_style = en_st.song_style; logo_make(song_title(), en_st.seed); }
    cv_begin(240, 96, C_BLACK);
    logo_draw(0, RGB(232, 236, 242));
    if (proj.par[P_SCALE] == SC_CUSTOM) {                   /* Custom: die Töne der Skala unter dem Logo */
        uint16_t m = en_scale_mask(SC_CUSTOM);
        char k[48];
        int pc;
        k[0] = 0;
        for (pc = 0; pc < 12; pc++) if (m >> pc & 1u) { if (k[0]) t_cat(k, " "); t_cat(k, NOTE_NAME[(ui_root() + pc) % 12]); }
        cv_rect(0, 84, 240, 12, C_BLACK);
        cv_text((240 - text_w(&FONT_XS, k)) / 2, 84, &FONT_XS, k, C_HI);
    }
    cv_blit(0, 28);
    cv_begin(240, 48, C_BLACK);
    /* Teile: Kästchen, so breit wie lang */
    int tot = 0;
    for (i = 0; i < en_st.nparts; i++) tot += en_st.part_bars[i];
    if (tot <= 0) tot = 1;
    x = 4;
    for (i = 0; i < en_st.nparts; i++) {
        int w = (int)en_st.part_bars[i] * 232 / tot;
        int cur = i == en_st.part_i, nxt = en_st.part_next != 0xFF && en_st.part_type[i] == en_st.part_next;
        cv_rect(x, 2, w - 2, 16, cur ? C_HI : nxt ? C_AMB : C_LINE);
        const char *s = EN_PART_SHORT[en_st.part_type[i] % PT_N];
        if (text_w(&FONT_XS, s) < w - 3) cv_text(x + (w - 2 - text_w(&FONT_XS, s)) / 2, 3, &FONT_XS, s, cur ? C_BLACK : C_GRAY);
        if (cur) {
            float prog = ((float)en_st.bar_in_part + en_st.beat_frac) / (float)(en_st.part_bars[i] ? en_st.part_bars[i] : 1);
            if (prog > 1.0f) prog = 1.0f;
            cv_rect(x, 19, (int)((float)(w - 2) * prog), 2, C_WHITE);
        }
        x += w;
    }
    /* Feel und Akkorde */
    cv_text(4, 26, &FONT_B, EN_FEEL_NAME[en_st.feel % FE_N], en_st.feel == FE_BLAST ? C_WHITE : C_HI);
    int right = 236;
    {                                                  /* Tonart und Skala (des Stils), rechts */
        char k[24];
        k[0] = 0;
        t_cat(k, NOTE_NAME[ui_root() % 12]);
        t_cat(k, " ");
        t_cat(k, EN_SCALE_NAME[proj.par[P_SCALE] % EN_NSCALES]);
        right = 236 - text_w(&FONT_XS, k);
        cv_text(right, 31, &FONT_XS, k, C_GRAY);
    }
    {   /* die Akkorde zwischen Feel und Skala: passen sie nicht, kleiner und enger */
        char n[4], cn[4][12];
        int nc = en_st.chord_n < 4 ? en_st.chord_n : 4, w = 0, gap = 6;
        const felucca_font_t *f = &FONT_S;
        n[0] = 0;
        if (proj.par[P_PROG] > 0) t_int(n, proj.par[P_PROG]);   /* eine feste Folge: ihre Nummer davor (Auto: nichts) */
        for (i = 0; i < nc; i++) chord_name(en_st.chord_root[i], cn[i]);
        for (i = 0; i < nc; i++) w += text_w(f, cn[i]) + gap;
        if (n[0]) w += text_w(&FONT_XS, n) + 5;
        if (78 + w > right - 4) { f = &FONT_XS; gap = 4; w = 0; for (i = 0; i < nc; i++) w += text_w(f, cn[i]) + gap; if (n[0]) w += text_w(&FONT_XS, n) + 4; }
        x = 78;
        if (78 + w > right - 4) x = right - 4 - w;            /* (noch zu breit: nach links, ins Feel hinein ist frei genug) */
        if (n[0]) x = cv_text(x, 31, &FONT_XS, n, C_GRAY) + (f == &FONT_S ? 5 : 4);
        for (i = 0; i < nc; i++)
            x = cv_text(x, f == &FONT_S ? 27 : 30, f, cn[i], i == en_st.chord_i ? C_WHITE : C_DIM) + gap;
    }
    cv_blit(0, 124);
}

static void draw_album(void)
{
    int i;
    char t[40];
    cv_begin(240, 96, C_BLACK);
    cv_text(6, 2, &FONT_B, "ALBUM", C_HI);
    t[0] = 0; t_cat(t, "Song "); { char n[8]; t_int(n, en_st.song_no > 1u ? (int)en_st.song_no - 1 : 1); t_cat(t, n); }   /* (der erste ist beim Start schon gebaut) */
    cv_text(234 - text_w(&FONT_XS, t), 5, &FONT_XS, t, C_GRAY);
    for (i = 0; i < NFAV; i++) {
        int x = 4 + (i / 4) * 118, y = 24 + (i % 4) * 18, k;
        fav_t *f = &riffs_store.fav[i];
        char n[4]; t_int(n, i + 1);
        int sel = i == ui.fav_slot;
        cv_rect(x, y, 114, 16, sel ? C_LINE : C_BLACK);
        cv_text(x + 3, y + 1, &FONT_XS, n, sel ? C_WHITE : C_GRAY);
        if (f->used) {
            en_title(f->seed, f->style, t, 28);
            for (k = 0; t[k]; k++) ;
            while (k > 0 && text_w(&FONT_XS, t) > 98) { t[--k] = 0; if (k > 1) t[k - 1] = '.'; }
            cv_text(x + 14, y + 1, &FONT_XS, t, sel ? C_WHITE : C_HI);
        } else cv_text(x + 14, y + 1, &FONT_XS, "empty", C_DIM);
    }
    cv_blit(0, 28);
    cv_begin(240, 48, C_BLACK);
    {
        fav_t *f = &riffs_store.fav[ui.fav_slot];
        cv_text(6, 2, &FONT_XS, "Now:", C_GRAY);
        cv_text(46, 2, &FONT_XS, song_title(), C_WHITE);
        const char *back = ui.hist_i > 0 ? "OCT-: song back" : ui.hist_i < ui.hist_n - 1 ? "OCT+: forward" : "OCT-: (no song)", *st = EN_STYLE_SHORT[f->style % EN_NSTYLES];
        cv_text(6, 18, &FONT_XS, f->used ? "SAVE twice: replace" : "SAVE: store song here", C_GRAY);
        cv_text(6, 32, &FONT_XS, f->used ? "EDIT: load this song" : "EDIT: (slot empty)", f->used ? C_GRAY : C_DIM);
        cv_text(234 - text_w(&FONT_XS, back), 32, &FONT_XS, back, ui.hist_n > 1 ? C_GRAY : C_DIM);
        if (f->used) cv_text(234 - text_w(&FONT_XS, st), 18, &FONT_XS, st, C_HI);   /* (gleiche Titel gibt es in zwei Stilen) */
    }
    cv_blit(0, 124);
}

/* Seiten einer Taste: "1/2", "2/2" neben dem Namen (0.9), damit man sieht, dass die Taste weiterblättert */
static void page_count(int x)
{
    static const int8_t G[][3] = {{V_GTR, V_GTR2, -1}, {V_BASS, V_TONE, -1}, {V_DRUM, V_DRUM2, -1},
                                  {V_MIX, V_MIX2, V_ROOM}, {V_SETUP, V_SETUP2, V_GUIDE}, {V_FX, V_VOX, -1}};
    int g, j;
    for (g = 0; g < (int)(sizeof G / sizeof G[0]); g++)
        for (j = 0; j < 3; j++)
            if (G[g][j] == ui.view) {
                char t[6]; int n = G[g][2] >= 0 ? 3 : 2;
                t[0] = (char)('1' + j); t[1] = '/'; t[2] = (char)('0' + n); t[3] = 0;
                cv_text(x + 6, 6, &FONT_XS, t, C_GRAY);
                return;
            }
}
static void draw_page(void)
{
    int p0 = PAGE_PAR[ui.view][0], i;
    char t[32];
    cv_begin(240, 96, C_BLACK);
    page_count(cv_text(6, 2, &FONT_B, PAGE_NAME[ui.view], C_HI));
    switch (ui.view) {
    case V_DRUM: case V_DRUM2: {
        uint16_t k, s, c;
        static const char *const RN[3] = {"Cymbals", "Snare", "Kick"};
        int bl = en_st.blen >= 12 && en_st.blen <= 16 ? en_st.blen : 16;
        en_drum_rows(en_st.feel, en_st.meter, &k, &s, &c);
        int cur = (int)(en_st.beat_frac * (float)bl);
        if (cur >= bl) cur = bl - 1;
        for (i = 0; i < 3; i++) {
            uint16_t row = i == 0 ? c : i == 1 ? s : k;
            int st;
            cv_text(6, 28 + i * 20, &FONT_XS, RN[i], C_GRAY);
            for (st = 0; st < bl; st++) {
                int x = 52 + st * 11, on = row >> st & 1u;
                cv_rect(x, 30 + i * 20, 9, 12, on ? (st == cur ? C_WHITE : C_HI) : (st == cur ? C_DIM : C_LINE));
            }
        }
        {
            static const char *const MN[4] = {"4/4", "3/4", "6/8", "7/8"};
            cv_text(160, 4, &FONT_XS, EN_FEEL_NAME[en_st.feel % FE_N], C_WHITE);
            cv_text(214, 4, &FONT_XS, MN[en_st.meter & 3], C_GRAY);
        }
        break;
    }
    case V_TONE: {                                     /* die Töne der Skala ab dem Grundton, darunter die Akkorde des Riffs */
        uint16_t m = en_scale_mask(proj.par[P_SCALE]);
        int pc, k, n = en_st.chord_n < 4 ? en_st.chord_n : 4, x;
        for (pc = 0; pc < 12; pc++) {
            int on = m >> pc & 1u, xx = 6 + pc * 19;
            const char *nn = NOTE_NAME[(ui_root() + pc) % 12];
            cv_rect(xx, 28, 17, 22, pc == 0 ? C_HI : on ? C_LINE : C_BLACK);
            cv_text(xx + (17 - text_w(&FONT_XS, nn)) / 2, 31, &FONT_XS, nn, pc == 0 ? C_BLACK : on ? C_WHITE : C_DIM);
        }
        x = 6;
        for (k = 0; k < n; k++) {
            chord_name(en_st.chord_root[k], t);
            x = cv_text(x, 58, &FONT_S, t, k == en_st.chord_i ? C_WHITE : C_DIM) + 10;
        }
        cv_text(6, 82, &FONT_XS, proj.par[P_MINOR] ? "Force minor: every chord minor" : "Chords from the scale", C_GRAY);
        break;
    }
    case V_GTR: case V_GTR2: case V_PLAY: {
        int k, n = en_st.chord_n < 4 ? en_st.chord_n : 4, bw = 56;
        int x0 = (240 - n * bw) / 2;
        for (k = 0; k < n; k++) {                      /* die Akkordfolge des Riffs, der jetzige hell */
            chord_name(en_st.chord_root[k], t);
            cv_rect(x0 + k * bw + 2, 30, bw - 4, 46, k == en_st.chord_i ? C_LINE : C_BLACK);
            cv_text(x0 + k * bw + (bw - text_w(&FONT_M, t)) / 2, 41, &FONT_M, t, k == en_st.chord_i ? C_WHITE : C_DIM);
        }
        cv_text(6, 80, &FONT_XS, EN_FEEL_NAME[en_st.feel % FE_N], C_GRAY);
        if (ui.view == V_PLAY && proj.par[P_KEYS] == KEYS_ARR) {   /* die weißen Tasten und ihre Teile */
            static const char *const WN[10] = {"F3", "G3", "A3", "B3", "C4", "D4", "E4", "F4", "G4", "A4"};   /* mit Oktave (bis 0.8: F und F) */
            int a;
            cv_rect(0, 22, 240, 74, C_BLACK);
            for (a = 0; a < 10; a++) {
                int xx = 6 + (a / 5) * 118, yy = 24 + (a % 5) * 14;
                int nxt = a < 7 && en_st.part_next == a;
                cv_text(xx, yy, &FONT_XS, WN[a], C_WHITE);
                cv_text(xx + 22, yy, &FONT_XS, ARR_NAME[a], nxt ? C_WHITE : C_HI);
            }
        }
        if (ui.view == V_PLAY && proj.par[P_KEYS] == KEYS_SCALE) {   /* die 12 Töne ab dem Grundton, an oder aus */
            uint16_t m = en_scale_mask(proj.par[P_SCALE]);
            int pc;
            cv_rect(0, 22, 240, 74, C_BLACK);
            for (pc = 0; pc < 12; pc++) {
                int on = m >> pc & 1u, xx = 6 + (pc % 6) * 38, yy = 21 + (pc / 6) * 30;
                const char *nn = NOTE_NAME[(ui_root() + pc) % 12];
                const char *st = pc == 0 ? "ROOT" : on ? "ON" : "OFF";
                cv_rect(xx, yy, 34, 28, pc == 0 ? C_HI : on ? C_LINE : C_BLACK);
                cv_rect(xx, yy + 27, 34, 1, C_LINE);
                cv_text(xx + (34 - text_w(&FONT_S, nn)) / 2, yy, &FONT_S, nn, pc == 0 ? C_BLACK : on ? C_WHITE : C_DIM);
                cv_text(xx + (34 - text_w(&FONT_T, st)) / 2, yy + 16, &FONT_T, st, pc == 0 ? C_BLACK : on ? C_HI : C_DIM);
            }
            cv_text(6, 81, &FONT_XS, EN_SCALE_NAME[proj.par[P_SCALE] % EN_NSCALES], C_GRAY);
        }
        if (ui.view == V_PLAY) {
            const char *m = proj.par[P_KEYS] == KEYS_ARR ? "ARRANGER" : proj.par[P_KEYS] == KEYS_SCALE ? "KEYS: SCALE" :
                            en_st.keys_own ? "KEYS PLAYING" : "GENERATOR PLAYING";
            cv_text(234 - text_w(&FONT_XS, m), 5, &FONT_XS, m, en_st.keys_own ? C_WHITE : C_GRAY);
        }
        break;
    }
    case V_MIX: case V_MIX2: {                         /* acht Fader mit Pegelanzeige; die Regler steuern die helle Hälfte */
        static const char *const CH[8] = {"DRUM", "BASS", "GTR 1", "GTR 2", "LEAD", "VOX", "ATMO", "FX"};
        static const int8_t CP[8] = {P_DLVL, P_BLVL, P_GLVL, P_GLVL2, P_LLVL, P_VOX, P_ATMO, P_FXLVL};
        int half = ui.view == V_MIX2 ? 4 : 0;
        const char *m = half ? "SEL: ROOM" : "SEL: 5-8";
        cv_text(234 - text_w(&FONT_XS, m), 5, &FONT_XS, m, C_GRAY);
        for (i = 0; i < 8; i++) {
            int x = 4 + i * 29 + (i >= 4 ? 4 : 0), act = (i >= 4) == (half != 0), v = proj.par[CP[i]];
            int h = v * 42 / 100, mh = (int)en_st.mix_lvl[i] * 42 / 255;
            cv_text(x + (26 - text_w(&FONT_T, CH[i])) / 2, 22, &FONT_T, CH[i], act ? C_WHITE : C_DIM);
            cv_rect(x + 6, 36, 10, 42, C_LINE);
            cv_rect(x + 6, 78 - h, 10, h, act ? C_HI : C_DIM);
            cv_rect(x + 18, 78 - mh, 3, mh, act ? C_WHITE : C_GRAY);
            { char n[6]; t_int(n, v); cv_text(x + (26 - text_w(&FONT_T, n)) / 2, 81, &FONT_T, n, act ? C_HI : C_DIM); }
        }
        cv_rect(half ? 124 : 4, 32, 114, 1, C_HI);
        break;
    }
    case V_VOX: {                                      /* die Werte, dazu die Zeile, die gerade gesungen wird */
        int k;
        for (k = 0; k < 4; k++) {
            int p = PAGE_PAR[ui.view][k];
            int off = knob_hint(p) != 0;                    /* (wie unten an den Reglern; bis 0.8 auch Growl: Silben, kein Tempo, kein Text) */
            par_text(p, proj.par[p], t);
            cv_text(6, 26 + k * 13, &FONT_XS, par_name(p), off && p != P_VMODE ? C_DIM : C_GRAY);
            cv_text(90, 26 + k * 13, &FONT_XS, t, off && p != P_VMODE ? C_DIM : C_HI);
        }
        cv_text(6, 80, &FONT_XS, proj.par[P_VMODE] && en_st.vox_on && en_st.vox_text[0] ? (const char *)en_st.vox_text : "-",
                en_st.vox_on ? C_WHITE : C_DIM);
        break;
    }
    case V_BASS: {                                     /* die Hüllkurve des Basses */
        int x, dec = proj.par[P_BDEC], bite = proj.par[P_BENV];
        float k = 1.0f;
        for (x = 0; x < 200; x++) {
            float tms = (float)x * 2.0f;
            k = fm_exp2f(-tms / (float)dec * 1.442695f);
            int h = (int)(k * 50.0f), fh = (int)(fm_exp2f(-tms / 35.0f * 1.442695f) * (float)bite * 0.5f);
            cv_rect(20 + x, 82 - h, 1, h, C_LINE);
            if (fh > 0) cv_pset(20 + x, 82 - fh, C_HI);
        }
        cv_text(20, 84, &FONT_XS, "0", C_DIM);
        cv_text(200, 84, &FONT_XS, "400 ms", C_DIM);
        break;
    }
    case V_ROOM: case V_SETUP: case V_SETUP2: case V_ALBUM: default: {
        int k;
        if (ui.view == V_SETUP || ui.view == V_SETUP2) {   /* die Rechenlast: jetzt, Spitze seit dem Start, Aussetzer */
            char c[48], n[12];
            c[0] = 0; t_cat(c, "CPU "); t_int(n, (int)ui.cpu_now); t_cat(c, n); t_cat(c, "% MAX ");
            t_int(n, (int)ui.cpu_peak); t_cat(c, n); t_cat(c, "% DROPOUTS "); t_int(n, (int)plat_xruns()); t_cat(c, n);
            cv_text(234 - text_w(&FONT_XS, c), 5, &FONT_XS, c, ui.cpu_peak > 90 || plat_xruns() ? RGB(240, 90, 80) : C_GRAY);
        }
        if (ui.view == V_SETUP2) {                     /* der Akku */
            int b = plat_battery();
            cv_text(6, 28 + 2 * 16, &FONT_XS, "Battery", C_GRAY);
            if (b < 0 || b > 3) cv_text(90, 28 + 2 * 16, &FONT_XS, b < 0 ? "-" : "USB power", C_HI);
            else {
                for (k = 0; k < 3; k++) cv_rect(90 + k * 14, 30 + 2 * 16, 11, 10, k < b ? C_HI : C_LINE);
                if (b == 0) cv_text(136, 28 + 2 * 16, &FONT_XS, "low", C_WHITE);
            }
        }
        for (k = 0; k < 4; k++) {
            int p = PAGE_PAR[ui.view][k], lo, hi, v;
            if (p == UP_NONE) continue;
            par_range(p, &lo, &hi);
            v = par_get(p);
            int dm = knob_hint(p) != 0;
            cv_text(6, 28 + k * 16, &FONT_XS, par_name(p), dm ? C_DIM : C_GRAY);
            if (hi - lo <= 12) {                       /* eine Auswahl: der Wert als Text */
                par_text(p, v, t);
                cv_text(90, 28 + k * 16, &FONT_XS, t, dm ? C_DIM : C_HI);
            } else {
                cv_rect(90, 33 + k * 16, 140, 4, C_LINE);
                cv_rect(90, 33 + k * 16, hi > lo ? (v - lo) * 140 / (hi - lo) : 0, 4, dm ? C_DIM : C_HI);
            }
        }
        break;
    }
    }
    cv_blit(0, 28);
    cv_begin(240, 48, C_BLACK);
    int hp = ui.knob_hi_par != UP_NONE ? ui.knob_hi_par : p0;
    if (knob_hint(hp)) { char h[40]; h[0] = 0; t_cat(h, knob_hint(hp)); t_cat(h, "."); text_wrap(6, 4, 228, h, C_HI); }
    else text_wrap(6, 4, 228, hp == P_VMODE ? vmode_help() : help_of(hp), C_GRAY);
    cv_blit(0, 124);
}

/* Effekte, Anzeige V1 (0.9): die Tastatur F3 .. G5 als Bild, das Kürzel auf jeder Taste; weiß = Band, schwarz = Klang,
 * Raum, Stimmen; darunter groß der zuletzt gedrückte Effekt */
static const char *const FX_NOTE[12] = {"F", "F#", "G", "G#", "A", "A#", "B", "C", "C#", "D", "D#", "E"};
static int key_black(int k) { int pc = k % 12; return pc == 1 || pc == 3 || pc == 5 || pc == 8 || pc == 10; }
static int fx_state(int k, int *on, int *last, int *lat)   /* die Taste k (ab F3): Effekt oder -1 */
{
    int i = k < EN_FX_KEYS ? EN_FX_KEY[k] : -1;
    *on = i >= 0 && (en_st.fx_on >> i & 1u); *last = ui.fx_last == k + 1; *lat = i >= 0 && (ui.fx_latched >> i & 1u) && *on;
    return i;
}
static void fx_info(int y)                               /* Titelzeile rechts: Taste der letzten Wahl und ob gerastet */
{
    int lk = ui.fx_last - 1, i = lk >= 0 && lk < EN_FX_KEYS ? EN_FX_KEY[lk] : -1;
    char t[40];
    if (i < 0) { static const char *const H = "hold: play, tap: stays on"; cv_text(234 - text_w(&FONT_XS, H), y, &FONT_XS, H, C_GRAY); return; }
    t[0] = 0; t_cat(t, FX_NOTE[lk % 12]); { char n[4]; t_int(n, 3 + (lk + 5) / 12); t_cat(t, n); }
    t_cat(t, (ui.fx_latched >> i & 1u) && (en_st.fx_on >> i & 1u) ? "  stays on" : en_fx_once(i) ? "  tap: once" : "  hold or tap");
    cv_text(234 - text_w(&FONT_XS, t), y, &FONT_XS, t, C_GRAY);
}
static void key_label(int x, int y, const char *s, uint16_t c)    /* senkrecht, Buchstabe für Buchstabe */
{
    char ch[2] = {0, 0};
    for (; *s; s++, y += 12) { ch[0] = *s; cv_text(x - text_w(&FONT_XS, ch) / 2, y, &FONT_XS, ch, c); }
}
static void fx_body(int oy)                              /* 0.9: nur F3 .. C5 (die belegten Tasten), 12 weiße zu 20 Pixel */
{
    enum { WH = 106, BH = 54, NK = 20 };
    int Y0 = 20 - oy, k, wx = 0, on, last, lat;
    int16_t kx[NK];
    page_count(cv_text(6, 2 - oy, &FONT_B, "EFFECTS", C_HI));
    fx_info(5 - oy);
    for (k = 0; k < NK; k++) {
        if (key_black(k)) { kx[k] = (int16_t)wx; continue; }
        int i = fx_state(k, &on, &last, &lat);
        uint16_t bg = i < 0 ? RGB(40, 42, 48) : on ? C_WHITE : last ? RGB(205, 210, 220) : RGB(150, 155, 166);
        kx[k] = (int16_t)wx;
        cv_rect(wx, Y0, 19, WH, bg);
        if (i >= 0) key_label(wx + 10, Y0 + BH + 3, EN_FX_SHORT[i], C_BLACK);
        if (lat) cv_rect(wx + 3, Y0 + BH - 4, 13, 2, C_HI);
        wx += 20;
    }
    for (k = 1; k < 12; k++) cv_rect(k * 20 - 1, Y0, 1, WH, C_BLACK);   /* (die Fugen nach der Schrift: ein breites M ragte hinein) */
    for (k = 0; k < NK; k++) {
        if (!key_black(k)) continue;
        int i = fx_state(k, &on, &last, &lat), x = kx[k] - 7;
        cv_rect(x, Y0, 14, BH, C_BLACK);
        cv_rect(x + 1, Y0, 12, BH - 1, i < 0 ? RGB(22, 22, 26) : on ? C_HI : last ? RGB(70, 66, 58) : RGB(48, 50, 58));
        if (i >= 0) key_label(x + 7, Y0 + 2, EN_FX_SHORT[i], on ? C_BLACK : C_WHITE);
        if (lat) cv_rect(x + 3, Y0 + BH - 4, 8, 2, C_WHITE);
    }
    {
        int lk = ui.fx_last - 1, i = lk >= 0 && lk < EN_FX_KEYS ? EN_FX_KEY[lk] : -1;
        if (i >= 0) {
            cv_text(6, Y0 + WH + 1, &FONT_B, EN_FX_NAME[i], en_st.fx_on >> i & 1u ? C_WHITE : C_GRAY);
            cv_text(234 - text_w(&FONT_XS, key_black(lk) ? "sound" : "band"), Y0 + WH + 2, &FONT_XS, key_black(lk) ? "sound" : "band", C_DIM);
        } else cv_text(6, Y0 + WH + 2, &FONT_XS, "White = band, black = sound + voices", C_DIM);
    }
}
static void draw_fx(void)                                /* (eine Fläche hat höchstens 96 Zeilen: zwei Teile) */
{
    cv_begin(240, 96, C_BLACK); fx_body(0); cv_blit(0, 28);
    cv_begin(240, 48, C_BLACK); fx_body(96); cv_blit(0, 124);
}

static void draw_guide(void)                             /* 15 Zeilen zu 13 Pixeln (keine Regler: die ganze Höhe) */
{
    static const char *const G[15][2] = {
        {"PLAY", "play / end. Twice: stop now"}, {"EDIT", "tap: loop, hold: new song"},
        {"SAVE", "tap: save, hold: reset style"}, {"HOME", "Song, Album, Mood"},
        {"ALBUM", "SAVE store, EDIT load"}, {"", "OCT- song back, OCT+ forward"},
        {"PRESETS", "style"}, {"ALGORITHM", "chord progression"}, {"SELECT", "pages. With HOME: tempo"},
        {"FX", "effects, again: vocals"}, {"ENV / ARP", "guitars / perform"}, {"LFO / SEQ", "bass, key / drums"},
        {"SEL / GLO", "mixer, room / setup"}, {"OCT- OCT+", "octave of the lead"},
        {"Hold 1.5 s", "ENV ARP LFO SEQ SEL: reset"}};
    static const uint8_t R0[4] = {0, 7, 14, 15}, HH[3] = {96, 96, 20};
    int c, i, y = 28;
    for (c = 0; c < 3; c++) {
        cv_begin(240, HH[c], C_BLACK);
        for (i = R0[c]; i < R0[c + 1]; i++) {
            cv_text(6, 2 + (i - R0[c]) * 13, &FONT_XS, G[i][0], C_HI);
            cv_text(74, 2 + (i - R0[c]) * 13, &FONT_XS, G[i][1], C_GRAY);
        }
        cv_blit(0, (uint32_t)y);
        y += HH[c];
    }
}

static void draw(void)
{
    if (ui.view == V_PIC) { pic_draw(); return; }
    draw_header();
    if (ui.view == V_SONG) draw_song();
    else if (ui.view == V_ALBUM) draw_album();
    else if (ui.view == V_FX) draw_fx();
    else if (ui.view == V_GUIDE) draw_guide();
    else draw_page();
    if (ui.view != V_GUIDE) draw_knobs();
}

/* ================================================================== Eingabe */
static void view_set(int v)
{
    if (v != V_PIC && v != V_FX && v != V_GUIDE && v != V_VOX) ui.last_main = v;
    if (ui.view == V_PIC && v != V_PIC) lcd_fill(0, 0, 240, 240, C_BLACK);
    if (v == V_PIC && ui.view != V_PIC) { ui.face_t = 0; ui.face_next = 0; ui.pic_from = ui.view; }
    ui.view = v;
    ui.knob_hi_par = UP_NONE;
    ui.redraw = 1;
}
static int pic_back(void) { return ui.pic_from == V_FX || ui.pic_from == V_VOX ? ui.pic_from : ui.last_main; }   /* zurück vom Mood-Screen: die Seite davor */
static int is_fx_mode(void) { return ui.view == V_FX || (ui.view == V_PIC && ui.pic_from == V_FX) || (ui.btn >> B_FX & 1u); }

/* Arrangeur: weiße Tasten = Songteile, dann Weiter, Bann, neuer Song */
static int arr_action(int k)
{
    static const int8_t W[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
    int i;
    for (i = 0; i < 10; i++) if (W[i] == k) return i;
    return -1;
}

/* eine Seitentaste gehalten: die Werte ihrer Seiten zurück auf das Rezept des Stils (SAVE macht es dauerhaft) */
static void page_reset(int b)
{
    static const struct { int8_t btn, v1, v2, v3; } PG[] = {
        {B_ENV, V_GTR, V_GTR2, -1}, {B_ARP, V_PLAY, -1, -1}, {B_LFO, V_BASS, V_TONE, -1},
        {B_SEQ, V_DRUM, V_DRUM2, -1}, {B_SEL, V_MIX, V_MIX2, V_ROOM}};   /* (ROOM fehlte bis 0.9.2) */
    int16_t r[P_NPARAMS];
    char t[28];
    int i, k;
    for (i = 0; i < (int)(sizeof PG / sizeof PG[0]); i++) {
        if (PG[i].btn != b) continue;
        if (ui.page_from != PG[i].v1 && ui.page_from != PG[i].v2 && ui.page_from != PG[i].v3) return;   /* von einer anderen Seite: halten blättert nur (bis 20.12. setzte es zurück) */
        int v = ui.page_from;
        en_style_recipe(proj.par[P_STYLE] % EN_NSTYLES, r);
        for (k = 0; k < 4; k++) {                    /* nur die Seite, die zu sehen war (bis 20.12.: beide Seiten der Taste) */
            int p1 = PAGE_PAR[v][k];
            if (p1 >= 0) par_set(p1, r[p1]);
        }
        view_set(v);                                 /* halten blättert nicht */
        t[0] = 0; t_cat(t, PAGE_NAME[v]); if (v == V_MIX) t_cat(t, " 1-4"); if (v == V_MIX2) t_cat(t, " 5-8");
        ui_say(t, "RESET");                         /* (SAVE leuchtet: speichern zum Behalten) */
        ui.dirty = 1;
        return;
    }
}
static void new_song(void)                   /* EDIT gehalten, Arrangeur: sofort (ein vorgemerkter Wechsel verfällt) */
{
    pend_cancel();
    ui.style_t = 0;                          /* (im Stopp: der Song nach der Stilwahl ist dieser, es kommt kein zweiter) */
    en_new_song(0);
    ui_say("NEW SONG", "");
}

/* ------------------------------------------------------------------ Songs merken: Album und Song zurück */
/* der Song, der jetzt läuft: Seed, Stil, Form, die Werte, mit denen er gebaut ist, und seine Tonart */
static void song_snap(song_t *s)
{
    uint16_t m = (uint16_t)proj.par[P_CMASK];
    s->f.seed = en_st.seed; s->f.style = en_st.song_style; s->f.used = 1; s->f.rsv[0] = en_st.form; s->f.rsv[1] = 0;
    s->x.tag = song_tag(s->f.seed, s->f.style);
    s->x.chaos = en_st.cs_chaos; s->x.lead = en_st.cs_lead; s->x.fills = en_st.cs_fills;
    s->x.scale = (uint8_t)proj.par[P_SCALE]; s->x.prog = (uint8_t)proj.par[P_PROG]; s->x.root = (uint8_t)proj.par[P_ROOT];
    s->x.tune_min = (uint8_t)(proj.par[P_TUNING] | (proj.par[P_MINOR] ? 4 : 0));
    s->x.key_off = en_st.key_off; s->x.mask_lo = (uint8_t)m; s->x.mask_hi = (uint8_t)(m >> 8);
}
static int song_same(const song_t *a, const song_t *b)
{
    return a->f.used && b->f.used && a->f.seed == b->f.seed && a->f.style == b->f.style && a->f.rsv[0] == b->f.rsv[0];
}
static const char *song_name(const song_t *s) { static char t[32]; en_title(s->f.seed, s->f.style, t, sizeof t); return t; }
static void song_load(const song_t *s)       /* einen gemerkten Song spielen; Regler, die ihn bestimmen, springen mit */
{
    int k, ch = s->f.style != proj.par[P_STYLE];
    pend_cancel();
    ui.style_t = 0;                          /* (bis 20.12. lief der Stil-Timer weiter) */
    project_style(s->f.style);
    if (s->x.tag) {
        const struct { uint8_t p; int16_t v; } V[] = {
            {P_CHAOS, s->x.chaos}, {P_LEAD, s->x.lead}, {P_FILLS, s->x.fills}, {P_CMASK, (int16_t)(s->x.mask_lo | s->x.mask_hi << 8)},
            {P_SCALE, s->x.scale}, {P_PROG, s->x.prog}, {P_ROOT, s->x.root}, {P_TUNING, s->x.tune_min & 3}, {P_MINOR, s->x.tune_min >> 2 & 1}};
        for (k = 0; k < (int)(sizeof V / sizeof V[0]); k++) {
            const en_param_t *q = en_param_info(V[k].p);
            if (V[k].v < q->lo || V[k].v > q->hi || proj.par[V[k].p] == V[k].v) continue;
            proj.par[V[k].p] = V[k].v; en_set(V[k].p, V[k].v); ch = 1;
        }
        if (proj.par[P_PROG] > en_prog_count(proj.par[P_STYLE])) { proj.par[P_PROG] = 0; en_set(P_PROG, 0); }
    }
    en_new_song_key(s->f.seed, s->f.rsv[0], s->x.tag ? s->x.key_off : 0);
    if (ch) ui.dirty = 1;                    /* (Stil oder Werte weichen vom Gespeicherten ab: SAVE leuchtet) */
    ui.song_wait = 1;
    ui.redraw = 1;
}
static int fav_free(void) { int i; for (i = 0; i < NFAV; i++) if (!riffs_store.fav[i].used) return i; return -1; }
/* je Frame: ein neuer Song? Dann die Liste weiterschieben (nur gespielte Songs zählen); sonst den jetzigen nachführen */
static void song_watch(void)
{
    if (en_st.song_no != ui.song_seen) {
        ui.song_seen = en_st.song_no; ui.redraw = 1; ui.song_wait = 0;
        if (ui.hist_mine) ui.hist_mine = 0;
        else if (!ui.hist_n) ui.hist_n = 1;
        else if (ui.hist_heard || ui.hist_i < ui.hist_n - 1) {
            song_t cur = ui.hist[ui.hist_i]; int k;
            for (k = ui.hist_i; k < ui.hist_n - 1; k++) ui.hist[k] = ui.hist[k + 1];   /* (nach "zurück": der gespielte ist der letzte davor) */
            ui.hist[ui.hist_n - 1] = cur;
            if (ui.hist_n == NHIST) { for (k = 0; k < NHIST - 1; k++) ui.hist[k] = ui.hist[k + 1]; ui.hist_n--; }
            ui.hist_i = ui.hist_n++;
        }
        ui.hist[ui.hist_i].f.used = 0;
        ui.hist_heard = 0; ui.hist_steps = en_st.steps;
        if (ui.fav_auto && !ui.fav_fail && riffs_store.fav[ui.fav_slot].used && fav_free() >= 0) ui.fav_slot = fav_free();
        return;
    }
    if (ui.song_wait || ui.style_t || proj.par[P_STYLE] != en_st.song_style || (ui.pend_armed && en_st.sw_count != ui.sw_seen)) return;
    song_snap(&ui.hist[ui.hist_i]);
    if (en_st.playing && en_st.steps - ui.hist_steps > 16u) ui.hist_heard = 1;   /* (mehr als ein Takt gespielt) */
}
static void song_step(int dir)               /* Album, OCT- / OCT+: der Song davor, danach */
{
    int t = ui.hist_i + dir;
    if (ui.song_wait) return;
    if (t < 0 || t >= ui.hist_n || !ui.hist[t].f.used) { ui_say(dir < 0 ? "NO SONG" : "NO SONG", dir < 0 ? "BEFORE THIS" : "AFTER THIS"); return; }
    ui.hist_i = t; ui.hist_mine = 1;
    song_load(&ui.hist[t]);
    ui_say(dir < 0 ? "BACK" : "FORWARD", song_name(&ui.hist[t]));
}
/* SAVE im Album. 1: die Bank ist gefüllt, jetzt schreiben; 0: erst nachfragen */
static int album_store(uint32_t now)
{
    song_t s, old;
    if (ui.fav_fail == ui.fav_slot + 1) return 1;   /* der letzte Versuch schlug fehl: derselbe Song noch einmal (bis 0.9.2 der jetzige) */
    if (ui.ovr_t && ui.ovr_slot == ui.fav_slot && now - ui.ovr_t < 4000u) { fav_put(ui.fav_slot, &ui.ovr); ui.ovr_t = 0; return 1; }
    song_snap(&s);
    fav_get(ui.fav_slot, &old);
    if (old.f.used && !song_same(&old, &s)) {      /* belegt: erst das zweite SAVE ersetzt (den Song, der beim ersten lief) */
        ui.ovr = s; ui.ovr_t = now ? now : 1; ui.ovr_slot = ui.fav_slot;
        ui_say("REPLACE?", "PRESS SAVE AGAIN"); ui.msg_until = now + 4000u;
        return 0;
    }
    fav_put(ui.fav_slot, &s);
    return 1;
}

/* einen Ton der Skala schalten: aus einer festen Skala wird zuerst Custom (mit ihrer Maske) */
static void scale_key(int pc)
{
    uint16_t m = en_scale_mask(proj.par[P_SCALE]), out;
    int rc;
    char a[24];
    pc = (pc % 12 + 12) % 12;
    rc = en_scale_toggle(m, pc, &out);
    a[0] = 0; t_cat(a, NOTE_NAME[(ui_root() + pc) % 12]);
    if (rc == 1) { ui_say(a, "ROOT STAYS"); return; }
    if (rc == 2) { ui_say("AT LEAST", "3 NOTES"); return; }
    if (proj.par[P_SCALE] != SC_CUSTOM) par_set(P_SCALE, SC_CUSTOM);
    par_set(P_CMASK, out);
    ui_say(a, out >> pc & 1u ? (en_st.playing ? "ON, FROM NEXT PART" : "ON") : (en_st.playing ? "OFF, FROM NEXT PART" : "OFF"));
}

static void keys_input(uint32_t keys)
{
    uint32_t k, now = plat_ms();
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        int down = (keys & bit) && !(ui.keys & bit), up = !(keys & bit) && (ui.keys & bit);
        if (!down && !up) continue;
        ui.touch_t = now;
        if (up && ui.key_unlatch[k]) { ui.key_unlatch[k] = 0; ui.key_fx[k] = 0; ui.redraw = 1; continue; }   /* (auch wenn FX schon los ist: bis 0.9.2 blieb der nächste gehaltene Effekt an) */
        if (down) ui.key_unlatch[k] = 0;
        if (up && ui.key_note[k]) { ui.key_note[k] = 0; en_key(53 + (int)k, 0); continue; }   /* (bis 20.12.: nach FX blieb der Ton hängen) */
        if (is_fx_mode() || ui.key_fx[k]) {
            int i = k < EN_FX_KEYS ? EN_FX_KEY[k] : -1;      /* (0.9: die Belegung ist eine Tabelle; bis 0.8 Taste = Effekt-Nummer) */
            if (up && ui.key_fx[k]) i = ui.key_fx[k] - 1;    /* (das Loslassen gehört zum Effekt, den die Taste beim Drücken bekam) */
            if (i < 0) { if (down) { ui.fx_last = 0; ui_say("FREE KEY", ""); ui.redraw = 1; } continue; }
            if (down) {
                ui.fx_last = (int)k + 1;
                if (ui.btn >> B_FX & 1u) ui.fx_used = 1;
                ui.key_t[k] = now;
                if ((ui.fx_latched >> i & 1u) && (en_st.fx_on >> i & 1u)) { ui.fx_latched &= ~(1u << i); en_fx(i, 0); ui.key_unlatch[k] = 1; }
                else { ui.fx_latched &= ~(1u << i); en_fx(i, 1); ui.key_fx[k] = (uint8_t)(i + 1); ui_say(EN_FX_NAME[i], en_fx_silent(i) ? "DRUMS AT 0" : ""); }
            } else {
                if (ui.key_fx[k]) {
                    int j = ui.key_fx[k] - 1;
                    if (now - ui.key_t[k] < 300u && en_fx_once(j)) en_fx(j, 2);   /* getippt: Fill, Bell, Pick slide klingen einmal (1.0) */
                    else if (now - ui.key_t[k] < 300u) ui.fx_latched |= 1u << j;  /* getippt: bleibt an */
                    else en_fx(j, 0);                                         /* gehalten: nur so lange */
                }
                ui.key_fx[k] = 0;
            }
            ui.redraw = 1;
            continue;
        }
        if (proj.par[P_KEYS] == KEYS_SCALE) {               /* Skala: die Taste schaltet ihren Ton (Custom), spielt nichts */
            if (down) scale_key((53 + (int)k - ui_root()) % 12);
            continue;
        }
        if (proj.par[P_KEYS] == KEYS_ARR) {
            int a = arr_action((int)k);
            if (!down || a < 0) continue;
            if (a < 7) { en_part_req(a); ui_say("UP NEXT", ARR_NAME[a]); }
            else if (a == 7) { en_next_part(); ui_say("NEXT", ""); }
            else if (a == 8) { en_bann(!en_st.bann); ui_say("LOOP", en_st.bann ? "OFF" : "ON"); }
            else if (ui.arr_new_t && now - ui.arr_new_t < 1500u) { ui.arr_new_t = 0; new_song(); }
            else { ui.arr_new_t = now ? now : 1; ui_say("NEW SONG?", "PRESS A4 AGAIN"); }   /* (bis 20.12.: sofort, ein Fehlgriff verwarf den Song) */
            continue;
        }
        if (down && !en_st.playing) ui_say("PRESS PLAY", "");   /* (im Stopp spielen die Tasten nichts) */
        if (down) ui.key_note[k] = 1;
        en_key(53 + (int)k, down);
    }
}

static void knob_turn(int i, int e)
{
    int p = PAGE_PAR[ui.view][i], lo, hi, step = 1;
    uint32_t now = plat_ms();
    if (p == UP_NONE) return;
    par_range(p, &lo, &hi);
    if (hi - lo > 40 && now - ui.enc_t[i] < 60u) step = (hi - lo) / 25;
    if (step < 1) step = 1;
    ui.enc_t[i] = now;
    par_set(p, par_get(p) + e * step);
    ui.knob_t[i] = now;
    ui.knob_hi = i;
    ui.knob_hi_par = p;
    ui.redraw = 1;
}

static void input(void)
{
    uint32_t btn = plat_buttons(), keys = plat_keys(), now = plat_ms(), k;
    int32_t e;
    if (btn != ui.btn || keys != ui.keys) { ui.touch_t = now; en_entropy(now); }   /* (der Zeitpunkt würfelt die nächsten Songs) */
    if (ui.dark && (btn & ~ui.btn || keys & ~ui.keys)) ui.dark = 0;
    keys_input(keys);
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        int down = (btn & bit) && !(ui.btn & bit), up = !(btn & bit) && (ui.btn & bit);
        if (k == B_REC) continue;                                              /* REC: ohne Funktion (0.9.1, Rekorder entfernt) */
        if (ui.view == V_PIC && down && k != B_PLAY) {                         /* Mood-Screen: eine Taste holt die Seite (HOME: Song) */
            view_set(k == B_HOME ? V_SONG : pic_back()); ui.home_t = 0; ui.btn = btn; return;
        }
        if (ui.view == V_PIC && down) view_set(pic_back());   /* PLAY: wirkt gleich */
        if (down) {
            ui.page_from = ui.view;
            switch (k) {
            case B_PLAY:
                if (!en_st.playing && ui.stop_t && now - ui.stop_t < ui.stop_len) { ui_say("OFF", ""); }   /* zweiter STOP nach dem Schluss: bleibt aus */
                else if (!en_st.playing) {
                    if (ui.style_t) { ui.style_t = 0; en_new_song(0); }   /* gerade ein anderer Stil gewählt: gleich sein Song (bis 0.9.2 erst der alte) */
                    en_play(1); ui_say("PLAYING", "");
                }
                else if (!en_st.stopping) { en_play(0); ui.stop_t = now; ui.stop_len = 1500; ui_say("END", "AT BAR END"); }
                else { en_play(0); ui.stop_t = now; ui.stop_len = 350; ui_say("OFF", "NOW"); }   /* (gewollt aus: PLAY geht gleich wieder) */
                break;
            case B_EDIT: ui.edit_t = now; break;
            case B_SAVE: ui.save_t = now; break;
            case B_FX: ui.fx_t = now; ui.fx_used = 0; break;
            case B_HOME: ui.home_t = 1; break;               /* (die Seite wechselt beim Loslassen: HOME + SELECT ist das Tempo) */
            case B_ENV: view_set(ui.view == V_GTR ? V_GTR2 : V_GTR); ui.page_t = now; ui.page_btn = B_ENV; break;
            case B_ARP: view_set(V_PLAY); ui.page_t = now; ui.page_btn = B_ARP; break;
            case B_LFO: view_set(ui.view == V_BASS ? V_TONE : V_BASS); ui.page_t = now; ui.page_btn = B_LFO; break;
            case B_SEQ: view_set(ui.view == V_DRUM ? V_DRUM2 : V_DRUM); ui.page_t = now; ui.page_btn = B_SEQ; break;
            case B_SEL: view_set(ui.view == V_MIX ? V_MIX2 : ui.view == V_MIX2 ? V_ROOM : V_MIX); ui.page_t = now; ui.page_btn = B_SEL; break;
            case B_GLO: view_set(ui.view == V_SETUP ? V_SETUP2 : ui.view == V_SETUP2 ? V_GUIDE : V_SETUP); break;
            case B_OCTDN: case B_OCTUP: {
                char t[8];
                if (ui.view == V_ALBUM) { song_step(k == B_OCTUP ? 1 : -1); break; }
                par_set(P_LOCT, proj.par[P_LOCT] + (k == B_OCTUP ? 1 : -1));
                par_text(P_LOCT, proj.par[P_LOCT], t);
                ui_say("OCTAVE", t);
                break;
            }
            default: break;
            }
        }
        if (up) {
            if (k == B_HOME && ui.home_t) { ui.home_t = 0; view_set(ui.view == V_SONG ? V_ALBUM : ui.view == V_ALBUM ? V_PIC : V_SONG); }
            if (k == B_EDIT && ui.edit_t) {
                if (ui.view == V_ALBUM) {                     /* Album: den gemerkten Song laden */
                    song_t s;
                    fav_get(ui.fav_slot, &s);
                    if (s.f.used) { song_load(&s); ui_say("LOADED", song_name(&s)); }
                    else ui_say("SLOT EMPTY", "");
                } else { en_bann(!en_st.bann); ui_say("LOOP", en_st.bann ? "OFF" : "ON: THE PART LOOPS"); }
                ui.edit_t = 0;
            }
            if (k == B_SAVE && ui.save_t && ui.view == V_ALBUM && (ui.style_t || pend_any())) {
                ui_say("WAIT", "THE NEW SONG COMES FIRST");   /* sonst: alter Seed mit neuem Stil */
                ui.save_t = 0;
            }
            if (k == B_SAVE && ui.save_t && (ui.view != V_ALBUM || album_store(now))) {
                int alb = ui.view == V_ALBUM;
                if (alb) ui.riffs_dirty = 1;
                int a = project_save(), b = riffs_save();   /* (bis 20.12. meldete das Album STORED vor dem Schreiben) */
                if (a == 0 && b == 0) {
                    song_t s; fav_get(ui.fav_slot, &s);
                    if (alb) { ui_say("STORED", song_name(&s)); ui.fav_auto = 1; } else ui_say("SAVED", "");
                    ui.dirty = 0; ui.riffs_dirty = 0; ui.fav_fail = 0;
                } else {
                    if (alb) ui.fav_fail = ui.fav_slot + 1;
                    ui_say("SAVE FAILED", "PRESS SAVE TO RETRY");
                }
            }
            if (k == B_SAVE) ui.save_t = 0;
            if (k == B_FX) {
                if (!ui.fx_used) view_set(ui.view == V_FX ? V_VOX : ui.view == V_VOX ? ui.last_main : V_FX);   /* FX, VOCALS, zurück */
                ui.fx_t = 0;
            }
        }
    }
    /* gehaltene Knöpfe */
    if (ui.edit_t && (btn >> B_EDIT & 1u) && now - ui.edit_t > 1100u) { ui.edit_t = 0; new_song(); }
    if (ui.page_t && !(btn >> ui.page_btn & 1u)) ui.page_t = 0;
    if (ui.page_t && now - ui.page_t > 1500u) { ui.page_t = 0; page_reset(ui.page_btn); }
    if (ui.save_t && (btn >> B_SAVE & 1u) && now - ui.save_t > 1500u) {
        ui.save_t = 0; project_style_reset(); ui.dirty = 1; ui_say("STYLE RESET", "SAVE TO KEEP");
    }
    /* Drehgeber */
    for (k = 0; k < NE; k++) {
        if ((e = plat_enc((int)k)) == 0) continue;
        ui.touch_t = now; en_entropy(now ^ (uint32_t)e << 16); ui.dark = 0;
        if (ui.view == V_PIC) { view_set(pic_back()); ui.wake_t = now ? now : 1; ui.wake_enc = (uint8_t)k; continue; }   /* der Dreh weckt nur (bis 20.12. änderte er schon Tempo oder Wert) */
        if (ui.wake_t && k == ui.wake_enc && now - ui.wake_t < 400u) continue;   /* (die restlichen Rasten derselben Bewegung auch) */
        if (k == EN_SELECT) {
            if (btn >> B_HOME & 1u) {                        /* HOME halten: Tempo (die Seite bleibt) */
                ui.home_t = 0;
                par_set(P_TEMPO, proj.par[P_TEMPO] + e * (now - ui.enc_t[0] < 60u ? 5 : 1));
                ui.enc_t[0] = now;
                char t[12]; par_text(P_TEMPO, proj.par[P_TEMPO], t); ui_say("TEMPO", t);
            } else {
                int i, n = (int)sizeof PAGE_ORDER, cur = 0;
                for (i = 0; i < n; i++) if (PAGE_ORDER[i] == ui.view) cur = i;
                cur = ((cur + (e > 0 ? 1 : -1)) % n + n) % n;
                view_set(PAGE_ORDER[cur]);
            }
        } else if (k == EN_ALGO) {                           /* die Akkordfolge des Stils: Auto, 1..n (rundum) */
            int st = ui.pend_style >= 0 ? ui.pend_style : proj.par[P_STYLE] % EN_NSTYLES, n = en_prog_count(st) + 1;
            int base = ui.pend_prog >= 0 ? ui.pend_prog : st != proj.par[P_STYLE] % EN_NSTYLES ? proj.slot[st][P_PROG] : proj.par[P_PROG];
            int v = ((base + (e > 0 ? 1 : -1)) % n + n) % n;
            if (en_st.playing) {                             /* vormerken: auf der Eins, derselbe Song */
                ui.pend_prog = v;
                if (ui.pend_style < 0 && v == proj.par[P_PROG]) {   /* zurück auf die Folge, die läuft: kein Wechsel (1.0) */
                    ui.pend_prog = -1;
                    if (!ui.pend_new) { pend_cancel(); prog_say(st, v); } else pend_touch();
                } else pend_touch();
            } else {
                par_set(P_PROG, v);
                prog_say(st, v);
            }
        } else if (k == EN_PRESET) {
            if (en_st.playing) {
                int cur = proj.par[P_STYLE] % EN_NSTYLES, base = ui.pend_style >= 0 ? ui.pend_style : cur;
                ui.pend_style = style_step(base, e > 0 ? 1 : -1);
                ui.pend_prog = -1;                           /* (eine Folge gehört zu ihrem Stil: der neue bringt seine eigene mit) */
                if (ui.pend_style == cur) {                  /* zurück auf den Stil, der läuft: der Song bleibt (1.0) */
                    ui.pend_style = -1;
                    if (!ui.pend_new) { pend_cancel(); ui_say(EN_STYLE_NAME[cur], "STAYS"); } else pend_touch();
                } else pend_touch();
            } else {
                project_style(style_step(proj.par[P_STYLE] % EN_NSTYLES, e > 0 ? 1 : -1));
                ui.dirty = 1;
                ui_say("STYLE", EN_STYLE_NAME[proj.par[P_STYLE] % EN_NSTYLES]);
                ui.style_t = proj.par[P_STYLE] != en_st.song_style ? now : 0;   /* (zurück beim Stil des Songs: er bleibt) */
            }
        } else knob_turn((int)k - EN_K1, e);
    }
    if (ui.style_t && now - ui.style_t > 1500u) { ui.style_t = 0; en_new_song(0); }
    ui.keys = keys;
    ui.btn = btn;
}

static void lights(void)
{
    uint32_t b = 0, kl = 0, kd = 0, k;
    static const uint8_t VB[V_N] = {B_HOME, B_HOME, B_HOME, B_ENV, B_ENV, B_ARP, B_ARP, B_LFO, B_LFO, B_SEQ, B_SEQ, B_SEL, B_GLO, B_GLO, B_GLO, B_FX,
                                    B_SEL, B_SEL, B_FX};
    if (!proj.leds || ui.dark) { plat_lights(0, 0, 0, 0, 0); return; }
    b |= 1u << VB[ui.view];
    if (en_st.playing && !(en_st.stopping && (plat_ms() / 250u & 1u))) b |= LED_PLAY_GREEN;   /* blinkt beim Ende */
    if (ui.dirty || ui.riffs_dirty) b |= 1u << B_SAVE;
    if (en_st.bann) b |= 1u << B_EDIT;
    if (is_fx_mode()) {
        for (k = 0; k < NKEYS && k < EN_FX_KEYS; k++) {     /* belegt schwach, an hell, frei aus */
            int i = EN_FX_KEY[k];
            if (i < 0) continue;
            if (en_st.fx_on >> i & 1u) kl |= 1u << k; else kd |= 1u << k;
        }
    } else if (proj.par[P_KEYS] == KEYS_ARR) {
        for (k = 0; k < NKEYS; k++) if (arr_action((int)k) >= 0) kd |= 1u << k;
        if (en_st.part_next != 0xFF) for (k = 0; k < NKEYS; k++) if (arr_action((int)k) == en_st.part_next) kl |= 1u << k;
    } else {                                                 /* die Skala auf der Tonart */
        uint16_t m = en_scale_mask(proj.par[P_SCALE]);
        for (k = 0; k < NKEYS; k++) {                        /* Grundton hell, Skalentöne mittel, die übrigen dunkel */
            int pc = ((53 + (int)k) - ui_root()) % 12;
            if (pc < 0) pc += 12;
            if (pc == 0) kl |= 1u << k; else if (m >> pc & 1u) kd |= 1u << k;
        }
        if (proj.par[P_KEYS] != KEYS_SCALE) kl |= ui.keys;   /* gedrückte Tasten hell (im Skala-Modus zeigt das Licht die Skala) */
        kd &= ~kl;
    }
    plat_lights(b, kl, 0, kd, 1);
}

/* ================================================================== Rahmen */
void ui_init(void)
{
    ui.view = V_SONG; ui.last_main = V_SONG;
    ui.knob_hi_par = UP_NONE;
    ui.touch_t = plat_ms();
    ui.hp = -1;
    pend_clear();
    ui.sw_seen = en_st.sw_count;
    ui.fav_auto = 1; ui.fav_slot = fav_free() >= 0 ? fav_free() : 0;   /* der erste freie Platz (1.0) */
    ui.batt_t = plat_ms();
    ui.splash = 1;
    ui.splash_t0 = plat_ms();
    pic_init();
    logo_make("FROST", 0x46524F53u);
    lcd_fill(0, 0, 240, 240, C_BLACK);
    palette_set(4);                                          /* MONO: Black Metal ist schwarzweiß */
    ui.redraw = 1;
}

static void splash_input(void);
void ui_input_only(void) { if (ui.splash) splash_input(); else input(); }

/* der Splash: jede Taste, jeder Regler blendet ihn schnell aus (und tut sonst nichts) */
static void splash_input(void)
{
    uint32_t btn = plat_buttons(), keys = plat_keys(), now = plat_ms(), k;
    int any = (btn & ~ui.btn) || (keys & ~ui.keys);
    for (k = 0; k < NE; k++) if (plat_enc((int)k)) any = 1;
    if (any) en_entropy(now);
    if (any && (!ui.splash_fade_t || ui.splash_fade_len > 300u)) {
        uint32_t f = ui.splash_fade_t ? now - ui.splash_fade_t : 0;
        if (!ui.splash_fade_t || f < ui.splash_fade_len - 300u) { ui.splash_fade_t = now; ui.splash_fade_len = 300u; }
    }
    if (btn & ~ui.btn & (1u << B_PLAY)) ui.splash_play = 1;   /* PLAY im Splash: nach dem Ausblenden einmal (bis 20.12.: verschluckt) */
    ui.btn = btn; ui.keys = keys;
    ui.fx_used = 1;                                          /* (FX loslassen nach dem Splash: keine Seite) */
}

void ui_frame(void)
{
    uint32_t now = plat_ms();
    static uint32_t last_steps, last_fx, last_part;
    if (ui.splash) {
        splash_input();
        now = plat_ms();
        if (!ui.splash_fade_t && now - ui.splash_t0 >= SPLASH_MS) { ui.splash_fade_t = now; ui.splash_fade_len = 900u; }
        if (ui.splash_fade_t && now - ui.splash_fade_t >= ui.splash_fade_len) {
            ui.splash = 0;
            logo_seed = 0xFFFFFFFFu;                         /* (das Logo gehört wieder dem Song) */
            lcd_fill(0, 0, 240, 240, C_BLACK);
            ui.view = V_SONG; ui.redraw = 1; ui.touch_t = now;
            if (ui.splash_play) { ui.splash_play = 0; if (!en_st.playing) { en_play(1); ui_say("PLAYING", ""); } }
        } else if (now - ui.last_draw >= 40u) { ui.last_draw = now; splash_draw(); }
        lights();
        return;
    }
    input();
    now = plat_ms();                                         /* (nach der Eingabe: touch_t darf nicht in der Zukunft liegen) */
    if (ann_on()) ann_tick(now);
    en_cpu((int)plat_cpu_pct());
    /* Kopfhörer: der Lautsprecher-Modus */
    {
        int hp = plat_headphones();
        if (hp != ui.hp) { ui.hp = hp; en_out(hp); }
    }
    /* die Reise wünscht einen neuen Stil */
    {   /* die Reise hat die Tonart gewechselt (der Stil bleibt) */
        static int last_off;
        if (en_st.key_off != last_off) { last_off = en_st.key_off; if (en_st.playing && ui.view != V_PIC) ui_say("NEW KEY", NOTE_NAME[ui_root()]); ui.redraw = 1; }
    }
    /* Rechenlast (für die Messung am Gerät: Setup) */
    {
        uint32_t c = plat_cpu_pct();
        if (c > ui.cpu_peak) ui.cpu_peak = c;
        if ((int32_t)(now - ui.cpu_t) >= 500) {
            ui.cpu_t = now; ui.cpu_now = c;
            if (ui.view == V_SETUP || ui.view == V_SETUP2) ui.redraw = 1;
        }
    }
    /* der vorgemerkte Wechsel: nach 1,5 s Ruhe scharf, nach dem Wechsel die Werte übernehmen */
    if (pend_any() && !ui.pend_armed && (int32_t)(now - ui.pend_t) >= 1500) pend_arm();
    if (ui.pend_armed) {
        if (!ui.sw_total && en_st.sw_left) ui.sw_total = en_st.sw_left;
        ui.redraw = 1;
    }
    if (en_st.sw_count != ui.sw_seen) {
        ui.sw_seen = en_st.sw_count;
        if (!ui.pend_armed) { ui.pend_style = ui.arm_style; ui.pend_prog = ui.arm_prog; ui.pend_new = 0; }   /* (abgebrochen, als die Engine schon wechselte: gilt) */
        pend_done();
    }
    song_watch();
    if (pend_any() && ui.view == V_PIC) view_set(ui.last_main);
    /* nach Sleep: Bild schwarz, Lichter aus, bis jemand etwas berührt (und wieder, wenn der Mood-Screen käme) */
    if (en_st.asleep && !ui.slept) { ui.slept = 1; ui.dark = 1; view_set(V_PIC); lcd_fill(0, 0, 240, 240, C_BLACK); }
    if (!en_st.asleep) { ui.slept = 0; ui.dark = 0; }
    /* der Akku ist fast leer: alle 5 Minuten ein Hinweis (nicht am USB) */
    if (now - ui.batt_t >= 2000u) {
        ui.batt_t = now;
        ui.batt_low = plat_battery() == 0 ? ui.batt_low + 1 : 0;
        if (ui.batt_low % 150 == 5) { if (ui.view == V_PIC) ui.batt_low--; else ui_say("BATTERY", "LOW"); }   /* (im Mood-Screen: warten, bis jemand hinsieht) */
    }
    /* der Mood-Screen kommt nach einer Weile ohne Berührung (nicht in der Anleitung, nicht bei einer Wahl) */
    if (proj.pic_after && ui.view != V_PIC && ui.view != V_GUIDE && !pend_any()) {
        static const uint32_t AFTER[5] = {0, 10000u, 30000u, 60000u, 180000u};
        if ((int32_t)(now - ui.touch_t) > (int32_t)AFTER[proj.pic_after % 5]) { view_set(V_PIC); if (ui.slept) { ui.dark = 1; lcd_fill(0, 0, 240, 240, C_BLACK); } }
    }
    if (ui.msg_until && en_st.stopping && ui.msg[0][0] == 'E' && ui.msg[0][1] == 'N' && ui.msg[0][2] == 'D' && !ui.msg[0][3] && now + 200u >= ui.msg_until)
        ui.msg_until = now + 200u;                           /* "END AT BAR END" bleibt bis zur Eins (bis 20.12.: 1,5 s) */
    if (ui.msg_until && now >= ui.msg_until) { ui.msg_until = 0; ui.redraw = 1; }
    if (en_st.stopping) ui.redraw = 1;
    if (en_st.steps != last_steps || en_st.fx_on != last_fx || en_st.part_i != last_part) {
        last_steps = en_st.steps; last_fx = en_st.fx_on; last_part = en_st.part_i;
        if (ui.view == V_SONG || ui.view == V_DRUM || ui.view == V_DRUM2 || ui.view == V_FX || ui.view == V_PLAY || ui.view == V_GTR || ui.view == V_GTR2 || ui.view == V_TONE || ui.view == V_MIX || ui.view == V_MIX2 || ui.view == V_VOX)
            ui.redraw = 1;
    }
    if (ui.view == V_PIC) {
        if (!ui.dark && now - ui.last_draw >= 50u) { ui.last_draw = now; pic_draw(); }
    } else if (ui.redraw && now - ui.last_draw >= 30u) {
        ui.redraw = 0;
        ui.last_draw = now;
        draw();
    }
    lights();
}
