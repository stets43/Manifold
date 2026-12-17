/*
 * The scales. Every note has two tunings and a place:
 *   just     a whole-number ratio to the tonic (the harmonic series and its simplest inversions)
 *   equal    the same note in 12-tone equal temperament (to play with other instruments)
 *   Temper   moves every note continuously from the one to the other (engine.c)
 *   lattice  its exponents of 3, 5 and 7: where it sits on the Tonnetz the generators move on
 *
 * The bank starts from the harmonic series itself and works outward:
 *   Harmonic     the series as it is (partials 1, 2, 3 ... of the tonic, not folded into an octave: wide in the bass,
 *                close in the treble, and every chord fuses into one tone), its odd partials, and octave scales cut
 *                from it (4-8, 6-12, 8-16), the undertone mirror
 *   Tongue drum  the tunings steel tongue drums and handpans are built in: the 1-3-5-9 hexany, Golden Gate, Celtic
 *                minor (Amara), Kurd, Integral, Pygmy, Akebono, Sabye, Aegean, Hijaz; and (1.0.9) the hexany's kin:
 *                the Lydian hexad (Euler's 3.3.5), the harmonic hexatonic (8:9:10:12:14:15), the hexany pentatonic,
 *                the hexany with a major 7th, the Dorian hexad, Wilson's 1-3-5-7 hexany
 *   Pentatonic   two to five notes: fifths, suspended, the pentatonics and three Japanese ones
 *   Modes        the seven-note modes, harmonic and melodic minor, the acoustic (overtone) scale, two with an
 *                augmented second
 *   Other        blues, the hexatonics, whole tone, diminished, chromatic
 *   (1.0.11) Maqam and gamelan: Rast, Bayati, Saba, Sikah, Huzam; slendro, pelog, selisir
 *
 * A note's tonal weight is its harmonicity to the tonic (Tenney: 1.15 - 0.1 log2(n d), from 1 for the tonic down to
 * 0.45): the generators lean toward the notes that hold the key. Rotation makes another note the tonic.
 */
#define MANIFOLD_DSP_UNIT
#include "synth.h"
#include "mstring.h"

/* the palette: a just ratio and its 12-tone step */
typedef struct { uint8_t num, den, step; } Rat;
static const Rat PAL[] = {
    {1, 1, 0}, {16, 15, 1}, {10, 9, 2}, {9, 8, 2}, {8, 7, 2}, {7, 6, 3}, {6, 5, 3}, {5, 4, 4}, {4, 3, 5}, {11, 8, 6},
    {7, 5, 6}, {45, 32, 6}, {3, 2, 7}, {8, 5, 8}, {13, 8, 8}, {5, 3, 9}, {27, 16, 9}, {7, 4, 10}, {16, 9, 10}, {9, 5, 10},
    {15, 8, 11}, {11, 6, 10}, {16, 13, 4}, {16, 11, 6},
    {15, 14, 1}, {10, 7, 6}, {12, 7, 9},                  /* (1.0.9: the 1-3-5-7 hexany's) */
    /* (1.0.11) the maqam's neutral steps and the gamelan's: 27 12/11 (151 cents), 28 11/9 (347), 29 32/27 (294), 30 18/11
       (853), 31 13/10 (454), 32 17/11 (754), 33 21/16 (471), 34 11/7 (782); each 12-tone step the nearest that a
       Western player of it uses (Rast's neutral third as E, Bayati's second as E flat) */
    {12, 11, 1}, {11, 9, 4}, {32, 27, 3}, {18, 11, 9}, {13, 10, 5}, {17, 11, 8}, {21, 16, 5}, {11, 7, 8}};

