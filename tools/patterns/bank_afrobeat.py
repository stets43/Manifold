# SPDX-License-Identifier: MPL-2.0
"""(1.0.11) Afrobeat: West, Central and Southern Africa's dance music from the village ensembles to the clubs, era by
era. The parts:

    K the kick, or the ensemble's bass drum (sogo, dundun, the low conga)
    S the snare or a rim (the kit's backbeat and its ghosts), or the answering drum (kagan, kidi)
    H the hats, the shaker (shekere, axatse) or the djembe's running accompaniment
    T the timeline: the bell (gankogui, agogo), the clave or sticks; or (amapiano) the log drum, (juju) the talking drum

The Ewe and Akan dances are written in 12/8 as it is (12 steps of the 8th triplet: the standard bell is x.x.xx.x.x.x,
the kagan .xx.xx.xx.xx): the kit loops at twelve, and the tempo is the quarter (four steps), so a dotted quarter of 120
is 90 BPM. The bands and the clubs in 4/4, 16ths."""

AF = "afrobeat"


def F(name, bpm, sw, lev, K, S, H, T, n=11, w=6.0):
    return dict(genre=AF, name=name, bpm=bpm, sw=sw, lev=lev, K=K, S=S, H=H, T=T, n=n, w=w)


BELL12 = "x.x.xx.x.x.x"                 # the standard pattern (gankogui), 12/8
KAGAN = ".xx.xx.xx.xx"
CLAVE32 = "x..x..x...x.x..."            # the 3-2 clave: kpanlogo's bell, highlife's sticks
FOUR = "x...x...x...x..."
BACK = "....x.......x..."
SHAK = "x.xxx.xxx.xxx.xx"
SIXT = "xxxxxxxxxxxxxxxx"
OFF = "..x...x...x...x."

