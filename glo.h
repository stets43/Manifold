/* SPDX-License-Identifier: MPL-2.0 */
/* (1.3.0) GLO: the song and the walk. Part of app.c (included after the patches, the scenes and the performance keys:
 * its statics are app.c's). Everything here runs in the main loop; the engine hears only what the panel would send
 * (a patch load, a parameter, a fast edit, a mute), through the queue.
 *
 * The song: the active bank's patches played in an order, each for a while, joined on the bar line. The order and
 * the joins are the bank's settings (set.sg); nothing is stored but them. A change is a patch load the render holds
 * until the bar clock starts a new bar (C_LOAD, bit 0), with the song's key (bit 1: Key lock is outside song mode)
 * and its glide. Drift: each time round, each patch comes back mutated once more (cumulative), worked out again from
 * the saved patch at each load (pass k: k nudges, each seeded by the bank's seed, the slot and k), so no patch is
 * kept in RAM.
 *
 * The walk (infinite mode): a point on each of five maps with no edge (a torus: x and y wrap), moved every 1024
 * samples by the music's own speed (low-passed over about a bar, with a floor and a cap) along a heading of its own
 * (a seeded wander: no motion can close a loop). Where a point is sets that map's targets through smooth fields (a
 * few sines in x and y, whole-number wavevectors, seeded). Sound, Mod and Rhythm move the fast edits (EDIT's macros,
 * the walk's share added to the hand's); Key and Arrangement are cells, acted on at bar boundaries once the point is
 * well inside a new one. The seed is the piece. */

enum { GM_NONE, GM_SONG, GM_WALK };
static uint8_t sg_cancel;                /* a dropped song load not yet seen by the render: pbuf is free once it has */
static uint8_t glo_mode PLAT_POOL, glo_paused PLAT_POOL;

