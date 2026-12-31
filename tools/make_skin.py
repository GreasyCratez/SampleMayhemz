"""The skin of Sample Mayhemz: the live parts on top of the rendered instrument. The route is Mayhemz' make_skin.py (MIT).

    python tools/make_skin.py build/params.json skins --preview docs/skin-preview

The plates are 3D, baked once with Blender (tools/panel_paint.py, then tools/render_all.py -> tools/chassis/). This script
needs only Pillow + NumPy and writes skins/ (TUI.json, Q-Links.json, PNGs):

  knobs      the plate holds the knob; a film strip holds its black pointer (one strip per slope)
  read-outs  the plate holds the dark glass; the live value (or a text from the plugin) is a Label on it
  the pad    a clear XYPad (ResetOnGestureEnd) over three display-only XYPads: the light under the finger and the two places
             it was before; four coloured corner glows and the four names; the plate round the glass lies over the lights
  wave       48 bars and a play line, film strips driven by the plugin
  keys       the cap is in the plate; when it is on, a lit picture of the same cap lies over it
  SAMPLES    one plate, eight sub pages (a slot each); the seven lines of the list are touched themselves

Every page is in vertical Q-Link columns (top knob = top control).
"""
import argparse, json, math, os, sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
here = Path(__file__).resolve().parent
sdk = Path(os.getenv("MPC_SDK", here.parents[2])); sys.path.insert(0, str(sdk / "tools"))
from gen_ui import Obj, obj, entry, component_definition as comp, action, knob_filmstrip_data, overlay_component, knob_overlay_data, dump_json
import panel, panel_geom as G
import gc_mark  # noqa: F401  the Greasy.wtf mark is printed by panel_paint.py
from knob_indent_line import indent_line_strip

ap = argparse.ArgumentParser(); ap.add_argument("params", type=Path); ap.add_argument("out", type=Path); ap.add_argument("--preview", type=Path, required=True)
args = ap.parse_args()
for path in (args.out, args.preview): path.mkdir(parents=True, exist_ok=True)
P = json.loads(args.params.read_text())["params"]; Q = panel.params; ID = panel.ID; TABS = panel.TABS
assert len(P) == len(Q) and all(p["name"] == q[1] for p, q in zip(P, Q)), "panel.py and the build disagree"
CHASSIS = here / "chassis"; PTR = {n: json.loads((CHASSIS / ("pointer_%s.json" % n.lower())).read_text()) for n in G.PLATES}
AMBER, FOCUS, KNOB_BOX, FRAMES, VALUE = (255, 190, 96), (46, 214, 190), 72, 101, 25
BONE, DIM = G.BONE, (176, 190, 176)


def handle(i): return "Parameter %d" % i
def rect(*v): return " ".join(str(int(round(x))) for x in v)
def argb(c): return "ff%02x%02x%02x" % tuple(c[:3])
def when(k, n, i): return ["IndexedEnabling/%d/%d/%s" % (k, n, handle(i))]
def font(size, kind="Bold"): return ImageFont.truetype(str(here / ("fonts/TitilliumWeb-%s.ttf" % {"SemiBold": "Bold"}.get(kind, kind))), max(4, int(round(size * 0.68))))
def art(px, kind="Bold"): return font(int(round(px / 0.68)), kind)                 # for lettering drawn into our own pictures


assets, defs, tabs, links, touch = {}, {"knob overlay": overlay_component("KnobOverlay", knob_overlay_data(False), "ff16181c")}, [], [], []
ACTS = [action("Mouse Down", "Q-Link", "Data", ""), action("Double Click", "Show Overlay", "Data", "knob overlay"), action("Enter Pressed", "Show Overlay", "Data", "knob overlay")]
kids, fg, bg, plate = [], None, None, ""


def asset(name, make):
    if name not in assets: assets[name] = make()
    return name


def value_label(size, colour=AMBER, just="horizontallyCentred verticallyCentred"):
    return obj(("version", 1), ("textStyle", obj(("version", 1), ("font", obj(("version", 1), ("name", "Titillium Web"), ("style", "SemiBold"), ("height", float(size)))), ("colour", argb(colour)), ("justification", just), ("case", "Original"))), ("type", "Value"), ("handleName", "Data"))


