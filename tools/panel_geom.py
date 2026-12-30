"""panel_geom.py - where everything sits on Sample Mayhemz's pages, in final screen pixels (1280 x 628).

The print painter (panel_paint.py), the Blender bake (render_plates.py) and the skin (make_skin.py) all read this file, so
the art, the hardware and the touch areas cannot drift apart. The bake's camera is orthographic, tilted TILT degrees: a
point of the panel's top lands exactly where it is written here.

A sister of Mayhemz (same route, same oiled butcher-block desk, same silver knobs), in deep green metal with bone print,
with a larger pad that has a light in each corner and a display that shows the sample. Pages: PAD (played), SAMPLES (one
plate, eight sub pages, a slot each), CORNERS, MANGLE, MOTION, MIX.
"""
import math
import panel

W, H = 1280, 628
PPU = 100.0
TILT = 15.0
CT = math.cos(math.radians(TILT))
DESK_Z = -0.80
KNOB = (0.33, 0.37)
CAP = 0.56
SWEEP = 270.0
HEADER_Y = 33
ROW0, PITCH = 82, 122
WIN_H = 34
COL_TOP, COL_BOT = 56, 572
PANEL = (27, 62, 53)                              # deep green metal
BONE = (236, 228, 208)
CORNER = [(46, 214, 190), (255, 178, 44), (174, 128, 255), (255, 112, 92)]      # A B C D: teal, amber, violet, coral
KEY = dict(ink=(214, 208, 190), teal=CORNER[0], amber=CORNER[1], violet=CORNER[2], coral=CORNER[3], green=(108, 224, 110), rose=(255, 74, 66))
RUBBER = (19, 22, 22)
RAISED = 0.68
SINK = 0.13
PARAMS = panel.params
ID = panel.ID
COLUMNS = dict(panel.pages)
PAGES = [t[0] for t in panel.TABS]                # PAD, SLOT1..8, CORNERS, MANGLE, MOTION, MIX
PLATES = ["PAD", "SAMPLES", "CORNERS", "MANGLE", "MOTION", "MIX"]


def plate_of(page):
    return "SAMPLES" if page.startswith("SLOT") else page


TOP, FRONT = 14, 578
DOT = (54, 50)                                    # one light's place on the glass: 8 x 8 blocks
PAD = (176, 156, 608, 556)
FUNNEL = (166, 148, 618, 566)
DISPLAY = (176, 16, 608, 88)                      # the sample's picture
WAVE = (200, 40, 200 + 48 * 8, 84)                # 48 bars inside it
NAMEBAR = (186, 17, 598, 41)
MEM = [(176 + 54 * k, 96, 176 + 54 * k + 50, 144) for k in range(8)]
FADER = (60, 246, 466)                            # the slot: x, top, bottom
FADER_CAP = (52, 30)
FADER_GLASS = (92, 338, 150, 368)
CHIP_W, CHIP_H = 186, 32
CHIPS = [(PAD[0] + 8, PAD[1] + 8), (PAD[2] - 8 - CHIP_W, PAD[1] + 8), (PAD[0] + 8, PAD[3] - 8 - CHIP_H), (PAD[2] - 8 - CHIP_W, PAD[3] - 8 - CHIP_H)]

# PAD's own two columns stand on the box itself: (frame, [control rectangle])
STRIPS = [((28, 78, 157, 572), [(30, 80, 154, 208), (30, 214, 154, 480), (30, 500, 154, 562)]),
          ((627, 56, 756, 576), [(630, 58, 754, 154), (630, 160, 754, 342), (630, 346, 754, 516), (630, 520, 754, 574)])]

# SAMPLES page
BROWSER = (38, COL_TOP, 592, COL_BOT)
SLOTNAME = (150, 66, 580, 98)
SLOTINFO = (52, 99, 580, 125)
LINES = [(48, 126 + 48 * k, 580, 126 + 48 * k + 48) for k in range(7)]
BPATH = (52, 465, 580, 491)
BKEYS = [(48 + 107 * k, 500, 48 + 107 * k + 103, 564) for k in range(5)]     # UP DOWN OPEN BACK LOAD
STATUS = (466, 17, 1016, 47)

MAPBOX = (904, COL_TOP, 1242, COL_BOT)            # CORNERS: the pad drawn small with the four names
MAP = (914, 112, 1234, 532)
GUIDE_FRAME = (692, COL_TOP, 1242, COL_BOT)       # MANGLE and MOTION
INFO = [(704, 112, 1232, 160), (704, 220, 1232, 268)]

SUBTITLE = {"PAD": "one finger, four sounds", "SAMPLES": "pick a WAV for this slot", "CORNERS": "one or two sounds in every corner",
            "MANGLE": "two effects under the finger", "MOTION": "record it, loop it, let it ring", "MIX": "levels and age"}
WINDOW = {"CORNERS": (MAPBOX, "THE FOUR CORNERS"), "MANGLE": (GUIDE_FRAME, "WHAT X AND Y DO"), "MOTION": (GUIDE_FRAME, "HOW TO"),
          "SAMPLES": (BROWSER, "SLOT")}
