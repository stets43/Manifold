/* ------------------------------------------------------------------ Recall (1.4.0) --- */
/* Recall: the instrument listens to what the player plays (the keys, MIDI in) and keeps it, a history (the newest in
   RAM, the rest in a ring in the platform's 92 KiB data window); switched on, it plays it back. It starts from the
   strongest phrase and goes on through the history, now and then jumping to another moment where the player's last
   few notes were the same (at the same place in the beat), drawn to what was repeated more than chance: a Poisson null
   on 4-note fragments. So every stretch of C + 1 notes it plays is one the player played (C: Freedom's context).
   The design: "MANIFOLD Recall: a model of your own playing".
   Main loop: the listening, the model, the saving. The audio interrupt: the notes at their time (rc_audio), as MIDI in
   plays them, through the keys' path (Key pull: the generators follow), on the layers even while the keys play the
   drums. It never learns while it plays */

static int ui_func(int l);               /* (app.c) */
static int glo_walk_running(void);       /* (glo.h) */
static uint32_t ui_keys_down(void);      /* (app.c: the keys held, any) */

/* the settings (bytes left by the 1.3.0 test builds, read from settings version 8 on: sg_check) */
#define RC_FREE set.in_tdrift            /* Freedom, 0 .. 100 */
#define RC_MEM set.in_hold               /* Memory: 0 5 min, 1 30 min, 2 Session, 3 All */
#define RC_QUANT set.in_fx               /* Quantize: 0 off, 1 1/16, 2 1/8, 3 1/8T, 4 1/4 */
#define RC_FLAGS set.ws_os               /* bit 0 Learn, bit 1 Keep history */
#define RC_LEARN (RC_FLAGS & 1u)
#define RC_KEEP (RC_FLAGS & 2u)

static void rc_shift(void *d, const void *s, unsigned n)   /* a copy towards the front (d before s): the device's
                                                               library has no memmove; every shift here moves down */
{
    uint8_t *dp = (uint8_t *)d;
    const uint8_t *sp = (const uint8_t *)s;
    while (n--)
        *dp++ = *sp++;
}

/* ---- the records: 4 bytes each, little-endian ---- */
/* a note: bits 0..5 its pitch code (0 .. 62), 6..10 velocity (5 bits), 11..21 ticks since the note before (1/192 of a
   beat, 0 .. 2047), 22..31 its length (1/96 of a beat, 1 .. 1023). Pitch: with the scale's notes an octave (spo, a
   context's) the octave * 12 + the step; spo 0 (a scale that does not repeat at the octave: the harmonic series), the
   key's rank itself.
   a marker: code 63, bits 6..8 its kind, 9..31 its payload */
#define RC_TPB 192u                      /* ticks a beat */
#define RC_MARK 63u
#define RC_DTMAX 2047u
enum { RK_CTX, RK_TEMPO, RK_SESSION, RK_GAP, RK_NOP, RK_5, RK_CHUNK, RK_END };   /* (RK_END: 7, erased flash) */
/* RK_CTX: what follows: spo (5 bits) | metered (1) | beats a bar (4) | the next note's beat in its bar (4) | its tick in
   the beat (8) | (bit 22) a continuation: no break, the next note's ticks kept (every 256 notes, so the RAM's oldest
   can go back to one when it fills); else a break, the next note's ticks 0. RK_TEMPO: BPM * 2 (10 bits). RK_SESSION: a power-on (or a Forget); RK_GAP:
   a rest over two bars (a context follows). RK_NOP: a note taken out (a slip, a doubled key, a correction), its ticks
   kept (11 bits) so the next stays where it was. RK_CHUNK (flash only): the records after it (8 bits) and their check
   (15 bits) */
#define RC_NOTE(code, v5, dt, len) ((uint32_t)(code) | (uint32_t)(v5) << 6 | (uint32_t)(dt) << 11 | (uint32_t)(len) << 22)
#define RC_MK(kind, pay) (RC_MARK | (uint32_t)(kind) << 6 | (uint32_t)(pay) << 9)
#define RC_CODE(r) ((r) & 63u)
#define RC_V5(r) (((r) >> 6) & 31u)
#define RC_DT(r) (((r) >> 11) & 2047u)
#define RC_LEN(r) ((r) >> 22)
#define RC_KIND(r) (((r) >> 6) & 7u)
#define RC_PAY(r) ((r) >> 9)

/* ---- the ring: 23 sectors of the 92 KiB window (the 16 KiB one stays free) ---- */
#define RC_BASE PLAT_XDATA1_LO
#define RC_NSEC 23
#define RC_HDR 16u                       /* a sector's header: "RCL1", its sequence, the sequence inverted, 0xFF.. */
#define RC_END 0xF00u                    /* its records end here: 0xF00 .. 0xF07 the update loader's, kept erased */
#define RC_MAGIC 0x314C4352u
#define RC_TAIL 1024                     /* the RAM's unsaved records (4 KB) */
#define RC_CNT 4096                      /* the fragment counts (4 KB) */

static uint32_t rc_tail[RC_TAIL] PLAT_POOL;
static uint8_t rc_counted_mem PLAT_POOL;   /* the Memory the counts were made for (0xFF: none; rc_init) */
static uint8_t rc_cnt[RC_CNT] PLAT_POOL;
static uint16_t rc_sym[256] PLAT_POOL;

static struct {
    uint8_t ord[RC_NSEC];                /* the sectors with history, oldest first */
    uint16_t end[RC_NSEC];               /* each sector's records' end (byte offset), by sector */
    uint32_t seq[RC_NSEC];
    uint8_t open[RC_NSEC];               /* erased past its end: appends go on there */
    int nord;
    uint32_t maxseq;
    uint8_t foreign;                     /* another firmware's data in the window: nothing written till Forget */
    uint8_t ok;                          /* the window read (rc_init) */
    int tn;                              /* records in the tail */
    uint32_t tbase;                      /* the tail's first record's number (every record numbered, from boot) */
    int tsaved;                          /* the tail's records already in flash (0 after a save: it empties) */
    uint32_t notes;                      /* notes kept (flash + RAM) */
    uint32_t last_save;                  /* plat_ms of the last automatic save */
    uint32_t saves, erases;              /* (the tests) */
    uint8_t forget_arm;                  /* Forget: armed (SAVE confirms) */
    uint32_t forget_t;
} rc PLAT_POOL;

/* ---- the scale: its notes an octave (sort_nodes calls rc_scale) ---- */
static int rc_spo PLAT_POOL;                       /* 0: not octave-repeating (or more than 12 an octave): raw ranks */
static void rc_scale(void)
{
    int n = n_order, k;
    float l0;
    rc_spo = 0;
    if (n < 2)
        return;
    l0 = S.eng.node[order[0]].lr;
    for (k = 1; k < n && S.eng.node[order[k]].lr - l0 < 0.995f; k++)
        ;
    if (k >= 2 && k <= 12 && k < n && fm_fabsf(S.eng.node[order[k]].lr - l0 - 1.0f) < 0.01f)
        rc_spo = k;                      /* (the k-th note an octave up: an octave scale of k notes) */
}

/* ---- reading the history ---- */
/* an iterator: where it is, and the context there (the scale's size, the meter, the place in the bar, the tempo) */
typedef struct {
    int8_t s;                            /* index in rc.ord; rc.nord: the tail */
    uint16_t off;                        /* byte offset in that sector; the tail: its index */
    uint8_t spo, met, beats, brk;        /* brk: a break since the last note (a session, a gap, a new context) */
    uint16_t pos;                        /* the place in the bar of the last note (ticks) */
    uint16_t bpm2;
    uint16_t pdt;                        /* ticks carried from taken-out notes */
    uint16_t pos_next;                   /* a continuation's place for the next note (pos_set) */
    uint8_t pos_set;
    uint16_t nsess;                      /* sessions passed */
    uint32_t num;                        /* notes passed */
} RcIt;
typedef struct {
    uint8_t code, spo, m, v5;            /* m: 0 a downbeat, 1 on a beat, 2 off it, 3 unmetered */
    uint16_t dt, len, pos;               /* ticks since the note before (taken-out notes' included); length (1/96 beat);
                                            its place in the bar */
    uint8_t brk;                         /* a break came before it */
    float sec;                           /* its ticks as seconds (the tempo then) */
} RcNote;

