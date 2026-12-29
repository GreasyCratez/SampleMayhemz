"""The 24 factory programs and eight factory memories of Sample Mayhemz: the source of truth. Writes src/sx_bank.h.

    python tools/bank.py

Program 0 is the default. Names are plain words. tools/trims.json (written by tools/level_probe) evens their loudness.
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


def corners(a, b, c, d):
    return dict(corna=str(a), cornb=str(b), cornc=str(c), cornd=str(d))


PROGRAMS = [
    P("Sample Mayhemz"),
    # ---- the six ways of blending ----
    P("Four Way Fade", blend="Fade", bx=50, by=50),
    P("Melt Into Voice", blend="Morph", bx=25, by=75, **corners(3, 4, 1, 2)),
    P("Robot Drummer", blend="Vocode", bx=50, by=80, **corners(1, 3, 5, 4)),
    P("Crumbled Groove", blend="Grains", bx=40, by=60, **corners(6, 3, 8, 4)),
    P("Slice Traders", blend="Slices", bx=50, by=50, **corners(1, 5, 2, 3)),
    P("Band Council", blend="Bands", bx=50, by=50),
    # ---- one finger job ----
    P("Hand On The Platter", pplays="Mangle", fxa="Scratch", x=50, y=55, bx=0, by=100),
    P("Pull The Plug", pplays="Both", fxa="Tape Stop", axesa="X Only", release=20),
    P("Stutter Steps", pplays="Both", fxa="Stutter", blend="Fade"),
    P("Worn Out Disc", pplays="Both", fxa="Vinyl Age", blend="Morph"),
    P("Left In The Car", pplays="Both", fxa="Cassette Age", age=30, blend="Fade"),
    P("Scratched Disc", pplays="Both", fxa="Skip", blend="Fade", **corners(3, 1, 5, 2)),
    P("Held Breath", pplays="Both", fxa="Freeze", tail=45, release=600, blend="Morph"),
    P("Slow Dream", pplays="Both", fxa="Stretch", tail=30, blend="Morph", **corners(4, 6, 3, 8)),
    P("Half Light", pplays="Both", fxa="Half Speed", tail=25),
    P("Talking Backwards", pplays="Both", fxa="Reverse", blend="Vocode", **corners(4, 3, 4, 8)),
    P("Toy Radio", pplays="Both", fxa="Crush", fxb="Vowel", depa=80, depb=70, axesb="Y X"),
    P("Spin It Back", pplays="Both", fxa="Rewind", tail=20, blend="Fade"),
    P("Chop Shop", pplays="Both", fxa="Chop", fxb="DJ Filter", axesb="Y X", blend="Slices"),
    P("Echo Drop", pplays="Both", fxa="Echo Out", tail=50, ttime="3/16"),
    P("Ring Of Grains", pplays="Both", fxa="Ring", depa=60, blend="Grains", tail=35, **corners(6, 4, 3, 8)),
    # ---- the keys play the blend; chaos ----
    P("Play The Blend", play="Keys", blend="Morph", bx=50, by=50, tail=30, **corners(3, 4, 8, 6)),
    P("Mayhem Machine", pplays="Both", chaos=65, fxa="Grain Shift", fxb="Crush", depb=60, blend="Slices", tail=20),
]
MEMORIES = [
    P("1", blend="Morph", bx=0, by=100), P("2", blend="Fade", bx=100, by=100), P("3", blend="Grains", bx=0, by=0),
    P("4", blend="Slices", bx=50, by=50), P("5", fxa="Scratch", pplays="Mangle"), P("6", fxa="Stutter", pplays="Both"),
    P("7", fxa="Vinyl Age", age=45, pplays="Both"), P("8", fxa="Freeze", tail=50, release=800, pplays="Both"),
]


def main():
    assert len({n for n, _ in PROGRAMS}) == len(PROGRAMS) == 24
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
