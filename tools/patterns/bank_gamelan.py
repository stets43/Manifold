# SPDX-License-Identifier: MPL-2.0
"""(1.0.11) Gamelan: the gong cycles of Java, Bali and Sunda. A Javanese form is its colotomic structure, the gongs
that mark off the cycle (gongan): the gong ageng closes it, the kenong divides it, the kempul divides those, the kethuk
and kempyang keep the beat between. Here, by its positions (Wikipedia's 'Colotomy' and the Sri Duhita primer):

    lancaran   16 beats   TWTN TPTN TPTN TPTG    (T kethuk, W wela: the kempul left out, P kempul, N kenong, G gong)
    ketawang   16         pTpW pTpN pTpP pTpG    (p kempyang)
    ladrang    32         pTpW pTpN pTpP pTpN pTpP pTpN pTpP pTpG
    srepegan, sampak, gangsaran: the shadow play's fast forms, the kenong on every beat or two

The parts: K the gong (Bali's gong and kempur; kecak's leader), T the kenong with the kempul as its ghosts (Bali's
kempli, Sunda's jengglong), H the kethuk with the kempyang as its ghosts (Bali's kajar, kotekan), S the kendhang, the
drum that leads: its strokes gather toward the kenong and the gong. Each cycle is one or two bars (16 or 32 steps;
lancaran and ketawang a beat to an 8th, ladrang a beat to a 16th), the gong on its last step, where the cycle ends."""

GA = "gamelan"


def L(n, x=(), o=()):
    s = ["."] * n
    for i in o:
        s[i % n] = "o"
    for i in x:
        s[i % n] = "x"
    return "".join(s)


def B(x=(), o=()):
    """a two-bar cycle (32 steps), written as two bars"""
    s = L(32, x, o)
    return s[:16] + "|" + s[16:]


def F(name, bpm, sw, lev, K, S, H, T, n=11, w=6.0):
    return dict(genre=GA, name=name, bpm=bpm, sw=sw, lev=lev, K=K, S=S, H=H, T=T, n=n, w=w)


# lancaran: 16 beats, a beat to an 8th (two steps): position p at step 2(p - 1)
LA = lambda ps: [2 * (p - 1) for p in ps]
LAN_G = B(x=LA([16]))
LAN_N = B(x=LA([4, 8, 12, 16]), o=LA([6, 10, 14]))                  # kenong x, kempul o
LAN_T = B(x=LA([1, 3, 5, 7, 9, 11, 13, 15]))                        # kethuk on the odd beats
LAN_T2 = B(x=LA([1, 3, 5, 7, 9, 11, 13, 15]), o=[1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 21, 23, 25, 27, 29, 31])   # + bonang panerus
# ketawang: 16 positions, an 8th each
KET_G = B(x=LA([16]))
KET_N = B(x=LA([8, 16]), o=LA([12]))
KET_T = B(x=LA([2, 6, 10, 14]), o=LA([1, 3, 5, 7, 9, 11, 13, 15]))   # kethuk x, kempyang o
# ladrang: 32 positions, a 16th each
LD = lambda ps: [p - 1 for p in ps]
LAD_G = B(x=LD([32]))
LAD_N = B(x=LD([8, 16, 24, 32]), o=LD([12, 20, 28]))
LAD_T = B(x=LD([2, 6, 10, 14, 18, 22, 26, 30]), o=LD(range(1, 32, 2)))
# srepegan: kenong on every even beat, kempul between, the gong closing 16 beats (an 8th each)
SRP_G = B(x=LA([16]))
SRP_N = B(x=LA([2, 4, 6, 8, 10, 12, 14, 16]), o=LA([3, 5, 7, 9, 11, 13, 15]))
SRP_T = B(o=[1, 5, 9, 13, 17, 21, 25, 29])
# sampak: kenong on every beat, the gong every 8 (one bar, a beat to an 8th)
SMP_G = L(16, x=[14])
SMP_N = L(16, x=range(0, 16, 2))
SMP_P = L(16, x=range(0, 16, 4), o=range(2, 16, 4))