static uint32_t rc_flash_rec(int sec, uint32_t off)
{
    const uint8_t *b = plat_data(RC_BASE + (uint32_t)sec * 0x1000u + off);
    uint32_t r;
    if (!b)
        return 0xFFFFFFFFu;
    memcpy(&r, b, 4);
    return r;
}
static void rc_it_start(RcIt *it)
{
    memset(it, 0, sizeof *it);
    it->s = rc.nord ? 0 : (int8_t)rc.nord;
    it->off = rc.nord ? (uint16_t)RC_HDR : 0;
    it->beats = 4;
    it->bpm2 = 240;
    it->brk = 1;
}
/* the next record (0: none). Chunk headers skipped */
static int rc_rec(RcIt *it, uint32_t *r)
{
    for (;;) {
        if (it->s < rc.nord) {
            int sec = rc.ord[(int)it->s];
            if (it->off >= rc.end[sec]) {
                it->s++;
                it->off = it->s < rc.nord ? (uint16_t)RC_HDR : 0;
                continue;
            }
            *r = rc_flash_rec(sec, it->off);
            it->off += 4;
            if (RC_CODE(*r) == RC_MARK && RC_KIND(*r) == RK_CHUNK)
                continue;
            return 1;
        }
        if ((int)it->off >= rc.tn)
            return 0;
        *r = rc_tail[it->off++];
        return 1;
    }
}
static uint8_t rc_metric(const RcIt *it, uint16_t pos)   /* a note's place: a downbeat, on a beat, off it, unmetered */
{
    uint32_t bar = (uint32_t)it->beats * RC_TPB, q;
    if (!it->met || !bar)
        return 3u;
    q = pos % RC_TPB;
    if (q >= 48u && q < 144u)
        return 2u;                       /* (nearer the eighth between) */
    return ((pos + 48u) % bar) < RC_TPB ? 0u : 1u;
}
/* the next note (1), the end (0). Markers change the context; a session, a gap or a context mark a break */
static int rc_note(RcIt *it, RcNote *n)
{
    uint32_t r;
    while (rc_rec(it, &r)) {
        if (RC_CODE(r) == RC_MARK) {
            uint32_t p = RC_PAY(r);
            switch (RC_KIND(r)) {
            case RK_CTX:
                it->spo = (uint8_t)(p & 31u);
                it->met = (uint8_t)(p >> 5 & 1u);
                it->beats = (uint8_t)(p >> 6 & 15u);
                if (!it->beats)
                    it->beats = 4;
                if (p >> 22 & 1u) {      /* (a continuation: the place re-anchored, no break) */
                    it->pos_next = (uint16_t)((p >> 10 & 15u) * RC_TPB + (p >> 14 & 255u));
                    it->pos_set = 1;
                } else {
                    it->pos = (uint16_t)((p >> 10 & 15u) * RC_TPB + (p >> 14 & 255u));
                    it->brk = 1;
                    it->pdt = 0;
                    it->pos_set = 0;
                }
                break;
            case RK_TEMPO: it->bpm2 = (uint16_t)(p & 1023u); if (it->bpm2 < 40u) it->bpm2 = 40u; break;
            case RK_SESSION: it->nsess++; it->brk = 1; it->pdt = 0; break;
            case RK_GAP: it->brk = 1; it->pdt = 0; break;
            case RK_NOP: it->pdt = (uint16_t)(it->pdt + (p & 2047u)); break;
            default: break;
            }
            continue;
        }
        n->code = (uint8_t)RC_CODE(r);
        n->v5 = (uint8_t)RC_V5(r);
        n->dt = (uint16_t)(RC_DT(r) + it->pdt);
        n->len = (uint16_t)RC_LEN(r);
        n->spo = it->spo;
        n->brk = it->brk;
        if (it->pos_set) {
            it->pos = it->pos_next;
            it->pos_set = 0;
        } else if (!it->brk) {
            uint32_t bar = (uint32_t)it->beats * RC_TPB;
            it->pos = (uint16_t)(bar ? ((uint32_t)it->pos + n->dt) % bar : 0u);
        }
        n->pos = it->pos;
        n->m = rc_metric(it, it->pos);
        n->sec = it->brk ? 0.0f : (float)n->dt * (60.0f / RC_TPB) / ((float)it->bpm2 * 0.5f);
        it->brk = 0;
        it->pdt = 0;
        it->num++;
        return 1;
    }
    return 0;
}

/* ---- the ring at power-on ---- */
static int rc_erased(int sec, uint32_t from, uint32_t to)
{
    uint32_t o;
    for (o = from; o < to; o += 4)
        if (rc_flash_rec(sec, o) != 0xFFFFFFFFu)
            return 0;
    return 1;
}
static uint16_t rc_check(const uint32_t *r, int n)   /* a chunk's check: CRC-16 (CCITT) of its records, 15 bits */
{
    uint16_t c = 0xFFFFu;
    int i, b;
    for (i = 0; i < n * 4; i++) {
        c ^= (uint16_t)(((const uint8_t *)r)[i] << 8);
        for (b = 0; b < 8; b++)
            c = (uint16_t)(c & 0x8000u ? ((uint32_t)c << 1) ^ 0x1021u : (uint32_t)c << 1);
    }
    return (uint16_t)(c & 0x7FFFu);
}
static void rc_init(void)
{
    int s, i, j;
    memset(&rc, 0, sizeof rc);
    for (s = 0; s < RC_NSEC; s++) {
        uint32_t h0 = rc_flash_rec(s, 0), h1 = rc_flash_rec(s, 4), h2 = rc_flash_rec(s, 8);
        if (h0 == RC_MAGIC && h1 == ~h2) {
            uint32_t off = RC_HDR, buf[255];
            rc.seq[s] = h1;
            rc.open[s] = 1;
            while (off + 4u <= RC_END) {     /* the chunks: each checked; a broken one ends the sector (closed) */
                uint32_t r = rc_flash_rec(s, off), k, n;
                if (r == 0xFFFFFFFFu)
                    break;
                if (RC_CODE(r) != RC_MARK || RC_KIND(r) != RK_CHUNK) { rc.open[s] = 0; break; }
                n = RC_PAY(r) & 255u;
                if (!n || off + 4u + n * 4u > RC_END) { rc.open[s] = 0; break; }
                for (k = 0; k < n; k++)
                    buf[k] = rc_flash_rec(s, off + 4u + k * 4u);
                if (rc_check(buf, (int)n) != (RC_PAY(r) >> 8 & 0x7FFFu)) { rc.open[s] = 0; break; }
                off += 4u + n * 4u;
            }
            rc.end[s] = (uint16_t)off;
            if (rc.open[s] && !rc_erased(s, off, RC_END))
                rc.open[s] = 0;          /* (a write cut short past the last good chunk: nothing more goes there) */
            rc.ord[rc.nord++] = (uint8_t)s;
            if (h1 > rc.maxseq)
                rc.maxseq = h1;
        } else if (!rc_erased(s, 0, 0x1000u))
            rc.foreign = 1;              /* (not erased, not ours: another firmware's, LOOM-8's samples say) */
    }
    if (rc.foreign && rc.nord)
        rc.foreign = 0;                  /* (ours elsewhere: that sector one of ours an erase left half done, a power
                                            loss; taken and erased when its turn comes) */
    for (i = 1; i < rc.nord; i++)        /* oldest first */
        for (j = i; j > 0 && rc.seq[rc.ord[j - 1]] > rc.seq[rc.ord[j]]; j--) {
            uint8_t t = rc.ord[j];
            rc.ord[j] = rc.ord[j - 1];
            rc.ord[j - 1] = t;
        }
    {   RcIt it;
        RcNote n;
        rc_it_start(&it);
        while (rc_note(&it, &n))
            rc.notes++;
    }
    rc.ok = 1;
    rc_counted_mem = 0xFF;
}

