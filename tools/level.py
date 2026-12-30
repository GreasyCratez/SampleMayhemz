"""Evens the loudness of the factory programs: measures each with the probe and rewrites tools/trims.json, then the bank.

    python tools/level.py          (run it after changing a program or a factory sound)
"""
import json
import os
import subprocess
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
os.chdir(root)
TARGET = -19.5
for turn in range(3):
    subprocess.check_call([sys.executable, "tools/bank.py"])
    subprocess.check_call([sys.executable, "tools/run_probe.py", "idle"])           # builds the probe with this bank
    out = subprocess.run([str(root / "build" / ("probe.exe" if os.name == "nt" else "probe")), "levels"], capture_output=True, text=True).stdout
    got = {f[1]: float(f[2]) for f in (x.split("\t") for x in out.splitlines()) if f[0] == "LEVEL"}
    print("levels %.1f .. %.1f dB" % (min(got.values()), max(got.values())))
    if "--show" in sys.argv:
        print(json.dumps(got, indent=1))
        break
    if max(abs(v - TARGET) for v in got.values()) < 0.3:
        break
    trims = json.loads(Path("tools/trims.json").read_text())
    Path("tools/trims.json").write_text(json.dumps({n: round(max(-12, min(12, trims.get(n, 0) + TARGET - v)), 1) for n, v in got.items()}, indent=1))
subprocess.check_call([sys.executable, "tools/bank.py"])
