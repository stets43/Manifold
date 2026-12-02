# SPDX-License-Identifier: MPL-2.0
"""Train the pattern rolls from the corpus (corpus.py): writes dsp/patterns.c.

  1. The library: every distinct line of each role (kick, snare, hat, fourth part) in the corpus, as a hit mask and a
     ghost mask over 16 or 32 steps (a two-bar line whose bars are the same is one bar). Each role's lines are ordered
     from sparse to busy, and within the same busyness each next to the most similar (Hamming distance over two bars):
     a pattern's neighbours are its variations, so a knob or a modulation on it moves to a busier or sparser
     relative, never a random jump.
  2. The entries: each corpus entry as indices into the library, with its genre, tempo, swing and weight. The roll
     (params.c) walks them as a decision tree: an entry by weight, then for each role either that entry's line or one
     from an entry whose earlier choices are near the ones made (a kernel over the Hamming distances: the
     conditional distributions the corpus implies, smoothed so new combinations that keep its rules appear).

Run: python3 tools/patterns/train.py   (from the repository's root)
"""
import os, sys
sys.path.insert(0, os.path.dirname(__file__))
from corpus import CORPUS

ROLES = ["K", "S", "H", "T"]
GENRES = ["house", "breakbeat", "dnb", "hiphop", "funk", "latin", "indie",
          "dub", "afrobeat", "gamelan", "iqa"]   # (the engine's PG_*: the same order; 1.0.11 the last four)

def parse(line):
    """a line: one bar of 16 steps or two (16|16); or (1.0.11) a cycle of its own length, 2..32 steps and not 16 or 32,
    written without bars (an iqa's 9/8 as its 18 16ths): it loops at its length, its kit with it"""
    if "|" not in line and len(line) != 16:
        assert 2 <= len(line) <= 32 and len(line) != 32 and set(line) <= set("xo."), line
        hit = sum(1 << i for i, c in enumerate(line) if c in "xo")
        ghost = sum(1 << i for i, c in enumerate(line) if c == "o")
        return (hit, ghost, len(line))
    bars = line.split("|")
    for b in bars:
        assert len(b) == 16 and set(b) <= set("xo."), line
    if len(bars) == 2 and bars[0] == bars[1]:
        bars = bars[:1]
    s = "".join(bars)
    hit = sum(1 << i for i, c in enumerate(s) if c in "xo")
    ghost = sum(1 << i for i, c in enumerate(s) if c == "o")
    return (hit, ghost, len(s))

def meter(p):
    """a line's meter: 0 the 4/4 ones (16 or 32 steps, which loop together), else its own length"""
    return 0 if p[2] in (16, 32) else p[2]

def emeter(e):
    ms = {meter(parse(e[r])) for r in ROLES if e[r] is not None and e[r].replace("|", "").strip(".")}
    return ms.pop() if ms else 0

def two_bars(p):
    hit, ghost, n = p
    if n == 16:
        hit |= hit << 16; ghost |= ghost << 16
    return hit, ghost

def dist(a, b):
    ha, ga = two_bars(a); hb, gb = two_bars(b)
    return bin(ha ^ hb).count("1") + .5 * bin(ga ^ gb).count("1")

def busy(p):
    hit, ghost, n = two_bars(p) + (p[2],)
    per = 2.0 if n in (16, 32) else n / 16.0             # (hits a 16-step bar's worth)
    return (bin(hit & ~ghost).count("1") + .4 * bin(ghost).count("1")) / per

def order(lines):
    """by meter (the 4/4 lines first, then each other length's: a line's neighbours, which fills, the knobs and the
    matrix move to, keep its meter), then sparse to busy; within a step of busyness (0.5 hits a bar), a chain of
    nearest neighbours"""
    lines = sorted(set(lines), key=lambda p: (meter(p), busy(p), p))
    out = []
    buckets = {}
    for p in lines:
        buckets.setdefault((meter(p), round(busy(p) * 2) / 2), []).append(p)
    for b in sorted(buckets):
        left = buckets[b][:]
        cur = min(left, key=lambda p: dist(p, out[-1])) if out else left[0]
        while left:
            left.remove(cur); out.append(cur)
            if left:
                cur = min(left, key=lambda p: (dist(p, cur), p))
    return out