/* ---- the tail: appending, saving ---- */
static void rc_push(uint32_t r)
{
    if (rc.tn >= RC_TAIL) {              /* (full before a quiet moment: the oldest unsaved go, back to a context, which
                                            becomes a break: what stays has its own context) */
        int i, cut = 64, k;
        for (i = 64; i < rc.tn; i++)
            if (RC_CODE(rc_tail[i]) == RC_MARK && RC_KIND(rc_tail[i]) == RK_CTX) {
                cut = i;
                break;
            }
        for (k = cut; k < rc.tn; k++)
            if (RC_CODE(rc_tail[k]) != RC_MARK)
                break;
            else if (RC_KIND(rc_tail[k]) == RK_CTX)
                rc_tail[k] &= ~(1u << 31);   /* (bit 22 of the payload: a break now) */
        for (i = 0; i < cut; i++)
            if (RC_CODE(rc_tail[i]) != RC_MARK && rc.notes)
                rc.notes--;
        rc_shift(rc_tail, rc_tail + cut, (size_t)(rc.tn - cut) * 4u);
        rc.tn -= cut;
        rc.tbase += (uint32_t)cut;
        if (rc.tn && RC_CODE(rc_tail[0]) != RC_MARK) {   /* (no context there: a gap, so nothing joins across;
                                                         the records' numbers kept) */
            for (k = rc.tn; k > 0; k--)
                rc_tail[k] = rc_tail[k - 1];
            rc_tail[0] = RC_MK(RK_GAP, 0);
            rc.tn++;
            rc.tbase--;
        }
    }
    rc_tail[rc.tn++] = r;
}
static int rc_sec_take(void)             /* a sector to write: an erased one, else the oldest (erased now) */
{
    int s, pick = -1, i;
    for (s = 0; s < RC_NSEC; s++) {
        int used = 0;
        for (i = 0; i < rc.nord; i++)
            if (rc.ord[i] == s)
                used = 1;
        if (!used) { pick = s; break; }
    }
    if (pick < 0) {
        if (!rc.nord)
            return -1;
        pick = rc.ord[0];
        {   RcIt it;                     /* (its notes go: counted out) */
            RcNote n;
            rc_it_start(&it);
            while (rc_note(&it, &n) && it.s == 0)
                rc.notes = rc.notes ? rc.notes - 1u : 0u;
        }
        rc_shift(rc.ord, rc.ord + 1, (size_t)(rc.nord - 1));
        rc.nord--;
    }
    if (!rc_erased(pick, 0, 0x1000u)) {
        if (plat_data_erase(RC_BASE + (uint32_t)pick * 0x1000u))
            return -1;
        rc.erases++;
    }
    {   uint32_t h[4];
        h[0] = RC_MAGIC;
        h[1] = ++rc.maxseq;
        h[2] = ~h[1];
        h[3] = 0xFFFFFFFFu;
        if (plat_data_write(RC_BASE + (uint32_t)pick * 0x1000u, h, 16u))
            return -1;
        rc.seq[pick] = h[1];
    }
    rc.end[pick] = RC_HDR;
    rc.open[pick] = 1;
    rc.ord[rc.nord++] = (uint8_t)pick;
    return pick;
}
/* the tail into flash, in chunks (a check each): main loop, the sound stopped (a write stops it a moment) */
static int rc_save(void)
{
    int done = 0;
    if (!rc.ok || rc.foreign || !rc.tn)
        return 0;
    while (done < rc.tn) {
        int sec = rc.nord ? rc.ord[rc.nord - 1] : -1, n;
        uint32_t room, hdr;
        if (sec < 0 || !rc.open[sec] || rc.end[sec] + 8u > RC_END) {
            sec = rc_sec_take();
            if (sec < 0)
                break;
        }
        room = (RC_END - rc.end[sec] - 4u) / 4u;
        n = rc.tn - done;
        if (n > 255)
            n = 255;
        if ((uint32_t)n > room)
            n = (int)room;
        hdr = RC_MK(RK_CHUNK, (uint32_t)n | (uint32_t)rc_check(rc_tail + done, n) << 8);
        if (plat_data_write(RC_BASE + (uint32_t)sec * 0x1000u + rc.end[sec], &hdr, 4u) ||
            plat_data_write(RC_BASE + (uint32_t)sec * 0x1000u + rc.end[sec] + 4u, rc_tail + done, (uint32_t)n * 4u)) {
            rc.open[sec] = 0;            /* (a refused write: that sector closed, the rest next time) */
            break;
        }
        rc.end[sec] = (uint16_t)(rc.end[sec] + 4u + (uint32_t)n * 4u);
        done += n;
    }
    if (done) {
        rc_shift(rc_tail, rc_tail + done, (size_t)(rc.tn - done) * 4u);
        rc.tn -= done;
        rc.tbase += (uint32_t)done;
        rc.saves++;
        rc_counted_mem = 0xFF;           /* (the window's place moved: counted again) */
    }
    return done;
}
static uint32_t rc_unsaved(void)         /* notes not yet in flash */
{
    int i;
    uint32_t n = 0;
    for (i = 0; i < rc.tn; i++)
        if (RC_CODE(rc_tail[i]) != RC_MARK)
            n++;
    return n;
}
static void rc_forget(void)              /* everything erased: the history, another firmware's data */
{
    int s;
    for (s = 0; s < RC_NSEC; s++)
        if (!rc_erased(s, 0, 0x1000u)) {
            plat_data_erase(RC_BASE + (uint32_t)s * 0x1000u);
            rc.erases++;
        }
    {   uint32_t e = rc.erases, sv = rc.saves;
        memset(&rc, 0, sizeof rc);
        rc.erases = e;
        rc.saves = sv;
    }
    rc.ok = 1;
    memset(rc_cnt, 0, sizeof rc_cnt);
    memset(rc_sym, 0, sizeof rc_sym);
    rc_counted_mem = 0xFF;               /* (counted again when Recall next plays) */
}

/* ---- listening ---- */
static struct {
    uint8_t started;                     /* a session marked */
    uint8_t have;                        /* a note before (the ticks run on from it) */
    uint8_t spo, met, beats;
    uint16_t bpm2;
    uint32_t t;                          /* the last note's onset (ticks: the transport's, or the clock's while stopped) */
    uint32_t ms;                         /* ... as plat_ms */
    uint32_t bar0;                       /* the transport's ticks a bar (its last) */
    uint32_t pend[MAX_NODES];            /* each node's note being held: its record's number + 1 (0: none) */
    uint32_t pend_t[MAX_NODES], pend_ms[MAX_NODES];
    uint8_t pend_v[MAX_NODES];
    uint32_t lastn;                      /* the last note's record number + 1 */
    uint8_t last_code, last_node;
    uint32_t last_on_ms, last_off_ms, last_dt;
    uint8_t last_off;                    /* the last note already let go */
    float vavg;                          /* recent touch */
    uint32_t sw_ms;                      /* a stopped clock: plat_ms of its last tick count */
    uint32_t sw_t;
    uint32_t input_ms;                   /* the last key or MIDI note, either way */
    uint32_t since_ctx;                  /* notes since the last context */
} rl PLAT_POOL;
static volatile uint32_t rc_hand_k PLAT_POOL, rc_hand_m PLAT_POOL;   /* nodes held by the keys (main loop), by MIDI in (audio) */

