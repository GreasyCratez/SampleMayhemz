#!/usr/bin/env python3
"""Turns every Q-Linked parameter of the real library while pads play and a finger
moves (the shared qlink_check plays no notes, so for this instrument it only proves the layout).
Run after tools/build_all.py:  python tools/qlink_notes.py [parameter name or index ...]"""
import json, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
HERE = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(HERE.parents[1] / "tools"))
import build as sdk_build

exe = HERE / "build" / "qlink_notes.exe"
subprocess.run(sdk_build.find_zig(None) + ["c++", "-O2", "-std=c++17", "-I", str(HERE.parents[1] / "framework"),
               str(HERE / "tools" / "qlink_notes.cpp"), "-o", str(exe)], check=True)
params = json.loads((HERE / "build" / "params.json").read_text(encoding="utf8"))["params"]
by = {p["name"]: p for p in params}
used = {v for page in json.loads((HERE / "skins" / "Q-Links.json").read_text(encoding="utf8"))["Screen Mode Q-Links"]["map"]
        for v in page["Q-Links"].values() if v >= 0}

# heard only through something the harness does not do; each is covered elsewhere
ALLOW = {"Keep": "only matters when a program is changed (tools/files_test.py)",
         "Write": "arms storing a memory, silent by itself (tests/probe.cpp state)",
         "Motion Length": "4 and 8 bars outlast the render (tests/probe.cpp state records a take)"}
FINGERLESS = {"Blend X", "Blend Y", "Mangle X", "Mangle Y"}                    # turning one is itself the touch


def value(name, v):
    """'12=0.5' for a parameter: a number from 0 to 1, or the text of a choice."""
    p = by[name]
    return "%d=%.5f" % (p["index"], p["choices"].index(v) / (len(p["choices"]) - 1) if isinstance(v, str) else v)


def around(name):
    """What has to be set before this parameter can be heard."""
    w = {}
    if name in FINGERLESS:
        w = {"Pad Plays": "Both", "Effect A": "DJ Filter", "When A": "Always", "Pads Move": "Off"}
    if name.endswith(" A") and name not in ("Effect A", "Corner A", "Layer A"):
        w = {"Pad Plays": "Both", "Effect A": "DJ Filter", "When A": "Always", "Mangle X": 0.2, "Mangle Y": 0.8}
    if name.endswith(" B") and name not in ("Effect B", "Corner B", "Layer B"):
        w = {"Pad Plays": "Both", "Effect B": "Crush", "When B": "Always", "Mangle X": 0.2, "Mangle Y": 0.8}
    if name in ("Effect A", "Effect B", "Rise", "Release", "Pad Plays"):
        w = {"Pad Plays": "Both", "Effect A": "DJ Filter", "When A": "Pad"}
    if name.startswith("Tail"):
        w = {"Tail": 0.8}
    if name in ("Age Wow", "Age Noise"):
        w = {"Age": 0.8}
    if name.startswith("Motion") or name == "Direction":
        w = {"Motion": "Record", "Motion Length": 0.0}
    if name.startswith("Corner"):
        w = {"Blend Mode": "Fade", "Blend X": 0.5, "Blend Y": 0.5, "Touch Starts": "On"}
    m = re.match(r"(Source|Choke|Mode) ([1-8])$", name)
    if m:
        n = int(m[2])
        mate = n % 8 + 1
        third = mate % 8 + 1
        w = {"Corner %s" % c: ((n if m[1] == "Source" else third) - 1) / 7 for c in "ABCD"}
        if m[1] == "Choke":
            w["Choke %d" % mate] = "1"
        if m[1] == "Mode":
            w["End %d" % n] = 0.15
    w.pop(name, None)
    return w


def pads(name):
    """For a slot's own control: play that slot's pad alone (and, for Choke, a second pad that shares group 1)."""
    m = re.match(r"(Choke|Mode) ([1-8])$", name)
    if not m:
        return []
    n = int(m[2])
    return ["nofinger", "pad=%d,%d" % (n, n % 8 + 1 if m[1] == "Choke" else 0)]


def job(p):
    args = [value(k, v) for k, v in around(p["name"]).items() if k in by] + (["nofinger"] if p["name"] in FINGERLESS else []) + pads(p["name"])
    r = subprocess.run([str(exe), str(HERE / "build" / "native" / "sample-mayhemz.dll"), str(p["index"])] + args, capture_output=True, text=True)
    return r.returncode, r.stdout.strip() or "LOOK  %s: no answer (exit %d)" % (p["name"], r.returncode)


todo = [p for p in params if p["index"] in used and (len(sys.argv) < 2 or p["name"] in sys.argv[1:] or str(p["index"]) in sys.argv[1:])]
look = 0
with ThreadPoolExecutor(4) as pool:
    for code, text in pool.map(job, todo):
        name = next((k for k in ALLOW if " %s " % k in text), None)
        # a choke group only does anything where the other pad is in the same one: two of its four steps can be heard
        if code and " Choke " in text and re.search(r"follows +2 of +4", text):
            code, text = 0, "ok  " + text[4:] + " (group 1 against the other three settings)"
        print(text + (" (allowed: %s)" % ALLOW[name] if code and name else ""), flush=True)
        look += code != 0 and not name
print("qlink_notes: %d of %d to look at" % (look, len(todo)))
sys.exit(1 if look else 0)