def focus(w, h): return entry("focus", "Focus", obj(("version", 1), ("backgroundColour", "10ffffff"), ("outlineColour", argb(FOCUS)), ("backgroundInset", 1.), ("outlineThickness", 2.)), rect(0, 0, w, h), "No", "Show", "WhenFocussed")
def film(file, frames): return Obj([("version", 2), ("imageType", "FilmStrip"), ("colour", "0"), ("image", file), ("numFrames", frames), ("handleName", "Data")])


def still(name, file, x, y, cond=None):
    kw = dict(invalidating=cond) if cond else {}
    kids.append(entry(name, "Image", obj(("version", 2), ("imageType", "Regular"), ("colour", "0"), ("image", file)), rect(x, y, *assets[file].size), "No", "Show" if not cond else "Hide", "Always", **kw))
    if not cond: fg.alpha_composite(assets[file], (int(x), int(y)))


def pic(name, file, frames, q, pid, show=None):
    """A film strip that shows the value of a parameter. show: the frame drawn into the preview."""
    x0, y0, x1, y1 = q
    kids.append(entry(name, "Image", film(file, frames), rect(x0, y0, x1 - x0, y1 - y0), "No", "Show", "Always", remap=[("Data", handle(ID[pid]))]))
    if show is not None: fg.alpha_composite(assets[file].crop((0, (y1 - y0) * show, x1 - x0, (y1 - y0) * (show + 1))), (x0, y0))


def words(name, q, pid, size, colour, text="", just="centred", kind="SemiBold"):
    """A text the plugin writes (the parameter's display text)."""
    x0, y0, x1, y1 = q
    key = "words %d %d %d %s %s" % (x1 - x0, y1 - y0, size, argb(colour), just)
    defs.setdefault(key, comp([], [entry("value", "Label", value_label(size, colour, "horizontallyCentred verticallyCentred" if just == "centred" else "left verticallyCentred"), rect(0, 0, x1 - x0, y1 - y0), "No", "Show", "Always")], "00000000"))
    kids.append(entry(name, key, obj(("version", 1), ("handleName", "Data")), rect(x0, y0, x1 - x0, y1 - y0), "No", "Show", "Always", remap=[("Data", handle(ID[pid]))]))
    if text:
        f = font(size, kind); d = ImageDraw.Draw(fg)
        while f.getlength(text) > x1 - x0 - 2 and len(text) > 1: text = text[:-1]
        d.text(((x0 + x1) / 2, (y0 + y1) / 2) if just == "centred" else (x0, (y0 + y1) / 2), text, font=f, fill=colour, anchor="mm" if just == "centred" else "lm")


def pointer(p):
    """The black line in the cap; the cap leans with the slope its knob stands on, so each slope has its own strip."""
    c = KNOB_BOX / 2.0
    return indent_line_strip(KNOB_BOX, FRAMES, (c + p["at"][0], c + p["at"][1]), p["ax"], p["ay"], sweep=G.SWEEP, rho=(0.10, 0.97), width=0.24, depth=1.0, paint=(12, 12, 14))


LEAN = {}


def show_value(i):
    pid = Q[i][0]
    if Q[i][7]: return Q[i][7][int(Q[i][2])]
    v = P[i].get("display", "")
    return v