static int rc_holds(int node);
static void rc_learn_off(int node);
static void rc_key_off(int node)         /* (main loop) a key's note let go: learned; sent unless Recall holds it too */
{
    if (node < 0 || node >= MAX_NODES)
        return;
    rc_learn_off(node);
    rc_hand_k &= ~(1u << node);
    if (!rc_holds(node))
        cmd(C_NOTE, 0, (uint32_t)node, 0.0f, 0);
}
static uint32_t rc_now_ticks(int *met, uint32_t *posbar, uint32_t *bar)
{
    float beats = S.meter.beats > 0.5f ? S.meter.beats : 4.0f;
    uint32_t b = (uint32_t)(beats * (float)RC_TPB + 0.5f);
    *bar = b;
    if (S.transport) {
        *met = 1;
        *posbar = (uint32_t)(S.meter.tau * (float)b);
        if (*posbar >= b)
            *posbar = b - 1u;
        return S.meter.bar * b + *posbar;
    }
    {   uint32_t ms = plat_ms();         /* (stopped: the tempo's ticks from the clock) */
        float bpm = tempo_now(&S);
        rl.sw_t += (uint32_t)((float)(ms - rl.sw_ms) * bpm * (float)RC_TPB / 60000.0f);
        rl.sw_ms = ms;
        *met = 0;
        *posbar = 0;
        return rl.sw_t;
    }
}
static int rc_learning(void);
static void rc_kill(uint32_t num1)       /* a note taken out (its record number + 1): its ticks kept */
{
    int i;
    uint32_t r;
    if (!num1 || num1 - 1u < rc.tbase)
        return;
    i = (int)(num1 - 1u - rc.tbase);
    if (i >= rc.tn)
        return;
    r = rc_tail[i];
    if (RC_CODE(r) == RC_MARK)
        return;
    rc_tail[i] = RC_MK(RK_NOP, RC_DT(r));
    if (rc.notes)
        rc.notes--;
}
static void rc_learn_on(int node, uint32_t vel)
{
    int rank = -1, k, met;
    uint32_t posbar, bar, t, now = plat_ms(), code, dt, v5;
    rl.input_ms = now;
    if (!rc_learning() || node < 0 || node >= MAX_NODES)
        return;
    for (k = 0; k < n_order; k++)
        if (order[k] == node) { rank = k; break; }
    if (rank < 0)
        return;
    if (rc_spo) {
        uint32_t oct = (uint32_t)rank / (uint32_t)rc_spo;
        code = oct * 12u + (uint32_t)rank % (uint32_t)rc_spo;
        if (oct > 4u)
            return;
    } else
        code = (uint32_t)rank;
    if (code > 62u)
        return;
    t = rc_now_ticks(&met, &posbar, &bar);
    if (rl.lastn && rl.last_node == (uint8_t)node && now - rl.last_on_ms < 30u)
        return;                          /* (a doubled key: once) */
    v5 = vel > 124u ? 31u : vel / 4u;
    if (!rl.started) {
        rc_push(RC_MK(RK_SESSION, 0));
        rl.started = 1;
        rl.have = 0;
    }
    /* a quick correction: the note before held under 80 ms, let go, and this one its scale neighbour at once: that note
       out, this one in its place */
    if (rl.have && rl.last_off && rl.last_off_ms - rl.last_on_ms < 80u && now - rl.last_off_ms < 60u &&
        (code == rl.last_code + 1u || code + 1u == rl.last_code ||
         (rc_spo && (code % 12u == 0u) && rl.last_code == code - 12u + (uint32_t)rc_spo - 1u) ||
         (rc_spo && (rl.last_code % 12u == 0u) && code == rl.last_code - 12u + (uint32_t)rc_spo - 1u))) {
        rc_kill(rl.lastn);
    }
    dt = rl.have ? t - rl.t : 0u;
    if (rl.have && rl.since_ctx >= 256u && dt <= RC_DTMAX && dt <= 2u * bar && t >= rl.t && met == (int)rl.met &&
        rc_spo == (int)rl.spo && bar == rl.bar0) {   /* (a continuation context: the RAM can go back to it) */
        uint32_t beat = posbar / RC_TPB, tick = posbar % RC_TPB;
        rc_push(RC_MK(RK_CTX, (uint32_t)rc_spo | (uint32_t)met << 5 | (bar / RC_TPB & 15u) << 6 | (beat & 15u) << 10 |
                              (tick & 255u) << 14 | 1u << 22));
        rl.since_ctx = 0;
    }
    if (!rl.have || met != (int)rl.met || rc_spo != (int)rl.spo || bar != rl.bar0 || t < rl.t ||
        dt > RC_DTMAX || dt > 2u * bar) {   /* a context: the first note, a new scale size or meter, the transport
                                               started or stopped or restarted, a rest of two bars or more */
        uint32_t beat = posbar / RC_TPB, tick = posbar % RC_TPB, bpm2 = (uint32_t)(tempo_now(&S) * 2.0f + 0.5f);
        if (rl.have)
            rc_push(RC_MK(RK_GAP, 0));
        if (bpm2 > 1023u)
            bpm2 = 1023u;
        if (bpm2 != rl.bpm2) {
            rc_push(RC_MK(RK_TEMPO, bpm2));
            rl.bpm2 = (uint16_t)bpm2;
        }
        rc_push(RC_MK(RK_CTX, (uint32_t)rc_spo | (uint32_t)met << 5 | (bar / RC_TPB & 15u) << 6 | (beat & 15u) << 10 |
                              (tick & 255u) << 14));
        rl.met = (uint8_t)met;
        rl.spo = (uint8_t)rc_spo;
        rl.bar0 = bar;
        rl.since_ctx = 0;
        dt = 0;
    } else {
        uint32_t bpm2 = (uint32_t)(tempo_now(&S) * 2.0f + 0.5f);
        if (bpm2 > 1023u)
            bpm2 = 1023u;
        if (bpm2 + 2u < rl.bpm2 || bpm2 > rl.bpm2 + 2u) {   /* (a tempo moved more than a BPM: kept, for Memory's time) */
            rc_push(RC_MK(RK_TEMPO, bpm2));
            rl.bpm2 = (uint16_t)bpm2;
        }
    }
    rc_push(RC_NOTE(code, v5, dt, 1u));
    rc.notes++;
    rl.since_ctx++;
    rl.have = 1;
    rl.t = t;
    rl.lastn = rc.tbase + (uint32_t)rc.tn;
    rl.last_code = (uint8_t)code;
    rl.last_node = (uint8_t)node;
    rl.last_on_ms = now;
    rl.last_off = 0;
    rl.last_dt = dt;
    rl.pend[node] = rl.lastn;
    rl.pend_t[node] = t;
    rl.pend_ms[node] = now;
    rl.pend_v[node] = (uint8_t)vel;
    rl.vavg += ((float)vel - rl.vavg) * 0.1f;
}
static void rc_learn_off(int node)
{
    int met, i;
    uint32_t posbar, bar, t, now = plat_ms(), len, num1;
    rl.input_ms = now;
    if (node < 0 || node >= MAX_NODES || !(num1 = rl.pend[node]))
        return;
    rl.pend[node] = 0;
    if (num1 == rl.lastn) {
        rl.last_off = 1;
        rl.last_off_ms = now;
    }
    if (now - rl.pend_ms[node] < 25u && (float)rl.pend_v[node] < rl.vavg * 0.33f) {
        rc_kill(num1);                   /* (a slip: brushed, short and soft) */
        return;
    }
    t = rc_now_ticks(&met, &posbar, &bar);
    len = t > rl.pend_t[node] ? (t - rl.pend_t[node]) / 2u : 1u;
    if (len < 1u)
        len = 1u;
    if (len > 1023u)
        len = 1023u;
    if (num1 - 1u < rc.tbase || (i = (int)(num1 - 1u - rc.tbase)) >= rc.tn)
        return;                          /* (gone from the tail: dropped, full) */
    if (RC_CODE(rc_tail[i]) != RC_MARK)
        rc_tail[i] = (rc_tail[i] & 0x003FFFFFu) | len << 22;
}

/* MIDI in's notes, from the audio interrupt: a queue to the main loop (one writer, one reader) */
static volatile uint32_t rc_mq[32] PLAT_POOL;
static volatile uint8_t rc_mq_w PLAT_POOL, rc_mq_r PLAT_POOL;
static void rc_midi_note(int node, uint32_t vel, int on)   /* (audio interrupt) */
{
    uint8_t w = rc_mq_w;
    if (node < 0 || node >= MAX_NODES)
        return;
    if (on)
        rc_hand_m |= 1u << node;
    else
        rc_hand_m &= ~(1u << node);
    if ((uint8_t)(w - rc_mq_r) >= 32u)
        return;
    rc_mq[w & 31u] = (uint32_t)node | vel << 8 | (uint32_t)(on != 0) << 16;
    __asm__ volatile("" ::: "memory");
    rc_mq_w = (uint8_t)(w + 1u);
}

