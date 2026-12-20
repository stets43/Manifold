/* SPDX-License-Identifier: MPL-2.0 */
/* (1.3.0) GLO's screens: the Song and Join tabs (the play order, the countdown, the anchored key and tempo), the
 * Infinite tab (the five maps, each point with its trail) and the Harmonograph (the walk drawn full screen as a
 * harmonograph, the Orbit motion's family). Part of app.c, with glo.h. Drawn in the middle's two bands like every
 * page (cv_oy: each band's rows alone); everything at the page's own coordinates (0 .. 173). */

static int32_t glo_top;                  /* the band being drawn (0: the top 87 rows, 87: the rest): the GLO screens put
                                            their status and maps in the first, their knobs in the second, and draw only
                                            what is in the band (the text once, not twice) */
static void glo_knobs(int32_t y0)        /* the tab's four settings, two by two, each on its knob */
{
    if (glo_top == 0)                    /* (rows 88 and down: the second band's) */
        return;
    {
    const sub_t *sb = &SUB_GLO[ui.sub[PG_GLO]];
    uint32_t now = plat_ms();
    int k;
    for (k = 0; k < 4; k++) {
        char n[24], v[28];
        int32_t x = 4 + (k & 1) * 118, y = y0 + (k >> 1) * 40;
        char tag[3] = {'K', (char)('1' + k), 0};
        if (sb->it[k] < 0)
            continue;
        glo_item_name(sb->it[k], n, sizeof n);
        glo_item_value(sb->it[k], v, sizeof v);
        cv_text(x, y + 2, &FONT_T, tag, C_DIM);
        clip_text(x + 20, y - 2, 94, &FONT_XS, n, C_GRAY);
        clip_text(x + 20, y + 12, 94, &FONT_S, v, ui.edit_t[k] && now - ui.edit_t[k] < 600u ? C_WHITE : C_HI);
    }
    }
}

static void glo_song_status(char *t, int max)
{
    char u[8];
    if (glo_mode == GM_SONG && glo_paused)
        text_cpy(t, "Paused: PLAY resumes", max);
    else if (glo_mode == GM_SONG && song.cur >= 0) {
        text_cpy(t, "Playing ", max);
        slot_name(sg_bank() * 16 + song.cur, u);
        text_cat(t, u);
        if (song.info_ok && song.info[song.cur].ok) {
            text_cat(t, ", ");
            text_cat(t, STYLE_N[song.info[song.cur].style % NUM_STYLES]);
        }
    } else if (glo_mode == GM_SONG)
        text_cpy(t, "Starting at the bar", max);
    else {
        text_cpy(t, BANK_N[sg_bank()], max);
        text_cat(t, song.n ? ": PLAY plays it" : ": no patches");
    }
}

static void glo_song_band(void)          /* the Song tab: the order, the patch playing, the countdown, the settings */
{
    char t[48];
    int i, nx = sg_next_slot();
    int32_t x0, w = 14;
    if (glo_top) {                       /* (the second band: the knobs alone) */
        glo_knobs(88);
        return;
    }
    glo_song_status(t, sizeof t);
    clip_text(6, 2, 228, &FONT_S, t, C_WHITE);
    if (glo_mode == GM_SONG && song.pass) {
        char u[12] = "pass ";
        int_text((int32_t)song.pass + 1, u + 5);
        rtext(234, 6, &FONT_XS, u, C_DIM);
    }
    if (!song.n) {
        cv_text(6, 30, &FONT_XS, "Save patches in this bank: they are the song", C_DIM);
    } else {
        x0 = (240 - song.n * w) / 2;
        for (i = 0; i < song.n; i++) {
            int s = song.order[i], cur = glo_mode == GM_SONG && s == song.cur, nxt = glo_mode == GM_SONG && s == nx;
            int32_t x = x0 + i * w;
            char u[4];
            int_text(s + 1, u);
            if (cur)
                cv_rect(x, 26, w - 2, 18, C_HI);
            else {
                uint16_t c = nxt ? C_HI : C_LINE;
                cv_rect(x, 26, w - 2, 1, c);
                cv_rect(x, 43, w - 2, 1, c);
                cv_rect(x, 26, 1, 18, c);
                cv_rect(x + w - 3, 26, 1, 18, c);
            }
            cv_text(x + (w - 2 - text_w(&FONT_XS, u)) / 2, 29, &FONT_XS, u, cur ? C_BLACK : nxt ? C_HI : C_GRAY);
        }
    }
    cv_rect(6, 52, 228, 3, C_LINE);      /* the countdown: this patch's bars gone */
    if (glo_mode == GM_SONG && song.total) {
        int32_t f = (int32_t)(228 * (song.total - song.left) / song.total);
        cv_rect(6, 52, f, 3, C_HI);
    }
    glo_next_text(t, sizeof t, 1);
    if (t[0])
        clip_text(6, 60, 228, &FONT_XS, t, C_GRAY);
    glo_knobs(88);
}