def cell(i, q):
    x0, y0, x1, y1 = q; w, h = x1 - x0, y1 - y0; p = G.parts(q, plate); kx, ky = p["knob"]; win = p["window"]; size = VALUE
    p3 = PTR[plate][str(i - (int(page[4:]) - 1) * len(panel.SLOTP) if plate == "SAMPLES" else i)]; tag = LEAN.setdefault(json.dumps(p3), len(LEAN)); file = asset("pointer%d.png" % tag, lambda: pointer(p3))
    key = "cell %d %d %d %d %d" % (w, h, tag, (win[0] - x0) if win else 0, (win[1] - y0) if win else 0)
    defs.setdefault(key, comp(ACTS, [focus(w, h), entry("knob", "Knob", knob_filmstrip_data(file, FRAMES), rect(kx - x0 - 36, ky - y0 - 36, KNOB_BOX, KNOB_BOX), "No", "Show", "Always")] +
                              ([entry("value", "Label", value_label(size), rect(win[0] - x0 + 2, win[1] - y0, win[2] - win[0] - 4, win[3] - win[1]), "No", "Show", "Always")] if win else []), "00000000"))
    kids.append(entry(P[i]["name"], key, obj(("version", 1), ("handleName", "Data")), rect(x0, y0, w, h), "Yes", "Hide", "Always", remap=[("Data", handle(i))]))
    touch.append((len(tabs), P[i]["name"], x0, y0, w, h))
    if win: ImageDraw.Draw(fg).text(((win[0] + win[2]) / 2, (win[1] + win[3]) / 2), show_value(i), font=font(19, "SemiBold"), fill=AMBER, anchor="mm")
    f = int(round(norm(i) * (FRAMES - 1))); fg.alpha_composite(assets[file].crop((0, f * KNOB_BOX, KNOB_BOX, (f + 1) * KNOB_BOX)), (int(kx - 36), int(ky - 36)))


def norm(i):
    pid, name, v, lo, hi, u, k, c, dec = Q[i]
    if k == "log":
        return math.log(v / lo) / math.log(hi / lo)
    return (v - lo) / (hi - lo) if hi > lo else 0


FADER_FRAMES = 65


def fader_strip():
    """The cap of the long fader, cut out of the second PAD bake with its shadow, at every place along the slot."""
    fx, top, bot = G.FADER; cw, ch = G.FADER_CAP; w, h = 80, bot - top + 24; mid = (top + bot) // 2; box = (fx - 40, mid - 34, fx + 40, mid + 46)
    a, b = (np.asarray(im.convert("RGB").crop(box)).astype(np.float32) for im in (bg, Image.open(CHASSIS / "plate_cap.png")))
    yy, xx = np.mgrid[0:80, 0:80]; body = (xx - 39.5 >= -cw / 2) & (xx - 39.5 <= cw / 2 + 3) & (yy >= 34 - ch / 2) & (yy <= 34 + ch / 2 + 7)
    shade = np.clip(1 - (b.mean(-1) + 4) / (a.mean(-1) + 4) - 0.03, 0, 1); al = np.where(body, 1.0, shade); rgb = np.where(body[..., None], b, 0)
    al = np.where(body, al, al * np.clip((31 - np.abs(xx - 39.5)) / 4, 0, 1))
    cap = Image.fromarray(np.dstack([rgb, al * 255]).clip(0, 255).astype(np.uint8), "RGBA"); im = Image.new("RGBA", (w, h * FADER_FRAMES)); travel = bot - top - 28
    for f in range(FADER_FRAMES):
        one = Image.new("RGBA", (w, h)); one.paste(cap, (0, int(round(12 + bot - top - 14 - travel * f / (FADER_FRAMES - 1))) - 34)); im.paste(one, (0, h * f))
    return im


def fader(i, q):
    x0, y0, x1, y1 = q; w, h = x1 - x0, y1 - y0; fx, top, bot = G.FADER; a, b, c, e = G.FADER_GLASS; f = asset("fader.png", fader_strip); fh = bot - top + 24
    defs["fader"] = comp(ACTS, [focus(w, h), entry("knob", "Knob", knob_filmstrip_data(f, FADER_FRAMES), rect(fx - 40 - x0, top - 12 - y0, 80, fh), "No", "Show", "Always"),
                                entry("value", "Label", value_label(22), rect(a - x0 + 2, b - y0, c - a - 4, e - b), "No", "Show", "Always")], "00000000")
    kids.append(entry(P[i]["name"], "fader", obj(("version", 1), ("handleName", "Data")), rect(x0, y0, w, h), "Yes", "Hide", "Always", remap=[("Data", handle(i))])); touch.append((len(tabs), P[i]["name"], x0, y0, w, h))
    k = int(round(norm(i) * (FADER_FRAMES - 1))); fg.alpha_composite(assets[f].crop((0, k * fh, 80, k * fh + fh)), (fx - 40, top - 12)); ImageDraw.Draw(fg).text(((a + c) / 2, (b + e) / 2), "Off", font=font(19, "SemiBold"), fill=AMBER, anchor="mm")