/* ---- the model ---- */
static uint32_t rc_hash4(const uint8_t *s, uint8_t spo)   /* a 4-note fragment's slot in the counts */
{
    uint32_t h = 2166136261u ^ spo;
    int i;
    for (i = 0; i < 4; i++)
        h = (h ^ s[i]) * 16777619u;
    return (h ^ h >> 15) & (RC_CNT - 1u);
}
static uint8_t rc_symb(const RcNote *n) { return (uint8_t)(n->code | n->m << 6); }
static uint32_t rc_win_n PLAT_POOL;                /* the notes counted (the Memory window) */
static RcIt rc_wstart PLAT_POOL;                   /* the window's first note */
static uint32_t rc_counted_at PLAT_POOL;           /* rc.notes when counted */
/* the counts over the Memory window: the window found by playing time (a rest's ticks not in it), then each fragment of
   4 notes in a row (no break among them) counted. When Recall starts, and when Memory changes while it plays */
static void rc_recount(void)
{
    static const float WIN[4] = {300.0f, 1800.0f, 0.0f, 0.0f};
    RcIt it, at;
    RcNote n;
    float total = 0.0f, from;
    uint8_t s4[4];
    int k4 = 0;
    uint8_t spo4 = 0;
    uint32_t sess = 0, i = 0;
    memset(rc_cnt, 0, sizeof rc_cnt);
    memset(rc_sym, 0, sizeof rc_sym);
    rc_win_n = 0;
    rc_it_start(&it);
    {   /* first pass: the playing time, and where the last session began (its first note) */
        uint16_t ns = 0;
        while (rc_note(&it, &n)) {
            total += n.sec;
            if (it.nsess != ns) {
                ns = it.nsess;
                sess = it.num;           /* (this note's number + 1: the session's first) */
            }
        }
    }
    from = RC_MEM < 2u ? total - WIN[RC_MEM] : 0.0f;
    rc_it_start(&it);
    {   /* (the session: notes before its marker skipped) */
        float t = 0.0f;
        at = it;
        while (1) {
            RcIt keep = it;
            if (!rc_note(&it, &n))
                break;
            t += n.sec;
            if ((RC_MEM == 2u && it.num >= sess) || (RC_MEM < 2u && t >= from) || RC_MEM == 3u) {
                at = keep;
                break;
            }
        }
        if (RC_MEM == 2u && !sess)
            rc_it_start(&at);
    }
    rc_wstart = at;
    it = at;
    while (rc_note(&it, &n)) {
        if (n.brk || n.spo != spo4) {
            k4 = 0;
            spo4 = n.spo;
        }
        if (k4 == 4) {
            rc_shift(s4, s4 + 1, 3);
            k4 = 3;
        }
        s4[k4++] = rc_symb(&n);
        if (rc_sym[s4[k4 - 1]] < 65535u)
            rc_sym[s4[k4 - 1]]++;
        rc_win_n++;
        if (k4 == 4) {
            uint32_t h = rc_hash4(s4, spo4);
            if (rc_cnt[h] < 255u)
                rc_cnt[h]++;
        }
        i++;
    }
    rc_counted_at = rc.notes;
    rc_counted_mem = RC_MEM;
}
static float rc_lnfact(float c)          /* ln c! (Stirling) */
{
    if (c < 2.0f)
        return 0.0f;
    return c * fm_log2f(c) * 0.693147f - c + 0.5f * fm_log2f(6.283185f * c) * 0.693147f + 1.0f / (12.0f * c);
}
/* a fragment's surprise: -log10 P(X >= its count), X Poisson with the count chance gives (N - 3 times its notes'
   frequencies): a phrase repeated more than its notes' commonness explains */
static float rc_score(const uint8_t *s4, uint8_t spo)
{
    float c = (float)rc_cnt[rc_hash4(s4, spo)], lam, lnp;
    int i;
    if (c < 2.0f || rc_win_n < 8u)
        return 0.0f;
    lam = (float)(rc_win_n - 3u);
    for (i = 0; i < 4; i++)
        lam *= (float)rc_sym[s4[i]] / (float)rc_win_n;
    if (lam < 1e-6f)
        lam = 1e-6f;
    if (c <= lam)
        return 0.0f;
    lnp = -lam + c * fm_log2f(lam) * 0.693147f - rc_lnfact(c);
    if (lam < c + 1.0f)
        lnp -= fm_log2f(1.0f - lam / (c + 1.0f)) * 0.693147f;
    return lnp < 0.0f ? -lnp * 0.434294f : 0.0f;
}

/* ---- playing ---- */
/* the queue to the audio interrupt: each note's beat (the transport's), its end, its node, velocity (one writer, one
   reader) */
typedef struct { float on, off; int8_t node; uint8_t vel; } RcEv;
static RcEv rc_q[16] PLAT_POOL;
static volatile uint8_t rc_qw PLAT_POOL, rc_qr PLAT_POOL;
static volatile uint8_t rc_flush PLAT_POOL;        /* main loop: let everything go; audio: done (2) */
static volatile uint32_t rc_held PLAT_POOL;        /* nodes Recall holds (audio) */
static float rc_off_t[MAX_NODES] PLAT_POOL;
static volatile uint8_t rc_restart PLAT_POOL;      /* audio: the transport's beat went back (a load, a roll): a new phrase */
static float rc_lastb PLAT_POOL;
static volatile float rc_out_pk PLAT_POOL;         /* the output's peak, let down (audio) */

static int rc_holds(int node) { return node >= 0 && node < MAX_NODES && (rc_held >> node & 1u); }
static float rc_beat_now(void) { return ((float)S.meter.bar + S.meter.tau) * (S.meter.beats > 0.5f ? S.meter.beats : 4.0f); }
static void rc_mo_push(int node, int vel, int on)
{
    uint8_t w = rc_mo_w;
    if ((uint8_t)(w - rc_mo_r) >= 32u)
        return;
    rc_mo[w & 31u] = (uint32_t)node | (uint32_t)vel << 8 | (uint32_t)on << 16;
    __asm__ volatile("" ::: "memory");
    rc_mo_w = (uint8_t)(w + 1u);
}
static void rc_let_go(int node)          /* (audio) Recall's hold on a node ends; the note too unless a hand holds it */
{
    uint32_t bit = 1u << node;
    rc_held &= ~bit;
    if (!((rc_hand_k | rc_hand_m) & bit))
        synth_recall_note(&S, node, 0.0f, 0);
    rc_mo_push(node, 0, 0);
}
static void rc_audio(void)               /* the audio interrupt, each block: Recall's notes at their beat */
{
    float b;
    int i;
    if (rc_flush == 1) {
        for (i = 0; i < MAX_NODES; i++)
            if (rc_held >> i & 1u)
                rc_let_go(i);
        rc_qr = rc_qw;
        rc_flush = 2;
        return;
    }
    b = rc_beat_now();
    if (!rc_held && rc_qr == rc_qw) {
        rc_lastb = b;                    /* (idle: the beat followed, so a later start is not taken for a jump back) */
        return;
    }
    if (!S.transport || b < rc_lastb - 0.25f) {   /* (stopped, or the beat went back: all let go, a new phrase) */
        for (i = 0; i < MAX_NODES; i++)
            if (rc_held >> i & 1u)
                rc_let_go(i);
        rc_qr = rc_qw;
        rc_restart = 1;
        rc_lastb = b;
        return;
    }
    rc_lastb = b;
    while (rc_qr != rc_qw && rc_q[rc_qr & 15u].on <= b) {
        const RcEv *e = &rc_q[rc_qr & 15u];
        if (e->node >= 0 && e->node < S.eng.n_nodes) {
            synth_recall_note(&S, e->node, (float)e->vel * (1.0f / 127.0f), 1);
            rc_held |= 1u << e->node;
            rc_off_t[(int)e->node] = e->off;
            rc_mo_push(e->node, e->vel, 1);
        }
        __asm__ volatile("" ::: "memory");
        rc_qr++;
    }
    for (i = 0; i < MAX_NODES; i++)
        if ((rc_held >> i & 1u) && b >= rc_off_t[i])
            rc_let_go(i);
}

