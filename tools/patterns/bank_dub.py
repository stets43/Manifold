# SPDX-License-Identifier: MPL-2.0
"""(1.0.11) Dub: Jamaica's drumming from ska to the sound systems, and what grew from it in Britain and on the dance
floors, era by era. The parts:

    K the kick (the one drop's lone beat 3, the rockers' 1 and 3, the steppers' every beat; nyabinghi's bass drum)
    S the snare: in reggae a rimshot or cross-stick, with the kick on 3; a clap in dancehall and dubstep
    H the hats: swung 8ths, the 'skip' (a 16th before the beat), the open hat
    T a fourth: the flying cymbal (an open hat on every 'and'), the funde and repeater, a shaker, a tom roll into the
      bar, a percussion skank

Ska's and the 70s' swing at the 8th (shuffled); the digital eras straighter. Tempos are quarter notes (the one drop's
slow 3 as the bar's middle: 66..80 BPM a bar of four; steppers 120..150)."""

DU = "dub"


def F(name, bpm, sw, lev, K, S, H, T, n=12, w=6.0):
    return dict(genre=DU, name=name, bpm=bpm, sw=sw, lev=lev, K=K, S=S, H=H, T=T, n=n, w=w)


THREE = "........x......."            # beat 3
TWO_FOUR = "....x.......x..."
SKIP = "x.xxx.xxx.xxx.xx"              # the hats' skip: the 16th before each beat
OFFH = "..x...x...x...x."              # every 'and'
EIGHTS = "x.x.x.x.x.x.x.x."