def main():
    from lib_v107 import LIB_V107
    from lib_v108 import LIB_V108
    lib = {}
    for ri, r in enumerate(ROLES):
        lines = [parse(e[r]) for e in CORPUS if e[r] is not None and e[r].replace("|", "").strip(".")]
        lines += [tuple(p) for p in LIB_V107[ri]] + [tuple(p) for p in LIB_V108[ri]]   # (every line a saved patch may hold)
        lib[r] = order(lines)
    entries = []
    for e in sorted(CORPUS, key=lambda e: GENRES.index(e["genre"])):   # (stable: by genre, each in corpus order)
        ms = {meter(parse(e[r])) for r in ROLES if e[r] is not None and e[r].replace("|", "").strip(".")}
        assert len(ms) <= 1, ("an entry's lines in more than one meter", e["name"])   # (1.0.11: its kit loops together)
        assert not (ms - {0}) or all(e[r] is not None and e[r].replace("|", "").strip(".") for r in ROLES), \
            ("an odd-meter entry leaves a part to the 4/4 stream", e["name"])
        idx = []
        for r in ROLES:
            if e[r] is None or not e[r].replace("|", "").strip("."):
                idx.append(0)                       # linear (an empty line: the drum left to the stream)
            else:
                idx.append(lib[r].index(parse(e[r])) + 1)
        entries.append((GENRES.index(e["genre"]), idx, e))
    fams = sorted({e["fam"] for _, _, e in entries if e.get("fam")})   # (1.0.8) each family an id, 1..; a hand-written entry 0
    root = os.path.join(os.path.dirname(__file__), "..", "..")
    out = []
    w = out.append
    w("/* SPDX-License-Identifier: MPL-2.0 */")
    w("/* GENERATED by tools/patterns/train.py from tools/patterns/corpus.py and families.py: do not edit. The pattern")
    w(" * library (each role's lines, sparse to busy, neighbours alike), the corpus entries the rolls walk (params.c), by")
    w(" * genre, each genre's lines of each role, and the 1.0.5..1.0.7 and 1.0.8..1.0.10 libraries' lines in this one (old")
    w(" * patches). */")
    w('#include "synth.h"')
    w("")
    off = 0
    offs = []
    w("const PatLine PAT_LIB[] = {")
    for r in ROLES:
        offs.append(off)
        w(f"    /* {r}: {len(lib[r])} lines */")
        for p in lib[r]:
            hit, ghost, n = p
            vis = "".join("o" if ghost >> i & 1 else "x" if hit >> i & 1 else "." for i in range(n))
            w(f"    {{0x{hit:08X}u, 0x{ghost:08X}u, {n}}},   /* {vis[:16]}{' ' + vis[16:] if n == 32 else ''} */")
        off += len(lib[r])
    w("};")
    w(f"const uint16_t PAT_OFF[NUM_DRUMS] = {{{', '.join(map(str, offs))}}};")
    w(f"const uint16_t PAT_CNT[NUM_DRUMS] = {{{', '.join(str(len(lib[r])) for r in ROLES)}}};")
    # (1.0.11) each role's meters (4/4 first, then each other length): the last line of each block, 1-based, padded
    MBN = 12
    mb = []
    for r in ROLES:
        ends = [i + 1 for i, p in enumerate(lib[r]) if i + 1 == len(lib[r]) or meter(lib[r][i + 1]) != meter(p)]
        assert len(ends) <= MBN, (r, len(ends))
        mb += ends + [len(lib[r])] * (MBN - len(ends))
    w(f"const uint16_t PAT_MB[NUM_DRUMS * PAT_MBN] = {{{', '.join(map(str, mb))}}};   /* each role's meters' blocks: their last lines */")
    w("")
    w("/* the entries, by genre (" + ", ".join(f"{i} {g}" for i, g in enumerate(GENRES)) + "): each role's line (1-based;")
    w(" * 0 linear), BPM low and high, swing low and high (hundredths), the swing's level (8 or 16), weight (tenths), its")
    w(" * family (an era or sub-style, 1..; 0 a hand-written entry, a family of its own) */")
    w("const PatEntry PAT_ENT[] = {")
    for g, idx, e in entries:
        wt = max(1, int(round(e['w'] * 10)))
        w(f"    {{{g}, {{{', '.join(map(str, idx))}}}, {e['bpm'][0]}, {e['bpm'][1]}, {int(round(e['sw'][0] * 100))}, "
          f"{int(round(e['sw'][1] * 100))}, {e['lev']}, {wt}, {fams.index(e['fam']) + 1 if e.get('fam') else 0}, {emeter(e)}}},   /* {e['name']} */")
    w("};")
    w(f"const int PAT_NENT = {len(entries)};")
    goff = [0]
    for i in range(len(GENRES)):
        goff.append(goff[-1] + sum(1 for x in entries if x[0] == i))
    w(f"const uint16_t PAT_GOFF[NUM_PG + 1] = {{{', '.join(map(str, goff))}}};   /* each genre's entries: [g] .. [g + 1] */")
    # each genre's lines of each role (a close variation stays in its genre's corpus)
    use, uoff = [], [0]
    for gi in range(len(GENRES)):
        for ri in range(len(ROLES)):
            ls = sorted({idx[ri] for g, idx, _ in entries if g == gi and idx[ri]})
            use += ls
            uoff.append(len(use))
    w(f"const uint16_t PAT_USE[] = {{{', '.join(map(str, use))}}};")
    w(f"const uint16_t PAT_UOFF[NUM_PG * NUM_DRUMS + 1] = {{{', '.join(map(str, uoff))}}};   /* genre g, role d: [g * 4 + d] .. +1 */")
    # the old library's lines here (a patch saved by 1.0.5..1.0.7): each its new index, 1-based (0 never: every old line is kept)
    v107, voff = [], []
    for ri, r in enumerate(ROLES):
        voff.append(len(v107))
        for (h, gh, n) in LIB_V107[ri]:
            p = (h, gh, n)
            assert p in lib[r], ("a 1.0.7 line is gone", r, hex(h))
            v107.append(lib[r].index(p) + 1)
    w(f"const uint16_t PAT_V107[] = {{{', '.join(map(str, v107))}}};")
    w(f"const uint8_t PAT_V107_OFF[NUM_DRUMS] = {{{', '.join(map(str, voff))}}}, "
      f"PAT_V107_CNT[NUM_DRUMS] = {{{', '.join(str(len(LIB_V107[i])) for i in range(4))}}};")
    # (1.0.11) and 1.0.8 .. 1.0.10's library (a patch saved by those): the same
    v108, voff8 = [], []
    for ri, r in enumerate(ROLES):
        voff8.append(len(v108))
        for p in LIB_V108[ri]:
            assert tuple(p) in lib[r], ("a 1.0.8 line is gone", r, hex(p[0]))
            v108.append(lib[r].index(tuple(p)) + 1)
    w(f"const uint16_t PAT_V108[] = {{{', '.join(map(str, v108))}}};")
    w(f"const uint16_t PAT_V108_OFF[NUM_DRUMS] = {{{', '.join(map(str, voff8))}}}, "
      f"PAT_V108_CNT[NUM_DRUMS] = {{{', '.join(str(len(LIB_V108[i])) for i in range(4))}}};")
    path = os.path.join(root, "dsp", "patterns.c")
    open(path, "w").write("\n".join(out) + "\n")
    # the parameter table (flash, params.c) takes each role's count from synth.h's PAT_N1..4
    import re
    hp = os.path.join(root, "dsp", "synth.h")
    h = open(hp).read()
    for i, r in enumerate(ROLES):
        h, n = re.subn(rf"^#define PAT_N{i + 1} \d+$", f"#define PAT_N{i + 1} {len(lib[r])}", h, flags=re.M)
        assert n == 1, f"synth.h: no #define PAT_N{i + 1}"
    open(hp, "w").write(h)
    # the report
    print(f"corpus: {len(CORPUS)} entries:", ", ".join(f"{g} {sum(1 for x in entries if x[0] == i)}" for i, g in enumerate(GENRES)))
    for r in ROLES:
        print(f"library {r}: {len(lib[r])} lines (busyness {busy(lib[r][0]):.1f} .. {busy(lib[r][-1]):.1f} hits a bar), "
              f"mean neighbour distance {sum(dist(a, b) for a, b in zip(lib[r], lib[r][1:])) / max(1, len(lib[r]) - 1):.1f}")
    assert len(fams) < 256 and max(len(lib[r]) for r in ROLES) < 65536
    for g in GENRES:                                     # (1.0.11) every genre at least 150 entries
        print(f"  {g}: {sum(1 for x in entries if GENRES[x[0]] == g)} entries")
    print(f"families: {len(fams)}")
    print("wrote", os.path.relpath(path))

if __name__ == "__main__":
    main()