static void glo_join_band(void)          /* the Join tab: the key and the tempo the song holds to */
{
    char t[48], u[24];
    int b = sg_bank(), k = set.sg[b].key;
    const float *key = glo_mode == GM_SONG ? song.anchor : 0;
    float kv[KEY_LOCK_N];
    int i;
    if (glo_top) {
        glo_knobs(88);
        return;
    }
    for (i = 0; i < KEY_LOCK_N; i++)
        kv[i] = key ? key[i] : S.target[KEY_LOCK_P[i]];
    if (k == 0)
        text_cpy(t, "Key: each patch its own", sizeof t);
    else {
        text_cpy(t, "Key: ", sizeof t);
        if (k != 2) {                    /* (Same mode alone keeps each root) */
            value_text(P_ROOT, kv[2], u, sizeof u);
            text_cat(t, u);
            text_cat(t, " ");
        }
        if (k >= 2 && k != 4) {
            value_text(P_SCALE, kv[0], u, sizeof u);
            text_cat(t, u);
        } else if (k == 4)
            text_cat(t, "and near it");
        else
            text_cat(t, "root");
    }
    clip_text(6, 2, 228, &FONT_S, t, C_WHITE);
    cv_text(6, 22, &FONT_XS, k ? "from SEL when PLAY starts (SEL moves it)" : "Key lock is outside song mode", C_DIM);
    if (S.clk.bpm > 0.0f)
        text_cpy(t, "Tempo: from MIDI clock", sizeof t);
    else {
        int_text((int32_t)(glo_tempo_bpm(set.sg[b].tempo == 2 && glo_mode == GM_SONG ? song.a_tempo : S.target[P_TEMPO]) + 0.5f), u);
        text_cpy(t, "Tempo: ", sizeof t);
        text_cat(t, set.sg[b].tempo == 0 ? "each patch its own" : u);
        if (set.sg[b].tempo)
            text_cat(t, set.sg[b].tempo == 1 ? " BPM, easing to each" : " BPM throughout");
    }
    clip_text(6, 38, 228, &FONT_XS, t, C_GRAY);
    text_cpy(t, set.sg[b].change ? "Changes on the bar line, gliding" : "Changes on the downbeat, cut", sizeof t);
    clip_text(6, 54, 228, &FONT_XS, t, C_GRAY);
    glo_knobs(88);
}

static uint32_t glo_seed_shown;          /* (the walk's maps drawn when it does not run: the seed's start) */
static void glo_preview(void)
{
    if (glo_mode != GM_WALK && glo_seed_shown != set.in_seed) {
        glo_seed_shown = set.in_seed;
        w_init(set.in_seed);
    }
}