def lit(q, colour):
    """The same cap, lit from inside in the colour of its line."""
    x0, y0, x1, y1 = q; a = np.asarray(bg.crop((x0, y0, x1, y1)).convert("RGB")).astype(np.float32); h, w = a.shape[:2]
    lum = a.mean(-1, keepdims=True); text = np.clip((lum - 90) / 80, 0, 1); tone = np.array(colour, np.float32)
    yy, xx = np.mgrid[0:h, 0:w]; edge = np.minimum.reduce([xx, yy, w - 1 - xx, h - 1 - yy])[..., None]
    mid = 1 - np.hypot((xx - w / 2) / (w * 0.75), (yy - h / 2) / (h * 0.75))[..., None].clip(0, 1); base = tone * (0.72 + 0.28 * mid) + 46 * mid + a * 0.12
    text = text * (edge > 9); out = base * (1 - text) + np.array((10, 14, 12), np.float32) * text; out += np.clip(1 - np.abs(edge - 1) / 2.0, 0, 1) * 40
    im = Image.fromarray(np.clip(out, 0, 255).astype(np.uint8)).convert("RGBA"); m = Image.new("L", (w * 4, h * 4)); ImageDraw.Draw(m).rounded_rectangle((0, 0, w * 4 - 1, h * 4 - 1), 20, fill=255); im.putalpha(m.resize((w, h), Image.LANCZOS)); return im


def button(name, on, q, i, bid, group, cond=None):
    x0, y0, x1, y1 = q; w, h = x1 - x0, y1 - y0; off = asset("clear.png", lambda: Image.new("RGBA", (8, 8)))
    data = obj(("version", 2), ("onImage", on), ("offImage", off), ("buttonId", bid), ("numButtonsInGroup", group), ("handleName", "Data"), ("gestureBehaviour", "Instant"))
    d = "key %s %d %d %d %d %s" % (on, w, h, bid, group, i); defs[d] = comp([], [entry("button", "Button", data, rect(0, 0, w, h), "No", "Show", "Always")], "00000000")
    kw = dict(remap=[("Data", handle(i))])
    if cond: kw["invalidating"] = cond
    kids.append(entry(name, d, obj(("version", 1), ("handleName", "Data")), rect(x0, y0, w, h), "Yes" if not cond else "No", "Hide", "Always", **kw))


def keys(page):
    for k, (q, _, colour, pid, bid, group) in G.keys(page).items():
        touch.append((len(tabs), k, q[0], q[1], q[2] - q[0], q[3] - q[1]))
        if pid.startswith("brpk") or pid in ("brup", "brdown", "bropen", "brback", "brload"):
            button(k, "clear.png", q, ID[pid], bid, group); continue
        on = asset(k + "_on.png", lambda: lit(q, G.KEY[colour]))
        if pid == "mem":                                 # momentary: what is lit is told by "Memory Lit"
            kids.append(entry(k + " lit", "Image", obj(("version", 2), ("imageType", "Regular"), ("colour", "0"), ("image", on)), rect(q[0], q[1], q[2] - q[0], q[3] - q[1]), "No", "Hide", "Always", invalidating=when(bid, 9, ID["memlit"])))
            button(k, "clear.png", q, ID["mem"], bid, group); continue
        button(k, on, q, ID[pid], bid, group)
        if group > 1 and bid == int(Q[ID[pid]][2]): fg.alpha_composite(assets[on], q[:2])