typedef struct { const char *name; uint8_t series, n, deg[MAX_DEGREES], grp; const char *alias; } Def;
static const Def SC[] = {   /* (1.0.14: grp, the roll's group as before; alias: the names scale_find also takes) */
    /* pentatonic and smaller (1.0.14: the scales by kind, each kind from the plainest to the most coloured) */
    {"Fifths", 0, 2, {0, 12}, 2, ""},
    {"Suspended", 0, 3, {0, 3, 12}, 2, ""},
    {"Major pentatonic", 0, 5, {0, 3, 7, 12, 15}, 2, ""},
    {"Yo", 0, 5, {0, 3, 8, 12, 15}, 2, "Ritusen"},   /* (1.0.14) 1 9/8 4/3 3/2 5/3: open, no third */
    {"Egyptian", 0, 5, {0, 3, 8, 12, 18}, 2, ""},
    {"Minor pentatonic", 0, 5, {0, 6, 8, 12, 19}, 2, ""},
    {"Man Gong", 0, 5, {0, 6, 8, 13, 19}, 2, ""},   /* (1.0.14) 1 6/5 4/3 8/5 9/5: soft and dark, no seconds */
    {"Major 9th", 0, 5, {0, 3, 7, 12, 20}, 2, ""},   /* (1.0.14) 1 9/8 5/4 3/2 15/8: Golden Gate without its 45/32 */
    {"Kumoi", 0, 5, {0, 3, 6, 12, 15}, 2, "Dorian pentatonic"},
    {"In", 0, 5, {0, 1, 8, 12, 13}, 2, ""},
    /* the hexany and its kin: six notes, as close to it as just tunings come */
    {"Hexany 1-3-5-9", 0, 6, {0, 2, 7, 8, 12, 15}, 1, ""},
    {"Hexany pentatonic", 0, 5, {0, 2, 7, 12, 15}, 1, ""}, /* the hexany without its 4/3 */
    {"Hexany major 7", 0, 7, {0, 2, 7, 8, 12, 15, 20}, 1, ""}, /* the hexany and 15/8 */
    {"Golden Gate", 0, 6, {0, 3, 7, 11, 12, 20}, 1, "Lydian hexad"},
    {"Major hexatonic", 0, 6, {0, 3, 7, 8, 12, 15}, 4, ""},
    {"Mixolydian hexatonic", 0, 6, {0, 3, 7, 8, 12, 18}, 1, ""},   /* (1.0.14) 1 9/8 5/4 4/3 3/2 16/9: no sixth */
    {"Celtic minor (Amara)", 0, 6, {0, 3, 6, 8, 12, 19}, 1, "Dorian hexad"},
    {"Blues", 0, 6, {0, 6, 8, 10, 12, 19}, 4, ""},   /* (test9) 1 6/5 4/3 7/5 3/2 9/5: the minor pentatonic and its blue
                                                         note; its 7th was 7/4, a fifth 49 cents flat over the 6/5 */
    /* modes, bright to dark, then the coloured ones */
    {"Lydian", 0, 7, {0, 3, 7, 11, 12, 15, 20}, 3, ""},
    {"Major", 0, 7, {0, 3, 7, 8, 12, 15, 20}, 3, ""},
    {"Mixolydian", 0, 7, {0, 3, 7, 8, 12, 15, 18}, 3, ""},
    {"Dorian", 0, 7, {0, 3, 6, 8, 12, 15, 18}, 3, ""},
    {"Minor (Kurd)", 0, 7, {0, 3, 6, 8, 12, 13, 19}, 3, "Kurd"},
    {"Phrygian", 0, 7, {0, 1, 6, 8, 12, 13, 19}, 3, ""},
    {"Melodic minor", 0, 7, {0, 3, 6, 8, 12, 15, 20}, 3, ""},
    {"Harmonic minor", 0, 7, {0, 3, 6, 8, 12, 13, 20}, 3, ""},
    {"Acoustic (overtone)", 0, 7, {0, 3, 7, 9, 12, 15, 17}, 3, ""},
    {"Phrygian dom (Hijaz)", 0, 7, {0, 1, 7, 8, 12, 13, 19}, 3, "Phrygian dominant|Hijaz"},
    {"Double harmonic", 0, 7, {0, 1, 7, 8, 12, 13, 20}, 3, ""},
    /* the harmonic series and the septimal */
    {"Harmonic pentatonic", 0, 5, {0, 3, 7, 12, 17}, 0, ""},
    {"Septimal pentatonic", 0, 5, {0, 5, 8, 12, 17}, 2, ""},
    {"Harmonic hexatonic", 0, 6, {0, 3, 7, 12, 17, 20}, 1, ""}, /* 8:9:10:12:14:15 */
    {"Harmonics 4-8", 0, 4, {0, 7, 12, 17}, 0, ""},
    {"Harmonics 6-12", 0, 6, {0, 5, 8, 12, 15, 21}, 0, ""},
    {"Harmonics 8-16", 0, 8, {0, 3, 7, 9, 12, 14, 17, 20}, 0, ""},
    {"Harmonic series", 1, 0, {0}, 0, ""},
    {"Odd harmonics", 2, 0, {0}, 0, ""},
    {"Hexany 1-3-5-7", 0, 6, {0, 24, 7, 25, 12, 26}, 1, ""}, /* Wilson's: 1 15/14 5/4 10/7 3/2 12/7 */
    {"Utonal pentatonic", 0, 5, {0, 4, 8, 13, 18}, 0, ""},   /* (1.0.14) 1 8/7 4/3 8/5 16/9: Harmonic pentatonic upside down */
    {"Undertones 8-16", 0, 8, {0, 1, 4, 22, 8, 23, 13, 18}, 0, ""},
    /* tongue drum and handpan tunings (the names their makers use) */
    {"Pygmy", 0, 5, {0, 3, 6, 12, 19}, 1, ""},
    {"Akebono", 0, 5, {0, 3, 6, 12, 13}, 1, ""},
    {"Integral", 0, 6, {0, 3, 6, 12, 13, 19}, 1, ""},
    {"Sabye", 0, 6, {0, 3, 7, 12, 15, 20}, 1, ""},
    {"Aegean", 0, 5, {0, 7, 11, 12, 20}, 1, ""},
    /* symmetric */
    {"Whole tone", 0, 6, {0, 3, 7, 10, 13, 19}, 4, ""},
    {"Diminished", 0, 8, {0, 3, 6, 8, 10, 13, 15, 20}, 4, ""},
    {"Chromatic", 0, 12, {0, 1, 3, 6, 7, 8, 11, 12, 13, 15, 19, 20}, 4, ""},
    /* (1.0.11) maqam, in 11-limit just intonation: the neutral (three-quarter-tone) steps as 12/11 and its kin; each
       step within a few cents of the Arab theory's quarter-tone grid. Rast (C D E-half-flat F G A B-half-flat),
       Bayati (D E-half-flat F G A Bb C), Saba (Bayati with its fourth a diminished one, Gb), Sikah (from E-half-flat: 150
       200 200 150 150 200 150 cents) and Huzam (Sikah with its Ab and B) */
    {"Rast", 0, 7, {0, 3, 28, 8, 12, 16, 21}, 5, ""},          /* (its A the Pythagorean 27/16: 204 143 151 204 204 143 151) */
    {"Bayati", 0, 7, {0, 27, 29, 8, 12, 13, 18}, 5, ""},
    {"Saba", 0, 7, {0, 27, 29, 7, 12, 13, 18}, 5, ""},
    {"Sikah", 0, 7, {0, 27, 28, 9, 12, 30, 21}, 5, ""},
    {"Huzam", 0, 7, {0, 27, 28, 31, 32, 30, 21}, 5, ""},
    /* gamelan, in 7-limit just intonation after Lou Harrison's: slendro, five near-equal steps (231 240 231 267 231
       cents); pelog, seven unequal ones (119 148 284 151 81 151 267: its small steps and its wide ones); and Bali's
       selisir, the gong kebyar's five of pelog (119 148 435 112 386) */
    {"Slendro", 0, 5, {0, 4, 33, 12, 17}, 5, ""},
    {"Pelog", 0, 7, {0, 24, 5, 9, 12, 34, 26}, 5, ""},
    {"Selisir", 0, 5, {0, 24, 5, 12, 13}, 5, ""},
};
#define SC_COUNT ((int)(sizeof SC / sizeof SC[0]))
_Static_assert(SC_COUNT == SCALE_N, "synth.h's SCALE_N is the count of the scales");
/* (1.0.14) the old order's place of each scale in the new: 1.0.13's patches (scale_v113) */
const uint8_t SCALE_V113[NUM_SCALES_M] = {35, 36, 32, 33, 34, 29, 39, 10, 13, 16, 22, 42, 40, 41, 43, 44, 27, 13, 31, 11, 12, 16, 37, 0, 1, 2, 5, 4, 30, 9, 8, 19, 21, 23, 18, 20, 22, 25, 24, 26, 27, 28, 17, 14, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55};