GUIDE = {"MOTION": ["1  Tap REC on PAD.", "2  Draw. It starts with your finger.", "3  It loops by itself, in time.", "",
                    "Lift your finger and the Tail", "echoes away.", "", "WRITE, then 1 to 8, stores a memory."],
         "MANGLE": ["", "", "", "", "", "Pad Plays decides what the finger moves:", "the blend, these effects, or both.",
                    "When: with the Pad, Always, or Never."]}
NAMES = {"fxa": "EFFECT A", "fxb": "EFFECT B", "depa": "DEPTH A", "depb": "DEPTH B", "mlen": "LENGTH", "mspeed": "SPEED", "mdir": "DIRECTION",
         "mstep": "STEPS", "ttime": "TIME", "ttone": "TONE", "twide": "WIDE", "pplays": "PAD PLAYS", "trim": "OUT TRIM",
         "wow": "WOW", "noise": "NOISE", "corna": "CORNER A", "cornb": "CORNER B", "cornc": "CORNER C", "cornd": "CORNER D",
         "bx": "BLEND X", "by": "BLEND Y", "x": "MANGLE X", "y": "MANGLE Y", "blend": "BLEND", "pmove": "PADS MOVE", "tstart": "TOUCH PLAYS"}


def short(i, page):
    pid = PARAMS[i][0]
    if page == "MIX" and pid.startswith("level"):
        return "SLOT " + pid[5:]
    if page.startswith("SLOT"):
        return PARAMS[i][1].rsplit(" ", 1)[0].upper().replace("SOURCE", "SOUND")
    return NAMES.get(pid, PARAMS[i][1].upper())


def columns(page):
    """[(caption, frame rectangle, [(parameter index, cell rectangle)])] for a page's Q-Link columns."""
    if page == "PAD":
        out = [(cap, STRIPS[k][0], list(zip(ids, STRIPS[k][1]))) for k, (cap, ids) in enumerate(COLUMNS[page][:2])]
        for (cap, ids), a in zip(COLUMNS[page][2:], (797, 1029)):
            out.append((cap, (a, 14, a + 218, 576), [(i, (a + 2, 48 + 130 * r, a + 216, 48 + 130 * r + 126)) for r, i in enumerate(ids)]))
        return out
    if page.startswith("SLOT"):
        xs = [(600, 812), (815, 1027), (1030, 1242)]
    elif page == "MIX":
        xs = [(38, 336), (340, 638), (642, 940), (944, 1242)]
    elif page == "CORNERS":
        xs = [(36, 250), (253, 467), (470, 684), (687, 901)]
    elif page == "MOTION":
        xs = [(38, 340), (346, 648)]
    else:
        xs = [(36, 250), (253, 467), (470, 684)]
    return [(cap, (a, COL_TOP, b, COL_BOT), [(i, (a + 4, ROW0 + PITCH * r, b - 4, ROW0 + PITCH * r + PITCH - 2)) for r, i in enumerate(ids)])
            for (cap, ids), (a, b) in zip(COLUMNS[page], xs)]


def on_box(page, k):
    return page == "PAD" and k < 2


def is_key(i):
    return PARAMS[i][0] in ("hold", "motion", "pplays", "write")


def cells(page):
    """Every knob cell of a page."""
    return [q for _, _, col in columns(page) for q in col if not is_key(q[0]) and not (page == "PAD" and PARAMS[q[0]][0] == "tail")]


def parts(cell, page="x"):
    x0, y0, x1, y1 = cell
    w = x1 - x0
    mid = (x0 + x1) // 2
    if page == "PAD" and w < 140:                  # on the box: name over knob over glass
        return dict(knob=(mid, y0 + 62), name=(mid, y0 + 7), window=None if y1 - y0 < 100 else (x0 + 12, y0 + 100, x1 - 12, y0 + 100 + 28), size=22)
    if page == "PAD":
        return dict(knob=(x0 + 47, y0 + 64), name=(x0 + 100, y0 + 34), window=(x0 + 98, y0 + 54, x1 - 5, y0 + 96), size=24)
    if w >= 280:                                   # wide cells (MIX, MOTION): knob left, name and value right
        return dict(knob=(x0 + 56, y0 + 58), name=(x0 + 112, y0 + 26), window=(x0 + 108, y0 + 46, x1 - 8, y0 + 88), size=24)
    return dict(knob=(x0 + 42, y0 + 62), name=(x0 + 84, y0 + 30), window=(x0 + 82, y0 + 46, x1 - 2, y0 + 88), size=22)


