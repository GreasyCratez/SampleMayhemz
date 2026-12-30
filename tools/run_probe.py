"""Builds tests/probe.cpp and runs its parts side by side; the CPU part runs alone.   python tools/run_probe.py [--no-build] [part ...]"""
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

root = Path(__file__).resolve().parents[1]
os.chdir(root)
sdk = Path(os.environ.get("MPC_SDK", root.parents[1])).resolve()
zig = sdk / ".sdk-tools/zigenv/Scripts/python.exe"
cxx = [str(zig), "-m", "ziglang", "c++"] if zig.exists() else ["c++"]
exe = root / "build" / ("probe" + (".exe" if os.name == "nt" else ""))
for d in ("build/tmp", "build/demos"):
    (root / d).mkdir(parents=True, exist_ok=True)
if "--no-build" not in sys.argv:
    subprocess.check_call([*cxx, "-std=c++17", "-O2", "-Wall", "-Wextra", "-Wno-misleading-indentation",
                           "-I" + str(sdk / "framework"), "-o", str(exe), "tests/probe.cpp"])
parts = [a for a in sys.argv[1:] if not a.startswith("-")]
jobs = [[w] for w in ("idle", "blend", "time", "scratch", "clicks", "load", "play", "files", "state", "blocks", "programs", "sounds", "layers", "demos")]
jobs += [["fuzz", str(k), str(k + 10)] for k in range(0, 40, 10)]
if parts:
    jobs = [j for j in jobs if j[0] in parts]


def one(j):
    r = subprocess.run([str(exe), *j], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    return r.returncode, "[%s]%s\n" % (" ".join(j), " EXIT %d" % r.returncode if r.returncode else "") + r.stdout.decode(errors="replace")


bad = 0
with ThreadPoolExecutor(2) as pool:
    for code, text in pool.map(one, jobs):
        print(text, end="", flush=True)
        bad |= code != 0
if not parts or "cpu" in parts:
    code, text = one(["cpu"])
    print(text, end="")
    bad |= code != 0
sys.exit(1 if bad else 0)