int scale_count(void) { return SC_COUNT; }
/* (1.0.14) a name is the scale's own, the part before " (" ("Minor" of "Minor (Kurd)"), or one of its aliases ("|") */
static int name_hit(const char *a, const char *b, int pre) {
    while (*a && *a != '|' && *a == *b) a++, b++;
    return !*b && (!*a || *a == '|' || (pre && a[0] == ' ' && a[1] == '('));
}
int scale_find(const char *name) {   /* (1.0.8) a scale by its name, or -1: the genres' rolls name theirs */
    for (int i = 0; i < SC_COUNT; i++) {
        if (name_hit(SC[i].name, name, 1)) return i;
        for (const char *a = SC[i].alias; *a; ) { if (name_hit(a, name, 0)) return i; while (*a && *a != '|') a++; if (*a) a++; }
    }
    return -1;
}
/* the rolls' groups (harmonic, tongue drum and the hexany's kin, pentatonic, modes, other; 5 maqam and gamelan): how
   many, and the u-th (0..1) of them */
int scale_group_n(int g) { int n = 0; for (int i = 0; i < SC_COUNT; i++) n += SC[i].grp == g; return n; }
int scale_group_pick(int g, float u) {
    int n = scale_group_n(g), k = (int)(u * (float)n); if (k >= n) k = n - 1;
    for (int i = 0; i < SC_COUNT; i++) if (SC[i].grp == g && k-- == 0) return i;
    return 0;
}