def keys(page):
    """name -> (rectangle, text, colour, parameter id, button number, buttons in the group)"""
    out = {}
    if page == "PAD":
        for i, (x0, y0, x1, y1) in [q for _, _, col in columns(page) for q in col if is_key(q[0])]:
            pid = PARAMS[i][0]
            if pid == "motion":
                for k, t in enumerate(("OFF", "REC", "PLAY")):
                    out["motion%d" % k] = ((x0 + 6, y0 + 25 + 53 * k, x1 - 6, y0 + 25 + 53 * k + 48), t, ("ink", "rose", "green")[k], pid, k, 3)
            elif pid == "pplays":
                for k, t in enumerate(("BLEND", "MANGLE", "BOTH")):
                    out["plays%d" % k] = ((x0 + 6, y0 + 22 + 50 * k, x1 - 6, y0 + 22 + 50 * k + 48), t, ("teal", "amber", "violet")[k], pid, k, 3)
            elif pid == "hold":
                out[pid] = ((x0 + 6, y0 + 4, x1 - 6, y1 - 4), "HOLD", "coral", pid, 1, 1)
            else:
                out[pid] = ((x0 + 6, y0 + 3, x1 - 6, y1 - 3), "WRITE", "amber", pid, 1, 1)
        for k, q in enumerate(MEM):
            out["mem%d" % (k + 1)] = (q, str(k + 1), "ink", "mem", k + 1, 9)
    if page.startswith("SLOT"):
        n = int(page[4:])
        for k, (pid, t, colour) in enumerate((("brup", "UP", "ink"), ("brdown", "DOWN", "ink"), ("bropen", "OPEN", "teal"), ("brback", "BACK", "violet"), ("brload", "LOAD", "amber"))):
            out[pid] = (BKEYS[k], t, colour, pid, n if pid == "brload" else 1, 9 if pid == "brload" else 1)
        for k, q in enumerate(LINES):
            out["brpk%d" % (k + 1)] = (q, "", "ink", "brpk%d" % (k + 1), 1, 1)
    return out


# ---- the metal ------------------------------------------------------------------------------------------------------
def faces(plate):
    """[(outline (px, py, z) clockwise from the back left, [faces], (side, back, front) skirt width, skirt drop)] per box."""
    lo, mid, hi = 0.26, 0.42, RAISED
    if plate == "PAD":
        a, b, c, d, e, f = 28, 158, 166, 618, 626, 756
        t, u, v, w = TOP, 148, 566, FRONT
        up = hi + 0.15
        fx0, fy0, fx1, fy1 = FUNNEL
        out = [(a, t, lo), (b, t, mid), (c, t, up), (d, t, up), (e, t, mid), (f, t, lo), (f, w, lo), (e, w, mid), (b, w, mid), (a, w, lo)]
        fs = [[(a, t, lo), (b, t, mid), (b, u, mid), (b, v, mid), (b, w, mid), (a, w, lo)],
              [(e, t, mid), (f, t, lo), (f, w, lo), (e, w, mid), (e, v, mid), (e, u, mid)],
              [(c, t, up), (d, t, up), (d, u, hi), (c, u, hi)],
              [(b, t, mid), (c, t, up), (c, u, hi), (b, u, mid)], [(d, t, up), (e, t, mid), (e, u, mid), (d, u, hi)],
              [(b, u, mid), (c, u, hi), (c, v, hi), (b, v, mid)], [(d, u, hi), (e, u, mid), (e, v, mid), (d, v, hi)],
              [(b, v, mid), (c, v, hi), (b, w, mid)], [(d, v, hi), (e, v, mid), (e, w, mid)],
              [(c, v, hi), (d, v, hi), (e, w, mid), (b, w, mid)],
              [(c, u, hi), (d, u, hi), (fx1, fy0, hi), (fx0, fy0, hi)], [(d, u, hi), (d, v, hi), (fx1, fy1, hi), (fx1, fy0, hi)],
              [(d, v, hi), (c, v, hi), (fx0, fy1, hi), (fx1, fy1, hi)], [(c, v, hi), (c, u, hi), (fx0, fy0, hi), (fx0, fy1, hi)]]
        r = [(796, lo), (1016, 0.52), (1028, 0.52), (1248, lo)]
        t2, w2 = TOP, 566
        out2 = [(x, t2, z) for x, z in r] + [(x, w2, z) for x, z in reversed(r)]
        fs2 = [[(p[0], t2, p[1]), (q[0], t2, q[1]), (q[0], w2, q[1]), (p[0], w2, p[1])] for p, q in zip(r, r[1:])]
        return [(out, fs, (10, 8, 13), 0.15), (out2, fs2, (12, 8, 25), 0.27)]
    # one wide box: a flat top with the two sides falling away outside everything that is used
    a, b, c, d, t, w = 24, 36, 1244, 1256, 12, 576
    out = [(a, t, 0.46), (b, t, hi), (c, t, hi), (d, t, 0.46), (d, w, 0.46), (c, w, hi), (b, w, hi), (a, w, 0.46)]
    fs = [[(a, t, 0.46), (b, t, hi), (b, w, hi), (a, w, 0.46)], [(b, t, hi), (c, t, hi), (c, w, hi), (b, w, hi)],
          [(c, t, hi), (d, t, 0.46), (d, w, 0.46), (c, w, hi)]]
    return [(out, fs, (12, 6, 16), 0.20)]