/* the player (main loop): the model's next note into the queue, up to two beats ahead */
static struct {
    uint8_t on;                          /* the switch (the player's); not kept */
    uint8_t walk;                        /* the Infinite walk wants it (glo.h) */
    uint8_t manual;                      /* the player switched it while the walk ran: the walk's ignored till it ends */
    uint8_t playing;                     /* sounding: on (or the walk), the transport running */
    uint8_t started;                     /* its first phrase placed */
    int8_t free_walk;                    /* the walk's share of Freedom */
    RcIt it;                             /* the history after the note last played */
    uint8_t ctx[8], cspo;                /* the last symbols played (newest last), their scale size */
    int nctx;
    float t;                             /* the last note's beat (unquantized) */
    float tend;                          /* its end */
    uint32_t rng;
    uint32_t played, jumps, phrases;     /* (the tests) */
    uint8_t hist[64];                    /* the last symbols played (the tests: each stretch found in the history) */
    uint8_t hist_spo[64];
    uint32_t nhist;
} rp PLAT_POOL;
static int rc_is_on(void) { return rp.manual || !glo_walk_running() ? rp.on : (rp.on || rp.walk); }
static uint32_t rc_rand(void) { rp.rng = rp.rng * 1664525u + 1013904223u; return rp.rng >> 8; }
static float rc_frand(void) { return (float)rc_rand() * (1.0f / 16777216.0f); }
static int rc_freedom(void) { int f = (int)RC_FREE + rp.free_walk; return f < 0 ? 0 : f > 100 ? 100 : f; }
static int rc_ctxn(void) { return 6 - (rc_freedom() * 4 + 50) / 100; }   /* (Freedom 0: 6 notes; 100: 2) */
static float rc_jumpq(void) { return 0.03f + 0.57f * (float)rc_freedom() * 0.01f; }
static int rc_learning(void)
{
    if (!RC_LEARN || rp.playing || S.keys_to == 3u)
        return 0;
    if (ui_func(0) == GEN_PERC && ui_func(1) == GEN_PERC)
        return 0;                        /* (the keys play the drums: nothing to learn) */
    return 1;
}
/* a note's weight: its strongest fragment's surprise over 3 (1 in 1,000: settled), 0.05 at least, a little more for
   newer notes. sym[0 .. n): the run around it, the note at sym[j] */
static float rc_weight(const uint8_t *sym, int n, int j, uint8_t spo, float age)
{
    float w = 0.0f, sc;
    int a;
    for (a = j - 3; a <= j; a++)         /* (the fragments it is in) */
        if (a >= 0 && a + 4 <= n) {
            sc = rc_score(sym + a, spo);
            if (sc > w)
                w = sc;
        }
    w = w / 3.0f;
    w = w < 0.05f ? 0.05f : w > 1.0f ? 1.0f : w;
    return w * (0.6f + 0.4f * age);
}
/* a scan of the window, a slice a pass (the main loop keeps the keys and the screen going): the phrase starts
   (want_start: the first note after a break), or the notes whose C notes before are the last C played (the same notes,
   at the same place in the beat, the same scale size); one picked, by weight (best: the heaviest). A note is weighed once
   the 3 after it are in (its fragments complete), or at a break */
#define RC_SLICE 1024
static struct {
    uint8_t active, want_start, best, found, spo;
    int have, k, c;
    uint32_t idx;
    float sum, bw;
    RcIt it, after;
    RcNote out;
    struct { uint8_t c; RcNote n; RcIt a; } pd[4];
    uint8_t s7[7];
} rs PLAT_POOL;
static void rc_scan_start(int want_start, int best)
{
    memset(&rs, 0, sizeof rs);
    rs.active = 1;
    rs.want_start = (uint8_t)want_start;
    rs.best = (uint8_t)best;
    rs.c = rc_ctxn();
    rs.bw = -1.0f;
    rs.it = rc_wstart;
}
static void rc_scan_sel(float w, const RcNote *n, const RcIt *a)
{
    if (rs.best ? w > rs.bw : (rs.sum += w, rc_frand() * rs.sum < w)) {
        rs.bw = w;
        rs.out = *n;
        rs.after = *a;
        rs.found = 1;
    }
}
static int rc_scan(void)                 /* a slice: 1 when the scan is done (rs.found: a pick in rs.out, rs.after) */
{
    RcNote n;
    int i, left = RC_SLICE;
    uint32_t total = rc_win_n ? rc_win_n : 1u;
    if (!rs.want_start && rs.c > rp.nctx) {
        rs.active = 0;
        return 1;
    }
    while (left-- > 0) {
        int more = rc_note(&rs.it, &n), is;
        if (!more || n.brk || n.spo != rs.spo) {
            for (i = rs.k - 3 > 0 ? rs.k - 3 : 0; i < rs.k; i++)   /* (those still waiting: weighed on what there is) */
                if (rs.pd[i & 3].c)
                    rc_scan_sel(rc_weight(rs.s7, rs.have, rs.have - (rs.k - i), rs.spo, (float)rs.idx / (float)total),
                                &rs.pd[i & 3].n, &rs.pd[i & 3].a);
            memset(rs.pd, 0, sizeof rs.pd);
            if (!more) {
                rs.active = 0;
                return 1;
            }
            rs.have = 0;
            rs.k = 0;
            rs.spo = n.spo;
        }
        rs.idx++;
        if (rs.have == 7) {
            rc_shift(rs.s7, rs.s7 + 1, 6);
            rs.have = 6;
        }
        rs.s7[rs.have++] = rc_symb(&n);
        if (rs.k >= 3 && rs.pd[(rs.k - 3) & 3].c) {   /* (the note 3 back: its fragments complete now) */
            rc_scan_sel(rc_weight(rs.s7, rs.have, rs.have - 4, rs.spo, (float)rs.idx / (float)total),
                        &rs.pd[(rs.k - 3) & 3].n, &rs.pd[(rs.k - 3) & 3].a);
            rs.pd[(rs.k - 3) & 3].c = 0;
        }
        if (rs.want_start)
            is = rs.k == 0;
        else {
            is = n.spo == rp.cspo && rs.k >= rs.c;
            for (i = 0; is && i < rs.c; i++)
                if (rs.s7[rs.have - 2 - i] != rp.ctx[rp.nctx - 1 - i])
                    is = 0;
        }
        rs.pd[rs.k & 3].c = (uint8_t)is;
        if (is) {
            rs.pd[rs.k & 3].n = n;
            rs.pd[rs.k & 3].a = rs.it;
        }
        rs.k++;
    }
    return 0;
}