static void glo_map_box(int m, int32_t x, int32_t y, int32_t sz)   /* map m: its square, its trail, its point */
{
    int i;
    uint16_t edge = C_LINE;
    cv_rect(x, y, sz, 1, edge);
    cv_rect(x, y + sz - 1, sz, 1, edge);
    cv_rect(x, y, 1, sz, edge);
    cv_rect(x + sz - 1, y, 1, sz, edge);
    for (i = 1; i < WTR; i++) {          /* the trail: oldest dimmest */
        int j = (walk.tr_i + i + 1) % WTR;
        uint16_t c = glo_mix(C_LINE, C_AMB, (float)i / (float)WTR);
        cv_pset(x + 1 + walk.tr_x[m][j] * (sz - 3) / 255, y + 1 + walk.tr_y[m][j] * (sz - 3) / 255, c);
    }
    {
        int32_t px = x + 1 + (int32_t)(walk.m[m].x * (float)(sz - 3)), py = y + 1 + (int32_t)(walk.m[m].y * (float)(sz - 3));
        cv_rect(px - 1, py - 1, 3, 3, C_HI);
    }
}

static void glo_inf_band(void)           /* the Infinite tab: the seed, the five maps, the settings */
{
    char t[40];
    int m;
    glo_preview();
    if (glo_top) {
        glo_knobs(92);
        return;
    }
    if (glo_mode == GM_WALK && glo_paused)
        text_cpy(t, "Paused: PLAY resumes", sizeof t);
    else {
        char u[8];
        text_cpy(t, glo_mode == GM_WALK ? "Walking seed #" : "Seed #", sizeof t);
        int_text((int32_t)set.in_seed, u);
        text_cat(t, u);
        if (glo_mode != GM_WALK)
            text_cat(t, ": PLAY walks it");
    }
    clip_text(6, 2, 228, &FONT_S, t, C_WHITE);
    for (m = 0; m < WM_N; m++) {         /* the three maps, a pace each */
        int32_t x = 25 + m * 70;
        glo_map_box(m, x, 22, 50);
        cv_text(x + (50 - text_w(&FONT_XS, W_NAME[m])) / 2, 73, &FONT_XS, W_NAME[m], C_DIM);
    }
    glo_knobs(92);
}

static void glo_hg_band(void)            /* the Harmonograph: the maps' positions set a two-pendulum figure's ratios,
                                            phases, decay and spread; a Key cell change switches its ratio, the keys
                                            make it flare. The theme's colours: the accent, toward white as it flares,
                                            toward the dim shade as it decays */
{
    static const float RAT[5] = {4.0f / 3.0f, 3.0f / 2.0f, 2.0f, 5.0f / 4.0f, 5.0f / 3.0f};
    const wmap_t *M = walk.m;
    float fl = fm_clampf(walk.kick * 1.6f + (walk.lp - 0.3f) * 0.6f, 0.0f, 1.0f);
    float ratio = RAT[clamp(walk.key_o + 2, 0, 4)];
    float f1 = 2.0f + 0.06f * fsin(M[WM_FAST].x), dt = 0.004f + 0.012f * M[WM_MED].y;
    float fx1 = f1, fx2 = f1 * ratio, fy1 = f1 * (1.0f + dt), fy2 = f1 * ratio * (1.0f - dt);
    float drift = (float)walk.steps * 0.0006f;
    float p1 = M[WM_MED].x + drift, p2 = M[WM_FAST].y + M[WM_MED].y, p3 = M[WM_SLOW].x + 0.25f, p4 = M[WM_MED].x - drift * 0.7f;
    float sp = 0.35f + 0.45f * M[WM_SLOW].y, dec = 0.25f + 0.55f * M[WM_FAST].y, r = 64.0f * (0.86f + 0.14f * fl);
    float a = 1.0f, k = fexp2(-dec * (6.0f / 400.0f) * 1.4427f), T = 6.0f / 400.0f;
    int32_t px = 0, py = 0;
    int i, m;
    char t[16];
    glo_preview();
    for (i = 0; i <= 400; i++) {
        float tt = (float)i * T;
        float x = (fsin(fx1 * tt + p1) + sp * fsin(fx2 * tt + p2)) / (1.0f + sp);
        float y = (fsin(fy1 * tt + p3) + sp * fsin(fy2 * tt + p4)) / (1.0f + sp);
        int32_t nx = 120 + (int32_t)(x * a * r), ny = 70 + (int32_t)(y * a * r);
        if (i) {
            float u = (float)i / 400.0f;
            uint16_t c = glo_mix(glo_mix(C_AMB, C_WHITE, fl * (1.0f - u)), C_DIM, u * u);
            cv_line(px, py, nx, ny, c);
        }
        px = nx;
        py = ny;
        a *= k;
    }
    for (m = 0; m < WM_N; m++)           /* the three maps under it, for following */
        glo_map_box(m, 63 + m * 40, 146, 26);
    text_cpy(t, "Travel ", sizeof t);
    if (set.in_travel)
        int_text(set.in_travel, t + 7);
    else
        text_cat(t, "still");
    cv_text(4, 2, &FONT_XS, t, ui.edit_t[0] && plat_ms() - ui.edit_t[0] < 600u ? C_WHITE : C_DIM);
    if (glo_mode != GM_WALK)
        rtext(236, 2, &FONT_XS, "PLAY walks", C_DIM);
}

