"""panel_paint.py - the silk-screen print on Sample Mayhemz's panel, one picture per plate, drawn from code.

    python tools/panel_paint.py          writes tools/chassis/print_<plate>.png and keys_<plate>.png (3 x screen pixels)

Bone print on deep green metal: the Greasy.wtf mark and the wordmark, a boxed caption over every Q-Link column, a ring of
scale marks round every knob, the names. Original lettering; no maker's marks but our own.
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gc_mark  # noqa: E402
import panel  # noqa: E402
import panel_geom as G  # noqa: E402

S = 3
PANEL, INK, HEAD, SOFT = G.PANEL, G.BONE, (246, 240, 224), (188, 204, 190)
RULE, TICK, TAB, TABINK, ACCENT = (110, 142, 126), (222, 216, 198), (12, 24, 21), (236, 228, 208), G.CORNER[1]
OUT = os.path.join(HERE, "chassis")


def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(os.path.join(HERE, "fonts", name), int(round(size * S)))


def text(d, x, y, s, size, fill=None, anchor="lm", track=0.0, kind="semi"):
    """Text at screen pixel x, y. Returns its width in screen pixels."""
    fill = fill or INK
    f = font(size, kind)
    if not track:
        d.text((x * S, y * S), s, font=f, fill=fill, anchor=anchor)
        return f.getlength(s) / S
    w = sum(f.getlength(c) for c in s) / S + track * (len(s) - 1)
    cx = x - w / 2.0 if anchor[0] == "m" else x - w if anchor[0] == "r" else x
    for c in s:
        d.text((cx * S, y * S), c, font=f, fill=fill, anchor="l" + anchor[1])
        cx += f.getlength(c) / S + track
    return w


def frame(d, box, title, accent=None):
    x0, y0 = box[0] + 8, box[1] + 1
    f = font(18)
    w = sum(f.getlength(c) for c in title) / S + 1.8 * (len(title) - 1)
    d.rounded_rectangle([x0 * S, y0 * S, (x0 + w + 20) * S, (y0 + 22) * S], radius=3 * S, fill=TAB)
    text(d, x0 + 10, y0 + 10.5, title, 18, accent or TABINK, "lm", 1.8)


def scale(d, x, y, bipolar, steps=0):
    r = G.KNOB[0] * G.PPU
    n = steps if 2 <= steps <= 9 else 11
    for i in range(n):
        a = math.radians(-G.SWEEP / 2 + G.SWEEP * i / (n - 1))
        major = i in (0, n - 1) or (n % 2 == 1 and i == n // 2) or steps
        r0, r1 = r + 4, r + (10 if major else 8)
        p = [(x + q * math.sin(a), y - q * math.cos(a)) for q in (r0, r1)]
        col = ACCENT if bipolar and n % 2 == 1 and i == n // 2 else TICK if major else RULE
        d.line([(p[0][0] * S, p[0][1] * S), (p[1][0] * S, p[1][1] * S)], fill=col, width=int((2.2 if major else 1.5) * S))


def wordmark(d, x, y, size=28):
    w = text(d, x, y, "SAMPLE", size, G.CORNER[0], "lm", 4.0 * size / 31, "black")
    w2 = text(d, x + w + 14, y, "MAYHEMZ", size, HEAD, "lm", 4.0 * size / 31, "black")
    return x + w + 14 + w2


def header(im, d, page):
    gc_mark.stamp(im, 54 * S, int((G.HEADER_Y - 2 - 80 / gc_mark.ASPECT / 2) * S), 76 * S, HEAD)
    x = wordmark(d, 146, G.HEADER_Y - 4) + 18
    if page != "SAMPLES":
        d.line([x * S, (G.HEADER_Y - 18) * S, x * S, (G.HEADER_Y + 10) * S], fill=RULE, width=int(1.4 * S))
        text(d, x + 18, G.HEADER_Y - 4, G.SUBTITLE[page], 22, SOFT, "lm", 0.4, "medium")
        w = text(d, G.W - 62, G.HEADER_Y - 4, page, 22, HEAD, "rm", 3.2)
        d.rounded_rectangle([(G.W - 62 - w - 30) * S, (G.HEADER_Y - 9) * S, (G.W - 62 - w - 14) * S, (G.HEADER_Y + 1) * S], radius=5 * S, fill=ACCENT)
    else:
        text(d, G.W - 62, G.HEADER_Y - 4, "SAMPLES", 22, HEAD, "rm", 3.2)


def lamps(im):
    """The pad's glass: 8 x 8 blocks that are off, each tinted by the nearest corner."""
    x0, y0, x1, y1 = [v * S for v in G.PAD]
    w, h = G.DOT[0] * S, G.DOT[1] * S
    yy, xx = np.mgrid[0:h, 0:w]
    u, v = np.abs(xx + 0.5 - w / 2) / (w / 2 - 2 * S), np.abs(yy + 0.5 - h / 2) / (h / 2 - 2 * S)
    glow = np.clip(1 - np.hypot(u, v) * 0.75, 0, 1)[..., None]
    cols = [np.array(c, np.float32) for c in G.CORNER]
    full = np.zeros((h * panel.GRID, w * panel.GRID, 3), np.float32)
    for gy in range(panel.GRID):
        for gx in range(panel.GRID):
            fx, fy = (gx + 0.5) / panel.GRID, (gy + 0.5) / panel.GRID      # screen: fy down
            pa, pb, pc, pd = (1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy
            c = cols[0] * pa ** 2 + cols[1] * pb ** 2 + cols[2] * pc ** 2 + cols[3] * pd ** 2
            c /= pa ** 2 + pb ** 2 + pc ** 2 + pd ** 2
            tile = np.where((np.maximum(u, v) < 1)[..., None], c * 0.075 + glow * c * 0.085 + 5, np.array((5, 8, 8), np.float32))
            full[gy * h:(gy + 1) * h, gx * w:(gx + 1) * w] = tile
    im.paste(Image.fromarray(full.clip(0, 255).astype(np.uint8)), (x0, y0))


def paint(plate):
    im = Image.new("RGB", (G.W * S, G.H * S), PANEL)
    d = ImageDraw.Draw(im)
    page = "SLOT1" if plate == "SAMPLES" else plate
    if plate == "PAD":
        gc_mark.stamp(im, 48 * S, int((30 - 88 / gc_mark.ASPECT / 2) * S), 88 * S, HEAD)
        text(d, 92, 52, "SAMPLE", 17, G.CORNER[0], "mm", 1.6, "black")
        text(d, 92, 69, "MAYHEMZ", 17, HEAD, "mm", 1.2, "black")
    else:
        header(im, d, plate)
    for k, (caption, box, col) in enumerate(G.columns(page)):
        if not G.on_box(page, k):
            if plate == "PAD":
                frame(d, (box[0], box[1] + 4, box[2], box[3]), caption)
            else:
                frame(d, box, caption)
    if plate in G.WINDOW and plate != "SAMPLES":
        frame(d, *G.WINDOW[plate])
    for k, line in enumerate(G.GUIDE.get(plate, [])):
        text(d, G.GUIDE_FRAME[0] + 18, 112 + 44 * k, line, 24, INK, "lm", 0.2, "medium")
    if plate == "MANGLE":
        for k, t in enumerate(("EFFECT A", "EFFECT B")):
            text(d, G.INFO[k][0], G.INFO[k][1] - 20, t, 22, G.CORNER[k], "lm", 2.0)
    if plate == "CORNERS":
        x0, y0, x1, y1 = G.MAP
        d.rounded_rectangle([x0 * S, y0 * S, x1 * S, y1 * S], radius=14 * S, fill=(6, 12, 11), outline=RULE, width=2 * S)
        for k, (cx, cy) in enumerate(((x0, y0), (x1, y0), (x0, y1), (x1, y1))):
            sx, sy = 1 if cx == x0 else -1, 1 if cy == y0 else -1
            d.pieslice([(cx - 64) * S, (cy - 64) * S, (cx + 64) * S, (cy + 64) * S], {(1, 1): 0, (-1, 1): 90, (1, -1): 270, (-1, -1): 180}[(sx, sy)],
                       {(1, 1): 90, (-1, 1): 180, (1, -1): 360, (-1, -1): 270}[(sx, sy)], fill=tuple(int(v * 0.55) for v in G.CORNER[k]))
            text(d, cx + sx * 24, cy + sy * 24, "ABCD"[k], 34, HEAD, "mm", 0, "black")
        for k, t in enumerate(("LAYER adds a second sound", "to a corner.", "", "Vocode: A speaks through B,", "C speaks through D.")):
            text(d, (x0 + x1) / 2, (y0 + y1) / 2 - 56 + 28 * k, t, 22, SOFT, "mm", 0.2, "medium")
    for i, cell in G.cells(page):
        p, par = G.parts(cell, plate), G.PARAMS[i]
        scale(d, p["knob"][0], p["knob"][1], par[3] < 0 or par[0] in ("bx", "by", "x", "y"), len(par[7]) if par[6] == "choice" else 0)
        centred = p["name"][0] == (cell[0] + cell[2]) // 2
        text(d, p["name"][0], p["name"][1], G.short(i, page), p["size"] if p["size"] < 24 else 22, INK, "mm" if centred else "lm", 1.0)
    if plate == "PAD":
        text(d, 692, 171, "MOTION", 20, INK, "mm", 1.6)
        text(d, 692, 357, "PAD PLAYS", 20, INK, "mm", 1.0)
        text(d, 92, 226, "TAIL", 22, INK, "mm", 1.6)
        fx, top, bot = G.FADER
        for k in range(11):
            y = bot - 14 - (bot - top - 28) * k / 10
            for side in (-1, 1):
                d.line([(fx + side * 12) * S, y * S, (fx + side * (24 if k % 5 == 0 else 19)) * S, y * S], fill=TICK if k % 5 == 0 else RULE, width=int((2.2 if k % 5 == 0 else 1.5) * S))
    im.save(os.path.join(OUT, "print_%s.png" % plate.lower()))
    caps = Image.new("RGB", im.size, G.RUBBER)
    d = ImageDraw.Draw(caps)
    if plate == "PAD":
        lamps(caps)
    for name, ((x0, y0, x1, y1), label, colour, *_) in G.keys(page).items():
        line = tuple(int(c * 0.80) for c in G.KEY[colour])
        d.rounded_rectangle([(x0 + 4) * S, (y0 + 4) * S, (x1 - 4) * S, (y1 - 4) * S], radius=5 * S, outline=line, width=int(2.2 * S))
        if label:
            size = 30 if len(label) == 1 else 23
            while font(size).getlength(label) / S > x1 - x0 - 18:
                size -= 1
            text(d, (x0 + x1) / 2, (y0 + y1) / 2, label, size, INK, "mm", 0.4)
    caps.save(os.path.join(OUT, "keys_%s.png" % plate.lower()))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for plate in G.PLATES:
        paint(plate)
    print("print: %d plates" % len(G.PLATES))