static int rc_node_of(const RcNote *n)   /* a note's node in this patch: its octave kept, its step scaled to the scale */
{
    int rank;
    if (n->spo) {
        int oct = n->code / 12, st = n->code % 12;
        if (rc_spo) {
            int st2 = (st * rc_spo * 2 + n->spo) / (2 * n->spo);
            if (st2 >= rc_spo) {
                st2 -= rc_spo;
                oct++;
            }
            rank = oct * rc_spo + st2;
            while (rank >= n_order && rank >= rc_spo)
                rank -= rc_spo;          /* (past the top: an octave down) */
        } else
            rank = oct * n->spo + st;    /* (into a scale with no octaves: the rank it had) */
    } else
        rank = n->code;
    if (rank < 0 || rank >= n_order)
        return -1;
    return order[rank];
}
#ifdef PLAT_HOST
static uint8_t rp_hbrk[64], rp_hc[64];   /* (the tests: a phrase began at that note; the context it was chosen with) */
#endif
static void rc_emit(const RcNote *n, float t)   /* a note into the queue at beat t (Quantize: snapped there) */
{
    static const float G[5] = {0.0f, 0.25f, 0.5f, 1.0f / 3.0f, 1.0f};
    float g = G[RC_QUANT % 5u], tq = t, len = (float)n->len * (1.0f / 96.0f);
    RcEv *e;
    int node = rc_node_of(n);
    if (g > 0.0f)
        tq = (float)(int)(t / g + 0.5f) * g;
    if (len < 0.05f)
        len = 0.05f;
    e = &rc_q[rc_qw & 15u];
    e->on = tq;
    e->off = tq + len;
    e->node = (int8_t)node;
    e->vel = (uint8_t)vel_of((uint32_t)n->v5 * 4u + 2u);
    __asm__ volatile("" ::: "memory");
    rc_qw++;
    if (rp.nctx == 8) {
        rc_shift(rp.ctx, rp.ctx + 1, 7);
        rp.nctx = 7;
    }
    rp.ctx[rp.nctx++] = rc_symb(n);
    rp.cspo = n->spo;
    rp.hist[rp.nhist & 63u] = rc_symb(n);
#ifdef PLAT_HOST
    rp_hbrk[rp.nhist & 63u] = rp.nctx == 1;
    rp_hc[rp.nhist & 63u] = (uint8_t)rc_ctxn();
#endif
    rp.hist_spo[rp.nhist & 63u] = n->spo;
    rp.nhist++;
    rp.played++;
    rp.t = t;
    rp.tend = t + len;
}
static float rc_bar_beats(void) { return S.meter.beats > 0.5f ? S.meter.beats : 4.0f; }
/* a phrase's first note: at the next bar after `after` (and half a beat's breath), at its own place in its bar */
static float rc_place(const RcNote *n, float after)
{
    float bb = rc_bar_beats(), t = ((float)(int)((after + 0.5f) / bb) + 1.0f) * bb;
    if (n->m != 3u)
        t += (float)(n->pos % (uint32_t)(bb * (float)RC_TPB + 0.5f)) * (1.0f / RC_TPB);
    return t;
}
/* what the player waits on: nothing, a jump's scan, a phrase start's scan (the first: the heaviest) */
enum { RP_NEXT, RP_JUMP, RP_PHRASE, RP_FIRST };
static uint8_t rp_wait PLAT_POOL;
static void rc_play_tick(void)           /* main loop: Recall's notes, up to two beats ahead */
{
    int want = S.transport && rc_is_on() && rc.notes >= 4u;
    float b = rc_beat_now();
    if (!glo_walk_running())
        rp.manual = rp.walk = 0;         /* (the walk over: the player's switch alone) */
    if (rc_restart) {
        rc_restart = 0;
        rp.started = 0;
        rp_wait = RP_NEXT;
        rs.active = 0;
    }
    if (rc_flush == 2)
        rc_flush = 0;
    if (!want) {
        if (rp.playing) {
            rp.playing = 0;
            rc_flush = 1;
            rp_wait = RP_NEXT;
            rs.active = 0;
        }
        return;
    }
    if (rc_flush)
        return;                          /* (the audio letting go: next pass) */
    if (!rp.playing) {
        rp.playing = 1;
        rp.started = 0;
        rp_wait = RP_NEXT;
        if (!rp.rng)
            rp.rng = plat_ms() | 1u;
    }
    if (rc_counted_mem != RC_MEM || (!rp.started && rc_counted_at != rc.notes && !rs.active))
        rc_recount();
    while ((uint8_t)(rc_qw - rc_qr) < 12u) {
        RcNote n;
        float t;
        if (rp_wait != RP_NEXT) {        /* a scan going on: a slice */
            if (!rc_scan())
                return;
            if (!rs.found) {
                if (rp_wait == RP_JUMP) { /* (no match: on through the history) */
                    rp_wait = RP_NEXT;
                    goto natural;
                }
                rp_wait = RP_NEXT;       /* (no phrase to start: nothing to play) */
                return;
            }
            n = rs.out;
            rp.it = rs.after;
            if (rp_wait == RP_JUMP) {
                rp.jumps++;
                t = rp.t + (float)n.dt * (1.0f / RC_TPB);
            } else {
                rp.nctx = 0;
                t = rc_place(&n, rp_wait == RP_FIRST ? b : rp.tend);
                rp.started = 1;
                rp.phrases++;
            }
            rp_wait = RP_NEXT;
            rc_emit(&n, t);
            continue;
        }
        if (!rp.started) {               /* the first phrase: the strongest start in the window */
            rc_scan_start(1, 1);
            rp_wait = RP_FIRST;
            continue;
        }
        if (rp.t > b + 2.0f)
            break;
        if (rp.nctx >= rc_ctxn() && rc_frand() < rc_jumpq()) {
            rc_scan_start(0, 0);
            rp_wait = RP_JUMP;
            continue;
        }
natural:
        if (rc_note(&rp.it, &n) && !n.brk) {
            t = rp.t + (float)n.dt * (1.0f / RC_TPB);
            rc_emit(&n, t);
        } else {                         /* a phrase ends: another begins, picked by weight, at a bar */
            rc_scan_start(1, 0);
            rp_wait = RP_PHRASE;
        }
    }
}
static void rc_switch(int on)            /* Recall on or off: the player's (the performance key, the SEL tab) */
{
    if (glo_walk_running())
        rp.manual = 1;                   /* (while the walk runs: the player's word holds till it ends) */
    rp.on = (uint8_t)(on != 0);
    if (rp.on && !S.transport)
        cmd(C_TRANSPORT, 1, 0, 0.0f, 0);   /* (stopped: the transport starts with it) */
}

/* ---- saving at a quiet moment ---- */
static void rc_save_tick(void)
{
    uint32_t now = plat_ms(), idle, need;
    int full;
    if (!rc.ok || !RC_KEEP || rc.foreign || !rc.tn)
        return;
    if (S.transport || rp.playing || rc_held || rc_hand_k || rc_hand_m || ui_keys_down() || rc_out_pk > 8000.0f ||
        S.build_req || pbuf_busy)
        return;
    full = rc.tn > RC_TAIL * 3 / 4;
    idle = now - rl.input_ms;
    need = full ? 1000u : 5000u;
    if (idle < need)
        return;
    if (!full && rc_unsaved() < 64u)
        return;
    if (!full && rc.last_save && now - rc.last_save < 300000u)
        return;
    rc_save();
    rc.last_save = now ? now : 1u;
}
static int rc_save_now(void)             /* SAVE on a Recall tab: now, if the sound is stopped */
{
    if (S.transport || rp.playing)
        return -1;
    if (!rc.tn)
        return 0;
    return rc_save() > 0 ? 1 : -2;
}

static void rc_tick(void)                /* every pass of the main loop */
{
    while (rc_mq_r != rc_mq_w) {         /* MIDI in's notes: learned as the keys' */
        uint32_t e = rc_mq[rc_mq_r & 31u];
        rc_mq_r++;
        if (e >> 16 & 1u)
            rc_learn_on((int)(e & 255u), e >> 8 & 127u);
        else
            rc_learn_off((int)(e & 255u));
    }
    if (rc.forget_arm && plat_ms() - rc.forget_t > 6000u)
        rc.forget_arm = 0;
    rc_play_tick();
    rc_save_tick();
}

static void rc_start(void)               /* power-on: a new session, nothing held or playing; the history read */
{
    memset(&rl, 0, sizeof rl);
    memset(&rp, 0, sizeof rp);
    memset(&rs, 0, sizeof rs);
    rc_qr = rc_qw;
    rc_held = 0;
    rc_flush = 0;
    rc_restart = 0;
    rc_hand_k = rc_hand_m = 0;
    rp_wait = RP_NEXT;
    rc_init();
}