static uint32_t glo_hash(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

static float glo_root_midi(float n) { return 21.0f + 36.0f * n; }
static int glo_root_pc(float n) { return ((int)(glo_root_midi(n) + 0.5f)) % 12; }
static float glo_root_norm(int m) { return fm_clampf((float)(m - 21) / 36.0f, 0.0f, 1.0f); }
static int glo_fifths(int a, int b)      /* fifths from pitch class a to b, -6 .. 6 (7 x 7 = 49: 7 is its own inverse) */
{
    int k = (7 * (b - a + 12)) % 12;
    return k > 6 ? k - 12 : k;
}
static int glo_root_near(int pc, float near)   /* the root (MIDI) of pitch class pc nearest root near (normalized) */
{
    int m = (int)(glo_root_midi(near) + 0.5f), best = m, bd = 99, c;
    for (c = m - 6; c <= m + 6; c++) {
        int d = c > m ? c - m : m - c;
        if (((c % 12) + 12) % 12 == pc && d < bd && c >= 21 && c <= 57) {
            bd = d;
            best = c;
        }
    }
    if (bd == 99)                        /* (the range's edge: the octave inside it) */
        best = m - ((m % 12 - pc + 12) % 12) + (m - ((m % 12 - pc + 12) % 12) < 21 ? 12 : 0);
    return best;
}
static float glo_turns(float y, float x) /* the angle of (x, y) in turns, 0 .. 1 (to a few thousandths) */
{
    float ax = fm_fabsf(x), ay = fm_fabsf(y), a, r;
    if (ax < 1e-12f && ay < 1e-12f)
        return 0.0f;
    r = ax > ay ? ay / ax : ax / ay;     /* atan on [0, 1], in turns */
    a = r * (0.125f + 0.04345f * (1.0f - r));
    if (ay > ax) a = 0.25f - a;
    if (x < 0.0f) a = 0.5f - a;
    if (y < 0.0f) a = 1.0f - a;
    return a >= 1.0f ? 0.0f : a;
}
static float glo_tempo_bpm(float n)
{
    const ParamMeta *m = &g_param_meta[P_TEMPO];
    return m->lo + n * (m->hi - m->lo);
}
static float glo_tempo_norm(float bpm)
{
    const ParamMeta *m = &g_param_meta[P_TEMPO];
    return fm_clampf((bpm - m->lo) / (m->hi - m->lo), 0.0f, 1.0f);
}

/* ================================================================== the song === */
static const uint8_t SG_EACH[11] = {0, 4, 8, 12, 16, 24, 32, 48, 64, 96, 128};   /* Each plays: Auto, then bars */
static const uint8_t SG_PH[7] = {1, 2, 3, 4, 4, 4, 4};                  /* a phrase's bars (rhythm.c PH_LEN) */
typedef struct { uint8_t ok, style, tempo, pc, scale, phrase; } sg_info_t;
static struct {
    sg_info_t info[16];                  /* each slot's style, tempo, key and phrase (Flow, By style, the screen) */
    uint8_t info_bank, info_ok;
    uint8_t order[16], n;                /* the play order (slots 0..15), n of them */
    int8_t pos, cur;                     /* the patch playing: its place in the order, its slot (-1: none yet) */
    int8_t cue;                          /* HOME + key on the Song tabs: that slot, at the next bar */
    uint8_t queued, q_end;               /* a load waits for the bar line; it starts a pass (Drift counts it) */
    int8_t q_slot, q_pos;
    uint16_t q_total, total, left;       /* the queued one's bars; this one's, and those left (this bar included) */
    uint32_t last_bar, pass;
    float anchor[KEY_LOCK_N], keyset[KEY_LOCK_N];   /* the key: the anchor (SEL's when PLAY began), the song's last */
    float a_tempo, t_set;                /* Match's tempo, and the tempo the song set (normalized) */
    float t_from, t_to;                  /* Glide: the ramp over the new patch's first bar */
    uint8_t t_glide, scn_seg, ending;    /* ending: At the end's Stop (1) or Hold last (2), on the last patch */
    uint8_t reorder;                     /* the order to work out again (as soon as the bank can be read) */
    int8_t prev_pc;                      /* Near: the last patch's root */
} song PLAT_POOL;

static int sg_bank(void) { return bank & 3; }

static void glo_init(void)               /* power-on: no song, nothing playing or cued (the pool starts at 0: slot 1) */
{
    song.pos = song.cur = song.cue = song.prev_pc = -1;
}

/* Drift, worked out ahead: the next patch's nudges (one a pass, all of them: no limit), a few each pass of the main
   loop while the patch before it plays, on a copy of its values; the load then takes them. (A change the job did not
   see coming, a cue: worked out at once) */
#define DJ_STEP 16                       /* nudges a main-loop pass (each ~40 us on the FM-1) */
static struct {
    uint8_t valid, bank, drift;
    int8_t slot;
    uint16_t seed;
    uint32_t pass, done;
    float p[NUM_PARAMS];
    ModSlot ms[MOD_SLOTS];
    uint8_t locked[NUM_SECTIONS];
} sg_dj PLAT_POOL;

static uint32_t sg_nudge_seed(int slot, uint32_t k)
{
    return glo_hash(((uint32_t)set.sg[sg_bank()].seed << 8) ^ (uint32_t)slot * 0x9E37u ^ k * 0x85EBCA6Bu) | 1u;
}

static void sg_dj_run(uint32_t n)        /* n more nudges of the job (at most) */
{
    float amt = (float)sg_dj.drift * 0.035f;
    while (n-- && sg_dj.done < sg_dj.pass) {
        uint32_t r = sg_nudge_seed(sg_dj.slot, ++sg_dj.done);
        patch_mutate(sg_dj.p, sg_dj.locked, sg_dj.ms, amt, &r);
    }
}

static int sg_dj_is(int slot, uint32_t passes)
{
    int b = sg_bank();
    return sg_dj.valid && sg_dj.slot == slot && sg_dj.pass == passes && sg_dj.bank == b && sg_dj.drift == set.sg[b].drift &&
           sg_dj.seed == set.sg[b].seed;
}

static int sg_read_info(void)            /* each slot's style, tempo, key: read once, when the order is chosen */
{
    int k, b = sg_bank();
    if (song.info_ok && song.info_bank == b)
        return 1;
    if (pbuf_busy || sg_cancel)
        return 0;
    for (k = 0; k < 16; k++) {
        sg_info_t *f = &song.info[k];
        f->ok = 0;
        if (!(patch_here >> (b * 16 + k) & 1u) || !patch_read(b * 16 + k, &pbuf))
            continue;
        f->ok = 1;
        f->style = pbuf.style;
        f->tempo = (uint8_t)fm_clampf(glo_tempo_bpm(pbuf.p[P_TEMPO]) + 0.5f, 0.0f, 255.0f);
        f->pc = (uint8_t)glo_root_pc(pbuf.p[P_ROOT]);
        f->scale = (uint8_t)(pbuf.p[P_SCALE] * g_param_meta[P_SCALE].hi);
        f->phrase = (uint8_t)clamp((int)(pbuf.p[P_RH_PHRASE] * (float)NUM_PHRASES), 0, NUM_PHRASES - 1);
    }
    song.info_bank = (uint8_t)b;
    song.info_ok = 1;
    return 1;
}

static void sg_make_order(void)          /* the order from the bank's settings (the patches in it, the left out not) */
{
    int b = sg_bank(), k, i, j, n = 0;
    uint8_t in[16];
    for (k = 0; k < 16; k++)
        if (song.info[k].ok && !(set.sg[b].out >> k & 1u))
            in[n++] = (uint8_t)k;
    switch (set.sg[b].order) {
    case 1: {                            /* Shuffle: seeded, kept until REC + GLO */
        uint32_t r = glo_hash(set.sg[b].seed + 0x51u);
        for (i = n - 1; i > 0; i--) {
            uint8_t t;
            r = glo_hash(r);
            j = (int)(r % (uint32_t)(i + 1));
            t = in[i];
            in[i] = in[j];
            in[j] = t;
        }
        break;
    }
    case 2:                              /* By style: each style together, slowest to fastest */
        for (i = 1; i < n; i++)
            for (j = i; j > 0; j--) {
                const sg_info_t *x = &song.info[in[j - 1]], *y = &song.info[in[j]];
                uint8_t t;
                if (x->style < y->style || (x->style == y->style && x->tempo <= y->tempo))
                    break;
                t = in[j];
                in[j] = in[j - 1];
                in[j - 1] = t;
            }
        break;
    case 3:                              /* Flow: each next the nearest to the one before (tempo, key, style) */
        for (i = 1; i < n; i++) {
            const sg_info_t *a = &song.info[in[i - 1]];
            int best = i;
            float bd = 1e9f;
            for (j = i; j < n; j++) {
                const sg_info_t *c = &song.info[in[j]];
                int fd = glo_fifths(a->pc, c->pc);
                float d = fm_fabsf((float)a->tempo - (float)c->tempo) * 0.1f + (float)(fd < 0 ? -fd : fd) * 0.5f +
                          (a->style != c->style ? 1.5f : 0.0f) + (a->scale != c->scale ? 0.5f : 0.0f);
                if (d < bd) {
                    bd = d;
                    best = j;
                }
            }
            {
                uint8_t t = in[i];
                in[i] = in[best];
                in[best] = t;
            }
        }
        break;
    }
    for (i = 0; i < n; i++)
        song.order[i] = in[i];
    song.n = (uint8_t)n;
    song.pos = -1;                       /* (the patch playing: its place in the new order, if it is in it) */
    for (i = 0; i < n; i++)
        if (song.order[i] == song.cur)
            song.pos = (int8_t)i;
}

static int8_t glo_load_pend = -1;        /* a manual load asked for meanwhile: made as soon as pbuf is free */
static int glo_dropping(void) { return sg_cancel; }
static void sg_landed(void);
static void sg_unqueue(void)             /* a load waiting for the bar line: dropped (the render frees pbuf at its next
                                            block; nothing waits for it here). One the render has already made: in */
{
    if (!song.queued)
        return;
    if (!pbuf_busy) {                    /* (it went in at the bar line before this pass saw it: it plays) */
        sg_landed();
        return;
    }
    song.queued = 0;
    if (cmd(C_LDCANCEL, 0, 0, 0.0f, 0))
        sg_cancel = 1;
}

static int sg_next_pos(int *pass_up)     /* the place in the order the next patch has: -1 at the end (Stop, Hold) */
{
    int b = sg_bank(), i;
    *pass_up = 0;
    if (!song.n)
        return -1;
    if (song.cue >= 0) {                 /* (HOME + key: that one; the order goes on from it) */
        for (i = 0; i < song.n; i++)
            if (song.order[i] == song.cue)
                return i;
        return -2;                       /* (a patch left out of the song, cued by hand: played, the order stays) */
    }
    if (song.pos + 1 < song.n)
        return song.pos + 1;
    if (set.sg[b].end != 0)
        return -1;
    *pass_up = 1;                        /* Loop: from the top, one pass more */
    return 0;
}

static void sg_key_anchor(void)          /* SEL turned during the song: the anchor follows */
{
    int i, moved = 0;
    for (i = 0; i < KEY_LOCK_N; i++)
        if (fm_fabsf(S.target[KEY_LOCK_P[i]] - song.keyset[i]) > 1e-4f)
            moved = 1;
    if (moved)
        for (i = 0; i < KEY_LOCK_N; i++)
            song.anchor[i] = song.keyset[i] = S.target[KEY_LOCK_P[i]];
}

static int sg_prepare(int slot, int pass_up, float *glide)   /* the next patch, read into pbuf, joined: its bars */
{
    int b = sg_bank(), i, mode;
    uint32_t passes = song.pass + (uint32_t)pass_up;
    if (!patch_read(b * 16 + slot, &pbuf))
        return 0;
    if (set.sg[b].drift && passes) {     /* Drift: one nudge a pass, from the saved patch, the same every time */
        if (sg_dj_is(slot, passes)) {    /* (worked out ahead: what is left of it, then its values) */
            sg_dj_run(0xFFFFFFFFu);
            memcpy(pbuf.p, sg_dj.p, sizeof pbuf.p);
            memcpy(pbuf.slot, sg_dj.ms, sizeof pbuf.slot);
        } else {
            uint32_t k;
            float amt = (float)set.sg[b].drift * 0.035f;
            for (k = 1; k <= passes; k++) {
                uint32_t r = sg_nudge_seed(slot, k);
                patch_mutate(pbuf.p, pbuf.locked, pbuf.slot, amt, &r);
            }
        }
        sg_dj.valid = 0;
    }
    sg_key_anchor();
    mode = set.sg[b].key;
    if (mode == 1 || mode == 3)          /* Same root: the anchor's note, in the patch's own register */
        pbuf.p[P_ROOT] = glo_root_norm(glo_root_near(glo_root_pc(song.anchor[2]), pbuf.p[P_ROOT]));
    if (mode == 2 || mode == 3) {        /* Same mode: the anchor's scale and rotation */
        pbuf.p[P_SCALE] = song.anchor[0];
        pbuf.p[P_ROTATE] = song.anchor[1];
    }
    if (mode == 4) {                     /* Near: its own scale; its root the allowed one (at most two steps from the
                                            anchor: the fifths either way, the relatives) nearest the last patch's */
        static const int8_t OFF[7] = {0, 7, 5, 2, 10, 3, 9};
        int a = glo_root_pc(song.anchor[2]), own = glo_root_pc(pbuf.p[P_ROOT]), best = a, bd = 99, j;
        int prev = pass_up || song.prev_pc < 0 ? a : song.prev_pc;   /* (round again: home first) */
        for (j = 0; j < 7; j++) {
            int c = (a + OFF[j]) % 12, d = glo_fifths(prev, c), e = glo_fifths(own, c);
            int score = (d < 0 ? -d : d) * 4 + (e < 0 ? -e : e);
            if (score < bd) {
                bd = score;
                best = c;
            }
        }
        pbuf.p[P_ROOT] = glo_root_norm(glo_root_near(best, pbuf.p[P_ROOT]));
    }
    song.prev_pc = (int8_t)glo_root_pc(pbuf.p[P_ROOT]);
    for (i = 0; i < KEY_LOCK_N; i++)
        song.keyset[i] = pbuf.p[KEY_LOCK_P[i]];
    song.t_glide = 0;
    if (S.clk.bpm <= 0.0f) {             /* (a MIDI clock followed: its tempo wins) */
        if (fm_fabsf(S.target[P_TEMPO] - song.t_set) > 0.003f)   /* (the tempo turned by hand: Match takes it) */
            song.a_tempo = S.target[P_TEMPO];
        if (set.sg[b].tempo == 1) {      /* Glide: the patch loads at the tempo playing, then eases over its first bar */
            song.t_from = S.target[P_TEMPO];
            song.t_to = pbuf.p[P_TEMPO];
            pbuf.p[P_TEMPO] = song.t_from;
            song.t_glide = fm_fabsf(song.t_to - song.t_from) > 1e-4f;
            song.t_set = song.t_to;
        } else if (set.sg[b].tempo == 2) {
            pbuf.p[P_TEMPO] = song.a_tempo;
            song.t_set = song.a_tempo;
        } else
            song.t_set = pbuf.p[P_TEMPO];
    }
    *glide = set.sg[b].change ? 0.6f : 0.03f;
    i = set.sg[b].each;
    if (i)
        return SG_EACH[i];
    return 4 * SG_PH[clamp((int)(pbuf.p[P_RH_PHRASE] * (float)NUM_PHRASES), 0, NUM_PHRASES - 1)];   /* Auto */
}

static int sg_queue(int pos, int slot, int pass_up, int at_bar)   /* the next patch: at the next bar line, or at once */
{
    float glide;
    int bars;
    if (pbuf_busy || sg_cancel)
        return 0;
    bars = sg_prepare(slot, pass_up, &glide);
    if (!bars)
        return 0;
    fe_reset();                          /* (the fast edits: from the patch the song loads) */
    pbuf_busy = 1;
    BARRIER();
    if (!cmd(C_LOAD, 1, (at_bar ? 1u : 0u) | 2u, glide, 0)) {
        pbuf_busy = 0;
        return 0;
    }
    song.queued = 1;
    song.q_slot = (int8_t)slot;
    song.q_pos = (int8_t)pos;
    song.q_end = (uint8_t)pass_up;
    song.q_total = (uint16_t)bars;
    return 1;
}

static void sg_scene(int k)              /* a stored scene of the patch playing (Scenes: Walk, Random) */
{
    if (scene_set >> k & 1u)
        scene_recall(k);
}

static int sg_nscenes(void)
{
    int k, n = 0;
    for (k = 0; k < NSCENE; k++)
        n += scene_set >> k & 1u;
    return n;
}

static void sg_landed(void)              /* the queued patch is in: it plays from here, its bars counted */
{
    int b = sg_bank();
    song.queued = 0;
    song.cur = song.q_slot;
    if (song.q_pos >= 0)
        song.pos = song.q_pos;
    if (song.q_end)
        song.pass++;
    song.total = song.left = song.q_total;
    song.last_bar = S.meter.bar;
    song.scn_seg = 0;
    scenes_from(&pbuf);                  /* (its scenes, for the hand's PLAY + key and the song's own) */
    scene_cur = 0xFF;
    set.last_patch = (int8_t)(b * 16 + song.cur);   /* (the patch playing: SAVE puts it back there; not a setting change) */
    if (set.sg[b].scenes == 2 && sg_nscenes()) {   /* Random: a stored scene at random, each time */
        int k, i = (int)(rnd() % (uint32_t)sg_nscenes());
        for (k = 0; k < NSCENE; k++)
            if ((scene_set >> k & 1u) && i-- == 0) {
                sg_scene(k);
                break;
            }
    }
    ui.redraw = 1;
}

static void glo_walk_stop(int say);
static void sg_stop(int say)
{
    sg_unqueue();
    if (glo_mode == GM_SONG)
        glo_mode = GM_NONE;
    glo_paused = 0;
    if (say)
        app_say("Song", "stopped");
    ui.redraw = 1;
}

static void sg_start(void)               /* PLAY on a Song tab: the bank as a song (from a patch playing, at the next bar) */
{
    int i, pu, p;
    if (glo_mode == GM_SONG && glo_paused) {   /* resumed: the next patch at the next bar */
        glo_paused = 0;
        song.ending = 0;
        song.left = 1;                   /* (if the load cannot go in yet, the tick queues it: never the old count) */
        song.last_bar = S.meter.bar;
        p = sg_next_pos(&pu);
        if (p >= 0)
            sg_queue(p, song.order[p], pu, 1);
        if (!S.transport)
            cmd(C_TRANSPORT, 1, 0, 0.0f, 0);
        app_say("Song", "resumed");
        ui.redraw = 1;
        return;
    }
    if (glo_mode == GM_WALK)
        glo_walk_stop(0);
    song.info_ok = 0;
    if (!sg_read_info()) {
        app_say("Busy", "try again");
        return;
    }
    song.cur = -1;
    sg_make_order();
    if (!song.n) {
        char t[24] = "No patches in ";
        text_cat(t, BANK_N[sg_bank()]);
        app_say("Song", t);
        return;
    }
    undo_snapshot();                     /* (PLAY + key 13 steps back to before the song) */
    for (i = 0; i < KEY_LOCK_N; i++)
        song.anchor[i] = song.keyset[i] = S.target[KEY_LOCK_P[i]];
    song.a_tempo = song.t_set = S.target[P_TEMPO];
    song.pass = 0;
    song.pos = -1;
    song.cue = -1;
    song.prev_pc = -1;
    song.ending = 0;
    song.reorder = 0;
    glo_mode = GM_SONG;
    glo_paused = 0;
    if (S.transport)                     /* seamless: the patch playing finishes its bar */
        sg_queue(0, song.order[0], 0, 1);
    else {
        sg_queue(0, song.order[0], 0, 0);
        cmd(C_TRANSPORT, 1, 0, 0.0f, 0);
    }
    {
        char t[24], u[6];
        text_cpy(t, BANK_N[sg_bank()], sizeof t);
        text_cat(t, ", ");
        int_text(song.n, u);
        text_cat(t, u);
        text_cat(t, song.n == 1 ? " patch" : " patches");
        app_say("Song", t);
    }
    ui.redraw = 1;
}

static void sg_dj_keep(void)             /* the job for the patch coming next: started, and moved on a little */
{
    int b = sg_bank(), pu, p, s;
    uint32_t passes;
    if (!set.sg[b].drift || song.queued || song.cue >= 0 || song.ending)
        return;
    p = sg_next_pos(&pu);
    if (p < 0)
        return;
    s = song.order[p];
    passes = song.pass + (uint32_t)pu;
    if (!passes)
        return;
    if (!sg_dj_is(s, passes)) {
        if (pbuf_busy || sg_cancel || !patch_read(b * 16 + s, &pbuf))
            return;
        memcpy(sg_dj.p, pbuf.p, sizeof sg_dj.p);
        memcpy(sg_dj.ms, pbuf.slot, sizeof sg_dj.ms);
        memcpy(sg_dj.locked, pbuf.locked, sizeof sg_dj.locked);
        sg_dj.slot = (int8_t)s;
        sg_dj.pass = passes;
        sg_dj.bank = (uint8_t)b;
        sg_dj.drift = set.sg[b].drift;
        sg_dj.seed = set.sg[b].seed;
        sg_dj.done = 0;
        sg_dj.valid = 1;
    }
    sg_dj_run(DJ_STEP);
}

static void sg_tick(void)
{
    int b = sg_bank(), pu, p;
    if (song.queued) {
        if (pbuf_busy)
            return;
        sg_landed();
    }
    if (song.reorder) {                  /* (the new order before anything is queued from it) */
        if (!sg_read_info())
            return;
        sg_make_order();
        song.reorder = 0;
        song.ending = 0;
        if (!song.n) {                   /* (every patch left out: the one playing plays on, the song waits) */
            song.left = 1;
            return;
        }
    }
    sg_dj_keep();
    if (song.t_glide) {                  /* Glide: the new patch's first bar eases the tempo */
        float v = song.t_from + (song.t_to - song.t_from) * fm_clampf(S.meter.tau, 0.0f, 1.0f);
        if (S.meter.bar != song.last_bar)
            v = song.t_to;
        if (fm_fabsf(v - S.target[P_TEMPO]) > 0.0015f || v == song.t_to) {
            cmd(C_PARAM, 0, P_TEMPO, v, 0);
            S.target[P_TEMPO] = v;
        }
        if (v == song.t_to)
            song.t_glide = 0;
    }
    if (S.meter.bar != song.last_bar) {  /* a new bar */
        song.last_bar = S.meter.bar;
        if (song.left)
            song.left--;
        if (song.ending && !song.left) { /* At the end: the last patch has played */
            if (song.ending == 1)
                cmd(C_TRANSPORT, 0, 0, 0.0f, 0);
            glo_mode = GM_NONE;
            app_say("Song", song.ending == 1 ? "the end" : "the end: the last patch holds");
            ui.redraw = 1;
            return;
        }
        if (set.sg[b].scenes == 1 && sg_nscenes() && song.total) {   /* Walk: the patch, then each scene in turn */
            int segs = sg_nscenes() + 1, el = song.total - song.left, seg = el * segs / song.total;
            if (seg != song.scn_seg && seg > 0) {
                int k, i = seg - 1;
                song.scn_seg = (uint8_t)seg;
                for (k = 0; k < NSCENE; k++)
                    if ((scene_set >> k & 1u) && i-- == 0) {
                        sg_scene(k);
                        break;
                    }
            }
        }
        ui.redraw = 1;
    }
    if (song.cue >= 0) {                 /* HOME + key: that patch at the next bar (a load already waiting is dropped
                                            first; the cue stays until its own is in) */
        int c = song.cue;
        sg_unqueue();
        p = sg_next_pos(&pu);
        if (sg_queue(p, c, 0, 1)) {
            song.cue = -1;
            song.ending = 0;
        }
        return;
    }
    if (song.left <= 1 && !song.queued && !song.ending) {   /* the last bar: the next patch waits for its line */
        p = sg_next_pos(&pu);
        if (p < 0)
            song.ending = (uint8_t)set.sg[b].end;   /* (1 Stop, 2 Hold last) */
        else
            sg_queue(p, song.order[p], pu, 1);
    }
}

static int sg_next_slot(void)            /* the patch coming next (the screen), -1 none */
{
    int pu, p;
    if (song.queued)
        return song.q_slot;
    if (song.cue >= 0)
        return song.cue;
    if (song.ending)
        return -1;
    p = sg_next_pos(&pu);
    return p >= 0 ? song.order[p] : -1;
}

static void sg_order_changed(void)       /* a setting that changes the order, or a key left out: worked out again (by
                                            the tick, once the bank can be read: a dropped load may still hold pbuf) */
{
    if (glo_mode != GM_SONG)
        return;
    sg_unqueue();                        /* (the patch waiting is the old order's: the new one's next instead) */
    song.reorder = 1;
}

/* ================================================================== the walk === */
enum { WM_FAST, WM_MED, WM_SLOW, WM_N };   /* the three maps: the paces a target may walk at */
/* the targets (the Targets list): EDIT's 36 macros, then the key, the parts, the motions, the pulses, the tempo */
#define T_KEY FE_N
#define T_PARTS (FE_N + 1)
#define T_MOT (FE_N + 2)
#define T_PUL (FE_N + 3)
#define T_TEMPO (FE_N + 4)
#define T_RECALL (FE_N + 5)              /* (1.4.0) Recall: the walk brings the player's playing in and out */
#define T_N (FE_N + 6)
_Static_assert(T_N <= (int)sizeof set.in_tg, "the Targets list: room for all");
#define FE_POINTS 23                     /* (Points: the one target that adds audio work: guarded) */
#define FE_LAYERS 14                     /* (Layers: the two layers' levels against each other: guarded) */
#define WF_KEY FE_N                      /* the fields past the macros': the key, the arrangement's two, the motions' two, */
#define WF_ARA (FE_N + 1)                /* the tempo */
#define WF_ARB (FE_N + 2)
#define WF_MO1 (FE_N + 3)
#define WF_MO2 (FE_N + 4)
#define WF_TMP (FE_N + 5)
#define WF_PD (FE_N + 6)                 /* the pulses: their density, and where an odd one may come in */
#define WF_PO (FE_N + 7)
#define WF_RC (FE_N + 8)                 /* (1.4.0) Recall's (drawn last: a seed's other fields as before) */
#define WF_N (FE_N + 9)
#define WT 3                             /* a field's terms */
#define WTR 24                           /* a trail's points (the screen) */
#define WSTEP 1024u                      /* samples a step (~43 a second) */
static const float W_GEAR[WM_N] = {0.05f, 0.015f, 0.004f};   /* map widths a second, at full speed: Fast every few bars,
                                                     Medium every few phrases, Slow every few minutes */
static const char *const W_NAME[WM_N] = {"Fast", "Medium", "Slow"};
typedef struct { float x, y, phi, dphi; uint32_t rng; } wmap_t;
typedef struct { int8_t kx[WT], ky[WT]; float ph[WT]; } wfield_t;
static struct {
    wmap_t m[WM_N];
    wfield_t f[WF_N];
    int8_t w[FE_N];                      /* the walk's share of each macro now (the rest of its position is the hand's) */
    uint8_t fe_gen;
    uint8_t mot_static[2];               /* a layer that began on Percussion: its motion stays */
    uint8_t pts0[2];                     /* (the tests') each layer's point count as the walk found it */
    uint32_t ns, steps, nev, bar;
    float lp, kick, kphi, lang;          /* the source's speed (low-passed); the keys' push and heading; its last turn */
    float a_root, t0;                    /* the key's anchor (root); the tempo at the start (both normalized) */
    float root_set, t_set;               /* the root and the tempo the walk set last (a turn by hand: the new anchor) */
    int8_t key_o, mot[2];                /* the key cell (fifths from the anchor); the motion cells (-1, 0, 1) */
    uint8_t mot_g[2][3];                 /* each layer's three motions (its own in the middle) */
    uint8_t arr;                         /* Drums in/out: 1 the drums play */
    uint8_t took;                        /* 1: the walk took them out (they come back when it stops) */
    uint8_t mine;                        /* 1: the player had them out (the walk never brings them in) */
    uint8_t fill_on;
    uint8_t tr_x[WM_N][WTR], tr_y[WM_N][WTR], tr_i;
    /* the pulses (the sixth map, slow): each one's rate as the patch has it, what the walk has set, the ones set by
       hand (left alone), how many fast ones are out, the one an odd pulse may take and whether it has */
    uint8_t pk[RH_NH], pset[RH_NH];
    uint16_t phand, pwk;                 /* pwk: the ones the walk set (a later walk may move them again) */
    int8_t pdrop, podd_slot;
    uint8_t podd, pchanges;
} walk PLAT_POOL;

static float w_rand(uint32_t *r) { *r = glo_hash(*r + 0x9E3779B9u); return (float)(*r >> 8) * (1.0f / 16777216.0f); }

/* the Targets list's settings (set.in_tg): on, pace, amount */
static int tg_on(int t) { return set.in_tg[t] >> 7 & 1u; }
static int tg_pace(int t) { return set.in_tg[t] >> 5 & 3u; }
static float tg_amt(int t) { return (float)(set.in_tg[t] & 15u) * 0.1f; }
static const wmap_t *tg_map(int t) { return &walk.m[tg_pace(t) % WM_N]; }

static int glo_tg_valid(void)
{
    int i;
    for (i = 0; i < T_N; i++)
        if ((set.in_tg[i] & 15u) > 10u || (set.in_tg[i] >> 5 & 3u) > 2u || (set.in_tg[i] & 0x10u))
            return 0;
    return 1;
}

static void glo_tg_defaults(void)        /* what the walk moves, out of the box: the sound, the envelopes, the motion, the
                                            rhythm and the parts; not the effects (the player's), the octave, the key
                                            (a rebuild a change) or the tempo */
{
    int i;
    for (i = 0; i < T_N; i++) {
        int on = 1, pace = WM_FAST;
        if (i < 8 || (i >= 24 && i < 28) || i == T_MOT || i == T_TEMPO)
            pace = WM_MED;               /* (the drums and the motion: every few phrases) */
        if (i == T_KEY || i == T_PARTS || i == T_PUL)
            pace = WM_SLOW;              /* (the key, the parts, the pulses: every few minutes) */
        if (i == T_RECALL)
            pace = WM_MED;               /* (1.4.0: Recall, every few phrases) */
        if ((i >= 28 && i <= 33) || i == 20 || i == T_KEY || i == T_TEMPO || i == T_RECALL)
            on = 0;                      /* (Wet, Size, Echo, Dirt, Filter, Resonance; Register; the key; the tempo) */
        set.in_tg[i] = (uint8_t)(on << 7 | pace << 5 | 10);
    }
    for (; i < (int)sizeof set.in_tg; i++)
        set.in_tg[i] = 0;
}

static float w_field(int i, float x, float y)   /* field i at (x, y): -1 .. 1, periodic in both */
{
    static const float A[WT] = {1.0f, 0.6f, 0.35f};
    const wfield_t *f = &walk.f[i];
    float s = 0.0f;
    int t;
    for (t = 0; t < WT; t++)
        s += A[t] * fsin((float)f->kx[t] * x + (float)f->ky[t] * y + f->ph[t]);
    return s * (1.0f / 1.95f);
}

static void w_mute(int i, int on)        /* the arrangement: a layer's performance mute, or the drums */
{
    if (i == 0) {
        float v = on ? 0.75f : 0.25f;
        if ((pint(&S, P_DR_ON) != 0) != on) {
            cmd(C_PARAM, 0, P_DR_ON, v, 0);
            S.target[P_DR_ON] = v;
        }
        return;
    }
    if (ui.mute[i - 1] != !on) {
        ui.mute[i - 1] = (uint8_t)!on;
        cmd(C_LAYER, (uint32_t)(i - 1), 0, on ? 1.0f : 0.0f, 0);
    }
}

static void w_parts_back(void)           /* the drums, if the walk took them out, back in */
{
    if (walk.took) {
        w_mute(0, 1);
        walk.arr = 1;
    }
    walk.took = 0;
}

static void w_pulse_init(void)           /* the pulses as they are now: the patch's (a load or a roll may have changed them) */
{
    uint32_t r = glo_hash(set.in_seed * 0x27D4EB2Fu + 7u);
    int i, n = 0;
    int8_t c[RH_NH];
    rhythm_pulses_of(S.pulse_seed, walk.pk);
    walk.phand = 0;
    for (i = 0; i < RH_NH - 1; i++) {    /* (the twelfth is the swing's off-beat: never walked) */
        int mine = (walk.pwk >> i & 1u) && S.rk_set[i] == walk.pset[i];   /* (still as a walk left it) */
        if (!mine)
            walk.pwk &= (uint16_t)~(1u << i);
        walk.pset[i] = S.rk_set[i];
        if (S.rk_set[i] && !mine)        /* (set by hand on the Pulses page: the player's) */
            walk.phand |= (uint16_t)(1u << i);
        else if (walk.pk[i] == 4 || walk.pk[i] == 6 || walk.pk[i] == 8 || walk.pk[i] == 12)
            c[n++] = (int8_t)i;          /* (one that has an odd neighbour: 5, 7, 7, 14) */
    }
    walk.podd_slot = n ? c[glo_hash(r) % (uint32_t)n] : -1;
    walk.pdrop = 0;
    walk.podd = 0;
}

static int w_pulse_odd(int k)            /* an odd pulse's place: the nearest odd relative (a polyrhythm against the bar) */
{
    return k == 4 ? 5 : k == 6 ? 7 : k == 8 ? 7 : 14;
}

static void w_pulses(int on)             /* every 16 bars: at most one pulse moves toward where the map says (off: back to
                                            the patch's, one at a time) */
{
    const wmap_t *M = tg_map(T_PUL);
    float a = on ? tg_amt(T_PUL) : 0.0f;
    float d = a * w_field(WF_PD, M->x, M->y), o = a * w_field(WF_PO, M->x, M->y);
    float nd = fm_clampf((-d - 0.25f) * (4.0f / 0.6f), 0.0f, 4.0f);   /* (sparse: up to four fast ones out) */
    uint8_t tg[RH_NH];
    int i, j, fast[RH_NH], nf = 0;
    if (fm_fabsf(nd - (float)walk.pdrop) > 0.75f)   /* (hysteresis: well inside the new count) */
        walk.pdrop = (int8_t)(nd + 0.5f);
    if (!walk.podd && o > 0.72f && d < 0.4f) /* the odd pulse: a small part of the map, never where it is dense */
        walk.podd = 1;
    else if (walk.podd && (o < 0.55f || d > 0.55f))
        walk.podd = 0;
    for (i = 0; i < RH_NH - 1; i++)      /* the fast ones (16 a bar and faster), fastest first */
        if (!(walk.phand >> i & 1u) && walk.pk[i] >= 16)
            fast[nf++] = i;
    for (i = 1; i < nf; i++)
        for (j = i; j > 0 && walk.pk[fast[j]] > walk.pk[fast[j - 1]]; j--) {
            int x = fast[j];
            fast[j] = fast[j - 1];
            fast[j - 1] = x;
        }
    for (i = 0; i < RH_NH - 1; i++)
        tg[i] = 0;                       /* (0: as the patch has it) */
    for (i = 0; i < walk.pdrop && i < nf; i++)
        tg[fast[i]] = 255u;
    if (walk.podd && walk.podd_slot >= 0)
        tg[walk.podd_slot] = (uint8_t)w_pulse_odd(walk.pk[walk.podd_slot]);
    for (i = 0; i < RH_NH - 1; i++)      /* one at a time: the pulse set moves by near relatives only */
        if (!(walk.phand >> i & 1u) && walk.pset[i] != tg[i]) {
            walk.pset[i] = tg[i];
            walk.pwk = (uint16_t)(tg[i] ? walk.pwk | 1u << i : walk.pwk & ~(1u << i));
            cmd(C_PULSE, (uint32_t)i, tg[i], 0.0f, 0);
            walk.pchanges++;
            break;
        }
}

static void w_rebase(void)               /* the patch as it is now: the key's anchor, the tempo's, each layer's motions,
                                            the pulses (at the start, and again after a load or a roll took over) */
{
    uint32_t r = glo_hash(set.in_seed * 0x632BE5ABu + 3u);
    int l;
    walk.a_root = walk.root_set = S.target[P_ROOT];
    walk.key_o = 0;
    walk.t0 = walk.t_set = S.target[P_TEMPO];
    walk.pts0[0] = (uint8_t)(S.target[P_G1_POINTS] * g_param_meta[P_G1_POINTS].hi);
    walk.pts0[1] = (uint8_t)(S.target[P_G2_POINTS] * g_param_meta[P_G2_POINTS].hi);
    for (l = 0; l < 2; l++) {            /* each layer's motions: its own, and two others (Percussion among them); a layer
                                            that begins on Percussion keeps it */
        int own = ui_func(l), a, b;
        walk.mot_static[l] = own == GEN_PERC;
        do a = (int)(w_rand(&r) * NUM_GENS); while (a == own);
        do b = (int)(w_rand(&r) * NUM_GENS); while (b == own || b == a);
        walk.mot_g[l][0] = (uint8_t)a;
        walk.mot_g[l][1] = (uint8_t)own;
        walk.mot_g[l][2] = (uint8_t)b;
        walk.mot[l] = 0;
    }
    w_pulse_init();
}

static void w_unshare(void)              /* the walk's shares taken back off the macros (a new seed starts from the hand's) */
{
    int f, any = 0;
    if (walk.fe_gen != fe_gen) {         /* (the macros were reset meanwhile: the shares went with them) */
        memset(walk.w, 0, sizeof walk.w);
        return;
    }
    for (f = 0; f < FE_N; f++)
        if (walk.w[f]) {
            int pos = fe_pos[f] - walk.w[f];
            walk.w[f] = 0;
            fe_set(f, pos, 0);
            any = f != FE_DEPTH;
        }
    if (any)
        cmd(C_FE, 255u, 0, 0.0f, 0);
}

static void w_init(uint32_t seed)        /* the piece: every map's start and heading, every field, from the seed */
{
    uint32_t r = glo_hash(seed * 0x2545F491u + 1u);
    int m, i, t, l;
    for (m = 0; m < WM_N; m++) {
        wmap_t *p = &walk.m[m];
        p->x = w_rand(&r);
        p->y = w_rand(&r);
        p->phi = w_rand(&r);             /* (cycles) */
        p->dphi = 0.0f;
        p->rng = glo_hash(r ^ (uint32_t)m * 0x68E31DA4u) | 1u;
        for (i = 0; i < WTR; i++) {
            walk.tr_x[m][i] = (uint8_t)(p->x * 255.0f);
            walk.tr_y[m][i] = (uint8_t)(p->y * 255.0f);
        }
    }
    for (i = 0; i < WF_N; i++)
        for (t = 0; t < WT; t++) {
            wfield_t *f = &walk.f[i];
            int lim = t == 0 ? 1 : 2;    /* (the strongest term the broadest) */
            do {
                f->kx[t] = (int8_t)((int)(w_rand(&r) * (float)(2 * lim + 1)) - lim);
                f->ky[t] = (int8_t)((int)(w_rand(&r) * (float)(2 * lim + 1)) - lim);
                if (i == WF_KEY)
                    f->ky[t] = 0;        /* (the key: along x alone, y unused) */
            } while (!f->kx[t] && !f->ky[t]);
            f->ph[t] = w_rand(&r);
        }
    memset(walk.w, 0, sizeof walk.w);
    walk.fe_gen = fe_gen;
    walk.ns = S.nsamp;
    walk.nev = S.meter.nev;
    walk.bar = S.meter.bar;
    walk.lp = 0.3f;
    walk.kick = 0.0f;
    walk.lang = 0.0f;
    walk.steps = 0;
    walk.arr = (uint8_t)(pint(&S, P_DR_ON) != 0);   /* (the drums as they are) */
    walk.took = 0;
    walk.mine = (uint8_t)!walk.arr;
    walk.fill_on = 0;
    walk.tr_i = 0;
    w_rebase();
    (void)l;
}

static float w_source(float dt)          /* how much the music moves now: 0 .. 1 */
{
    int src = set.in_source;
    if (src <= 1 && ui_func(src) == GEN_PERC)
        src = 2;                         /* (a Percussion layer only hops between ringing notes: the drums instead) */
    if (src <= 1) {
        float v = S.layer[src].g.spd[0];
        return v / (v + 0.6f);
    }
    if (src == 2) {
        uint32_t n = S.meter.nev, d = n - walk.nev;
        float rate = (float)d / dt;
        walk.nev = n;
        return rate / (rate + 6.0f);
    }
    {
        float e = S.eng.env_follow;
        return e / (e + 0.08f);
    }
}

static int w_points_cap(int hand)        /* the most the walk may add to Points: no layer past its own count plus one */
{
    int l, cap = 100;
    for (l = 0; l < 2; l++) {
        int p = LP(l, P_G1_POINTS), i, k;
        const ParamMeta *m = &g_param_meta[p];
        float c, n = m->hi, top;
        if (!(fe_cap[p >> 3] >> (p & 7) & 1u))
            c = S.target[p];             /* (no centre kept yet: as it is) */
        else
            c = fe_c[p];
        k = (int)(c * n);                /* (its count's step, as the engine reads it) */
        top = ((float)k + 1.98f) / n;    /* (the top of the next step up) */
        if (top >= 1.0f || c >= 1.0f)
            continue;
        i = (int)((top - c) / (1.0f - c) * 100.0f) - hand;   /* (the macro's own weight on it is 100) */
        if (i < cap)
            cap = i;
    }
    return cap < 0 ? 0 : cap;
}

static uint64_t w_stepped;               /* the macros that move a parameter in steps (Type, Length, Register, Points): bit f */
static uint64_t w_stepped_of(void)
{
    static uint8_t done;
    int i;
    if (!done) {
        for (i = 0; i < FE_NM; i++)
            if (g_param_meta[FE_M[i].p].curve == CURVE_DISC)
                w_stepped |= 1ull << FE_M[i].fe;
        done = 1;
    }
    return w_stepped;
}

static void w_apply_macros(int stepped)  /* the continuous maps: each macro its share (a change of a step or more). The
                                            macros that step a parameter (an envelope, an octave, a count) are cells:
                                            moved only every 16 bars (stepped 1), by a clear margin, so a
                                            walk near a step never flips back and forth; Type within one envelope */
{
    int f, any = 0;
    uint64_t sm = w_stepped_of();
    if (walk.fe_gen != fe_gen) {         /* (a load, a roll, a scene: the macros back at 0, the walk's share with them) */
        walk.fe_gen = fe_gen;
        memset(walk.w, 0, sizeof walk.w);
    }
    for (f = 0; f < FE_N; f++) {
        int nw, hand, st = (int)(sm >> f & 1u);
        const wmap_t *M = tg_map(f);
        if (fe_locked(f) || st != stepped)
            continue;
        nw = !tg_on(f) ? 0                /* (a target off: its share back to 0, the patch, or the hand's) */
           : (int)(w_field(f, M->x, M->y) * tg_amt(f) * (float)set.in_reach * (f == FE_DEPTH ? 8.0f : 11.0f) + 100.5f) - 100;
        nw = clamp(nw, -100, 100);       /* (Reach: 5 about half a macro's travel, 10 all of it) */
        if (f == FE_TYPE)                /* (one envelope either side of the patch's: 16 is a step in either kind) */
            nw = clamp(nw, -16, 16);
        if (f == FE_LAYERS) {            /* (Layers: neither layer under half its level, hand and walk together; a hand
                                            turn past that: the walk moves it only toward the middle) */
            int h = fe_pos[f] - walk.w[f], lo = -50 - h, hi = 50 - h;
            nw = clamp(nw, lo < 0 ? lo : 0, hi > 0 ? hi : 0);
        }
        if (f == FE_POINTS && nw > 0)    /* (Points: down freely, up one at most past the patch's own count) */
            nw = clamp(nw, 0, w_points_cap(fe_pos[f] - walk.w[f]));
        if (nw == walk.w[f] || (f == FE_DEPTH && nw && nw - walk.w[f] < 3 && walk.w[f] - nw < 3) ||
            (st && nw && nw - walk.w[f] < 12 && walk.w[f] - nw < 12))
            continue;
        hand = fe_pos[f] - walk.w[f];
        walk.w[f] = (int8_t)(clamp(hand + nw, -100, 100) - hand);   /* (first, and as it lands at the end stops:
                                                                       fe_val takes it back out of a held effect's) */
        fe_set(f, hand + walk.w[f], 0);
        if (f != FE_DEPTH)
            any = 1;
    }
    if (any)
        cmd(C_FE, 255u, 0, 0.0f, 0);     /* (one command for all of them) */
}

/* (1.4.0) Recall: the walk switches it on where its field is above a line Amount lowers (none: never; full: always),
   and moves Freedom with the field (Reach 10, full: 30 either way); off, nothing */
static void w_recall(void)
{
    const wmap_t *M = tg_map(T_RECALL);
    float v, a, th;
    if (!tg_on(T_RECALL) || glo_mode != GM_WALK) {
        rp.walk = 0;
        rp.free_walk = 0;
        return;
    }
    v = w_field(WF_RC, M->x, M->y);
    a = tg_amt(T_RECALL);
    th = 1.0f - 2.0f * a;
    rp.walk = (uint8_t)(rp.walk ? v > th - 0.1f : v > th + 0.1f);
    rp.free_walk = (int8_t)(v * a * (float)set.in_reach * 3.0f);
}

static void w_bar(void)                  /* a new bar: the cells (the key, the arrangement, the motions) */
{
    uint32_t bar = S.meter.bar;
    int l;
    if (walk.fill_on) {                  /* (the fill into a new arrangement: one bar) */
        fill(0);
        walk.fill_on = 0;
    }
    if (bar % 4u)                        /* (cells change on sections: every four bars) */
        return;
    if (!(bar % 16u))
        w_apply_macros(1);               /* the stepped macros: cells too, slow ones (16 bars at least between steps) */
    if (tg_on(T_KEY) && !S.locked[SEC_SCALE]) {   /* Key: fifths from the anchor, at most two steps (Amount: fewer) */
        float o = 2.4f * tg_amt(T_KEY) * w_field(WF_KEY, tg_map(T_KEY)->x, 0.0f);
        int no = clamp((int)(o + (o < 0.0f ? -0.5f : 0.5f)), -2, 2);
        if (fm_fabsf(S.target[P_ROOT] - walk.root_set) > 1e-4f) {   /* (the root turned by hand: the anchor, from here) */
            walk.a_root = walk.root_set = S.target[P_ROOT];
            walk.key_o = (int8_t)no;
        }
        if (no != walk.key_o && fm_fabsf(o - (float)walk.key_o) > 0.75f) {   /* (well inside the new cell) */
            int pc = ((glo_root_pc(walk.a_root) + 7 * no) % 12 + 12) % 12;
            float v = glo_root_norm(glo_root_near(pc, walk.a_root));
            walk.key_o = (int8_t)no;
            cmd(C_PARAM, 0, P_ROOT, v, 0);
            S.target[P_ROOT] = walk.root_set = v;
        }
    }
    {                                    /* Drums in/out: the drums leave and come back (with a fill); never a layer
                                            (both layers sound, always: a layer out only thins the synth; muting one
                                            is the player's, from the performance keys). Off: the drums back in */
        const wmap_t *M = tg_map(T_PARTS);
        float am = tg_on(T_PARTS) ? tg_amt(T_PARTS) : 0.0f;   /* (Amount: how much of the map they are out) */
        float fa = am * w_field(WF_ARA, M->x, M->y);
        uint8_t a, now = (uint8_t)(pint(&S, P_DR_ON) != 0);
        if (now != walk.arr) {           /* (the drums turned on or off by hand meanwhile: the player's, from here) */
            walk.mine = (uint8_t)(now ? 0u : 1u);
            walk.took = 0;
            walk.arr = now;
        }
        a = walk.arr;
        if (fa < -0.62f) a = 0; else if (fa > -0.38f) a = 1;   /* (hysteresis either side) */
        if (walk.mine)                   /* (never back in if the player took them out) */
            a = 0;
        if (a != walk.arr && !S.locked[SEC_DRUMS]) {
            if (a && !ui.fill) {         /* (the drums coming back: a fill into them) */
                fill(1);
                walk.fill_on = 1;
            }
            walk.took = (uint8_t)!a;
            walk.arr = a;
            w_mute(0, a);
        }
    }
    if (!(bar % 16u) && !S.locked[SEC_METER])
        w_pulses(tg_on(T_PUL));          /* the pulses: slow (their map's pace, and one every 16 bars at most) */
    if (tg_on(T_MOT) && !(bar % 8u))     /* the motions: on phrases, each layer among its three */
        for (l = 0; l < 2; l++) {
            float o = 1.4f * tg_amt(T_MOT) * w_field(WF_MO1 + l, tg_map(T_MOT)->x, tg_map(T_MOT)->y);
            int c = clamp((int)(o + (o < 0.0f ? -0.5f : 0.5f)), -1, 1);
            int pf = LP(l, P_G1_FUNC);
            if (walk.mot_static[l] || S.locked[l ? SEC_GEN2 : SEC_GEN1])
                continue;
            if (walk.mot_g[l][c + 1] == GEN_PERC && ui_func(1 - l) == GEN_PERC)
                continue;                /* (never both layers struck: one keeps the notes) */
            if (c != walk.mot[l] && fm_fabsf(o - (float)walk.mot[l]) > 0.8f) {
                float v = ((float)walk.mot_g[l][c + 1] + 0.5f) / (float)NUM_GENS;
                walk.mot[l] = (int8_t)c;
                cmd(C_PARAM, 0, (uint32_t)pf, v, 0);
                S.target[pf] = v;
            }
        }
}

static void w_step(float dt)
{
    float v, tv;
    int m;
    v = w_source(dt);
    walk.lp += (v - walk.lp) * fm_minf(1.0f, dt / fm_maxf(0.5f, S.meter.bar_sec));   /* (about a bar) */
    v = fm_clampf(walk.lp, 0.12f, 0.85f) + walk.kick;   /* a floor, a cap: a gentle breathing, never a stall or a race */
    walk.kick *= 1.0f - dt * 0.5f;       /* (the keys' push: about two seconds) */
    tv = set.in_travel ? fexp2((float)(set.in_travel - 5) * 0.5f) : 0.0f;
    {   /* the source's own turning, a small share of it, for its character (layer 1's or 2's point) */
        int l = set.in_source == 1 ? 1 : 0;
        const GenSt *g = &S.layer[l].g;
        float dx = g->x[0] - g->lx[0], dy = g->y[0] - g->ly[0], ang;
        ang = (dx * dx + dy * dy > 1e-8f) ? glo_turns(dy, dx) : walk.lang;
        {
            float d = ang - walk.lang;
            d -= (float)(int)(d + (d < 0.0f ? -0.5f : 0.5f));
            walk.lang = ang;
            for (m = 0; m < WM_N; m++)
                walk.m[m].phi += 0.02f * d;
        }
    }
    for (m = 0; m < WM_N; m++) {
        wmap_t *p = &walk.m[m];
        float st;
        p->dphi += (w_rand(&p->rng) - 0.5f) * 0.06f;   /* the heading's wander: a drifting angle (cycles) */
        p->dphi *= 0.995f;
        p->phi += p->dphi * dt;
        if (walk.kick > 0.02f && set.in_steer) {   /* Keys steer: toward the key played */
            float d = walk.kphi - p->phi;
            d -= (float)(int)(d + (d < 0.0f ? -0.5f : 0.5f));
            p->phi += d * 0.03f * walk.kick;
        }
        p->phi -= (float)(int)p->phi;
        st = v * tv * W_GEAR[m] * dt;
        p->x += st * fsin(p->phi + 0.25f);
        p->y += st * fsin(p->phi);
        p->x -= (float)(int)(p->x + (p->x < 0.0f ? -1.0f : 0.0f));
        p->y -= (float)(int)(p->y + (p->y < 0.0f ? -1.0f : 0.0f));
    }
    walk.steps++;
    if (!(walk.steps & 3u)) {
        w_apply_macros(0);               /* (~10 a second: the parameters' own smoothing fills in) */
        w_recall();                      /* (1.4.0) */
    }
    if (!(walk.steps & 15u)) {           /* the trails (the screen) */
        walk.tr_i = (uint8_t)((walk.tr_i + 1u) % WTR);
        for (m = 0; m < WM_N; m++) {
            walk.tr_x[m][walk.tr_i] = (uint8_t)(walk.m[m].x * 255.0f);
            walk.tr_y[m][walk.tr_i] = (uint8_t)(walk.m[m].y * 255.0f);
        }
    }
    if (tg_on(T_TEMPO) && S.clk.bpm <= 0.0f && !(walk.steps & 7u)) {   /* (Amount: up to 8 % of the tempo) */
        float fld = 1.0f + 0.08f * tg_amt(T_TEMPO) * w_field(WF_TMP, tg_map(T_TEMPO)->x, tg_map(T_TEMPO)->y), bpm, n;
        if (fm_fabsf(S.target[P_TEMPO] - walk.t_set) > 0.002f)   /* (the tempo set by hand, or tapped: from there) */
            walk.t0 = glo_tempo_norm(glo_tempo_bpm(S.target[P_TEMPO]) / fld);
        bpm = glo_tempo_bpm(walk.t0) * fld;
        n = glo_tempo_norm(bpm);         /* Tempo drift: a gentle field on the Rhythm map, near the tempo it began at */
        if (fm_fabsf(glo_tempo_bpm(n) - glo_tempo_bpm(S.target[P_TEMPO])) > 0.3f) {
            cmd(C_PARAM, 0, P_TEMPO, n, 0);
            S.target[P_TEMPO] = n;
        }
        walk.t_set = S.target[P_TEMPO];
    }
}

static void walk_tick(void)
{
    uint32_t n = 0;
    while (S.nsamp - walk.ns >= WSTEP && n < 8u) {   /* (steps on the samples' count: the same piece at any frame rate) */
        walk.ns += WSTEP;
        w_step((float)WSTEP / SR);
        n++;
    }
    if (S.nsamp - walk.ns >= WSTEP)      /* (a long stall: caught up, not replayed) */
        walk.ns = S.nsamp;
    if (S.meter.bar != walk.bar) {
        walk.bar = S.meter.bar;
        w_bar();
    }
}

static void glo_walk_start(void)         /* PLAY on an Infinite tab: the walk from the seed shown */
{
    char t[16] = "seed #";
    if (glo_mode == GM_WALK && glo_paused) {   /* (resumed: on from where it was) */
        glo_paused = 0;
        memset(walk.w, 0, sizeof walk.w);
        walk.fe_gen = fe_gen;
        w_rebase();                      /* (a load or a roll meanwhile: the key, the tempo, the motions, the pulses as
                                            they are now) */
        walk.ns = S.nsamp;
        walk.nev = S.meter.nev;
        if (!S.transport)
            cmd(C_TRANSPORT, 1, 0, 0.0f, 0);
        app_say("Infinite", "resumed");
        ui.redraw = 1;
        return;
    }
    if (glo_mode == GM_SONG)
        sg_stop(0);
    undo_snapshot();                     /* (PLAY + key 13: back to before the walk) */
    w_init(set.in_seed);
    glo_mode = GM_WALK;
    glo_paused = 0;
    if (!S.transport)
        cmd(C_TRANSPORT, 1, 0, 0.0f, 0);
    int_text((int32_t)set.in_seed, t + 6);
    app_say("Infinite", t);
    ui.redraw = 1;
}

static void glo_walk_stop(int say)
{
    if (glo_mode == GM_WALK)
        glo_mode = GM_NONE;
    glo_paused = 0;
    if (walk.fill_on) {
        fill(0);
        walk.fill_on = 0;
    }
    memset(walk.w, 0, sizeof walk.w);
    fe_reset();                          /* (where it took the sound stays, the live patch: the macros' centre now) */
    w_parts_back();                      /* (the parts it took out play again; the ones you had out stay out) */
    if (say)
        app_say("Infinite", "stopped");
    ui.redraw = 1;
}

/* ================================================================== the panel's === */
static uint16_t glo_mix(uint16_t a, uint16_t b, float t)   /* RGB565 a toward b, t 0..1 */
{
    int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31, br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
    int k = (int)(fm_clampf(t, 0.0f, 1.0f) * 256.0f);
    return (uint16_t)(((ar + ((br - ar) * k >> 8)) << 11) | ((ag + ((bg - ag) * k >> 8)) << 5) | (ab + ((bb - ab) * k >> 8)));
}

static void glo_inf_sign(int32_t x, int32_t y, uint16_t c)   /* the walk's sign (the fonts have no infinity): a
                                                                 lemniscate 15 wide, centred on (x + 7, y) */
{
    int i;
    int32_t px = 0, py = 0;
    for (i = 0; i <= 24; i++) {
        float t = (float)i / 24.0f, s = fsin(t), co = fsin(t + 0.25f), q = 1.0f + s * s;
        int32_t nx = x + 7 + (int32_t)(7.5f * co / q + (co >= 0.0f ? 0.5f : -0.5f));
        int32_t ny = y + (int32_t)(9.0f * s * co / q + (s * co >= 0.0f ? 0.5f : -0.5f));
        if (i)
            cv_line(px, py, nx, ny, c);
        px = nx;
        py = ny;
    }
}

static int glo_song_tab(void) { return ui.page == PG_GLO && ui.sub[PG_GLO] >= GLO_TAB_SONG; }
static int glo_inf_tab(void) { return ui.page == PG_GLO && ui.sub[PG_GLO] < GLO_TAB_SONG; }

static void patch_load(int slot);
static void glo_tick(void)               /* every pass of the main loop */
{
    if (sg_cancel) {                     /* (a dropped load: pbuf free once the render has seen it) */
        if (pbuf_busy)
            return;
        sg_cancel = 0;
    }
    if (glo_load_pend >= 0) {            /* (a manual load that came while a dropped one held pbuf) */
        int s = glo_load_pend;
        glo_load_pend = -1;
        patch_load(s);
    }
    if (glo_undo_pend) {                 /* (an undo, the same) */
        glo_undo_pend = 0;
        undo();
    }
    if (glo_paused)
        return;
    if (glo_mode == GM_SONG)
        sg_tick();
    else if (glo_mode == GM_WALK)
        walk_tick();
}

static void glo_pause(void)              /* a manual load or a roll: the mode waits (PLAY on GLO resumes it) */
{
    if (glo_mode == GM_NONE || glo_paused)
        return;
    sg_unqueue();
    if (walk.fill_on) {                  /* (the walk's fill into new parts: not held through the pause) */
        fill(0);
        walk.fill_on = 0;
    }
    glo_paused = 1;
    ui.redraw = 1;
}

static int glo_walk_running(void) { return glo_mode == GM_WALK; }   /* (1.4.0: Recall's switch) */
static void glo_stop_all(void)           /* PLAY elsewhere while a mode runs: everything stops, the mode ends */
{
    if (glo_mode == GM_SONG)
        sg_stop(0);
    else if (glo_mode == GM_WALK)
        glo_walk_stop(0);
}

static void glo_play(void)               /* PLAY on the GLO page */
{
    if (glo_song_tab()) {
        if (glo_mode == GM_SONG && !glo_paused) {
            sg_stop(1);
            cmd(C_TRANSPORT, 0, 0, 0.0f, 0);
        } else
            sg_start();
    } else {
        if (glo_mode == GM_WALK && !glo_paused) {
            glo_walk_stop(1);
            cmd(C_TRANSPORT, 0, 0, 0.0f, 0);
        } else
            glo_walk_start();
    }
}

static void glo_new_seed(void)           /* REC + GLO on an Infinite tab: a seed from the hardware (the press's timing) */
{
    char t[16] = "seed #";
    set.in_seed = glo_hash(plat_ticks24() ^ plat_ms() * 0x9E3779B1u) % 99999u + 1u;
    set_dirty = 1;
    if (glo_mode == GM_WALK) {
        glo_paused = 0;
        w_unshare();                     /* (the old piece's share off the macros first) */
        w_init(set.in_seed);
    }
    int_text((int32_t)set.in_seed, t + 6);
    app_say("New seed", t);
    ui.redraw = 1;
}

static void glo_rec(void)                /* REC + GLO: a new shuffle (Song) or a new seed (Infinite) */
{
    if (glo_inf_tab() || (ui.page != PG_GLO && (glo_mode == GM_WALK ||
                                                 (glo_mode == GM_NONE && ui.sub[PG_GLO] < GLO_TAB_SONG)))) {
        glo_new_seed();
        return;
    }
    {
        int b = sg_bank();
        char t[12] = "#";
        set.sg[b].seed = (uint16_t)(glo_hash(plat_ticks24() ^ plat_ms() * 0x85EBCA6Bu) % 65535u + 1u);
        set.sg[b].order = 1;
        set_dirty = 1;
        sg_order_changed();
        int_text(set.sg[b].seed, t + 1);
        app_say("New shuffle", t);
        ui.redraw = 1;
    }
}

static void glo_algo(int32_t e)          /* ALGO on an Infinite tab: the next or the last seed */
{
    char t[16] = "seed #";
    int32_t s = (int32_t)set.in_seed + e;
    while (s < 1)
        s += 99999;
    while (s > 99999)
        s -= 99999;
    set.in_seed = (uint32_t)s;
    set_dirty = 1;
    if (glo_mode == GM_WALK) {
        glo_paused = 0;
        w_unshare();
        w_init(set.in_seed);
    }
    int_text(s, t + 6);
    app_say("Infinite", t);
    ui.redraw = 1;
}

static void w_target_off(int tg)          /* a target turned off during a walk: its share off now (a macro), every part
                                            back in (Parts); the key, the motions and the tempo stay where they are, the
                                            pulses go back one at a time */
{
    if (tg < FE_N) {
        if (walk.w[tg] && walk.fe_gen == fe_gen) {
            int pos = fe_pos[tg] - walk.w[tg];
            walk.w[tg] = 0;
            fe_set(tg, pos, 0);
            if (tg != FE_DEPTH)
                cmd(C_FE, (uint32_t)tg, 0, 0.0f, 0);
        }
    } else if (tg == T_PARTS && walk.took) {
        w_parts_back();
    }
}

static void glo_song_key(int k)          /* a key on a Song tab: its patch out of the song, or back in */
{
    int b = sg_bank();
    char t[8];
    slot_name(b * 16 + k, t);
    if (!(patch_here >> (b * 16 + k) & 1u)) {
        app_say("Empty", t);
        return;
    }
    set.sg[b].out ^= (uint16_t)(1u << k);
    set_dirty = 1;
    app_say(t, set.sg[b].out >> k & 1u ? "left out of the song" : "in the song");
    sg_order_changed();
    ui.redraw = 1;
}

static int glo_cue(int k)                /* HOME + key on a Song tab while the song plays: that patch next, at the bar */
{
    int b = sg_bank();
    char t[24] = "", u[8];
    if (glo_mode != GM_SONG || glo_paused || !(patch_here >> (b * 16 + k) & 1u))
        return 0;
    song.cue = (int8_t)k;
    slot_name(b * 16 + k, u);
    text_cpy(t, u, sizeof t);
    text_cat(t, ", at the next bar");
    app_say("Next", t);
    return 1;
}

static void glo_key_steer(int k, uint32_t vel)   /* a key played while the walk runs: Keys steer */
{
    if (glo_mode != GM_WALK || glo_paused || !set.in_steer)
        return;
    walk.kick = fm_minf(0.8f, walk.kick + (float)vel * (0.35f / 127.0f));
    walk.kphi = (float)(k % 16) * (1.0f / 16.0f);
}

static void glo_saved(void) { song.info_ok = 0; sg_dj.valid = 0; }   /* a patch saved: the slots' styles, tempos and keys read again */

static void glo_bank(void)               /* OCT on a Song tab (or the Patches page): the song follows the bank */
{
    song.info_ok = 0;
    if (glo_mode == GM_SONG) {
        sg_order_changed();              /* (a load that just went in: counted first) */
        song.cur = -1;                   /* (the patch playing finishes; the new bank's first next) */
        song.pos = -1;
    }
}

static uint32_t glo_song_lights(void)    /* the Song tabs' keys: the patches in the song lit, the one playing blinking */
{
    int b = sg_bank();
    uint32_t keys = (uint32_t)(patch_here >> (b * 16) & 0xFFFFu) & ~(uint32_t)set.sg[b].out;
    if (glo_mode == GM_SONG && song.cur >= 0 && plat_ms() % 480u >= 320u)
        keys &= ~(1u << song.cur);
    return keys;
}

/* the settings (the items on the GLO tabs) */
/* the Targets list: each target's name and group, in the order the list shows them (the sound first) */
static const char *const TG_NAME[T_N] = {"Busy", "Feel", "Punch", "Tone", "Ring", "Weight", "Wander", "Notes",
    "Bright", "Body", "Pluck", "Width", "Hollow", "Formant", "Layers", "Balance",
    "Envelope type", "Envelope length", "Envelope curve", "Energy", "Register", "Place", "Span", "Points",
    "Speed", "Spread", "Character", "Route depth", "Wet", "Size", "Echo", "Dirt", "Filter", "Resonance", "Glue", "Pump",
    "Key", "Drums in/out", "Motions", "Pulses", "Tempo", "Recall"};
static const uint8_t TG_ORDER[T_N] = {8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27,
    0, 1, 2, 3, 4, 5, 6, 7, T_PUL, T_MOT, T_PARTS, T_TEMPO, T_KEY, 28, 29, 30, 31, 32, 33, 34, 35,
    T_RECALL};                           /* (1.4.0: last, the rows before where they were) */
static const char *tg_group(int t)
{
    static const char *const G[9] = {"Drums", "Kit", "Sound", "Colour", "Envelope", "Pitch", "Motion", "Space", "Shape"};
    return t < FE_N ? G[t / 4] : t == T_RECALL ? "Recall" : "Form";
}
static uint8_t tg_sel PLAT_POOL;         /* the row chosen (its place in TG_ORDER) */
static const char *const TG_PACE_N[WM_N] = {"Fast", "Medium", "Slow"};

static void glo_item_name(int it, char *b, int max)
{
    if (it == V_IN_TGON || it == V_IN_TGAMT || it == V_IN_TGPACE) {   /* (the Targets list: said as the target's) */
        text_cpy(b, TG_NAME[TG_ORDER[tg_sel % T_N]], max);
        return;
    }
    static const char *const N[] = {"Order", "Each plays", "Scenes", "Drift", "Key", "Tempo", "Change", "At the end",
                                    "Travel", "Source", "Keys steer", "Reach", "Target", "Walks", "Amount", "Pace"};
    text_cpy(b, N[it - V_SG_ORDER], max);
}

static float glo_item_value(int it, char *b, int max)
{
    static const char *const ORD[] = {"In order", "Shuffle", "By style", "Flow"};
    static const char *const SCN[] = {"Off", "Walk", "Random"};
    static const char *const KEY[] = {"As is", "Same root", "Same mode", "Root and mode", "Near"};
    static const char *const TMP[] = {"As is", "Glide", "Match"};
    static const char *const END[] = {"Loop", "Stop", "Hold last"};
    static const char *const SRC[] = {"Layer 1", "Layer 2", "Drums", "Loudness"};
    int bk = sg_bank();
    char u[8];
    switch (it) {
    case V_SG_ORDER: text_cpy(b, ORD[set.sg[bk].order], max); return -1.0f;
    case V_SG_EACH:
        if (!set.sg[bk].each)
            text_cpy(b, "Auto: 4 phrases", max);
        else {
            int_text(SG_EACH[set.sg[bk].each], u);
            text_cpy(b, u, max);
            text_cat(b, " bars");
        }
        return (float)set.sg[bk].each / 10.0f;
    case V_SG_SCENES: text_cpy(b, SCN[set.sg[bk].scenes], max); return -1.0f;
    case V_SG_DRIFT:
        if (!set.sg[bk].drift)
            text_cpy(b, "Off", max);
        else
            int_text(set.sg[bk].drift, b);
        return (float)set.sg[bk].drift / 10.0f;
    case V_SG_KEY: text_cpy(b, KEY[set.sg[bk].key], max); return -1.0f;
    case V_SG_TEMPO: text_cpy(b, TMP[set.sg[bk].tempo], max); return -1.0f;
    case V_SG_CHANGE: text_cpy(b, set.sg[bk].change ? "Glide" : "Cut", max); return -1.0f;
    case V_SG_END: text_cpy(b, END[set.sg[bk].end], max); return -1.0f;
    case V_IN_TRAVEL:
        if (!set.in_travel)
            text_cpy(b, "Still", max);
        else
            int_text(set.in_travel, b);
        return (float)set.in_travel / 10.0f;
    case V_IN_SOURCE: text_cpy(b, SRC[set.in_source], max); return -1.0f;
    case V_IN_STEER: text_cpy(b, set.in_steer ? "On" : "Off", max); return -1.0f;
    case V_IN_REACH:
        if (!set.in_reach)
            text_cpy(b, "None: the patch", max);
        else
            int_text(set.in_reach, b);
        return (float)set.in_reach / 10.0f;
    case V_IN_TG: text_cpy(b, TG_NAME[TG_ORDER[tg_sel % T_N]], max); return -1.0f;
    case V_IN_TGON: text_cpy(b, tg_on(TG_ORDER[tg_sel % T_N]) ? "On" : "Off", max); return -1.0f;
    case V_IN_TGAMT: {
        int a = (int)(set.in_tg[TG_ORDER[tg_sel % T_N]] & 15u) * 10;
        int_text(a, b);
        text_cat(b, " % of Reach");
        return (float)a / 100.0f;
    }
    case V_IN_TGPACE:
        text_cpy(b, "Pace: ", max);
        text_cat(b, TG_PACE_N[tg_pace(TG_ORDER[tg_sel % T_N]) % WM_N]);
        return -1.0f;
    }
    b[0] = 0;
    return -1.0f;
}

static void glo_edit(int it, int d)
{
    int bk = sg_bank(), ord = 0;
#define STEP(F, N) do { int v_ = clamp((int)(F) + d, 0, (N) - 1); if (v_ == (int)(F)) return; (F) = (uint8_t)v_; } while (0)
    switch (it) {
    case V_SG_ORDER: STEP(set.sg[bk].order, 4); ord = 1; break;
    case V_SG_EACH: STEP(set.sg[bk].each, 11); break;
    case V_SG_SCENES: STEP(set.sg[bk].scenes, 3); break;
    case V_SG_DRIFT: STEP(set.sg[bk].drift, 11); break;
    case V_SG_KEY: STEP(set.sg[bk].key, 5); break;
    case V_SG_TEMPO: STEP(set.sg[bk].tempo, 3); break;
    case V_SG_CHANGE: STEP(set.sg[bk].change, 2); break;
    case V_SG_END: STEP(set.sg[bk].end, 3); if (glo_mode == GM_SONG) song.ending = 0; break;
    case V_IN_TRAVEL: STEP(set.in_travel, 11); break;
    case V_IN_SOURCE: STEP(set.in_source, 4); break;
    case V_IN_STEER: STEP(set.in_steer, 2); break;
    case V_IN_REACH: STEP(set.in_reach, 11); break;
    case V_IN_TG: {                      /* K1: the row */
        int v = clamp((int)tg_sel + d, 0, T_N - 1);
        if (v == (int)tg_sel) return;
        tg_sel = (uint8_t)v;
        ui.redraw = 1;
        return;                          /* (a choice, not a setting: no SAVE light) */
    }
    case V_IN_TGON: {                    /* K2: on (right), off (left) */
        int tg = TG_ORDER[tg_sel % T_N], on = d > 0;
        if (tg_on(tg) == on) return;
        set.in_tg[tg] = (uint8_t)(on ? set.in_tg[tg] | 0x80u : set.in_tg[tg] & 0x7Fu);
        if (!on && glo_mode == GM_WALK)
            w_target_off(tg);            /* (off: at once, not at the next update) */
        break;
    }
    case V_IN_TGAMT: {                   /* K3: how far, in tenths of Reach */
        int tg = TG_ORDER[tg_sel % T_N], a = clamp((int)(set.in_tg[tg] & 15u) + d, 0, 10);
        if (a == (int)(set.in_tg[tg] & 15u)) return;
        set.in_tg[tg] = (uint8_t)((set.in_tg[tg] & 0xF0u) | (unsigned)a);
        break;
    }
    case V_IN_TGPACE: {                  /* K4: which map it walks on */
        int tg = TG_ORDER[tg_sel % T_N], pc = clamp(tg_pace(tg) + d, 0, WM_N - 1);
        if (pc == tg_pace(tg)) return;
        set.in_tg[tg] = (uint8_t)((set.in_tg[tg] & 0x9Fu) | (unsigned)pc << 5);
        break;
    }
    default: return;
    }
#undef STEP
    set_dirty = 1;
    if (ord)
        sg_order_changed();
}

static int glo_help(char c[][24], char a[][40])   /* the page's gestures (GLO held), by the group shown */
{
    int n = 0;
#define GL(C1, A1) do { text_cpy(c[n], C1, 24); text_cpy(a[n], A1, 40); n++; } while (0)
    if (glo_song_tab()) {
        GL("PLAY", "start the song, or stop it");
        GL("REC + GLO", "a new shuffle");
        GL("key", "leave it out, or back in");
        GL("HOME + key", "play it next, at the bar");
        GL("OCT - / +", "another bank");
        GL("K1 - K4", "the song's settings");
        GL("SELECT", "the tabs");
        GL("SAVE + OCT+", "keep the settings");
    } else {
        GL("PLAY", "walk the seed, or stop");
        GL("REC + GLO", "a new seed");
        GL("ALGO", "the next or last seed");
        GL("keys", "steer the walk");
        GL("Targets K1", "choose what it moves");
        GL("K2 / K3 / K4", "on, amount, pace");
        GL("SELECT", "the tabs");
    }
#undef GL
    return n;
}

static void glo_chip(char *t, int max)   /* the header's chip while a mode runs: "SONG 2/9"; the walk draws its own sign */
{
    char u[6];
    t[0] = 0;
    if (glo_mode == GM_SONG) {
        text_cpy(t, "SONG ", max);
        if (glo_paused)
            text_cat(t, "PAUSED");
        else {
            int_text(song.pos >= 0 ? song.pos + 1 : 1, u);
            text_cat(t, u);
            text_cat(t, "/");
            int_text(song.n, u);
            text_cat(t, u);
        }
    } else if (glo_mode == GM_WALK)
        text_cpy(t, glo_paused ? "PAUSED" : "", max);
}

static void glo_next_text(char *t, int max, int style)   /* "Next A7, Dub, 3 bars": what comes next and when (empty:
                                                             nothing); without its style (style 0: the footer's) */
{
    int n = sg_next_slot();
    char u[8];
    t[0] = 0;
    if (glo_mode != GM_SONG || glo_paused)
        return;
    if (n < 0) {
        if (song.ending) {
            text_cpy(t, "End: ", max);
            int_text(song.left, u);
            text_cat(t, u);
            text_cat(t, song.left == 1 ? " bar" : " bars");
        }
        return;
    }
    text_cpy(t, "Next ", max);
    slot_name(sg_bank() * 16 + n, u);
    text_cat(t, u);
    if (style && song.info_ok && song.info[n].ok) {
        text_cat(t, ", ");
        text_cat(t, STYLE_N[song.info[n].style % NUM_STYLES]);
    }
    text_cat(t, ", ");
    int_text(song.queued || song.cue >= 0 ? 1 : song.left, u);
    text_cat(t, u);
    text_cat(t, (song.queued || song.cue >= 0 || song.left == 1) ? " bar" : " bars");
}

#ifdef PLAT_HOST
/* (the tests') the song's and the walk's state: expect glo_<what> */
static int glo_expect(const char *w, int *got)
{
    if (!strcmp(w, "mode")) *got = glo_mode;
    else if (!strncmp(w, "rc_tg_", 6)) {  /* (1.4.0) the Recall target: on, Medium, amount N (0: off) */
        int n = atoi(w + 6);
        set.in_tg[T_RECALL] = (uint8_t)(n ? 0x80u | WM_MED << 5 | (uint32_t)n : 0u);
        *got = 1;
    }
    else if (!strcmp(w, "walk_go")) { glo_walk_start(); *got = glo_mode == GM_WALK; }
    else if (!strcmp(w, "walk_end")) { glo_stop_all(); *got = 1; }
    else if (!strcmp(w, "rc_walk")) *got = rp.walk;
    else if (!strcmp(w, "rc_manual")) *got = rp.manual;
    else if (!strcmp(w, "paused")) *got = glo_paused;
    else if (!strcmp(w, "n")) *got = song.n;                 /* the song's patches */
    else if (!strcmp(w, "cur")) *got = song.cur + 1;          /* the slot playing (1..16; 0 none) */
    else if (!strcmp(w, "pos")) *got = song.pos + 1;
    else if (!strcmp(w, "pass")) *got = (int)song.pass;
    else if (!strcmp(w, "pass_min")) *got = song.pass >= 1;
    else if (!strcmp(w, "left")) *got = song.left;
    else if (!strcmp(w, "total")) *got = song.total;
    else if (!strcmp(w, "queued")) *got = song.queued;
    else if (!strcmp(w, "next")) *got = sg_next_slot() + 1;
    else if (!strcmp(w, "sgorder")) *got = set.sg[0].order;
    else if (!strncmp(w, "order", 5)) *got = song.order[(w[5] - '0') % 16] + 1;   /* order0 .. order9 */
    else if (!strcmp(w, "out")) *got = set.sg[sg_bank()].out;
    else if (!strcmp(w, "root_pc")) *got = glo_root_pc(S.target[P_ROOT]);
    else if (!strcmp(w, "anchor_pc")) *got = glo_root_pc(song.anchor[2]);
    else if (!strcmp(w, "scale_eq")) *got = fm_fabsf(S.target[P_SCALE] - song.anchor[0]) < 1e-5f;   /* the anchor's scale */
    else if (!strcmp(w, "tempo")) *got = (int)(glo_tempo_bpm(S.target[P_TEMPO]) + 0.5f);
    else if (!strcmp(w, "tempo_fast")) *got = glo_tempo_bpm(S.target[P_TEMPO]) >= 159.5f;   /* (160 BPM or more) */
    else if (!strcmp(w, "seed")) *got = (int)set.in_seed;
    else if (!strcmp(w, "steps")) *got = walk.steps > 1000u ? 1000 : (int)walk.steps;
    else if (!strcmp(w, "moved")) {      /* the walk's share of the macros: how many are off 0 */
        int f, c = 0;
        for (f = 0; f < FE_N; f++) c += walk.w[f] != 0;
        *got = c;
    } else if (!strcmp(w, "moved_min")) {   /* (at least one) */
        int f, c = 0;
        for (f = 0; f < FE_N; f++) c += walk.w[f] != 0;
        *got = c > 0;
    } else if (!strncmp(w, "tg", 2) && w[2] >= '0' && w[2] <= '9') {   /* tgN: target N's byte (on, pace, amount) */
        int i = 0, k = 2;
        while (w[k] >= '0' && w[k] <= '9') i = i * 10 + (w[k++] - '0');
        *got = i < T_N ? set.in_tg[i] : -1;
    }
    else if (!strcmp(w, "moved_cont")) {   /* the continuous macros' shares off 0 (the stepped ones move every 16 bars) */
        int f, c = 0;
        for (f = 0; f < FE_N; f++) c += walk.w[f] != 0 && !(w_stepped_of() >> f & 1u);
        *got = c;
    }
    else if (!strcmp(w, "points_ok")) {  /* no layer past its count at the walk's start plus one */
        *got = (int)(S.target[P_G1_POINTS] * g_param_meta[P_G1_POINTS].hi) <= walk.pts0[0] + 1 &&
               (int)(S.target[P_G2_POINTS] * g_param_meta[P_G2_POINTS].hi) <= walk.pts0[1] + 1;
    }
    else if (!strcmp(w, "mute2")) *got = ui.mute[1];
    else if (!strcmp(w, "layers_ok"))    /* no layer muted by the walk, the Layers macro within half either way */
        *got = !(walk.took & 6u) && fe_pos[FE_LAYERS] >= -50 && fe_pos[FE_LAYERS] <= 50 && !ui.mute[0];
    else if (!strcmp(w, "parts")) *got = walk.arr * 1000 + (!ui.mute[0]) * 100 + (!ui.mute[1]) * 10 + (pint(&S, P_DR_ON) != 0);
    else if (!strncmp(w, "set_trunc", 9)) {   /* the settings as an older firmware saved them (their first N bytes), with
                                                 marks to find after a reboot: theme 4, bank A's order By style, Reach 7,
                                                 Bright off */
        int n = 0, k = 9;
        while (w[k] >= '0' && w[k] <= '9') n = n * 10 + (w[k++] - '0');
        set.theme = 4;
        set.sg[0].order = 2;
        set.in_reach = 7;
        set.in_tg[8] = 0;
        *got = plat_store_save(OBJ_SETTINGS, &set, (uint32_t)n) == 0;
    }
    else if (!strcmp(w, "theme")) *got = set.theme;
    else if (!strcmp(w, "reach")) *got = set.in_reach;
    else if (!strcmp(w, "key0")) *got = set.sg[0].key;
    else if (!strcmp(w, "share_off")) {  /* every target off has no share (a walk that has run an update since) */
        int f, ok = 1;
        for (f = 0; f < FE_N; f++) if (!tg_on(f) && walk.w[f]) ok = 0;
        *got = ok;
    }
    else if (!strcmp(w, "dj_eq")) {      /* the Drift job, run a few nudges at a time as the main loop does, against the
                                            same nudges made at once, for the patch coming next (-1: none drifts) */
        static patch_t pb;
        static float q[NUM_PARAMS];
        static ModSlot ms[MOD_SLOTS];
        int b = sg_bank(), s, pu = 0, p;
        uint32_t k, passes;
        if (song.queued) {
            s = song.q_slot;
            passes = song.pass + song.q_end;
        } else {
            p = sg_next_pos(&pu);
            if (p < 0) { *got = -1; return 1; }
            s = song.order[p];
            passes = song.pass + (uint32_t)pu;
        }
        if (!passes || !set.sg[b].drift || !patch_read(b * 16 + s, &pb)) { *got = -1; return 1; }
        memcpy(sg_dj.p, pb.p, sizeof sg_dj.p);   /* (a job of its own, as sg_dj_keep starts one) */
        memcpy(sg_dj.ms, pb.slot, sizeof sg_dj.ms);
        memcpy(sg_dj.locked, pb.locked, sizeof sg_dj.locked);
        sg_dj.slot = (int8_t)s; sg_dj.pass = passes; sg_dj.bank = (uint8_t)b; sg_dj.drift = set.sg[b].drift;
        sg_dj.seed = set.sg[b].seed; sg_dj.done = 0; sg_dj.valid = 1;
        while (sg_dj.done < sg_dj.pass)
            sg_dj_run(DJ_STEP);
        memcpy(q, pb.p, sizeof q);
        memcpy(ms, pb.slot, sizeof ms);
        for (k = 1; k <= passes; k++) {
            uint32_t r = sg_nudge_seed(s, k);
            patch_mutate(q, pb.locked, ms, (float)set.sg[b].drift * 0.035f, &r);
        }
        *got = !memcmp(q, sg_dj.p, sizeof q) && !memcmp(ms, sg_dj.ms, sizeof ms);
    }
    else if (!strcmp(w, "dj_pass")) *got = sg_dj.valid ? (int)sg_dj.pass : 0;
    else if (!strcmp(w, "fx_mark") || !strcmp(w, "fx_same")) {   /* the reverb's and the fuzz's values: kept, then the same? */
        static const int P[] = {P_RV_SEND, P_RV_SIZE, P_RV_DECAY, P_RV_DAMP, P_FZ_MIX, P_FZ_SUSTAIN, P_FZ_TONE};
        static float m[7];
        int i, same = 127;
        for (i = 0; i < 7; i++) {
            if (w[3] == 'm') m[i] = S.target[P[i]];
            else if (m[i] != S.target[P[i]]) same &= ~(1 << i);
        }
        *got = w[3] == 'm' ? 1 : same == 127 ? 1 : same;
    }
    else if (!strcmp(w, "ok")) {         /* the state's invariants (the fuzz asks often): 1, or which one broke */
        int f, i, bad = 0;
        uint32_t seen = 0;
        if (glo_mode > GM_WALK || (glo_mode == GM_NONE && glo_paused)) bad = 2;
        if (song.n > 16) bad = 31; else if (song.pos >= (int)song.n) bad = 32; else if (song.cur < -1 || song.cur > 15) bad = 33;
        for (i = 0; i < song.n; i++) {
            if (song.order[i] > 15 || (seen >> song.order[i] & 1u)) bad = 4;
            seen |= 1u << song.order[i];
        }
        if (glo_mode == GM_SONG && !song.queued && song.left > song.total) bad = 5;
        for (f = 0; f < FE_N; f++)
            if (fe_pos[f] > 100 || fe_pos[f] < -100 || walk.w[f] > 100 || walk.w[f] < -100) bad = 6;
        if (glo_mode != GM_WALK)
            for (f = 0; f < FE_N; f++)
                if (walk.w[f] && walk.fe_gen == fe_gen) bad = 7;   /* (shares only while a walk has them) */
        if (glo_mode == GM_WALK && !glo_paused && walk.fe_gen == fe_gen)
            for (f = 0; f < FE_N; f++)   /* (the hand's part of a position is itself a position) */
                if (fe_pos[f] - walk.w[f] > 100 || fe_pos[f] - walk.w[f] < -100) bad = 8;
        if (song.queued && !pbuf_busy && glo_mode == GM_SONG && !glo_paused) bad = 0;   /* (landing this pass: fine) */
        if (sg_cancel && !pbuf_busy) bad = bad ? bad : 0;
        for (i = 0; i < RH_NH - 1; i++)
            if ((walk.phand >> i & 1u) && (walk.pwk >> i & 1u)) bad = 9;
        if ((walk.took & walk.mine) || (walk.took & walk.arr) || walk.took > 1u) bad = 10;   /* (out by the walk, or the
                                                                                  player's; never a layer) */
        if (glo_mode == GM_NONE && walk.took) bad = 11;              /* (stopped: everything the walk took is back) */
        *got = bad ? bad : 1;
    }
    else if (!strcmp(w, "pul_changes")) *got = walk.pchanges;
    else if (!strcmp(w, "envs")) *got = pint(&S, P_G1_ENV) * 100 + pint(&S, P_G2_ENV);   /* (the layers' envelopes) */
    else if (!strcmp(w, "bar")) *got = (int)S.meter.bar;
    else if (!strcmp(w, "pul_hand_kept")) {   /* every pulse set by hand still as it was set */
        int i, ok = 1;
        for (i = 0; i < RH_NH - 1; i++)
            if (walk.phand >> i & 1u) ok &= S.rk_set[i] == walk.pset[i];
        *got = ok;
    }
    else if (!strcmp(w, "mot_static")) *got = walk.mot_static[0] + 2 * walk.mot_static[1];
    else if (!strcmp(w, "key_o")) *got = walk.key_o;
    else if (!strcmp(w, "arr")) *got = walk.arr;
    else if (!strcmp(w, "xy")) *got = (int)(walk.m[WM_FAST].x * 1000.0f) * 1000 + (int)(walk.m[WM_FAST].y * 1000.0f);
    else if (!strcmp(w, "lp")) *got = (int)(walk.lp * 1000.0f);
    else if (!strcmp(w, "travel")) *got = set.in_travel;
    else return 0;
    return 1;
}
#endif
