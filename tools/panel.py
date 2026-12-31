"""The one ordered contract of Sample Mayhemz: parameters (order and ids are permanent once released) and pages.

    python tools/panel.py        writes src/sx_params.h and refreshes plugin.json
"""
import json
import pathlib

VERSION, UID, NAME = "0.2.2", "SMhm", "Sample Mayhemz"
DESCRIPTION = ("A touch pad for your own samples. Put a WAV on each of four corners, layer a second one on top, and slide a finger: they cross-fade, morph, "
               "vocode, scatter into grains and trade slices in time with the song. Twenty one tape, disc and glitch effects, "
               "an age knob, motion recording and eight memories.")
root = pathlib.Path(__file__).resolve().parents[1]

OFFON = ["Off", "On"]
FACTORY = ["Your File", "Dust Beat", "Sub Walk", "Warm Chords", "Ah Oh Voice", "Old Groove", "Glass Bells", "Noise Rise",
           "Perc Loop", "Saw Stab", "Deep Drone"]                                # append only
BLEND = ["Fade", "Morph", "Vocode", "Grains", "Slices", "Bands"]
PADPLAYS = ["Blend", "Mangle", "Both"]
EFFECTS = ["Off", "Scratch", "Shuttle", "Tape Stop", "Rewind", "Stutter", "Slice Repeat", "Skip", "Freeze", "Grain Shift",
           "Stretch", "Half Speed", "Reverse", "Vinyl Age", "Cassette Age", "Crush", "DJ Filter", "Vowel", "Ring", "Gate",
           "Echo Out", "Chop"]
AXES_TEXT = ["", "record place / grip", "speed / tone", "stop time / end", "speed / length", "length / pitch fall",
             "which slice / length", "how often / jump back", "spread / tone", "size / place", "slowness / window",
             "length / speed", "length / mix", "wear / warp", "wear / flutter", "rate / bits", "low - high / resonance",
             "vowel / size", "pitch / depth", "speed / length", "time / repeats", "pattern / cut"]
AXES = ["X Y", "Y X", "X Only", "Y Only"]
FLIP = ["None", "X", "Y", "Both"]
WHEN = ["Pad", "Always", "Never"]
MOTION = ["Off", "Record", "Play"]
MLEN = ["1 Beat", "2 Beats", "1 Bar", "2 Bars", "4 Bars", "8 Bars"]
MSPEED = ["1/4 x", "1/2 x", "1 x", "2 x", "4 x"]
MDIR = ["Forward", "Reverse", "Swing"]
MSTEP = ["Smooth", "1/32", "1/16", "1/8", "1/4"]
TTIME = ["1/16", "1/8 T", "1/8", "3/16", "1/4", "3/8", "1/2"]
MEMS = ["None", "1", "2", "3", "4", "5", "6", "7", "8"]
MODE = ["One Shot", "Loop", "Gate"]
SYNC = ["Off", "Repitch", "Stretch"]
BEATS = ["Auto", "1", "2", "4", "8", "16", "32"]
CHOKE = ["Off", "1", "2", "3", "4"]
SLOTS = [str(n) for n in range(1, 9)]
CUES = ["Eighths", "Hits"]
PLAY = ["Pads", "Keys"]
KEEP = ["Off", "My Files", "All Slots"]

params = []     # (id, name, default, lo, hi, unit, kind, choices, decimals)


def add(id, name, val, lo=0, hi=100, unit="%", kind="float", choices=None, dec=0):
    params.append((id, name, val, lo, hi, unit, kind, choices, dec))


def choice(id, name, opts, index=0):
    add(id, name, index, 0, len(opts) - 1, "", "choice", opts)


add("volume", "Volume", 0, -40, 6, "dB", dec=1)          # parameter 0: the MPC nudges it on every load
choice("blend", "Blend Mode", BLEND, 1)
add("bx", "Blend X", 0, dec=1)
add("by", "Blend Y", 100, dec=1)                          # up: corner A is top left
choice("pplays", "Pad Plays", PADPLAYS, 0)
add("x", "Mangle X", 50, dec=1)
add("y", "Mangle Y", 50, dec=1)
for s, e in (("a", 16), ("b", 0)):
    S = s.upper()
    choice("fx" + s, "Effect " + S, EFFECTS, e)
    add("dep" + s, "Depth " + S, 100)
    choice("axes" + s, "Axes " + S, AXES)
    choice("flip" + s, "Flip " + S, FLIP)
    choice("when" + s, "When " + S, WHEN)