FAMILIES = [
    # ---------------- the village ensembles: the timeline and its answers ----------------
    F("agbekor (Ewe, 12/8)", (80, 98), (0, .05), 16,
      K=[("x.....x.....", 3), "x.....x..x..", "x..x..x.....", "x.....x...x."],
      S=[(KAGAN, 3), ".x..x..x..x.", "..x..x..x..x", ".xx.x..xx.x."],
      H=[("x..x..x..x..", 2), "xxxxxxxxxxxx", "x.xxx.x.xxx."],
      T=[(BELL12, 4), "x.x.x.x.xx.x"], n=12, w=7),
    F("adowa and kete (Akan, 12/8)", (78, 96), (0, .05), 16,
      K=[("x.....x.....", 3), "x..x..x..x..", "x........x.."],
      S=[(".x..x..x..x.", 3), KAGAN, "..xx..x..xx."],
      H=[("x.xx.xx.xx.x", 2), "x..x..x..x..", "xxxxxxxxxxxx"],
      T=[(BELL12, 3), "x.x.x.xx.x.x", "x..x..x..x.."], n=11, w=5),
    F("kpanlogo (Ga, 4/4)", (108, 128), (0, .12), 16,
      K=[("x.....x.x.......", 3), "x.....x...x.....", "x..x....x.x....."],
      S=[("....x..x....x..x", 3), "..x.x..x..x.x..x", "....x.....x.x..."],
      H=[("x.x.x.x.x.x.x.x.", 2), SHAK, SIXT],
      T=[(CLAVE32, 4), "x..x..x...x.x...|..x.x...x..x..x."], n=12, w=6),
    F("djembe and dundun (Mande, 12/8)", (84, 104), (0, .05), 16,
      K=[("x.....x.....", 3), "x..x..x.....", "x.....x..x.."],
      S=[(".x.xx..x.xx.", 3), "x.xx.xx.xx.x", ".xx..x.xx..x"],
      H=[("x.xx.xx.xx.x", 2), "xxxxxxxxxxxx", "x..x..x..x.."],
      T=[("x..x..x..x..", 3), BELL12, "x.x..x.x..x."], n=11, w=5),

    # ---------------- the bands: highlife to mbalax ----------------
    F("highlife (dance band and guitar band)", (104, 126), (.05, .25), 16,
      K=[("x.....x.x.......", 3), "x.......x.......", "x.....x...x.....", "x..x....x..x...."],
      S=[(BACK, 3), "....x..o....x..o", "..o.x..o..o.x...", "....x.....x.x..."],
      H=[("x.x.x.x.x.x.x.x.", 3), SHAK, "x.xxx.x.x.xxx.x."],
      T=[(CLAVE32, 3), "x.x..x.x.x..x.x.", "..x...x...x...x."], n=13, w=7),
    F("afrobeat (Tony Allen)", (100, 124), (0, .15), 16,
      K=[("x.....x...x..x..", 3), "x......x..x.....", "x.....x.x...x...", "x..x......x..x..", "x.......x.x....."],
      S=[("....x..o.o..x.o.", 3), "..o.x..o....x..o", "o...x.o..o..x.o.", "....x..o..o.x.oo", ".o..x..o.o..x..o"],
      H=[("x.xox.xox.xox.xo", 3), "x.x.x.x.x.x.x.x.", "xxxxxxxxxxxxxxxx", "x.xxx.xxx.xxx.xx"],
      T=[(CLAVE32, 3), "x..x..x...x.x...|..x.x...x..x..x.", "x.xx.x.xx.x.xx.x", "..x..x..x...x..."], n=16, w=10),
    F("juju (talking drums)", (96, 118), (.05, .2), 16,
      K=[("x..x....x..x....", 3), "x.......x.......", "x..x..x.x......."],
      S=[(BACK, 2), "....x..o....x...", "..x...x...x...x."],
      H=[(SHAK, 3), "x.x.x.x.x.x.x.x.", SIXT],
      T=[(".x.x..x..x.x..x.", 3), "x.x..xx.x.x..xx.", "...x.x..x..x.x.."], n=11, w=5),
    F("soukous and rumba congolaise (the sebene)", (124, 148), (0, .1), 16,
      K=[("x...x...x...x...", 3), "x.......x.......", "x...x...x...x..x"],
      S=[("..x...x...x...x.", 3), "..x.o.x.o.x.o.x.", "..xx..x...xx..x.", "o.x.o.x.o.x.o.x."],
      H=[(SIXT, 3), "x.x.x.x.x.x.x.x.", SHAK],
      T=[("x.x..x..x.x..x..", 2), "..x..x..x...x...", "x..x..x...x.x..."], n=12, w=6),
    F("makossa", (110, 126), (.05, .2), 16,
      K=[(FOUR, 3), "x.....x.x.......", "x...x...x...x..x"],
      S=[(BACK, 3), "....x..o....x..o", "....x.......x.x."],
      H=[(SIXT, 2), SHAK, OFF],
      T=[(None, 2), "..x..x..x...x...", "x.x..x.x..x..x.."], n=11, w=5),
    F("mbalax (sabar-led)", (118, 144), (.1, .3), 16,
      K=[("x..x....x..x....", 3), "x.....x...x.....", "x..x..x...x....."],
      S=[("....x..x....x.x.", 3), "..x.x..x..x.x.xx", "....x.x..x..x..."],
      H=[(SIXT, 2), SHAK, "x.x.x.x.x.x.x.x."],
      T=[("x.xxx.x.x.xxx.x.", 3), "xx.x.xx.xx.x.xx.", "x..xx.x.x..xx.x."], n=12, w=5),

    # ---------------- the clubs: kwaito to gqom ----------------
    F("kwaito", (104, 116), (.05, .2), 16,
      K=[(FOUR, 3), "x...x...x.......", "x...x...x...x..x"],
      S=[(BACK, 3), "....x.......x..x", "...x..x.....x..."],
      H=[(OFF, 3), SHAK, "x.x.x.x.x.x.x.x."],
      T=[(None, 2), "....x..x..x.x...", "..x..x....x..x.."], n=11, w=5),
    F("amapiano (the log drum)", (108, 116), (.1, .3), 16,
      K=[(FOUR, 3), "x...x...x.......", "x.......x.......", "x.....x.x......."],
      S=[("....x..x..x.x...", 3), BACK, "...x..x.....x...", "....x.......x.x."],
      H=[(SIXT, 3), SHAK, "x.xxx.xxx.xxx.x."],
      T=[("...x..x...x..x..", 3), "..x...x..x....x.", ".x....x...x.x...", "...x...x..x...x.", "..x..x..x.....x."], n=16, w=9),
    F("gqom (Durban)", (120, 128), (0, .08), 16,
      K=[("x..x..x...x.....", 3), "x.....x...x.....", "x..x......x..x..", "x.....x..x......"],
      S=[("....x.......x...", 2), "..x.....x...x...", "........x......."],
      H=[(OFF, 2), "x.x.x.x.x.x.x.x.", "................"],
      T=[("..x...x..x.x...x", 3), "...x..x...x.x..x", "..x..x...x..x..."], n=12, w=5),
    F("afro house", (118, 124), (.05, .2), 16,
      K=[(FOUR, 5), "x...x...x...x..x"],
      S=[(BACK, 2), "....x.......x..x", "................"],
      H=[(OFF, 2), SHAK, SIXT],
      T=[("x..x..x...x.x...", 3), "..x..x..x...x...", "x..x..x.x..x..x.", ".x.x..x..x.x..x."], n=12, w=6),
    F("afrobeats (Lagos and Accra, 2010s)", (98, 112), (.05, .2), 16,
      K=[("x..x..x...x..x..", 3), "x.....x...x.....", "x..x....x..x....", "x.....x.x...x..."],
      S=[(BACK, 3), "....x..x....x...", "...x..x.....x..."],
      H=[(SHAK, 3), SIXT, "x.x.x.x.x.x.x.x."],
      T=[("..x..x..x...x...", 3), "x..x..x...x.x...", "...x..x....x..x."], n=12, w=6),
]