FAMILIES = [
    F("ska (Lloyd Knibb)", (108, 132), (.4, .65), 8,
      K=[("x.......x.......", 3), "x...x...x...x...", "x.......x.....x."],
      S=[(TWO_FOUR, 3), "....x.......x.o.", "....x...o...x..."],
      H=[(OFFH, 3), "x.xxx.xxx.xxx.xx", "..x...x...x...xx"],
      T=[(None, 2), "x.x.x.x.x.x.x.x.", "..............xx"], n=12, w=6),
    F("rocksteady", (76, 96), (.3, .55), 8,
      K=[("........x.......", 2), "x.......x.......", "........x.....x."],
      S=[(THREE, 3), "........x.....o.", "....o...x......."],
      H=[(EIGHTS, 2), OFFH, SKIP],
      T=[(None, 2), "..x...x...x...x.", "............x.x."], n=12, w=5),
    F("roots one drop (Carlton Barrett)", (66, 82), (.35, .6), 8,
      K=[(THREE, 4), "........x.....o.", "........x..o...."],
      S=[(THREE, 4), "........x.....x.", "....o...x.......", "........x...o..."],
      H=[(SKIP, 3), EIGHTS, "x.x.x.xxx.x.x.xx", "x.xox.xox.xox.xo"],
      T=[(None, 2), "..............x.", "............xxx.", "..x...........x."], n=16, w=10),
    F("rockers (Sly Dunbar)", (70, 88), (.25, .5), 8,
      K=[("x.......x.......", 4), "x.......x.....x.", "x.....x.x......."],
      S=[(THREE, 3), "........x...o...", "....o...x.......", "........x.....x."],
      H=[(SKIP, 3), EIGHTS, "xxxxxxxxxxxxxxxx", "x.xxx.xxx.xxx.x."],
      T=[(None, 2), "..x...x...x...x.", "............x.xx"], n=14, w=8),
    F("steppers", (72, 92), (.15, .4), 8,
      K=[("x...x...x...x...", 4), "x...x...x...x..x", "x...x...x...x.x."],
      S=[(THREE, 3), "........x.....o.", "....o...x...o..."],
      H=[(SKIP, 2), OFFH, EIGHTS, "xxxxxxxxxxxxxxxx"],
      T=[(None, 2), "..x...x...x...x.", "..............xx"], n=12, w=7),
    F("flying cymbal (Bunny Lee, Santa Davis)", (72, 90), (.2, .45), 8,
      K=[("x...x...x...x...", 3), "x.......x.......", THREE],
      S=[(THREE, 3), TWO_FOUR, "........x.....x."],
      H=[(EIGHTS, 2), "x.x.x.x.x.x.x.x.", SKIP],
      T=[(OFFH, 4), "..x...x...x...xx"], n=10, w=5),
    F("nyabinghi (heartbeat drum, funde, repeater)", (66, 84), (.2, .45), 8,
      K=[("x.......o.......", 4), "x.......x.......", "x.......o.....o."],
      S=[("....x.......x...", 2), "..x...x...x...x.", "..x.x.x...x.x.x."],
      H=[("x...x...x...x...", 2), "..x...x...x...x.", "x.x.x.x.x.x.x.x."],
      T=[("..x.x.xx..x.x.x.", 2), ".x.x..x..x.x..x.", "x..x..x.x..x..x."], n=12, w=5),
    F("militant roots and rub-a-dub", (68, 84), (.25, .5), 8,
      K=[(THREE, 3), "x.......x.......", "x...x...x...x..."],
      S=[("........x.......", 3), "........x...x.xx", "....o...x.....xx"],
      H=[("xxxxxxxxxxxxxxxx", 3), SKIP, EIGHTS],
      T=[(None, 2), "............xxxx", "..............xx|..........x.x.xx"], n=12, w=6),
    F("lovers rock", (66, 80), (.3, .55), 8,
      K=[(THREE, 3), "x.......x.......", "........x.....x."],
      S=[(THREE, 3), "........x...o...", "........x.....o."],
      H=[(EIGHTS, 3), SKIP, "x.x.x.x.x.x.x.xx"],
      T=[(None, 3), "..x...x...x...x.", "x...x...x...x..."], n=10, w=4),
    F("digital dancehall (Sleng Teng era)", (88, 104), (0, .15), 16,
      K=[("x.....x...x.....", 3), "x.....x.x.......", "x..x..x...x....."],
      S=[(TWO_FOUR, 3), "....x.......x..x", "....x..x....x..."],
      H=[("x.x.x.x.x.x.x.x.", 2), "xxxxxxxxxxxxxxxx", "..x...x...x...x."],
      T=[(None, 2), "...x..x....x..x.", "x..x..x...x.x..."], n=12, w=6),
    F("dancehall: the dembow and its riddims", (88, 102), (0, .1), 16,
      K=[("x...x...x...x...", 3), "x.....x...x.....", "x..x..x...x..x.."],
      S=[("...x..x....x..x.", 4), "...x..x.....x...", "....x..x....x..x"],
      H=[("x.x.x.x.x.x.x.x.", 2), "xxxxxxxxxxxxxxxx", "..x...x...x...x."],
      T=[(None, 2), "x..x..x...x..x..", "......x.......x."], n=12, w=6),
    F("UK steppers and digital dub (Jah Shaka, Iration Steppas)", (138, 150), (0, .1), 16,
      K=[("x...x...x...x...", 4), "x...x...x...x..x", "x...x...x.x.x..."],
      S=[(THREE, 4), "........x.....x.", "....o...x...o...", THREE + "|........x...x.xx"],
      H=[("..x...x...x...x.", 3), "xxxxxxxxxxxxxxxx", "x.xxx.xxx.xxx.xx"],
      T=[(None, 2), "x.x.x.x.x.x.x.x.", "..............xx"], n=12, w=6),
    F("dub techno (Basic Channel, Rhythm & Sound)", (116, 128), (0, .15), 16,
      K=[("x...x...x...x...", 5), "x...x...x...x..x"],
      S=[("................", 2), "....x.......x...", THREE, ".......x.......x"],
      H=[("..x...x...x...x.", 3), "x.xxx.xxx.xxx.xx", "xxxxxxxxxxxxxxxx", "..xx..x...xx..x."],
      T=[(None, 2), "xxxxxxxxxxxxxxxx", "...x..x....x..x.", ".x.x.x.x.x.x.x.x"], n=12, w=6),
    F("dubstep (2005, half-time)", (136, 142), (.1, .3), 16,
      K=[("x.........x.....", 3), "x.......x.....x.", "x.........x...x.", "x..x......x....."],
      S=[(THREE, 4), "........x.....o.", "........x...o..."],
      H=[("x.x.x.x.x.x.x.x.", 2), "x.xxx.xxx.xxx.xx", "x...x...x...x...", "x.x.xxx.x.x.xx.x"],
      T=[(None, 2), "..x...x..x......", "......x.......x.", "...x..x....x..x."], n=13, w=6),
]

