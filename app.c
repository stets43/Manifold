/* SPDX-License-Identifier: MPL-2.0 */
/* MANIFOLD for the M-VAVE FM-1 (fm1-base). The engine (dsp/) runs in the audio interrupt; this file is the rest:
 * the panel, the screen, MIDI, patches and scenes, Bluetooth audio and the profiler. Part of the platform's unity
 * build (device/unity.c, host/plat_host.c): gfx.c, announce.c and touch.h are in scope.
 *
 * Sharing between the main loop and the audio interrupt:
 *   - the main loop never writes the engine. Every change goes through a small queue (cmd()) that app_render
 *     drains at the start of each block, so a parameter, a note, a scene or a whole patch lands between blocks.
 *   - the main loop reads the engine freely (values, node levels, the profiler's sums): a torn read of a float
 *     costs one frame of a wrong number on the screen, nothing more.
 *   - a rebuild (new scale, engine, surface...) is too long for the interrupt (~15 ms): the render goes silent and
 *     raises S.build_req, the main loop builds (synth_build_now), the render carries on. */
#include <stddef.h>                     /* offsetof (patch_up) */
#include "fastmath.h"
#include "dsp/synth.h"

/* ------------------------------------------------------------------ the engine --- */
static Synth S __attribute__((section(".pool")));

#define BUDGET_US ((uint32_t)(APP_BLOCK * 1000000u / 44100u))   /* one block's time: 2902 us at 128 frames */
#define BARRIER() __asm__ volatile("" ::: "memory")

/* ------------------------------------------------------------------ themes --- */
/* the screen's five steps: three neutral greys (rules, inactive, labels) and the theme's two accents */
typedef struct { const char *name; uint16_t a, b; } theme_t;
static const theme_t THEMES[] = {
    {"Glacier", RGB(64, 168, 232), RGB(168, 226, 255)},
    {"Ember", RGB(232, 128, 32), RGB(255, 196, 96)},
    {"Moss", RGB(88, 196, 108), RGB(176, 248, 184)},
    {"Rose", RGB(228, 88, 132), RGB(255, 168, 196)},
    {"Violet", RGB(148, 112, 240), RGB(208, 184, 255)},
    {"Sunset", RGB(240, 100, 64), RGB(255, 208, 128)},
    {"Lagoon", RGB(40, 168, 168), RGB(128, 236, 220)},
    {"Gold", RGB(204, 164, 40), RGB(255, 228, 128)},
    {"Mono", RGB(184, 184, 192), RGB(244, 244, 248)},
};
#define NTHEMES ((int)(sizeof THEMES / sizeof THEMES[0]))

/* the engine's tick and render run from RAM, out of this code's direct call range: through a pointer */
static inline __attribute__((always_inline)) void *app_far(void *p) { void *volatile q = p; return q; }
static void theme_apply(int i)
{
    i = i < 0 ? 0 : i % NTHEMES;
    pal[0] = RGB(34, 34, 40);
    pal[1] = RGB(76, 76, 86);
    pal[2] = RGB(156, 156, 166);
    pal[3] = THEMES[i].a;
    pal[4] = THEMES[i].b;
}

/* ------------------------------------------------------------------ settings --- */
#define SET_MAGIC 0x4D4E4632u            /* "MNF2" */
typedef struct {
    uint32_t magic;
    uint32_t seed;                       /* the last roll: the same patch at the next power-on */
    int8_t vel;                          /* (1.0.12) Velocity, the keys' response: 0 Soft, 1 Normal, 2 Hard, 3 Fixed (the
                                            byte was Key octave's: settings from before read Normal, ver 7) */
    uint8_t style;
    uint8_t cap_pad, cap_uni, cap_nodes; /* the profiler's cuts: kept, so a choice made once stays made */
    uint8_t ws_os, rv_full, cpu2;     /* (ws_os, rv_full and cap_uni: unused since build F, the cuts are fixed; kept
                                         for the saved settings' layout. 1.0.11: their code gone) */
    uint8_t midi_ch;                     /* 0 = omni, 1..16 */
    int8_t last_patch;                   /* -1: none loaded; boot rolls set.seed */
    uint8_t theme;
    uint8_t bt_on, bt_auto;              /* Bluetooth radio at power-on; reconnect the last audio device */
    uint8_t midi_out;                    /* MIDI out's notes: 0 none, 1 the keys, 2 the keys and the layers (1.0.6) */
    uint8_t setup_sub;                   /* the setup page last shown (HOME twice lands there) */
    uint8_t cap_harm;                    /* partials per table (0 in older settings: all) */
    uint8_t keys_to;                     /* the keys play layer 1 (0), layer 2 (1), both (2) or the drums (3) */
    uint8_t ver;                         /* the settings' version (0 before 1.0.5): 5, the keys on both layers once; 6,
                                            MIDI out's (1.0.6) */
    /* (1.0.6) MIDI out */
    uint8_t mo_mpe;                      /* the notes as MPE (just pitches) */
    uint8_t mo_drums;                    /* 0 off, 1 the kit's notes, 2 pitched (the note each hit lands on) */
    uint8_t mo_sync;                     /* bit 0 the knobs (CC 21..24), bit 1 the clock */
    uint8_t mo_floor;                    /* dB under a layer's peak where its notes start: 12 .. 36 */
    uint8_t mo_rate;                     /* new notes a second a layer: 6 12 24 48 96, no cap (MO_RATE) */
    uint8_t mo_level;                    /* a note's level as it moves: pressure (MPE) or poly aftertouch */
    uint8_t mo_ch[4];                    /* Standard: the channels (0-based) of layer 1, layer 2, the keys, the drums */
    uint8_t mo_kit[NUM_DRUMS];           /* the kit's notes: kick, snare, hat, tom */
    uint8_t clk_in;                      /* (1.0.12) MIDI clock in: 0 off, 1 follow */
    /* (1.0.12) Setup, Keys: the player's, kept across patches (in what was the padding: older settings read 0, the
       defaults) */
    uint8_t drum_midi;                   /* Drums: 0 sound, 1 MIDI only (silent here; out on MIDI; the kick ducks) */
    uint8_t gen_still;                   /* Stopped: 0 moving (the generators move on, silent), 1 still */
    uint8_t key_lock;                    /* Key lock: 0 off, 1 a patch, scene or roll keeps the key */
    /* (1.0.13) Setup, EQ: the master EQ, the device's (the room, the speakers), on every patch; older settings: flat */
    uint8_t eq_cut;                      /* Low cut: 0 off, 1..4: 25, 30, 40, 60 Hz */
    int8_t eq_bass;                      /* Bass, dB: -9 .. +6 (a shelf about 100 Hz) */
    uint8_t eq_mud;                      /* Mud, dB cut: 0 .. 9 (about 280 Hz) */
    int8_t eq_air;                       /* Air, dB: -6 .. +9 (a shelf about 8 kHz) */
    /* (1.3.0) GLO: the song's settings, a bank each (the bank is the song), and the walk's (older settings: the
       defaults, sg_defaults) */
    struct {
        uint16_t out;                    /* bit k: key k's patch left out of the song */
        uint16_t seed;                   /* Shuffle's order (REC + GLO: another) */
        uint8_t order, each, scenes, drift;   /* Song: In order .. Flow; Auto, 4 .. 128 bars; Off, Walk, Random; 0 .. 10 */
        uint8_t key, tempo, change, end;      /* Join: As is .. Near; As is, Glide, Match; Cut, Glide; Loop, Stop, Hold last */
    } sg[4];
    uint32_t in_seed;                    /* the walk: the seed shown (a piece) */
    uint8_t in_travel;                   /* Travel: 0 .. 10 (how far it goes for how much the music moves) */
    uint8_t in_source;                   /* Layer 1, Layer 2, Drums, Loudness */
    uint8_t in_steer;                    /* Keys steer: 1 on */
    uint8_t in_tdrift;                   /* (1.3.0 test builds' Tempo drift: the Targets list's Tempo now; unused) */
    uint8_t in_reach;                    /* Reach: 0 .. 10, how far the walk takes the macros (5: about half their travel) */
    uint8_t in_hold, in_fx;              /* (1.3.0 test builds' map and effect holds: the Targets list now; unused) */
    uint8_t in_rsv;
    uint8_t in_tg[44];                   /* the walk's targets (glo.h T_*): bit 7 on, bits 5..6 the pace (Fast, Medium,
                                            Slow), bits 0..3 the amount (0 .. 10: tenths of Reach) */
} settings_t;
#define SET_SIZE_5 ((offsetof(settings_t, ver) + 1u + 3u) & ~3u)   /* (1.0.5's size: up to ver, padded: 28) */
#define SET_SIZE_6 offsetof(settings_t, clk_in)   /* (1.0.6 to 1.0.11's: 40; their settings kept, Clock in Follow) */
_Static_assert(offsetof(settings_t, clk_in) == 40u, "1.0.6 to 1.0.11 saved 40 bytes of settings");
#define SET_SIZE_12 offsetof(settings_t, eq_cut)   /* (1.0.12's: 44) */
_Static_assert(SET_SIZE_12 == 44u, "1.0.12 saved 44 bytes of settings");
#define SET_SIZE_13 offsetof(settings_t, sg)   /* (1.0.13 .. 1.2.1's: 48) */
_Static_assert(SET_SIZE_13 == 48u, "1.0.13 .. 1.2.1 saved 48 bytes of settings");
#define SET_SIZE_T1 offsetof(settings_t, in_reach)   /* (1.3.0-test1's: 104, before Reach and the holds) */
_Static_assert(SET_SIZE_T1 == 104u, "1.3.0-test1 saved 104 bytes of settings");
#define SET_SIZE_T2 offsetof(settings_t, in_tg)      /* (1.3.0-test2 .. test4's: 108, before the Targets list) */
_Static_assert(SET_SIZE_T2 == 108u, "1.3.0-test2 saved 108 bytes of settings");
_Static_assert(sizeof(settings_t) == 152u, "1.3.0's settings: 152 bytes");
static settings_t set PLAT_POOL;         /* (1.3.0: in the pool; general RAM is the scarcer) */
static uint8_t set_dirty;
int manifold_bt_on(void) { return set.bt_on; }
static void glo_init(void);              /* (1.3.0, glo.h) */

/* a patch: every parameter, the matrix, the macros, the locks and four scenes */
#define PATCH_MAGIC 0x4D4E504Du          /* "MNPM" (1.0.11): MNPL's layout; the 1.0.11 pattern library (four genres more,
                                            the knobs' paths to a pattern in lines), eight scales more */
#define PATCH_MAGIC_L 0x4D4E504Cu        /* "MNPL" (1.0.9, 1.0.10): MNPK's layout; Octaves 1..4, then the keys' registers (Spread 0..3) */
#define PATCH_MAGIC_H 0x4D4E5048u        /* "MNPH" (1.0.8): MNPG's layout, the patterns in 1.0.8's library */
#define PATCH_MAGIC_G 0x4D4E5047u        /* "MNPG" (1.0.6, 1.0.7): MNP9 with the patterns' 20, the colour's 12, the undertones' 4, Balance's 2
                                            and Dry after: read, its patterns moved to the new library */
#define PATCH_MAGIC_F 0x4D4E5046u        /* "MNPF" (1.0.5): read, wet */
#define PATCH_MAGIC_9 0x4D4E5039u        /* "MNP9": 175 parameters, the tempo 10..180: read, the new ones at their defaults */
#define PATCH_MAGIC_8 0x4D4E5038u        /* "MNP8": the same, the tempo 60..180: read, its tempo moved to the new range */
#define NSCENE 4
#define PATCH_LFO_DIV 0x01u               /* (1.0.12) rsv[0]: a synced LFO's rate is its period (LFO_SYNC_BEATS), not Hz */
#define PATCH_OCT10 0x02u                 /* (1.0.12) rsv[0]: Octaves of 10 (5 and 6 octaves after Spread 3), not 8 */
#define PATCH_KEYS 0x20u                  /* (1.1.0) rsv[0]: the keys' routing is in bits 3..4 (Keys play: 0 layer 1 ..
                                             3 drums); without it (saved before), the rule a roll applies */
#define PATCH_GEN14 0x04u                 /* (1.0.14) rsv[0]: Motions of 13 (Percussion), not 12;
                                            the scales by kind (56), not 1.0.13's order */
typedef struct {
    uint32_t magic;
    uint16_t nparams, nslots;
    uint32_t seed;
    uint8_t style, scene_set, rsv[2];
    float p[NUM_PARAMS];
    ModSlot slot[MOD_SLOTS];
    int8_t kpath[NUM_PARAMS][KNOB_WP];
    float macro[NUM_MACRO];
    uint8_t locked[NUM_SECTIONS];
    uint16_t scene[NSCENE][NUM_PARAMS];  /* normalized, 0..65535 */
    int8_t scene_macro[NSCENE][NUM_MACRO];
    uint8_t pulses[RH_NH];               /* (1.2.0) the pulses set by hand (Synth.rk_set); a patch saved before has none
                                            (12 bytes shorter: read as all 0, as rolled) */
} patch_t;
#define PATCH_SIZE_11 (offsetof(patch_t, pulses))   /* (1.0.15 .. 1.1.0's: no pulses set by hand) */
typedef char patch_fits[sizeof(patch_t) <= PLAT_STORE_MAX ? 1 : -1];
/* the older layouts, read and then laid out as patch_t (patch_up9, patch_upA): MNP9 and MNP8's (175 parameters),
   MNPA's (195) */
#define PATCH_OLD(T, NP) typedef struct { \
    uint32_t magic; uint16_t nparams, nslots; uint32_t seed; uint8_t style, scene_set, rsv[2]; \
    float p[NP]; ModSlot slot[MOD_SLOTS]; int8_t kpath[NP][KNOB_WP]; float macro[NUM_MACRO]; \
    uint8_t locked[NUM_SECTIONS]; uint16_t scene[NSCENE][NP]; int8_t scene_macro[NSCENE][NUM_MACRO]; } T
PATCH_OLD(patch9_t, NUM_PARAMS_9);
PATCH_OLD(patchF_t, NUM_PARAMS_F);
PATCH_OLD(patchH_t, NUM_PARAMS_H);
PATCH_OLD(patchM_t, NUM_PARAMS_M);   /* (1.0.14) 1.0.9 .. 1.0.13's, before Partials */
PATCH_OLD(patchN_t, NUM_PARAMS_N);   /* (1.0.15) 1.0.14's, before FBAM */
#undef PATCH_OLD
static patch_t pbuf __attribute__((section(".pool")));                     /* the patch in flight: a save's copy, or a load the render takes */
static patch_t undo_buf __attribute__((section(".pool")));                 /* the patch as it was before the last roll */
static uint8_t undo_ok;
static uint32_t rolls;                   /* rolls sent to the engine (the host's tests count them) */
static volatile uint8_t pbuf_busy;       /* 1: the render has a load queued from pbuf */
static uint64_t patch_here;              /* bit k: slot k holds a patch (slots 0..63: bank k / 16, key k % 16) */
static uint8_t bank;                     /* the active bank (0..3: A..D): SAVE + key and HOME + key use its 16 slots */
static const char *const BANK_N[N_BANK] = {"Bank A", "Bank B", "Bank C", "Bank D"};
static uint32_t patch_obj(int slot)      /* a slot's store object: 1.0's 16 kept their numbers, Bluetooth's after them */
{
    return slot < 16 ? OBJ_P0 + (uint32_t)slot : OBJ_P16 + (uint32_t)slot - 16u;
}
static void int_text(int32_t v, char *b);
static void slot_name(int slot, char *t) /* "B5": the bank's letter, the key's number */
{
    t[0] = (char)('A' + slot / 16);
    int_text(slot % 16 + 1, t + 1);
}

/* the scenes of the patch playing (RAM; saved with the patch) */
static uint16_t scene[NSCENE][NUM_PARAMS] __attribute__((section(".pool")));
static int8_t scene_macro[NSCENE][NUM_MACRO];
static uint8_t scene_set, scene_cur = 0xFF;
static float scene_buf[NUM_PARAMS], scene_mbuf[NUM_MACRO] __attribute__((section(".pool")));
static volatile uint8_t scene_busy;

/* ------------------------------------------------------------------ the queue --- */
enum { C_PARAM, C_MACRO, C_ROLL, C_MUTATE, C_STYLE, C_NOTE, C_TRANSPORT, C_LOAD, C_LOCK, C_PANIC, C_SCENE, C_PERF, C_EQ,
       C_LAYER, C_MUTESEQ, C_KEYS, C_SLOT, C_PULSES, C_FE, C_PULSE, C_LDCANCEL };
static void fe_commit(uint32_t f);       /* (1.2.0) C_FE: a fast edit's parameters as the screen wrote them */
typedef struct { uint8_t op, a; uint16_t b; float f; uint32_t u; } cmd_t;
#define QN 64u
static cmd_t q[QN];
static volatile uint32_t q_w, q_r;

static int cmd(uint8_t op, uint32_t a, uint32_t b, float f, uint32_t u)
{
    uint32_t w = q_w;
    if (w - q_r >= QN)
        return 0;                        /* full: dropped (64 a block: only a stuck render fills it) */
    q[w % QN].op = op;
    q[w % QN].a = (uint8_t)a;
    q[w % QN].b = (uint16_t)b;
    q[w % QN].f = f;
    q[w % QN].u = u;
    BARRIER();
    q_w = w + 1u;
    return 1;
}

static void release_all(void)
{
    int i;
    for (i = 0; i < MAX_NODES; i++)
        if (S.held[i])
            synth_note(&S, i, 0.0f, 0);
}

/* (1.3.0) a load the song times: held until the bar clock starts a new bar, then made at the top of the block */
static uint8_t ld_wait, ld_flags;
static uint32_t ld_bar, ld_whole;
static float ld_glide;
static void load_now(uint32_t whole, uint8_t flags, float glide)
{
    int i, structural = 0;
    for (i = 0; i < KEY_LOCK_N; i++)          /* (1.0.12) Key lock: the key it has stays (1.3.0: not the song's) */
        if (S.key_lock && !(flags & 2u))
            pbuf.p[KEY_LOCK_P[i]] = S.target[KEY_LOCK_P[i]];
    for (i = 0; i < NUM_PARAMS; i++) {
        if (g_param_meta[i].structural && S.base[i] != pbuf.p[i])
            structural = 1;
        S.target[i] = pbuf.p[i];
        if (!g_param_meta[i].structural && g_param_meta[i].curve == CURVE_DISC)
            S.base[i] = pbuf.p[i];
    }
    memcpy(S.slot, pbuf.slot, sizeof S.slot);
    memcpy(S.kpath, pbuf.kpath, sizeof S.kpath);
    memcpy(S.macro, pbuf.macro, sizeof S.macro);
    memcpy(S.locked, pbuf.locked, sizeof S.locked);
    S.style = pbuf.style;
    S.seed = pbuf.seed;
    S.pulse_seed = pbuf.rsv[1];   /* (1.0.15) Linear's pulses */
    memcpy(S.rk_set, pbuf.pulses, sizeof S.rk_set);   /* (1.2.0) and those set by hand */
    S.rkf[0] = 0.0f;
    S.keys_to = pbuf.rsv[0] & PATCH_KEYS ? (uint8_t)((pbuf.rsv[0] >> 3) & 3u) : (uint8_t)synth_keys_rule(&S);   /* (1.1.0) the patch's keys */
    S.morph_rate = 1.0f / ((glide > 0.0f ? glide : 0.6f) * SR / (float)SUB);   /* the continuous ones glide over 0.6 s
                                                                 (1.3.0: or the song's) */
    S.morphing = 1;
    if (whole) {                  /* a whole patch (not an undo of a section roll): the groove restarts */
        synth_restart(&S, pbuf.seed);
    }
    if (structural) {
        S.rebuild_pending = 1;
        S.duck_tgt = 0.0f;
    }
    BARRIER();
    pbuf_busy = 0;
}

static void load_due(void)
{
    if (ld_wait && (S.meter.bar != ld_bar || !bar_runs(&S))) {   /* (a clock that does not run: at once) */
        ld_wait = 0;
        load_now(ld_whole, ld_flags, ld_glide);
    }
}

static void drain(void)                  /* audio interrupt, start of a block */
{
    load_due();
    synth_roll_step(&S);                 /* a roll under way: its next part (a roll is spread over a few blocks) */
    while (q_r != q_w) {
        const cmd_t *c = &q[q_r % QN];
        switch (c->op) {
        case C_PARAM: synth_set_param(&S, c->b, c->f); break;
        case C_FE: fe_commit(c->a); break;
        case C_MACRO: synth_set_macro(&S, c->a, c->f); break;
        case C_ROLL: synth_roll_begin(&S, c->u, c->f, c->b); break;   /* (a part a block: synth_roll_step) */
        case C_MUTATE: synth_mutate(&S, c->f); break;
        case C_STYLE: synth_set_style(&S, c->a); break;
        case C_NOTE: synth_note(&S, c->b, c->f, c->a); break;
        case C_TRANSPORT: S.transport = c->a; clock_transport(&S, c->a); break;   /* (1.0.12: with a clock, the lock
                                                                                   at its next pulse) */
        case C_LOCK: S.locked[c->a % NUM_SECTIONS] = (uint8_t)c->b; break;
        case C_LAYER: S.lay_t[c->a & 1u] = c->f; break;
        case C_MUTESEQ: S.mute_seq = c->a; break;
        case C_KEYS: S.keys_to = c->a; break;
        case C_EQ:                       /* (1.0.13) a: Low cut; b: Bass + 9, Mud, Air + 6 (4 bits each) */
            S.eq_cut = c->a; S.eq_bass = (int8_t)((c->b & 15u) - 9); S.eq_mud = (uint8_t)(c->b >> 4 & 15u);
            S.eq_air = (int8_t)((c->b >> 8 & 15u) - 6);
            voices_eq(&S);
            break;
        case C_PERF: S.drum_midi = (uint8_t)(c->a & 1u); S.gen_still = (uint8_t)(c->a >> 1 & 1u);
                     S.key_lock = (uint8_t)(c->a >> 2 & 1u); break;   /* (1.0.12) Setup, Keys */
        case C_PULSES: S.pulse_seed = c->a;   /* (1.0.15) Linear's pulses: another draw (1..255); (1.2.0) the hand's go */
            memset(S.rk_set, 0, sizeof S.rk_set);
            S.rkf[0] = 0.0f;
            break;
        case C_PULSE:                    /* (1.2.0) a pulse set by hand: a the pulse, b 0 as rolled, 1..32, 255 off */
            if (c->a < RH_NH) {
                S.rk_set[c->a] = (uint8_t)c->b;
                S.rkf[0] = 0.0f;         /* (the set rebuilt at the next tick: rh_bar) */
            }
            break;
        case C_SLOT:                     /* a matrix route: a the route, b source << 8 | destination, f the depth */
            if (c->a < MOD_SLOTS) {
                ModSlot *m = &S.slot[c->a];
                m->src = (uint8_t)(c->b >> 8);
                m->dst = (uint8_t)c->b;
                m->depth = c->f;
            }
            break;
        case C_LOAD:                     /* a: a whole patch; b: bit 0 at the next bar line (1.3.0: the song), bit 1
                                            the song's key (Key lock left out); f: the glide, s (0: 0.6) */
            if (c->b & 1u) {             /* (held until the bar clock starts a new bar: load_due, below) */
                ld_wait = 1;
                ld_bar = S.meter.bar;
                ld_whole = c->a;
                ld_flags = (uint8_t)c->b;
                ld_glide = c->f;
            } else
                load_now(c->a, (uint8_t)c->b, c->f);
            break;
        case C_LDCANCEL:                 /* (1.3.0) a load waiting for the bar line: dropped (a manual load, a roll) */
            if (ld_wait) {
                ld_wait = 0;
                BARRIER();
                pbuf_busy = 0;
            }
            break;
        case C_SCENE: {                  /* the continuous parameters and the macros glide to the scene */
            int i;
            for (i = 0; i < KEY_LOCK_N; i++)          /* (1.0.12) Key lock: the key it has stays */
                if (S.key_lock)
                    scene_buf[KEY_LOCK_P[i]] = S.target[KEY_LOCK_P[i]];
            for (i = 0; i < NUM_PARAMS; i++) {
                if (g_param_meta[i].structural)
                    continue;
                S.target[i] = scene_buf[i];
                if (g_param_meta[i].curve == CURVE_DISC)
                    S.base[i] = scene_buf[i];
            }
            for (i = 0; i < NUM_MACRO; i++)
                S.macro[i] = scene_mbuf[i];
            S.morph_rate = 1.0f / (c->f * SR / (float)SUB);
            S.morphing = 1;
            BARRIER();
            scene_busy = 0;
            break;
        }
        case C_PANIC: {
            synth_silence(&S);
            release_all();
            break;
        }
        }
        BARRIER();
        q_r++;
    }
}

/* ------------------------------------------------------------------ notes --- */
/* the keys play the nodes in pitch order: key k is node rank (k + shift), shift = OCT in scale periods */
static uint8_t order[MAX_NODES];
static int n_order;
static uint32_t built_seen = 0xFFFFFFFFu;
static uint32_t builds;
static int8_t key_node[NKEYS];           /* the node each held key plays (its note off goes to the same) */
static uint32_t latched;                 /* keys held by LATCH (bit k: key k's node still sounding) */
static int8_t midi_node[128];

static void sort_nodes(void)
{
    int i, j, n = S.eng.n_nodes;
    if (n > MAX_NODES)
        n = MAX_NODES;
    for (i = 0; i < n; i++)
        order[i] = (uint8_t)i;
    for (i = 1; i < n; i++) {
        uint8_t v = order[i];
        float lv = S.eng.node[v].lr;
        for (j = i; j > 0 && S.eng.node[order[j - 1]].lr > lv; j--)
            order[j] = order[j - 1];
        order[j] = v;
    }
    n_order = n;
}

static int key_to_node(uint32_t k)       /* (1.0.12) key k the k-th note up from the lowest (the tonic), every key its own
                                            note: Octaves 1..6 give the keys notes over the generators' where theirs end
                                            (engine.c node_plan); none past the top (the series: 16 and more) */
{
    if (n_order <= 0 || (int)k >= n_order)
        return -1;
    return order[k];
}

static uint32_t vel_of(uint32_t v)      /* (1.0.12) Velocity: a key's touch (1..127; 0 none read: 100) as it plays */
{
    float x;
    if (!v)
        v = 100u;
    if (set.vel == 3)
        return 100u;                     /* Fixed */
    if (set.vel == 1)
        return v;                        /* Normal */
    x = (float)v * (1.0f / 127.0f);
    x = fm_exp2f((set.vel == 0 ? 0.55f : 1.8f) * fm_log2f(x));   /* Soft: a light touch louder; Hard: it takes more */
    v = (uint32_t)(x * 127.0f + 0.5f);
    return v < 1u ? 1u : v > 127u ? 127u : v;
}

static uint32_t clk_from;                /* (1.0.12) where the followed clock comes from, as an out (TO_*; 0 the jack):
                                            MIDI out's clock goes everywhere else, never back */
#include "midi_out.h"                   /* MIDI out (1.0.6) */
#include "recall.h"                     /* (1.4.0) Recall: the player's playing, kept and played back */

static volatile uint32_t midi_count;
static void midi_in(void)                /* audio interrupt: notes play the nearest node, CCs move the macros */
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24, ch = st & 15u;
        if (st >= 0xF8u) {               /* (1.0.12) clock, Start, Continue, Stop: any channel, any port (one followed) */
            uint8_t had = S.clk.src;
            if (had && plat_midi_in_from() != clk_from)
                continue;                /* (one link: Bluetooth's two, a computer's and a device's, are one port) */
            clock_in(&S, st, port, port == PORT_TRS);
            if (!had && S.clk.src)
                clk_from = plat_midi_in_from();
            continue;
        }
        if (st >= 0xF0u)
            continue;
        if (set.midi_ch && ch + 1u != set.midi_ch)
            continue;
        midi_count++;
        if (S.eng.n_nodes == 0)
            continue;
        if ((st & 0xF0u) == 0x90u && d2) {
            float ratio = fm_exp2f(((float)d1 - S.val[P_ROOT]) * (1.0f / 12.0f));
            int nd = node_midi(&S, ratio);   /* (1.0.12: outside the instrument's notes, ignored) */
            if (midi_node[d1] >= 0) {
                rc_midi_note(midi_node[d1], 0u, 0);
                if (!rc_holds(midi_node[d1]))   /* (1.4.0: Recall holding it too: it lets go when Recall does) */
                    synth_note(&S, midi_node[d1], 0.0f, 0);   /* (a second on without an off: the first let go) */
            }
            midi_node[d1] = (int8_t)nd;
            if (nd >= 0) {
                synth_note(&S, nd, (float)d2 * (1.0f / 127.0f), 1);
                rc_midi_note(nd, d2, 1);         /* (1.4.0: Recall listens) */
            }
        } else if ((st & 0xF0u) == 0x80u || (st & 0xF0u) == 0x90u) {
            if (midi_node[d1] >= 0) {
                rc_midi_note(midi_node[d1], 0u, 0);
                if (!rc_holds(midi_node[d1]))
                    synth_note(&S, midi_node[d1], 0.0f, 0);
            }
            midi_node[d1] = -1;
        } else if ((st & 0xF0u) == 0xB0u) {
            if (d1 == 1u)
                synth_set_macro(&S, 0, (float)d2 * (2.0f / 127.0f) - 1.0f);
            else if (d1 >= 21u && d1 <= 24u)
                synth_set_macro(&S, (int)(d1 - 21u), (float)d2 * (2.0f / 127.0f) - 1.0f);
            else if (d1 == 120u || d1 == 123u)
                release_all();
        }
    }
}

/* ------------------------------------------------------------------ render --- */
static float mix_l[APP_BLOCK], mix_r[APP_BLOCK];
static float gain_now;
static volatile uint32_t overloads;

/* A block that ran past its budget (the platform calls this from the audio interrupt). The answer is fewer notes, at
   once: one off the cap for every such block, down to 3 a layer; app_frame gives them back, one every 4 s without an
   overrun, up to the setting. A dropout becomes a thinner chord. (1.0.11) The note comes off the layer running more
   oscillators: each core renders one, so that is the core running long (it was always layer 1, and core 2, rendering
   layer 2, never got relief). And one comes back only with room for it: 4 s without an overrun and the load under
   75 %, not 4 s alone, which gave a patch over its budget its note back, and the overrun with it, every 4 s */
static volatile uint32_t gov_last_ms;
void app_overload(void)
{
    overloads++;
    int two = S.layer[1].n_osc > S.layer[0].n_osc;
    if (two && S.cap_pad_voices > 3) S.cap_pad_voices--;
    else if (S.cap_nodes > 3) S.cap_nodes--;
    else if (S.cap_pad_voices > 3) S.cap_pad_voices--;
    gov_last_ms = plat_ms();
}

/* (1.0.11) the block's engine run and output loop from RAM, out of the cache the screen shares (app_out); the commands
   and MIDI first, from the flash (rare work, calls into the flash; and the platform's interrupt calls app_render
   directly, which RAM is out of reach of) */
#define APP_FAR(fn) ((__typeof__(&fn))app_far((void *)&fn))
#ifdef PLAT_HOST
#define APP_RAM
#else
#define APP_RAM __attribute__((section(".c1_text")))   /* (app.c is in the platform's unity build: synth.h's DSP_RAM
                                                          is the engine's units') */
#endif
APP_RAM __attribute__((noinline)) static void app_out(int32_t *lr, uint32_t n, float gain)
{
    uint32_t i, done = 0;
    while (done < n) {
        uint32_t m = n - done > APP_BLOCK ? APP_BLOCK : n - done;
        APP_FAR(synth_process)(&S, mix_l, mix_r, (int)m);
        for (i = 0; i < m; i++) {
            float l, r;
            gain_now += (gain - gain_now) * 0.004f;
            l = mix_l[i] * gain_now;
            r = mix_r[i] * gain_now;
            l = l > 8388607.0f ? 8388607.0f : l < -8388607.0f ? -8388607.0f : l;
            r = r > 8388607.0f ? 8388607.0f : r < -8388607.0f ? -8388607.0f : r;
            lr[2u * (done + i)] = (int32_t)l;
            lr[2u * (done + i) + 1u] = (int32_t)r;
        }
        done += m;
    }
}
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    const float gain = (float)master_q12 * (8388000.0f / 4096.0f);
    if (!S.build_req) {                  /* (a rebuild in the main loop: commands and MIDI wait their turn) */
        drain();
        midi_in();
        rc_audio();                      /* (1.4.0) Recall's notes at their beat */
        S.clk.stall = 0;
    } else
        S.clk.stall = 1;                 /* (1.0.12: a MIDI clock's pulses wait too: not a gap in it) */
    S.clk.on = set.clk_in;
    clock_age(&S);                       /* (1.0.12: a clock gone 2 s: the patch's tempo) */
    mo_blk_ms = plat_ms();               /* (MIDI out: this block plays a block from now; its hits go out then) */
    mo_blk_s = S.nsamp;
    APP_FAR(app_out)(lr, n, gain);
    {   /* (1.4.0) the output's peak, every 8th sample, let down (Recall saves only when it is quiet) */
        uint32_t i;
        int32_t pk = 0;
        for (i = 0; i < 2u * n; i += 16u) {
            int32_t v = lr[i] < 0 ? -lr[i] : lr[i];
            if (v > pk)
                pk = v;
        }
        rc_out_pk = (float)pk > rc_out_pk * 0.98f ? (float)pk : rc_out_pk * 0.98f;
    }
}

void app_panic(void)
{
    cmd(C_PANIC, 0, 0, 0.0f, 0);
    gain_now = 0.0f;
}

/* ------------------------------------------------------------------ Bluetooth audio --- */
/* the platform's A2DP source (fm1.toml bt_audio, own stack); the host simulator has none, so it gets a stand-in
 * with the same states, for the screens and the tests */
#if FM1B_BT_AUDIO && !defined(PLAT_HOST)
#define bta_on plat_bta_on
#define bta_scan plat_bta_scan
#define bta_found plat_bta_found
#define bta_known plat_bta_known
#define bta_pick plat_bta_pick
#define bta_reconnect plat_bta_reconnect
#define bta_hangup plat_bta_hangup
#define bta_state plat_bta_state
static void bta_sim_tick(void) {}
#else
static struct { int st, nk; uint32_t t; char known[4][17]; int up, pages; } sim;
static void sim_cpy(char *d, const char *s) { int i; for (i = 0; i < 16 && s[i]; i++) d[i] = s[i]; d[i] = 0; }
static void bta_on(int on) { sim.up = on; sim.st = on ? PLAT_BTA_READY : PLAT_BTA_OFF; }
static void bta_scan(int on) { if (sim.up && on) { sim.st = PLAT_BTA_SCANNING; sim.t = plat_ms(); } }
static int bta_found(int i, char *name)
{
    static const char *const F[] = {"Sim Speaker", "Sim Headphones"};
    if (sim.st != PLAT_BTA_FOUND || i < 0 || i > 1)
        return 0;
    sim_cpy(name, F[i]);
    return 1;
}
static int bta_known(int i, char *name)
{
    if (i < 0 || i >= sim.nk)
        return 0;
    sim_cpy(name, sim.known[i]);
    return 1;
}
static void bta_pick(int i)
{
    char n[17];
    if (!bta_found(i, n))
        return;
    if (sim.nk < 4)
        sim.nk++;
    {
        int j;
        for (j = 3; j > 0; j--)
            sim_cpy(sim.known[j], sim.known[j - 1]);
    }
    sim_cpy(sim.known[0], n);
    sim.pages++;
    sim.st = PLAT_BTA_PAGING;
    sim.t = plat_ms();
}
static int bta_reconnect(int i)
{
    if (!sim.up || i >= sim.nk)
        return -1;
    sim.pages++;
    sim.st = PLAT_BTA_PAGING;
    sim.t = plat_ms();
    return 0;
}
static void bta_hangup(void) { if (sim.up) sim.st = PLAT_BTA_READY; }
static int bta_state(void) { return sim.st; }
static void bta_sim_tick(void)
{
    if (sim.st == PLAT_BTA_SCANNING && plat_ms() - sim.t > 1500u)
        sim.st = PLAT_BTA_FOUND;
    if (sim.st == PLAT_BTA_PAGING && plat_ms() - sim.t > 600u)
        sim.st = PLAT_BTA_STREAMING;
}
#endif

static const char *bta_state_text(int st)
{
    static const char *const N[] = {"Off", "Scanning...", "Devices found", "None found", "Connecting...", "Linked",
                                    "Setting up...", "Streaming", "Refused", "No last device", "Failed", "Ready"};
    return st >= 0 && st < (int)(sizeof N / sizeof N[0]) ? N[st] : "?";
}

/* ------------------------------------------------------------------ init --- */
static void mo_defaults(void)            /* MIDI out (1.0.6): notes from the keys and the layers, Standard, the kit,
                                            the knobs and the clock; it all stays idle until something listens */
{
    static const uint8_t ch[4] = {0, 1, 2, 9}, kit[NUM_DRUMS] = {36, 38, 42, 45};
    set.midi_out = 2;
    set.mo_mpe = 0;
    set.mo_drums = 1;
    set.mo_sync = 3;
    set.mo_floor = 18;
    set.mo_rate = 2;                     /* 24 a second: 32nd notes at 180 BPM */
    set.mo_level = 0;
    memcpy(set.mo_ch, ch, sizeof ch);
    memcpy(set.mo_kit, kit, sizeof kit);
    if (set.ver < 6)
        set.ver = 6;                     /* (1.0.12: never back past a later version's own) */
}
static void settings_defaults(void)
{
    memset(&set, 0, sizeof set);
    set.magic = SET_MAGIC;
    set.seed = 501u;
    set.style = STYLE_COSMIC;
    set.cap_pad = MAX_VOICES;
    set.cap_uni = 1;
    set.cap_nodes = GOV_MAX_ACTIVE;
    set.cap_harm = MAX_HARM;
    set.ws_os = 1;
    set.rv_full = 1;
    set.cpu2 = 1;
    set.last_patch = -1;
    set.bt_auto = 1;
    set.midi_out = 1;
    set.keys_to = 2;                     /* the keys play both layers (1.0.5) */
    set.ver = 5;
    set.clk_in = 1;
    mo_defaults();
}

/* an MNP9 (or MNP8) patch read into a patch_t's room, laid out as one in place: each field moved to its new place,
   the last first (every field only moves later), then the new parameters at their defaults (in the patch, its scenes
   and its knobs' paths) and the matrix's routes to the knobs moved past them */
static void mv_up(unsigned char *d, const unsigned char *s, size_t n)   /* a copy to a later place (d >= s): from the end */
{
    while (n--)
        d[n] = s[n];
}
#define PATCH_UP(FN, T, NP) \
static void FN(patch_t *p) \
{ \
    unsigned char *b = (unsigned char *)p; \
    int i, k; \
    mv_up(b + offsetof(patch_t, scene_macro), b + offsetof(T, scene_macro), sizeof p->scene_macro); \
    for (k = NSCENE - 1; k >= 0; k--) \
        mv_up(b + offsetof(patch_t, scene) + (size_t)k * NUM_PARAMS * 2u, b + offsetof(T, scene) + (size_t)k * (NP) * 2u, (size_t)(NP) * 2u); \
    mv_up(b + offsetof(patch_t, locked), b + offsetof(T, locked), sizeof p->locked); \
    mv_up(b + offsetof(patch_t, macro), b + offsetof(T, macro), sizeof p->macro); \
    mv_up(b + offsetof(patch_t, kpath), b + offsetof(T, kpath), (size_t)(NP) * KNOB_WP); \
    mv_up(b + offsetof(patch_t, slot), b + offsetof(T, slot), sizeof p->slot); \
    for (i = (NP); i < NUM_PARAMS; i++) { \
        float dv = i == P_V1_PLUCK || i == P_V2_PLUCK ? 0.0f : g_param_meta[i].def;   /* (Pluck: off as it was then, read \
                                                                       as before MNPK below) */ \
        p->p[i] = dv; \
        for (k = 0; k < KNOB_WP; k++) p->kpath[i][k] = 0; \
        for (k = 0; k < NSCENE; k++) p->scene[k][i] = (uint16_t)(dv * 65535.0f + 0.5f); \
    } \
    for (k = 0; k < MOD_SLOTS; k++) \
        if (p->slot[k].src && p->slot[k].dst >= (NP)) p->slot[k].dst = (uint8_t)(p->slot[k].dst + (NUM_PARAMS - (NP))); \
    p->nparams = NUM_PARAMS; \
}
PATCH_UP(patch_up9, patch9_t, NUM_PARAMS_9)
PATCH_UP(patch_upF, patchF_t, NUM_PARAMS_F)
PATCH_UP(patch_upH, patchH_t, NUM_PARAMS_H)
PATCH_UP(patch_upM, patchM_t, NUM_PARAMS_M)
PATCH_UP(patch_upN, patchN_t, NUM_PARAMS_N)
#undef PATCH_UP

/* (1.0.8) an older patch's drum patterns, from an older library to the same lines in this one (lib 0: 1.0.5..1.0.7's;
   1.0.11, lib 1: 1.0.8..1.0.10's): the patch, its scenes, its knobs' paths and routes to them. A path's steps were
   127ths of the old library and are lines now (1.0.11), the same lines; a route keeps its lines too */
static void patch_pat_old(patch_t *p, int lib)
{
    int d, k;
    for (d = 0; d < NUM_DRUMS; d++) {
        int id = P_D1_PAT + d;
        float n0 = (float)((lib ? PAT_V108_CNT[d] : PAT_V107_CNT[d]) + 1), sc = n0 / (float)(PAT_CNT[d] + 1);
        float (*f)(int, float) = lib ? pat_v108 : pat_v107;
        p->p[id] = f(d, p->p[id]);
        for (k = 0; k < NSCENE; k++) {
            float u = f(d, (float)p->scene[k][id] * (1.0f / 65535.0f));
            p->scene[k][id] = (uint16_t)(u * 65535.0f + 0.5f);
        }
        for (k = 0; k < KNOB_WP; k++) {
            float w = (float)p->kpath[id][k] * n0 / 127.0f;
            w = w < -127.0f ? -127.0f : w > 127.0f ? 127.0f : w;
            p->kpath[id][k] = (int8_t)(w < 0.0f ? w - 0.5f : w + 0.5f);
        }
        for (k = 0; k < MOD_SLOTS; k++)
            if (p->slot[k].src && p->slot[k].dst == id)
                p->slot[k].depth *= sc;
    }
}
/* (1.0.11) before MNPM: the Scale (eight appended after Chromatic), the same one, in the patch and its scenes */
static float scale_v111(float u) { return ((float)(int)(u * (float)NUM_SCALES_L * 0.99999f) + 0.5f) / (float)NUM_SCALES_M; }   /* (1.0.13's count: scale_v113 then) */
static void patch_scale_v111(patch_t *p)
{
    int k;
    p->p[P_SCALE] = scale_v111(p->p[P_SCALE]);
    for (k = 0; k < NSCENE; k++) {
        float u = scale_v111((float)p->scene[k][P_SCALE] * (1.0f / 65535.0f));
        p->scene[k][P_SCALE] = (uint16_t)(u * 65535.0f + 0.5f);
    }
}
/* (1.0.9) an older patch's formant (a lift over partials 2..12, more as it climbed; Band its width) as the new one: the
   same place, its lift, and its knobs' paths on them cleared (the patch, its scenes) */
static float fm_old_c(float v) { return 2.0f + 10.0f * fm_powf(v, 1.6f); }
static void patch_formant_v108(patch_t *p)
{
    static const int CI[2] = {P_V1_CENTER, P_V2_CENTER}, BI[2] = {P_V1_BAND, P_V2_BAND};
    int j, k;
    for (j = 0; j < 2; j++) {
        for (k = -1; k < NSCENE; k++) {
            float v = k < 0 ? p->p[CI[j]] : (float)p->scene[k][CI[j]] * (1.0f / 65535.0f);
            float c = fm_old_c(v), bg = 2.0f * fm_clampf((c - 2.0f) * (1.0f / 3.0f), 0.0f, 1.0f);
            float db = 20.0f * fm_log2f(1.0f + bg) * 0.30103f;
            float nc = fm_clampf((fm_log2f(c) + 2.0f) * (1.0f / 5.585f), 0.0f, 1.0f), nb = 0.5f + db * (1.0f / 18.0f);
            if (k < 0) { p->p[CI[j]] = nc; p->p[BI[j]] = nb; }
            else { p->scene[k][CI[j]] = (uint16_t)(nc * 65535.0f + 0.5f); p->scene[k][BI[j]] = (uint16_t)(nb * 65535.0f + 0.5f); }
        }
        for (k = 0; k < KNOB_WP; k++) p->kpath[CI[j]][k] = p->kpath[BI[j]][k] = 0;
    }
}
/* (1.0.9) an older patch's Envelopes (both layers): the same type, its value read against 8 types now against 17 (the
   patch, its scenes, its knobs' paths and routes to them: all scaled alike) */
static void patch_env_v109(patch_t *p)
{
    static const int ID[2] = {P_G1_ENV, P_G2_ENV};
    const float sc = (float)NUM_ENVS_I / (float)NUM_ENVS_M;   /* (to 1.0.13's 17: patch_gen_v113 then to now's) */
    int j, k;
    for (j = 0; j < 2; j++) {
        int id = ID[j];
        p->p[id] = ((float)(int)(p->p[id] * (float)NUM_ENVS_I * 0.99999f) + 0.5f) / (float)NUM_ENVS_M;   /* (the middle of its type) */
        for (k = 0; k < NSCENE; k++) {
            float u = (float)p->scene[k][id] * (1.0f / 65535.0f);
            u = ((float)(int)(u * (float)NUM_ENVS_I * 0.99999f) + 0.5f) / (float)NUM_ENVS_M;
            p->scene[k][id] = (uint16_t)(u * 65535.0f + 0.5f);
        }
        for (k = 0; k < KNOB_WP; k++) { float w = (float)p->kpath[id][k] * sc; p->kpath[id][k] = (int8_t)(w < 0.0f ? w - 0.5f : w + 0.5f); }
        for (k = 0; k < MOD_SLOTS; k++) if (p->slot[k].src && p->slot[k].dst == id) p->slot[k].depth *= sc;
    }
}
/* (1.0.9) before MNPK: the Scale (six after Hijaz), Octaves (1..6 now of 1..7) and Pluck (0..1 now the upper half; under
   it Bow): each the same as it was, in the patch, its scenes, its knobs' paths and routes to it */
static float scale_v109(float u)
{
    int i = (int)(u * (float)NUM_SCALES_J * 0.99999f);
    if (i >= 17) i += 6;
    return ((float)i + 0.5f) / (float)NUM_SCALES_L;   /* (MNPL's count: 1.0.11's step follows, patch_scale_v111) */
}
static float octs_v109(float u) { return ((float)(int)(u * (float)NUM_OCTS_J * 0.99999f) + 0.5f) / 7.0f; }
/* (1.0.9) before MNPL, Octaves of 7 (1..7): 1..4 the same, 5 the keys in a row, 6 and 7 Spread 1 and 2 (of 8 now) */
static float octs_l109(float u) { return ((float)(int)(u * 7.0f * 0.99999f) + 0.5f) / 8.0f; }
static void patch_l_v109(patch_t *p)
{
    int k;
    p->p[P_OCTAVES] = octs_l109(p->p[P_OCTAVES]);
    for (k = 0; k < NSCENE; k++) {
        float u = octs_l109((float)p->scene[k][P_OCTAVES] * (1.0f / 65535.0f));
        p->scene[k][P_OCTAVES] = (uint16_t)(u * 65535.0f + 0.5f);
    }
}
static float pluck_v109(float u) { return 0.5f + 0.5f * u; }
static void patch_k_v109(patch_t *p)
{
    static const int ID[4] = {P_SCALE, P_OCTAVES, P_V1_PLUCK, P_V2_PLUCK};
    int j, k;
    for (j = 0; j < 4; j++) {
        int id = ID[j];
        float (*f)(float) = j == 0 ? scale_v109 : j == 1 ? octs_v109 : pluck_v109;
        p->p[id] = f(p->p[id]);
        for (k = 0; k < NSCENE; k++) {
            float u = f((float)p->scene[k][id] * (1.0f / 65535.0f));
            p->scene[k][id] = (uint16_t)(u * 65535.0f + 0.5f);
        }
        if (j >= 2) {                    /* (Pluck: half the travel now) */
            for (k = 0; k < KNOB_WP; k++) { float w = (float)p->kpath[id][k] * 0.5f; p->kpath[id][k] = (int8_t)(w < 0.0f ? w - 0.5f : w + 0.5f); }
            for (k = 0; k < MOD_SLOTS; k++) if (p->slot[k].src && p->slot[k].dst == id) p->slot[k].depth *= 0.5f;
        }
    }
}
/* (1.0.12) a patch from before 1.0.12: each synced LFO's rate (Hz) to the period it took at the patch's tempo (the
   patch and each scene its own), now the knob's place itself */
static void patch_lfo_v111(patch_t *p)
{
    const ParamMeta *tm = &g_param_meta[P_TEMPO];
    int j, k;
    for (k = -1; k < NSCENE; k++)
        for (j = 0; j < NUM_LFO; j++) {
            int r = P_LFO1_RATE + 3 * j, y = r + 2;
            const ParamMeta *rm = &g_param_meta[r];
            float yn = k < 0 ? p->p[y] : (float)p->scene[k][y] * (1.0f / 65535.0f);
            float rn = k < 0 ? p->p[r] : (float)p->scene[k][r] * (1.0f / 65535.0f);
            float tn = k < 0 ? p->p[P_TEMPO] : (float)p->scene[k][P_TEMPO] * (1.0f / 65535.0f);
            float hz = rm->lo * fm_exp2f(rn * fm_log2f(rm->hi / rm->lo)), bpm = tm->lo + tn * (tm->hi - tm->lo);
            float nv;
            if ((int)(yn * g_param_meta[y].hi) < 1)
                continue;                    /* (free: Hz as before) */
            nv = ((float)lfo_sync_v111(hz, bpm) + 0.5f) / (float)LFO_N_SYNC;
            if (k < 0)
                p->p[r] = nv;
            else
                p->scene[k][r] = (uint16_t)(nv * 65535.0f + 0.5f);
        }
    p->rsv[0] |= PATCH_LFO_DIV;
}

static float octs_v112(float u) { return ((float)(int)(u * 8.0f * 0.99999f) + 0.5f) / 10.0f; }
static void patch_oct_v112(patch_t *p)
{
    int k;
    p->p[P_OCTAVES] = octs_v112(p->p[P_OCTAVES]);
    for (k = 0; k < NSCENE; k++)
        p->scene[k][P_OCTAVES] = (uint16_t)(octs_v112((float)p->scene[k][P_OCTAVES] * (1.0f / 65535.0f)) * 65535.0f + 0.5f);
    p->rsv[0] |= PATCH_OCT10;
}

/* (1.0.14) a choice's value read against n0 types now against n1 (the same type: the patch, its scenes, its knobs'
   paths and routes to it), as patch_env_v109 */
static void patch_disc_v113(patch_t *p, int id, int n0, int n1)
{
    const float sc = (float)n0 / (float)n1;
    int k;
    p->p[id] = ((float)(int)(p->p[id] * (float)n0 * 0.99999f) + 0.5f) / (float)n1;
    for (k = 0; k < NSCENE; k++) {
        float u = (float)p->scene[k][id] * (1.0f / 65535.0f);
        u = ((float)(int)(u * (float)n0 * 0.99999f) + 0.5f) / (float)n1;
        p->scene[k][id] = (uint16_t)(u * 65535.0f + 0.5f);
    }
    for (k = 0; k < KNOB_WP; k++) { float w = (float)p->kpath[id][k] * sc; p->kpath[id][k] = (int8_t)(w < 0.0f ? w - 0.5f : w + 0.5f); }
    for (k = 0; k < MOD_SLOTS; k++) if (p->slot[k].src && p->slot[k].dst == id) p->slot[k].depth *= sc;
}
static void patch_gen_v113(patch_t *p)
{
    patch_disc_v113(p, P_G1_FUNC, NUM_GENS_M, NUM_GENS); patch_disc_v113(p, P_G2_FUNC, NUM_GENS_M, NUM_GENS);
    patch_disc_v113(p, P_G1_ENV, NUM_ENVS_M, NUM_ENVS); patch_disc_v113(p, P_G2_ENV, NUM_ENVS_M, NUM_ENVS);
    {   int k;                           /* the scale, by kind now (the same one; four duplicates one) */
        float u = p->p[P_SCALE];
        p->p[P_SCALE] = ((float)SCALE_V113[(int)(u * (float)NUM_SCALES_M * 0.99999f)] + 0.5f) / (float)SCALE_N;
        for (k = 0; k < NSCENE; k++) {
            u = (float)p->scene[k][P_SCALE] * (1.0f / 65535.0f);
            u = ((float)SCALE_V113[(int)(u * (float)NUM_SCALES_M * 0.99999f)] + 0.5f) / (float)SCALE_N;
            p->scene[k][P_SCALE] = (uint16_t)(u * 65535.0f + 0.5f);
        }
    }
    p->rsv[0] |= PATCH_GEN14;
}

static int patch_read(int slot, patch_t *p)
{
    int n, old;
    uint32_t m0;
    if (slot < 0 || slot >= N_PATCH)
        return 0;
    n = plat_store_load(patch_obj(slot), p, sizeof *p);
    if (n > 0 && n < (int)sizeof *p)     /* (1.2.0) saved before: no pulses set by hand */
        memset(p->pulses, 0, sizeof p->pulses);
    if (n == (int)PATCH_SIZE_11)
        n = (int)sizeof *p;
    m0 = p->magic;                       /* (1.0.11) as saved: which library its patterns are in */
    if (m0 == PATCH_MAGIC)
        p->magic = PATCH_MAGIC_L;        /* (MNPM is MNPL's layout: the steps below for MNPL, none; then 1.0.11's) */
    old = p->magic != PATCH_MAGIC_L;       /* (1.0.9: an older one's formant, Envelopes, scales, Octaves, Pluck: below) */
    if (n == (int)sizeof(patch9_t) && (p->magic == PATCH_MAGIC_9 || p->magic == PATCH_MAGIC_8) && p->nparams == NUM_PARAMS_9
        && p->nslots == MOD_SLOTS) {
        patch_up9(p);                    /* (an older patch: the patterns' and the voices' new parameters at their defaults) */
        if (p->magic == PATCH_MAGIC_9)
            p->magic = PATCH_MAGIC_G;
    } else if (n == (int)sizeof(patchF_t) && p->magic == PATCH_MAGIC_F && p->nparams == NUM_PARAMS_F && p->nslots == MOD_SLOTS) {
        patch_upF(p);                    /* (1.0.5's: wet) */
        p->magic = PATCH_MAGIC_G;
    } else if (n == (int)sizeof(patchH_t) && (p->magic == PATCH_MAGIC_H || p->magic == PATCH_MAGIC_G) && p->nparams == NUM_PARAMS_H
               && p->nslots == MOD_SLOTS) {
        patch_upH(p);                    /* (1.0.6 .. 1.0.8's: Weight 1.0.8's; a 1.0.6 or 1.0.7 one's patterns moved below) */
        if (p->magic == PATCH_MAGIC_H) p->magic = PATCH_MAGIC_L;
    } else if (n == (int)sizeof(patchM_t) && p->nparams == NUM_PARAMS_M && p->nslots == MOD_SLOTS) {
        patch_upM(p);                    /* (1.0.9 .. 1.0.13's: Partials Natural, as they sounded) */
    } else if (n == (int)sizeof(patchN_t) && p->nparams == NUM_PARAMS_N && p->nslots == MOD_SLOTS) {
        patch_upN(p);                    /* (1.0.14's: no FBAM, as they sounded) */
    } else if (n != (int)sizeof *p)
        return 0;
    if (p->nparams != NUM_PARAMS || p->nslots != MOD_SLOTS)
        return 0;
    if (p->magic == PATCH_MAGIC_8) {     /* the same BPM in the wider range (the patch and its scenes) */
        const ParamMeta *tm = &g_param_meta[P_TEMPO];
        int k;
        p->p[P_TEMPO] = fm_clampf((60.0f + 120.0f * p->p[P_TEMPO] - tm->lo) / (tm->hi - tm->lo), 0.0f, 1.0f);
        for (k = 0; k < NSCENE; k++) {
            float u = (float)p->scene[k][P_TEMPO] * (1.0f / 65535.0f);
            u = fm_clampf((60.0f + 120.0f * u - tm->lo) / (tm->hi - tm->lo), 0.0f, 1.0f);
            p->scene[k][P_TEMPO] = (uint16_t)(u * 65535.0f + 0.5f);
        }
        p->magic = PATCH_MAGIC_G;
    }
    if (p->magic == PATCH_MAGIC_G) {     /* (1.0.8) a patch of 1.0.5..1.0.7: its patterns to the same lines in the new library */
        patch_pat_old(p, 0);
        p->magic = PATCH_MAGIC_L;
    }
    if (old && p->magic == PATCH_MAGIC_L)
        patch_formant_v108(p);
    if (old && p->magic == PATCH_MAGIC_L)
        patch_env_v109(p);
    if (old && p->magic == PATCH_MAGIC_L)
        patch_k_v109(p);
    if (old && p->magic == PATCH_MAGIC_L)
        patch_l_v109(p);
    if (p->magic != PATCH_MAGIC_L)
        return 0;
    if (m0 != PATCH_MAGIC) {             /* (1.0.11) before MNPM: the scale (eight after Chromatic: the same one), and a
                                            1.0.8..1.0.10 patch's patterns to the same lines in this library */
        patch_scale_v111(p);
        if (m0 == PATCH_MAGIC_L || m0 == PATCH_MAGIC_H)
            patch_pat_old(p, 1);
    }
    if (!(p->rsv[0] & PATCH_LFO_DIV))   /* (1.0.12) saved before 1.0.12: its synced LFOs to the periods they took */
        patch_lfo_v111(p);
    if (!(p->rsv[0] & PATCH_OCT10))     /* (1.0.12) Octaves of 8 to 10: the same setting */
        patch_oct_v112(p);
    if (!(p->rsv[0] & PATCH_GEN14))     /* (1.0.14) the Motions of 12 and Envelopes of 17 to 16 and 21: the same ones */
        patch_gen_v113(p);
    p->magic = PATCH_MAGIC;
    return 1;
}

/* the power-on scale: the 1-3-5-9 hexany, unrotated, its tonic on A1 (MIDI 33) */
static void start_set(int id, float v)
{
    S.target[id] = S.base[id] = S.mod[id] = v;
}
static int name_is(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
static Scale scale_tmp __attribute__((section(".pool")));                 /* main loop only: a scale for the screen, or looked up by name */
static void start_scale(void)
{
    Scale *sc = &scale_tmp;
    int i, n = scale_count();
    for (i = 0; i < n; i++) {
        scale_get(i, sc);
        if (name_is(sc->name, "Hexany 1-3-5-9")) {
            start_set(P_SCALE, ((float)i + 0.5f) / g_param_meta[P_SCALE].hi);
            break;
        }
    }
    start_set(P_ROTATE, 0.5f / g_param_meta[P_ROTATE].hi);
    start_set(P_ROOT, (33.0f - g_param_meta[P_ROOT].lo) / (g_param_meta[P_ROOT].hi - g_param_meta[P_ROOT].lo));
}

static void scenes_from(const patch_t *p)
{
    memcpy(scene, p->scene, sizeof scene);
    memcpy(scene_macro, p->scene_macro, sizeof scene_macro);
    scene_set = p->scene_set;
    scene_cur = 0xFF;
}

static void sg_defaults(int b)            /* (1.3.0) a bank's song: In order, Auto, no scenes, no drift; Same root and
                                             mode, Glide, Glide, Loop */
{
    memset(&set.sg[b], 0, sizeof set.sg[b]);
    set.sg[b].key = 3;
    set.sg[b].tempo = 1;
    set.sg[b].change = 1;
}

static int glo_tg_valid(void);
static void glo_tg_defaults(void);
static void sg_check(int sn)
{
    int b;
    for (b = 0; b < 4; b++)
        if (sn < (int)SET_SIZE_T1 || set.sg[b].order > 3 || set.sg[b].each > 10 || set.sg[b].scenes > 2 ||
            set.sg[b].drift > 10 || set.sg[b].key > 4 || set.sg[b].tempo > 2 || set.sg[b].change > 1 || set.sg[b].end > 2)
            sg_defaults(b);
    if (sn < (int)SET_SIZE_T1 || set.in_travel > 10 || set.in_source > 3 || set.in_steer > 1) {
        set.in_seed = 1;                 /* the walk: seed 1, Travel 5, from layer 1, Keys steer on, the tempo still */
        set.in_travel = 5;
        set.in_source = 0;
        set.in_steer = 1;                /* (in_tdrift: Recall's Freedom since 1.4.0, settings version 8) */
    }
    if (sn < (int)SET_SIZE_T2 || set.in_reach > 10)
        set.in_reach = 5;                /* Reach 5 */
    if (sn < (int)sizeof set || !glo_tg_valid())
        glo_tg_defaults();               /* (the Targets list: glo.h) */
}

void app_init(void)
{
    int k;
    uint32_t i;
    int sn = plat_store_load(OBJ_SETTINGS, &set, sizeof set);
    if ((sn != (int)sizeof set && sn != (int)SET_SIZE_T2 && sn != (int)SET_SIZE_T1 && sn != (int)SET_SIZE_13 && sn != (int)SET_SIZE_12 && sn != (int)SET_SIZE_6 && sn != (int)SET_SIZE_5) || set.magic != SET_MAGIC ||
        set.style >= NUM_STYLES || set.cap_pad < 4 || set.cap_pad > MAX_VOICES ||
        set.keys_to > 3 ||
        set.midi_ch > 16 || set.last_patch >= N_PATCH || set.theme >= NTHEMES) {
        settings_defaults();
        sn = 0;                          /* (1.3.0: every later default too, the song's included) */
    }
    /* caps from older firmware (32 ringing nodes; no harmonics cap): bring them into range, keep the rest */
    set.cpu2 = 1;                        /* (the second core is always used: 1.0.4 and earlier let the Load page turn it
                                            off, and kept that) */
    if (set.ver < 5) {                   /* (settings from before 1.0.5: the keys on both layers, once) */
        set.keys_to = 2;
        set.ver = 5;
    }
    if (set.ver < 6 || sn < (int)SET_SIZE_6 || set.midi_out > 2 || set.mo_drums > 2 || set.mo_sync > 3 ||
        set.mo_floor < 12 || set.mo_floor > 36 || set.mo_rate > 5 || set.mo_ch[0] > 15 || set.mo_ch[1] > 15 ||
        set.mo_ch[2] > 15 || set.mo_ch[3] > 15)
        mo_defaults();                   /* (settings from before 1.0.6: MIDI out's defaults) */
    if (sn < (int)sizeof set || set.clk_in > 1)
        set.clk_in = 1;                  /* (1.0.12: settings from before Clock in: Follow) */
    if (set.ver < 7 || set.vel < 0 || set.vel > 3) {   /* (1.0.12: Key octave gone; its byte Velocity, Normal) */
        set.vel = 1;
        set.ver = 7;
    }
    if (sn < (int)SET_SIZE_12 || set.drum_midi > 1 || set.gen_still > 1 || set.key_lock > 1)
        set.drum_midi = set.gen_still = set.key_lock = 0;   /* (1.0.12: Drums sound, Stopped moving, Key lock off) */
    if (sn < (int)sizeof set || set.eq_cut > 4 || set.eq_bass < -9 || set.eq_bass > 6 || set.eq_mud > 9 || set.eq_air < -6
        || set.eq_air > 9) {             /* (1.0.13: the EQ flat) */
        set.eq_cut = set.eq_mud = 0;
        set.eq_bass = set.eq_air = 0;
    }
    sg_check(sn);                        /* (1.3.0) the song's and the walk's: older settings, the defaults */
    if (set.ver < 8 || RC_FREE > 100u || RC_MEM > 3u || RC_QUANT > 4u || RC_FLAGS > 3u) {
        RC_FREE = 50;                    /* (1.4.0) Recall's settings, in the bytes the 1.3.0 test builds left: Freedom 50,
                                            Memory Session, Quantize off, Learn and Keep history on */
        RC_MEM = 2;
        RC_QUANT = 0;
        RC_FLAGS = 3;
        set.rv_full = 0;
        set.ver = 8;
    }
    /* (1.0.15) the caps are no longer settings: every layer renders its full 8 voices and 16 partials a note, whatever
       older settings kept (a lowered cap there went unnoticed and thinned every patch). The bytes stay, for the layout;
       the governor still takes voices back for a while after an overrun */
    set.cap_nodes = GOV_MAX_ACTIVE;
    set.cap_pad = MAX_VOICES;
    set.cap_harm = MAX_HARM;
    mo_reset();                          /* (MIDI out: nothing held) */
    rc_start();                          /* (1.4.0) Recall: a new session, the history in flash read */
    for (k = 0; k < 128; k++)
        midi_node[k] = -1;
    for (k = 0; k < (int)NKEYS; k++)
        key_node[k] = -1;
    plat_cpu2_set(1);                    /* the second core: only now may it start (power-on, before the audio) */
    synth_init(&S, set.seed);
    S.clock = plat_ticks24;
    S.par_run = plat_cpu2_run;
    S.par_wait = plat_cpu2_wait;
    S.par_sync = plat_cpu2_sync;
    S.build_defer = 1;
    S.cap_pad_voices = set.cap_pad;
    S.cap_nodes = set.cap_nodes;
    S.cap_harm = set.cap_harm;
    S.par_on = set.cpu2 && plat_cpu2_on();
    S.keys_to = set.keys_to;
    S.drum_midi = set.drum_midi;
    S.gen_still = set.gen_still;
    S.eq_cut = set.eq_cut; S.eq_bass = set.eq_bass; S.eq_mud = set.eq_mud; S.eq_air = set.eq_air;
    voices_eq(&S);                       /* (1.0.13) the master EQ */         /* (Key lock: once the patch it starts with is in, below) */
    S.transport = 0;                     /* silent at power-on: PLAY starts the generators (the keys play at once) */
    for (i = 0; i < N_PATCH; i++) {
        uint32_t magic;
        if (plat_store_head(patch_obj((int)i), &magic, 4) == 4 && (magic == PATCH_MAGIC || magic == PATCH_MAGIC_L || magic == PATCH_MAGIC_H || magic == PATCH_MAGIC_G || magic == PATCH_MAGIC_F || magic == PATCH_MAGIC_9 || magic == PATCH_MAGIC_8))
            patch_here |= 1ull << i;
    }
    if (set.last_patch >= 0)
        bank = (uint8_t)(set.last_patch / 16);   /* the bank of the patch coming back */
    synth_set_style(&S, set.style);
    if (set.last_patch >= 0 && patch_read(set.last_patch, &pbuf)) {
        for (i = 0; i < NUM_PARAMS; i++)
            S.base[i] = S.target[i] = S.mod[i] = pbuf.p[i];
        memcpy(S.slot, pbuf.slot, sizeof S.slot);
        memcpy(S.kpath, pbuf.kpath, sizeof S.kpath);
        memcpy(S.macro, pbuf.macro, sizeof S.macro);
        memcpy(S.locked, pbuf.locked, sizeof S.locked);
        S.style = pbuf.style;
        S.seed = pbuf.seed;
        S.pulse_seed = pbuf.rsv[1];   /* (1.0.15) Linear's pulses */
        memcpy(S.rk_set, pbuf.pulses, sizeof S.rk_set);   /* (1.2.0) and those set by hand */
        S.rkf[0] = 0.0f;
        S.keys_to = pbuf.rsv[0] & PATCH_KEYS ? (uint8_t)((pbuf.rsv[0] >> 3) & 3u) : (uint8_t)synth_keys_rule(&S);   /* (1.1.0) the patch's keys */
        synth_restart(&S, pbuf.seed);
        scenes_from(&pbuf);
    } else {                             /* power-on: a fresh Groove roll, on the 1-3-5-9 hexany at A1 */
        uint32_t sd = plat_ticks24();    /* (when the boot reached here, in 24 MHz ticks, with the last roll's seed) */
        sd ^= sd >> 16;
        sd *= 0x45D9F3Bu;
        sd ^= set.seed * 0x9E3779B1u;
        sd ^= sd >> 15;
        sd %= 100000u;
        set.last_patch = -1;
        set.style = STYLE_GROOVE;
        set.seed = sd;
        synth_set_style(&S, STYLE_GROOVE);
        synth_randomize(&S, sd, 0.0f);
        start_scale();
    }
    S.key_lock = set.key_lock;
    glo_init();                          /* (1.3.0) the song: nothing playing or cued */
    params_cache_all(&S);
    engine_build(&S);                    /* here, not in the render: the audio has not started */
    S.rebuild_pending = 0;
    S.duck = S.duck_tgt = 1.0f;
    builds++;
}

/* ------------------------------------------------------------------ text --- */
static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

static void text_cpy(char *d, const char *s, int max)
{
    int i;
    for (i = 0; s[i] && i < max - 1; i++)
        d[i] = s[i];
    d[i] = 0;
}

static void int_text(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

static void fix_text(float v, int dec, char *b)
{
    int32_t sc = dec == 0 ? 1 : dec == 1 ? 10 : dec == 2 ? 100 : 1000, w, d;
    char t[12], *e;
    int neg = v < 0.0f;
    if (neg)
        v = -v;
    w = (int32_t)(v * (float)sc + 0.5f);
    *b = 0;
    if (neg && w)
        text_cat(b, "-");
    int_text(w / sc, t);
    text_cat(b, t);
    if (dec) {
        text_cat(b, ".");
        e = b;
        while (*e)
            e++;
        for (d = sc / 10; d >= 1; d /= 10)
            *e++ = (char)('0' + (w % sc / d) % 10);
        *e = 0;
    }
}

static void num_text(float v, char *b)
{
    float a = v < 0 ? -v : v;
    fix_text(v, a >= 100.0f ? 0 : a >= 10.0f ? 1 : a >= 1.0f ? 2 : 3, b);
}

static void time_text(float s, char *b)  /* seconds: ms below one */
{
    if (s < 1.0f) {
        int_text((int32_t)(s * 1000.0f + 0.5f), b);
        text_cat(b, " ms");
    } else {
        fix_text(s, s < 10.0f ? 2 : 1, b);
        text_cat(b, " s");
    }
}

static const char *const SURF_N[] = {"Plane", "Torus", "Sphere"};
static const char *const STYLE_N[] = {"Wild", "Hip-hop", "Linear", "Ambient", "Cosmic", "House", "Machine", "Breakbeat", "Funk", "Latin", "Indie",
                                      "Dub", "Afrobeat", "Gamelan", "Iqa", "Drum Kit"};
typedef char style_n_all[sizeof STYLE_N / sizeof STYLE_N[0] == NUM_STYLES ? 1 : -1];
static const char *const KEYS_N[] = {"Layer 1", "Layer 2", "Both layers", "Drums"};
static const char *const VEL_N[] = {"Soft", "Normal", "Hard", "Fixed"};   /* (1.0.12) */

/* (1.0.12) Octaves as it plays: 1..6 octaves of the scale for the generators (fewer for a wide scale: 32 notes at
   most), the keys' own notes over them; then (1.0.9) Keys in a row and Spread 1..3 (a Spread too wide for the root
   comes in a step). The series: its partials. OCT - / + and K4 step them in that order, passing over a setting that
   makes the same notes as the one before it */
static const uint8_t OCT_ORDER[10] = {0, 1, 2, 3, 8, 9, 4, 5, 6, 7};
static void octs_text(int i, char *t, int max)
{
    char u[8];
    uint8_t dg[MAX_NODES], og[MAX_NODES];
    uint16_t pp[MAX_NODES];
    int ng, n;
    float root = 440.0f * fm_exp2f((fm_floorf(S.val[P_ROOT] + 0.5f) - 69.0f) / 12.0f);
    if (i < 0) i = 0;
    if (i > 9) i = 9;
    n = node_plan(&S.scale, root, i, dg, og, pp, &ng);
    if (S.scale.series) {
        int_text(ng, u);
        text_cpy(t, u, max);
        text_cat(t, " partials");
        return;
    }
    if (i < 4 || i >= 8) {
        int deg = S.scale.n > 0 ? S.scale.n : 1;
        int_text((ng - 1) / deg, u);
        text_cpy(t, u, max);
        text_cat(t, ng - 1 > deg ? " octaves" : " octave");
        return;
    }
    {   /* the Spread it has: the octave its last note (the top register's) sits over that note's in Keys in a row */
        int deg = S.scale.n > 0 ? S.scale.n : 1, sp = n > 18 ? (int)og[18] - 18 / deg : 0;
        if (sp <= 0) {
            text_cpy(t, "Keys in a row", max);
            return;
        }
        int_text(sp, u);
        text_cpy(t, "Spread ", max);
        text_cat(t, u);
    }
}
static int octs_step(int k, int32_t det)
{
    int pos = 0, dir = det > 0 ? 1 : -1, n = det > 0 ? (int)det : (int)-det;
    uint32_t cur;
    while (pos < 9 && OCT_ORDER[pos] != k)
        pos++;
    cur = node_plan_sig(&S, k);
    while (n--) {
        int q = pos;
        do
            q += dir;
        while (q >= 0 && q < 10 && node_plan_sig(&S, OCT_ORDER[q]) == cur);
        if (q < 0 || q >= 10)
            break;
        pos = q;
        cur = node_plan_sig(&S, OCT_ORDER[pos]);
    }
    return OCT_ORDER[pos];
}
static const char *const REG_N[] = {"Octave down", "As tuned", "Octave up"};

static const char *const LFO_N[] = {"Sine", "Triangle", "Saw", "Square", "Step random", "Smooth random", "Chaos",
                                    "Rhythm", "Follower"};   /* (1.2.0: "Shape 9" before: the envelope follower) */
static const char *const NOTE_N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

static const char *pick(const char *const *tab, int n, int i) { return i >= 0 && i < n ? tab[i] : "?"; }
#define PICK(tab, i) pick(tab, (int)(sizeof tab / sizeof tab[0]), i)

/* a parameter's full name, for the screen and a screen reader */
static float norm_of(int id);
static int ui_func(int l)                     /* (1.0.14) the Motion the screen shows: its labels follow it at once */
{
    int f = (int)(norm_of(LP(l, P_G1_FUNC)) * (float)NUM_GENS);
    return f < 0 ? 0 : f >= NUM_GENS ? NUM_GENS - 1 : f;
}
static void param_name(int id, char *b, int max)
{
    const char *n = g_param_meta[id].name;
    switch (id) {
    case P_FZ_SUSTAIN: n = "Fuzz sustain"; break;
    case P_FZ_TONE: n = "Fuzz tone"; break;
    case P_FZ_MIX: n = "Fuzz mix"; break;
    case P_TEMPER: n = "Temper"; break;
    case P_RH_ENGINE: n = "Rhythm"; break;
    case P_RH_DENS: n = "Density"; break;
    case P_RH_THREES: n = S.pulse_seed ? "Pulse draw" : "Threes"; break;   /* (1.0.15: a Linear roll's drawn pulses;
                                                                     1.2.0: "Pulses" before, the Pulses tabs set each) */
    case P_RH_FINE: n = "Fine"; break;
    case P_RH_SWING: n = "Swing"; break;
    case P_RH_TURN: n = "Turn"; break;
    case P_RH_FORM: n = "Form"; break;
    case P_RH_MOTION: n = "Motion"; break;
    case P_RH_ASSIGN: n = "Drum choice"; break;
    case P_RH_SELRATE: n = "Selector"; break;
    case P_RH_FEED: n = "Feedback"; break;
    case P_RH_COUNT: n = "Kick every"; break;
    case P_RH_PULL: n = "Pull"; break;
    case P_RH_GRIP: n = "Grip"; break;
    case P_V1_CENTER: case P_V2_CENTER: n = "Formant at"; break;   /* (1.0.9: the formant, both ways) */
    case P_V1_BAND: case P_V2_BAND: n = "Formant"; break;
    case P_V1_WEIGHT: case P_V2_WEIGHT: n = "Weight"; break;
    case P_V1_TILT: case P_V2_TILT: n = "Tilt"; break;
    case P_V1_STRIDE: case P_V2_STRIDE: n = "Stride"; break;
    case P_V1_WAVE: case P_V2_WAVE: n = "Wave"; break;
    case P_V1_PHASE: case P_V2_PHASE: n = "Phase"; break;
    case P_V1_SPIN: case P_V2_SPIN: n = "Detune"; break;
    case P_V1_TONE: case P_V2_TONE: n = "Tone"; break;
    case P_V1_BLOOM: case P_V2_BLOOM: n = "Bloom"; break;
    case P_V1_WIDTH: case P_V2_WIDTH: n = "Width"; break;
    case P_D1_HOLD: case P_D2_HOLD: case P_D3_HOLD: case P_D4_HOLD: n = drum_name((id - P_D1_HOLD) / DR_STRIDE); break;
    case P_D1_VOICE: case P_D2_VOICE: case P_D3_VOICE: case P_D4_VOICE: n = "Voice"; break;
    case P_D1_ATTACK: case P_D2_ATTACK: case P_D3_ATTACK: case P_D4_ATTACK: n = "Attack"; break;
    case P_D1_CURVE: case P_D2_CURVE: case P_D3_CURVE: case P_D4_CURVE: n = "Curve"; break;
    case P_D1_BRIGHT: case P_D2_BRIGHT: case P_D3_BRIGHT: case P_D4_BRIGHT: n = "Bright"; break;
    case P_D1_SETTLE: case P_D2_SETTLE: case P_D3_SETTLE: case P_D4_SETTLE: n = "Settle"; break;
    case P_D1_SNAP: case P_D2_SNAP: case P_D3_SNAP: case P_D4_SNAP: n = "Snap"; break;
    case P_DL_TO_RV: n = "Delay into reverb"; break;
    case P_LFO_COUPLE: n = "LFO coupling"; break;
    case P_RV_FREEZE: n = "Reverb freeze"; break;
    case P_DRY: n = "Space knob does"; break;   /* (1.2.0: what the Space knob hosts: effects, or dry) */
    case P_DR_NOTES: n = "Drum notes"; break;
    case P_FLT_MORPH: n = "Filter type"; break;
    case P_FLT_CUT: n = "Filter cutoff"; break;
    case P_FLT_RES: n = "Filter resonance"; break;
    case P_ROTATE: n = "Rotation"; break;   /* (1.2.0: shorter) */
    case P_V1_LEVEL: n = "Layer 1 level"; break;
    case P_V2_LEVEL: n = "Layer 2 level"; break;
    case P_G1_A: case P_G1_B: case P_G2_A: case P_G2_B: {
        int l = id >= P_V2_CENTER;
        n = gen_ab_name(ui_func(l), id == LP(l, P_G1_B));   /* (1.0.14: the Motion shown, not the one built yet) */
    } break;
    case P_G1_RATE: case P_G2_RATE: n = ui_func(id >= P_V2_CENTER) == GEN_PERC ? "Body" : "Rate"; break;   /* (test14: Percussion's) */
    case P_DR_ON: n = "Drums"; break;
    case P_DR_LEVEL: n = "Drum level"; break;
    case P_DR_LAYER: n = "Drum layer"; break;
    case P_DR_SHAPE: n = "Shape by"; break;
    case P_DR_DEPTH: n = "Shape depth"; break;
    case P_DR_DUCK: n = "Kick duck"; break;
    case P_D1_LEVEL: case P_D2_LEVEL: case P_D3_LEVEL: case P_D4_LEVEL: n = drum_name((id - P_D1_LEVEL) / DR_STRIDE); break;
    case P_DR_ACCENT: n = "Accent"; break;
    case P_D1_DENS: case P_D2_DENS: case P_D3_DENS: case P_D4_DENS: n = drum_name((id - P_D1_DENS) / DR_STRIDE); break;
    case P_D1_SRC: case P_D2_SRC: case P_D3_SRC: case P_D4_SRC: n = drum_name((id - P_D1_SRC) / DR_STRIDE); break;
    case P_D1_PLACE: case P_D2_PLACE: case P_D3_PLACE: case P_D4_PLACE:
        n = drum_name((id - P_D1_PLACE) / DR_STRIDE); break;
    case P_D1_DECAY: case P_D2_DECAY: case P_D3_DECAY: case P_D4_DECAY: n = "Decay"; break;
    case P_G1_FUNC: case P_G2_FUNC: n = "Motion"; break;
    case P_G1_ENV: case P_G2_ENV: n = "Envelope"; break;
    case P_G1_ERATE: case P_G2_ERATE: {             /* (1.0.14: "Drum" where it picks the drum the envelope follows) */
        int ev = pint(&S, id == P_G1_ERATE ? P_G1_ENV : P_G2_ENV);
        n = ev == ENV_DRUMS ? "Drum" : "Envelope rate";
    } break;
    case P_G1_CONTOUR: case P_G2_CONTOUR: n = "Contour"; break;
    case P_G1_ROUTE: case P_G2_ROUTE: n = "Route"; break;
    case P_EVOLVE: n = "Evolve"; break;
    case P_D1_PAT: case P_D2_PAT: case P_D3_PAT: case P_D4_PAT: n = drum_name(id - P_D1_PAT); break;
    case P_D1_ROT: case P_D2_ROT: case P_D3_ROT: case P_D4_ROT: n = drum_name(id - P_D1_ROT); break;
    case P_D1_LEN: case P_D2_LEN: case P_D3_LEN: case P_D4_LEN: n = drum_name(id - P_D1_LEN); break;
    case P_D1_MUTE: case P_D2_MUTE: case P_D3_MUTE: case P_D4_MUTE: n = drum_name(id - P_D1_MUTE); break;
    case P_RH_GHOST: n = "Ghosts"; break;
    case P_RH_FILL: n = "Fills"; break;
    case P_RH_PHRASE: n = "Phrase"; break;   /* (1.0.14) */
    case P_RH_SWLEV: n = "Swing on"; break;
    case P_KEY_PULL: n = "Keys pull"; break;   /* (1.2.0: shorter) */
    case P_V1_ODDEVEN: case P_V2_ODDEVEN: n = "Odd / even"; break;
    case P_V1_PLUCK: case P_V2_PLUCK: n = "Pluck"; break;
    case P_V1_DEPTH: case P_V2_DEPTH: n = "Undertones"; break;   /* (1.2.0: shorter) */
    case P_V1_CLARITY: case P_V2_CLARITY: n = "Clarity"; break;
    case P_V1_SERIES: case P_V2_SERIES: n = "Partials"; break;   /* (1.0.14) */
    case P_G1_BAL: case P_G2_BAL: n = "Balance"; break;
    case P_D1_HPLUCK: case P_D2_HPLUCK: case P_D3_HPLUCK: case P_D4_HPLUCK: n = "Pluck"; break;
    case P_D1_OE: case P_D2_OE: case P_D3_OE: case P_D4_OE: n = drum_name(id - P_D1_OE); break;
    case P_SN_FBAM: n = drum_name(1); break;   /* (1.0.15) */
    case P_HH_FBAM: n = drum_name(2); break;
    }
    if (id >= P_LFO1_RATE && id <= P_LFO6_SYNC) {
        static const char *const W[] = {" rate", " shape", " sync"};
        char t[4] = {(char)('1' + (id - P_LFO1_RATE) / 3), 0, 0, 0};
        text_cpy(b, "LFO ", max);
        text_cat(b, t);
        text_cat(b, W[(id - P_LFO1_RATE) % 3]);
        return;
    }
    text_cpy(b, n, max);
    if (b[0] >= 'a' && b[0] <= 'z')
        b[0] = (char)(b[0] - 32);
}

static float real_of(int id, float n)
{
    const ParamMeta *m = &g_param_meta[id];
    if (n < 0.0f) n = 0.0f;
    if (n > 1.0f) n = 1.0f;
    if (m->curve == CURVE_DISC) {
        int c = (int)m->hi, i = (int)(n * (float)c);
        return (float)(i >= c ? c - 1 : i);
    }
    return m->curve == CURVE_LOG ? m->lo * fm_exp2f(n * fm_log2f(m->hi / m->lo)) : m->lo + n * (m->hi - m->lo);
}

static void value_text(int id, float n, char *b, int max)
{
    const ParamMeta *m = &g_param_meta[id];
    float v = real_of(id, n);
    int i = (int)v;
    char t[40];
    t[0] = 0;
    if (m->curve == CURVE_DISC) {
        switch (id) {
        case P_SCALE:
            scale_get(i, &scale_tmp);
            text_cpy(t, scale_tmp.name, sizeof t);
            break;
        case P_ROTATE:
            scale_get_rot(pint(&S, P_SCALE), i, &scale_tmp);
            text_cpy(t, scale_tmp.name, sizeof t);
            break;
        case P_SURFACE: text_cpy(t, PICK(SURF_N, i), sizeof t); break;
        case P_OCTAVES: octs_text(i, t, sizeof t); break;   /* (1.0.9; 1.0.12: what it gives, 5 and 6 octaves) */
        case P_G1_FUNC: case P_G2_FUNC: text_cpy(t, gen_name(i), sizeof t); break;
        case P_RH_PHRASE: text_cpy(t, phrase_name(i), sizeof t); break;
        case P_V1_SERIES: case P_V2_SERIES: { static const char *const SN[NUM_SERIES] = {"Natural", "Genus", "Wide"}; text_cpy(t, PICK(SN, i), sizeof t); } break;
        case P_G1_ENV: case P_G2_ENV: text_cpy(t, env_name(i), sizeof t); break;
        case P_G1_ERATE: case P_G2_ERATE: {   /* (1.0.14: for Drums and the hits' envelopes, which drum it follows) */
            int ev = pint(&S, id == P_G1_ERATE ? P_G1_ENV : P_G2_ENV);
            if (ev == ENV_DRUMS) { static const char *const DN[NUM_DRUMS] = {"Kick", "Snare", "Hat", "Tom"}; text_cpy(t, i < NUM_DRUMS ? DN[i] : "All drums", sizeof t); }
            else text_cpy(t, erate_name(i), sizeof t);
        } break;
        case P_DR_ON: text_cpy(t, i ? "On" : "Off", sizeof t); break;
        case P_DR_LAYER: text_cpy(t, drum_layer_name(i), sizeof t); break;
        case P_DR_SHAPE: { static const char *const SN[] = {"None", "Layer 1", "Layer 2"}; text_cpy(t, PICK(SN, i), sizeof t); } break;
        case P_D1_SRC: case P_D2_SRC: case P_D3_SRC: case P_D4_SRC: text_cpy(t, drum_src_name(i), sizeof t); break;
        case P_G1_ROUTE: case P_G2_ROUTE: {
            int l = id >= P_V2_CENTER;
            static const char *const RS[NUM_ROUTES] = {"Plays", "Moves ", "Adds to ", "Multiplies "};
            text_cpy(t, RS[i < NUM_ROUTES ? i : 0], sizeof t);
            if (i != ROUTE_PLAY) text_cat(t, l ? "1" : "2");
            if (l == 0 && i != ROUTE_PLAY && pint(&S, P_G2_ROUTE) != ROUTE_PLAY) text_cpy(t, "Plays (2 routes)", sizeof t);
        } break;
        case P_G1_POINTS: case P_G2_POINTS: int_text(i + 1, t); text_cat(t, i ? " points" : " point"); break;
        case P_V1_REG: case P_V2_REG: text_cpy(t, PICK(REG_N, i), sizeof t); break;
        case P_RH_ENGINE: text_cpy(t, rh_engine_name(i), sizeof t); break;
        case P_RH_ASSIGN: text_cpy(t, rh_assign_name(i), sizeof t); break;
        case P_RH_SELRATE: text_cpy(t, selrate_name(i), sizeof t); break;
        case P_RH_COUNT: int_text(i + 2, t); text_cat(t, " events"); break;
        case P_RV_FREEZE: case P_RV_TUNED: text_cpy(t, i ? "On" : "Off", sizeof t); break;
        case P_DRY: text_cpy(t, i ? "Shape" : "Effects", sizeof t); break;
        case P_LFO1_SHAPE: case P_LFO2_SHAPE: case P_LFO3_SHAPE: case P_LFO4_SHAPE: case P_LFO5_SHAPE:
        case P_LFO6_SHAPE: text_cpy(t, PICK(LFO_N, i), sizeof t); break;
        case P_LFO1_SYNC: case P_LFO2_SYNC: case P_LFO3_SYNC: case P_LFO4_SYNC: case P_LFO5_SYNC:
        case P_LFO6_SYNC: text_cpy(t, i ? "Tempo" : "Free", sizeof t); break;
        case P_D1_PAT: case P_D2_PAT: case P_D3_PAT: case P_D4_PAT: {  /* (the strip under it shows the steps) */
            int d = id - P_D1_PAT, k;
            if (!i) { text_cpy(t, "Linear", sizeof t); break; }
            const PatLine *L = &PAT_LIB[PAT_OFF[d] + i - 1];
            int_text(i, t); text_cat(t, " of "); { char u[6]; int_text(PAT_CNT[d], u); text_cat(t, u); }
            for (k = 0; k < 1; k++) if (L->len == 32) text_cat(t, ", 2 bars");
            if (pat_meter(L)) {          /* (1.0.11) its meter (an iqa's 18 steps 9/8; "209 of 209, 10 steps" did
                                            not fit) */
                int q = L->len == 28 ? 4 : L->len & 1 ? 1 : 2;   /* (in 8ths, two steps each: 9/8, 10/8; 28 7/4) */
                char u[6]; text_cat(t, ", ");
                int_text(L->len / q, u); text_cat(t, u); text_cat(t, q == 4 ? "/4" : q == 2 ? "/8" : "/16");
            }
        } break;
        case P_D1_ROT: case P_D2_ROT: case P_D3_ROT: case P_D4_ROT:
            if (!i) text_cpy(t, "On time", sizeof t);
            else { text_cpy(t, "+", sizeof t); { char u[6]; int_text(i, u); text_cat(t, u); } text_cat(t, i == 1 ? " 16th" : " 16ths"); }
            break;
        case P_D1_LEN: case P_D2_LEN: case P_D3_LEN: case P_D4_LEN:
            if (!i) text_cpy(t, "Its own", sizeof t);
            else { int_text(i + 1, t); text_cat(t, " steps"); }
            break;
        case P_D1_MUTE: case P_D2_MUTE: case P_D3_MUTE: case P_D4_MUTE: text_cpy(t, pmute_name(i), sizeof t); break;
        case P_RH_SWLEV: text_cpy(t, i ? "16ths" : "8ths", sizeof t); break;
        case P_KEY_PULL: text_cpy(t, i ? "On" : "Off: notes only", sizeof t); break;
        default: {
            char u[8];
            int_text(i + 1, t);
            {
                text_cat(t, " of ");
                int_text((int32_t)m->hi, u);
                text_cat(t, u);
            }
        }
        }
    } else if (id == P_G1_A || id == P_G1_B || id == P_G2_A || id == P_G2_B) {
        int l = id >= P_V2_CENTER;
        gen_ab_text(ui_func(l), id == LP(l, P_G1_B), n, t, sizeof t);
    } else if (id == P_V1_CENTER || id == P_V2_CENTER) {          /* (1.0.9) the formant's place: under the note, or a partial */
        float o = FORMANT_OCT(n);
        if (o < -1.5f) text_cpy(t, "2 octaves under", sizeof t);
        else if (o < -.5f) text_cpy(t, "Octave under", sizeof t);
        else { text_cpy(t, "Partial ", sizeof t); { char u[8]; fix_text(fm_exp2f(o), 1, u); text_cat(t, u); } }
    } else if (id == P_V1_BAND || id == P_V2_BAND) {              /* its amount: a cut under the middle, a lift over it */
        float db = FORMANT_DB(n);
        if (db > -.3f && db < .3f) text_cpy(t, "None", sizeof t);
        else { text_cpy(t, db < 0.f ? "Cut " : "Lift ", sizeof t); { char u[8]; fix_text(db < 0.f ? -db : db, 1, u); text_cat(t, u); } text_cat(t, " dB"); }
    } else if (id == P_V1_WEIGHT || id == P_V2_WEIGHT) {          /* the high notes down by, an octave; the bass up by */
        char u[8];
        /* (1.0.9: short enough for the row) "Hi -3.4 Lo +2.3": dB an octave over 350 Hz; the bass's lift, dB
           (1.0.13: half 1.0.9's, to -5.3 and +4.5) */
        fix_text(1.5f + 3.75f * n, 1, u); text_cpy(t, "Hi -", sizeof t); text_cat(t, u);
        if (n > .05f) { text_cat(t, " Lo +"); fix_text(4.5f * n, 1, u); text_cat(t, u); }
        else text_cat(t, " dB/oct");
    } else if (id == P_V1_STRIDE || id == P_V2_STRIDE) {
        float st = 1.0f + 3.0f * n;
        if (st < 1.05f) text_cpy(t, "Every partial", sizeof t);
        else if (st > 1.95f && st < 2.05f) text_cpy(t, "Odd partials", sizeof t);
        else { text_cpy(t, "Every ", sizeof t); { char u[8]; fix_text(st, 1, u); text_cat(t, u); } }
    } else if (id == P_V1_TONE || id == P_V2_TONE) {              /* where the partials stop */
        float hz = 250.0f * fm_exp2f(6.0f * n);
        if (hz < 1000.0f) { int_text((int32_t)(hz + 0.5f), t); text_cat(t, " Hz"); }
        else { fix_text(hz * 0.001f, 1, t); text_cat(t, " kHz"); }
    } else if (id == P_V1_ODDEVEN || id == P_V2_ODDEVEN || (id >= P_D1_OE && id <= P_D4_OE)) {   /* hollow .. as is .. even */
        int pc = (int)((n < .5f ? .5f - n : n - .5f) * 200.0f + 0.5f);
        if (pc < 3) text_cpy(t, (id >= P_D1_OE) ? "None" : "As is", sizeof t);
        else { text_cpy(t, n < .5f ? "Hollow " : "Even ", sizeof t); { char u[6]; int_text(pc, u); text_cat(t, u); } text_cat(t, "%"); }
    } else if (id == P_V1_PLUCK || id == P_V2_PLUCK) {   /* (1.0.9) Bow under the middle, Pluck over it: its time */
        float a = (n - .5f) * 2.0f, ms;
        if (a > -.01f && a < .01f) text_cpy(t, "Off", sizeof t);
        else {
            ms = a > 0.0f ? 1500.0f * fm_exp2f(-6.0f * a) : 1500.0f * fm_exp2f(-6.0f * (1.0f + a));
            text_cpy(t, a > 0.0f ? "Pluck " : "Bow ", sizeof t);
            if (ms < 1000.0f) { char u[8]; int_text((int32_t)(ms + 0.5f), u); text_cat(t, u); text_cat(t, " ms"); }
            else { char u[8]; fix_text(ms * 0.001f, 1, u); text_cat(t, u); text_cat(t, " s"); }
        }
    } else if (id == P_SN_FBAM || id == P_HH_FBAM) {     /* (1.0.15: it works on a Percussion layer only) */
        if (n < .005f) text_cpy(t, "Off", sizeof t); else { int_text((int32_t)(n * 100.0f + 0.5f), t); text_cat(t, "%"); }
        if (n >= .005f && ui_func(0) != GEN_PERC && ui_func(1) != GEN_PERC) text_cat(t, "  no Perc");
    } else if (id >= P_D1_HPLUCK && id <= P_D4_HPLUCK) {   /* its time */
        if (n <= .01f) text_cpy(t, "Off: the layer's", sizeof t);
        else {
            float ms = 1500.0f * fm_exp2f(-6.0f * n);
            if (ms < 1000.0f) { int_text((int32_t)(ms + 0.5f), t); text_cat(t, " ms"); }
            else { fix_text(ms * 0.001f, 1, t); text_cat(t, " s"); }
        }
    } else if (id >= P_D1_DENS && id < P_D1_DENS + NUM_DRUMS * DR_STRIDE && (id - P_D1_DENS) % DR_STRIDE == P_D1_BRIGHT - P_D1_DENS) {
        int pc = (int)((n < .5f ? .5f - n : n - .5f) * 200.0f + 0.5f);   /* (dark .. as is .. bright) */
        if (pc < 3) text_cpy(t, "As is", sizeof t);
        else { text_cpy(t, n < .5f ? "Dark " : "Bright ", sizeof t); { char u[6]; int_text(pc, u); text_cat(t, u); } text_cat(t, "%"); }
    } else if (id == P_RV_DAMP) {                    /* how long the top rings, of the rest's decay */
        text_cpy(t, "Top ", sizeof t); { char u[6]; int_text((int32_t)((1.f - .75f * n) * 100.0f + 0.5f), u); text_cat(t, u); }
        text_cat(t, "% as long");
    } else if (id == P_DR_NOTES) {                  /* (1.0.6) Follow .. Fixed */
        int pc = (int)(n * 100.0f + 0.5f);
        if (pc <= 1) text_cpy(t, "Follow", sizeof t);
        else if (pc >= 99) text_cpy(t, "Fixed (a kit)", sizeof t);
        else { char u[6]; int_text(pc, u); text_cpy(t, u, sizeof t); text_cat(t, "% fixed"); }
    } else if (id == P_G1_BAL || id == P_G2_BAL) {  /* (dark .. balanced .. bright) */
        int pc = (int)((n < .5f ? .5f - n : n - .5f) * 200.0f + 0.5f);
        if (pc < 3) text_cpy(t, "Balanced", sizeof t);
        else { text_cpy(t, n < .5f ? "Dark " : "Bright ", sizeof t); { char u[6]; int_text(pc, u); text_cat(t, u); } text_cat(t, "%"); }
    } else if (id == P_V1_CLARITY || id == P_V2_CLARITY) {
        if (n <= .001f) text_cpy(t, "Open", sizeof t);
        else { int_text((int32_t)(n * 100.0f + 0.5f), t); text_cat(t, "%"); }
    } else if (id == P_RH_SWING) {
        int pc = (int)(n * 100.0f + 0.5f);
        int_text(pc, t);
        text_cat(t, pc < 8 ? "%  straight" : pc > 58 && pc < 75 ? "%  triplet" : pc > 92 ? "%  hard" : "%");
    } else if (id == P_RH_THREES && S.pulse_seed) {     /* (1.0.15) Linear's drawn pulses: each fraction of the bar drawn
                                                           (1/k: its k), the strongest (drawn the most) first */
        int k, j, best, bk; uint8_t pk[RH_NH], cnt[33] = {0};
        rhythm_pulses_of(S.pulse_seed, pk);
        for (j = 0; j < RH_NH - 1; j++) if (pk[j] <= 32) cnt[pk[j]]++;
        for (;;) {
            for (best = 0, bk = 0, k = 1; k <= 32; k++) if (cnt[k] > best) { best = cnt[k]; bk = k; }
            if (!best) break;
            { char u[6]; if (t[0]) text_cat(t, "  "); int_text(bk, u); text_cat(t, u); }
            cnt[bk] = 0;
        }
    } else if (id == P_RH_THREES) {
        int pc = (int)(n * 100.0f + 0.5f);
        int_text(pc, t);
        text_cat(t, pc < 20 ? "%  twos" : pc > 80 ? "%  threes" : pc > 40 && pc < 60 ? "%  3 against 4" : "%");
    } else if (id == P_TEMPER) {
        int pc = (int)(n * 100.0f + 0.5f);
        if (pc < 3) text_cpy(t, "Just", sizeof t);
        else if (pc > 97) text_cpy(t, "Equal (12-tone)", sizeof t);
        else { int_text(pc, t); text_cat(t, "% toward equal"); }
    } else if (id == P_FLT_MORPH) {
        text_cpy(t, n < 0.17f ? "Low-pass" : n < 0.4f ? "Low > band" : n < 0.6f ? "Band-pass" : n < 0.83f ? "Band > high" : "High-pass", sizeof t);
    } else if (id >= P_D1_DENS && id <= P_D4_SNAP && (id - P_D1_DENS) % DR_STRIDE == P_D1_LEVEL - P_D1_DENS) {
        if (v < 0.001f) text_cpy(t, "Off", sizeof t);
        else { int db = (int)(6.0206f * fm_log2f(v) - 0.5f); int_text(db, t); text_cat(t, " dB"); }
    } else if (id >= P_D1_DENS && id <= P_D4_SNAP && (id - P_D1_DENS) % DR_STRIDE == P_D1_PLACE - P_D1_DENS) {
        int d = (id - P_D1_DENS) / DR_STRIDE;
        if (pint(&S, DP(d, P_D1_SRC)) >= DSRC_L1) {      /* following a layer: which point */
            const GenSt *g = &S.layer[pint(&S, DP(d, P_D1_SRC)) - DSRC_L1].g;
            int np = g->npts > 0 ? g->npts : 1;
            text_cpy(t, "Point ", sizeof t); { char u[6]; int_text((int)(v * (float)(np - 1) + .5f) + 1, u); text_cat(t, u); }
        } else {                                          /* the level of the hierarchy it prefers */
            static const char *const PL[] = {"Strongest", "Strong", "Middling", "Weak", "Weakest"};
            int k = (int)(v * 4.0f + 0.5f);
            text_cpy(t, PL[k < 0 ? 0 : k > 4 ? 4 : k], sizeof t);
        }
    } else if (id >= P_D1_DENS && id <= P_D4_SNAP && (id - P_D1_DENS) % DR_STRIDE == P_D1_VOICE - P_D1_DENS) {
        if (n < 0.04f) text_cpy(t, "Lowest note", sizeof t);       /* which of the layer's sounding notes it rides */
        else if (n > 0.96f) text_cpy(t, "Highest note", sizeof t);
        else { int_text((int)(n * 100.0f + 0.5f), t); text_cat(t, "% up the notes"); }
    } else if (id >= P_D1_DENS && id <= P_D4_SNAP && (id - P_D1_DENS) % DR_STRIDE == P_D1_CURVE - P_D1_DENS) {
        if (n < 0.04f) text_cpy(t, "Exponential", sizeof t);
        else if (n > 0.96f) text_cpy(t, "Straight", sizeof t);
        else { int_text((int)(n * 100.0f + 0.5f), t); text_cat(t, "% straight"); }
    } else if (id >= P_D1_DENS && id <= P_D4_SNAP && ((id - P_D1_DENS) % DR_STRIDE == P_D1_DECAY - P_D1_DENS || (id - P_D1_DENS) % DR_STRIDE == P_D1_ATTACK - P_D1_DENS
                                                      || (id - P_D1_DENS) % DR_STRIDE == P_D1_HOLD - P_D1_DENS)) {
        if (v < 0.01f && v >= 0.001f) { fix_text(v * 1000.0f, 1, t); text_cat(t, " ms"); }   /* (attacks: tenths of a ms) */
        else time_text(v, t);
    } else if ((id == P_G1_RATE || id == P_G2_RATE) && ui_func(id == P_G2_RATE) == GEN_PERC) {
        int_text((int32_t)(150.0f * fm_exp2f(3.0f * n) + 0.5f), t);   /* (test14) Percussion's Body: the damping's crossover */
        text_cat(t, n < 0.3f ? " Hz, tight" : n > 0.7f ? " Hz, a boom" : " Hz");
    } else if (id == P_G1_RATE || id == P_G2_RATE) {
        num_text(v, t);
        text_cat(t, " a bar");
    } else if (id == P_ROOT) {
        int nn = (int)(v + 0.5f);
        char o[6];
        text_cpy(t, NOTE_N[nn % 12], sizeof t);
        int_text(nn / 12 - 1, o);
        text_cat(t, o);
    } else if (id == P_TEMPO) {
        int_text((int32_t)((S.clk.bpm > 0.0f ? S.clk.bpm : v) + 0.5f), t);   /* (1.0.12: a MIDI clock's while it is followed) */
        text_cat(t, S.clk.bpm > 0.0f ? " BPM, clock" : " BPM");
    } else if (m->lo == 0.0f && (m->hi == 1.0f || m->hi == 1.5f || m->hi == 1.1f)) {
        int_text((int32_t)(v * 100.0f + 0.5f), t);
        text_cat(t, "%");
    } else if (id == P_RV_DECAY || id == P_RV_PRE) {
        time_text(v, t);
    } else if (id >= P_LFO1_RATE && id <= P_LFO6_SYNC && (id - P_LFO1_RATE) % 3 == 0 && pint(&S, id + 2)) {
        /* (1.0.12) a synced LFO's rate: the period it picks, as a fraction of a whole note (a 4/4 bar) */
        static const char *const SY[LFO_N_SYNC] = {"16/1", "8/1", "4/1", "3/1", "2/1", "1/1.", "1/1", "1/2.", "1/2",
                                                   "1/4.", "1/2T", "5/16", "1/4", "1/5", "1/8.", "1/4T", "1/8", "1/8T",
                                                   "1/16"};
        int k = (int)(n * (float)LFO_N_SYNC);
        text_cpy(t, SY[k < 0 ? 0 : k > LFO_N_SYNC - 1 ? LFO_N_SYNC - 1 : k], sizeof t);
    } else {
        num_text(v, t);
        if (id == P_FLT_CUT || (id >= P_LFO1_RATE && id <= P_LFO6_SYNC))
            text_cat(t, " Hz");
        else if (id == P_CMP_THRESH)
            text_cat(t, " dB");
        else if (id == P_CMP_ATT || id == P_CMP_REL)
            text_cat(t, " ms");
        else if (id == P_CMP_RATIO)
            text_cat(t, ":1");
    }
    if (t[0] >= 'a' && t[0] <= 'z')
        t[0] = (char)(t[0] - 32);        /* names from the engine are lower case */
    text_cpy(b, t, max);
}

/* ------------------------------------------------------------------ pages --- */
/* An item on a page is a parameter (an id), a setting (V_*) or nothing (-1). A page is a few sub-pages of four
 * items each, one item a knob: K1..K4, top to bottom. SELECT moves between the sub-pages. */
enum { V_THEME = 1000, V_VEL, V_MIDI_CH, V_MIDI_OUT, V_BT_ON, V_BT_DEV, V_BT_LINK, V_BT_AUTO,
       V_CPU2, V_PEAK, V_STYLE, V_KEYS,
       V_MX_ROUTE, V_MX_SRC, V_MX_DST, V_MX_DEPTH,
       V_MO_TUNE, V_MO_DRUMS, V_MO_SYNC, V_MO_FLOOR, V_MO_RATE, V_MO_LEVEL, V_MO_CH1, V_MO_CH2, V_MO_CHK, V_MO_CHD,
       V_MO_KIT1, V_MO_KIT2, V_MO_KIT3, V_MO_KIT4, V_CLK_IN, V_DRUM_MIDI, V_GEN_STILL, V_KEY_LOCK,
       V_EQ_CUT, V_EQ_BASS, V_EQ_MUD, V_EQ_AIR, V_UI,
       V_FE0, V_FE_LAST = V_FE0 + 35,    /* (1.2.0) the fast-edit macros, four a page */
       V_PU0, V_PU_LAST = V_PU0 + RH_NH - 1,   /* (1.2.0) the pulses, one each (Drums > Pulses) */
       V_SG_ORDER, V_SG_EACH, V_SG_SCENES, V_SG_DRIFT, V_SG_KEY, V_SG_TEMPO, V_SG_CHANGE, V_SG_END,   /* (1.3.0) the song */
       V_IN_TRAVEL, V_IN_SOURCE, V_IN_STEER, V_IN_REACH,                                             /* (1.3.0) the walk */
       V_IN_TG, V_IN_TGON, V_IN_TGAMT, V_IN_TGPACE,
       V_RC_ON, V_RC_FREE, V_RC_MEM, V_RC_QUANT, V_RC_LEARN, V_RC_KEEP, V_RC_FORGET, V_RC_ROOM,
       V_SC_SCROLL };                    /* (1.4.0) Recall's; Setup's Shortcuts: the list's place */
typedef struct { const char *name; int16_t it[4]; } sub_t;

/* (1.4.0) Setup's Shortcuts: every gesture, a line each (a heading: no second part). K1 moves through them */
static const char *const SC_L[][2] = {
    {"Anywhere", 0},
    {"PLAY", "run / stop"},
    {"PLAY held", "the performance keys"},
    {"HOME", "Perform; again, Setup"},
    {"SELECT", "tabs; on Perform, tempo"},
    {"PRESET", "the style (rolls at rest)"},
    {"ALGO", "the seed (rolls at rest)"},
    {"OCT - / +", "the octaves"},
    {"REC", "roll the sound"},
    {"REC twice", "roll everything"},
    {"REC held", "mutate: a nudge"},
    {"REC + HOME", "roll the knobs"},
    {"SAVE + HOME", "lock the knobs"},
    {"REC + a page", "roll what it holds"},
    {"SAVE + a page", "lock what it holds"},
    {"A page held", "its gestures"},
    {"LFO held + knob", "route the LFO there"},
    {"SAVE", "the patches"},
    {"SAVE + key", "save in that slot"},
    {"HOME + key", "load that slot"},
    {"SAVE + OCT+", "keep the settings"},
    {"PLAY held + white key", 0},
    {"1 - 4", "the scenes"},
    {"1 - 4 held 1 s", "store the scene"},
    {"5", "tap tempo"},
    {"6", "fill"},
    {"7", "freeze"},
    {"8", "latch"},
    {"9 - 12", "mute L1, L2, GEN, DRM"},
    {"13", "undo"},
    {"14", "panic"},
    {"15", "keys play the drums"},
    {"16", "Recall on / off"},
    {"Recall", 0},
    {"SEL: Recall", "on, Freedom, Memory"},
    {"Forget", "turn right, then SAVE"},
    {"SAVE (its tabs)", "keep new notes (stopped)"},
    {"GLO", 0},
    {"PLAY on GLO", "the song or the walk"},
    {"ALGO (Infinite)", "the next seed"},
    {"REC + GLO", "a new shuffle or seed"},
};
#define SC_N ((int)(sizeof SC_L / sizeof SC_L[0]))
#define SC_ROWS 13                       /* (the lines a screen holds) */
static uint8_t sc_top PLAT_POOL;         /* the first line shown */
static float sc_value(char *b, int max)
{
    char u[8];
    int_text(sc_top + 1, b);
    text_cat(b, " of ");
    int_text(SC_N - SC_ROWS + 1, u);
    text_cat(b, u);
    (void)max;
    return (float)sc_top / (float)(SC_N - SC_ROWS);
}
#define _ (-1)
static const sub_t SUB_SCALE[] = {
    {"Tuning", {P_SCALE, P_ROTATE, P_ROOT, P_OCTAVES}},
    {"Temper & surface", {P_TEMPER, P_SURFACE, _, _}},
    {"Recall", {V_RC_ON, V_RC_FREE, V_RC_MEM, V_RC_QUANT}},   /* (1.4.0) your playing, played back */
    {"Recall memory", {V_RC_LEARN, V_RC_KEEP, V_RC_FORGET, V_RC_ROOM}},
};
#define SEL_TAB_RC 2                     /* (1.4.0) the Recall tabs: 2 and 3 */
/* (1.3.0) ENV: both voices, Voice 1's tabs then Voice 2's (GLO is the song and the walk now), as ARP holds both
   layers */
#define V2_TAB0 5                        /* Voice 2's first tab */
static const sub_t SUB_VOICES[] = {
    {"V1 Tone", {P_V1_TONE, P_V1_TILT, P_V1_SPIN, P_V1_WAVE}},
    {"V1 Spectrum", {P_V1_CENTER, P_V1_BAND, P_V1_STRIDE, P_V1_PHASE}},   /* (1.0.9: Center and Band the formant) */
    {"V1 Voice", {P_V1_WEIGHT, P_V1_WIDTH, P_V1_REG, P_V1_LEVEL}},      /* (1.0.9: Weight; Bloom to Colour) */
    {"V1 Colour", {P_V1_ODDEVEN, P_V1_PLUCK, P_V1_DEPTH, P_V1_BLOOM}},         /* (1.0.5) */
    {"V1 Partials", {P_V1_SERIES, P_V1_CLARITY, _, _}},   /* (1.0.14: Partials; Clarity with it) */
    {"V2 Tone", {P_V2_TONE, P_V2_TILT, P_V2_SPIN, P_V2_WAVE}},
    {"V2 Spectrum", {P_V2_CENTER, P_V2_BAND, P_V2_STRIDE, P_V2_PHASE}},
    {"V2 Voice", {P_V2_WEIGHT, P_V2_WIDTH, P_V2_REG, P_V2_LEVEL}},
    {"V2 Colour", {P_V2_ODDEVEN, P_V2_PLUCK, P_V2_DEPTH, P_V2_BLOOM}},
    {"V2 Partials", {P_V2_SERIES, P_V2_CLARITY, _, _}},
};
static const sub_t SUB_METER[] = {           /* the rhythm and the drums it plays (1.2.0: in three groups, SUB_GROUPS) */
    /* Rhythm */
    {"Live", {P_RH_DENS, P_RH_SWING, P_RH_THREES, P_RH_FINE}},   /* (1.2.0) the rhythm view: Groove's knobs */
    {"Patterns", {P_D1_PAT, P_D2_PAT, P_D3_PAT, P_D4_PAT}},       /* (1.0.5: each drum's line, or Linear) */
    {"Pulses 1-4", {V_PU0, V_PU0 + 1, V_PU0 + 2, V_PU0 + 3}},     /* (1.2.0) each pulse of the drum function, by hand */
    {"Pulses 5-8", {V_PU0 + 4, V_PU0 + 5, V_PU0 + 6, V_PU0 + 7}},
    {"Pulses 9-12", {V_PU0 + 8, V_PU0 + 9, V_PU0 + 10, V_PU0 + 11}},
    {"Groove", {P_RH_DENS, P_RH_SWING, P_RH_THREES, P_RH_FINE}},
    {"Feel", {P_RH_GHOST, P_RH_FILL, P_RH_SWLEV, P_RH_PHRASE}},   /* (1.0.14: Phrase; "Pattern feel" before: Fills and Phrase
                                                                    are the linear drums' too) */
    {"Rhythm", {P_TEMPO, P_RH_ENGINE, P_RH_FORM, P_RH_TURN}},
    {"Drum choice", {P_RH_ASSIGN, P_RH_SELRATE, P_RH_FEED, P_RH_COUNT}},
    {"Lock & motion", {P_RH_PULL, P_RH_MOTION, P_EVOLVE, P_RH_GRIP}},
    /* Arrange */
    {"Drums", {P_D1_DENS, P_D2_DENS, P_D3_DENS, P_D4_DENS}},
    {"Levels", {P_D1_LEVEL, P_D2_LEVEL, P_D3_LEVEL, P_D4_LEVEL}},
    {"Mix", {P_DR_ON, P_DR_LAYER, P_DR_LEVEL, P_DR_ACCENT}},
    {"Place", {P_D1_PLACE, P_D2_PLACE, P_D3_PLACE, P_D4_PLACE}},
    {"Follow", {P_D1_SRC, P_D2_SRC, P_D3_SRC, P_D4_SRC}},
    {"Rotate", {P_D1_ROT, P_D2_ROT, P_D3_ROT, P_D4_ROT}},
    {"Length", {P_D1_LEN, P_D2_LEN, P_D3_LEN, P_D4_LEN}},
    {"Chokes", {P_D1_MUTE, P_D2_MUTE, P_D3_MUTE, P_D4_MUTE}},   /* (1.2.0: "Mutes" before: which drum each silences) */
    {"Shape, duck, notes", {P_DR_SHAPE, P_DR_DEPTH, P_DR_DUCK, P_DR_NOTES}},
    /* Sound */
    {"Kick", {P_D1_VOICE, P_D1_ATTACK, P_D1_DECAY, P_D1_CURVE}},
    {"Snare", {P_D2_VOICE, P_D2_ATTACK, P_D2_DECAY, P_D2_CURVE}},
    {"Hat", {P_D3_VOICE, P_D3_ATTACK, P_D3_DECAY, P_D3_CURVE}},
    {"Tom", {P_D4_VOICE, P_D4_ATTACK, P_D4_DECAY, P_D4_CURVE}},
    {"Hold", {P_D1_HOLD, P_D2_HOLD, P_D3_HOLD, P_D4_HOLD}},
    {"Kick sound", {P_D1_BRIGHT, P_D1_SETTLE, P_D1_SNAP, P_D1_HPLUCK}},
    {"Snare sound", {P_D2_BRIGHT, P_D2_SETTLE, P_D2_SNAP, P_D2_HPLUCK}},
    {"Hat sound", {P_D3_BRIGHT, P_D3_SETTLE, P_D3_SNAP, P_D3_HPLUCK}},
    {"Tom sound", {P_D4_BRIGHT, P_D4_SETTLE, P_D4_SNAP, P_D4_HPLUCK}},
    {"Odd / even", {P_D1_OE, P_D2_OE, P_D3_OE, P_D4_OE}},          /* (1.0.5: the hit's push on its note's colour) */
    {"FBAM", {_, P_SN_FBAM, P_HH_FBAM, _}},                         /* (1.0.15: the snare's and the hat's grit) */
};
/* (1.2.0) ARP: both layers, Layer 1's tabs then Layer 2's (EDIT is the fast edits now) */
#define L2_TAB0 5                        /* Layer 2's first tab */
static const sub_t SUB_LAYERS[] = {
    {"L1 Motion", {P_G1_FUNC, P_G1_A, P_G1_B, P_G1_RATE}},
    {"L1 Points", {P_G1_POINTS, P_G1_SPREAD, P_G1_REACH, P_G1_ENERGY}},
    {"L1 Envelope", {P_G1_ENV, P_G1_ERATE, P_G1_CONTOUR, P_G1_ROUTE}},
    {"L1 Path view", {P_PATH_SCALE, P_PATH_ROT, P_PATH_X, P_PATH_Y}},
    {"L1 Notes", {P_G1_BAL, P_KEY_PULL, _, _}},
    {"L2 Motion", {P_G2_FUNC, P_G2_A, P_G2_B, P_G2_RATE}},
    {"L2 Points", {P_G2_POINTS, P_G2_SPREAD, P_G2_REACH, P_G2_ENERGY}},
    {"L2 Envelope", {P_G2_ENV, P_G2_ERATE, P_G2_CONTOUR, P_G2_ROUTE}},
    {"L2 Notes", {P_G2_BAL, _, _, _}},
};
/* (1.2.0) EDIT: the fast edits, four macros a page (fe_ below) */
static const sub_t SUB_EDIT[] = {
    {"Drums", {V_FE0 + 0, V_FE0 + 1, V_FE0 + 2, V_FE0 + 3}},
    {"Kit", {V_FE0 + 4, V_FE0 + 5, V_FE0 + 6, V_FE0 + 7}},
    {"Sound", {V_FE0 + 8, V_FE0 + 9, V_FE0 + 10, V_FE0 + 11}},
    {"Colour", {V_FE0 + 12, V_FE0 + 13, V_FE0 + 14, V_FE0 + 15}},
    {"Envelope", {V_FE0 + 16, V_FE0 + 17, V_FE0 + 18, V_FE0 + 19}},
    {"Pitch", {V_FE0 + 20, V_FE0 + 21, V_FE0 + 22, V_FE0 + 23}},
    {"Motion", {V_FE0 + 24, V_FE0 + 25, V_FE0 + 26, V_FE0 + 27}},
    {"Space", {V_FE0 + 28, V_FE0 + 29, V_FE0 + 30, V_FE0 + 31}},
    {"Shape", {V_FE0 + 32, V_FE0 + 33, V_FE0 + 34, V_FE0 + 35}},
    {"Surface", {-1, -1, -1, -1}},     /* (1.2.0) the surface, the whole screen; the knobs Perform's */
};
#define FE_SURFACE 9                     /* (its tab) */
static const sub_t SUB_LFO[] = {             /* the matrix first: a route at a time (K1), what (K2), where (K3), how much (K4) */
    {"Routes", {V_MX_ROUTE, V_MX_SRC, V_MX_DST, V_MX_DEPTH}},   /* (1.2.0: a list; "Matrix" before) */
    {"LFO 1", {P_LFO1_RATE, P_LFO1_SHAPE, P_LFO1_SYNC, P_LFO_COUPLE}},
    {"LFO 2", {P_LFO2_RATE, P_LFO2_SHAPE, P_LFO2_SYNC, P_LFO_COUPLE}},
    {"LFO 3", {P_LFO3_RATE, P_LFO3_SHAPE, P_LFO3_SYNC, P_LFO_COUPLE}},
    {"LFO 4", {P_LFO4_RATE, P_LFO4_SHAPE, P_LFO4_SYNC, P_LFO_COUPLE}},
    {"LFO 5", {P_LFO5_RATE, P_LFO5_SHAPE, P_LFO5_SYNC, P_LFO_COUPLE}},
    {"LFO 6", {P_LFO6_RATE, P_LFO6_SHAPE, P_LFO6_SYNC, P_LFO_COUPLE}},
};
static const sub_t SUB_FX[] = {
    {"Fuzz", {P_FZ_MIX, P_FZ_SUSTAIN, P_FZ_TONE, _}},
    {"Filter", {P_FLT_CUT, P_FLT_RES, P_FLT_MORPH, _}},
    {"Delay", {P_DL_SEND, P_DL_TIME, P_DL_FB, P_DL_TONE}},
    {"Delay 2", {P_DL_TAP, P_DL_TO_RV, _, _}},
    {"Reverb", {P_RV_SEND, P_RV_SIZE, P_RV_DECAY, P_RV_DAMP}},
    {"Space", {P_RV_PRE, P_RV_MOD, P_RV_TUNED, P_RV_FREEZE}},
    {"Compressor", {P_CMP_THRESH, P_CMP_RATIO, P_CMP_ATT, P_CMP_REL}},
    {"Output", {P_CMP_MIX, P_CMP_PUMP, P_MASTER, P_DRY}},
};
/* (1.3.0) GLO: the song (the bank played as a song) and the walk (infinite mode), two groups of two tabs (glo.h) */
#define GLO_TAB_TG 1                     /* the Targets list */
#define GLO_TAB_HG 2                     /* the Harmonograph */
#define GLO_TAB_SONG 3                   /* the Song group's first tab (the Infinite group's first: infinite mode is the
                                            engine's own extension, the one to find first) */
static const sub_t SUB_GLO[] = {
    {"Infinite", {V_IN_TRAVEL, V_IN_SOURCE, V_IN_STEER, V_IN_REACH}},
    {"Targets", {V_IN_TG, V_IN_TGON, V_IN_TGAMT, V_IN_TGPACE}},   /* (a list, as the Routes: what the walk moves) */
    {"Harmonograph", {V_IN_TRAVEL, _, _, _}},
    {"Song", {V_SG_ORDER, V_SG_EACH, V_SG_SCENES, V_SG_DRIFT}},
    {"Join", {V_SG_KEY, V_SG_TEMPO, V_SG_CHANGE, V_SG_END}},
};
enum { SS_GENERAL, SS_BT, SS_LOAD, SS_KEYS };
static const sub_t SUB_SETUP[] = {
    {"General", {V_THEME, V_VEL, V_MIDI_CH, V_CLK_IN}},
    {"Bluetooth audio", {V_BT_ON, V_BT_DEV, V_BT_LINK, V_BT_AUTO}},
#ifdef MF_DIAG
    {"Load", {V_CPU2, V_PEAK, V_UI, _}},        /* (1.0.15: the caps no longer settings; 1.2.0: Screen, test builds only) */
#else
    {"Load", {V_CPU2, V_PEAK, _, _}},           /* (1.0.15: the caps no longer settings) */
#endif
    {"Keys", {V_KEYS, V_DRUM_MIDI, V_GEN_STILL, V_KEY_LOCK}},
    {"MIDI out", {V_MIDI_OUT, V_MO_TUNE, V_MO_DRUMS, V_MO_SYNC}},           /* (1.0.6) */
    {"MIDI out notes", {V_MO_FLOOR, V_MO_RATE, V_MO_LEVEL, _}},
    {"MIDI out channels", {V_MO_CH1, V_MO_CH2, V_MO_CHK, V_MO_CHD}},
    {"MIDI out drum notes", {V_MO_KIT1, V_MO_KIT2, V_MO_KIT3, V_MO_KIT4}},
    {"EQ", {V_EQ_CUT, V_EQ_BASS, V_EQ_MUD, V_EQ_AIR}},                     /* (1.0.13: one turn left of General) */
    {"Shortcuts", {V_SC_SCROLL, _, _, _}},   /* (1.4.0) every gesture (Perform's help, moved here and more): last, so
                                                no tab before it moves (one turn left of General now; EQ two) */
};
#define SS_SHORT ((int)(sizeof SUB_SETUP / sizeof SUB_SETUP[0]) - 1)
#undef _

enum { PG_HOME, PG_SCALE, PG_ENGINE, PG_EXCITE, PG_SEQ, PG_ARP, PG_LFO, PG_FX, PG_GLO, PG_SETUP, PG_PATCH, NPG };
typedef struct {
    const char *name;
    int btn;
    uint32_t secs;                       /* the sections REC + its button rolls and SAVE + its button locks */
    const sub_t *sub;
    int nsub;
} page_t;
#define NS(a) ((int)(sizeof(a) / sizeof((a)[0])))
static const page_t PAGES[NPG] = {
    {"Perform", B_HOME, ROLL_KNOBS, 0, 0},
    {"Scale", B_SEL, 1u << SEC_SCALE, SUB_SCALE, NS(SUB_SCALE)},
    {"Voices", B_ENV, 1u << SEC_VOICE1 | 1u << SEC_VOICE2, SUB_VOICES, NS(SUB_VOICES)},   /* (1.3.0: both) */
    {"Edit", B_EDIT, 0, SUB_EDIT, NS(SUB_EDIT)},   /* (1.2.0) the fast edits ("Layer 1" before: to ARP) */
    {"Drums", B_SEQ, 1u << SEC_DRUMS | 1u << SEC_METER, SUB_METER, NS(SUB_METER)},
    {"Layers", B_ARP, 1u << SEC_GEN1 | 1u << SEC_GEN2, SUB_LAYERS, NS(SUB_LAYERS)},   /* (1.2.0: both) */
    {"Modulation", B_LFO, 1u << SEC_LFO, SUB_LFO, NS(SUB_LFO)},
    {"Effects", B_FX, 1u << SEC_FX, SUB_FX, NS(SUB_FX)},
    {"Modes", B_GLO, 0, SUB_GLO, NS(SUB_GLO)},   /* (1.3.0) the song and the walk ("Voice 2" before: to ENV) */
    {"Setup", B_HOME, 0, SUB_SETUP, NS(SUB_SETUP)},
    {"Patches", B_SAVE, 0, 0, 0},        /* a SAVE tap: the banks, the slots, the settings (draw_patches) */
};

/* the performance keys, on the white keys while PLAY is held */
enum { PK_S1, PK_S2, PK_S3, PK_S4, PK_TAP, PK_FILL, PK_FREEZE, PK_LATCH, PK_MBANK, PK_MPAD, PK_MSEQ, PK_MDRUM, PK_UNDO,
       PK_PANIC, PK_DKEYS, PK_RECALL, PK_NONE };   /* (1.4.0: Recall, the 16th) */
static const char *const PK_N[] = {"Scene 1", "Scene 2", "Scene 3", "Scene 4", "Tap", "Fill", "Freeze",
                                   "Latch", "Layer 1", "Layer 2", "Generators", "Drums", "Undo", "Panic", "Drum keys",
                                   "Recall"};
static const uint8_t WK[16] = PLAT_WHITE_KEYS;

static struct {
    int page, sub[NPG], prev_page;      /* prev_page: where a SAVE tap on the Patches page goes back to */
    uint32_t btn, keys;
    uint32_t rec_t, home_t, save_t, play_t, rec_tap;   /* rec_tap: a REC tap waiting to see if a second follows */
    uint8_t rec_used, home_used, save_used, play_used;
    char msg[2][40];
    uint32_t msg_until;
    uint8_t redraw;
    int pend_id;                         /* a structural edit waits for the knob to rest: each one is a rebuild */
    float pend_v;
    uint32_t pend_t;
    uint32_t edit_t[4];
    /* performance */
    uint8_t latch, mute[4], fill, keys_prev;
    uint8_t roll_pend;                  /* 1: a style roll waits for PRESET to rest; 2: a seed for ALGO */
    uint32_t roll_t, seed_pend;
    float fill_dens, fill_rat;
    uint32_t tap_t[4];
    int ntap;
    uint32_t scene_down_t[NSCENE];       /* a scene key held a second stores the scene */
    uint8_t scene_stored[NSCENE];
    uint8_t scene_held;                  /* (1.2.0) bit k: scene key k down (its time in scene_down_t) */
    uint8_t help, help_b;                /* (1.2.0) a page button held alone: its page's gestures shown (help), which (help_b + 1) */
    uint32_t help_t;
    /* Bluetooth */
    int bt_sel;
    /* the matrix page: the route shown */
    int mx_sel;
    /* profiler */
    uint32_t pf_last[PROF_N], pf_blocks_last, pf_t;
    uint32_t pf_us[PROF_N], pf_peak_us, pf_peak_hold, pf_cpu;
} ui;
static uint32_t ui_keys_down(void) { return ui.keys; }   /* (1.4.0: Recall saves with no key down) */

#define SMALL_BAND 72                    /* (1.2.1) a 144-row middle's band: two of them, each in the canvas */
_Static_assert(240u * SMALL_BAND <= APP_CANVAS_PX, "a band must fit the canvas");
static uint32_t rng_ui = 0x1234567u;
static uint32_t rnd(void)
{
    rng_ui ^= rng_ui << 13;
    rng_ui ^= rng_ui >> 17;
    rng_ui ^= rng_ui << 5;
    return rng_ui;
}

void app_say(const char *a, const char *b)
{
    char t[84];
    text_cpy(ui.msg[0], a ? a : "", sizeof ui.msg[0]);
    text_cpy(ui.msg[1], b ? b : "", sizeof ui.msg[1]);
    ui.msg_until = plat_ms() + 1400u;
    ui.redraw = 1;
    if (ann_on()) {
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, " ");
            text_cat(t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}

static float norm_of(int id)
{
    return ui.pend_id == id ? ui.pend_v : S.target[id];
}

/* ------------------------------------------------------------------ settings items --- */
static int bt_list(int i, char *name)    /* the device list: what a scan found, else the ones remembered */
{
    int st = bta_state();
    if (st == PLAT_BTA_FOUND || st == PLAT_BTA_SCANNING)
        return bta_found(i, name);
    return bta_known(i, name);
}

static int bt_count(void)
{
    char n[17];
    int i = 0;
    while (i < 8 && bt_list(i, n))
        i++;
    return i;
}

/* ------------------------------------------------------------------ (1.2.0) fast edits --- */
/* EDIT's macros: editing shortcuts, not modulation. A macro is a set of parameters, each moved its own way and as far
   as its weight (hundredths of its range at a full turn, -100..+100). The positions start at 0, the patch as it is
   (loaded, rolled, mutated, a scene, an undo): when a macro first moves, the value of each parameter it touches is
   kept as that parameter's centre, and every parameter is then its centre plus the sum of what the macros on it ask,
   so turning back to 0 gives the patch exactly, limits or not. A parameter edited by hand takes the edit as its new
   centre. "Depth" scales every route's depth (0: none, the patch, twice). Nothing structural is on a macro (a
   rebuild a detent). State in the pool */
#define FE_N 36
#define FE_DEPTH 27                      /* Motion's Depth: the routes */
#define FE_TYPE 16                       /* (1.2.0) Envelope's Type: a step a detent */
#define FE_REG 20                        /* (Register: a step in a few) */
typedef struct { uint8_t fe, p; int8_t w; } fe_m_t;
#define FE4(f, a, w) {f, a, w}, {f, a + DR_STRIDE, w}, {f, a + 2 * DR_STRIDE, w}, {f, a + 3 * DR_STRIDE, w}
#define FE2(f, a, w) {f, a, w}, {f, LP(1, a), w}   /* (a layer-1 parameter of the first block: its layer-2 copy) */
#define FEP(f, a, w) {f, a, w}, {f, (a) + 1, w}       /* (1.2.0) one of the later ones, V1 then V2 side by side */
static const fe_m_t FE_M[] = {
    /* (1.2.0: full travel: w is how far of the way, from the patch to the end of the range, a member goes at +-100; the
       first of a macro all the way, the others in proportion. In this order, each from where the ones before left it) */
    /* Drums: Busy, Feel, Punch, Tone */
    {0, P_RH_DENS, 100}, {0, P_RH_FINE, 90}, {0, P_D1_DENS, 40}, {0, P_D2_DENS, 60}, {0, P_D3_DENS, 100}, {0, P_D4_DENS, 80},
    {0, P_RH_GHOST, 80}, {0, P_RH_FILL, 80},
    {1, P_RH_SWING, 100}, {1, P_RH_THREES, 80}, {1, P_RH_TURN, 60}, {1, P_DR_ACCENT, 60},
    FE4(2, P_D1_ATTACK, -100), FE4(2, P_D1_SNAP, 100), {2, P_DR_DEPTH, 75}, {2, P_DR_DUCK, 75}, {2, P_RH_GRIP, 50},
    {2, P_D1_CURVE, -60}, {2, P_D2_CURVE, -60}, {2, P_D3_CURVE, -60}, {2, P_D4_CURVE, -60},
    {3, P_D1_BRIGHT, 100}, {3, P_D2_BRIGHT, 100}, {3, P_D3_BRIGHT, 100}, {3, P_D4_BRIGHT, 100},
    {3, P_D1_OE, 75}, {3, P_D2_OE, 75}, {3, P_D3_OE, 75}, {3, P_D4_OE, 75},
    {3, P_D1_HPLUCK, 75}, {3, P_D2_HPLUCK, 75}, {3, P_D3_HPLUCK, 75}, {3, P_D4_HPLUCK, 75},
    {3, P_SN_FBAM, 100}, {3, P_HH_FBAM, 100},
    /* Kit: Ring, Weight, Wander, Notes */
    FE4(4, P_D1_DECAY, 100), FE4(4, P_D1_HOLD, 75), FE4(4, P_D1_SETTLE, 75),
    {5, P_D1_LEVEL, 100}, {5, P_D2_LEVEL, -35}, {5, P_D3_LEVEL, -100}, {5, P_D4_LEVEL, 85},
    {6, P_RH_FORM, 100}, {6, P_RH_MOTION, 100}, {6, P_RH_FEED, 80}, {6, P_EVOLVE, 80}, {6, P_RH_PULL, 60},
    {7, P_DR_NOTES, 100}, {7, P_D1_VOICE, -60}, {7, P_D2_VOICE, 30}, {7, P_D3_VOICE, 60}, {7, P_D4_VOICE, 20},
    /* Sound (both voices): Bright, Body, Pluck, Width */
    FE2(8, P_V1_TONE, 100), FE2(8, P_V1_TILT, 100), FE2(8, P_V1_CENTER, 75), FE2(8, P_V1_BLOOM, 75),
    FEP(9, P_V1_WEIGHT, 100), FEP(9, P_V1_DEPTH, 100), FE2(9, P_V1_BAND, 75),
    FEP(10, P_V1_PLUCK, 100), FE2(10, P_V1_PHASE, 40),
    FE2(11, P_V1_WIDTH, 100), FE2(11, P_V1_SPIN, 80), FE2(11, P_V1_WAVE, 60),
    /* Colour: Hollow, Formant, Layers, Balance */
    FEP(12, P_V1_ODDEVEN, 100), FE2(12, P_V1_STRIDE, 60),
    FE2(13, P_V1_CENTER, 100), FE2(13, P_V1_BAND, -75),
    {14, P_V1_LEVEL, -100}, {14, P_V2_LEVEL, 100},
    {15, P_G1_BAL, 100}, {15, P_G2_BAL, 100},
    /* Envelope (both layers, each from its own): Type (a step a detent, within its kind: FE_TYPE), Length, Curve, Energy */
    {16, P_G1_ENV, 100}, {16, P_G2_ENV, 100},
    {17, P_G1_ERATE, -100}, {17, P_G2_ERATE, -100},
    {18, P_G1_CONTOUR, 100}, {18, P_G2_CONTOUR, 100},
    {19, P_G1_ENERGY, 100}, {19, P_G2_ENERGY, 100},
    /* Pitch: Register, Place, Span, Points */
    FE2(20, P_V1_REG, 100),
    {21, P_PATH_X, 100}, {21, P_PATH_Y, 70},
    {22, P_PATH_SCALE, 100}, {22, P_PATH_ROT, 50},
    {23, P_G1_POINTS, 100}, {23, P_G2_POINTS, 100},
    /* Motion (both layers): Speed (the LFOs too), Spread, Character, (Depth: the routes) */
    {24, P_G1_RATE, 100}, {24, P_G2_RATE, 100}, {24, P_LFO1_RATE, 75}, {24, P_LFO2_RATE, 75}, {24, P_LFO3_RATE, 75},
    {24, P_LFO4_RATE, 75}, {24, P_LFO5_RATE, 75}, {24, P_LFO6_RATE, 75},
    {25, P_G1_SPREAD, 100}, {25, P_G2_SPREAD, 100}, {25, P_G1_REACH, 100}, {25, P_G2_REACH, 100},
    {26, P_G1_A, 100}, {26, P_G1_B, 100}, {26, P_G2_A, 100}, {26, P_G2_B, 100},
    /* Space: Wet, Size, Echo, Dirt */
    {28, P_RV_SEND, 100}, {28, P_DL_SEND, 100}, {28, P_DL_TO_RV, 75},
    {29, P_RV_SIZE, 100}, {29, P_RV_DECAY, 100}, {29, P_RV_PRE, 75}, {29, P_RV_MOD, 75}, {29, P_RV_DAMP, -75},
    {30, P_DL_FB, 100}, {30, P_DL_TIME, 75}, {30, P_DL_TONE, 50},
    {31, P_FZ_MIX, 100}, {31, P_FZ_SUSTAIN, 100}, {31, P_FZ_TONE, 75},
    /* Shape: Filter, Resonance, Glue, Pump */
    {32, P_FLT_CUT, 100}, {32, P_FLT_MORPH, 75},
    {33, P_FLT_RES, 100},
    {34, P_CMP_THRESH, -100}, {34, P_CMP_RATIO, 100}, {34, P_CMP_MIX, 75},
    {35, P_CMP_PUMP, 100}, {35, P_CMP_ATT, 40}, {35, P_CMP_REL, -60},
};
#undef FE4
#undef FE2
#undef FEP
#define FE_NM ((int)(sizeof FE_M / sizeof FE_M[0]))
static const char *const FE_NAME[FE_N] = {"Busy", "Feel", "Punch", "Tone", "Ring", "Weight", "Wander", "Notes",
                                          "Bright", "Body", "Pluck", "Width", "Hollow", "Formant", "Layers", "Balance",
                                          "Type", "Length", "Curve", "Energy", "Register", "Place", "Span", "Points",
                                          "Speed", "Spread", "Character", "Depth", "Wet", "Size", "Echo", "Dirt",
                                          "Filter", "Resonance", "Glue", "Pump"};
static int8_t fe_pos[FE_N] PLAT_POOL;    /* -100..+100 */
static float fe_c[NUM_PARAMS] PLAT_POOL;      /* the centres (exact: back at 0, the patch to the bit) */
static uint8_t fe_cap[(NUM_PARAMS + 7) / 8] PLAT_POOL;
static int8_t fe_dc[MOD_SLOTS] PLAT_POOL;     /* the routes' depths at Depth's centre, percent */
static uint8_t fe_dcap PLAT_POOL;

static uint8_t fe_gen;                   /* (1.3.0) fe_reset's count: the walk's shares start again from 0 (glo.h) */
static void fe_reset(void)               /* the patch as it is now: every macro at 0 */
{
    fe_gen++;
    memset(fe_pos, 0, sizeof fe_pos);
    memset(fe_cap, 0, sizeof fe_cap);
    fe_dcap = 0;
}

/* (1.2.0) Type: the envelopes in two kinds, each in order from struck to held; a layer steps within its own */
static const uint8_t ENV_SHAPES[] = {ENV_STRIKE, ENV_PLUCK, ENV_PIANO, ENV_PULSE, ENV_BRASS, ENV_ORGAN, ENV_BOWED,
                                     ENV_SWELL, ENV_PAD, ENV_REVERSE};
static const uint8_t ENV_FOLLOW[] = {ENV_DRUMS, ENV_SSTRIKE, ENV_STREAM, ENV_SPEED, ENV_PASS, ENV_HEIGHT, ENV_HOLD};
static float fe_env_step(float c, int pos)   /* the envelope at c (normalized), pos/100 of its kind's length on */
{
    int e = (int)(c * (float)NUM_ENVS), i, k, n = (int)sizeof ENV_SHAPES, st;
    const uint8_t *L = ENV_SHAPES;
    if (e >= NUM_ENVS) e = NUM_ENVS - 1;
    for (k = -1, i = 0; i < n; i++) if (L[i] == e) k = i;
    if (k < 0) {
        L = ENV_FOLLOW;
        n = (int)sizeof ENV_FOLLOW;
        for (i = 0; i < n; i++) if (L[i] == e) k = i;
        if (k < 0) return c;
    }
    st = (pos * (n - 1) + (pos < 0 ? -50 : 50)) / 100;
    k = clamp(k + st, 0, n - 1);
    return ((float)L[k] + 0.5f) / (float)NUM_ENVS;
}

static float fe_val(int p)               /* parameter p as the macros have it now: from its centre, each in turn */
{
    int i;
    float v = fe_c[p];
    for (i = 0; i < FE_NM; i++) {
        int pos = fe_pos[FE_M[i].fe];
        float a;
        if (FE_M[i].p != p || !pos)
            continue;
        if (FE_M[i].fe == FE_TYPE) {
            v = fe_env_step(v, pos);
            continue;
        }
        a = (float)pos * (float)FE_M[i].w * 1e-4f;    /* -1..1: how far, and which way */
        v += a > 0.0f ? (1.0f - v) * a : v * a;
    }
    if ((p == P_G1_POINTS || p == P_G2_POINTS) && v > g_param_meta[p].rhi && v > fe_c[p])   /* (Points: no further
                                                                     than a roll goes, the patch's own count aside: the CPU) */
        v = fe_c[p] > g_param_meta[p].rhi ? fe_c[p] : g_param_meta[p].rhi;
    return fm_clampf(v, 0.0f, 1.0f);
}

static void fe_rebase(int p, float nv)   /* an edit by hand: the centre that, the macros as they are, gives it */
{
    int i;
    if (p < 0 || p >= NUM_PARAMS || !(fe_cap[p >> 3] >> (p & 7) & 1u))
        return;
    for (i = FE_NM - 1; i >= 0; i--) {   /* (undone in the reverse order) */
        int pos = fe_pos[FE_M[i].fe];
        float a;
        if (FE_M[i].p != p || !pos)
            continue;
        if (FE_M[i].fe == FE_TYPE) {      /* (a step: the centre the steps back from the hand's choice) */
            nv = fe_env_step(nv, -pos);
            continue;
        }
        a = (float)pos * (float)FE_M[i].w * 1e-4f;
        if (a >= 0.999f || a <= -0.999f)  /* (all the way: the centre can't be told; kept) */
            return;
        nv = a > 0.0f ? (nv - a) / (1.0f - a) : nv / (1.0f + a);
    }
    fe_c[p] = fm_clampf(nv, 0.0f, 1.0f);
}

static void fe_set(int f, int pos, int send)   /* macro f to pos: its parameters (and Depth's routes) follow; the
                                                   engine told (C_FE) unless send is 0 (a roll: one for all after) */
{
    int i;
    if (pos > 100) pos = 100;
    if (pos < -100) pos = -100;
    if (f == FE_DEPTH) {
        if (!fe_dcap) {
            for (i = 0; i < MOD_SLOTS; i++)
                fe_dc[i] = (int8_t)(S.slot[i].depth * 100.0f + (S.slot[i].depth < 0.0f ? -0.5f : 0.5f));
            fe_dcap = 1;
        }
        fe_pos[f] = (int8_t)pos;
        for (i = 0; i < MOD_SLOTS; i++) {
            ModSlot m = S.slot[i];
            float dv;
            if (!m.src)
                continue;
            dv = fm_clampf((float)fe_dc[i] * 0.01f * (1.0f + (float)pos * 0.01f), -1.0f, 1.0f);
            dv = (float)(int32_t)(dv * 100.0f + (dv < 0.0f ? -0.5f : 0.5f)) * 0.01f;
            cmd(C_SLOT, (uint32_t)i, (uint32_t)m.src << 8 | m.dst, dv, 0);
            S.slot[i].depth = dv;
        }
        scene_cur = 0xFF;
        return;
    }
    for (i = 0; i < FE_NM; i++) {        /* the centres of the ones it touches, kept on its first move */
        int p = FE_M[i].p;
        if (FE_M[i].fe != f || (fe_cap[p >> 3] >> (p & 7) & 1u))
            continue;
        fe_c[p] = ui.fill && p == P_G1_ENERGY ? ui.fill_dens : ui.fill && p == P_G2_ENERGY ? ui.fill_rat
                : norm_of(p);            /* (a fill held: the energy under it, not its boost) */
        fe_cap[p >> 3] |= (uint8_t)(1u << (p & 7));
    }
    fe_pos[f] = (int8_t)pos;
    for (i = 0; i < FE_NM; i++) {
        int p = FE_M[i].p;
        float v;
        if (FE_M[i].fe != f || g_param_meta[p].structural)
            continue;
        v = fe_val(p);                   /* (all at 0: the centre itself, to the bit) */
        S.target[p] = v;
    }
    if (send)                            /* one command, however many parameters (the queue holds 64 a block) */
        cmd(C_FE, (uint32_t)f, 0, 0.0f, 0);
    scene_cur = 0xFF;
}

/* (the render's, C_FE) the parameters of fast edit f (255: all) take the values the screen wrote: as a C_PARAM each */
static void fe_commit(uint32_t f)
{
    int i;
    for (i = 0; i < FE_NM; i++) {
        int p = FE_M[i].p;
        if ((f == 255u || FE_M[i].fe == f) && !g_param_meta[p].structural)
            S.base[p] = S.target[p];
    }
}

static int fe_locked(int f)              /* a macro reaching a locked section: a roll leaves it */
{
    int i;
    if (f == FE_DEPTH)
        return S.locked[SEC_LFO];
    for (i = 0; i < FE_NM; i++)
        if (FE_M[i].fe == f && S.locked[g_param_meta[FE_M[i].p].section])
            return 1;
    return 0;
}

static uint32_t rnd(void);
static void undo_snapshot(void);
static void fe_roll(int page)            /* REC + EDIT: the page's four (on EDIT), else all, at random from the patch */
{
    int f, n = 0;
    undo_snapshot();
    for (f = page < 0 ? 0 : page * 4; f < (page < 0 ? FE_N : page * 4 + 4); f++) {
        int a = 15 + (int)(rnd() % 36u);   /* (full travel: 15..50 of the way) */
        if (fe_locked(f))
            continue;
        fe_set(f, rnd() & 1u ? a : -a, 0);
        n++;
    }
    cmd(C_FE, 255, 0, 0.0f, 0);
    app_say(page < 0 ? "Fast edits rolled" : "Macros rolled", n ? "turn back to 0 for the patch" : "locked");
}

/* ------------------------------------------------------------------ the matrix page --- */
/* 24 routes, a source to a destination at a depth (-100..+100% of the destination's range; on a knob, of its turn).
 * The sources in the engine's order; the destinations: the four knobs, then the LFOs, the layers' generators, the
 * voices, the drums, the rhythm, the effects (every parameter the matrix may move but the master level). */
static const char *const MXS_N[] = {"None", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "LFO 5", "LFO 6", "Timbre knob",
                                    "Groove knob", "Space knob", "Motion knob", "Output level", "Layer 1 onsets",
                                    "Random (a bar)", "Path X", "Path Y", "Velocity", "Layer 1 motion", "Layer 2 motion"};
typedef char mxs_n_check[sizeof MXS_N / sizeof MXS_N[0] == NUM_SRC ? 1 : -1];
static const char *const MXS_S[] = {"None", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "LFO 5", "LFO 6", "Timbre",   /* (1.2.0) */
                                    "Groove", "Space", "Motion", "Output", "L1 onsets", "Random", "Path X", "Path Y",
                                    "Velocity", "L1 motion", "L2 motion"};   /* (the lists': short) */
typedef char mxs_s_check[sizeof MXS_S / sizeof MXS_S[0] == NUM_SRC ? 1 : -1];
static uint8_t mx_dl[MOD_NUM_DST];
static int mx_ndl;

static void mx_list(void)
{
    static const uint8_t ORD[] = {SEC_LFO, SEC_GEN1, SEC_GEN2, SEC_VOICE1, SEC_VOICE2, SEC_DRUMS, SEC_METER, SEC_FX, SEC_SCALE};
    int k, i, n = 0;
    if (mx_ndl)
        return;
    for (k = 0; k < NUM_MACRO; k++)
        mx_dl[n++] = (uint8_t)(MOD_DST_KNOB + k);
    for (k = 0; k < (int)sizeof ORD; k++)
        for (i = 0; i < NUM_PARAMS; i++)
            if (g_param_meta[i].section == ORD[k] && g_param_meta[i].moddable && i != P_MASTER)
                mx_dl[n++] = (uint8_t)i;
    mx_ndl = n;
}

static int mx_index(int dst)
{
    int i;
    mx_list();
    for (i = 0; i < mx_ndl; i++)
        if (mx_dl[i] == dst)
            return i;
    return -1;
}

static void cat_lower(char *b, const char *t)
{
    char u[32];
    text_cpy(u, t, sizeof u);
    if (u[0] >= 'A' && u[0] <= 'Z')
        u[0] = (char)(u[0] + 32);
    text_cat(b, u);
}

/* a destination's name with its place: "Kick decay", "LFO 3 rate", "Layer 2 rate", "Space knob" */
static void mx_dst_name(int d, char *b, int max)
{
    char t[32];
    const char *pre = 0;
    if (d >= MOD_DST_KNOB && d < MOD_NUM_DST) {
        text_cpy(b, knob_name(d - MOD_DST_KNOB), max);
        text_cat(b, " knob");
        return;
    }
    if (d < 0 || d >= NUM_PARAMS) {
        text_cpy(b, "-", max);
        return;
    }
    param_name(d, t, sizeof t);
    switch (g_param_meta[d].section) {
    case SEC_VOICE1: pre = d == P_V1_LEVEL ? 0 : "Voice 1 "; break;
    case SEC_VOICE2: pre = d == P_V2_LEVEL ? 0 : "Voice 2 "; break;
    case SEC_GEN1: pre = d >= P_PATH_SCALE && d <= P_PATH_Y ? 0 : "Layer 1 "; break;
    case SEC_GEN2: pre = "Layer 2 "; break;
    case SEC_METER: pre = "Rhythm "; break;
    case SEC_DRUMS:
        {   /* a drum's own: its name, then what (the per-drum blocks, the patterns' and the hits' colour by fours) */
            int dn = d >= P_D1_DENS && d < P_D1_DENS + NUM_DRUMS * DR_STRIDE ? (d - P_D1_DENS) / DR_STRIDE
                   : d >= P_D1_PAT && d <= P_D4_MUTE ? (d - P_D1_PAT) % NUM_DRUMS
                   : d >= P_D1_OE && d <= P_D4_HPLUCK ? (d - P_D1_OE) % NUM_DRUMS
                   : d == P_SN_FBAM ? 1 : d == P_HH_FBAM ? 2 : -1;
            if (dn >= 0) {
                text_cpy(b, drum_name(dn), max);
                text_cat(b, " ");
                cat_lower(b, g_param_meta[d].name);
                return;
            }
        }
        pre = d == P_DR_ACCENT ? "Drum " : 0;
        break;
    case SEC_LFO:
        if (d != P_LFO_COUPLE) {
            char u[4];
            int_text((d - P_LFO1_RATE) / (P_LFO2_RATE - P_LFO1_RATE) + 1, u);
            text_cpy(b, "LFO ", max);
            text_cat(b, u);
            text_cat(b, " rate");
            return;
        }
        break;
    }
    if (pre) {
        text_cpy(b, pre, max);
        cat_lower(b, t);
    } else
        text_cpy(b, t, max);
}

/* (1.2.0) the routes list: the routes in use in slot order, then the first empty slot ("+ New route"). The route
   shown (ui.mx_sel) is always one of them */
static int mx_first_empty(void)
{
    int i;
    for (i = 0; i < MOD_SLOTS; i++)
        if (!S.slot[i].src)
            return i;
    return -1;
}

static void mx_norm(void)
{
    int fe = mx_first_empty();
    if (ui.mx_sel >= MOD_SLOTS)
        ui.mx_sel = 0;
    if (!S.slot[ui.mx_sel].src && fe >= 0 && ui.mx_sel != fe)
        ui.mx_sel = (uint8_t)fe;
}

static int mx_order(int *list)           /* (1.2.0) the Routes list: the routes in use, then "+ New route" last
                                             (wherever the first empty slot is among them); its length */
{
    int i, n = 0, fe = mx_first_empty();
    for (i = 0; i < MOD_SLOTS; i++)
        if (S.slot[i].src)
            list[n++] = i;
    if (fe >= 0)
        list[n++] = fe;
    return n;
}

static void mx_step(int d)
{
    int list[MOD_SLOTS], n, i, at = 0;
    mx_norm();
    n = mx_order(list);
    for (i = 0; i < n; i++)
        if (list[i] == ui.mx_sel)
            at = i;
    at += d;
    if (at >= 0 && at < n)
        ui.mx_sel = (uint8_t)list[at];
}

static int mx_count(void)
{
    int i, n = 0;
    for (i = 0; i < MOD_SLOTS; i++)
        n += S.slot[i].src != 0;
    return n;
}

static void depth_text(float v, char *b, int max)   /* "+31%", "-20%" */
{
    char u[8];
    int32_t pc = (int32_t)(v * 100.0f + (v < 0.0f ? -0.5f : 0.5f));
    text_cpy(b, pc > 0 ? "+" : "", max);
    int_text(pc, u);
    text_cat(b, u);
    text_cat(b, "%");
}

/* an edit to the route shown: sent to the engine, and written here so the screen (and the next turn) sees it at once
 * (depth, then destination, then source: an interrupt between them sees, for a tick, a route that could have been) */
static void mx_edit(int it, int32_t det)
{
    ModSlot m;
    mx_norm();
    m = S.slot[ui.mx_sel];
    int d = det > 0 ? 1 : -1;
    mx_list();
    if (it == V_MX_SRC) {
        int was = m.src;
        m.src = (uint8_t)clamp((int)m.src % NUM_SRC + d, 0, NUM_SRC - 1);
        if (!was && m.src) {             /* a new route: somewhere to go, and enough to hear */
            if (mx_index(m.dst) < 0)
                m.dst = mx_dl[0];
            if (m.depth == 0.0f)
                m.depth = 0.25f;
        }
    } else if (!m.src) {
        return;
    } else if (it == V_MX_DST) {
        int i = mx_index(m.dst);
        i = i < 0 ? 0 : clamp(i + (det > 1 || det < -1 ? 4 * d : d), 0, mx_ndl - 1);
        m.dst = mx_dl[i];
    } else {
        float v = m.depth + (float)det * (det > 1 || det < -1 ? 0.05f : 0.01f);
        v = fm_clampf(v, -1.0f, 1.0f);
        m.depth = (float)(int32_t)(v * 100.0f + (v < 0.0f ? -0.5f : 0.5f)) * 0.01f;   /* whole percents */
    }
    cmd(C_SLOT, (uint32_t)ui.mx_sel, (uint32_t)m.src << 8 | m.dst, m.depth, 0);
    fe_dcap = 0;                         /* (1.2.0) a route by hand: Depth's centre from here */
    fe_pos[FE_DEPTH] = 0;
    S.slot[ui.mx_sel].depth = m.depth;
    S.slot[ui.mx_sel].dst = m.dst;
    BARRIER();
    S.slot[ui.mx_sel].src = m.src;
}

/* (1.2.0) Setup > Load's Screen: the slowest screen update and the longest gap between two input passes (the main
   loop's), microseconds; in the pool, not the RAM the platform is short of */
static uint32_t ui_draw_max PLAT_POOL, ui_gap_max PLAT_POOL;
static uint8_t ui_part PLAT_POOL;        /* (1.4.0) this frame redraws what moves alone (the 10-a-second frames between full
                                            ones, at least one a second): Perform's surface and chips, GLO's and the LFOs'
                                            first band (their second, the settings, stays as it was) */
static void ms_text(uint32_t us, char *b)   /* microseconds as milliseconds, one decimal */
{
    char u[4] = {'.', 0, 0, 0};
    uint32_t d = (us + 50u) / 100u;
    int_text((int32_t)(d / 10u), b);
    u[1] = (char)('0' + d % 10u);
    text_cat(b, u);
}

/* (1.3.0) GLO's (glo.h) */
static void glo_item_name(int it, char *b, int max);
static float glo_item_value(int it, char *b, int max);
static void glo_edit(int it, int d);
/* (1.4.0) Recall's items (SEL: Recall, Recall memory) */
static float rc_item_value(int it, char *b, int max)
{
    static const char *const RC_MN[4] = {"5 min", "30 min", "Session", "All"};
    static const char *const RC_QN[5] = {"Off", "1/16", "1/8", "1/8T", "1/4"};
    char u[16];
    switch (it) {
    case V_RC_ON:
        text_cpy(b, rc_is_on() ? (rp.playing ? "On, playing" : "On") : rc.notes < 4u ? "Off (nothing yet)" : "Off", max);
        return -1.0f;
    case V_RC_FREE: int_text((int32_t)RC_FREE, b); return (float)RC_FREE * 0.01f;
    case V_RC_MEM: text_cpy(b, RC_MN[RC_MEM & 3u], max); return -1.0f;
    case V_RC_QUANT: text_cpy(b, RC_QN[RC_QUANT % 5u], max); return -1.0f;
    case V_RC_LEARN: text_cpy(b, RC_LEARN ? "On" : "Off", max); return -1.0f;
    case V_RC_KEEP: text_cpy(b, rc.foreign ? "Off (other data)" : RC_KEEP ? "On" : "Off", max); return -1.0f;
    case V_RC_FORGET: text_cpy(b, rc.forget_arm ? "SAVE to forget" : "-", max); return -1.0f;
    case V_RC_ROOM:
        if (rc.foreign) {
            text_cpy(b, "Other data", max);
            return -1.0f;
        }
        int_text((int32_t)rc.notes, b);
        text_cat(b, rc.notes == 1u ? " note" : " notes");
        if (rc.tn) {
            int_text((int32_t)rc_unsaved(), u);
            text_cat(b, ", ");
            text_cat(b, u);
            text_cat(b, " new");
        }
        return (float)rc.nord / (float)RC_NSEC;
    }
    return -1.0f;
}
static void rc_edit(int it, int d)
{
    switch (it) {
    case V_RC_ON: rc_switch(d > 0); break;
    case V_RC_FREE: RC_FREE = (uint8_t)clamp((int)RC_FREE + d, 0, 100); set_dirty = 1; break;
    case V_RC_MEM: RC_MEM = (uint8_t)clamp((int)RC_MEM + d, 0, 3); set_dirty = 1; break;
    case V_RC_QUANT: RC_QUANT = (uint8_t)clamp((int)RC_QUANT + d, 0, 4); set_dirty = 1; break;
    case V_RC_LEARN: RC_FLAGS = (uint8_t)(d > 0 ? RC_FLAGS | 1u : RC_FLAGS & ~1u); set_dirty = 1; break;
    case V_RC_KEEP: RC_FLAGS = (uint8_t)(d > 0 ? RC_FLAGS | 2u : RC_FLAGS & ~2u); set_dirty = 1; break;
    case V_RC_FORGET:
        rc.forget_arm = d > 0;
        rc.forget_t = plat_ms();
        break;
    default: return;
    }
    ui.redraw = 1;
}
static void glo_pause(void);
static void glo_saved(void);
static void glo_bank(void);
static void glo_key_steer(int k, uint32_t vel);
static int glo_dropping(void);
static int8_t glo_load_pend;

static void item_name(int it, char *b, int max)
{
    static const char *const N[] = {"Color theme", "Velocity", "MIDI channel", "Notes", "Bluetooth",
                                    "Device", "Connection", "Auto reconnect", "Second core",   /* (1.2.0: shorter names) */
                                    "Peak", "Style", "Keys play", "Route", "Source", "Destination",
                                    "Depth", "Tuning", "Drums", "Knobs and clock", "Note floor", "Notes a second",
                                    "Level", "Layer 1 channel", "Layer 2 channel", "Keys channel", "Drums channel",
                                    "Kick note", "Snare note", "Hat note", "Tom note", "Clock in",
                                    "Drums", "Stopped", "Key lock", "Low cut", "Bass", "Mud", "Air", "Screen"};
    typedef char n_fits[sizeof N / sizeof N[0] == V_UI - V_THEME + 1 ? 1 : -1];   /* (a name for every item, in order) */
    if (it >= V_PU0 && it <= V_PU_LAST) {   /* (1.2.0) Pulse 1 .. 11; the 12th the off-beat (Swing moves it) */
        char u[4];
        if (it == V_PU_LAST)
            text_cpy(b, "Off-beat", max);
        else {
            int_text(it - V_PU0 + 1, u);
            text_cpy(b, "Pulse ", max);
            text_cat(b, u);
        }
    } else if (it >= V_FE0 && it <= V_FE_LAST)
        text_cpy(b, FE_NAME[it - V_FE0], max);
    else if (it >= V_SG_ORDER && it <= V_IN_TGPACE)
        glo_item_name(it, b, max);
    else if (it == V_SC_SCROLL)
        text_cpy(b, "Scroll", max);
    else if (it >= V_RC_ON && it <= V_RC_ROOM) {   /* (1.4.0) Recall */
        static const char *const RN[] = {"Recall", "Freedom", "Memory", "Quantize", "Learn", "Keep history", "Forget",
                                         "Room"};
        text_cpy(b, RN[it - V_RC_ON], max);
    }
    else if (it >= V_THEME)
        text_cpy(b, N[it - V_THEME], max);
    else if (it >= 0)
        param_name(it, b, max);
    else
        b[0] = 0;
}

/* the item's value as text, and where its bar sits (0..1; -1: no bar) */
static float eq_db_text(char *b, int max, int db, int lo, int hi)   /* (1.0.13) "+3 dB", "0 dB": its bar from lo to hi */
{
    char t[8];
    int_text(db, t);
    text_cpy(b, db > 0 ? "+" : "", max);
    text_cat(b, t);
    text_cat(b, " dB");
    return (float)(db - lo) / (float)(hi - lo);
}

/* (1.2.0) the pulses by hand: Off, then the rates a bar a pulse may take (the library's fractions: 1..10, 12, 14, 16,
   18, 20, 24, 32). A pulse as rolled shows its rate; one set by hand is marked */
static const uint8_t PU_R[] = {255, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 14, 16, 18, 20, 24, 32};
#define PU_N ((int)sizeof PU_R)
static int pu_rate(int i)                /* pulse i now: its rate a bar, or 0 if off */
{
    return S.rk_set[i] == 255u ? 0 : S.rk_set[i] ? S.rk_set[i] : (int)(S.rkf[i] + 0.5f);
}

static int pu_index(int i)
{
    int r = pu_rate(i), k;
    for (k = 1; k < PU_N; k++)
        if (PU_R[k] >= r && r)
            return k;
    return 0;
}

static void pu_edit(int i, int32_t det)
{
    int k = clamp(pu_index(i) + (det > 0 ? 1 : -1), 0, PU_N - 1);
    uint8_t v = PU_R[k];
    cmd(C_PULSE, (uint32_t)i, v, 0.0f, 0);
    S.rk_set[i] = v;                     /* (the render writes the same: the screen shows it at once) */
    if (v != 255u)
        S.rkf[i] = (float)v;
    scene_cur = 0xFF;
}

static float pu_value(int i, char *b, int max)
{
    char t[8];
    int r = pu_rate(i);
    if (!r)
        text_cpy(b, "Off", max);
    else {
        int_text(r, t);
        text_cpy(b, t, max);
        text_cat(b, " a bar");
    }
    if (S.rk_set[i])
        text_cat(b, " *");               /* (set by hand: a roll puts it back) */
    return (float)pu_index(i) / (float)(PU_N - 1);
}

static int bipolar_item(int it)         /* (a bar both ways: a route's depth, a fast edit) */
{
    return it == V_MX_DEPTH || (it >= V_FE0 && it <= V_FE_LAST);
}

static float item_value(int it, char *b, int max)
{
    char t[24];
    b[0] = 0;
    if (it >= V_SG_ORDER && it <= V_IN_TGPACE)   /* (1.3.0) the song's and the walk's */
        return glo_item_value(it, b, max);
    if (it >= V_RC_ON && it <= V_RC_ROOM)        /* (1.4.0) Recall */
        return rc_item_value(it, b, max);
    if (it == V_SC_SCROLL)                       /* (1.4.0) */
        return sc_value(b, max);
    if (it >= V_PU0 && it <= V_PU_LAST)
        return pu_value(it - V_PU0, b, max);
    if (it >= V_FE0 && it <= V_FE_LAST) {   /* (1.2.0) a fast edit: from the patch (0), its bar both ways */
        int v = fe_pos[it - V_FE0];
        if (!v)
            text_cpy(b, "Patch", max);
        else if (it - V_FE0 == FE_TYPE) {   /* (the envelopes it has now: layer 1's, layer 2's) */
            text_cpy(b, env_name(pint(&S, P_G1_ENV)), max);
            text_cat(b, " / ");
            text_cat(b, env_name(pint(&S, P_G2_ENV)));
        } else {
            text_cpy(b, v > 0 ? "+" : "", max);
            int_text(v, t);
            text_cat(b, t);
        }
        return ((float)v * 0.01f + 1.0f) * 0.5f;
    }
    if (it >= 0 && it < NUM_PARAMS) {
        value_text(it, norm_of(it), b, max);
        if (it == P_RH_THREES && S.pulse_seed) return (float)(S.pulse_seed - 1) / 254.0f;   /* (1.0.15: which draw) */
        if (it == P_TEMPO && S.clk.bpm > 0.0f) {   /* (1.0.12) the bar as the text: a MIDI clock's tempo */
            const ParamMeta *tm = &g_param_meta[P_TEMPO];
            return fm_clampf((S.clk.bpm - tm->lo) / (tm->hi - tm->lo), 0.0f, 1.0f);
        }
        return norm_of(it);
    }
    switch (it) {
    case V_THEME: text_cpy(b, THEMES[set.theme % NTHEMES].name, max); return (float)set.theme / (float)(NTHEMES - 1);
    case V_VEL: text_cpy(b, PICK(VEL_N, set.vel), max); return -1.0f;
    case V_MIDI_CH:
        if (!set.midi_ch)
            text_cpy(b, "Omni", max);
        else
            int_text(set.midi_ch, b);
        return (float)set.midi_ch / 16.0f;
    case V_MIDI_OUT: text_cpy(b, set.midi_out == 2 ? "Keys + layers" : set.midi_out ? "Keys" : "Off", max); return -1.0f;
    case V_MO_TUNE: text_cpy(b, set.mo_mpe ? "MPE (just)" : "Standard", max); return -1.0f;
    case V_CLK_IN: text_cpy(b, !set.clk_in ? "Off" : S.clk.bpm > 0.0f ? "Following" : "Follow", max); return -1.0f;
    case V_MO_DRUMS: text_cpy(b, set.mo_drums == 2 ? "Pitched" : set.mo_drums ? "Kit" : "Off", max); return -1.0f;
    case V_MO_SYNC: {
        static const char *const SY[] = {"Off", "Knobs", "Clock", "Knobs + clock"};
        text_cpy(b, SY[set.mo_sync & 3u], max);
        return -1.0f;
    }
    case V_MO_FLOOR: text_cpy(b, "-", max); int_text(set.mo_floor, t); text_cat(b, t); text_cat(b, " dB");
        return (float)(set.mo_floor - 12) / 24.0f;
    case V_MO_RATE:
        if (set.mo_rate >= 5)
            text_cpy(b, "No cap", max);
        else {
            int_text((int32_t)MO_RATE[set.mo_rate], b);
            text_cat(b, " a layer");
        }
        return (float)set.mo_rate / 5.0f;
    case V_MO_LEVEL: text_cpy(b, set.mo_level ? (set.mo_mpe ? "On: pressure" : "On: aftertouch") : "Off", max); return -1.0f;
    case V_MO_CH1: case V_MO_CH2: case V_MO_CHK: case V_MO_CHD:
        if (set.mo_mpe && it != V_MO_CHD) {
            text_cpy(b, "MPE: 2-15", max);
            return -1.0f;
        }
        if (set.mo_mpe) {
            text_cpy(b, set.mo_drums == 2 ? "MPE: 2-15" : "16 (MPE)", max);
            return -1.0f;
        }
        int_text(set.mo_ch[it - V_MO_CH1] + 1, b);
        return (float)set.mo_ch[it - V_MO_CH1] / 15.0f;
    case V_MO_KIT1: case V_MO_KIT2: case V_MO_KIT3: case V_MO_KIT4: {
        static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        int n = set.mo_kit[it - V_MO_KIT1];
        int_text(n, b);
        text_cat(b, " (");
        text_cat(b, NN[n % 12]);
        int_text(n / 12 - 1, t);
        text_cat(b, t);
        text_cat(b, ")");
        return (float)n / 127.0f;
    }
    case V_BT_ON: text_cpy(b, set.bt_on ? "On" : "Off", max); return -1.0f;
    case V_BT_DEV: {
        char n[17];
        if (bt_list(ui.bt_sel, n))
            text_cpy(b, n, max);
        else
            text_cpy(b, set.bt_on ? "None: REC scans" : "Bluetooth is off", max);
        return -1.0f;
    }
    case V_BT_LINK: text_cpy(b, bta_state_text(bta_state()), max); return -1.0f;
    case V_BT_AUTO: text_cpy(b, set.bt_auto ? "On" : "Off", max); return -1.0f;
    case V_KEYS:                         /* (1.1.0) the patch's (a roll sets it; the player's choice holds); Percussion on both
                                            layers: always the drums */
        if (S.keys_to != 3 && ui_func(0) == GEN_PERC && ui_func(1) == GEN_PERC) text_cpy(b, "Drums (Perc)", max);
        else text_cpy(b, PICK(KEYS_N, S.keys_to), max);
        return -1.0f;
    case V_DRUM_MIDI: text_cpy(b, set.drum_midi ? "MIDI only" : "Sound", max); return -1.0f;
    case V_GEN_STILL: text_cpy(b, set.gen_still ? "Still" : "Moving", max); return -1.0f;
    case V_KEY_LOCK: text_cpy(b, set.key_lock ? "On" : "Off", max); return -1.0f;
    case V_EQ_CUT: { static const char *const CUT_N[] = {"Off", "25 Hz", "30 Hz", "40 Hz", "60 Hz"};
                     text_cpy(b, PICK(CUT_N, set.eq_cut), max); return (float)set.eq_cut / 4.0f; }
    case V_EQ_BASS: return eq_db_text(b, max, set.eq_bass, -9, 6);
    case V_EQ_MUD: return eq_db_text(b, max, -(int)set.eq_mud, -9, 0);
    case V_EQ_AIR: return eq_db_text(b, max, set.eq_air, -6, 9);
    case V_UI: {                         /* (1.2.0) the slowest screen update and the longest main-loop pass since the
                                            last reset, in ms (a roll's rebuild is a long pass too) */
        char u[12];
        text_cpy(b, "draw ", max);
        ms_text(ui_draw_max, u);
        text_cat(b, u);
        text_cat(b, ", loop ");
        ms_text(ui_gap_max, u);
        text_cat(b, u);
        text_cat(b, " ms");
        return -1.0f;
    }
    case V_CPU2:                         /* (1.0.5: a status, not a control: the second core is always used) */
        text_cpy(b, plat_cpu2_barred() ? "Given up: one core" : !plat_cpu2_on() ? "Unavailable" : "Layer 2 on core 2", max);
        return -1.0f;
    case V_PEAK: {
        int_text((int32_t)(ui.pf_peak_hold * 100u / BUDGET_US), b);
        text_cat(b, "%  (turn: reset)");
        return -1.0f;
    }
    case V_STYLE: text_cpy(b, STYLE_N[S.style % NUM_STYLES], max); return (float)S.style / (float)(NUM_STYLES - 1);
    case V_MX_ROUTE:
        mx_norm();
        if (!S.slot[ui.mx_sel].src)
            text_cpy(b, "New route", max);
        else {
            int i, n = 0;
            for (i = 0; i <= ui.mx_sel; i++)
                n += S.slot[i].src != 0;
            int_text(n, b);
            text_cat(b, " of ");
            int_text(mx_count(), t);
            text_cat(b, t);
        }
        return (float)ui.mx_sel / (float)(MOD_SLOTS - 1);
    case V_MX_SRC: text_cpy(b, MXS_N[S.slot[ui.mx_sel].src % NUM_SRC], max); return -1.0f;
    case V_MX_DST:
        if (!S.slot[ui.mx_sel].src)
            text_cpy(b, "-", max);
        else
            mx_dst_name(S.slot[ui.mx_sel].dst, b, max);
        return -1.0f;
    case V_MX_DEPTH: {
        float v = S.slot[ui.mx_sel].depth;
        int32_t pc = (int32_t)(v * 100.0f + (v < 0.0f ? -0.5f : 0.5f));
        if (!S.slot[ui.mx_sel].src) {
            text_cpy(b, "-", max);
            return -1.0f;
        }
        text_cpy(b, pc > 0 ? "+" : "", max);
        int_text(pc, t);
        text_cat(b, t);
        text_cat(b, "%");
        return fm_clampf((v + 1.0f) * 0.5f, 0.0f, 1.0f);
    }
    }
    return -1.0f;
}

static void item_say(int it)
{
    char n[40], v[40];
    item_name(it, n, sizeof n);
    item_value(it, v, sizeof v);
    app_say(n, v);
}

static void save_settings(void)
{
    if (plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0)
        set_dirty = 0;
}

void app_say(const char *a, const char *b);
static void keep_settings(void)          /* SAVE + OCT+, or K4 on the Patches page */
{
    save_settings();
    app_say(set_dirty ? "Save failed" : "Settings kept", set_dirty ? "settings" : "theme, MIDI, Bluetooth, keys");
}

static void fill_patch(patch_t *p);
static void roll(uint32_t mask, const char *what);

static void bt_power(int on)
{
    set.bt_on = (uint8_t)on;
    set_dirty = 1;
    bta_on(on);
    if (!on)
        ui.bt_sel = 0;
}

/* a link being made (or made): another connect now would page again and end it */
static int bt_busy(void)
{
    int st = bta_state();
    return st == PLAT_BTA_PAGING || st == PLAT_BTA_LINKED || st == PLAT_BTA_SETUP || st == PLAT_BTA_STREAMING;
}

static void bt_connect(void)             /* K3 right: once (the knob's further detents do nothing while it connects) */
{
    int st = bta_state();
    if (!set.bt_on)
        bt_power(1);
    if (bt_busy())
        return;
    if (st == PLAT_BTA_FOUND || st == PLAT_BTA_SCANNING) {
        bta_pick(ui.bt_sel);
        ui.bt_sel = 0;                   /* (the device picked is now the first remembered one, the list shown from here) */
    } else
        bta_reconnect(ui.bt_sel);
}

static void edit_param(int id, int32_t det)
{
    const ParamMeta *m = &g_param_meta[id];
    float cur = norm_of(id), nv;
    if (m->curve == CURVE_DISC) {
        int c = (int)m->hi, k = (int)(cur * (float)c);
        if (k >= c)
            k = c - 1;
        k = id == P_OCTAVES ? octs_step(k, det) : clamp(k + det, 0, c - 1);   /* (1.0.12: Octaves in its order) */
        nv = ((float)k + 0.5f) / (float)c;
    } else if (id >= P_LFO1_RATE && id <= P_LFO6_SYNC && (id - P_LFO1_RATE) % 3 == 0 && pint(&S, id + 2)) {
        int k = clamp((int)(cur * (float)LFO_N_SYNC) + det, 0, LFO_N_SYNC - 1);   /* (1.0.12) synced: a period a detent */
        nv = ((float)k + 0.5f) / (float)LFO_N_SYNC;
    } else if (id == P_TEMPO && S.clk.bpm > 0.0f) {   /* (1.0.12) a MIDI clock sets it */
        app_say("Tempo", "following MIDI clock");
        return;
    } else if (id == P_TEMPO) {          /* whole BPM: 1 a detent, 2 in a fast turn */
        float span = m->hi - m->lo, bpm = m->lo + cur * span;
        bpm = (float)(int32_t)(bpm + 0.5f) + (float)det * (det > 1 || det < -1 ? 2.0f : 1.0f);
        nv = fm_clampf((bpm - m->lo) / span, 0.0f, 1.0f);
    } else {
        float step = det > 1 || det < -1 ? 0.03f : 0.01f;   /* a fast turn goes further */
        nv = fm_clampf(cur + (float)det * step, 0.0f, 1.0f);
    }
    if (m->structural) {
        if (ui.pend_id >= 0 && ui.pend_id != id)
            cmd(C_PARAM, 0, (uint32_t)ui.pend_id, ui.pend_v, 0);
        ui.pend_id = id;
        ui.pend_v = nv;
        ui.pend_t = plat_ms();
    } else {
        cmd(C_PARAM, 0, (uint32_t)id, nv, 0);
        S.target[id] = nv;               /* (the render writes the same: the screen shows it at once) */
        fe_rebase(id, nv);               /* (1.2.0) a fast edit's parameter: this its centre now */
    }
    scene_cur = 0xFF;
}

static void eq_send(void)               /* (1.0.13) Setup, EQ to the audio */
{
    cmd(C_EQ, set.eq_cut, (uint16_t)((uint32_t)(set.eq_bass + 9) | (uint32_t)set.eq_mud << 4 | (uint32_t)(set.eq_air + 6) << 8),
        0.0f, 0);
    set_dirty = 1;
}

static void perf_send(void)              /* (1.0.12) Setup, Keys: Drums, Stopped, Key lock to the audio */
{
    cmd(C_PERF, (uint32_t)set.drum_midi | (uint32_t)set.gen_still << 1 | (uint32_t)set.key_lock << 2, 0, 0.0f, 0);
    set_dirty = 1;
}

static void edit_item(int it, int32_t det)
{
    int d = det > 0 ? 1 : -1;
    if (it < 0)
        return;
    if (it >= V_SG_ORDER && it <= V_IN_TGPACE) {   /* (1.3.0) the song's and the walk's */
        glo_edit(it, d);
        item_say(it);
        return;
    }
    if (it == V_SC_SCROLL) {                     /* (1.4.0) the Shortcuts list moved */
        sc_top = (uint8_t)clamp((int)sc_top + d, 0, SC_N - SC_ROWS);
        ui.redraw = 1;
        return;
    }
    if (it >= V_RC_ON && it <= V_RC_ROOM) {      /* (1.4.0) Recall */
        rc_edit(it, it == V_RC_FREE ? (int)det : d);
        item_say(it);
        return;
    }
    if (it == P_RH_THREES && S.pulse_seed) {   /* (1.0.15) Linear's pulses: the next draw or the last (1..255, round) */
        uint8_t ps = (uint8_t)((S.pulse_seed - 1 + 255 + d) % 255 + 1);
        cmd(C_PULSES, ps, 0, 0.0f, 0);
        S.pulse_seed = ps;               /* (the render writes the same: the screen shows it at once) */
        scene_cur = 0xFF;
        item_say(it);
        return;
    }
    if (it < NUM_PARAMS) {
        edit_param(it, det);
        item_say(it);
        return;
    }
    if (it >= V_PU0 && it <= V_PU_LAST) {   /* (1.2.0) a pulse by hand */
        pu_edit(it - V_PU0, det);
        item_say(it);
        return;
    }
    if (it >= V_FE0 && it <= V_FE_LAST) {   /* (1.2.0) a fast edit: 2 a detent, 6 in a fast turn */
        int f = it - V_FE0;
        int st = f == FE_TYPE ? 12 : f == FE_REG ? 8 : 2;   /* (Type: a shape a detent; Register: a few a step) */
        fe_set(f, fe_pos[f] + (int)det * (det > 1 || det < -1 ? 3 * st : st), 1);
        item_say(it);
        return;
    }
    switch (it) {
    case V_THEME:
        set.theme = (uint8_t)((set.theme + NTHEMES + d) % NTHEMES);
        theme_apply(set.theme);
        set_dirty = 1;
        break;
    case V_VEL: set.vel = (int8_t)clamp(set.vel + d, 0, 3); set_dirty = 1; break;
    case V_MIDI_CH: set.midi_ch = (uint8_t)clamp(set.midi_ch + d, 0, 16); set_dirty = 1; break;
    case V_CLK_IN: set.clk_in = (uint8_t)clamp(set.clk_in + d, 0, 1); set_dirty = 1; break;
    case V_MIDI_OUT: mo_settings_changed(); set.midi_out = (uint8_t)clamp(set.midi_out + d, 0, 2); set_dirty = 1; break;
    case V_MO_TUNE:
        if ((d > 0) != set.mo_mpe) {
            mo_settings_changed();
            set.mo_mpe = d > 0;
            mo_mode_set(set.mo_mpe);
            set_dirty = 1;
        }
        break;
    case V_MO_DRUMS: mo_settings_changed(); set.mo_drums = (uint8_t)clamp(set.mo_drums + d, 0, 2); set_dirty = 1; break;
    case V_MO_SYNC: set.mo_sync = (uint8_t)clamp(set.mo_sync + d, 0, 3); set_dirty = 1; break;
    case V_MO_FLOOR: set.mo_floor = (uint8_t)clamp(set.mo_floor + 3 * d, 12, 36); set_dirty = 1; break;
    case V_MO_RATE: set.mo_rate = (uint8_t)clamp(set.mo_rate + d, 0, 5); set_dirty = 1; break;
    case V_MO_LEVEL: set.mo_level = d > 0; set_dirty = 1; break;
    case V_MO_CH1: case V_MO_CH2: case V_MO_CHK: case V_MO_CHD:
        if (set.mo_mpe)
            break;
        mo_settings_changed();
        set.mo_ch[it - V_MO_CH1] = (uint8_t)clamp(set.mo_ch[it - V_MO_CH1] + d, 0, 15);
        set_dirty = 1;
        break;
    case V_MO_KIT1: case V_MO_KIT2: case V_MO_KIT3: case V_MO_KIT4:
        mo_settings_changed();
        set.mo_kit[it - V_MO_KIT1] = (uint8_t)clamp(set.mo_kit[it - V_MO_KIT1] + d, 0, 127);
        set_dirty = 1;
        break;
    case V_BT_ON: bt_power(d > 0); break;
    case V_BT_DEV: ui.bt_sel = clamp(ui.bt_sel + d, 0, bt_count() > 0 ? bt_count() - 1 : 0); break;
    case V_BT_LINK:
        if (d > 0)
            bt_connect();
        else
            bta_hangup();
        break;
    case V_BT_AUTO: set.bt_auto = d > 0; set_dirty = 1; break;
    case V_KEYS: {                       /* (1.1.0) the patch's keys: until the next roll or load */
        uint8_t kt = (uint8_t)clamp(S.keys_to + d, 0, 3);
        cmd(C_KEYS, kt, 0, 0.0f, 0); S.keys_to = kt; set.keys_to = kt; set_dirty = 1; break; }
    case V_DRUM_MIDI: set.drum_midi = d > 0; perf_send(); break;
    case V_GEN_STILL: set.gen_still = d > 0; perf_send(); break;
    case V_KEY_LOCK: set.key_lock = d > 0; perf_send(); break;
    case V_EQ_CUT: set.eq_cut = (uint8_t)clamp(set.eq_cut + d, 0, 4); eq_send(); break;
    case V_EQ_BASS: set.eq_bass = (int8_t)clamp(set.eq_bass + d, -9, 6); eq_send(); break;
    case V_EQ_MUD: set.eq_mud = (uint8_t)clamp(set.eq_mud + d, 0, 9); eq_send(); break;
    case V_EQ_AIR: set.eq_air = (int8_t)clamp(set.eq_air + d, -6, 9); eq_send(); break;
    case V_UI: ui_draw_max = ui_gap_max = 0; break;   /* (turning it: from now) */
    case V_CPU2: break;                  /* (a status: turning it changes nothing. Off, the first core carried both layers:
                                            twice its load, crackling) */
    case V_PEAK: ui.pf_peak_hold = 0; break;
    case V_MX_ROUTE: mx_step(d); break;      /* (1.2.0: the routes in use, then one empty: a new route) */
    case V_MX_SRC: case V_MX_DST: case V_MX_DEPTH: mx_edit(it, det); break;
    case V_STYLE:
        set.style = (uint8_t)clamp(set.style + d, 0, NUM_STYLES - 1);
        cmd(C_STYLE, set.style, 0, 0.0f, 0);
        set_dirty = 1;
        break;
    }
    item_say(it);
}

/* ------------------------------------------------------------------ patches, scenes, undo --- */
static void fill_patch(patch_t *p)
{
    memset(p, 0, sizeof *p);
    p->magic = PATCH_MAGIC;
    p->nparams = NUM_PARAMS;
    p->nslots = MOD_SLOTS;
    p->seed = S.seed;
    p->style = (uint8_t)S.style;
    memcpy(p->p, S.target, sizeof p->p);    /* the values set (a glide in progress, at its end) */
    if (ui.pend_id >= 0)
        p->p[ui.pend_id] = ui.pend_v;
    memcpy(p->slot, S.slot, sizeof p->slot);
    memcpy(p->kpath, S.kpath, sizeof p->kpath);
    memcpy(p->macro, S.macro, sizeof p->macro);
    memcpy(p->locked, S.locked, sizeof p->locked);
    memcpy(p->scene, scene, sizeof p->scene);
    memcpy(p->scene_macro, scene_macro, sizeof p->scene_macro);
    p->scene_set = scene_set;
    p->rsv[0] = PATCH_LFO_DIV | PATCH_OCT10 | PATCH_GEN14 | PATCH_KEYS | (uint8_t)((S.keys_to & 3u) << 3);   /* (1.0.12;
                                                                     1.0.14; 1.1.0: the keys' routing, the patch's own) */
    p->rsv[1] = S.pulse_seed;            /* (1.0.15) Linear's pulses (0: the fixed set; every patch before) */
    memcpy(p->pulses, S.rk_set, sizeof p->pulses);   /* (1.2.0) */
}

static int load_from(const patch_t *src, int whole)
{
    fe_reset();                          /* (1.2.0) the fast edits: from the patch loaded (or the undo's) */
    if (pbuf_busy)
        return 0;
    if (src != &pbuf)
        memcpy(&pbuf, src, sizeof pbuf);
    pbuf_busy = 1;
    BARRIER();
    if (!cmd(C_LOAD, (uint32_t)whole, 0, 0.0f, 0)) {
        pbuf_busy = 0;
        return 0;
    }
    return 1;
}

static void patch_save(int slot)
{
    char t[24] = "Slot ", n[8];
    if (pbuf_busy) {
        app_say("Busy", "try again");
        return;
    }
    fill_patch(&pbuf);
    slot_name(slot, n);
    text_cat(t, n);
    if (plat_store_save(patch_obj(slot), &pbuf, sizeof pbuf) == 0) {
        patch_here |= 1ull << slot;
        glo_saved();
        set.last_patch = (int8_t)slot;
        save_settings();
        app_say("Patch saved", t);
    } else {
        app_say("Save failed", t);
    }
}

static void patch_load(int slot)
{
    char t[24] = "Slot ", n[8];
    glo_pause();                         /* (1.3.0) a manual load: the song or the walk waits (and its load is dropped) */
    slot_name(slot, n);
    text_cat(t, n);
    if (pbuf_busy && glo_dropping()) {   /* (1.3.0: the dropped load frees pbuf at the render's next block: then) */
        glo_load_pend = (int8_t)slot;
        return;
    }
    if (pbuf_busy) {
        app_say("Busy", "try again");
        return;
    }
    if (!patch_read(slot, &pbuf)) {
        app_say("Empty", t);
        return;
    }
    scenes_from(&pbuf);
    if (!load_from(&pbuf, 1))
        return;
    set.last_patch = (int8_t)slot;
    set_dirty = 1;
    app_say("Patch loaded", t);
}

static void undo_snapshot(void)
{
    fill_patch(&undo_buf);
    undo_ok = 1;
}

static uint8_t glo_undo_pend;            /* (1.3.0) an undo that came while the song's dropped load held pbuf */
static void undo(void)
{
    patch_t *t = &pbuf;
    if (!undo_ok) {
        app_say("Nothing to undo", "");
        return;
    }
    glo_pause();                         /* (1.3.0) the song or the walk waits (its load dropped) */
    if (pbuf_busy && glo_dropping()) {
        glo_undo_pend = 1;
        return;
    }
    if (pbuf_busy)
        return;
    {   /* swap: a second undo is a redo. (1.0.15) In place: the patch as it is goes into pbuf (free: no load is
           queued), then pbuf and undo_buf trade bytes; no third copy of a patch (3.7 KB of the pool) */
        uint8_t *x = (uint8_t *)t, *y = (uint8_t *)&undo_buf;
        uint32_t i;
        fill_patch(t);
        for (i = 0; i < sizeof *t; i++) {
            uint8_t c = x[i];
            x[i] = y[i];
            y[i] = c;
        }
    }
    load_from(&pbuf, 0);
    app_say("Undo", "the patch before the last roll");
}

#ifdef PLAT_HOST
static int scene_stores;
#endif
static void scene_store(int k)
{
    int i;
    char t[8];
    for (i = 0; i < NUM_PARAMS; i++)
        scene[k][i] = (uint16_t)(fm_clampf(S.target[i], 0.0f, 1.0f) * 65535.0f + 0.5f);
    for (i = 0; i < NUM_MACRO; i++)
        scene_macro[k][i] = (int8_t)(S.macro[i] * 127.0f);
    scene_set |= (uint8_t)(1u << k);
    scene_cur = (uint8_t)k;
    ui.scene_stored[k] = 1;
#ifdef PLAT_HOST
    scene_stores++;                      /* (the tests': a tap must recall, not store) */
#endif
    int_text(k + 1, t);
    app_say("Scene stored", t);
}

static void scene_recall(int k)
{
    int i;
    char t[8];
    int_text(k + 1, t);
    if (!(scene_set >> k & 1u)) {
        app_say("Scene empty", "hold its key to store");
        return;
    }
    if (scene_busy)
        return;
    for (i = 0; i < NUM_PARAMS; i++)
        scene_buf[i] = (float)scene[k][i] * (1.0f / 65535.0f);
    for (i = 0; i < NUM_MACRO; i++)
        scene_mbuf[i] = (float)scene_macro[k][i] * (1.0f / 127.0f);
    scene_busy = 1;
    fe_reset();                          /* (1.2.0) */
    BARRIER();
    if (!cmd(C_SCENE, 0, 0, 1.2f, 0)) {
        scene_busy = 0;
        return;
    }
    scene_cur = (uint8_t)k;
    app_say("Scene", t);
}

static void roll(uint32_t mask, const char *what)
{
    uint32_t seed = rnd() % 100000u;
    float morph = S.style == STYLE_WILD ? 0.3f : 1.5f;
    char t[16] = "#";
    glo_pause();                         /* (1.3.0) a roll takes over: the song or the walk waits */
    undo_snapshot();
    fe_reset();                          /* (1.2.0) the fast edits: from the rolled patch */
    ui.fill = 0;                         /* (a fill held through a roll ends without restoring the old pattern) */
    cmd(C_ROLL, 0, mask, morph, seed);
    rolls++;
    if ((mask & ROLL_SOUND) == ROLL_SOUND) {
        set.seed = seed;
        set.last_patch = -1;
        set_dirty = 1;
    }
    scene_cur = 0xFF;
    int_text((int32_t)seed, t + 1);
    app_say(what, t);
}

static void tap_tempo(void)
{
    uint32_t now = plat_ms();
    if (S.clk.bpm > 0.0f) {              /* (1.0.12) */
        app_say("Tap tempo", "following MIDI clock");
        return;
    }
    if (ui.ntap && now - ui.tap_t[(ui.ntap - 1) & 3] > 2000u)
        ui.ntap = 0;                     /* a pause starts a new count */
    ui.tap_t[ui.ntap & 3] = now;
    ui.ntap++;
    if (ui.ntap >= 2) {
        int n = ui.ntap > 4 ? 4 : ui.ntap;
        uint32_t span = now - ui.tap_t[(ui.ntap - n) & 3];
        float bpm = 60000.0f * (float)(n - 1) / (float)(span ? span : 1u);
        char t[16];
        {   const ParamMeta *tm = &g_param_meta[P_TEMPO];   /* (the tempo's own range) */
            bpm = fm_clampf(bpm, tm->lo, tm->hi);
            cmd(C_PARAM, 0, P_TEMPO, (bpm - tm->lo) / (tm->hi - tm->lo), 0);
            S.target[P_TEMPO] = (bpm - tm->lo) / (tm->hi - tm->lo);
        }
        int_text((int32_t)(bpm + 0.5f), t);
        text_cat(t, " BPM");
        app_say("Tap tempo", t);
    } else {
        app_say("Tap tempo", "keep tapping");
    }
}

static void fill(int on)
{
    if (on && !ui.fill) {
        ui.fill_dens = S.target[P_G1_ENERGY];
        ui.fill_rat = S.target[P_G2_ENERGY];
        cmd(C_PARAM, 0, P_G1_ENERGY, fm_minf(1.0f, ui.fill_dens + 0.4f), 0);
        cmd(C_PARAM, 0, P_G2_ENERGY, fm_minf(1.0f, ui.fill_rat + 0.3f), 0);
        ui.fill = 1;
    } else if (!on && ui.fill) {
        /* (1.2.0) back to what was there, or, Energy's macro on it, where the macros have it now (a turn of it while
           the fill was held kept) */
        cmd(C_PARAM, 0, P_G1_ENERGY, fe_cap[P_G1_ENERGY >> 3] >> (P_G1_ENERGY & 7) & 1u ? fe_val(P_G1_ENERGY) : ui.fill_dens, 0);
        cmd(C_PARAM, 0, P_G2_ENERGY, fe_cap[P_G2_ENERGY >> 3] >> (P_G2_ENERGY & 7) & 1u ? fe_val(P_G2_ENERGY) : ui.fill_rat, 0);
        ui.fill = 0;
    }
}

static void perf_key(int pk, int down)
{
    if (pk >= PK_S1 && pk <= PK_S4) {
        if (down) {
            ui.scene_down_t[pk] = plat_ms();   /* (1.2.0: plain; "| 1" put it a millisecond ahead of the check's clock
                                                  half the time: the wrapped difference stored the scene at once) */
            ui.scene_held |= (uint8_t)(1u << pk);
            ui.scene_stored[pk] = 0;
        } else {
            if (!ui.scene_stored[pk])
                scene_recall(pk);
            ui.scene_held &= (uint8_t)~(1u << pk);
        }
        return;
    }
    if (pk == PK_FILL) {
        fill(down);
        if (down)
            app_say("Fill", "while held");
        return;
    }
    if (!down)
        return;
    switch (pk) {
    case PK_TAP: tap_tempo(); break;
    case PK_FREEZE: {
        int on = S.target[P_RV_FREEZE] < 0.5f;
        cmd(C_PARAM, 0, P_RV_FREEZE, on ? 0.75f : 0.25f, 0);
        S.target[P_RV_FREEZE] = on ? 0.75f : 0.25f;
        app_say("Freeze", on ? "On: the reverb holds" : "Off");
        break;
    }
    case PK_LATCH: {
        uint32_t k;
        ui.latch = !ui.latch;
        if (!ui.latch)                   /* latch off: what it held lets go */
            for (k = 0; k < NKEYS; k++)
                if ((latched >> k & 1u) && key_node[k] >= 0) {
                    rc_key_off(key_node[k]);
                    mo_key((int)k, -1, 0, 0);
                    key_node[k] = -1;
                }
        latched = 0;
        app_say("Latch", ui.latch ? "On: keys hold" : "Off");
        break;
    }
    case PK_MBANK: case PK_MPAD:
        ui.mute[pk - PK_MBANK] = !ui.mute[pk - PK_MBANK];
        cmd(C_LAYER, (uint32_t)(pk - PK_MBANK), 0, ui.mute[pk - PK_MBANK] ? 0.0f : 1.0f, 0);
        app_say(pk == PK_MBANK ? "Layer 1" : "Layer 2", ui.mute[pk - PK_MBANK] ? "Muted" : "On");
        break;
    case PK_MSEQ:
        ui.mute[2] = !ui.mute[2];
        cmd(C_MUTESEQ, ui.mute[2], 0, 0.0f, 0);
        app_say("Generators", ui.mute[2] ? "Muted (keys still play)" : "On");
        break;
    case PK_MDRUM: {                     /* the drums on and off (their parameter: the patch keeps it) */
        int on = !pint(&S, P_DR_ON);
        cmd(C_PARAM, 0, P_DR_ON, on ? 0.75f : 0.25f, 0);
        S.target[P_DR_ON] = on ? 0.75f : 0.25f;
        app_say("Drums", on ? "On" : "Off");
        break;
    }
    case PK_DKEYS:                       /* the keys play the drums, and back */
        {   uint8_t kt;                  /* (1.1.0: the patch's keys) */
            if (S.keys_to == 3) { int r = synth_keys_rule(&S);   /* (back: where the keys were, or, never set here, where
                                                                     a roll would put them) */
                kt = ui.keys_prev ? (uint8_t)(ui.keys_prev - 1) : (uint8_t)(r == 3 ? 2 : r); ui.keys_prev = 0; }
            else { ui.keys_prev = (uint8_t)(S.keys_to + 1); kt = 3; }
            cmd(C_KEYS, kt, 0, 0.0f, 0); S.keys_to = kt; set.keys_to = kt;
            app_say("Keys", kt == 3 ? "Play the drums" : KEYS_N[kt]); }
        break;
    case PK_RECALL:                      /* (1.4.0) Recall on and off (stopped: the transport starts with it) */
        rc_switch(!rc_is_on());          /* (what is heard flips: the walk's too, which the player then holds) */
        app_say("Recall", rc_is_on() ? (rc.notes < 4u ? "On: nothing learned yet" : "On: at the next bar") : "Off");
        break;
    case PK_UNDO: undo(); break;
    case PK_PANIC: cmd(C_PANIC, 0, 0, 0.0f, 0); latched = 0; mo_panic();
        rp.on = 0;                       /* (1.4.0: Recall off, its notes let go) */
        rp.manual = (uint8_t)glo_walk_running();
        app_say("Panic", "all notes off"); break;
    }
}

#include "glo.h"                         /* (1.3.0) the song and the walk */

static int perf_key_of(uint32_t k)       /* key k's performance role (white keys, left to right), PK_NONE if none */
{
    int i;
    for (i = 0; i < 16; i++)
        if (WK[i] == k)
            return i < PK_NONE ? i : PK_NONE;
    return PK_NONE;
}

/* (1.2.0) tab groups: the footer names the group a tab is in (and where it is in it); a fast SELECT turn jumps
   to the next group or back */
typedef struct { uint8_t page, start; const char *name; } tgroup_t;
static const tgroup_t TGROUPS[] = {{PG_SEQ, 0, "Rhythm"}, {PG_SEQ, 10, "Arrange"}, {PG_SEQ, 19, "Sound"},
                                   {PG_ENGINE, 0, "Voice 1"}, {PG_ENGINE, V2_TAB0, "Voice 2"},
                                   {PG_ARP, 0, "Layer 1"}, {PG_ARP, L2_TAB0, "Layer 2"},
                                   {PG_GLO, 0, "Infinite"}, {PG_GLO, GLO_TAB_SONG, "Song"}};
#define NTGROUPS ((int)(sizeof TGROUPS / sizeof TGROUPS[0]))
static int tgroup_of(int page, int s)   /* the group tab s of the page is in, or -1 */
{
    int i, g = -1;
    for (i = 0; i < NTGROUPS; i++)
        if (TGROUPS[i].page == page && s >= TGROUPS[i].start)
            g = i;
    return g;
}

/* (1.2.0) LFO held: the page it was pressed on, + 1 (0: none; the pool starts cleared), and the LFO last shown */
static uint8_t la_prev PLAT_POOL;
static int8_t la_lfo PLAT_POOL;

static int page_of_button(uint32_t b)
{
    int p;
    for (p = PG_SCALE; p <= PG_GLO; p++)
        if (PAGES[p].btn == (int)b)
            return p;
    return -1;
}

/* (1.2.0; 1.3.0 ENV too) the sections REC and SAVE + a page's button act on: on the Layers or the Voices page, the
   layer or the voice shown; from elsewhere, both (and the name said) */
static uint32_t shown_secs(int pg, const char **nm)
{
    uint32_t secs = PAGES[pg].secs;
    if (nm)
        *nm = PAGES[pg].name;
    if (pg == PG_ARP && ui.page == PG_ARP) {
        int l2 = ui.sub[PG_ARP] >= L2_TAB0;
        secs = 1u << (l2 ? SEC_GEN2 : SEC_GEN1);
        if (nm)
            *nm = l2 ? "Layer 2" : "Layer 1";
    } else if (pg == PG_ENGINE && ui.page == PG_ENGINE) {
        int v2 = ui.sub[PG_ENGINE] >= V2_TAB0;
        secs = 1u << (v2 ? SEC_VOICE2 : SEC_VOICE1);
        if (nm)
            *nm = v2 ? "Voice 2" : "Voice 1";
    }
    return secs;
}

/* ------------------------------------------------------------------ input --- */
static void keys_in(uint32_t keys)
{
    uint32_t k, btn = ui.btn;
    int mod_save = (btn >> B_SAVE) & 1u, mod_home = (btn >> B_HOME) & 1u, mod_play = (btn >> B_PLAY) & 1u;
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            if (mod_play) {                         /* PLAY held: the performance keys */
                ui.play_used = 1;
                perf_key(perf_key_of(k), 1);
                continue;
            }
            if (mod_save && k < 16u) {             /* SAVE + key: the active bank's slot */
                ui.save_used = 1;
                patch_save(bank * 16 + (int)k);
                continue;
            }
            if (mod_home && k < 16u) {
                ui.home_used = 1;
                if (!(glo_song_tab() && glo_cue((int)k)))   /* (1.3.0) on a Song tab, the song playing: next, at the bar */
                    patch_load(bank * 16 + (int)k);
                continue;
            }
            if (glo_song_tab()) {                  /* (1.3.0) a key on a Song tab: its patch out of the song, or in */
                if (k < 16u)
                    glo_song_key((int)k);
                continue;
            }
            if (ui.latch && (latched & bit) && key_node[k] >= 0) {   /* latched: a second press lets it go */
                rc_key_off(key_node[k]);
                mo_key((int)k, -1, 0, 0);
                key_node[k] = -1;
                latched &= ~bit;
                continue;
            }
            {
                int nd = key_to_node(k);
                uint32_t v = vel_of(touch_vel(k));
                if (nd < 0 || S.build_req)
                    continue;
                key_node[k] = (int8_t)nd;
                cmd(C_NOTE, 1, (uint32_t)nd, (float)v * (1.0f / 127.0f), 0);
                {   uint32_t tv = touch_vel(k);  /* (1.4.0) Recall listens: the touch as played */
                    rc_hand_k |= 1u << nd;
                    rc_learn_on(nd, tv ? tv : 100u);
                }
                glo_key_steer((int)k, v);        /* (1.3.0) the walk: Keys steer */
                if (!(S.keys_to == 3 || (ui_func(0) == GEN_PERC && ui_func(1) == GEN_PERC)))
                    mo_key((int)k, nd, (int)v, 1);   /* (1.2.0: a key on the drums: its drum goes out, on the drums'
                                                       channel; its own note no more) */
                if (ui.latch)
                    latched |= bit;
            }
        } else if (!(keys & bit) && (ui.keys & bit)) {
            int pk = perf_key_of(k);
            if (pk == PK_FILL || (pk >= PK_S1 && pk <= PK_S4 && (ui.scene_held >> pk & 1u)))
                perf_key(pk, 0);          /* (the fill and the scenes act on release, wherever PLAY is) */
            if (key_node[k] >= 0 && !(latched & bit)) {
                rc_key_off(key_node[k]);
                mo_key((int)k, -1, 0, 0);
                key_node[k] = -1;
            }
        }
    }
    for (k = 0; k < NSCENE; k++)                 /* a scene key held a second: store */
        if ((ui.scene_held >> k & 1u) && !ui.scene_stored[k] && plat_ms() - ui.scene_down_t[k] > 1000u)
            scene_store((int)k);
    ui.keys = keys;
}

static void go_page(int pg)
{
    ui.page = pg;
    ui.redraw = 1;
    if (pg == PG_SETUP)
        ui.sub[PG_SETUP] = set.setup_sub % NS(SUB_SETUP);
    if (pg == PG_PATCH)
        app_say(PAGES[pg].name, BANK_N[bank]);
    else if (pg != PG_HOME && PAGES[pg].sub)
        app_say(PAGES[pg].name, PAGES[pg].sub[ui.sub[pg]].name);
    else
        app_say(PAGES[pg].name, "");
}

static void bank_step(int d)             /* OCT - / + or K1 on the Patches page */
{
    int b = clamp((int)bank + d, 0, N_BANK - 1);
    if (b != (int)bank) {
        bank = (uint8_t)b;
        ui.redraw = 1;
        glo_bank();                      /* (1.3.0) the song follows the bank */
    }
    if (glo_song_tab())
        app_say(BANK_N[bank], "its patches are the song");
    else
        app_say(BANK_N[bank], "SAVE + key: save   /   HOME + key: load");
}

static void buttons_in(uint32_t btn)
{
    uint32_t b, now = plat_ms() | 1u;
    uint32_t down = btn & ~ui.btn, up = ui.btn & ~btn;
    ui.btn = btn;
    for (b = 0; b < NB; b++) {
        int pg;
        if (!(down >> b & 1u))
            continue;
        switch (b) {
        case B_REC: ui.rec_t = now; ui.rec_used = 0; break;
        case B_HOME:
            ui.home_t = now; ui.home_used = 0;
            if (ui.rec_t) { ui.rec_used = 1; ui.home_used = 1; roll(ROLL_KNOBS, "Roll the knobs"); }   /* REC + HOME: the knobs */
            else if (ui.save_t) {                    /* SAVE + HOME: lock the knobs */
                int on = !S.locked[SEC_KNOBS];
                ui.save_used = 1; ui.home_used = 1;
                cmd(C_LOCK, SEC_KNOBS, on, 0.0f, 0);
                app_say("Knobs", on ? "Locked: rolls leave them" : "Unlocked");
            }
            break;
        case B_SAVE: ui.save_t = now; ui.save_used = 0; break;
        case B_PLAY: ui.play_t = now; ui.play_used = 0; ui.redraw = 1; break;
        case B_OCTDN: case B_OCTUP: {
            if (ui.save_t) {                         /* SAVE + OCT+: keep the settings; SAVE + OCT-: nothing (a slip
                                                      * never moves the keys) */
                ui.save_used = 1;
                if (b == B_OCTUP)
                    keep_settings();
                break;
            }
            if (ui.page == PG_PATCH || glo_song_tab()) {   /* the Patches page (1.3.0: and the Song tabs): OCT chooses the bank */
                bank_step(b == B_OCTUP ? 1 : -1);
                break;
            }
            /* (1.0.9) OCT - / +: the scale's spread (Octaves): 1..4 octaves, then the 27 keys in three registers of
               9, the top one an octave higher a step, the middle half as far (1.0.12: then 5 and 6 octaves, OCT_ORDER) */
            {
                char tt[24];
                edit_param(P_OCTAVES, b == B_OCTUP ? 1 : -1);
                value_text(P_OCTAVES, norm_of(P_OCTAVES), tt, sizeof tt);
                app_say("Octaves", tt);
            }
            break;
        }
        default:
            pg = page_of_button(b);
            if (pg < 0)
                break;
            if (pg == PG_GLO && (ui.rec_t || ui.save_t)) {   /* (1.3.0) REC + GLO: a new shuffle, or a new seed */
                if (ui.rec_t) {
                    ui.rec_used = 1;
                    glo_rec();
                } else
                    ui.save_used = 1;            /* (SAVE + GLO: nothing to lock; the song's settings keep with SAVE + OCT+) */
                break;
            }
            if (pg == PG_EXCITE && (ui.rec_t || ui.save_t)) {   /* (1.2.0) EDIT: the fast edits. REC: rolled (the page's
                                                           four, on EDIT; else all); SAVE: the sound now their centre */
                if (ui.rec_t) {
                    ui.rec_used = 1;
                    fe_roll(ui.page == PG_EXCITE && ui.sub[PG_EXCITE] < FE_SURFACE ? ui.sub[PG_EXCITE] : -1);
                } else {
                    ui.save_used = 1;
                    fe_reset();
                    app_say("Fast edits", "this sound is their centre");
                }
                ui.redraw = 1;
            } else if (ui.rec_t || ui.save_t) {
                const char *nm;
                uint32_t secs = shown_secs(pg, &nm);   /* (on the Layers or the Voices page: the one shown) */
                if (ui.rec_t) {                      /* REC + page: roll that page's sections; FX or LFO: motion and effects */
                    ui.rec_used = 1;
                    if (secs & ROLL_MOTION) roll(ROLL_MOTION, "Roll motion & effects");
                    else roll(secs, nm);
                } else {                             /* SAVE + page: lock / unlock its sections */
                    uint32_t s, on = !S.locked[__builtin_ctz(secs)];
                    ui.save_used = 1;
                    for (s = 0; s < NUM_SECTIONS; s++)
                        if (secs >> s & 1u)
                            cmd(C_LOCK, s, on, 0.0f, 0);
                    app_say(nm, on ? "Locked: rolls leave it" : "Unlocked");
                }
            } else {
                if (b == B_LFO)                  /* (1.2.0) held, a knob turned: a route from there (lfo_assign) */
                    la_prev = (uint8_t)(ui.page + 1);
                go_page(pg);
                if (b != B_HOME) {           /* (1.2.0) held alone: the page's gestures, until it is let go */
                    ui.help_b = (uint8_t)(b + 1);
                    ui.help_t = now;
                }
            }
            break;
        }
    }
    if (ui.help_b) {                                 /* (1.2.0) the help: after 0.7 s held alone, gone when let go (or a
                                                        REC or SAVE joins it) */
        uint32_t hb = ui.help_b - 1u;
        if (!(btn >> hb & 1u) || (btn >> B_REC & 1u) || (btn >> B_SAVE & 1u)) {
            ui.help_b = 0;
            if (ui.help) {
                ui.help = 0;
                ui.redraw = 1;
            }
        } else if (!ui.help && now - ui.help_t >= 700u) {
            ui.help = 1;
            ui.redraw = 1;
        }
    }
    /* REC: a tap rolls everything (on the Bluetooth page, it scans); held 0.7 s, a mutation */
    if (ui.rec_t && (btn >> B_REC & 1u) && !ui.rec_used && now - ui.rec_t >= 700u &&
        !(ui.page == PG_SETUP && ui.sub[PG_SETUP] == SS_BT)) {
        ui.rec_used = 1;
        undo_snapshot();
        fe_reset();
        cmd(C_MUTATE, 0, 0, 0.35f, 0);
        app_say("Mutate", "a nudge to everything");
    }
    if (up >> B_REC & 1u) {
        if (!ui.rec_used) {
            if (ui.page == PG_SETUP && ui.sub[PG_SETUP] == SS_BT) {
                if (!set.bt_on)
                    bt_power(1);
                bta_scan(1);
                ui.bt_sel = 0;
                app_say("Bluetooth", "scanning for devices");
            } else if (ui.rec_tap && now - ui.rec_tap < 400u) {   /* a double tap: everything */
                ui.rec_tap = 0;
                roll(ROLL_ALL, "Roll everything");
            } else ui.rec_tap = now ? now : 1u;           /* a tap: the sound, once no second tap follows */
        }
        ui.rec_t = 0;
    }
    if (up >> B_HOME & 1u) {                         /* HOME: Perform; from Perform, Setup */
        if (!ui.home_used)
            go_page(ui.page == PG_HOME ? PG_SETUP : PG_HOME);
        ui.home_t = 0;
    }
    if (up >> B_SAVE & 1u) {                         /* a SAVE tap: the Patches page, and back */
        if (!ui.save_used && ui.page == PG_SCALE && ui.sub[PG_SCALE] >= SEL_TAB_RC) {
            /* (1.4.0) on a Recall tab: Forget, armed; else the new notes saved now */
            if (S.transport || rp.playing)
                app_say("Recall", "stop the sound first");
            else if (rc.forget_arm) {
                rc_forget();
                rp.started = 0;
                app_say("Recall", "forgotten");
            } else {
                int r = rc_save_now();
                app_say("Recall", r > 0 ? "saved" : r == 0 ? "nothing new" : rc.foreign ? "other data: Forget first"
                                                                             : "not saved");
            }
            ui.save_t = 0;
            ui.redraw = 1;
        } else if (!ui.save_used) {
            if (ui.page == PG_PATCH)
                go_page(ui.prev_page);
            else {
                ui.prev_page = ui.page;
                go_page(PG_PATCH);
            }
        }
        ui.save_t = 0;
    }
    if (up >> B_PLAY & 1u) {                         /* PLAY: a tap runs / stops; held, the performance keys */
        if (!ui.play_used && now - ui.play_t < 400u) {   /* (held longer to look at the map: nothing) */
            if (ui.page == PG_GLO)               /* (1.3.0) on GLO: the song or the walk */
                glo_play();
            else if (glo_mode != GM_NONE) {      /* (elsewhere, while one runs: everything stops, the mode ends) */
                glo_stop_all();
                cmd(C_TRANSPORT, 0, 0, 0.0f, 0);
                app_say("Stopped", "the song or the walk ended");
            } else {
                cmd(C_TRANSPORT, !S.transport, 0, 0.0f, 0);
                app_say("Sequencer", S.transport ? "Stopped" : "Running");
            }
        }
        ui.play_t = 0;
        ui.redraw = 1;
    }
}

static int strlen_(const char *s) { int n = 0; while (s[n]) n++; return n; }
/* what a knob moves: its part of the instrument, and how many parameters ride its path */
static void macro_targets(int m, char *b, int max)
{
    int i, n = 0;
    char u[8];
    for (i = 0; i < NUM_PARAMS; i++)
        if (knob_of(i) == m && (S.kpath[i][0] || S.kpath[i][1] || S.kpath[i][2] || S.kpath[i][3]))
            n++;
    text_cpy(b, knob_name(m), max);
    text_cat(b, ": ");
    int_text(n, u);
    text_cat(b, u);
    text_cat(b, " parameters");
}

/* (1.2.0) LFO held and a knob turned, on any page: a route from the LFO last shown to what that knob edits there (on
   Perform, the knob itself), its depth by the turn; again, deeper; back to 0, gone. The page stays (the LFO page it
   opened goes away) */
static void lfo_assign(int k, int32_t det)
{
    int pg = (int)la_prev - 1, dst = -1, s, i, src;
    char n[40], v[12], h[48] = "LFO ";   /* (1.2.1: was 24, which a name over 15 characters overran, "LFO 1 > Voice 1
                                           detune" and the like: "LFO n > " and any name mx_dst_name gives, 39 at most) */
    float dv;
    if (ui.sub[PG_LFO] > 0)
        la_lfo = (int8_t)(ui.sub[PG_LFO] - 1);
    src = SRC_LFO1 + la_lfo;
    if (pg == PG_HOME || (pg == PG_EXCITE && ui.sub[PG_EXCITE] == FE_SURFACE))   /* (1.2.0: the Surface's knobs too) */
        dst = MOD_DST_KNOB + k;
    else if (pg > PG_HOME && pg < PG_SETUP && PAGES[pg].sub) {
        int it = PAGES[pg].sub[ui.sub[pg]].it[k];
        if (it >= 0 && it < NUM_PARAMS && g_param_meta[it].moddable && it != P_MASTER)
            dst = it;
    }
    if (dst < 0) {
        app_say("Not a destination", "the matrix can't move this");
        return;
    }
    for (s = -1, i = 0; i < MOD_SLOTS; i++)
        if (S.slot[i].src == src && S.slot[i].dst == dst)
            s = i;
    if (s < 0) {
        s = mx_first_empty();
        if (s < 0) {
            app_say("No free route", "all 24 in use");
            return;
        }
        S.slot[s].depth = 0.0f;
        S.slot[s].dst = (uint8_t)dst;
    }
    dv = fm_clampf(S.slot[s].depth + (float)det * (det > 1 || det < -1 ? 0.05f : 0.01f), -1.0f, 1.0f);
    dv = (float)(int32_t)(dv * 100.0f + (dv < 0.0f ? -0.5f : 0.5f)) * 0.01f;
    if (dv == 0.0f) {                     /* back to nothing: the route goes */
        cmd(C_SLOT, (uint32_t)s, 0, 0.0f, 0);
        S.slot[s].src = 0;
        S.slot[s].depth = 0.0f;
    } else {
        cmd(C_SLOT, (uint32_t)s, (uint32_t)src << 8 | (uint32_t)dst, dv, 0);
        S.slot[s].depth = dv;
        S.slot[s].dst = (uint8_t)dst;
        BARRIER();
        S.slot[s].src = (uint8_t)src;
    }
    fe_dcap = 0;
    fe_pos[FE_DEPTH] = 0;
    ui.mx_sel = (uint8_t)s;
    scene_cur = 0xFF;
    mx_dst_name(dst, n, sizeof n);
    int_text(la_lfo + 1, h + 4);
    text_cat(h, " > ");
    text_cat(h, n);
    if (dv == 0.0f)
        text_cpy(v, "route gone", sizeof v);
    else
        depth_text(dv, v, sizeof v);
    app_say(h, v);
}

static void perf_knob(int k, int32_t d)  /* a performance knob turned (Perform; EDIT's Surface, 1.2.0) */
{
    char t[48];
    float v = fm_clampf(S.macro[k] + (float)d * 0.03f, -1.0f, 1.0f);
    cmd(C_MACRO, (uint32_t)k, 0, v, 0);
    S.macro[k] = v;
    mo.knob_dirty |= (uint8_t)(1u << k);   /* (MIDI out: a knob you turned) */
    int_text((int32_t)(v * 100.0f), t);
    text_cat(t, "  ");
    macro_targets(k, t + strlen_(t), (int)sizeof t - (int)strlen_(t));
    app_say(knob_name(k), t);
    ui.edit_t[k] = plat_ms();
}

static void encoders_in(void)
{
    int32_t e[NE];
    uint32_t k;
    for (k = 0; k < NE; k++)
        e[k] = plat_enc((int)k);
    /* PRESET (the style) and ALGO (the seed) show their choice at once and roll once the knob rests: a fast turn
       through five seeds is one roll, not five rebuilds */
    if (e[EN_PRESET]) {
        set.style = (uint8_t)((set.style + NUM_STYLES + (e[EN_PRESET] > 0 ? 1 : -1)) % NUM_STYLES);
        set_dirty = 1;
        ui.roll_pend = 1;
        ui.roll_t = plat_ms();
        app_say("Style", STYLE_N[set.style]);
    }
    if (e[EN_ALGO] && glo_inf_tab()) {   /* (1.3.0) on an Infinite tab: the next or last seed of the walk */
        glo_algo(e[EN_ALGO]);
        e[EN_ALGO] = 0;
    }
    if (e[EN_ALGO]) {
        char t[12] = "#";
        if (ui.roll_pend != 2)
            ui.seed_pend = S.seed;
        ui.seed_pend = (uint32_t)((int32_t)ui.seed_pend + e[EN_ALGO]);
        if (ui.roll_pend != 1)
            ui.roll_pend = 2;
        ui.roll_t = plat_ms();
        int_text((int32_t)ui.seed_pend, t + 1);
        app_say("Seed", t);
    }
    if (la_prev && (ui.btn >> B_LFO & 1u) && !(ui.btn >> B_REC & 1u) && !(ui.btn >> B_SAVE & 1u)) {
        int any = 0;                     /* (1.2.0) LFO held: the knobs route it (lfo_assign), on the page it came from */
        for (k = 0; k < 4u; k++)
            if (e[EN_K1 + k]) {
                if (!any) {
                    ui.page = la_prev - 1;
                    ui.help_b = 0;
                    ui.help = 0;
                    ui.redraw = 1;
                }
                any = 1;
                lfo_assign((int)k, e[EN_K1 + k]);
            }
        if (any)
            return;
    } else if (!(ui.btn >> B_LFO & 1u))
        la_prev = 0;
    if (ui.page == PG_HOME) {
        for (k = 0; k < 4u; k++)
            if (e[EN_K1 + k])
                perf_knob((int)k, e[EN_K1 + k]);
        if (e[EN_SELECT]) {
            edit_param(P_TEMPO, e[EN_SELECT]);
            item_say(P_TEMPO);
        }
        return;
    }
    if (ui.page == PG_PATCH) {                       /* K1: the bank; K4 right: keep the settings */
        if (e[EN_K1]) {
            bank_step(e[EN_K1] > 0 ? 1 : -1);
            ui.edit_t[0] = plat_ms();
        }
        if (e[EN_K4] > 0) {
            keep_settings();
            ui.edit_t[3] = plat_ms();
            ui.redraw = 1;
        }
        return;
    }
    {
        const page_t *pg = &PAGES[ui.page];
        if (e[EN_SELECT]) {
            int s = clamp(ui.sub[ui.page] + e[EN_SELECT], 0, pg->nsub - 1);
            int g = tgroup_of(ui.page, ui.sub[ui.page]);
            if (g >= 0 && (e[EN_SELECT] > 1 || e[EN_SELECT] < -1)) {   /* (1.2.0) a fast turn: the next group, or
                                                                         back to this one's start, then the one before */
                if (e[EN_SELECT] > 0)
                    s = g + 1 < NTGROUPS && TGROUPS[g + 1].page == ui.page ? TGROUPS[g + 1].start : ui.sub[ui.page];
                else if (ui.sub[ui.page] > TGROUPS[g].start)
                    s = TGROUPS[g].start;
                else
                    s = g > 0 && TGROUPS[g - 1].page == ui.page ? TGROUPS[g - 1].start : ui.sub[ui.page];
            }
            if (s != ui.sub[ui.page]) {
                ui.sub[ui.page] = s;
                if (ui.page == PG_SETUP) {
                    set.setup_sub = (uint8_t)s;
                    set_dirty = 1;
                }
                app_say(pg->name, pg->sub[s].name);
            }
        }
        for (k = 0; k < 4u; k++)
            if (e[EN_K1 + k]) {
                if (ui.page == PG_EXCITE && ui.sub[PG_EXCITE] == FE_SURFACE)   /* (1.2.0) the Surface: the knobs */
                    perf_knob((int)k, e[EN_K1 + k]);
                else
                    edit_item(pg->sub[ui.sub[ui.page]].it[k], e[EN_K1 + k]);
                ui.edit_t[k] = plat_ms();
            }
    }
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons();
    {
        static uint32_t last PLAT_POOL;
        uint32_t t = plat_ticks24(), g = (t - last) / PLAT_TICKS_PER_US;
        if (last && g > ui_gap_max)
            ui_gap_max = g;
        last = t ? t : 1u;
    }
    touch_poll();
    keys = touch_keys();
    buttons_in(btn);
    keys_in(keys);
    encoders_in();
    if (ui.rec_tap && plat_ms() - ui.rec_tap >= 400u) {   /* REC tapped once: roll the sound */
        ui.rec_tap = 0;
        roll(ROLL_SOUND, "Roll sound");
    }
    if (ui.roll_pend && plat_ms() - ui.roll_t > 350u) {
        if (ui.roll_pend == 1) {
            cmd(C_STYLE, set.style, 0, 0.0f, 0);
            S.style = set.style;             /* (the roll below reads it for its morph time) */
            roll(ROLL_ALL, STYLE_N[set.style]);
        } else {
            char t[12] = "#";
            glo_pause();                 /* (1.3.0) */
            undo_snapshot();
            fe_reset();                  /* (1.2.0) the fast edits: from the patch the seed makes */
            ui.fill = 0;
            cmd(C_ROLL, 0, SEC_ALL, 1.0f, ui.seed_pend);
            rolls++;
            set.seed = ui.seed_pend;
            set.last_patch = -1;
            set_dirty = 1;
            scene_cur = 0xFF;
            int_text((int32_t)ui.seed_pend, t + 1);
            app_say("Seed", t);
        }
        ui.roll_pend = 0;
    }
    if (ui.pend_id >= 0 && plat_ms() - ui.pend_t > 300u) {   /* the structural edit, once its knob has rested */
        cmd(C_PARAM, 0, (uint32_t)ui.pend_id, ui.pend_v, 0);
        ui.pend_id = -1;
    }
}

void app_input_only(void) { input(); }

/* ------------------------------------------------------------------ drawing --- */
static void clip_text(int32_t x, int32_t y, int32_t w, const felucca_font_t *f, const char *s, uint16_t c)
{
    char t[48];
    int n = 0;
    while (s[n] && n < 47) {
        t[n] = s[n];
        n++;
    }
    t[n] = 0;
    if (text_w(f, t) > w) {              /* too long: cut, with an ellipsis */
        while (n > 0 && text_w(f, t) + text_w(f, "...") > w)
            t[--n] = 0;
        text_cat(t, "...");
    }
    cv_text(x, y, f, t, c);
}

static void rtext(int32_t xr, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)   /* right-aligned */
{
    cv_text(xr - text_w(f, s), y, f, s, c);
}

/* the battery beside the tempo (Perform): 0..3 bars in an outline, amber at one bar or none; on USB power, "USB" */
static void draw_battery(int32_t xr, int b)
{
    int32_t x0 = xr - 16, y = 12, i;
    uint16_t c = b <= 1 ? C_AMB : C_HI;
    if (b < 0)
        return;
    if (b > 3) {
        rtext(xr, 10, &FONT_T, "USB", C_GRAY);
        return;
    }
    cv_rect(x0, y, 14, 1, C_GRAY);
    cv_rect(x0, y + 8, 14, 1, C_GRAY);
    cv_rect(x0, y, 1, 9, C_GRAY);
    cv_rect(x0 + 13, y, 1, 9, C_GRAY);
    cv_rect(x0 + 14, y + 2, 2, 5, C_GRAY);
    for (i = 0; i < b; i++)
        cv_rect(x0 + 2 + i * 4, y + 2, 3, 5, c);
}

static void draw_header(void)
{
    uint32_t now = plat_ms();
    char t[24];
    int32_t x;
    cv_begin(240, 32, C_BLACK);
    if (now < ui.msg_until) {            /* what just changed, for a moment */
        x = cv_text(8, 7, &FONT_B, ui.msg[0], C_WHITE);
        clip_text(x + 8, 7, 232 - x - 8, &FONT_S, ui.msg[1], C_HI);
    } else {
        const page_t *pg = &PAGES[ui.page];
        x = cv_text(8, 7, &FONT_B, pg->name, C_WHITE);
        if (ui.page != PG_HOME && pg->sub)
            x = cv_text(x + 8, 7, &FONT_S, pg->sub[ui.sub[ui.page]].name, C_HI);
        if (ui.page == PG_PATCH)
            x = cv_text(x + 8, 7, &FONT_S, BANK_N[bank], C_HI);
        {
            uint32_t ls = shown_secs(ui.page, 0);   /* (the Layers or the Voices page: the one shown) */
            if (ls && ls != SEC_ALL && S.locked[__builtin_ctz(ls)])
                x = cv_text(x + 8, 10, &FONT_T, "LOCKED", C_AMB);
        }
        if (glo_mode != GM_NONE) {       /* (1.3.0) the song's place (SONG 2/9) or the walk's sign, on every page: as
                                            much of it as fits before the tempo (a long tab name: the short form) */
            char ch[20], tt[24];
            int32_t lim;
            value_text(P_TEMPO, norm_of(P_TEMPO), tt, sizeof tt);
            tt[3] = 0;
            if (tt[2] == ' ')
                tt[2] = 0;
            lim = (bta_state() == PLAT_BTA_STREAMING ? 212 : 232) - 14 - text_w(&FONT_B, tt) - 6;
            glo_chip(ch, sizeof ch);
            if (glo_mode == GM_WALK) {
                if (x + 23 <= lim) {
                    glo_inf_sign(x + 8, 16, glo_paused ? C_DIM : C_HI);
                    x += 24;
                    if (ch[0] && x + text_w(&FONT_T, ch) <= lim)
                        x = cv_text(x, 10, &FONT_T, ch, C_DIM);
                }
            } else {
                if (x + 8 + text_w(&FONT_T, ch) > lim)   /* ("2/9" alone, or "II" paused) */
                    text_cpy(ch, ch + 5, sizeof ch);
                if (x + 8 + text_w(&FONT_T, ch) <= lim)
                    x = cv_text(x + 8, 10, &FONT_T, ch, glo_paused ? C_DIM : C_HI);
            }
        }
        if (ui.page == PG_HOME && overloads) {               /* the audio ran out of time: how often (Setup > Load has the rest) */
            char o[16] = "OVER ";
            int_text((int32_t)(overloads > 9999u ? 9999u : overloads), o + 5);
            cv_text(x + 8, 10, &FONT_T, o, C_AMB);
        }
        /* right: tempo, the transport, Bluetooth */
        value_text(P_TEMPO, norm_of(P_TEMPO), t, sizeof t);
        t[3] = 0;                        /* the number alone */
        if (t[2] == ' ')
            t[2] = 0;
        x = 232;
        if (bta_state() == PLAT_BTA_STREAMING) {
            rtext(x, 10, &FONT_T, "BT", C_HI);
            x -= 20;
        }
        if (S.transport) {               /* a play triangle */
            int32_t i;
            for (i = 0; i < 5; i++)
                cv_rect(x - 9 + i, 11 + i, 1, 11 - 2 * i, C_HI);
        } else {
            cv_rect(x - 9, 11, 9, 9, C_DIM);
        }
        rtext(x - 14, 7, &FONT_B, t, S.clk.bpm > 0.0f ? C_HI : S.transport ? C_WHITE : C_GRAY);   /* (1.0.12: a MIDI
                                                                       clock's tempo in the accent colour) */
        if (ui.page == PG_HOME)
            draw_battery(x - 14 - text_w(&FONT_B, t) - 8, plat_battery());
    }
    cv_rect(0, 31, 240, 1, C_LINE);
    cv_blit(0, 0);
}

static void bar(int32_t x, int32_t y, int32_t w, float v, int bipolar, uint16_t c)
{
    cv_rect(x, y, w, 3, C_LINE);
    if (bipolar) {
        int32_t mid = x + w / 2, e = x + (int32_t)((v + 1.0f) * 0.5f * (float)w);
        if (e >= mid)
            cv_rect(mid, y, e - mid + 1, 3, c);
        else
            cv_rect(e, y, mid - e, 3, c);
        cv_rect(mid, y - 2, 1, 7, C_GRAY);
    } else {
        cv_rect(x, y, (int32_t)(fm_clampf(v, 0.0f, 1.0f) * (float)w), 3, c);
    }
}

/* four rows, one a knob: name and value, a bar under */
/* a pattern's steps under its item: a hit lit, a ghost dim, the beats' cells a little taller, the step playing now
   white (a two-bar line: both bars, the one playing brighter) */
static void pat_strip(int d, int32_t x, int32_t y, int hot)
{
    const PatLine *L = pat_line(&S, d);
    int len = pint(&S, P_D1_LEN + d), rot = pint(&S, P_D1_ROT + d), k, n;
    if (!L)
        return;
    len = len > 0 ? len + 1 : L->len;
    n = L->len;
    {
        int32_t cw = n > 16 ? 6 : 12, step = (int32_t)(S.meter.tau * 16.0f) & 15;   /* (1.0.11: an iqa's 18 at 6) */
        uint32_t g = S.meter.bar * 16u + (uint32_t)step;
        int now = (int)(((int32_t)g - rot) % len);   /* (1.0.11: as rhythm.c counts it; g % 65536 held for 16 and 32, not
                                                        an odd cycle: the light drifted from the hits after 4096 bars) */
        if (now < 0) now += len;
        now %= n;
        for (k = 0; k < n; k++) {
            int32_t cx = x + k * cw + (n == 32 && k >= 16 ? 4 : 0), h = (k & 3) == 0 ? 8 : 6, cy = y + 8 - h;
            int on = (int)(L->hit >> k & 1u), gh = (int)(L->ghost >> k & 1u);
            uint16_t c = k == now && S.transport ? C_WHITE : on ? (gh ? C_GRAY : (hot ? C_HI : C_AMB)) : C_LINE;
            cv_rect(cx, on || k == now ? cy : y + 6, cw - 2, on || k == now ? h : 2, c);
        }
    }
}

/* (1.0.14) under Partials: the harmonics the layer plays, on a log axis from the note to six octaves over it (the
   octaves marked); what Genus and Wide leave out shows as gaps */
static void harm_strip(int l, int32_t x, int32_t y, int hot)
{
    const float *pr = voices_map_pr(l);
    int j;
    for (j = 0; j <= 6; j++)
        cv_rect(x + (int32_t)((float)j * (201.0f / 6.0f)), y + 6, 1, 2, C_LINE);
    for (j = 0; j < 13; j++) {
        float k = pr[j];
        if (k < 0.5f) continue;
        cv_rect(x + (int32_t)(fm_log2f(k) * (201.0f / 6.0f)) - (j == 0), y, j == 0 ? 3 : 2, 8, hot ? C_HI : C_AMB);
    }
}

static void draw_items_small(const sub_t *sb)
{
    int k;
    char n[40], v[40];
    uint32_t now = plat_ms();
    for (int32_t band_ = 0; band_ < 144; band_ += SMALL_BAND) {   /* (1.2.1) in two bands: the canvas is 87 rows */
        cv_begin(240, SMALL_BAND, C_BLACK);
        cv_oy = -band_;
    for (k = 0; k < 4; k++) {
        int it = sb->it[k];
        int32_t y = k * 36 + 2;
        int hot = now - ui.edit_t[k] < 600u;
        float pos;
        char tag[3] = {'K', (char)('1' + k), 0};
        cv_rect(6, y + 3, 18, 13, hot ? C_HI : C_LINE);
        cv_text(9, y + 3, &FONT_T, tag, hot ? C_BLACK : C_GRAY);
        if (it < 0) {
            cv_text(32, y + 1, &FONT_XS, "-", C_DIM);
            continue;
        }
        item_name(it, n, sizeof n);
        pos = item_value(it, v, sizeof v);
        clip_text(32, y + 1, 96, &FONT_XS, n, hot ? C_WHITE : C_GRAY);
        {
            int dl = -1;                  /* the drum this item belongs to: its hit, a light that fades */
            if (it >= P_D1_DENS && it <= P_D4_SNAP && ((it - P_D1_DENS) % DR_STRIDE == 0 || (it - P_D1_DENS) % DR_STRIDE == P_D1_SRC - P_D1_DENS ||
                                                     (it - P_D1_DENS) % DR_STRIDE == P_D1_LEVEL - P_D1_DENS))
                dl = (it - P_D1_DENS) / DR_STRIDE;
            else if (it >= P_D1_PAT && it <= P_D4_MUTE)
                dl = (it - P_D1_PAT) % NUM_DRUMS;
            else if (it >= P_D1_OE && it <= P_D4_HPLUCK)
                dl = (it - P_D1_OE) % NUM_DRUMS;
            else if (it == P_SN_FBAM || it == P_HH_FBAM)
                dl = it == P_SN_FBAM ? 1 : 2;
            if (dl >= 0) {
                float fl = S.dr.flash[dl];
                if (fl > 0.15f) cv_rect(32 + text_w(&FONT_XS, n) + 6, y + 6, 6, 6, fl > 0.6f ? C_HI : C_AMB);
            }
        }
        {
            int32_t w = text_w(&FONT_B, v), x = 234 - w;
            if (x < 132) {                /* a long value: smaller, and cut if need be */
                clip_text(132, y + 1, 102, &FONT_S, v, hot ? C_WHITE : C_HI);
            } else {
                cv_text(x, y, &FONT_B, v, hot ? C_WHITE : C_HI);
            }
        }
        if (it >= P_D1_PAT && it <= P_D4_PAT && pint(&S, it) > 0)
            pat_strip(it - P_D1_PAT, 32, y + 20, hot);
        else if (it == P_V1_SERIES || it == P_V2_SERIES)
            harm_strip(it == P_V2_SERIES, 32, y + 20, hot);
        else if (pos >= 0.0f)
            bar(32, y + 22, 202, bipolar_item(it) ? pos * 2.0f - 1.0f : pos, bipolar_item(it), hot ? C_HI : C_AMB);
        else
            cv_rect(32, y + 23, 202, 1, C_LINE);
    }
    cv_oy = 0;
        cv_blit(0, (uint32_t)(36 + band_));
    }
}

/* (1.2.0) the item pages' taller middle, without the hint line under the tabs: screen rows 34 .. 207, the four rows 43
   apart, the names larger (S) and the values larger still (M). The canvas holds 144 rows, so the middle goes out as two
   bands of 87, each row drawn in the band it falls in (none crosses: a row's drawing ends 38 below its top). Perform,
   the Patches page and Setup's Load and Bluetooth keep the old layout: their footers carry what they show */
#define BIG_Y 34
#define BIG_BAND 87
_Static_assert(240u * BIG_BAND <= APP_CANVAS_PX, "a band must fit the canvas");   /* (1.2.1) */
#define BIG_FOOT_Y 208
static int perf_map_shown(void);
static int routed(int dst);
static void draw_routes(void);
static void draw_lfo(int j);
static int big_page(void)
{
    if (ui.page == PG_HOME || ui.page == PG_PATCH || perf_map_shown())
        return 0;
    return !(ui.page == PG_SETUP && (ui.sub[PG_SETUP] == SS_LOAD || ui.sub[PG_SETUP] == SS_BT));
}

static int item_drum(int it)             /* the drum an item belongs to (its hit lights by the name), or -1 */
{
    if (it >= P_D1_DENS && it <= P_D4_SNAP && ((it - P_D1_DENS) % DR_STRIDE == 0 || (it - P_D1_DENS) % DR_STRIDE == P_D1_SRC - P_D1_DENS ||
                                             (it - P_D1_DENS) % DR_STRIDE == P_D1_LEVEL - P_D1_DENS))
        return (it - P_D1_DENS) / DR_STRIDE;
    if (it >= P_D1_PAT && it <= P_D4_MUTE)
        return (it - P_D1_PAT) % NUM_DRUMS;
    if (it >= P_D1_OE && it <= P_D4_HPLUCK)
        return (it - P_D1_OE) % NUM_DRUMS;
    if (it == P_SN_FBAM || it == P_HH_FBAM)
        return it == P_SN_FBAM ? 1 : 2;
    return -1;
}

/* (1.2.0) a setting that does nothing in this patch: why, in a few words (else 0). The row is drawn dim with the
   reason where its bar was; it still turns (to set it before switching to where it acts) */
static const char *inactive(int it)
{
    int lock = pint(&S, P_RH_ENGINE) == RH_LOCK, count = pint(&S, P_RH_ASSIGN) == RH_COUNT, anypat = 0, d;
    for (d = 0; d < NUM_DRUMS; d++)
        if (pat_line(&S, d))
            anypat = 1;
    switch (it) {
    case P_RH_PULL: return lock ? 0 : "Lock engine only";
    case P_RH_ASSIGN: return lock ? "Threshold engine only" : 0;
    case P_RH_SELRATE: case P_RH_FEED: return lock ? "Threshold engine only" : count ? "Drum choice Select only" : 0;
    case P_RH_COUNT: return lock ? "Threshold engine only" : count ? 0 : "Drum choice Count only";
    case P_RH_SWLEV: return anypat ? 0 : "patterned drums only";
    case P_RH_GHOST: return !anypat ? "patterned drums only" : lock ? "Threshold engine only" : 0;
    case P_RH_FILL: return anypat || pint(&S, P_RH_PHRASE) ? 0 : "patterns or a phrase only";
    case P_SN_FBAM: case P_HH_FBAM:
        return ui_func(0) == GEN_PERC || ui_func(1) == GEN_PERC ? 0 : "a Percussion layer only";
    case P_D1_PLACE: case P_D2_PLACE: case P_D3_PLACE: case P_D4_PLACE:
        d = (it - P_D1_PLACE) / DR_STRIDE;
        if (pint(&S, DP(d, P_D1_SRC)) != DSRC_STREAM)   /* (following a layer: the point it follows) */
            return pat_line(&S, d) ? "the pattern plays instead" : 0;
        return lock ? "Threshold engine only" : count ? "Drum choice Select only" : 0;
    case P_D1_ROT: case P_D2_ROT: case P_D3_ROT: case P_D4_ROT: return pat_line(&S, it - P_D1_ROT) ? 0 : "patterned drums only";
    case P_D1_LEN: case P_D2_LEN: case P_D3_LEN: case P_D4_LEN: return pat_line(&S, it - P_D1_LEN) ? 0 : "patterned drums only";
    }
    return 0;
}

static void item_row(const sub_t *sb, int k, int32_t y, uint32_t now)
{
    int it = sb->it[k], hot = now - ui.edit_t[k] < 600u, dl;
    const char *why;
    char n[40], v[40], tag[3] = {'K', (char)('1' + k), 0};
    const felucca_font_t *vf = &FONT_M;
    int32_t lw, vw, vx;
    float pos;
    cv_rect(6, y + 6, 20, 15, hot ? C_HI : C_LINE);
    cv_text(10, y + 7, &FONT_T, tag, hot ? C_BLACK : C_GRAY);
    if (it < 0) {
        cv_text(34, y + 5, &FONT_S, "-", C_DIM);
        return;
    }
    item_name(it, n, sizeof n);
    pos = item_value(it, v, sizeof v);
    lw = text_w(&FONT_S, n);
    if (lw > 124)
        lw = 124;
    vw = text_w(vf, v);
    if (vw > 234 - (34 + lw + 10)) {     /* a long value: the medium face, then the small one, cut if need be */
        vf = &FONT_B;
        vw = text_w(vf, v);
    }
    why = inactive(it);
    clip_text(34, y + 5, lw, &FONT_S, n, hot ? C_WHITE : why ? C_DIM : C_GRAY);
    vx = 234 - vw;
    if (vx < 34 + lw + 10) {
        vx = 34 + lw + 10;
        clip_text(vx, y + 5, 234 - vx, &FONT_S, v, hot ? C_WHITE : why ? C_DIM : C_HI);
    } else
        cv_text(vx, vf == &FONT_M ? y - 1 : y + 5, vf, v, hot ? C_WHITE : why ? C_DIM : C_HI);
    if (why) {                           /* (1.2.0) does nothing here: why, where the bar was */
        cv_rect(34, y + 32, 200, 1, C_LINE);
        cv_text(34, y + 20, &FONT_XS, why, hot ? C_GRAY : C_DIM);
        return;
    }
    dl = item_drum(it);
    if (dl >= 0) {
        float fl = S.dr.flash[dl];
        if (fl > 0.15f && 34 + lw + 12 < vx)
            cv_rect(34 + lw + 5, y + 10, 6, 6, fl > 0.6f ? C_HI : C_AMB);
    }
    if (it >= V_PU0 && it <= V_PU_LAST) {   /* (1.2.0) the pulse's bumps across the bar, where they fall now */
        int i = it - V_PU0, r = pu_rate(i), j;
        cv_rect(34, y + 32, 200, 1, C_LINE);
        if (r) {
            float ph = S.meter.ph[i] - (float)(int32_t)S.meter.ph[i];
            for (j = 0; j < r; j++) {
                float x = ((float)j + ph) / (float)r;
                x -= (float)(int32_t)x;
                cv_rect(34 + (int32_t)(x * 199.0f), y + 26, 2, 7, hot ? C_HI : C_AMB);
            }
        }
    } else if (it >= P_D1_PAT && it <= P_D4_PAT && pint(&S, it) > 0)
        pat_strip(it - P_D1_PAT, 34, y + 27, hot);
    else if (it == P_V1_SERIES || it == P_V2_SERIES)
        harm_strip(it == P_V2_SERIES, 34, y + 27, hot);
    else if (pos >= 0.0f)
        bar(34, y + 31, 200, bipolar_item(it) ? pos * 2.0f - 1.0f : pos, bipolar_item(it), hot ? C_HI : C_AMB);
    else
        cv_rect(34, y + 32, 200, 1, C_LINE);
    if (it < NUM_PARAMS && routed(it)) { /* (1.2.0) the matrix moves it: where it is now (a white tick), and from what */
        int i, nr = 0, src = 0;
        int32_t mx = 34 + lw + 6;
        for (i = 0; i < MOD_SLOTS; i++)
            if (S.slot[i].src && S.slot[i].dst == it && S.slot[i].depth != 0.0f) {
                if (!nr)
                    src = S.slot[i].src;
                nr++;
            }
        if (pos >= 0.0f && it != P_V1_SERIES && it != P_V2_SERIES && !(it >= P_D1_PAT && it <= P_D4_PAT))
            cv_rect(34 + (int32_t)(fm_clampf(S.mod[it], 0.0f, 1.0f) * 199.0f), y + 28, 2, 9, C_WHITE);
        if (dl >= 0)
            mx += 10;
        if (mx + 40 < vx) {
            char s[12] = "~";
            text_cat(s, MXS_S[src % NUM_SRC]);
            if (nr > 1)
                text_cpy(s, "~ routes", sizeof s);
            clip_text(mx, y + 7, vx - mx - 6, &FONT_XS, s, C_WHITE);
        } else if (mx + 6 < vx)
            cv_text(mx, y + 7, &FONT_XS, "~", C_WHITE);
    }
}

static void draw_items(const sub_t *sb)
{
    uint32_t now = plat_ms();
    int b, k;
    if (!big_page()) {
        draw_items_small(sb);
        return;
    }
    for (b = 0; b < 2; b++) {
        int32_t top = b * BIG_BAND;
        cv_begin(240, BIG_BAND, C_BLACK);
        cv_oy = -top;                    /* (gfx.c: the band's rows alone; the rest is clipped) */
        for (k = 0; k < 4; k++) {
            int32_t y = 2 + 43 * k;
            if (y + 38 > top && y < top + BIG_BAND)
                item_row(sb, k, y, now);
        }
        cv_oy = 0;
        cv_blit(0, (uint32_t)(BIG_Y + top));
    }
}

/* ------------------------------------------------------------------ (1.2.0) the live rhythm view --- */
/* Drums' first tab: the bar as the x-axis. Above, the stream R (the drum function) over this bar, its threshold as the
   bar went (what the generator and the form did to it) and the patterns' gate (half of it); the hits of this bar as
   dots on it. Below, the four drums on the same axis: a pattern's steps lit where the gate lets them through, hollow
   where it holds them back, the step now in white; a stream drum's (or a layer's) hits as marks. The Lock engine: its
   four oscillators instead. K1..K4 are Groove's. Its state in the pool: the curve (once a half second), the
   threshold's track, the bar's hits (from each drum's last-hit time: exact, no audio code) */
#define RV_W 196                         /* the plot's columns (x 40 .. 235) */
#define RV_X 40
#define RV_NH 32
static uint8_t rv_curve[RV_W] PLAT_POOL, rv_thr[RV_W] PLAT_POOL;   /* 0..255 of top */
static uint8_t rv_hpos[RV_NH] PLAT_POOL, rv_hd[RV_NH] PLAT_POOL, rv_hbar[RV_NH] PLAT_POOL, rv_hn PLAT_POOL;
static uint8_t rv_seen[NUM_DRUMS] PLAT_POOL;
static uint32_t rv_curve_t PLAT_POOL;

static float rv_bump(float z)            /* exp(5 (cos 2 pi z - 1)), as the stream's */
{
    return fexp2(7.2135f * (fsin(z + 0.25f) - 1.0f));
}

static float rv_r0(float u)              /* the stream without swing at bar fraction u (a pattern step's gate) */
{
    const Rhythm *m = &S.meter;
    float r = 0.0f;
    int i;
    for (i = 0; i < RH_NH; i++)
        if (m->w0[i] > 1e-4f)
            r += m->w0[i] * rv_bump(S.rkf[i] * u - m->ph[i]);
    return m->top0 > 1e-6f ? r / m->top0 : 0.0f;
}

static float rv_thn(void)
{
    return S.meter.top > 1e-6f ? S.meter.th / S.meter.top : 0.0f;
}

/* every main-loop pass: the hits since the last (a drum's count moved: its hit at its own sample time, placed in the
   bar), and the threshold under the bar clock's column */
static void rv_poll(void)
{
    int d;
    float bs = S.meter.bar_sec * (float)SR;
    for (d = 0; d < NUM_DRUMS; d++) {
        uint8_t n = S.dr.hn[d];
        if (n != rv_seen[d]) {
            float ago = (float)(int32_t)(S.nsamp - S.dr.hs[d]) / (bs > 1.0f ? bs : 1.0f), pos = S.meter.tau - ago;
            uint8_t b = (uint8_t)S.meter.bar;
            rv_seen[d] = n;
            if (pos < 0.0f) {
                pos += 1.0f;
                b--;
            }
            if (pos >= 0.0f && pos < 1.0f) {
                rv_hpos[rv_hn % RV_NH] = (uint8_t)(pos * 255.0f);
                rv_hd[rv_hn % RV_NH] = (uint8_t)d;
                rv_hbar[rv_hn % RV_NH] = b;
                rv_hn++;
            }
        }
    }
    {
        int c = (int)(S.meter.tau * (float)RV_W);
        if (c >= 0 && c < RV_W)
            rv_thr[c] = (uint8_t)(fm_clampf(rv_thn(), 0.0f, 1.0f) * 255.0f);
    }
}

static uint16_t rv_col(int d)            /* a drum's colour: kick, snare, hat, tom */
{
    return d == 0 ? C_HI : d == 1 ? C_WHITE : d == 2 ? C_AMB : C_GRAY;
}

static void rv_band(int32_t top)
{
    const Rhythm *m = &S.meter;
    const int32_t PY = 4, PH = 70, RY = 84, RH = 22;
    float thn = rv_thn(), tau = m->tau;
    uint32_t now = plat_ms();
    int i, d, lock = pint(&S, P_RH_ENGINE) == RH_LOCK, run = bar_runs(&S), anypat = 0;
    int32_t px = RV_X + (int32_t)(tau * (float)RV_W);
    if (now - rv_curve_t >= 500u || !rv_curve_t) {
        float (*volatile rR)(const Synth *, float) = rhythm_R;   /* (in the RAM: out of a direct call's reach from the flash) */
        rv_curve_t = now ? now : 1u;
        for (i = 0; i < RV_W; i++)
            rv_curve[i] = (uint8_t)(fm_clampf(rR(&S, ((float)i + 0.5f) / (float)RV_W), 0.0f, 1.0f) * 255.0f);
    }
    for (d = 0; d < NUM_DRUMS; d++)
        if (pat_line(&S, d))
            anypat = 1;
    cv_text(4, PY + 2, &FONT_XS, lock ? "Lock" : "R", C_GRAY);
    if (lock) {                          /* the Lock engine: each drum's oscillator, how near its lock it runs */
        for (d = 0; d < NUM_DRUMS; d++) {
            int32_t cx = RV_X + 24 + d * 50, cy = PY + 34, r = 18, k;
            float ph = m->lk[d], q = fm_clampf(m->lkq[d], 0.0f, 1.0f);
            for (k = 0; k < 32; k++) {
                float a = (float)k / 32.0f;
                cv_rect(cx + (int32_t)(fsin(a) * (float)r), cy - (int32_t)(fsin(a + 0.25f) * (float)r), 1, 1, C_LINE);
            }
            cv_rect(cx + (int32_t)(fsin(ph) * (float)r) - 2, cy - (int32_t)(fsin(ph + 0.25f) * (float)r) - 2, 5, 5,
                    rv_col(d));
            cv_rect(cx - 12, cy + r + 4, (int32_t)(24.0f * q) + 1, 2, q > 0.7f ? C_HI : C_AMB);
        }
    } else {
        for (i = 0; i < RV_W; i++) {     /* the curve, filled */
            int32_t h = (int32_t)rv_curve[i] * PH / 255;
            if (h > 0)
                cv_rect(RV_X + i, PY + PH - h, 1, h, C_LINE);
            cv_rect(RV_X + i, PY + PH - h, 1, 1, C_HI);
        }
        for (i = 0; i < RV_W; i++) {     /* the threshold as the bar went (ahead of the bar clock: the bar before) */
            int32_t y = PY + PH - (int32_t)rv_thr[i] * PH / 255;
            cv_rect(RV_X + i, y, 1, 1, RV_X + i <= px ? C_WHITE : C_GRAY);
            if (anypat && (i & 3) == 0)
                cv_rect(RV_X + i, PY + PH - (int32_t)rv_thr[i] * PH / 510, 2, 1, C_DIM);
        }
        cv_text(4, PY + PH - (int32_t)(fm_clampf(thn, 0.0f, 1.0f) * (float)PH) - 6, &FONT_T, "Th", C_WHITE);
        for (i = 0; i < RV_NH && i < (int)rv_hn; i++) {   /* this bar's hits, on the curve */
            int j = (int)((rv_hn - 1u - (uint8_t)i) % RV_NH);
            if (rv_hbar[j] != (uint8_t)m->bar)
                continue;
            {
                int c = rv_hpos[j] * RV_W / 256;
                int32_t y = PY + PH - (int32_t)rv_curve[c] * PH / 255;
                cv_rect(RV_X + c - 1, y - 4, 3, 3, rv_col(rv_hd[j]));
            }
        }
    }
    cv_rect(0, RY - 4, 240, 1, C_LINE);
    for (d = 0; d < NUM_DRUMS; d++) {    /* the drums on the same bar */
        int32_t y = RY + d * RH;
        const PatLine *L = pat_line(&S, d);
        int off = pval(&S, DP(d, P_D1_DENS)) < 0.01f || pval(&S, DP(d, P_D1_LEVEL)) <= 0.0f;
        float fl = S.dr.flash[d];
        cv_text(4, y + 3, &FONT_XS, drum_name(d), fl > 0.3f ? C_WHITE : off ? C_DIM : C_GRAY);
        if (y + RH <= top || y >= top + BIG_BAND)
            continue;
        if (L && !lock) {
            int len = pint(&S, P_D1_LEN + d), rot = pint(&S, P_D1_ROT + d), n;
            int cur = (int)(tau * 16.0f);
            len = len > 0 ? len + 1 : L->len;
            for (n = 0; n < 16; n++) {
                int g = (int)((uint32_t)m->bar * 16u + (uint32_t)n) - rot, bit;   /* (as pat_tick counts it) */
                int32_t cx = RV_X + n * 12 + 1, h = (n & 3) ? 8 : 12;
                g %= len;
                if (g < 0)
                    g += len;
                bit = g % L->len;
                if (L->hit >> bit & 1u) {
                    int gh = (int)(L->ghost >> bit & 1u);
                    float u = (float)((pat_meter(L) ? bit : n) & 15) * (1.0f / 16.0f);
                    int pass = !off && rv_r0(u) >= (gh ? thn : 0.5f * thn);
                    uint16_t c = run && n == cur ? C_WHITE : rv_col(d);
                    if (pass)
                        cv_rect(cx, y + 14 - h, 9, h, c);
                    else {
                        cv_rect(cx, y + 14 - h, 9, 1, c);
                        cv_rect(cx, y + 13, 9, 1, c);
                        cv_rect(cx, y + 14 - h, 1, h, c);
                        cv_rect(cx + 8, y + 14 - h, 1, h, c);
                    }
                } else
                    cv_rect(cx, y + 12, 9, 2, run && n == cur ? C_GRAY : C_LINE);
            }
        } else {
            int src = pint(&S, DP(d, P_D1_SRC));
            cv_rect(RV_X, y + 12, RV_W, 2, C_LINE);
            for (i = 0; i < RV_NH && i < (int)rv_hn; i++) {
                int j = (int)((rv_hn - 1u - (uint8_t)i) % RV_NH);
                if (rv_hbar[j] == (uint8_t)m->bar && rv_hd[j] == d)
                    cv_rect(RV_X + rv_hpos[j] * RV_W / 256 - 1, y + 4, 3, 10, rv_col(d));
            }
            if (src != DSRC_STREAM)
                rtext(236, y + 1, &FONT_T, src == DSRC_L1 ? "Layer 1" : "Layer 2", C_DIM);
        }
    }
    if (run)                             /* the bar clock */
        cv_rect(px, PY - 2, 1, RY + NUM_DRUMS * RH - PY, C_WHITE);
}

static void draw_rhythm(void)
{
    int b;
    for (b = 0; b < 2; b++) {
        int32_t top = b * BIG_BAND;
        cv_begin(240, BIG_BAND, C_BLACK);
        cv_oy = -top;
        rv_band(top);
        cv_oy = 0;
        cv_blit(0, (uint32_t)(BIG_Y + top));
    }
}

/* ------------------------------------------------------------------ (1.2.0) the matrix, in view --- */
/* Routes: six at a time, the one K2..K4 edit marked; K1 moves through them (and a "+ New route" at the end) */
static void mx_short(char *d)             /* (1.2.0) a destination's name for the list: "V2 formant at", "L1 rate" */
{
    static const char *const LONG[4] = {"Voice 1 ", "Voice 2 ", "Layer 1 ", "Layer 2 "};
    static const char *const SHORT[4] = {"V1 ", "V2 ", "L1 ", "L2 "};
    int k, n;
    for (k = 0; k < 4; k++) {
        int j = 0;
        n = strlen_(LONG[k]);
        while (j < n && d[j] == LONG[k][j])
            j++;
        if (j == n) {
            char u[40];
            text_cpy(u, SHORT[k], sizeof u);
            text_cat(u, d + n);
            text_cpy(d, u, 40);
            return;
        }
    }
}

static void routes_band(int32_t top)
{
    int list[MOD_SLOTS + 1], n = 0, i, sel = 0, first;
    uint32_t now = plat_ms();
    mx_norm();
    n = mx_order(list);
    for (i = 0; i < n; i++)
        if (list[i] == ui.mx_sel)
            sel = i;
    first = sel - 2 < 0 ? 0 : sel - 2;
    if (first > n - 6)
        first = n - 6 < 0 ? 0 : n - 6;
    for (i = first; i < n && i < first + 6; i++) {
        int s = list[i], on = s == ui.mx_sel, hot = on && (now - ui.edit_t[1] < 600u || now - ui.edit_t[2] < 600u || now - ui.edit_t[3] < 600u);
        int32_t y = 2 + (i - first) * 24;
        char d[40], v[12];
        if (y + 22 <= top || y >= top + BIG_BAND)
            continue;
        if (on)
            cv_rect(2, y, 236, 22, C_LINE);
        if (!S.slot[s].src) {
            cv_text(8, y + 3, &FONT_S, "+ New route", on ? C_HI : C_DIM);
            continue;
        }
        clip_text(8, y + 5, 56, &FONT_XS, MXS_S[S.slot[s].src % NUM_SRC], on ? C_HI : C_AMB);
        cv_rect(64, y + 11, 6, 1, C_GRAY);
        cv_rect(68, y + 9, 1, 5, C_GRAY);
        cv_rect(69, y + 10, 1, 3, C_GRAY);
        mx_dst_name(S.slot[s].dst, d, sizeof d);
        mx_short(d);
        depth_text(S.slot[s].depth, v, sizeof v);
        {
            int32_t vw = text_w(&FONT_B, v);
            clip_text(76, y + 3, 234 - vw - 8 - 76, &FONT_S, d, on ? C_WHITE : C_GRAY);
            cv_text(234 - vw, y + 3, &FONT_B, v, hot ? C_WHITE : on ? C_HI : C_AMB);
        }
    }
    if (!n || (n == 1 && !S.slot[list[0]].src))
        cv_text(8, 30, &FONT_XS, "No routes yet. Hold LFO and turn a knob", C_DIM);
    if (154 + 16 > top && 154 < top + BIG_BAND) {
        cv_rect(0, 150, 240, 1, C_LINE);
        cv_text(8, 156, &FONT_XS, "K1 route   K2 source   K3 to   K4 depth", C_DIM);
    }
}

static void draw_routes(void)
{
    int b;
    for (b = 0; b < 2; b++) {
        int32_t top = b * BIG_BAND;
        cv_begin(240, BIG_BAND, C_BLACK);
        cv_oy = -top;
        routes_band(top);
        cv_oy = 0;
        cv_blit(0, (uint32_t)(BIG_Y + top));
    }
}

/* an LFO tab: its shape as it runs (a cycle drawn, the dot where it is; the random ones as a trace of the last
   seconds), its four settings compact, and where it goes */
#define LT_W 112
static uint8_t lfo_tr[LT_W] PLAT_POOL, lfo_tr_j PLAT_POOL;
static void lfo_band(int32_t top, int j)
{
    const sub_t *sb = &SUB_LFO[j + 1];
    int sh = pint(&S, P_LFO1_SHAPE + 3 * j), k, n = 0;
    float ph = S.lfo[j].phase, val = S.lfo[j].value;
    const int32_t WY = 30, WA = 24;
    uint32_t now = plat_ms();
    cv_rect(8, WY, 224, 1, C_LINE);
    if (sh <= 3 || sh == 7) {            /* the cycle itself */
        int32_t i, py = 0;
        for (i = 0; i < 224; i++) {
            float x = (float)i / 224.0f, v;
            int32_t y;
            switch (sh) {
            case 0: v = fsin(x); break;
            case 1: v = x < 0.5f ? 4.0f * x - 1.0f : 3.0f - 4.0f * x; break;
            case 2: v = 2.0f * x - 1.0f; break;
            case 3: v = x < 0.5f ? 1.0f : -1.0f; break;
            default: { int st = (int)(x * 8.0f); v = ((st * 5) % 8) < 5 ? 1.0f : -0.3f; } break;
            }
            y = WY - (int32_t)(v * (float)WA);
            if (i && (y - py > 1 || py - y > 1))
                cv_rect(8 + i, y < py ? y : py, 1, (y < py ? py - y : y - py) + 1, C_HI);
            else
                cv_rect(8 + i, y, 1, 1, C_HI);
            py = y;
        }
        cv_rect(8 + (int32_t)(ph * 224.0f) - 2, WY - (int32_t)(val * (float)WA) - 2, 5, 5, C_WHITE);
    } else {                             /* the random ones: what it did */
        int32_t i;
        for (i = 0; i < LT_W; i++) {
            int32_t y = WY - ((int32_t)lfo_tr[i] - 128) * WA / 127;
            cv_rect(8 + i * 2, y, 2, 1, C_HI);
        }
        cv_rect(8 + LT_W * 2 - 3, WY - (int32_t)(val * (float)WA) - 2, 5, 5, C_WHITE);
    }
    for (k = 0; k < 4; k++) {            /* the four settings */
        int32_t y = 60 + k * 20;
        int it = sb->it[k], hot = now - ui.edit_t[k] < 600u;
        char nm[32], v[32], tag[3] = {'K', (char)('1' + k), 0};
        if (y + 18 <= top || y >= top + BIG_BAND)
            continue;
        cv_rect(6, y + 2, 20, 15, hot ? C_HI : C_LINE);
        cv_text(10, y + 3, &FONT_T, tag, hot ? C_BLACK : C_GRAY);
        item_name(it, nm, sizeof nm);
        item_value(it, v, sizeof v);
        (void)nm;
        clip_text(34, y + 1, 90, &FONT_S, k == 0 ? "Rate" : k == 1 ? "Shape" : k == 2 ? "Sync" : "Coupling",
                  hot ? C_WHITE : C_GRAY);
        rtext(234, y + 1, &FONT_B, v, hot ? C_WHITE : C_HI);
    }
    if (142 + 30 > top && 142 < top + BIG_BAND) {   /* where it goes */
        int32_t x = 8, y = 152;
        cv_rect(0, 142, 240, 1, C_LINE);
        cv_text(8, 145, &FONT_T, "GOES TO", C_DIM);
        for (k = 0; k < MOD_SLOTS; k++) {
            char d[40], v[12];
            int32_t w;
            if (S.slot[k].src != SRC_LFO1 + j || S.slot[k].depth == 0.0f)
                continue;
            mx_dst_name(S.slot[k].dst, d, sizeof d);
            mx_short(d);
            depth_text(S.slot[k].depth, v, sizeof v);
            text_cat(d, " ");
            text_cat(d, v);
            w = text_w(&FONT_XS, d);
            if (x > 8 && x + w > 234) {
                x = 8;
                y += 11;
                if (y > 162)
                    break;
            }
            cv_text(x, y + 1, &FONT_XS, d, C_AMB);
            x += w + 12;
            n++;
        }
        if (!n)
            cv_text(8, 156, &FONT_XS, "Nowhere. Hold LFO and turn a knob", C_DIM);
    }
}

static void draw_lfo(int j)
{
    int b;
    if (lfo_tr_j != (uint8_t)(j + 1)) {   /* another LFO: its trace from now */
        int i;
        lfo_tr_j = (uint8_t)(j + 1);
        for (i = 0; i < LT_W; i++)
            lfo_tr[i] = 128;
    }
    {
        int i;
        for (i = 0; i < LT_W - 1; i++)
            lfo_tr[i] = lfo_tr[i + 1];
        lfo_tr[LT_W - 1] = (uint8_t)(128 + (int32_t)(fm_clampf(S.lfo[j].value, -1.0f, 1.0f) * 127.0f));
    }
    for (b = 0; b < (ui_part ? 1 : 2); b++) {   /* (1.4.0: a part frame, the wave's band alone) */
        int32_t top = b * BIG_BAND;
        cv_begin(240, BIG_BAND, C_BLACK);
        cv_oy = -top;
        lfo_band(top, j);
        cv_oy = 0;
        cv_blit(0, (uint32_t)(BIG_Y + top));
    }
}

/* (1.2.0) a page button held: what its gestures do (the hints the footer no longer shows), the button's own first */
static const char *const PG_BTN_N[NPG] = {"HOME", "SEL", "ENV", "EDIT", "SEQ", "ARP", "LFO", "FX", "GLO", "", ""};
static void draw_help(void)
{
    const page_t *pg = &PAGES[ui.page];
    const char *bn = PG_BTN_N[ui.page];
    char c[10][24], a[10][40];           /* (at most 9 lines: the LFO page's) */
    int n = 0, i, b;
#define HL(C1, C2, A1, A2) do { text_cpy(c[n], C1, 24); text_cat(c[n], C2); text_cpy(a[n], A1, 40); text_cat(a[n], A2); n++; } while (0)
    if (ui.page == PG_EXCITE) {          /* (1.2.0) the fast edits */
        if (ui.sub[PG_EXCITE] == FE_SURFACE) {
            HL("K1 - K4", "", "performance knobs", "");
            HL("REC + EDIT", "", "roll all the macros", "");
        } else
            HL("REC + EDIT", "", "roll these macros", "");
        HL("SAVE + EDIT", "", "the sound: new centre", "");
    } else if (ui.page == PG_ARP) {
        HL("REC + ARP", "", "roll the layer shown", "");
        HL("SAVE + ARP", "", "lock the layer shown", "");
    } else if (ui.page == PG_ENGINE) {   /* (1.3.0) */
        HL("REC + ENV", "", "roll the voice shown", "");
        HL("SAVE + ENV", "", "lock the voice shown", "");
    } else if (ui.page == PG_GLO) {     /* (1.3.0) the song's or the walk's gestures: their own list */
        n = glo_help(c, a);
        goto listed;
    } else if (pg->secs & ROLL_MOTION) HL("REC + ", bn, "roll motion & effects", "");
    else HL("REC + ", bn, "roll ", pg->name);
    if (ui.page == PG_LFO) HL("SAVE + LFO", "", "lock the routes", "");
    else if (ui.page != PG_EXCITE && ui.page != PG_ARP && ui.page != PG_ENGINE && ui.page != PG_GLO) HL("SAVE + ", bn, "lock ", pg->name);
    if (ui.page == PG_LFO) HL("LFO held + knob", "", "route it there", "");
    if (ui.page == PG_SCALE) HL("OCT - / +", "", "the octaves", "");
    HL("SELECT", "", "the tabs", "");
    HL("REC", "", "roll the sound", "");
    HL("REC held", "", "mutate", "");
    HL("SAVE", "", "the patches", "");
    HL("SAVE + OCT+", "", "keep the settings", "");
    HL("HOME + key", "", "load a patch", "");
listed:
#undef HL
    for (b = 0; b < 2; b++) {
        int32_t top = b * BIG_BAND;
        cv_begin(240, BIG_BAND, C_BLACK);
        cv_oy = -top;
        for (i = 0; i < n; i++) {
            int32_t y = 2 + 19 * i;      /* (9 lines at most: 173 rows) */
            if (y + 18 <= top || y >= top + BIG_BAND)
                continue;
            clip_text(8, y, 92, &FONT_S, c[i], C_HI);
            clip_text(104, y, 132, &FONT_S, a[i], C_GRAY);
        }
        cv_oy = 0;
        cv_blit(0, (uint32_t)(BIG_Y + top));
    }
}

/* (1.2.0) the tabs alone, larger, and where the tab shown is among them (3/27) */
static void draw_footer_big(void)
{
    const page_t *pg = &PAGES[ui.page];
    int s, cur = ui.sub[ui.page], first = cur > 1 ? cur - 1 : 0;
    int32_t x = 6, right;
    char t[24];
    cv_begin(240, 32, C_BLACK);
    cv_rect(0, 0, 240, 1, C_LINE);
    {                                    /* (where: "3/27"; in a group, "Rhythm 3/7") */
        char m[6];
        int g = tgroup_of(ui.page, cur), lo = 0, n = pg->nsub;
        t[0] = 0;
        if (g >= 0) {
            lo = TGROUPS[g].start;
            n = (g + 1 < NTGROUPS && TGROUPS[g + 1].page == ui.page ? TGROUPS[g + 1].start : pg->nsub) - lo;
            text_cpy(t, TGROUPS[g].name, sizeof t);
            text_cat(t, " ");
        }
        int_text(cur - lo + 1, m);
        text_cat(t, m);
        text_cat(t, "/");
        int_text(n, m);
        text_cat(t, m);
    }
    if (glo_mode == GM_SONG && !glo_paused) {   /* (1.3.0) the song playing: what comes next, and when */
        glo_next_text(t, sizeof t, 0);
        right = 234 - text_w(&FONT_XS, t);
        cv_text(right, 9, &FONT_XS, t, C_HI);
    } else {
        right = 234 - text_w(&FONT_XS, t);
        cv_text(right, 9, &FONT_XS, t, C_DIM);
    }
    right -= 10;
    if (first < cur && 6 + text_w(&FONT_S, "< ") + text_w(&FONT_S, pg->sub[first].name) + 12 +
                           text_w(&FONT_S, pg->sub[cur].name) > right)
        first = cur;                     /* (1.2.0) the tab shown always shows: the one before only if both fit */
    if (first > 0)
        x = cv_text(x, 6, &FONT_S, "< ", C_DIM);
    for (s = first; s < pg->nsub; s++) {
        int32_t w = text_w(&FONT_S, pg->sub[s].name);
        if (x + w > right) {
            if (x < right - 6)
                cv_text(x, 6, &FONT_S, ">", C_DIM);
            break;
        }
        cv_text(x, 6, &FONT_S, pg->sub[s].name, s == cur ? C_HI : C_DIM);
        if (s == cur)
            cv_rect(x, 25, w, 2, C_HI);
        x += w + 12;
    }
    cv_blit(0, BIG_FOOT_Y);
}

/* the Patches page: the banks (K1), the active bank's 16 slots on their keys, the settings (K4) */
static void draw_patches(void)
{
    uint32_t now = plat_ms();
    int i, hot1 = now - ui.edit_t[0] < 600u, hot4 = now - ui.edit_t[3] < 600u;
    char t[16];
    for (int32_t band_ = 0; band_ < 144; band_ += SMALL_BAND) {   /* (1.2.1) in two bands: the canvas is 87 rows */
        cv_begin(240, SMALL_BAND, C_BLACK);
        cv_oy = -band_;
    cv_rect(6, 5, 18, 13, hot1 ? C_HI : C_LINE);
    cv_text(9, 5, &FONT_T, "K1", hot1 ? C_BLACK : C_GRAY);
    cv_text(32, 3, &FONT_XS, "Bank", hot1 ? C_WHITE : C_GRAY);
    for (i = 0; i < N_BANK; i++) {                   /* A..D, each with how many of its slots hold a patch */
        int32_t x = 92 + i * 36, n = __builtin_popcountll(patch_here >> (i * 16) & 0xFFFFull);
        int on = i == (int)bank;
        if (on)
            cv_rect(x, 2, 34, 20, C_HI);
        else {
            cv_rect(x, 2, 34, 1, C_LINE); cv_rect(x, 21, 34, 1, C_LINE);
            cv_rect(x, 2, 1, 20, C_LINE); cv_rect(x + 33, 2, 1, 20, C_LINE);
        }
        t[0] = (char)('A' + i);
        t[1] = 0;
        cv_text(x + 5, 3, &FONT_XS, t, on ? C_BLACK : C_GRAY);
        int_text(n, t);
        rtext(x + 30, 7, &FONT_T, t, on ? C_BLACK : C_DIM);
    }
    for (i = 0; i < 16; i++) {                       /* the slots: a patch lit, the one playing bright */
        int slot = bank * 16 + i, here = (int)(patch_here >> slot & 1u), cur = slot == set.last_patch;
        int32_t x = 4 + (i & 3) * 59, y = 28 + (i >> 2) * 23;
        uint16_t bg = cur ? C_HI : here ? C_LINE : C_BLACK, fg = cur ? C_BLACK : here ? C_HI : C_DIM;
        cv_rect(x, y, 56, 20, bg);
        if (!here && !cur) {
            cv_rect(x, y, 56, 1, C_LINE); cv_rect(x, y + 19, 56, 1, C_LINE);
            cv_rect(x, y, 1, 20, C_LINE); cv_rect(x + 55, y, 1, 20, C_LINE);
        }
        slot_name(slot, t);
        cv_text(x + 6, y + 1, &FONT_XS, t, fg);
    }
    cv_rect(6, 126, 18, 13, hot4 ? C_HI : C_LINE);
    cv_text(9, 126, &FONT_T, "K4", hot4 ? C_BLACK : C_GRAY);
    cv_text(32, 124, &FONT_XS, "Keep settings", hot4 ? C_WHITE : C_GRAY);
    rtext(234, 124, &FONT_XS, set_dirty ? "unsaved: turn right" : "kept", set_dirty ? C_AMB : C_DIM);
    cv_oy = 0;
        cv_blit(0, (uint32_t)(36 + band_));
    }
}

#include "surf_draw.h"                 /* (1.4.0) the Surface tab in 3-D */

/* (1.2.0) EDIT's last tab: the surface as big as the middle allows (1.4.0: in 3-D), the four knobs' positions at its sides */
static void draw_surface_page(void)
{
    int b, k;
    for (b = 0; b < 2; b++) {
        int32_t top = b * BIG_BAND;
        cv_begin(240, BIG_BAND, C_BLACK);
        cv_oy = -top;
        draw_surface_3d(36, 3, 168, 168, top, BIG_BAND);
        for (k = 0; k < 4; k++) {        /* T, G left; S, M right: each knob a bar up from its middle */
            static const char *const L[4] = {"T", "G", "S", "M"};
            int32_t x = k < 2 ? 6 + k * 13 : 212 + (k - 2) * 13, y0 = 20, h = 140, mid = y0 + h / 2;
            int32_t e = mid - (int32_t)(fm_clampf(S.kmod[k], -1.0f, 1.0f) * (float)(h / 2));
            int hot = plat_ms() - ui.edit_t[k] < 600u;
            cv_text(x, 4, &FONT_T, L[k], hot ? C_WHITE : C_GRAY);
            cv_rect(x + 2, y0, 3, h, C_LINE);
            cv_rect(x + 2, e < mid ? e : mid, 3, (e < mid ? mid - e : e - mid) + 1, hot ? C_HI : C_AMB);
            cv_rect(x, mid, 7, 1, C_GRAY);
        }
        cv_oy = 0;
        cv_blit(0, (uint32_t)(BIG_Y + top));
    }
}

/* (1.4.0) Perform: the surface large on the left, what is playing on the right, the performance keys' state as chips
   under them, to the foot of the screen (the help is Setup's Shortcuts tab; a knob shows its level in the header as it
   turns). While it plays, 10 times a second, only what moves is drawn again: the surface's box and the chips (the drum
   chip flashes, Recall's lights), not the text (draw_home_anim); the whole of it once a second besides */
#define HOME_H 204                       /* the middle's rows: 36 to the foot */
#define HOME_BAND 68                     /* (three bands: the canvas is 87 rows) */
#define HOME_SX 2                        /* the surface's box */
#define HOME_SY 2
#define HOME_SW 144
#define HOME_TX 152                      /* the text's column */
#define HOME_TW 86
#define HOME_CY 150                      /* the chips' three rows */

/* a row of n chips across the width, each its label's width and an equal share of what is left: 0 off, 1 on, 2 lit */
static void home_row(int32_t y, int n, const char *const *s, const uint8_t *st)
{
    int32_t sum = 0, x = 4, extra;
    int i;
    for (i = 0; i < n; i++)
        sum += text_w(&FONT_XS, s[i]);
    extra = (232 - 4 * (n - 1) - sum) / n;
    for (i = 0; i < n; i++) {
        int32_t w = text_w(&FONT_XS, s[i]) + extra;
        cv_rect(x, y, w, 16, st[i] == 2 ? C_HI : st[i] ? C_AMB : C_LINE);
        cv_text(x + extra / 2, y, &FONT_XS, s[i], st[i] ? C_BLACK : C_DIM);
        x += w + 4;
    }
}

/* the chips, three rows (rows: a bit each). 1, the performance keys' states: latch, freeze, fill, the keys on the drums,
   the scene. 2, what sounds: the layers, the generators, the drums (lit as they hit), Recall (lit while it plays).
   3, how it plays (Setup): Key lock, a MIDI clock followed, any part locked against rolls, the drums MIDI only */
static void home_chips(int rows)
{
    int i;
    if (rows & 1) {
        char sc[10];
        const char *L[5] = {"LATCH", "FREEZE", "FILL", "DRUM KEYS", sc};
        uint8_t st[5];
        text_cpy(sc, "SCENE", sizeof sc);
        if (scene_cur < NSCENE) {
            sc[5] = ' ';
            sc[6] = (char)('1' + scene_cur);
            sc[7] = 0;
        }
        st[0] = ui.latch ? 2 : 0;
        st[1] = S.target[P_RV_FREEZE] >= 0.5f ? 2 : 0;
        st[2] = ui.fill ? 2 : 0;
        st[3] = S.keys_to == 3 || (ui_func(0) == GEN_PERC && ui_func(1) == GEN_PERC) ? 2 : 0;
        st[4] = scene_cur < NSCENE ? 2 : 0;
        home_row(HOME_CY, 5, L, st);
    }
    if (rows & 2) {
        static const char *const L[5] = {"L1", "L2", "GEN", "DRM", "RECALL"};
        uint8_t st[5];
        for (i = 0; i < 4; i++) {
            int off = i < 3 ? ui.mute[i] : !pint(&S, P_DR_ON);
            float fl = 0.0f;
            if (i == 3) { int d; for (d = 0; d < NUM_DRUMS; d++) if (S.dr.flash[d] > fl) fl = S.dr.flash[d]; }
            st[i] = (uint8_t)(off ? 0 : fl > 0.5f ? 2 : 1);
        }
        st[4] = !rc_is_on() ? 0 : rp.playing ? 2 : 1;   /* (1.4.0) */
        home_row(HOME_CY + 18, 5, L, st);
    }
    if (rows & 4) {
        static const char *const L[4] = {"KEY LOCK", "CLOCK", "LOCKS", "DRM MIDI"};
        uint8_t st[4];
        int lk = 0;
        for (i = 0; i < NUM_SECTIONS; i++)
            lk |= S.locked[i];
        st[0] = set.key_lock ? 1 : 0;
        st[1] = S.clk.bpm > 0.0f ? 1 : 0;
        st[2] = lk ? 1 : 0;
        st[3] = set.drum_midi ? 1 : 0;
        home_row(HOME_CY + 36, 4, L, st);
    }
}

static int32_t home_line(int32_t y, char *t, const felucca_font_t *f, int32_t lh, uint16_t c)
{                                        /* a line of Perform's text, on two when it is long (broken at the last space that
                                            lets the first fit; none, cut): where the next goes */
    int i, br = -1;
    if (text_w(f, t) <= HOME_TW) {
        clip_text(HOME_TX, y, HOME_TW, f, t, c);
        return y + lh;
    }
    for (i = 0; t[i]; i++)
        if (t[i] == ' ') {
            t[i] = 0;
            if (text_w(f, t) <= HOME_TW)
                br = i;
            t[i] = ' ';
        }
    if (br <= 0) {
        clip_text(HOME_TX, y, HOME_TW, f, t, c);
        return y + lh;
    }
    t[br] = 0;
    clip_text(HOME_TX, y, HOME_TW, f, t, c);
    clip_text(HOME_TX, y + lh, HOME_TW, f, t + br + 1, c);
    t[br] = ' ';
    return y + 2 * lh;
}

static void home_text(void)              /* what is playing: the scale, the rhythm and the surface, the layers, the style */
{
    char t[48];
    int32_t y;
    value_text(P_SCALE, norm_of(P_SCALE), t, sizeof t);
    y = home_line(2, t, &FONT_B, 20, C_HI) + 4;
    text_cpy(t, rh_engine_name(pint(&S, P_RH_ENGINE)), sizeof t);
    y = home_line(y, t, &FONT_XS, 16, C_GRAY);
    value_text(P_SURFACE, S.base[P_SURFACE], t, sizeof t);
    y = home_line(y, t, &FONT_XS, 16, C_GRAY) + 4;
    {   /* both playing: "Orbit / Drift"; routed: the carrier, then how the modulator acts on it, e.g. "Lorenz x Euclid"
           (Multiplies), "Lorenz + Euclid" (Adds), "Lorenz on Orbit" (Moves) */
        int mi = gen_modulator(&S);
        if (mi < 0) { text_cpy(t, gen_name(pint(&S, P_G1_FUNC)), sizeof t); text_cat(t, " / "); text_cat(t, gen_name(pint(&S, P_G2_FUNC))); }
        else {
            int ro = pint(&S, LP(mi, P_G1_ROUTE));
            text_cpy(t, gen_name(pint(&S, LP(1 - mi, P_G1_FUNC))), sizeof t);
            text_cat(t, ro == ROUTE_MOVE ? " on " : ro == ROUTE_ADD ? " + " : " x ");
            text_cat(t, ro == ROUTE_MOVE ? gen_name(pint(&S, LP(mi, P_G1_FUNC))) : env_name(pint(&S, LP(mi, P_G1_ENV))));
        }
    }
    y = home_line(y, t, &FONT_XS, 16, ui.mute[2] ? C_DIM : C_AMB) + 4;
    t[0] = 0;
    if (S.style == STYLE_DRUMKIT) { text_cat(t, "Kit: "); text_cat(t, STYLE_N[synth_kit_genre(S.seed)]); }   /* (1.0.14: its genre) */
    else text_cat(t, STYLE_N[S.style % NUM_STYLES]);
    y = home_line(y, t, &FONT_XS, 16, C_GRAY);
    if (set.last_patch >= 0) {
        char u[8];
        text_cpy(t, "patch ", sizeof t);
        slot_name(set.last_patch, u);
        text_cat(t, u);
    } else {
        text_cpy(t, "#", sizeof t);
        int_text((int32_t)S.seed, t + 1);
    }
    home_line(y, t, &FONT_XS, 16, C_GRAY);
}

static void draw_home(void)              /* all of it */
{
    int32_t band_;
    for (band_ = 0; band_ < HOME_H; band_ += HOME_BAND) {
        cv_begin(240, HOME_BAND, C_BLACK);
        cv_oy = -band_;
        draw_surface_3d(HOME_SX, HOME_SY, HOME_SW, HOME_SW, band_, HOME_BAND);   /* (1.4.0: in 3-D) */
        home_text();                     /* (each band its rows of it: the text may reach the chips') */
        if (band_ + HOME_BAND > HOME_CY)
            home_chips(7);
        cv_oy = 0;
        cv_blit(0, (uint32_t)(36 + band_));
    }
}

static void draw_home_anim(void)         /* (1.4.0) what moves alone: the surface's box, the chips' rows */
{
    int32_t band_;
    for (band_ = 0; band_ < HOME_SW + 4; band_ += (HOME_SW + 4) / 2) {   /* (two bands, as wide as the box) */
        cv_begin(HOME_SX + HOME_SW + 2, (HOME_SW + 4) / 2, C_BLACK);
        cv_oy = -band_;
        draw_surface_3d(HOME_SX, HOME_SY, HOME_SW, HOME_SW, band_, (HOME_SW + 4) / 2);
        cv_oy = 0;
        cv_blit(0, (uint32_t)(36 + band_));
    }
    cv_begin(240, 16, C_BLACK);          /* the second row alone: the one that moves (the first, the keys' states, changes
                                            with a redraw of all) */
    cv_oy = -(HOME_CY + 18);
    home_chips(2);
    cv_oy = 0;
    cv_blit(0, (uint32_t)(36 + HOME_CY + 18));
}

static void draw_perf_map(void)          /* PLAY held: what each white key does, in key order */
{
    int i;
    for (int32_t band_ = 0; band_ < 144; band_ += SMALL_BAND) {   /* (1.2.1) in two bands: the canvas is 87 rows */
        cv_begin(240, SMALL_BAND, C_BLACK);
        cv_oy = -band_;
    for (i = 0; i < PK_NONE; i++) {
        int32_t x = 2 + (i % 4) * 60, y = (i / 4) * 36, on = 0;
        int mute = i >= PK_MBANK && i <= PK_MDRUM;
        char k[4];
        if (i <= PK_S4)
            on = scene_cur == i;
        else if (i == PK_FILL) on = ui.fill;
        else if (i == PK_FREEZE) on = (S.target[P_RV_FREEZE] >= 0.5f);
        else if (i == PK_LATCH) on = ui.latch;
        else if (i == PK_MDRUM) on = !pint(&S, P_DR_ON);
        else if (i == PK_DKEYS) on = S.keys_to == 3 || (ui_func(0) == GEN_PERC && ui_func(1) == GEN_PERC);   /* (1.1.0: the patch's; or Percussion on both) */
        else if (i == PK_RECALL) on = rc_is_on();
        else if (mute) on = ui.mute[i - PK_MBANK];
        cv_rect(x, y, 56, 33, on ? C_HI : C_LINE);
        int_text(i + 1, k);
        cv_text(x + 4, y + 2, &FONT_T, k, on ? C_BLACK : C_DIM);
        clip_text(x + 4, y + 14, 50, &FONT_XS, PK_N[i], on ? C_BLACK : C_WHITE);
        if (mute)
            rtext(x + 52, y + 2, &FONT_T, "MUTE", on ? C_BLACK : C_DIM);
        if (i <= PK_S4 && (scene_set >> i & 1u))
            rtext(x + 52, y + 2, &FONT_T, "SET", on ? C_BLACK : C_HI);
    }
    /* (1.4.0: the 16th key Recall's; the hint that stood there, Hold a scene: store, under the map now: draw_footer) */
    cv_oy = 0;
        cv_blit(0, (uint32_t)(36 + band_));
    }
}

static void prof_refresh(void)
{
    uint32_t i, now = plat_ms(), blocks = S.prof_blocks, db;
    if (now - ui.pf_t < 500u)
        return;
    ui.pf_t = now;
    db = blocks - ui.pf_blocks_last;
    ui.pf_blocks_last = blocks;
    for (i = 0; i < PROF_N; i++) {
        uint32_t v = S.prof[i], d = v - ui.pf_last[i];
        ui.pf_last[i] = v;
        ui.pf_us[i] = db ? d / db / PLAT_TICKS_PER_US : 0u;
    }
    ui.pf_peak_us = S.prof_peak / PLAT_TICKS_PER_US;
    S.prof_peak = 0;
    if (ui.pf_peak_us > ui.pf_peak_hold)
        ui.pf_peak_hold = ui.pf_peak_us;
    ui.pf_cpu = plat_cpu_pct();
    ui.redraw = 1;
}

static void draw_load(void)              /* the profiler: where each block's time goes */
{
    /* (Generators is a part of Control, not beside it: rhythm, motions, harmony, drum triggers, timed inside the tick;
       the drums' sound is timed with the effects) */
    static const char *const ROW_N[] = {" of it, gens", "Control", "Layer 2 wait", "Layer 1", "Drums + FX", "Total", "Layer 2"};
    static const uint8_t ROW_ORDER[] = {PROF_CTRL, PROF_SEQ, PROF_BANK, PROF_PADWORK, PROF_PAD, PROF_FX, PROF_TOTAL};
    char t[48], n[12];
    uint32_t i, tot = ui.pf_us[PROF_TOTAL] * 100u / BUDGET_US, plat = ui.pf_cpu > tot ? ui.pf_cpu - tot : 0u;
    int32_t y = 0;
    for (int32_t band_ = 0; band_ < 144; band_ += SMALL_BAND) {   /* (1.2.1) in two bands: the canvas is 87 rows */
        cv_begin(240, SMALL_BAND, C_BLACK);
        cv_oy = -band_;
        y = 0;                       /* (each band from the top) */
    for (i = 0; i < sizeof ROW_ORDER; i++, y += 15) {
        uint32_t id = ROW_ORDER[i], us = ui.pf_us[id], w = us * 100u / BUDGET_US;
        int total = id == PROF_TOTAL;
        const char *nm = id == PROF_PADWORK && S.par_on ? "Layer 2 (core 2)" : ROW_N[id];
        cv_text(6, y, &FONT_XS, nm, total ? C_WHITE : C_GRAY);
        cv_rect(84, y + 6, 100, 4, C_LINE);
        cv_rect(84, y + 6, (int32_t)(w > 100u ? 100u : w), 4, w > 85u ? C_WHITE : total ? C_HI : C_AMB);
        int_text((int32_t)w, t);
        text_cat(t, "%");
        rtext(234, y, &FONT_XS, t, total ? C_WHITE : C_HI);
    }
    y += 3;
    cv_rect(0, y - 2, 240, 1, C_LINE);
    t[0] = 0;
    text_cat(t, "Peak ");
    int_text((int32_t)(ui.pf_peak_hold * 100u / BUDGET_US), n);
    text_cat(t, n);
    text_cat(t, "%   Platform (USB, BT) ");
    int_text((int32_t)plat, n);
    text_cat(t, n);
    text_cat(t, "%");
    cv_text(6, y, &FONT_XS, t, ui.pf_peak_hold * 100u / BUDGET_US > 90u ? C_WHITE : C_AMB);
    t[0] = 0;
    text_cat(t, "Xruns ");
    int_text((int32_t)plat_xruns(), n);
    text_cat(t, n);
    text_cat(t, "   over 90% ");
    int_text((int32_t)overloads, n);
    text_cat(t, n);
    text_cat(t, "   voices ");
    int_text(S.eng.n_active, n);
    text_cat(t, n);
    text_cat(t, "/");
    int_text(S.cap_nodes, n);
    text_cat(t, n);
    text_cat(t, "+");
    int_text(S.cap_pad_voices, n);       /* (1.0.11: layer 2's cap too, the governor's) */
    text_cat(t, n);
    cv_text(6, y + 15, &FONT_XS, t, C_GRAY);
    cv_oy = 0;
        cv_blit(0, (uint32_t)(36 + band_));
    }
}

static void draw_footer(void)
{
    if (big_page()) {
        draw_footer_big();
        return;
    }
    cv_begin(240, 60, C_BLACK);
    cv_rect(0, 0, 240, 1, C_LINE);
    if (ui.page == PG_SETUP && ui.sub[PG_SETUP] == SS_LOAD) {
        /* the cuts, compact: each on its knob */
        const sub_t *sb = &SUB_SETUP[ui.sub[PG_SETUP]];
        int k;
        for (k = 0; k < 4; k++) {
            char n[40], v[40];
            int32_t x = 4 + (k & 1) * 118, y = 4 + (k >> 1) * 26;
            char tag[3] = {'K', (char)('1' + k), 0};
            if (sb->it[k] < 0)
                continue;
            item_name(sb->it[k], n, sizeof n);
            item_value(sb->it[k], v, sizeof v);
            cv_text(x, y, &FONT_T, tag, C_DIM);
            clip_text(x + 18, y - 2, 96, &FONT_XS, n, C_GRAY);
            clip_text(x + 18, y + 10, 96, &FONT_XS, v, C_HI);
        }
        cv_blit(0, 180);
        return;
    }
    if (ui.page == PG_PATCH) {
        char t[48] = "SAVE + key:  save to ";
        text_cat(t, BANK_N[bank]);
        cv_text(6, 4, &FONT_XS, t, C_GRAY);
        text_cpy(t, "HOME + key:  load from ", sizeof t);
        text_cat(t, BANK_N[bank]);
        cv_text(6, 20, &FONT_XS, t, C_GRAY);
        cv_text(6, 36, &FONT_XS, "OCT - / +: bank   /   SAVE + OCT+: settings", C_DIM);
        cv_blit(0, 180);
        return;
    }
    if (ui.page == PG_HOME) {            /* (1.4.0) Perform: its middle runs to the foot; the map's hint alone here */
        if (!perf_map_shown())
            return;
        cv_text(6, 4, &FONT_XS, "A scene key held 1 s: store the scene", C_GRAY);
        cv_text(6, 20, &FONT_XS, "Let go of PLAY: back   /   Setup: Shortcuts", C_DIM);
    } else {
        /* the sub-pages as tabs; the one shown lit */
        const page_t *pg = &PAGES[ui.page];
        int s, cur = ui.sub[ui.page], first = cur > 1 ? cur - 1 : 0;
        int32_t x = 6;
        if (first > 0)
            x = cv_text(x, 4, &FONT_XS, "< ", C_DIM);
        for (s = first; s < pg->nsub && x < 230; s++) {
            int32_t w = text_w(&FONT_XS, pg->sub[s].name);
            if (x + w > 232) {
                cv_text(x, 4, &FONT_XS, ">", C_DIM);
                break;
            }
            cv_text(x, 4, &FONT_XS, pg->sub[s].name, s == cur ? C_HI : C_DIM);
            if (s == cur)
                cv_rect(x, 20, w, 2, C_HI);
            x += w + 12;
        }
        if (ui.page == PG_SETUP && ui.sub[PG_SETUP] == SS_BT)
            cv_text(6, 30, &FONT_XS, "REC: scan   /   K3 right: connect, left: hang up", C_DIM);
        else if (ui.page == PG_SETUP)
            cv_text(6, 30, &FONT_XS, "SELECT: pages   /   SAVE + OCT+: keep settings", C_DIM);
        else if (ui.page == PG_LFO && ui.sub[PG_LFO] == 0)
            cv_text(6, 30, &FONT_XS, "None clears   /   SAVE + LFO keeps routes", C_DIM);
        else
            cv_text(6, 30, &FONT_XS, "REC + button: roll   /   SAVE + button: lock", C_DIM);
    }
    cv_blit(0, 180);
}

/* (1.2.0) the pages that move between redraws, 10 times a second (4 while a Bluetooth link is made): Perform while it
   plays or a route moves a knob, the live rhythm view and the Patterns tab while the bar clock runs, the LFO tabs, and
   a page with a row the matrix moves. One page is on screen at a time: never more than Perform cost before */
static int routed(int dst)               /* a route (with a source) goes to dst */
{
    int i;
    for (i = 0; i < MOD_SLOTS; i++)
        if (S.slot[i].src && S.slot[i].dst == dst && S.slot[i].depth != 0.0f)
            return 1;
    return 0;
}

static int anim_page(void)
{
    int k;
    if (ui.help)
        return 0;
    if (ui.page == PG_HOME) {
        if (S.transport)
            return 1;
        for (k = 0; k < NUM_MACRO; k++)
            if (routed(MOD_DST_KNOB + k))
                return 1;
        return 0;
    }
    if (ui.page == PG_SEQ && ui.sub[PG_SEQ] <= 1)   /* (Live; Patterns' playhead) */
        return ui.sub[PG_SEQ] == 0 ? bar_runs(&S) || S.transport : S.transport;
    if (ui.page == PG_LFO && ui.sub[PG_LFO] > 0)
        return 1;
    if (ui.page == PG_EXCITE && ui.sub[PG_EXCITE] == FE_SURFACE)
        return 1;
    if (ui.page == PG_GLO)               /* (1.3.0) the countdown, the maps and the harmonograph move with the mode */
        return glo_mode != GM_NONE && !glo_paused;
    if (PAGES[ui.page].sub && ui.page != PG_SETUP && ui.page != PG_PATCH) {
        const sub_t *sb = &PAGES[ui.page].sub[ui.sub[ui.page]];
        for (k = 0; k < 4; k++)
            if (sb->it[k] >= 0 && sb->it[k] < NUM_PARAMS && routed(sb->it[k]))
                return 1;
    }
    return 0;
}

static int perf_map_shown(void)
{
    return ui.page == PG_HOME && (ui.btn >> B_PLAY & 1u) && ui.play_t && plat_ms() - ui.play_t > 150u;
}

#include "glo_draw.h"                    /* (1.3.0) GLO's screens */

static void draw_shortcuts(void)         /* (1.4.0) Setup's Shortcuts: the list, from the line K1 chose */
{
    int b, i;
    for (b = 0; b < 2; b++) {
        int32_t top = b * BIG_BAND;
        cv_begin(240, BIG_BAND, C_BLACK);
        cv_oy = -top;
        for (i = 0; i < SC_ROWS && sc_top + i < SC_N; i++) {
            const char *const *l = SC_L[sc_top + i];
            int32_t y = 2 + 13 * i;
            if (y + 13 <= top || y >= top + BIG_BAND)
                continue;
            if (!l[1]) {                 /* a heading (the first: how to move through them) */
                clip_text(8, y, 224, &FONT_XS, l[0], C_HI);
                if (sc_top + i == 0)
                    rtext(230, y, &FONT_XS, "K1: scroll", C_DIM);
            }
            else {
                clip_text(14, y, 84, &FONT_XS, l[0], C_WHITE);
                clip_text(100, y, 132, &FONT_XS, l[1], C_GRAY);
            }
        }
        {   /* where in the list: a bar at the right */
            int32_t h = 170 * SC_ROWS / SC_N, y = 2 + (170 - h) * sc_top / (SC_N - SC_ROWS);
            cv_rect(236, 2, 2, 170, C_LINE);
            cv_rect(236, y, 2, h, C_AMB);
        }
        cv_oy = 0;
        cv_blit(0, (uint32_t)(BIG_Y + top));
    }
}

static void draw_main(void)
{
    if (perf_map_shown())
        draw_perf_map();
    else if (ui.page == PG_HOME)
        draw_home();
    else if (ui.page == PG_SETUP && ui.sub[PG_SETUP] == SS_LOAD)
        draw_load();
    else if (ui.page == PG_PATCH)
        draw_patches();
    else if (ui.page == PG_SETUP && ui.sub[PG_SETUP] == SS_SHORT)
        draw_shortcuts();
    else if (ui.help && big_page())
        draw_help();
    else if (ui.page == PG_SEQ && ui.sub[PG_SEQ] == 0)
        draw_rhythm();
    else if (ui.page == PG_GLO)          /* (1.3.0) the song and the walk */
        draw_glo();
    else if (ui.page == PG_EXCITE && ui.sub[PG_EXCITE] == FE_SURFACE)
        draw_surface_page();
    else if (ui.page == PG_LFO && ui.sub[PG_LFO] == 0)
        draw_routes();
    else if (ui.page == PG_LFO)
        draw_lfo(ui.sub[PG_LFO] - 1);
    else
        draw_items(&PAGES[ui.page].sub[ui.sub[ui.page]]);
}

static void draw(void)
{
    draw_header();
    draw_main();
    draw_footer();
}

static void lights(void)
{
    uint32_t b = 0, k, keys = ui.keys, dimk = 0;
    if (ui.page >= PG_SCALE && ui.page <= PG_GLO)
        b |= 1u << PAGES[ui.page].btn;
    if (ui.page == PG_HOME || ui.page == PG_SETUP)
        b |= 1u << B_HOME;
    if (S.transport)
        b |= 1u << B_PLAY;
    if (ui.rec_t)
        b |= 1u << B_REC;
    if (set_dirty)
        b |= 1u << B_SAVE;
    if (ui.btn >> B_PLAY & 1u) {         /* the performance keys: the ones that do something, the ones on */
        for (k = 0; k < PK_NONE; k++) {
            int on = k <= PK_S4 ? scene_cur == k : k == PK_FILL ? ui.fill : k == PK_FREEZE ? (S.target[P_RV_FREEZE] >= 0.5f) :
                     k == PK_LATCH ? ui.latch : (k >= PK_MBANK && k <= PK_MSEQ) ? ui.mute[k - PK_MBANK] :
                     k == PK_MDRUM ? !pint(&S, P_DR_ON) : k == PK_DKEYS ? S.keys_to == 3 || (ui_func(0) == GEN_PERC && ui_func(1) == GEN_PERC) : k == PK_RECALL ? rc_is_on() : 0;
            if (on)
                keys |= 1u << WK[k];
            else
                dimk |= 1u << WK[k];
        }
    } else if (glo_song_tab() && !(ui.btn >> B_SAVE & 1u)) {   /* (1.3.0) the Song tabs: the patches in the song */
        keys |= glo_song_lights();
    } else if (ui.btn >> B_SAVE & 1u || ui.btn >> B_HOME & 1u || ui.page == PG_PATCH) {
        keys |= (uint32_t)(patch_here >> (bank * 16) & 0xFFFFu);   /* the active bank's slots that hold a patch */
        if (set.last_patch >= 0 && set.last_patch / 16 == bank) {   /* (the patch you are playing, last loaded or saved:
                                                    its key blinks, about twice a second, so you see where SAVE would put it
                                                    back; lit 2/3 of the time, dark 1/3) */
            uint32_t m = 1u << (set.last_patch % 16);
            if (plat_ms() % 480u >= 320u)
                keys &= ~m;
            else
                keys |= m;
        }
    } else {
        for (k = 0; k < NKEYS; k++) {
            int nd = key_to_node(k);
            if (nd >= 0 && S.eng.node[nd].active && S.eng.node[nd].level > 2e-4f)
                keys |= 1u << k;
        }
        keys |= latched;
    }
    plat_lights(b, keys, 0, dimk, 1);
}

void app_ui_init(void)
{
    theme_apply(set.theme);
    touch_on(1);
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.pend_id = -1;
    ui.page = PG_HOME;
    ui.redraw = 1;
    rng_ui ^= plat_ticks24();
    if (set.bt_on) {                     /* Bluetooth audio: on as it was left, the last device called again */
        bta_on(1);
        if (set.bt_auto)
            bta_reconnect(0);
    }
}

void app_frame(void)
{
    {   /* the load governor's way back up */
        static uint32_t gov_step;
        uint32_t t = plat_ms();
        if (t - gov_last_ms > 4000u && t - gov_step > 4000u && plat_cpu_pct() < 75u) {
            if (S.cap_nodes < (int)set.cap_nodes) { S.cap_nodes++; gov_step = t; }
            else if (S.cap_pad_voices < (int)set.cap_pad) { S.cap_pad_voices++; gov_step = t; }
        }
    }
    static uint32_t last_draw, last_bt, last_full;
    uint32_t now = plat_ms();
    if (S.build_req) {                   /* the render is waiting: the rebuild, here */
        synth_build_now(&S);
        builds++;
    }
    if (builds != built_seen) {
        built_seen = builds;
        sort_nodes();
        rc_scale();                      /* (1.4.0) Recall: the scale's notes an octave */
    }
    if (!S.build_req)
        mo_pitches();                    /* (MIDI out: the notes' pitches, when they change) */
    mo_knobs();
    bta_sim_tick();
    {   /* the battery's bars: the header shows them */
        static int last_batt = -2;
        int b = plat_battery();
        if (b != last_batt) {
            last_batt = b;
            ui.redraw = 1;
        }
    }
    if ((uint32_t)bta_state() != last_bt) {
        last_bt = (uint32_t)bta_state();
        if (last_bt == PLAT_BTA_STREAMING)
            app_say("Bluetooth audio", "streaming (the speaker is muted)");
        ui.redraw = 1;
    }
    input();
    glo_tick();                          /* (1.3.0) the song's bars, the walk's steps */
    rc_tick();                           /* (1.4.0) Recall: listening, playing, saving */
    ann_tick(now);
    if (ui.page == PG_SETUP)
        prof_refresh();
    if (ui.msg_until && now >= ui.msg_until) {
        ui.msg_until = 0;
        ui.redraw = 1;
    }
    {   /* (1.0.11) a roll ends a few blocks after it was asked for (a part a block): the page drawn as it was asked showed
           its first parts' values (a drum's pattern as Linear) until something else redrew it */
        static uint32_t rolls_seen;
        uint32_t rd = synth_rolls_done();
        if (rd != rolls_seen) {
            rolls_seen = rd;
            ui.redraw = 1;
        }
    }
    {   /* (1.0.12) a MIDI clock starts and stops the transport and sets the tempo, with no hand on the panel: the
           header (its tempo, the play triangle) drawn again when either changes */
        static float shown_bpm = -1.0f;
        static uint8_t shown_run = 2;
        float d = S.clk.bpm - shown_bpm;
        if (S.transport != shown_run || d > 0.6f || d < -0.6f || (S.clk.bpm == 0.0f) != (shown_bpm == 0.0f)) {
            if (shown_run != 2)          /* (a tempo hovering at a half BPM: not a redraw each way) */
                ui.redraw = 1;
            shown_run = S.transport;
            shown_bpm = S.clk.bpm;
        }
    }
    rv_poll();                           /* (1.2.0) the live view's hits and threshold, every pass */
    /* the screen: everything when something changed; between, only what moves (the surface on Perform while it plays, 10 times a
       second) and a knob's highlight going out */
    {
        static uint8_t map_was;
        uint32_t k, hot = 0;
        uint8_t map = (uint8_t)perf_map_shown();
        for (k = 0; k < 4u; k++)
            if (ui.edit_t[k] && now - ui.edit_t[k] >= 600u && now - ui.edit_t[k] < 700u)
                hot = 1;
        if (map != map_was) {
            map_was = map;
            ui.redraw = 1;
        }
        /* while a Bluetooth link is being made, the screen goes out a part at a time (header, middle, footer: one a
           frame) and the surface 4 times a second, so the main loop is never long between its Bluetooth polls: a reply
           the device sends meanwhile waits in the radio's queue (BTI_RING), and a full queue would lose it */
        static uint8_t parts;
        int slow = bt_busy() && bta_state() != PLAT_BTA_STREAMING;
        uint32_t t0 = plat_ticks24(), dt;
        if (ui.redraw) {
            ui.redraw = 0;
            last_draw = now;
            last_full = now;
            if (slow)
                parts = 7;
            else {
                parts = 0;
                draw();
            }
        } else if (parts) {
            if (parts & 1u) draw_header();
            else if (parts & 2u) draw_main();
            else draw_footer();
            parts &= (uint8_t)(parts - 1u);
        } else if ((!map && anim_page() && now - last_draw >= (slow ? 250u : 100u)) ||
                   (hot && now - last_draw >= 100u)) {
            last_draw = now;
            ui_part = !hot && now - last_full < 1000u;   /* (1.4.0) what moves alone; all of it once a second */
            if (!ui_part)
                last_full = now;
            if (ui_part && ui.page == PG_HOME)
                draw_home_anim();
            else
                draw_main();
            ui_part = 0;
        }
        dt = (plat_ticks24() - t0) / PLAT_TICKS_PER_US;
        if (dt > ui_draw_max)
            ui_draw_max = dt;
    }
    lights();
}

#ifdef PLAT_HOST
#include <stdio.h>
#include <math.h>
static uint32_t dr_last;
static float g_kept[NUM_PARAMS];
/* (the tests'): this sound saved in an older layout of NP parameters in slot n: the parameters past NP dropped (and
   routes to them), with a route from LFO 1 to the Groove knob in its last matrix slot and, past FIRST, one from LFO 1
   to parameter FIRST (a withdrawn one) in its first, at that layout's numbering */
#define MAKE_OLD(FN, T, NP, MAGIC, FIRST) \
static int FN(int sl) \
{ \
    static T o; \
    int i, k; \
    fill_patch(&pbuf); \
    memset(&o, 0, sizeof o); \
    o.magic = MAGIC; o.nparams = (NP); o.nslots = MOD_SLOTS; o.seed = pbuf.seed; o.style = pbuf.style; \
    o.scene_set = pbuf.scene_set; \
    for (i = 0; i < (FIRST); i++) { \
        o.p[i] = pbuf.p[i]; \
        for (k = 0; k < KNOB_WP; k++) o.kpath[i][k] = pbuf.kpath[i][k]; \
        for (k = 0; k < NSCENE; k++) o.scene[k][i] = pbuf.scene[k][i]; \
    } \
    memcpy(o.slot, pbuf.slot, sizeof o.slot); \
    for (k = 0; k < MOD_SLOTS; k++) \
        if (o.slot[k].dst >= NUM_PARAMS) o.slot[k].dst = (uint8_t)(o.slot[k].dst - NUM_PARAMS + (NP)); \
        else if (o.slot[k].dst >= (FIRST)) o.slot[k].src = 0; \
    if ((FIRST) < (NP)) { o.slot[0].src = SRC_LFO1; o.slot[0].dst = (uint8_t)(FIRST); o.slot[0].depth = .5f; } \
    o.slot[MOD_SLOTS - 1].src = SRC_LFO1; o.slot[MOD_SLOTS - 1].dst = (uint8_t)((NP) + 1); o.slot[MOD_SLOTS - 1].depth = .5f; \
    memcpy(o.macro, pbuf.macro, sizeof o.macro); memcpy(o.locked, pbuf.locked, sizeof o.locked); \
    memcpy(o.scene_macro, pbuf.scene_macro, sizeof o.scene_macro); \
    if (plat_store_save(patch_obj(sl), &o, sizeof o) != 0) return 0; \
    patch_here |= 1ull << sl; \
    return 1; \
}
MAKE_OLD(make_old9, patch9_t, NUM_PARAMS_9, PATCH_MAGIC_9, NUM_PARAMS_9)
MAKE_OLD(make_oldF, patchF_t, NUM_PARAMS_F, PATCH_MAGIC_F, NUM_PARAMS_F)
MAKE_OLD(make_oldM, patchM_t, NUM_PARAMS_M, PATCH_MAGIC, NUM_PARAMS_M)   /* (1.0.14) 1.0.13's, before Partials */
MAKE_OLD(make_oldN, patchN_t, NUM_PARAMS_N, PATCH_MAGIC, NUM_PARAMS_N)   /* (1.0.15) 1.0.14's, before FBAM */
/* (1.0.11, a test's) a 1.0.10 patch (MNPL): this sound, each drum on the 1.0.8 library's 5th line of its part (stored as
   1.0.8's place) and the scale at MNPL's count; its Groove knob paths 2 old 127ths to each pattern. Loaded, each drum is
   on the same line in this library (PAT_V108), the same scale, the paths in lines */
static int old_l_scale;
static int make_oldL(int sl)
{
    int d, k;
    fill_patch(&pbuf);
    pbuf.magic = PATCH_MAGIC_L;
    for (d = 0; d < NUM_DRUMS; d++) {
        float v = 5.5f / (float)(PAT_V108_CNT[d] + 1);   /* (old line 5: the middle of its value; 0 is Linear) */
        pbuf.p[P_D1_PAT + d] = v;
        for (k = 0; k < NSCENE; k++) pbuf.scene[k][P_D1_PAT + d] = (uint16_t)(v * 65535.0f + 0.5f);
        pbuf.kpath[P_D1_PAT + d][3] = 2;
    }
    {   int i = (int)(pbuf.p[P_SCALE] * g_param_meta[P_SCALE].hi); if (i >= NUM_SCALES_L) i = 7;
        pbuf.p[P_SCALE] = ((float)i + 0.5f) / (float)NUM_SCALES_L; old_l_scale = SCALE_V113[i]; }   /* (1.0.14: where it is now) */
    pbuf.rsv[0] &= (uint8_t)~PATCH_GEN14;   /* (saved before 1.0.14, as such a patch was) */
    if (plat_store_save(patch_obj(sl), &pbuf, sizeof pbuf) != 0) return 0;
    patch_here |= 1ull << sl;
    return 1;
}
MAKE_OLD(make_oldH, patchH_t, NUM_PARAMS_H, PATCH_MAGIC_H, NUM_PARAMS_H)
#undef MAKE_OLD
void app_host_reboot(void)              /* (the simulator's reboot: RAM forgotten, so a slot counts at boot only by what is in it) */
{
    patch_here = 0;
}

static float key_t0[KEY_LOCK_N];          /* (the tests' key_mark) */
/* (1.0.14, the tests') self-checks on a second Synth: the maps Partials makes, the phrases' bars, the drum envelopes'
   fall, the scale pools. Each returns how many things were wrong (0: all right). The maps live in the voices' own
   tables, so S is rebuilt after (build_req) */
int rh_bar_test(const Synth *s, uint32_t bar, int *last);
int genre_pools_missing(void);
int genre_pool_has(int k);
static Synth T14;
static void t14_set(int id, float v) { T14.target[id] = T14.base[id] = T14.mod[id] = v; }
static void t14_seti(int id, int i) { t14_set(id, ((float)i + 0.5f) / g_param_meta[id].hi); }
static int t14_in_scale(const Scale *sc, double r) {   /* r's octave-reduced pitch is a note of sc (to half a cent) */
    double c = log2(r);
    for (int i = 0; i < sc->n; i++) {
        double d = c - log2((double)sc->num[i] / (double)sc->den[i]);
        d -= floor(d + 0.5);
        if (fabs(d) * 1200.0 < 0.5) return 1;
    }
    return 0;
}
static int t14_map(void)
{
    static const uint8_t W[13] = {1, 2, 3, 4, 5, 6, 8, 10, 12, 16, 18, 20, 24};
    int bad = 0, sc, ser, j, i;
    for (sc = 0; sc < SCALE_N; sc++)
        for (ser = 0; ser < NUM_SERIES; ser++) {
            synth_init(&T14, 7u);
            for (i = 0; i < NUM_PARAMS; i++) T14.base[i] = T14.mod[i] = T14.target[i];
            t14_seti(P_SCALE, sc);
            t14_seti(P_V1_SERIES, ser);
            params_cache_all(&T14);
            engine_build(&T14);
            const float *pr = voices_map_pr(0);
            const Scale *c = &T14.scale;
            int nat = ser == SER_NATURAL || c->series || c->n < 1;
            if (ser == SER_WIDE) {
                for (j = 0; j < 13; j++) bad += pr[j] != (float)W[j];
            } else if (nat) {
                for (j = 0; j < 13; j++) bad += pr[j] != (float)(j + 1);
            } else {
                int gap = 0;
                bad += pr[0] != 1.0f;
                for (j = 1; j < 13; j++) {
                    if (pr[j] < 0.5f) { gap = 1; continue; }
                    bad += gap || pr[j] <= pr[j - 1] || pr[j] > 24.0f || !t14_in_scale(c, pr[j]);   /* (rising, no gaps, each
                                                                     on the scale, to the 24th) */
                }
            }
        }
    S.build_req = 1;
    return bad;
}
static int t14_phrase(void)
{
    static const char *const K[NUM_PHRASES] = {"0", "02", "012", "0102", "0202", "0120", "0203"};
    int bad = 0, p, b, last;
    synth_init(&T14, 7u);
    for (p = 0; p < NUM_PHRASES; p++) {
        t14_seti(P_RH_PHRASE, p);
        params_cache_all(&T14);
        int n = (int)strlen(K[p]);
        for (b = 0; b < 16; b++) {
            int k = rh_bar_test(&T14, (uint32_t)b, &last);
            bad += k != K[p][b % n] - '0';
            bad += last != (n == 1 ? (b & 3) == 3 : b % n == n - 1);
        }
    }
    return bad;
}
static int t14_strike(void)                      /* each striker strikes (it rings), keeps its points on notes, its
                                                    rings within 1.2; Percussion: its Q from A, its struck notes started
                                                    again by the render (no flag left set), each strike's age kept */
{
    static float L[SUB], R[SUB];
    int bad = 0, f, b, j;
    for (f = GEN_PERC; f < NUM_GENS; f++) {
        float pk = 0.f; int struck = 0;
        synth_init(&T14, 3u);
        synth_set_style(&T14, STYLE_HOUSE);
        synth_randomize(&T14, 4242u + (uint32_t)f, 0.f);
        for (j = 0; j < NUM_PARAMS; j++) T14.base[j] = T14.mod[j] = T14.target[j];
        t14_seti(P_G1_FUNC, f);
        t14_seti(P_G1_ROUTE, ROUTE_PLAY);
        t14_seti(P_G2_ROUTE, ROUTE_PLAY);
        t14_seti(P_G1_POINTS, 5);
        t14_set(P_G1_A, 0.2f);
        t14_set(P_G1_B, 0.6f);
        t14_seti(P_DR_ON, 1);
        params_cache_all(&T14);
        engine_build(&T14);
        T14.transport = 1;
        for (b = 0; b < 3000; b++) {
            synth_process(&T14, L, R, SUB);
            const RhTrk *t = &T14.layer[0].g.rt;
            for (j = 0; j < 6; j++) {
                bad += t->pn[j] >= T14.eng.n_gen;
                bad += t->pe[j] > 1.2001f || t->pe[j] < 0.f;
                if (t->pe[j] > pk) pk = t->pe[j];
            }
            if (f == GEN_PERC) {
                for (j = 0; j < MAX_NODES; j++) { bad += t->sfr[j] != 0; struck += t->sag[j] == 0.f; }   /* (the render
                                                                     restarted every note struck: no flag after a block) */
                bad += t->q < 2.f || t->q > 450.f;
            }
        }
        bad += pk < 0.3f;                                /* (it rang) */
        if (f == GEN_PERC) bad += struck < 10;           /* (and its notes were struck) */
    }
    S.build_req = 1;
    return bad;
}
static int t14_sroll(void)                       /* the strikers in the rolls: a few layers in a hundred; the drums on
                                                    Percussion's layer (1.0.15) */
{
    int bad = 0, k, st, l, n = 0, N = 0;
    for (st = 1; st < NUM_STYLES; st++) if (st != STYLE_DRUMKIT)
        for (k = 0; k < 60; k++) {
            synth_init(&T14, 5u);
            synth_set_style(&T14, st);
            synth_randomize(&T14, 7919u * (uint32_t)k + 31u * (uint32_t)st, 0.f);
            int pc[2] = {0, 0};
            for (l = 0; l < 2; l++) {
                int fn = (int)(T14.target[LP(l, P_G1_FUNC)] * NUM_GENS);
                N++;
                if (fn >= GEN_PERC) n++;
                pc[l] = fn == GEN_PERC;
            }
            int dl = (int)(T14.target[P_DR_LAYER] * NUM_DLAYERS);
            if (pc[0] && pc[1]) bad += dl != DLAYER_SPLIT;
            else if (pc[0]) bad += dl != DLAYER_L1;
            else if (pc[1]) bad += dl != DLAYER_L2;
        }
    bad += n * 100 < 3 * N || n * 100 > 15 * N;
    S.build_req = 1;
    return bad;
}
static int t14_kit(void)                         /* Drum Kit: Percussion on a layer in every roll, on both now and then;
                                                    every one of its genres taken; the drums on Percussion's layer
                                                    (1.0.15) */
{
    int bad = 0, two = 0, k, l, seen = 0;
    for (k = 0; k < 140; k++) {
        uint32_t sd = 104729u * (uint32_t)k + 17u;
        synth_init(&T14, 5u);
        synth_set_style(&T14, STYLE_DRUMKIT);
        synth_randomize(&T14, sd, 0.f);
        int pc[2];
        for (l = 0; l < 2; l++) pc[l] = (int)(T14.target[LP(l, P_G1_FUNC)] * NUM_GENS) == GEN_PERC
                                         && (int)(T14.target[LP(l, P_G1_ROUTE)] * NUM_ROUTES) == ROUTE_PLAY;
        bad += !pc[0] && !pc[1];
        two += pc[0] && pc[1];
        int dl = (int)(T14.target[P_DR_LAYER] * NUM_DLAYERS);
        bad += pc[0] && pc[1] ? dl != DLAYER_SPLIT : pc[0] ? dl != DLAYER_L1 : dl != DLAYER_L2;
        bad += T14.style != STYLE_DRUMKIT;
        seen |= 1 << synth_kit_genre(sd);
    }
    bad += two * 100 < 15 * 140 || two * 100 > 50 * 140;
    bad += seen != ((1 << STYLE_AFROBEAT) | (1 << STYLE_FUNK) | (1 << STYLE_HIPHOP) | (1 << STYLE_DUB) | (1 << STYLE_BREAKS) | (1 << STYLE_HOUSE) | (1 << STYLE_INDIE) | (1 << STYLE_LATIN));
    S.build_req = 1;
    return bad;
}
static int t14_pools(void)                       /* the pools' scales exist; a genre's rolls take them often enough;
                                                    a locked scale stays */
{
    int bad = genre_pools_missing(), k, n = 0, N = 200;
    for (k = 0; k < N; k++) {
        synth_init(&T14, 5u);
        synth_set_style(&T14, STYLE_DUB);
        synth_randomize(&T14, 977u * (uint32_t)k + 1u, 0.f);
        n += genre_pool_has((int)(T14.target[P_SCALE] * g_param_meta[P_SCALE].hi));
    }
    bad += n * 100 < 35 * N || n * 100 > 95 * N;
    synth_init(&T14, 5u);
    synth_set_style(&T14, STYLE_DUB);
    t14_seti(P_SCALE, 3);
    T14.locked[SEC_SCALE] = 1;
    for (k = 0; k < 40; k++) {
        synth_randomize(&T14, 31u * (uint32_t)k + 9u, 0.f);
        bad += (int)(T14.target[P_SCALE] * g_param_meta[P_SCALE].hi) != 3;
    }
    S.build_req = 1;
    return bad;
}

int app_expect(const char *what, int *got)
{
    if (!strncmp(what, "glo_", 4))       /* (1.3.0) the song's and the walk's: glo.h */
        return glo_expect(what + 4, got);
    if (!strncmp(what, "rc_", 3))        /* (1.4.0) Recall: recall.h */
        return rc_expect(what + 3, got);
    if (!strcmp(what, "page"))
        *got = ui.page;
    else if (!strcmp(what, "sub"))
        *got = ui.sub[ui.page];
    else if (!strcmp(what, "transport"))
        *got = S.transport;
    else if (!strcmp(what, "mo_ons"))               /* MIDI out (1.0.6): note-ons and note-offs sent, notes out now */
        *got = (int)mo.ons;
    else if (!strcmp(what, "mo_offs"))
        *got = (int)mo.offs;
    else if (!strcmp(what, "mo_open")) {
        int i, c = 0;
        for (i = 0; i < MO_V; i++)
            c += mo_v[i].used && mo_v[i].dests;
        *got = c;
    } else if (!strcmp(what, "mo_ons_min"))         /* (at least so many note-ons: 4 when so) */
        *got = (int)mo.ons >= 4 ? 4 : (int)mo.ons;
    else if (!strcmp(what, "mo_open_max")) {         /* (notes out but the drums') */
        int i, c = 0;
        for (i = 0; i < MO_V; i++)
            c += mo_v[i].used && mo_v[i].dests && mo_v[i].src != MS_DRUM;
        *got = c;
    } else if (!strcmp(what, "mo_up_usb"))
        *got = mo.up[0];
    else if (!strcmp(what, "mo_up_ble"))
        *got = mo.up[1];
    else if (!strcmp(what, "mo_notes"))
        *got = set.midi_out;
    else if (!strcmp(what, "mo_ccs"))               /* knob CCs sent */
        *got = (int)mo.ccs;
    else if (!strcmp(what, "lfo1_div"))             /* (1.0.12) LFO 1's period, synced (its index; -1 free) */
        *got = pint(&S, P_LFO1_SYNC) ? (int)(S.target[P_LFO1_RATE] * (float)LFO_N_SYNC) : -1;
    else if (!strncmp(what, "makeV_", 6)) {          /* (1.0.12, a test's) this sound saved as 1.0.11 would: LFO 1 synced at
                                                       0.437 Hz with the tempo at 100 (it took a bar) */
        const ParamMeta *rm = &g_param_meta[P_LFO1_RATE], *tm = &g_param_meta[P_TEMPO];
        int sl = atoi(what + 6);
        fill_patch(&pbuf);
        pbuf.rsv[0] = 0;
        {   /* (Octaves as 1.0.11 kept it: of 8) */
            int k, i = (int)(pbuf.p[P_OCTAVES] * 10.0f);
            if (i > 7) i = 7;
            pbuf.p[P_OCTAVES] = ((float)i + 0.5f) / 8.0f;
            for (k = 0; k < NSCENE; k++) {
                int j = (int)((float)pbuf.scene[k][P_OCTAVES] * (10.0f / 65535.0f));
                if (j > 7) j = 7;
                pbuf.scene[k][P_OCTAVES] = (uint16_t)(((float)j + 0.5f) / 8.0f * 65535.0f + 0.5f);
            }
        }
        pbuf.p[P_LFO1_SYNC] = 0.75f;
        pbuf.p[P_LFO1_RATE] = fm_log2f(0.437f / rm->lo) / fm_log2f(rm->hi / rm->lo);
        pbuf.p[P_TEMPO] = (100.0f - tm->lo) / (tm->hi - tm->lo);
        *got = plat_store_save(patch_obj(sl), &pbuf, sizeof pbuf) == 0;
    }
    else if (!strcmp(what, "clk_bpm"))              /* (1.0.12) the MIDI clock followed: its tempo, rounded (0: none) */
        *got = (int)(S.clk.bpm + 0.5f);
    else if (!strcmp(what, "clk_lock"))             /* ... the bar clock held to it */
        *got = S.clk.lock;
    else if (!strcmp(what, "clk_in"))               /* ... Setup's Clock in */
        *got = set.clk_in;
    else if (!strcmp(what, "clk_tempo_same")) {     /* ... the patch's own tempo, untouched by it (1: as at the first ask) */
        static float t0 = -1.0f;
        if (t0 < 0.0f)
            t0 = S.target[P_TEMPO];
        *got = S.target[P_TEMPO] == t0;
    }
    else if (!strcmp(what, "mo_clk_run"))           /* the clock runs to USB */
        *got = mo.clk_run[0];
    else if (!strcmp(what, "mo_mpe"))
        *got = set.mo_mpe;
    else if (!strcmp(what, "mo_panic"))
        { mo_panic(); *got = 1; }
    else if (!strcmp(what, "mo_chans_ok")) {        /* MPE: every note out on its own member channel (2..15) */
        int i, j, ok = 1;
        for (i = 0; i < MO_V; i++)
            if (mo_v[i].used && mo_v[i].dests && mo_v[i].src != MS_DRUM) {
                if (set.mo_mpe && (mo_v[i].ch < 1 || mo_v[i].ch > 14))
                    ok = 0;
                for (j = i + 1; j < MO_V; j++)
                    if (set.mo_mpe && mo_v[j].used && mo_v[j].dests && mo_v[j].ch == mo_v[i].ch)
                        ok = 0;
            }
        *got = ok;
    }
    else if (!strcmp(what, "nodes"))
        *got = S.eng.n_nodes;
    else if (!strncmp(what, "keep_", 5))            /* (the tests') remember a parameter's value now */
        { g_kept[atoi(what + 5) % NUM_PARAMS] = S.base[atoi(what + 5) % NUM_PARAMS]; *got = 1; }
    else if (!strncmp(what, "same_", 5))            /* ... and whether it is that again (within a glide's end) */
        { int id = atoi(what + 5) % NUM_PARAMS; float d = S.base[id] - g_kept[id]; *got = d < .01f && d > -.01f; }
    else if (!strncmp(what, "onknob_", 7))          /* a parameter is on a performance knob's path */
        { int id = atoi(what + 7) % NUM_PARAMS, k, on = 0; for (k = 0; k < KNOB_WP; k++) on |= S.kpath[id][k] != 0; *got = on; }
    else if (!strcmp(what, "seed"))
        *got = (int)S.seed;
    else if (!strcmp(what, "fbam_old14")) {         /* (1.0.15) a 1.0.14 patch: no FBAM, the rest as saved (slot 63) */
        int i, ok = 1, sl = N_PATCH - 2; float keep[NUM_PARAMS_N];
        static patchN_t o;
        if (pbuf_busy || !make_oldN(sl)) { *got = 0; return 1; }
        memcpy(keep, pbuf.p, sizeof keep);
        if (plat_store_load(patch_obj(sl), &o, sizeof o) != (int)sizeof o) ok = 0;   /* (as 1.0.14 saved it: its flags) */
        o.rsv[0] = PATCH_LFO_DIV | PATCH_OCT10 | PATCH_GEN14;
        if (ok && plat_store_save(patch_obj(sl), &o, sizeof o) != 0) ok = 0;
        if (ok && !patch_read(sl, &pbuf)) ok = 0;
        for (i = 0; ok && i < NUM_PARAMS_N; i++) if (pbuf.p[i] != keep[i]) ok = 0;
        if (ok && (pbuf.p[P_SN_FBAM] != 0.0f || pbuf.p[P_HH_FBAM] != 0.0f)) ok = 0;
        *got = ok;
    }
    else if (!strncmp(what, "pu", 2) && what[2] >= '0' && what[2] <= '9')   /* (1.2.0) pulse n's rate now (0 off) */
        *got = pu_rate(atoi(what + 2) % RH_NH);
    else if (!strncmp(what, "puset", 5))            /* (1.2.0) pulse n set by hand (0 as rolled, 255 off) */
        *got = S.rk_set[atoi(what + 5) % RH_NH];
    else if (!strncmp(what, "pu_hand", 7))           /* (1.2.0) pulse n plays the rate set by hand */
        { int i = atoi(what + 7) % RH_NH; *got = S.rk_set[i] && S.rk_set[i] != 255u && pu_rate(i) == S.rk_set[i] && (int)(S.rkf[i] + 0.5f) == S.rk_set[i]; }
    else if (!strcmp(what, "pu_off"))                /* (1.2.0) the pulses the engine has off (a bit each) */
        *got = S.rk_off;
    else if (!strcmp(what, "pulses_rt")) {           /* (1.2.0) the pulses set by hand through the store and back (slot
                                                        64), and a patch saved before 1.2.0 (12 bytes short) read with none */
        int sl = N_PATCH - 1, ok = 1, i;
        if (pbuf_busy) { *got = 0; return 1; }
        fill_patch(&pbuf);
        for (i = 0; i < RH_NH; i++) pbuf.pulses[i] = (uint8_t)(i == 3 ? 255 : i == 5 ? 7 : 0);
        if (plat_store_save(patch_obj(sl), &pbuf, sizeof pbuf) != 0) ok = 0;
        memset(pbuf.pulses, 9, sizeof pbuf.pulses);
        if (!patch_read(sl, &pbuf) || pbuf.pulses[3] != 255 || pbuf.pulses[5] != 7 || pbuf.pulses[0] != 0) ok = 0;
        fill_patch(&pbuf);
        if (plat_store_save(patch_obj(sl), &pbuf, (uint32_t)PATCH_SIZE_11) != 0) ok = 0;
        memset(pbuf.pulses, 9, sizeof pbuf.pulses);
        if (!patch_read(sl, &pbuf)) ok = 0;
        for (i = 0; i < RH_NH; i++) if (pbuf.pulses[i]) ok = 0;
        *got = ok;
    }
    else if (!strcmp(what, "fbam_rt")) {            /* (1.0.15) a patch's FBAM through the store and back, exactly: its
                                                       values, its scenes, its knob paths (slot 64) */
        int i, k, ok = 1, sl = N_PATCH - 1; static patch_t keep;
        if (pbuf_busy) { *got = 0; return 1; }
        fill_patch(&pbuf);
        for (i = 0; i < 2; i++) {
            int id = i ? P_HH_FBAM : P_SN_FBAM;
            pbuf.p[id] = .3f + .2f * (float)i;
            for (k = 0; k < NSCENE; k++) pbuf.scene[k][id] = (uint16_t)(1000 * (k + 1) + 7 * i);
            for (k = 0; k < KNOB_WP; k++) pbuf.kpath[id][k] = (int8_t)(5 * k - 9 + i);
        }
        memcpy(&keep, &pbuf, sizeof keep);
        if (plat_store_save(patch_obj(sl), &pbuf, sizeof pbuf) != 0 || !patch_read(sl, &pbuf)) ok = 0;
        if (ok && memcmp(&keep, &pbuf, sizeof keep)) ok = 0;
        *got = ok;
    }
    else if (!strcmp(what, "pulses")) {             /* (1.0.15) Linear's pulses: every Linear roll draws them (the library's
                                                       fractions), no other style does; a patch keeps its draw (slot 64) */
        int k, j, bad = 0, sl = N_PATCH - 1; static const uint8_t OK[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 14, 16, 18, 20, 32};
        if (pbuf_busy) { *got = 0; return 1; }
        for (k = 0; k < 40; k++) {
            int st = k & 1 ? STYLE_GROOVE : (k & 2 ? STYLE_HOUSE : STYLE_WILD);
            synth_init(&T14, 5u); synth_set_style(&T14, st); synth_randomize(&T14, 7919u * (uint32_t)k + 3u, 0.f);
            synth_build_now(&T14); T14.transport = 1; mod_apply(&T14); rhythm_tick(&T14, (float)SUB / SR);
            bad += (st == STYLE_GROOVE) != (T14.pulse_seed != 0);
            if (st == STYLE_GROOVE) for (j = 0; j < RH_NH - 1; j++) { int f = (int)T14.rkf[j], in = 0; uint32_t q;
                for (q = 0; q < sizeof OK; q++) in |= f == OK[q]; bad += !in; }
        }
        fill_patch(&pbuf); pbuf.rsv[1] = 77;
        if (plat_store_save(patch_obj(sl), &pbuf, sizeof pbuf) != 0 || !patch_read(sl, &pbuf) || pbuf.rsv[1] != 77) bad++;
        S.build_req = 1;
        *got = !bad;
    }
    else if (!strncmp(what, "hash_", 5)) {          /* (1.0.15) undo and redo: hash_keep_a / hash_eq_a (and b): the
                                                       patch's values kept, then compared, within the run */
        static uint32_t kept[2]; uint32_t hsh = 2166136261u, i; int k = what[strlen(what) - 1] == 'b';
        for (i = 0; i < NUM_PARAMS; i++) { hsh ^= (uint32_t)(int32_t)(S.target[i] * 10000.0f); hsh *= 16777619u; }
        if (!strncmp(what, "hash_keep_", 10)) { kept[k] = hsh; *got = 1; }
        else *got = kept[k] == hsh;
    }
    else if (!strcmp(what, "style"))
        *got = S.style;
    else if (!strcmp(what, "builds"))
        *got = (int)builds;
    else if (!strcmp(what, "patches"))               /* the active bank's slots (bit = key) */
        *got = (int)(patch_here >> (bank * 16) & 0xFFFFu);
    else if (!strncmp(what, "pat", 3) && what[3] >= '0' && what[3] <= '3' && !what[4])   /* a drum's pattern (0 linear) */
        *got = pint(&S, P_D1_PAT + (what[3] - '0'));
    else if (!strncmp(what, "mute", 4) && what[4] >= '0' && what[4] <= '3' && !what[5])
        *got = pint(&S, P_D1_MUTE + (what[4] - '0'));
    else if (!strcmp(what, "cpu2_used"))             /* layer 2 on the second core (where there is one) */
        *got = S.par_on == plat_cpu2_on();
    else if (!strcmp(what, "kick_pat_on"))
        *got = pint(&S, P_D1_PAT) > 0;
    else if (!strncmp(what, "makeH_", 6)) {        /* (1.0.9) and 1.0.8's (MNPH: before Weight; its formant the old one) */
        *got = make_oldH(atoi(what + 6));
    } else if (!strncmp(what, "makeL_", 6)) {        /* (1.0.11) a 1.0.10 patch (MNPL), its patterns in 1.0.8's library */
        *got = make_oldL(atoi(what + 6));
    } else if (!strcmp(what, "v108_same")) {         /* (1.0.11) loaded: every drum on the old line 5's line, the scale
                                                        the same, the paths in lines (2 old 127ths: as many lines) */
        int d, ok = pint(&S, P_SCALE) == old_l_scale;
        for (d = 0; d < NUM_DRUMS; d++)
            ok &= pint(&S, P_D1_PAT + d) == PAT_V108[PAT_V108_OFF[d] + 4]
                  && S.kpath[P_D1_PAT + d][3] == (int)(2.0f * (float)(PAT_V108_CNT[d] + 1) / 127.0f + 0.5f);
        *got = ok;
    } else if (!strncmp(what, "gen13_", 6)) {        /* (1.0.14, a test's): this sound saved as a 1.0.13 patch in slot n:
                                                        layer 1 Chords with Stream strike, layer 2 Erode with Reverse, at 12
                                                        Motions and 17 Envelopes (the patch and its scenes) */
        int sl = atoi(what + 6), k, j;
        static const int ID[4] = {P_G1_FUNC, P_G2_FUNC, P_G1_ENV, P_G2_ENV};
        const float V[4] = {((float)GEN_CHORDS + .5f) / (float)NUM_GENS_M, ((float)GEN_ERODE + .5f) / (float)NUM_GENS_M,
                            ((float)ENV_SSTRIKE + .5f) / (float)NUM_ENVS_M, ((float)ENV_REVERSE + .5f) / (float)NUM_ENVS_M};
        fill_patch(&pbuf);
        pbuf.rsv[0] &= (uint8_t)~PATCH_GEN14;
        pbuf.p[P_SCALE] = (10.0f + 0.5f) / (float)NUM_SCALES_M;   /* (and 1.0.13's 11th scale, Kurd) */
        for (k = 0; k < NSCENE; k++) pbuf.scene[k][P_SCALE] = (uint16_t)(pbuf.p[P_SCALE] * 65535.0f + 0.5f);
        for (j = 0; j < 4; j++) {
            pbuf.p[ID[j]] = V[j];
            for (k = 0; k < NSCENE; k++) pbuf.scene[k][ID[j]] = (uint16_t)(V[j] * 65535.0f + 0.5f);
        }
        *got = plat_store_save(patch_obj(sl), &pbuf, sizeof pbuf) == 0;
        if (*got) patch_here |= 1ull << sl;
    } else if (!strcmp(what, "scale_kurd"))          /* (1.0.14) the scale is Kurd (now "Minor (Kurd)") */
        *got = pint(&S, P_SCALE) == scale_find("Kurd");
    else if (!strcmp(what, "env1"))                /* (1.0.9) layer 1's Envelope (as set) */
        *got = (int)(S.target[P_G1_ENV] * (float)NUM_ENVS);
    else if (!strcmp(what, "weight1"))             /* (1.0.9) layer 1's Weight, 0..100 */
        *got = (int)(S.target[P_V1_WEIGHT] * 100.0f + 0.5f);
    else if (!strcmp(what, "formant1"))              /* and its formant's amount, 0..100 (50: none) */
        *got = (int)(S.target[P_V1_BAND] * 100.0f + 0.5f);
    else if (!strcmp(what, "formant1_lift"))         /* (an old patch's formant: a lift, or none) */
        *got = S.target[P_V1_BAND] >= .499f;
    else if (!strcmp(what, "first_route"))       /* the first matrix slot's source (0: cleared) */
        *got = S.slot[0].src;
    else if (!strcmp(what, "bal1"))                  /* layer 1's Balance, 0 (dark) .. 100 (bright) */
        *got = (int)(S.base[P_G1_BAL] * 100.0f + 0.5f);
    else if (!strcmp(what, "drnotes"))              /* (1.0.6) the drums' notes: 0 Follow, 1 Fixed */
        *got = (int)(S.target[P_DR_NOTES] * 100.0f + .5f);
    else if (!strncmp(what, "drhz_", 5)) {           /* drum n's last note, Hz */
        int d = atoi(what + 5) & 3; const DrumV *v = &S.dr.v[d];
        *got = v->node >= 0 ? (int)(S.eng.node[v->node].freq * fm_exp2f((float)(pint(&S, v->layer ? P_V2_REG : P_V1_REG) - 1)) + .5f) : -1;
    } else if (!strcmp(what, "dry"))                  /* (1.0.6) the patch is Dry */
        *got = pint(&S, P_DRY);
    else if (!strcmp(what, "fxw"))                  /* the effects' share now, % */
        *got = (int)(S.fx.fxw * 100.f + .5f);
    else if (!strncmp(what, "knobdry_", 8))          /* the knob a parameter rides on a Dry patch */
        *got = knob_of_dry(atoi(what + 8), 1);
    else if (!strcmp(what, "keys_pull"))
        *got = pint(&S, P_KEY_PULL);
    else if (!strcmp(what, "swlev"))
        *got = pint(&S, P_RH_SWLEV);
    else if (!strncmp(what, "make9_", 6))           /* (a test's): this sound saved as a 1.0.4 patch (MNP9) in slot n, */
        *got = make_old9(atoi(what + 6));            /* with a route from LFO 1 to the Groove knob in its last matrix slot */
    else if (!strncmp(what, "makeF_", 6))           /* and 1.0.5's (MNPF) */
        *got = make_oldF(atoi(what + 6));
    else if (!strncmp(what, "makeM_", 6))           /* (1.0.14) and 1.0.13's (MNPM, before Partials) */
        *got = make_oldM(atoi(what + 6));
    else if (!strcmp(what, "t14_map"))               /* (1.0.14) the self-checks above: how many things were wrong */
        *got = t14_map();
    else if (!strcmp(what, "t14_phrase"))
        *got = t14_phrase();
    else if (!strcmp(what, "t14_strike"))
        *got = t14_strike();
    else if (!strcmp(what, "t14_sroll"))
        *got = t14_sroll();
    else if (!strcmp(what, "t14_kit"))
        *got = t14_kit();
    else if (!strcmp(what, "t14_pools"))
        *got = t14_pools();
    else if (!strcmp(what, "series1"))               /* (1.0.14) layer 1's Partials, 0..3 */
        *got = pint(&S, P_V1_SERIES);
    else if (!strncmp(what, "pmask_", 6))           /* layer 1's Clarity mask on note n */
        *got = S.layer[0].pmask[atoi(what + 6)];
    else if (!strcmp(what, "nodes"))                 /* how many notes */
        *got = S.eng.n_nodes;
    else if (!strcmp(what, "hitcolour"))             /* the hits' colour at its defaults (odd/even in the middle, no pluck) */
    {
        int d, ok = 1;
        for (d = 0; d < NUM_DRUMS; d++)
            if (S.base[P_D1_OE + d] < .49f || S.base[P_D1_OE + d] > .51f || S.base[P_D1_HPLUCK + d] > .005f) ok = 0;
        *got = ok;
    } else if (!strncmp(what, "dstname_", 8)) {     /* a matrix destination's name starts with a drum's (1) or "?" (0) */
        char nb[40];
        mx_dst_name(atoi(what + 8), nb, sizeof nb);
        *got = nb[0] != '?' && nb[0] != '-';
    } else if (!strncmp(what, "knobof_", 7))         /* the performance knob a parameter is on (-1 none) */
        *got = knob_of(atoi(what + 7));
    else if (!strcmp(what, "colour"))                /* the voices' colour at its defaults (odd/even in the middle, no pluck) */
        *got = S.base[P_V1_ODDEVEN] > .49f && S.base[P_V1_ODDEVEN] < .51f && S.base[P_V2_ODDEVEN] > .49f && S.base[P_V2_ODDEVEN] < .51f
               && S.base[P_V1_PLUCK] > .495f && S.base[P_V1_PLUCK] < .505f && S.base[P_V2_PLUCK] > .495f && S.base[P_V2_PLUCK] < .505f;
    else if (!strcmp(what, "last_route"))           /* the last matrix slot's destination */
        *got = S.slot[MOD_SLOTS - 1].src ? S.slot[MOD_SLOTS - 1].dst : -1;
    else if (!strcmp(what, "patches_all"))           /* how many of the 64 hold a patch */
        *got = __builtin_popcountll(patch_here);
    else if (!strcmp(what, "bank"))
        *got = bank;
    else if (!strcmp(what, "cap_pad"))
        *got = S.cap_pad_voices;
    else if (!strcmp(what, "cap_harm"))
        *got = S.cap_harm;
    else if (!strcmp(what, "cap_nodes"))
        *got = S.cap_nodes;
    else if (!strcmp(what, "locked_fx"))
        *got = S.locked[SEC_FX];
    else if (!strcmp(what, "locked_gen1"))          /* (1.2.0) */
        *got = S.locked[SEC_GEN1];
    else if (!strcmp(what, "locked_gen2"))
        *got = S.locked[SEC_GEN2];
    else if (!strcmp(what, "octs"))                 /* the scale's Octaves, 1..10 (1..4 octaves, 5 the keys in a row, 6..8 Spread
                                                       1..3, 9 and 10: 5 and 6 octaves, 1.0.12) */
        *got = pint(&S, P_OCTAVES) + 1;
    else if (!strcmp(what, "dirty_set"))            /* (1.0.9, a test's) the settings changed, to be kept */
        { set_dirty = 1; *got = 1; }
    else if (!strcmp(what, "keys_distinct")) {      /* (1.0.12) how many of the 27 keys play a note of their own, rising */
        int k, n = 0, last = -1;
        float lr = -1e9f;
        for (k = 0; k < NKEYS; k++) {
            int nd = key_to_node((uint32_t)k);
            if (nd < 0 || nd == last || S.eng.node[nd].lr <= lr)
                continue;
            n++; last = nd; lr = S.eng.node[nd].lr;
        }
        *got = n;
    }
    else if (!strcmp(what, "eq")) {                 /* (1.0.13) the EQ as set, the audio's the same: cut, bass+9, mud, air+6 */
        int same = S.eq_cut == set.eq_cut && S.eq_bass == set.eq_bass && S.eq_mud == set.eq_mud && S.eq_air == set.eq_air;
        *got = same ? set.eq_cut * 1000 + (set.eq_bass + 9) * 100 + set.eq_mud * 10 + (set.eq_air + 6) : -1;
    }
    else if (!strcmp(what, "vel"))
        *got = set.vel;
    else if (!strcmp(what, "theme"))
        *got = set.theme;
    else if (!strcmp(what, "dirty"))
        *got = set_dirty;
    else if (!strcmp(what, "build_req"))
        *got = S.build_req;
    else if (!strcmp(what, "help"))           /* (1.2.0) a page button held: its gestures shown */
        *got = ui.help;
    else if (!strcmp(what, "scene_stores"))   /* (1.2.0) how many times a scene was stored */
        *got = scene_stores;
    else if (!strcmp(what, "scenes"))
        *got = scene_set;
    else if (!strcmp(what, "scene"))
        *got = scene_cur == 0xFF ? -1 : scene_cur;
    else if (!strcmp(what, "freeze"))
        *got = S.ival[P_RV_FREEZE];
    else if (!strcmp(what, "latch"))
        *got = ui.latch;
    else if (!strcmp(what, "mute_bank"))
        *got = S.lay_t[0] == 0.0f;
    else if (!strcmp(what, "mute_seq"))
        *got = S.mute_seq;
    else if (!strcmp(what, "perc_layers"))          /* (1.0.14) a layer plays Percussion: 1 */
        *got = pint(&S, P_G1_FUNC) == GEN_PERC || pint(&S, P_G2_FUNC) == GEN_PERC;
    else if (!strcmp(what, "gen1"))
        *got = (int)(S.target[P_G1_FUNC] * (float)NUM_GENS);
    else if (!strcmp(what, "gen2"))
        *got = (int)(S.target[P_G2_FUNC] * (float)NUM_GENS);
    else if (!strcmp(what, "drums_on"))
        *got = pint(&S, P_DR_ON);
    else if (!strcmp(what, "drum_hits"))            /* the drums hit since the last ask: 1 if any */
        { *got = S.dr.hits != dr_last; dr_last = S.dr.hits; }
    else if (!strcmp(what, "drum_clear"))           /* forget the hits so far (always 0) */
        { *got = 0; dr_last = S.dr.hits; }
    else if (!strcmp(what, "drum_layer"))
        *got = pint(&S, P_DR_LAYER);
    else if (!strcmp(what, "drum_shape"))
        *got = pint(&S, P_DR_SHAPE);
    else if (!strncmp(what, "fe", 2) && what[2] >= '0' && what[2] <= '9')   /* (1.2.0) a fast edit's position */
        *got = fe_pos[atoi(what + 2) % FE_N];
    else if (!strcmp(what, "fe_moved"))              /* (1.2.0) how many fast edits are off 0 */
        { int i, n = 0; for (i = 0; i < FE_N; i++) n += fe_pos[i] != 0; *got = n; }
    else if (!strncmp(what, "lay", 3) && (what[3] == '1' || what[3] == '2') && what[4] == '_') {   /* (1.2.0) a layer's
                                                       values: lay1_keep, then lay1_same (1 if unchanged) */
        static uint32_t lk[2]; uint32_t hsh = 2166136261u, i; int l = what[3] - '1';
        for (i = 0; i < NUM_PARAMS; i++) if (g_param_meta[i].section == (l ? SEC_GEN2 : SEC_GEN1)) { hsh ^= (uint32_t)(int32_t)(S.target[i] * 10000.0f); hsh *= 16777619u; }
        if (!strcmp(what + 4, "_keep")) { lk[l] = hsh; *got = 1; } else *got = lk[l] == hsh;
    }
    else if (!strcmp(what, "keys_both")) {         /* (1.2.0, the tests') the keys on both layers, whatever the rolls before
                                                       left (a roll with Percussion on both sends them to the drums) */
        cmd(C_KEYS, 2, 0, 0.0f, 0);
        S.keys_to = 2;
        ui.keys_prev = 0;
        *got = 1;
    }
    else if (!strcmp(what, "keys_drums"))
        *got = S.keys_to == 3;
    else if (!strcmp(what, "keys_perc")) {         /* (1.1.0) the keys on Percussion: both layers on it, a key plays a drum on
                                                       its own note (the lowest a kick, the top a hat); one layer, the other
                                                       layer (the synth) only, though the keys play both */
        int bad = 0, k, both;
        for (both = 0; both < 2; both++)
            for (k = 0; k < 2; k++) {
                int N, i, nd = 0, d, hd = -1; float lr = k ? -1e9f : 1e9f; uint32_t h0[NUM_DRUMS];
                synth_init(&T14, 9u); synth_set_style(&T14, STYLE_DRUMKIT); synth_randomize(&T14, 11u, 0.f);
                T14.target[P_G1_FUNC] = ((float)GEN_PERC + .5f) / (float)NUM_GENS;
                T14.target[P_G2_FUNC] = ((float)(both ? GEN_PERC : GEN_ORBIT) + .5f) / (float)NUM_GENS;
                for (i = 0; i < NUM_PARAMS; i++) T14.base[i] = T14.mod[i] = T14.target[i];
                synth_build_now(&T14); T14.keys_to = (uint8_t)synth_keys_rule(&T14); mod_apply(&T14);
                bad += T14.keys_to != (both ? 3 : 1);    /* (the rule a roll applies: drums; the synth, layer 2) */
                N = T14.eng.n_nodes;
                for (i = 0; i < N; i++) if (k ? T14.eng.node[i].lr > lr : T14.eng.node[i].lr < lr) { lr = T14.eng.node[i].lr; nd = i; }
                for (d = 0; d < NUM_DRUMS; d++) h0[d] = T14.dr.hn[d];
                synth_note(&T14, nd, .9f, 1);
                for (d = 0; d < NUM_DRUMS; d++) if (T14.dr.hn[d] != h0[d]) hd = d;
                if (both) bad += hd != (k ? 2 : 0) || T14.dr.v[hd < 0 ? 0 : hd].node != nd;
                else bad += hd != -1 || T14.layer[0].g.held[nd] || !T14.layer[1].g.held[nd];   /* (the synth, layer 2, only) */
            }
        {   uint8_t k0 = S.keys_to;          /* (the patch keeps its keys: saved, read back) */
            if (!pbuf_busy) { S.keys_to = 1; fill_patch(&pbuf); bad += !(pbuf.rsv[0] & PATCH_KEYS) || ((pbuf.rsv[0] >> 3) & 3u) != 1u; S.keys_to = k0; } }
        S.build_req = 1;
        *got = !bad;
    }
    else if (!strcmp(what, "env2"))
        *got = (int)(S.target[P_G2_ENV] * (float)NUM_ENVS);
    else if (!strcmp(what, "route2"))
        *got = (int)(S.target[P_G2_ROUTE] * (float)NUM_ROUTES);
    else if (!strcmp(what, "modulator"))           /* the layer that modulates (1, 2), or 0 */
        *got = gen_modulator(&S) + 1;
    else if (!strcmp(what, "rh_engine"))
        *got = pint(&S, P_RH_ENGINE);
    else if (!strcmp(what, "rh_events"))             /* the stream made events since the last ask: 1 if any */
        { static uint32_t last; *got = S.meter.nev != last; last = S.meter.nev; }
    else if (!strcmp(what, "knob_params"))           /* parameters riding the four knobs' paths */
        { int i, c = 0; for (i = 0; i < NUM_PARAMS; i++) if (S.kpath[i][0] || S.kpath[i][3]) c++; *got = c; }
    else if (!strcmp(what, "oscillators"))           /* oscillators layer 1 rendered in its last block */
        *got = S.layer[0].n_osc;
    else if (!strcmp(what, "scales"))
        *got = scale_count();
    else if (!strcmp(what, "keys_to"))
        *got = S.keys_to;
    else if (!strcmp(what, "drum_midi"))             /* (1.0.12) Setup, Keys: the setting and the audio's, as one */
        *got = set.drum_midi == S.drum_midi ? set.drum_midi : -1;
    else if (!strcmp(what, "gen_still"))
        *got = set.gen_still == S.gen_still ? set.gen_still : -1;
    else if (!strcmp(what, "key_lock"))
        *got = set.key_lock == S.key_lock ? set.key_lock : -1;
    else if (!strcmp(what, "key_lock_on") || !strcmp(what, "key_lock_off")) {   /* (Setup, Keys, K4, from here) */
        set.key_lock = what[9] == 'o' && what[10] == 'n';
        perf_send();
        *got = 1;
    }
    else if (!strcmp(what, "root_up")) {             /* the root a semitone up (as K3 on Tuning would) */
        float r = real_of(P_ROOT, S.target[P_ROOT]) + 1.0f;
        cmd(C_PARAM, 0, P_ROOT, (r - g_param_meta[P_ROOT].lo) / (g_param_meta[P_ROOT].hi - g_param_meta[P_ROOT].lo), 0);
        *got = 1;
    }
    else if (!strcmp(what, "key_mark")) {            /* the key now kept, to compare (1) */
        key_keep(&S, key_t0);
        *got = 1;
    }
    else if (!strcmp(what, "key_same")) {            /* 1: the scale, rotation and root as at key_mark */
        float k[KEY_LOCK_N];
        key_keep(&S, k);
        *got = !memcmp(k, key_t0, sizeof k);
    }
    else if (!strcmp(what, "root"))                  /* the tonic's MIDI note */
        *got = (int)(real_of(P_ROOT, S.target[P_ROOT]) + 0.5f);
    else if (!strcmp(what, "hexany")) {               /* 1: the scale is the 1-3-5-9 hexany, unrotated */
        scale_get(pint(&S, P_SCALE), &scale_tmp);
        *got = name_is(scale_tmp.name, "Hexany 1-3-5-9") && pint(&S, P_ROTATE) == 0;
    } else if (!strcmp(what, "battery"))
        *got = plat_battery();
    else if (!strcmp(what, "dump_params")) {        /* (docs) every page's rows: name, range, defaults, choices -> params.tsv */
        FILE *f = fopen("params.tsv", "w");
        int pg, sb, r, k;
        char nm[48], v0[48], v1[48], vd[48];
        for (pg = 1; f && pg < NPG; pg++)
            for (sb = 0; sb < PAGES[pg].nsub; sb++)
                for (r = 0; r < 4; r++) {
                    int id = PAGES[pg].sub[sb].it[r];
                    if (id < 0 || id >= NUM_PARAMS) {
                        if (id >= 0) { item_name(id, nm, sizeof nm); fprintf(f, "%s\t%s\t%d\tV\t%s\n", PAGES[pg].name, PAGES[pg].sub[sb].name, r + 1, nm); }
                        continue;
                    }
                    const ParamMeta *m = &g_param_meta[id];
                    param_name(id, nm, sizeof nm);
                    value_text(id, 0.0f, v0, sizeof v0);
                    value_text(id, 1.0f, v1, sizeof v1);
                    value_text(id, m->def, vd, sizeof vd);
                    fprintf(f, "%s\t%s\t%d\t%d\t%s\t%s\t%s\t%s\t%s\tmod=%d", PAGES[pg].name, PAGES[pg].sub[sb].name, r + 1, id,
                            nm, m->name, v0, vd, v1, m->moddable);
                    if (m->curve == CURVE_DISC && (int)m->hi <= 40)
                        for (k = 0; k < (int)m->hi; k++) { value_text(id, ((float)k + 0.5f) / m->hi, v0, sizeof v0); fprintf(f, "\t[%s]", v0); }
                    fprintf(f, "\n");
                }
        if (f) fclose(f);
        *got = 1;
    }
#if !(FM1B_BT_AUDIO && !defined(PLAT_HOST))
    else if (!strcmp(what, "bt_pages"))              /* (the simulator's stand-in) the pages started: one a connect */
        *got = sim.pages;
#endif
    else if (!strcmp(what, "bt_sel"))
        *got = ui.bt_sel;
    else if (!strncmp(what, "macro", 5))           /* (1.2.0, the tests') a performance knob, x 100 */
        *got = (int)(S.macro[(what[5] - '0') & 3] * 100.0f + (S.macro[(what[5] - '0') & 3] < 0.0f ? -0.5f : 0.5f));
    else if (!strncmp(what, "dim", 3)) {           /* (1.2.0) row k of the tab shown: dimmed (does nothing here) */
        const sub_t *sb = &PAGES[ui.page].sub[ui.sub[ui.page]];
        *got = PAGES[ui.page].sub && inactive(sb->it[(what[3] - '1') & 3]) ? 1 : 0;
    }
    else if (!strcmp(what, "mx_route"))              /* the matrix page: the route shown (1..24), its source, destination, depth % */
        *got = ui.mx_sel + 1;
    else if (!strcmp(what, "mx_src"))
        *got = S.slot[ui.mx_sel].src;
    else if (!strcmp(what, "mx_dst"))
        *got = S.slot[ui.mx_sel].dst;
    else if (!strcmp(what, "mx_depth"))
        *got = (int)(S.slot[ui.mx_sel].depth * 100.0f + (S.slot[ui.mx_sel].depth < 0.0f ? -0.5f : 0.5f));
    else if (!strncmp(what, "knob_moved", 10))      /* how far the matrix moves a knob from the hand (x 1000) */
        { float v = S.kmod[(what[10] - '0') & 3] - S.macro[(what[10] - '0') & 3]; *got = (int)((v < 0.0f ? -v : v) * 1000.0f); }
    else if (!strncmp(what, "pool_keeps_", 11)) {    /* (1.0.10, a test's): slot n's saved copy passes the boot's check (the
                                                        device erases a copy that fails it: app.h APP_STORE_POOL_FOREIGN) */
        static uint8_t rec[4096];
        int sl = atoi(what + 11), n = sl >= 0 && sl < N_PATCH ? plat_store_load(patch_obj(sl), rec, sizeof rec) : -1;
        *got = n > 0 && !APP_STORE_POOL_FOREIGN(patch_obj(sl), rec, (unsigned)n);
    }
    else if (!strcmp(what, "rises"))                /* the generators made rises since the last ask: 1 if any */
        { static uint32_t last; *got = S.n_rises != last; last = S.n_rises; }
    else if (!strcmp(what, "clips"))                /* samples the safety clip touched so far */
        *got = (int)S.fx.clips;
    else if (!strcmp(what, "tempo"))
        *got = (int)(real_of(P_TEMPO, S.target[P_TEMPO]) + 0.5f);
    else if (!strcmp(what, "rolls"))
        *got = (int)rolls;
    else if (!strcmp(what, "changed_scale") || !strcmp(what, "changed_sound") || !strcmp(what, "changed_motion") ||
             !strcmp(what, "changed_knobs")) {         /* 1 if that group changed since the last ask of the same */
        static uint32_t last[4];
        uint32_t h = 2166136261u; int g, i, k;
        g = what[8] == 's' && what[9] == 'c' ? 0 : what[8] == 's' ? 1 : what[8] == 'm' ? 2 : 3;
        if (g == 0) { for (i = 0; i < NUM_PARAMS; i++) if (g_param_meta[i].section == SEC_SCALE) h = (h ^ (uint32_t)(S.target[i] * 1e6f)) * 16777619u; }
        else if (g == 1) { for (i = 0; i < NUM_PARAMS; i++) if (ROLL_SOUND >> g_param_meta[i].section & 1u) h = (h ^ (uint32_t)(S.target[i] * 1e6f)) * 16777619u; }
        else if (g == 2) { for (i = 0; i < NUM_PARAMS; i++) if (ROLL_MOTION >> g_param_meta[i].section & 1u) h = (h ^ (uint32_t)(S.target[i] * 1e6f)) * 16777619u;
                           for (k = 0; k < MOD_SLOTS; k++) h = (h ^ (uint32_t)(S.slot[k].dst * 977 + S.slot[k].src)) * 16777619u; }
        else for (i = 0; i < NUM_PARAMS; i++) for (k = 0; k < KNOB_WP; k++) h = (h ^ (uint32_t)(uint8_t)S.kpath[i][k]) * 16777619u;
        *got = h != last[g]; last[g] = h;
    }
    else if (!strcmp(what, "bt"))
        *got = bta_state();
    else if (!strncmp(what, "mx_name_max", 11)) { /* (1.2.1, the tests') the longest destination name (plain; _short: as the
                                                     lists shorten it), in a buffer far larger than any caller's */
        char big[256];
        int d, m = 0, l;
        for (d = 0; d < MOD_NUM_DST; d++) {
            big[0] = 0;
            mx_dst_name(d, big, 40);
            if (what[11] == '_')
                mx_short(big);
            l = (int)strlen_(big);
            if (l > m) m = l;
        }
        *got = m;
    }
    else if (!strcmp(what, "draw_us")) {          /* (1.2.1, the tests') the slowest screen draw since the last ask, us */
        *got = (int)ui_draw_max;
        ui_draw_max = 0;
    }
    else if (!strcmp(what, "mx_clear")) {         /* (1.2.0, the tests') every route off: checks of a setting see it, not
                                                     the random patch's LFOs on it */
        int i;
        for (i = 0; i < MOD_SLOTS; i++) {
            cmd(C_SLOT, (uint32_t)i, 0u, 0.0f, 0);
            S.slot[i].src = 0;
            S.slot[i].dst = 0;
            S.slot[i].depth = 0.0f;
        }
        ui.mx_sel = 0;
        *got = 1;
    }
    else if (!strcmp(what, "fe_bad")) {           /* (1.2.0) the macros' table: a member past the parameters, or a
                                                     voice-1 member not followed by the same parameter of voice 2 */
        int i, n = 0;
        for (i = 0; i < FE_NM; i++) {
            int q = FE_M[i].p;
            if (q >= NUM_PARAMS) { n++; continue; }
            if (g_param_meta[q].section == SEC_VOICE1 && (i + 1 >= FE_NM || FE_M[i + 1].p >= NUM_PARAMS ||
                g_param_meta[FE_M[i + 1].p].section != SEC_VOICE2 ||
                strcmp(g_param_meta[q].name, g_param_meta[FE_M[i + 1].p].name) || FE_M[i + 1].fe != FE_M[i].fe))
                n++;
        }
        *got = n;
    }
    else if (!strncmp(what, "fe_end", 6)) {        /* (1.2.0) macro n's first member: how far to its end, x 1000 (1000: there) */
        int f = atoi(what + 6) % FE_N, i;
        for (i = 0; i < FE_NM && FE_M[i].fe != f; i++) {}
        if (i < FE_NM) {
            float v = S.target[FE_M[i].p];
            int up = (FE_M[i].w > 0) == (fe_pos[f] > 0);
            *got = (int)((up ? v : 1.0f - v) * 1000.0f + 0.5f);
        }
    }
    else if (!strncmp(what, "param", 5))
        *got = (int)(S.target[atoi(what + 5) % NUM_PARAMS] * 1000.0f + 0.5f);
    else
        return 0;
    return 1;
}
#endif