#ifdef PLAT_HOST
/* (the tests) every stretch of C + 1 notes Recall played, within a phrase, found among the history's runs */
static int rc_found(const uint8_t *seq, const uint8_t *spo, int L)
{
    RcIt it;
    RcNote n;
    uint8_t w[8];
    int have = 0, i;
    uint8_t ws = 0;
    rc_it_start(&it);
    while (rc_note(&it, &n)) {
        if (n.brk || n.spo != ws) {
            have = 0;
            ws = n.spo;
        }
        if (have == L) {
            rc_shift(w, w + 1, (size_t)(L - 1));
            have = L - 1;
        }
        w[have++] = rc_symb(&n);
        if (have == L && ws == spo[0]) {
            for (i = 0; i < L && w[i] == seq[i]; i++)
                ;
            if (i == L)
                return 1;
        }
    }
    return 0;
}
static int rc_expect(const char *w, int *got)
{
    if (!strcmp(w, "notes")) *got = (int)rc.notes;
    else if (!strcmp(w, "unsaved")) *got = (int)rc_unsaved();
    else if (!strcmp(w, "unsaved_ge")) *got = rc_unsaved() >= 64u;
    else if (!strcmp(w, "tail")) *got = rc.tn;
    else if (!strncmp(w, "tail_le_", 8)) *got = rc.tn <= atoi(w + 8);
    else if (!strcmp(w, "saves")) *got = (int)rc.saves;
    else if (!strcmp(w, "erases")) *got = (int)rc.erases;
    else if (!strcmp(w, "sectors")) *got = rc.nord;
    else if (!strcmp(w, "foreign")) *got = rc.foreign;
    else if (!strcmp(w, "spo")) *got = rc_spo;
    else if (!strcmp(w, "on")) *got = rc_is_on();
    else if (!strcmp(w, "playing")) *got = rp.playing;
    else if (!strcmp(w, "learning")) *got = rc_learning();
    else if (!strcmp(w, "held")) *got = (int)rc_held;
    else if (!strcmp(w, "played_any")) *got = rp.played > 4u;
    else if (!strcmp(w, "phrases_any")) *got = rp.phrases > 0u;
    else if (!strcmp(w, "jumps_any")) *got = rp.jumps > 0u;
    else if (!strcmp(w, "mo_any")) *got = rc_mo_ons > 0u;
    else if (!strcmp(w, "win")) *got = (int)rc_win_n;
    else if (!strncmp(w, "win_ge_", 7)) *got = rc_win_n >= (uint32_t)atoi(w + 7);
    else if (!strncmp(w, "switch_", 7)) { rc_switch(atoi(w + 7)); *got = 1; }
    else if (!strncmp(w, "free_", 5)) { RC_FREE = (uint8_t)atoi(w + 5); *got = 1; }
    else if (!strncmp(w, "mem_", 4)) { RC_MEM = (uint8_t)atoi(w + 4); *got = 1; }
    else if (!strncmp(w, "quant_", 6)) { RC_QUANT = (uint8_t)atoi(w + 6); *got = 1; }
    else if (!strncmp(w, "learn_", 6)) { RC_FLAGS = (uint8_t)(atoi(w + 6) ? RC_FLAGS | 1u : RC_FLAGS & ~1u); *got = 1; }
    else if (!strncmp(w, "keep_", 5)) { RC_FLAGS = (uint8_t)(atoi(w + 5) ? RC_FLAGS | 2u : RC_FLAGS & ~2u); *got = 1; }
    else if (!strcmp(w, "save_now")) *got = rc_save_now();
    else if (!strcmp(w, "forget")) { rc_forget(); rp.started = 0; *got = 1; }
    else if (!strcmp(w, "guarantee")) {   /* each note with the C before it (C: Freedom's then), within a phrase, is a
                                             stretch the player played */
        int n = rp.nhist > 64u ? 64 : (int)rp.nhist, i, j, bad = 0, tried = 0;
        for (i = 0; i < n; i++) {
            uint8_t seq[8], sp[8];
            int ok = 1, L = rp_hc[(rp.nhist - (uint32_t)n + (uint32_t)i) & 63u] + 1;
            if (i < L - 1)
                continue;
            for (j = 0; j < L; j++) {
                uint32_t h = rp.nhist - (uint32_t)n + (uint32_t)(i - L + 1 + j);
                seq[j] = rp.hist[h & 63u];
                sp[j] = rp.hist_spo[h & 63u];
                if (j && rp_hbrk[h & 63u])
                    ok = 0;              /* (a phrase began inside: no promise across a rest) */
            }
            if (!ok)
                continue;
            tried++;
            if (!rc_found(seq, sp, L))
                bad++;
        }
        *got = tried > 0 && !bad;
    }
    else if (!strncmp(w, "fill_", 5)) {  /* N notes more, as if played (a scale run, 4 notes a beat), saved as they go */
        int n = atoi(w + 5), i;
        for (i = 0; i < n; i++) {
            if (!(i % 400))
                rc_push(RC_MK(RK_CTX, (uint32_t)7u | 1u << 5 | 4u << 6));
            rc_push(RC_NOTE((uint32_t)(i % 7), 20u, i % 400 ? 48u : 0u, 40u));
            rc.notes++;
            if (rc.tn >= RC_TAIL - 8)
                rc_save();
        }
        rc_save();
        *got = 1;
    }
    else if (!strcmp(w, "tear")) {       /* a save cut short: a chunk's header and half its records */
        int sec, n = rc.tn / 2;
        uint32_t hdr;
        if (rc.tn < 4 || rc.foreign) { *got = 0; return 1; }
        sec = rc.nord ? rc.ord[rc.nord - 1] : rc_sec_take();
        if (sec < 0 || rc.end[sec] + 4u + (uint32_t)rc.tn * 4u > RC_END) { *got = 0; return 1; }
        hdr = RC_MK(RK_CHUNK, (uint32_t)rc.tn | (uint32_t)rc_check(rc_tail, rc.tn) << 8);
        plat_data_write(RC_BASE + (uint32_t)sec * 0x1000u + rc.end[sec], &hdr, 4u);
        plat_data_write(RC_BASE + (uint32_t)sec * 0x1000u + rc.end[sec] + 4u, rc_tail, (uint32_t)n * 4u);
        *got = 1;
    }
    else if (!strncmp(w, "alien_", 6)) {   /* another firmware's bytes in sector N */
        uint32_t junk = 0x5A5A1234u;
        plat_data_erase(RC_BASE + (uint32_t)atoi(w + 6) * 0x1000u);
        plat_data_write(RC_BASE + (uint32_t)atoi(w + 6) * 0x1000u + 0x100u, &junk, 4u);
        *got = 1;
    }
    else if (!strncmp(w, "notes_ge_", 9)) *got = rc.notes >= (uint32_t)atoi(w + 9);
    else if (!strncmp(w, "notes_le_", 9)) *got = rc.notes <= (uint32_t)atoi(w + 9);
    else if (!strcmp(w, "old_set")) {    /* 1.3.0's settings: version 7, the bytes Recall takes as 1.3.0 left them */
        set.ver = 7;
        set.in_tdrift = 0;
        set.in_hold = 1;
        set.in_fx = 1;
        set.ws_os = 1;
        *got = plat_store_save(OBJ_SETTINGS, &set, (uint32_t)sizeof set) == 0;
    }
    else if (!strcmp(w, "pk")) *got = (int)rc_out_pk;
    else if (!strcmp(w, "tick_save")) { rc_save_tick(); *got = (int)rc.saves; }
    else if (!strcmp(w, "idle")) *got = (int)(plat_ms() - rl.input_ms);
    else if (!strcmp(w, "why")) *got = (S.transport ? 1 : 0) | (rp.playing ? 2 : 0) | (rc_held ? 4 : 0) |
                                       ((rc_hand_k | rc_hand_m) ? 8 : 0) | (ui_keys_down() ? 16 : 0) |
                                       (rc_out_pk > 8000.0f ? 32 : 0) | (S.build_req ? 64 : 0) | (pbuf_busy ? 128 : 0) |
                                       (!RC_KEEP ? 256 : 0) | (rc.foreign ? 512 : 0) | (rc.last_save ? 1024 : 0);
    else if (!strcmp(w, "consistent")) {   /* the notes counted, as many as the records hold; the RAM's first a marker */
        RcIt it;
        RcNote n;
        uint32_t c = 0;
        rc_it_start(&it);
        while (rc_note(&it, &n))
            c++;
        *got = c == rc.notes && (!rc.tn || RC_CODE(rc_tail[0]) == RC_MARK);
    }
    else if (!strncmp(w, "learnfill_", 10)) {   /* N notes learned as played (two keys apart, in turn), never saved */
        int n = atoi(w + 10), i, a = order[0], b = order[n_order > 4 ? 4 : n_order - 1];
        for (i = 0; i < n; i++) {
            int nd = i & 1 ? b : a;
            rl.last_on_ms -= 100u;       /* (not a doubled key: as if 100 ms apart) */
            rc_learn_on(nd, 90u);
            rl.pend_ms[nd] -= 100u;
            rc_learn_off(nd);
        }
        *got = rc.tn <= RC_TAIL;
    }
    else if (!strcmp(w, "free")) *got = RC_FREE;
    else if (!strcmp(w, "mem")) *got = RC_MEM;
    else if (!strcmp(w, "flags")) *got = RC_FLAGS;
    else
        return 0;
    return 1;
}
#endif