# the canonical riddims and grooves, one by one (in the manner of; skeletons, not transcriptions)
def E(name, bpm, sw, lev, K, S, H, T=None, w=1.5, fam="dub (written)"):
    return dict(genre=DU, fam=fam, name=name, bpm=bpm, sw=sw, lev=lev, K=K, S=S, H=H, T=T, w=w)


ENTRIES = [
    E("one drop, the 'Exodus' feel", (68, 76), (.4, .55), 8, THREE, THREE, SKIP, "..............x.", w=2.5),
    E("one drop, cross-stick and floor tom", (66, 74), (.4, .6), 8, THREE, "........x...o...", EIGHTS, "............x.x.", w=2),
    E("rockers, the Taxi riddims", (74, 84), (.3, .45), 8, "x.......x.......", THREE, "xxxxxxxxxxxxxxxx", "..x...x...x...x.", w=2),
    E("rockers, a militant roll", (72, 82), (.3, .5), 8, "x.......x.......", "........x...xxxx", SKIP, w=1.5),
    E("Stalag-style one drop", (70, 80), (.35, .55), 8, THREE, "........x.....x.", "x.x.x.xxx.x.x.xx", w=1.5),
    E("Real Rock-style steppers", (76, 88), (.25, .45), 8, "x...x...x...x...", THREE, SKIP, "..x...x...x...x.", w=1.5),
    E("Satta-style nyabinghi one drop", (66, 74), (.35, .55), 8, "x.......o.......", THREE, "x...x...x...x...", "..x.x.xx..x.x.x.", w=1.5),
    E("Sleng Teng-style machine", (94, 104), (0, .1), 16, "x.....x...x.....", TWO_FOUR, "x.x.x.x.x.x.x.x.", w=1.5),
    E("dembow, as Shabba rode it", (94, 102), (0, .08), 16, "x...x...x...x...", "...x..x....x..x.", "x.x.x.x.x.x.x.x.", w=2),
    E("Diwali-era claps", (96, 104), (0, .05), 16, "x.....x...x.....", "...x..x...x..x..", "xxxxxxxxxxxxxxxx", w=1.5),
    E("Bam Bam-era dancehall", (90, 100), (0, .1), 16, "x..x..x...x..x..", TWO_FOUR, "x.x.x.x.x.x.x.x.", "......x.......x.", w=1.5),
    E("UK steppers, a roll into the bar", (140, 148), (0, .05), 16, "x...x...x...x...", THREE + "|........x...xxxx", "..x...x...x...x.", w=1.5),
    E("dub techno, a lone rim", (118, 124), (0, .1), 16, "x...x...x...x...", ".......x.......x", "..x...x...x...x.", "xxxxxxxxxxxxxxxx", w=1.5),
    E("dubstep, the 'Midnight Request' skank", (138, 142), (.15, .3), 16, "x.........x.....", THREE, "x.x.x.x.x.x.x.x.", "...x..x....x..x.", w=1.5),
    E("dubstep, the dark wobble", (138, 142), (.05, .2), 16, "x.......x.....x.", THREE, "x...x...x...x...", w=1.5),
]