add("rise", "Rise", 8, 1, 2000, "ms", "log")
add("release", "Release", 40, 5, 4000, "ms", "log")
add("glide", "Glide", 40, 1, 2000, "ms", "log")
add("tail", "Tail", 0)
choice("ttime", "Tail Time", TTIME, 3)
add("ttone", "Tail Tone", 60)
add("twide", "Tail Wide", 50)
choice("hold", "Hold", OFFON)
choice("motion", "Motion", MOTION)
choice("mlen", "Motion Length", MLEN, 2)
choice("mspeed", "Motion Speed", MSPEED, 2)
choice("mdir", "Direction", MDIR)
choice("mstep", "Motion Steps", MSTEP)
choice("write", "Write", OFFON)
add("age", "Age", 0)
add("wow", "Age Wow", 50)
add("noise", "Age Noise", 50)
add("chaos", "Chaos", 0)
for k, s in enumerate("abcd"):
    choice("corn" + s, "Corner " + s.upper(), SLOTS, k)
choice("pmove", "Pads Move", OFFON, 1)
choice("tstart", "Touch Starts", OFFON, 1)
choice("cues", "Cues", CUES, 0)
choice("play", "Play", PLAY, 0)
choice("keep", "Keep", KEEP, 1)
add("trim", "Out Trim", 0, -12, 12, "dB", dec=1)
SLOT0 = len(params)
SLOTP = ["src", "mode", "sync", "beats", "start", "end", "tune", "level", "pan", "rev", "choke"]
SRC_DEF = [1, 2, 3, 4, 8, 6, 7, 10]                       # eight factory sounds
for n in range(1, 9):
    choice("src%d" % n, "Source %d" % n, FACTORY, SRC_DEF[n - 1])
    choice("mode%d" % n, "Mode %d" % n, MODE, 1 if n <= 4 else (1 if n in (5,) else 0))
    choice("sync%d" % n, "Sync %d" % n, SYNC, 2)
    choice("beats%d" % n, "Beats %d" % n, BEATS, 0)
    add("start%d" % n, "Start %d" % n, 0, dec=1)
    add("end%d" % n, "End %d" % n, 100, dec=1)
    add("tune%d" % n, "Tune %d" % n, 0, -24, 24, "st", "int")
    add("level%d" % n, "Level %d" % n, 80)
    add("pan%d" % n, "Pan %d" % n, 0, -100, 100, "")
    choice("rev%d" % n, "Reverse %d" % n, OFFON)
    choice("choke%d" % n, "Choke %d" % n, CHOKE)
NSLOT = len(SLOTP)
SOUND = len(params)

# ---- not saved as sound, not automatable: keys, the finger, lights, pictures and texts ----
GRID = 8
COLS = 48
BLINES = 7
choice("mem", "Memory", MEMS)
for n in ("brup", "brdown", "bropen", "brback"):
    choice(n, "Browse " + n[2:].title(), OFFON)
choice("brload", "Load To", ["None"] + SLOTS)             # a Load key writes its slot number
for k in range(1, BLINES + 1):
    choice("brpk%d" % k, "Browse Pick %d" % k, OFFON)
add("tx", "Touch X", 0, 0, 1, "", dec=3)                  # 0 when the finger lifts
add("ty", "Touch Y", 0, 0, 1, "", dec=3)
LIVE0 = len(params)
for k in (1, 2, 3):
    add("l%dx" % k, "Light %d X" % k, 0.5, 0, 1, "", dec=3)
    add("l%dy" % k, "Light %d Y" % k, 0.5, 0, 1, "", dec=3)
choice("lit", "Lit", OFFON)
choice("memlit", "Memory Lit", MEMS)
for s in "abcd":
    add("glow" + s, "Glow " + s.upper(), 0, 0, 1, "", dec=3)
add("head", "Playhead", 0, 0, COLS, "", "int")            # 0 = not playing
for k in range(COLS):
    add("w%02d" % k, "Wave %02d" % k, 0, 0, 15, "", "int")
for k in range(1, BLINES + 1):
    add("bline%d" % k, "Browse Line %d" % k, 0, 0, 1, "", "int")
add("bpath", "Browse Path", 0, 0, 1, "", "int")
add("status", "Status", 0, 0, 1, "", "int")
for s in "abcd":
    add("cname" + s, "Name " + s.upper(), 0, 0, 1, "", "int")
add("wname", "Wave Name", 0, 0, 1, "", "int")
for n in range(1, 9):
    add("sname%d" % n, "Sample %d" % n, 0, 0, 1, "", "int")
    add("sinfo%d" % n, "Info %d" % n, 0, 0, 1, "", "int")
# ---- since 0.2.0, behind everything else because the order is permanent ----
for s in "abcd":
    choice("layer" + s, "Layer " + s.upper(), ["Off"] + SLOTS)      # sound: a second slot on that corner
LAYERS = list(range(len(params) - 4, len(params)))
for s in "abcd":
    add("lname" + s, "Layer Name " + s.upper(), 0, 0, 1, "", "int")

# ---- 0.2.2: a file of the Banks folder on a knob, for hosts without a touch screen (0 = none), and the slot it goes into ----
add("bank", "Bank", 0, 0, 99, "", "int")
choice("bankslot", "Bank Slot", SLOTS)

ID = {p[0]: i for i, p in enumerate(params)}
assert len(ID) == len(params) and len({p[1] for p in params}) == len(params)
I = lambda *k: [ID[a] for a in k]