static int gcd_i(int a, int b) { while (b) { int t = a % b; a = b; b = t; } return a; }
static float weight_of(int num, int den) {
    float w = 1.15f - .1f * flog2((float)num * (float)den);
    return num == den ? 1.f : w < .45f ? .45f : w > .95f ? .95f : w;
}

/* a series scale's notes: the first n partials (all, or the odd ones) */
void scale_series_n(Scale *s, int n) {
    if (n > MAX_NODES) n = MAX_NODES;
    if (n < 2) n = 2;
    s->n = n;
    for (int i = 0; i < n; i++) {
        int p = s->series == 2 ? 2 * i + 1 : i + 1, o = p;
        while (!(o & 1)) o >>= 1;                        /* its odd part: the pitch class */
        float lr = flog2((float)p), st = floorf(12.f * lr + .5f);
        s->num[i] = p; s->den[i] = 1; s->ratio[i] = (float)p; s->et[i] = fexp2(st / 12.f);
        float w = 1.05f - .12f * flog2((float)o);
        s->wt[i] = w < .45f ? .45f : w > 1.f ? 1.f : w;
    }
}

void scale_get_rot(int index, int rot, Scale *s) {
    memset(s, 0, sizeof *s);
    if (index < 0) index = 0;
    if (index >= SC_COUNT) index = SC_COUNT - 1;
    const Def *d = &SC[index];
    s->period = 2.f; s->family = index; s->series = d->series;
    if (d->series) { s->rot = 0; scale_series_n(s, 16); snprintf(s->name, sizeof s->name, "%s", d->name); return; }
    int n = d->n;
    rot %= n; if (rot < 0) rot += n;
    /* rotate: every note over the new tonic, octave-reduced; the stored order is ascending, so the rotation is too */
    const Rat *r0 = &PAL[d->deg[rot]];
    for (int i = 0; i < n; i++) {
        const Rat *r = &PAL[d->deg[(i + rot) % n]];
        int a = r->num * r0->den, b = r->den * r0->num;
        while (a >= 2 * b) b *= 2;
        while (a < b) a *= 2;
        int g = gcd_i(a, b);
        s->num[i] = a / g; s->den[i] = b / g;
        s->ratio[i] = (float)s->num[i] / (float)s->den[i];
        int st = (r->step - r0->step + 12) % 12;
        s->et[i] = fexp2((float)st / 12.f);
        s->wt[i] = weight_of(s->num[i], s->den[i]);
    }
    s->n = n; s->rot = rot;
    if (rot) snprintf(s->name, sizeof s->name, "%s /%d", d->name, rot + 1);
    else snprintf(s->name, sizeof s->name, "%s", d->name);
}
void scale_get(int index, Scale *s) { scale_get_rot(index, 0, s); }