FAMILIES = [
    # ======================== Java ========================
    F("lancaran (Java)", (62, 84), (0, .05), 16,
      K=[(LAN_G, 4), B(x=LA([16]), o=LA([8]))],
      S=[(B(x=LA([4, 8, 12, 16]), o=LA([3, 7, 11, 15])), 2), B(x=[6, 14, 22, 28, 30], o=[2, 10, 18, 26]),
         B(x=[4, 6, 12, 14, 20, 22, 28, 30], o=[2, 10, 18, 26]), B(x=[14, 26, 28, 30], o=[2, 6, 10, 18, 22])],
      H=[(LAN_T, 3), LAN_T2],
      T=[(LAN_N, 4)], n=10, w=7),
    F("gangsaran (Java)", (76, 100), (0, .05), 16,
      K=[(LAN_G, 3), B(x=LA([8, 16]))],
      S=[(B(x=LA(range(2, 17, 2)), o=LA(range(1, 17, 2))), 2), B(x=LA([4, 8, 12, 16]), o=LA(range(1, 17, 2))),
         B(x=[2, 6, 10, 14, 18, 22, 26, 28, 30])],
      H=[(B(x=LA(range(1, 17))), 2), LAN_T, LAN_T2],
      T=[(B(x=LA(range(1, 17)), o=[]), 3), LAN_N], n=8, w=4),
    F("ketawang (Java)", (52, 72), (0, .05), 16,
      K=[(KET_G, 4), B(x=LA([16]), o=LA([8]))],
      S=[(B(x=LA([8, 16]), o=LA([6, 7, 14, 15])), 2), B(x=[12, 14, 28, 30], o=[4, 8, 10, 20, 24, 26]),
         B(x=[14, 30], o=[2, 6, 10, 12, 18, 22, 26, 28]), B(x=[6, 14, 22, 30], o=[10, 26])],
      H=[(KET_T, 4), B(x=LA([2, 6, 10, 14]))],
      T=[(KET_N, 4)], n=10, w=6),
    F("ladrang (Java)", (30, 46), (0, .05), 16,
      K=[(LAD_G, 4), B(x=LD([32]), o=LD([16]))],
      S=[(B(x=LD([8, 16, 24, 32]), o=LD([6, 7, 14, 15, 22, 23, 30, 31])), 2), B(x=LD([16, 32]), o=LD([4, 8, 12, 20, 24, 28])),
         B(x=LD([7, 8, 15, 16, 23, 24, 31, 32]), o=LD([3, 11, 19, 27])), B(x=LD([12, 16, 28, 30, 32]), o=LD([2, 6, 18, 22]))],
      H=[(LAD_T, 4), B(x=LD([2, 6, 10, 14, 18, 22, 26, 30]))],
      T=[(LAD_N, 4)], n=10, w=6),
    F("srepegan (Java, the shadow play)", (78, 104), (0, .05), 16,
      K=[(SRP_G, 4), B(x=LA([8, 16]))],
      S=[(B(x=LA([4, 8, 12, 16]), o=LA(range(1, 17, 2))), 2), B(x=[2, 6, 10, 14, 18, 22, 26, 30], o=[4, 12, 20, 28]),
         B(x=[6, 7, 14, 15, 22, 23, 30], o=[2, 10, 18, 26]), B(x=[14, 28, 29, 30], o=[2, 4, 6, 10, 18, 20, 22, 26])],
      H=[(SRP_T, 3), LAN_T],
      T=[(SRP_N, 4)], n=10, w=5),
    F("sampak (Java, the battles)", (92, 124), (0, .05), 16,
      K=[(SMP_G, 4), L(16, x=[6, 14])],
      S=[(L(16, x=[0, 2, 4, 6, 8, 10, 12, 14], o=[1, 3, 5, 7, 9, 11, 13, 15]), 2), L(16, x=[2, 6, 10, 12, 13, 14]),
         L(16, x=[0, 3, 6, 8, 11, 14], o=[1, 4, 9, 12]), L(16, x=[4, 6, 12, 14], o=range(0, 16, 2))],
      H=[(SMP_P, 3), L(16, x=range(1, 16, 2))],
      T=[(SMP_N, 4), L(16, x=range(0, 16, 2), o=range(1, 16, 2))], n=10, w=5),
    F("kendhang ciblon (Java, the dance drum)", (66, 88), (0, .1), 16,
      K=[(LAN_G, 4), B(x=LA([16]), o=LA([8]))],
      S=[(B(x=[3, 4, 8, 11, 12, 19, 20, 24, 27, 28, 30], o=[1, 6, 9, 14, 17, 22, 25]), 2),
         B(x=[2, 4, 7, 8, 10, 12, 18, 20, 23, 24, 26, 28, 30], o=[5, 13, 21, 29]),
         B(x=[0, 3, 6, 8, 12, 16, 19, 22, 24, 28, 29, 30], o=[2, 10, 14, 18, 26]),
         B(x=[4, 6, 7, 12, 14, 15, 20, 22, 23, 28, 30], o=[0, 2, 10, 16, 18, 26])],
      H=[(LAN_T, 3), LAN_T2],
      T=[(LAN_N, 4)], n=10, w=5),

    # ======================== Bali ========================
    F("gong kebyar (Bali)", (112, 140), (0, .05), 16,
      K=[(B(x=[30], o=[14]), 4), B(x=[14, 30])],
      S=[(B(x=[0, 3, 6, 8, 11, 14, 16, 19, 22, 24, 27, 30], o=[2, 10, 18, 26]), 2),
         B(x=[2, 4, 7, 10, 12, 15, 18, 20, 23, 26, 28, 30]), B(x=[0, 6, 8, 14, 16, 22, 24, 30], o=range(1, 32, 2))],
      H=[(B(x=range(0, 32, 4), o=range(2, 32, 4)), 3), B(x=range(0, 32, 2))],
      T=[(B(x=[0, 1, 3, 4, 6, 8, 9, 11, 12, 14, 16, 17, 19, 20, 22, 24, 25, 27, 28, 30]), 3),
         B(x=[1, 2, 4, 5, 7, 9, 10, 12, 13, 15, 17, 18, 20, 21, 23, 25, 26, 28, 29, 31]), B(x=range(32))], n=10, w=7),
    F("baleganjur (Bali, the procession)", (120, 150), (0, .05), 16,
      K=[(L(16, x=[14], o=[6]), 4), L(16, x=[6, 14])],
      S=[(L(16, x=[0, 3, 6, 8, 11, 14], o=[2, 10]), 2), L(16, x=[2, 4, 7, 10, 12, 15]), L(16, x=[0, 4, 6, 8, 12, 14], o=range(1, 16, 2))],
      H=[(L(16, x=range(0, 16, 4), o=range(2, 16, 4)), 3), L(16, x=range(0, 16, 2))],
      T=[("x.xx.xx.x.xx.xx.", 3), ".xx.xx.x.xx.xx.x", "xx.xx.x.xx.xx.x.", "x.xxx.xxx.xxx.xx"], n=10, w=6),
    F("legong and semar pegulingan (Bali)", (96, 120), (0, .05), 16,
      K=[(B(x=[30], o=[14]), 4), B(x=[30])],
      S=[(B(x=[6, 14, 22, 28, 30], o=[2, 4, 10, 12, 18, 20, 26]), 2), B(x=[3, 8, 11, 16, 19, 24, 27, 30], o=[0, 6, 14, 22]),
         B(x=[14, 30], o=range(0, 32, 4))],
      H=[(B(x=range(0, 32, 4), o=range(2, 32, 4)), 3), B(x=range(0, 32, 4))],
      T=[(B(x=[0, 2, 3, 5, 6, 8, 10, 11, 13, 14, 16, 18, 19, 21, 22, 24, 26, 27, 29, 30]), 3),
         B(x=[1, 4, 7, 9, 12, 15, 17, 20, 23, 25, 28, 31]), B(x=range(0, 32, 2), o=range(1, 32, 2))], n=10, w=5),
    F("kecak (Bali, the cak's interlocking voices)", (104, 132), (0, .05), 16,
      K=[("x...x...x...x...", 4), "x.......x.......", "x...x...x...x..x"],
      S=[("x..x..x..x..x..x", 3), ".x..x..x..x..x..", "x..x..x...x..x.."],
      H=[(".x.x.x.x.x.x.x.x", 3), "..x...x...x...x.", ".xx.xx.x.xx.xx.x"],
      T=[("x....x....x....x|....x....x....x.", 2), "..x..x..x..x..x.", "x.x..x.x..x.x..x", ".x...x...x...x.."], n=12, w=6),
    F("gender wayang (Bali, the shadow play)", (100, 126), (0, .05), 16,
      K=[(L(16, x=[14]), 3), L(16, x=[6, 14])],
      S=[(L(16, o=[0, 4, 8, 12], x=[6, 14]), 3), L(16, x=[2, 6, 10, 14])],
      H=[("x.x.x.x.x.x.x.x.", 3), "x...x...x...x..."],
      T=[("xx.xx.x.xx.xx.x.", 3), ".xx.xx.xx.x.xx.x", "x.xxx.x.x.xxx.x.", "xxxxxxxxxxxxxxxx"], n=10, w=4),

    # ======================== Sunda ========================
    F("degung (Sunda)", (60, 80), (0, .05), 16,
      K=[(B(x=[30]), 4), B(x=[30], o=[14])],
      S=[(B(x=[6, 14, 22, 30], o=[2, 10, 18, 26]), 2), B(x=[12, 14, 28, 30], o=[4, 8, 20, 24]), B(x=[14, 30], o=range(2, 32, 4))],
      H=[(B(x=range(0, 32, 4)), 3), B(x=range(0, 32, 4), o=range(2, 32, 4))],
      T=[(B(x=[6, 14, 22, 30], o=[10, 26]), 4), B(x=[14, 30], o=[6, 22])], n=9, w=5),
    F("jaipongan (Sunda)", (100, 124), (0, .1), 16,
      K=[(L(16, x=[14]), 3), L(16, x=[6, 14]), L(16, x=[0, 14])],
      S=[("x..x.x..x.x..x..", 3), "x..x..x.x.xx.x..", "..xx.x..x..x.xx.", "x.x..xx..x.x.x.x", "x..x.x.xx..x.x.."],
      H=[(L(16, x=range(0, 16, 4)), 3), L(16, x=range(0, 16, 2))],
      T=[(L(16, x=[6, 14], o=[2, 10]), 3), L(16, x=[14], o=[6]), L(16, x=range(2, 16, 4))], n=12, w=6),
]