def light(size, core, colour, power):
    dx_, dy_ = G.DOT; n, m_ = size * dx_, size * dy_; s = 3; im = np.zeros((m_ * s, n * s, 4), np.float32); yy, xx = np.mgrid[0:m_ * s, 0:n * s] / s
    soft = np.clip(1 - np.hypot((xx - n / 2) / (n / 2), (yy - m_ / 2) / (m_ / 2)), 0, 1) ** 2 * 0.30 * power; rgb = np.zeros((m_ * s, n * s, 3), np.float32) + colour; al = soft
    for a in range(size):
        for b in range(size):
            r = np.hypot(a - size // 2, b - size // 2); v = power * float(np.exp(-(r / core) ** 2)); cx, cy = (a + 0.5) * dx_, (b + 0.5) * dy_
            m = np.clip(dx_ / 2 - 1.5 - np.abs(xx - cx), 0, 1) * np.clip(dy_ / 2 - 1.5 - np.abs(yy - cy), 0, 1); hot = np.clip(1 - np.hypot((xx - cx) / dx_, (yy - cy) / dy_) * 1.5, 0, 1)
            al = np.maximum(al, m * v); rgb = rgb + (m * hot * v * 0.42)[..., None] * (np.array((255, 255, 255)) - rgb)
    im[..., :3], im[..., 3] = rgb, np.clip(al, 0, 1) * 255
    return Image.fromarray(np.clip(im, 0, 255).astype(np.uint8), "RGBA").resize((n, m_), Image.LANCZOS)


GLOW = (3 * G.DOT[0], 3 * G.DOT[1])


def glow_strip(k):
    """A corner of the glass lighting up in that corner's colour, nine steps."""
    w, h = GLOW; im = Image.new("RGBA", (w, h * 9)); yy, xx = np.mgrid[0:h, 0:w]
    u = (xx if k in (0, 2) else w - 1 - xx) / w; v = (yy if k < 2 else h - 1 - yy) / h
    fall = np.clip(1 - np.hypot(u, v), 0, 1) ** 1.3
    cellm = (np.minimum(xx % G.DOT[0], G.DOT[0] - 1 - xx % G.DOT[0]) >= 2) & (np.minimum(yy % G.DOT[1], G.DOT[1] - 1 - yy % G.DOT[1]) >= 2)
    for f in range(9):
        al = (fall * (0.45 + 0.55 * cellm)) * (f / 8.0) * 0.85
        one = np.dstack([np.full((h, w), c, np.float32) for c in G.CORNER[k]] + [al * 255])
        im.paste(Image.fromarray(one.clip(0, 255).astype(np.uint8), "RGBA"), (0, h * f))
    return im


def chip(k):
    im = Image.new("RGBA", (G.CHIP_W * 3, G.CHIP_H * 3)); d = ImageDraw.Draw(im)
    d.rounded_rectangle((0, 0, G.CHIP_W * 3 - 1, G.CHIP_H * 3 - 1), 24, fill=(4, 9, 8, 215), outline=G.CORNER[k] + (255,), width=5)
    x = 36 if k in (0, 2) else G.CHIP_W * 3 - 36
    d.text((x, G.CHIP_H * 3 / 2), "ABCD"[k], font=art(60, "Black"), fill=G.CORNER[k], anchor="mm")
    return im.resize((G.CHIP_W, G.CHIP_H), Image.LANCZOS)


NAMES = [panel.FACTORY[s] for s in panel.SRC_DEF]


def the_pad():
    x0, y0, x1, y1 = G.PAD; w, h = x1 - x0, y1 - y0
    for k in range(4):
        f = asset("glow%d.png" % k, lambda: glow_strip(k)); gw, gh = GLOW
        gx, gy = x0 if k in (0, 2) else x1 - gw, y0 if k < 2 else y1 - gh
        pic("glow " + "abcd"[k], f, 9, (gx, gy, gx + gw, gy + gh), "glow" + "abcd"[k], 8 if k == 0 else 0)
    for k, args_ in ((3, (3, 0.62, (168, 176, 160), 0.40)), (2, (3, 0.75, (206, 212, 196), 0.62)), (1, (3, 0.95, (255, 248, 226), 1.0))):
        f = asset("light%d.png" % k, lambda: light(*args_))
        kids.append(entry("light %d" % k, "XYPad", obj(("version", 1), ("xPositionHandle", handle(ID["l%dx" % k])), ("yPositionHandle", handle(ID["l%dy" % k])), ("image", f)), rect(x0, y0, w, h), "No", "Hide", "Always", invalidating=when(1, 2, ID["lit"])))
        u, v = {1: (1.5, 1.5), 2: (2.5, 2.5), 3: (3.5, 3.5)}[k]; im = assets[f]; fg.alpha_composite(im, (int(x0 + u * G.DOT[0] - im.width / 2), int(y0 + v * G.DOT[1] - im.height / 2)))
    for k, (cx, cy) in enumerate(G.CHIPS):
        still("chip " + "abcd"[k], asset("chip%d.png" % k, lambda: chip(k)), cx, cy)
        q = (cx + 34, cy + 1, cx + G.CHIP_W - 6, cy + G.CHIP_H - 1) if k in (0, 2) else (cx + 6, cy + 1, cx + G.CHIP_W - 34, cy + G.CHIP_H - 1)
        words("name " + "abcd"[k], q, "cname" + "abcd"[k], 22, BONE, NAMES[k])
    clear, up = asset("clear.png", lambda: Image.new("RGBA", (8, 8))), "ResetOnGestureEnd/"
    kids.append(entry("finger", "XYPad", obj(("version", 1), ("xPositionHandle", up + handle(ID["tx"])), ("yPositionHandle", up + handle(ID["ty"])), ("image", clear)), rect(x0, y0, w, h), "No", "Show", "Always")); touch.append((len(tabs), "finger", x0, y0, w, h))


WAVE_H = G.WAVE[3] - G.WAVE[1]
DEMO_WAVE = [3, 9, 13, 8, 5, 11, 14, 7, 4, 6, 12, 15, 9, 5, 3, 8, 13, 10, 6, 4, 11, 14, 8, 3, 5, 9, 12, 7, 4, 10, 13, 15, 8, 6, 3, 9, 14, 11, 5, 4, 7, 12, 10, 6, 3, 8, 5, 2]


def bar_strip():
    im = Image.new("RGBA", (8, WAVE_H * 16)); d = ImageDraw.Draw(im)
    for f in range(16):
        half = max(1, int(round((WAVE_H / 2 - 1) * f / 15.0)))
        d.rectangle((1, f * WAVE_H + WAVE_H // 2 - half, 6, f * WAVE_H + WAVE_H // 2 + half - 1), fill=(46, 214, 190, 255))
    return im


def head_strip():
    w = G.WAVE[2] - G.WAVE[0]; im = Image.new("RGBA", (w, WAVE_H * 49)); d = ImageDraw.Draw(im)
    for f in range(1, 49):
        x = (f - 1) * 8 + 2
        d.rectangle((x, f * WAVE_H, x + 3, f * WAVE_H + WAVE_H - 1), fill=(255, 190, 96, 255))
    return im


def the_wave():
    x0, y0, x1, y1 = G.WAVE
    words("wave name", G.NAMEBAR, "wname", 24, BONE, "1  " + NAMES[0])
    f = asset("bar.png", bar_strip)
    for k in range(48):
        pic("bar %d" % k, f, 16, (x0 + 8 * k, y0, x0 + 8 * k + 8, y1), "w%02d" % k, DEMO_WAVE[k])
    pic("play line", asset("head.png", head_strip), 49, (x0, y0, x1, y1), "head", 17)


def samples_page(n):
    """SAMPLES, sub page n: the list of files and this slot's name."""
    badge = asset("slot%d.png" % n, lambda: badge_image("SLOT %d" % n))
    still("slot badge", badge, 46, 62)
    words("slot name", G.SLOTNAME, "sname%d" % n, 26, BONE, NAMES[n - 1], "left")
    words("slot info", G.SLOTINFO, "sinfo%d" % n, 22, DIM, "5.3 s, 8 beats, stereo", "left")
    demo = ["[Factory Samples]", "[Sample Mayhemz Samples]", "[Drive]", "Dust Beat 90bpm.wav", "Sub Walk 90bpm.wav", "Warm Chords 90bpm.wav", "Ah Oh Voice 90bpm.wav"]
    for k, (a, b, c, d_) in enumerate(G.LINES):
        if k == 3: ImageDraw.Draw(fg).rounded_rectangle((a, b, c, d_), 6, fill=(46, 214, 190, 40), outline=(46, 214, 190, 160))
        if k == 3:
            still("cursor", asset("cursor.png", lambda: cursor_image(c - a, d_ - b)), a, b)
        words("line %d" % (k + 1), (a + 10, b + 2, c - 6, d_ - 2), "bline%d" % (k + 1), 24, BONE, demo[k], "left")
    words("path", G.BPATH, "bpath", 22, DIM, "Drives & places   1/4", "left")
    words("status", G.STATUS, "status", 22, AMBER, "", "centred")


def badge_image(t):
    im = Image.new("RGBA", (96 * 3, 34 * 3)); d = ImageDraw.Draw(im)
    d.rounded_rectangle((0, 0, 96 * 3 - 1, 34 * 3 - 1), 24, fill=(255, 190, 96, 255)); d.text((144, 51), t, font=art(66, "Black"), fill=(20, 26, 22), anchor="mm")
    return im.resize((96, 34), Image.LANCZOS)


def cursor_image(w, h):
    im = Image.new("RGBA", (w, h)); d = ImageDraw.Draw(im)
    d.rounded_rectangle((0, 0, w - 1, h - 1), 6, fill=(46, 214, 190, 34), outline=(46, 214, 190, 150), width=1)
    return im


def info():
    """MANGLE: what X and Y do on the two effects."""
    for s, slot in enumerate("ab"):
        x0, y0, x1, y1 = G.INFO[s]; w, h = x1 - x0, y1 - y0; n = len(panel.EFFECTS)
        def strip():
            im = Image.new("RGBA", (w, h * n)); d = ImageDraw.Draw(im); f = art(24, "SemiBold")
            for k, t in enumerate(panel.AXES_TEXT):
                if t:
                    a, b = t.split(" / ")
                    for lab, txt, x in (("X", a, 14), ("Y", b, w // 2 + 8)):
                        d.text((x, h * k + h / 2), lab, font=f, fill=FOCUS, anchor="lm"); d.text((x + 28, h * k + h / 2), txt, font=f, fill=AMBER, anchor="lm")
                else: d.text((14, h * k + h / 2), "this effect is off", font=f, fill=AMBER, anchor="lm")
            return im
        f = asset("info.png", strip)
        pic("info " + slot, f, n, (x0, y0, x1, y1), "fx" + slot, int(Q[ID["fx" + slot]][2]))


def corners_page():
    x0, y0, x1, y1 = G.MAP
    for k in range(4):
        cx = x0 + 6 if k in (0, 2) else x1 - 158
        cy = y0 + 66 if k < 2 else y1 - 124
        words("map name " + "abcd"[k], (cx, cy, cx + 152, cy + 28), "cname" + "abcd"[k], 22, G.CORNER[k], NAMES[k])
        words("layer name " + "abcd"[k], (cx, cy + 28, cx + 152, cy + 56), "lname" + "abcd"[k], 22, BONE)


def mix_page():
    for n in range(1, 9):
        cellq = [q for _, _, col in G.columns("MIX") for i, q in col if i == ID["level%d" % n]][0]
        words("mix name %d" % n, (cellq[0] + 108, cellq[1] + 92, cellq[2] - 8, cellq[1] + 118), "sname%d" % n, 22, DIM, NAMES[n - 1])


def qmap(groups):
    q = {13 + c - 4 * r: v for c, col in enumerate(groups) for r, v in enumerate(col)}
    return Obj(("Q-Link %d" % n, q.get(n, -1)) for n in range(1, 17))


for p in P: p.setdefault("display", "")
TABNAME = panel.TABNAME
for num, (name, key, sub) in enumerate(TABS):
    plate = G.plate_of(name); page = name
    bg = Image.open(CHASSIS / ("plate_%s.png" % plate.lower())).convert("RGBA"); assert bg.size == (G.W, G.H); fg = Image.new("RGBA", bg.size); kids = []
    if name == "PAD":
        the_pad(); the_wave()
    elif name.startswith("SLOT"):
        samples_page(int(name[4:]))
    elif name == "MANGLE":
        info()
    elif name == "CORNERS":
        corners_page()
    elif name == "MIX":
        mix_page()
    keys(name); groups, boxes = [], []
    for caption, (fx0, fy0, fx1, fy1), col in G.columns(name):
        for i, q in col:
            if name == "PAD" and i == ID["tail"]: fader(i, q)
            elif not G.is_key(i): cell(i, q)
        groups.append([i for i, _ in col]); boxes.append(rect(col[0][1][0] - 3, col[0][1][1] - 3, col[0][1][2] - col[0][1][0] + 6, col[-1][1][3] - col[0][1][1] + 6))
    file = "plate_%s.png" % plate.lower(); assets.setdefault(file, bg.convert("RGB"))
    tabs.append(obj(("version", 1), ("tabName", TABNAME[name]), ("fnKeyIndex", key), ("fnKeySubIndex", sub), ("componentDefinition", comp([], kids, "ff16181c", bg_image=file)), ("qlinkBoundsData", boxes)))
    if name == "SLOT1":   # SAMPLES: Bank beside Bank Slot on the Q-Links (all a host without a touch screen has); two of SOUND go to column 4
        groups = [[ID["bank"], ID["bankslot"]] + groups[0][:2], groups[1], groups[2], groups[0][2:]]
    links.append(obj(("Tab", key + 1), ("SubTab", sub + 1), ("Bank Direction", "Column"), ("Q-Links", qmap(groups))))
    if name.startswith("SLOT") and name != "SLOT1":
        continue                                       # the sub pages look alike: one preview
    im = bg.copy(); im.alpha_composite(fg); shot = "SAMPLES" if name == "SLOT1" else name
    order = {"PAD": 1, "SAMPLES": 2, "CORNERS": 3, "MANGLE": 4, "MOTION": 5, "MIX": 6}[shot]
    im.convert("RGB").save(args.preview / ("%d-%s.png" % (order, shot))); d = ImageDraw.Draw(im)
    for b in boxes: x, y, w, h = map(int, b.split()); d.rounded_rectangle((x, y, x + w, y + h), 6, outline=(60, 200, 110), width=2)
    im.convert("RGB").save(args.preview / ("%d-%s (Q-Link frames).png" % (order, shot)))

for a in range(len(touch)):
    for b in range(a + 1, len(touch)):
        ta, na, ax, ay, aw, ah = touch[a]; tb, nb, bx, by, bw, bh = touch[b]
        if ta == tb and ax < bx + bw and bx < ax + aw and ay < by + bh and by < ay + ah: sys.exit("touch areas overlap on page %d: %s / %s" % (ta + 1, na, nb))
used = {i for page in panel.pages.values() for _, col in page for i in col}; sound = set(range(panel.SOUND)) | set(panel.LAYERS); assert used == sound, "not on any page: %s" % (sound - used)
for n, im in assets.items(): im.save(args.out / n, optimize=True)
print("skin: %d images, live parts unpack to %.1f MB" % (len(assets), sum(i.width * i.height * 4 for n, i in assets.items() if not n.startswith("plate_")) / 1e6))
strings = [obj(("key", handle(i)), ("value", list(d[7]))) for i, d in enumerate(panel.params) if d[6] == "choice"]; top = obj(("version", 1), ("type", "CompleteDescription"))
tui = obj(("version", 1), ("componentDefinitions", obj(("version", 2), ("importFiles", []), ("localComponentDefinitions", [obj(("key", k), ("value", v)) for k, v in defs.items()]))), ("replacementStrings", strings), ("info", top), ("tabs", tabs))
PROGRAM_MODE = [col for _, col in panel.pages["PAD"]]                # the same as the first page
q = obj(("version", 4), ("info", top), ("Screen Mode Q-Links", obj(("version", 4), ("map", links))), ("Program Mode Q-Links", qmap(PROGRAM_MODE)))
for fn, data in (("TUI", obj(("pageData", tui))), ("Q-Links", q)): (args.out / (fn + ".json")).write_text(dump_json(data) + "\n", encoding="utf8")