static void glo_tg_band(int32_t top)     /* the Targets list: six rows, the one K2..K4 edit marked; K1 moves through */
{
    uint32_t now = plat_ms();
    int i, first = (int)tg_sel - 2;
    if (first > T_N - 6) first = T_N - 6;
    if (first < 0) first = 0;
    for (i = first; i < T_N && i < first + 6; i++) {
        int tg = TG_ORDER[i], sel = i == (int)tg_sel, on = tg_on(tg);
        int hot = sel && (now - ui.edit_t[1] < 600u || now - ui.edit_t[2] < 600u || now - ui.edit_t[3] < 600u);
        int32_t y = 2 + (i - first) * 24;
        char v[24], u[8];
        if (y + 22 <= top || y >= top + BIG_BAND)
            continue;
        if (sel)
            cv_rect(2, y, 236, 22, C_LINE);
        clip_text(8, y + 5, 52, &FONT_XS, tg_group(tg), sel ? C_HI : C_DIM);
        clip_text(62, y + 3, 100, &FONT_S, TG_NAME[tg], on ? (sel ? C_WHITE : C_GRAY) : C_DIM);
        if (on) {
            text_cpy(v, TG_PACE_N[tg_pace(tg) % WM_N], sizeof v);
            text_cat(v, " ");
            int_text((int32_t)(set.in_tg[tg] & 15u) * 10, u);
            text_cat(v, u);
            text_cat(v, "%");
        } else
            text_cpy(v, "Off", sizeof v);
        rtext(234, y + 5, &FONT_XS, v, hot ? C_WHITE : on ? (sel ? C_HI : C_AMB) : C_DIM);
    }
    if (154 + 16 > top && 154 < top + BIG_BAND) {
        cv_rect(0, 150, 240, 1, C_LINE);
        cv_text(8, 156, &FONT_XS, "K1 target   K2 on   K3 amount   K4 pace", C_DIM);
    }
}

static void draw_glo(void)
{
    int b;
    if (ui.sub[PG_GLO] >= GLO_TAB_SONG && glo_mode != GM_SONG && sg_read_info())
        sg_make_order();                 /* (the order the settings give, shown before PLAY) */
    int nb = ui_part && ui.sub[PG_GLO] != GLO_TAB_HG && ui.sub[PG_GLO] != GLO_TAB_TG ? 1 : 2;   /* (1.4.0: a part frame,
                                            the moving band alone: the knobs' band stays) */
    for (b = 0; b < nb; b++) {
        int32_t top = b * BIG_BAND;
        cv_begin(240, BIG_BAND, C_BLACK);
        cv_oy = -top;
        glo_top = top;
        switch (ui.sub[PG_GLO]) {
        case GLO_TAB_HG: glo_hg_band(); break;
        case GLO_TAB_TG: glo_tg_band(top); break;
        case GLO_TAB_SONG: glo_song_band(); break;
        case GLO_TAB_SONG + 1: glo_join_band(); break;
        default: glo_inf_band(); break;  /* (Infinite, Maps, Hold) */
        }
        cv_oy = 0;
        cv_blit(0, (uint32_t)(BIG_Y + top));
    }
}
