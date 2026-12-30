"""The 24 factory programs and eight factory memories of Sample Mayhemz: the source of truth. Writes src/sx_bank.h.

    python tools/bank.py

Program 0 is the default. Names are plain words. tools/trims.json (written by tools/level.py) evens their loudness.
"""
import json
import pathlib
import panel
root = pathlib.Path(__file__).resolve().parents[1]


def P(prog, /, **kw):
    out = {}
    for k, x in kw.items():
        p = panel.params[panel.ID[k]]
        if isinstance(x, str):
            assert x in p[7], (prog, k, x); x = p[7].index(x)
        assert p[3] <= x <= p[4], (prog, k, x); out[k] = x
    assert len(prog) <= 24, prog
    return prog, out


SHORT = {"beat": "Dust Beat", "sub": "Sub Walk", "chords": "Warm Chords", "voice": "Ah Oh Voice", "groove": "Old Groove",
         "bells": "Glass Bells", "rise": "Noise Rise", "perc": "Perc Loop", "stab": "Saw Stab", "drone": "Deep Drone"}


def sounds(a, b, c, d):
    """The preset's own sounds. The corners A-D are always slots 1-4, so pads 1-4 play what the pad blends (never move the
    corners to other slots in a preset: the pads would play something else). Slots 5-8 get sounds the corners do not use."""
    four = [SHORT[k] for k in (a, b, c, d)]
    rest = [SHORT[k] for k in ("perc", "beat", "bells", "rise", "drone", "stab", "voice", "chords", "sub", "groove") if SHORT[k] not in four]
    loops = [k for k in rest if k in ("Perc Loop", "Dust Beat", "Old Groove", "Sub Walk")]      # slot 5 loops, 6-8 play once
    five = (loops or rest)[0]
    rest.remove(five)
    return {"src%d" % (k + 1): x for k, x in enumerate(four + [five] + rest[:3])}


PROGRAMS = [
    P("Sample Mayhemz"),
    # ---- the six ways of blending ----
    P("Four Way Fade", blend="Fade", bx=50, by=50, **sounds("groove", "bells", "drone", "perc")),
    P("Melt Into Voice", blend="Morph", bx=25, by=75, **sounds("sub", "voice", "chords", "stab")),
    P("Robot Drummer", blend="Vocode", bx=50, by=80, **sounds("perc", "stab", "beat", "voice")),
    P("Crumbled Groove", blend="Grains", bx=40, by=60, **sounds("perc", "bells", "voice", "drone")),
    P("Slice Traders", blend="Slices", bx=50, by=50, **sounds("beat", "perc", "stab", "sub")),
    P("Band Council", blend="Bands", bx=50, by=50, **sounds("perc", "sub", "stab", "bells")),
    # ---- one finger job ----
    P("Hand On The Platter", pplays="Mangle", fxa="Scratch", x=50, y=55, bx=0, by=100, **sounds("groove", "beat", "voice", "stab")),
    P("Pull The Plug", pplays="Both", fxa="Tape Stop", axesa="X Only", release=20, **sounds("beat", "sub", "stab", "bells")),
    P("Stutter Steps", pplays="Both", fxa="Stutter", blend="Fade", **sounds("perc", "beat", "bells", "stab")),
    P("Worn Out Disc", pplays="Both", fxa="Vinyl Age", blend="Morph", **sounds("groove", "sub", "voice", "perc")),
    P("Left In The Car", pplays="Both", fxa="Cassette Age", age=30, blend="Fade", **sounds("chords", "beat", "sub", "bells")),
    P("Scratched Disc", pplays="Both", fxa="Skip", blend="Fade", **sounds("stab", "groove", "perc", "sub")),
    P("Held Breath", pplays="Both", fxa="Freeze", tail=45, release=600, blend="Morph", **sounds("voice", "drone", "bells", "sub")),
    P("Slow Dream", pplays="Both", fxa="Stretch", tail=30, blend="Morph", **sounds("bells", "chords", "voice", "drone")),
    P("Half Light", pplays="Both", fxa="Half Speed", tail=25, **sounds("drone", "groove", "bells", "voice")),
    P("Talking Backwards", pplays="Both", fxa="Reverse", blend="Vocode", **sounds("voice", "stab", "chords", "perc")),
    P("Toy Radio", pplays="Both", fxa="Crush", fxb="Vowel", depa=80, depb=70, axesb="Y X", **sounds("stab", "perc", "voice", "sub")),
    P("Spin It Back", pplays="Both", fxa="Rewind", tail=20, blend="Fade", **sounds("beat", "chords", "sub", "perc")),
    P("Chop Shop", pplays="Both", fxa="Chop", fxb="DJ Filter", axesb="Y X", blend="Slices", **sounds("perc", "groove", "bells", "stab")),
    P("Echo Drop", pplays="Both", fxa="Echo Out", tail=50, ttime="3/16", **sounds("voice", "beat", "stab", "bells")),
    P("Ring Of Grains", pplays="Both", fxa="Ring", depa=60, blend="Grains", tail=35, **sounds("drone", "voice", "bells", "rise")),
    # ---- the keys play the blend; chaos ----
    P("Play The Blend", play="Keys", blend="Morph", bx=50, by=50, tail=30, **sounds("stab", "voice", "drone", "chords")),
    P("Mayhem Machine", pplays="Both", chaos=65, fxa="Grain Shift", fxb="Crush", depb=60, blend="Slices", tail=20, **sounds("rise", "beat", "stab", "groove")),
]
MEMORIES = [
    P("1", blend="Morph", bx=0, by=100), P("2", blend="Fade", bx=100, by=100), P("3", blend="Grains", bx=0, by=0),
    P("4", blend="Slices", bx=50, by=50), P("5", fxa="Scratch", pplays="Mangle"), P("6", fxa="Stutter", pplays="Both"),
    P("7", fxa="Vinyl Age", age=45, pplays="Both"), P("8", fxa="Freeze", tail=50, release=800, pplays="Both"),
]


def main():
    assert len({n for n, _ in PROGRAMS}) == len(PROGRAMS) == 24
    fours = [frozenset(v.get("src%d" % k, k) for k in range(1, 5)) for _, v in PROGRAMS]
    assert len(set(fours)) == len(fours), "two presets share their four sounds"
    trims = root / "tools/trims.json"
    if trims.exists():
        t = json.loads(trims.read_text())
        for n, v in PROGRAMS:
            if t.get(n):
                v["trim"] = max(-12, min(12, round(t[n], 1)))
    most = max(len(v) for _, v in PROGRAMS + MEMORIES)
    out = ["// Written by tools/bank.py: do not edit.", "#pragma once", '#include "sx_params.h"', "namespace sx {",
           "struct BankValue { int id; float value; };",
           "struct BankProgram { const char* name; int count; BankValue values[%d]; };" % most]
    for title, bank in (("factoryBank", PROGRAMS), ("factoryMemory", MEMORIES)):
        out.append("static const BankProgram %s[] = {" % title)
        out += ['    {"%s", %d, {%s}},' % (n, len(v), ", ".join("{k%s, %g}" % q for q in v.items())) for n, v in bank] + ["};"]
    (root / "src/sx_bank.h").write_text("\n".join(out + ["}"]) + "\n")
    print("bank: %d programs, %d memories" % (len(PROGRAMS), len(MEMORIES)))


if __name__ == "__main__":
    main()