# page -> [(caption, [ids])]; every page is vertical Q-Link columns
pages = {
    "PAD": [("LEFT", I("age", "tail", "hold")), ("RIGHT", I("volume", "motion", "pplays", "write")),
            ("TOUCH", I("bx", "by", "x", "y")), ("SOUND", I("blend", "fxa", "fxb", "chaos"))],
    "CORNERS": [("CORNERS", I("corna", "cornb", "cornc", "cornd")), ("LAYERS", I("layera", "layerb", "layerc", "layerd")), ("THE PAD", I("blend", "pmove", "tstart", "cues")),
                ("PLAYING", I("play", "keep", "glide", "trim"))],
    "MANGLE": [("EFFECT A", I("fxa", "depa", "axesa", "flipa")), ("EFFECT B", I("fxb", "depb", "axesb", "flipb")),
               ("FINGER", I("whena", "whenb", "rise", "release"))],
    "MOTION": [("MOTION", I("mlen", "mspeed", "mdir", "mstep")), ("TAIL", I("ttime", "ttone", "twide", "tail"))],
    "MIX": [("SLOTS 1-4", I("level1", "level2", "level3", "level4")), ("SLOTS 5-8", I("level5", "level6", "level7", "level8")),
            ("AGE", I("age", "wow", "noise", "chaos")), ("OUT", I("volume", "trim"))],
}
for n in range(1, 9):
    pages["SLOT%d" % n] = [("SOUND", I("src%d" % n, "mode%d" % n, "sync%d" % n, "beats%d" % n)),
                           ("CUT", I("start%d" % n, "end%d" % n, "tune%d" % n, "level%d" % n)),
                           ("MORE", I("pan%d" % n, "rev%d" % n, "choke%d" % n))]
# (page, function key, sub page)
TABS = [("PAD", 0, 0)] + [("SLOT%d" % n, 1, n - 1) for n in range(1, 9)] + [("CORNERS", 2, 0), ("MANGLE", 3, 0), ("MOTION", 4, 0), ("MIX", 5, 0)]
TABNAME = {"PAD": "PAD", "CORNERS": "CORNERS", "MANGLE": "MANGLE", "MOTION": "MOTION", "MIX": "MIX"}
TABNAME.update({"SLOT%d" % n: ("SAMPLES" if n == 1 else "SLOT %d" % n) for n in range(1, 9)})


def generate():
    p = {"name": NAME, "manufacturer": "GreasyCratez", "author": "GreasyCratez", "version": VERSION, "sdk-version": "1.2", "format": "vst2",
         "kind": "instrument", "uid": UID, "numInputs": 0, "numOutputs": 2, "category": "Synth",
         "file32": "VST/sample-mayhemz-arm32.so", "file64": "VST/sample-mayhemz-arm64.so",
         "description": DESCRIPTION, "url": "https://greasy.wtf/cratez", "license": "MIT"}
    (root / "plugin.json").write_text(json.dumps(p, indent=2) + "\n")
    cid = lambda a: "k" + a
    src = ["// Written by tools/panel.py: do not edit. The order and the ids are permanent once released.", "#pragma once",
           '#include "mpc_plugin.h"', "namespace sx {", "enum Param { " + ", ".join(cid(a[0]) for a in params) + ", Count };",
           "constexpr int kSound = %d, kSlot0 = %d, NSLOT = %d, kLive0 = %d, GRID = %d, COLS = %d, BLINES = %d;" % (SOUND, SLOT0, NSLOT, LIVE0, GRID, COLS, BLINES),
           "enum SlotP { " + ", ".join("s_" + s for s in SLOTP) + " };",
           "enum Fx { " + ", ".join("f" + e.replace(" ", "") for e in EFFECTS) + ", FxCount };",
           "enum Blend { " + ", ".join("b" + e for e in BLEND) + " };",
           "constexpr int kFactory = %d;" % (len(FACTORY) - 1),
           "inline const char* const kFactoryNames[] = {" + ",".join(json.dumps(n) for n in FACTORY[1:]) + "};",
           "inline mpc::Param descriptor(int i) {", "    static const mpc::Param all[] = {"]
    for i, (id, name, v, lo, hi, u, k, c, dec) in enumerate(params):
        a = '%s,%s,%s,""' % (lo, hi, v)
        if k in ("float", "log"):
            a += ",%d" % dec
        if k == "choice":
            a = "{" + ",".join(json.dumps(t) for t in c) + "}," + str(v)
        src.append('        mpc::%sParam("%s","%s",%s),' % (k, id, name, a))
    src += ["    };", "    return i >= 0 && i < Count ? all[i] : mpc::Param();", "}",
            "inline const char* const kUnit[] = {" + ",".join('"%s"' % p[5] for p in params) + "};", "}"]
    (root / "src/sx_params.h").write_text("\n".join(src) + "\n")
    print("panel: %d parameters (%d sound), %d tabs" % (len(params), SOUND, len(TABS)))


if __name__ == "__main__":
    generate()
