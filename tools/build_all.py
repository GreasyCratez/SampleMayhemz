"""Everything, from the parameter list to the checks. Run from anywhere:  python tools/build_all.py [--no-probe]
(The panel art in tools/chassis/ is baked: tools/panel_paint.py, then Blender through tools/render_all.py. Not run here.)

Order: parameter contract, factory sounds, programs, engine probe + native build, skin, logo check, native + arm32 + arm64 +
validator, host_sim, preset report, previews.
"""
import os
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

root = Path(__file__).resolve().parents[1]
os.chdir(root)
sdk = Path(os.environ.get("MPC_SDK", root.parents[1])).resolve()
hand = Path(os.environ.get("GC_HANDBOOK", sdk / "plugins/GreasyCratez-Handbook"))
py = sys.executable
heavy = sdk / "briefs/rack-wave/heavy.py"


def queued(*cmd):
    return [py, heavy, "build", *cmd] if heavy.exists() else list(cmd)


def one(job):
    args, log = job
    r = subprocess.run([str(a) for a in args], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    text = r.stdout.decode(errors="replace")
    if log:
        Path("build/" + log).write_text(text, encoding="utf8")
    return args, r.returncode, text


def run(*jobs):
    with ThreadPoolExecutor(2) as pool:
        done = list(pool.map(one, jobs))
    for args, code, text in done:
        print(">", *args)
        print(text, flush=True)
    bad = [" ".join(map(str, a)) for a, code, _ in done if code]
    if bad:
        sys.exit("FAILED: " + "; ".join(bad))


def main():
    Path("build").mkdir(exist_ok=True)
    ext = ".exe" if os.name == "nt" else ""
    dll = "build/native/sample-mayhemz" + (".dll" if ext else ".so")
    builder = sdk / "tools/build.py"
    for step in ("tools/panel.py", "tools/make_content.py", "tools/bank.py"):
        run(([py, step], None))
    shutil.rmtree(root / "skins", ignore_errors=True)
    probe = [] if "--no-probe" in sys.argv else [([py, "tools/run_probe.py"], "probe.log")]
    run(*probe)
    run((queued(py, builder, root, "--target", "native"), "native.log"))
    run(([py, "tools/make_skin.py", "build/params.json", "skins", "--preview", "docs/skin-preview"], "skin.log"))
    if (hand / "tools/logo_check.py").exists():
        run(([py, hand / "tools/logo_check.py", root], "logo.log"))
    run((queued(py, builder, root), "sdk.log"))
    checks = [([sdk / ".sdk-tools" / ("host_sim" + ext), dll, "test", "--wav", "build/test.wav"], "host.log"),
              ([py, sdk / "tools/preview_ui.py", root], "preview.log")]
    report = sdk / ".sdk-tools" / ("preset_report_check" + ext)
    if report.exists():
        checks.append(([report, dll], "preset.log"))
    run(*checks)
    from PIL import Image
    shot = Image.open("docs/skin-preview/1-PAD.png").convert("RGB")
    (root / "docs/screenshots").mkdir(parents=True, exist_ok=True)
    wide = Image.new("RGB", (1280, 640), (38, 24, 16)); wide.paste(shot.resize((1280, round(shot.height * 1280 / shot.width)), Image.LANCZOS), (0, 6))
    wide.save("docs/screenshots/sample-mayhemz.png")


if __name__ == "__main__":
    main()