def E(name, bpm, sw, lev, K, S, H, T=None, w=1.5, fam="gamelan (written)"):
    return dict(genre=GA, fam=fam, name=name, bpm=bpm, sw=sw, lev=lev, K=K, S=S, H=H, T=T, w=w)


ENTRIES = [
    E("lancaran, the bare structure", (66, 80), (0, .03), 16, LAN_G, B(), LAN_T, LAN_N, w=2),
    E("ketawang, the bare structure", (54, 66), (0, .03), 16, KET_G, B(), KET_T, KET_N, w=2),
    E("ladrang, the bare structure", (32, 42), (0, .03), 16, LAD_G, B(), LAD_T, LAD_N, w=2),
    E("lancaran in irama lancar, the kendhang driving", (76, 90), (0, .05), 16, LAN_G, B(x=LA([4, 8, 12, 16]), o=LA(range(1, 17))), LAN_T2, LAN_N, w=1.5),
    E("ladrang, the kendhang's lead into the gong", (34, 44), (0, .05), 16, LAD_G, B(x=LD([24, 28, 30, 31, 32]), o=LD([4, 8, 12, 16, 20])), LAD_T, LAD_N, w=1.5),
    E("sampak, the full fury", (112, 128), (0, .03), 16, SMP_G, L(16, x=range(0, 16, 2), o=range(1, 16, 2)), SMP_P, SMP_N, w=1.5),
    E("gong kebyar, the angsel (the sudden accent)", (124, 136), (0, .03), 16, B(x=[30], o=[14]),
      B(x=[0, 3, 6, 8, 11, 14, 16, 19, 22, 24, 26, 27, 28, 30]), B(x=range(0, 32, 4), o=range(2, 32, 4)), B(x=range(32)), w=1.5),
    E("kecak, three against four", (112, 124), (0, .03), 16, "x...x...x...x...", "x..x..x..x..x..x", ".x.x.x.x.x.x.x.x",
      "x....x....x....x|....x....x....x.", w=2),
    E("baleganjur, the ceng-ceng's clash", (132, 144), (0, .03), 16, L(16, x=[14], o=[6]), L(16, x=[0, 3, 6, 8, 11, 14], o=[2, 10]),
      L(16, x=range(0, 16, 4), o=range(2, 16, 4)), "x.xx.xx.x.xx.xx.", w=1.5),
    E("jaipongan, the kendang's swagger", (108, 118), (.05, .12), 16, L(16, x=[14]), "x..x.x..x.x..x..", L(16, x=range(0, 16, 4)),
      L(16, x=[6, 14], o=[2, 10]), w=1.5),
    E("gangsaran, the bare structure", (84, 96), (0, .03), 16, LAN_G, B(), B(x=LA(range(1, 17))), B(x=LA(range(1, 17))), w=1.5),
    E("ketawang in irama dadi, the kendhang doubling", (50, 60), (0, .03), 16, KET_G, B(x=LA([4, 8, 12, 16]), o=range(1, 32, 4)),
      KET_T, KET_N, w=1.5),
    E("lancaran, the bonangs' interlock (imbal)", (70, 84), (0, .03), 16, LAN_G, B(x=LA([4, 8, 12, 16])),
      B(x=range(1, 32, 2), o=range(0, 32, 2)), LAN_N, w=1.5),
    E("gong kebyar, the kotekan's two halves (nyog cag)", (126, 140), (0, .03), 16, B(x=[30], o=[14]), B(x=[0, 8, 16, 24]),
      B(x=range(0, 32, 2), o=range(1, 32, 2)), B(x=range(1, 32, 2)), w=1.5),
    E("ketuk tilu (Sunda), the kendang and the three kettles", (104, 116), (0, .1), 16, L(16, x=[14]), "x..x..x.x..x.x..",
      L(16, x=range(2, 16, 4)), L(16, x=[6, 14]), w=1.5),
    E("degung, a slow gong cycle", (62, 72), (0, .03), 16, B(x=[30]), B(x=[6, 14, 22, 30], o=[2, 10, 18, 26]), B(x=range(0, 32, 4)),
      B(x=[6, 14, 22, 30], o=[10, 26]), w=1.5),
]