def E(name, bpm, sw, lev, K, S, H, T=None, w=1.5, fam="afrobeat (written)"):
    return dict(genre=AF, fam=fam, name=name, bpm=bpm, sw=sw, lev=lev, K=K, S=S, H=H, T=T, w=w)


ENTRIES = [
    E("afrobeat, the Fela groove", (104, 116), (.05, .15), 16, "x.....x...x..x..", "....x..o.o..x.o.", "x.xox.xox.xox.xo", CLAVE32, w=2.5),
    E("afrobeat, the slow burn", (96, 106), (.05, .15), 16, "x......x..x.....", "....x..o....x..o", "x.x.x.x.x.x.x.x.", "..x..x..x...x...", w=2),
    E("Tony Allen, the open hat on the 'a'", (108, 118), (0, .1), 16, "x.....x.x...x...", "o...x.o..o..x.o.", "x.xox.xox.xox.xo", w=2),
    E("Ewe standard bell over a steady bass", (84, 94), (0, .05), 16, "x.....x.....", KAGAN, "x..x..x..x..", BELL12, w=2),
    E("bembe-style bell with the high drum", (86, 96), (0, .05), 16, "x..x..x.....", ".x..x..x..x.", "xxxxxxxxxxxx", BELL12, w=1.5),
    E("kpanlogo, the clave bell", (112, 124), (0, .1), 16, "x.....x.x.......", "....x..x....x..x", "x.x.x.x.x.x.x.x.", CLAVE32, w=2),
    E("highlife, the palm-wine guitar's lilt", (106, 118), (.15, .3), 16, "x.....x.x.......", BACK, "x.xxx.xxx.xxx.xx", CLAVE32, w=2),
    E("soukous, the sebene's drive", (132, 146), (0, .08), 16, FOUR, "..x...x...x...x.", SIXT, "x.x..x..x.x..x..", w=2),
    E("makossa, the disco era", (114, 124), (.05, .15), 16, FOUR, BACK, SIXT, "..x..x..x...x...", w=1.5),
    E("mbalax, the dance break", (126, 140), (.15, .3), 16, "x..x..x...x.....", "..x.x..x..x.x.xx", SIXT, "x.xxx.x.x.xxx.x.", w=1.5),
    E("amapiano, the log drum between the kicks", (110, 114), (.15, .25), 16, FOUR, "....x..x..x.x...", SIXT, "...x..x...x..x..", w=2.5),
    E("amapiano, the kick dropped (3-step)", (110, 116), (.15, .25), 16, "x...x...x.......", "....x..x..x.x...", SHAK, "..x...x..x....x.", w=2),
    E("gqom, the broken kick and toms", (122, 126), (0, .05), 16, "x..x..x...x.....", "........x.......", "................", "..x...x..x.x...x", w=1.5),
    E("kwaito, the slowed house", (106, 112), (.1, .2), 16, FOUR, BACK, OFF, "....x..x..x.x...", w=1.5),
    E("afrobeats, the shaku shuffle", (100, 108), (.1, .2), 16, "x..x..x...x..x..", BACK, SHAK, "..x..x..x...x...", w=2),
]
