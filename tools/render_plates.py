"""Optional art bake (Blender 5.x), after python tools/panel_paint.py. The route is Mayhemz' render_plates.py (MIT):

    blender -b -P tools/render_plates.py -- --page "PAD|SAMPLES|CORNERS|MANGLE|MOTION|MIX|CAP" [--draft]
    python tools/render_all.py                            every page, two at a time

Writes tools/chassis/plate_<page>.png (checked in; the normal MPC build never runs Blender) and pointer_<page>.json:
where each knob's cap sits relative to its place on the panel. All geometry is original. Same route as Voxbotz, Velvetz and
Phazes (handbook references/synth-panel.md). Positions come from panel_geom.py in screen pixels; the camera is
orthographic, tilted G.TILT degrees, so the skin needs no anchors.
"""
import json
import math
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import panel_geom as G  # noqa: E402

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
DRAFT = "--draft" in ARGS
PAGE = ARGS[ARGS.index("--page") + 1]
CAP = PAGE == "CAP"               # the PAD box once more, with the fader's cap in the middle of its slot
PAGE = "PAD" if CAP else PAGE
SHOWN = "SLOT1" if PAGE == "SAMPLES" else PAGE    # the page whose controls this plate carries
OUT = TOOLS / "chassis"
T = math.radians(G.TILT)
ST, CT = math.sin(T), math.cos(T)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 40 if DRAFT else 280
scene.cycles.use_denoising = True
prefs = bpy.context.preferences.addons["cycles"].preferences
for backend in ("OPTIX", "CUDA", "HIP", "METAL"):
    try:
        prefs.compute_device_type = backend
        prefs.refresh_devices()
        if any(dev.type == backend for dev in prefs.devices):
            for dev in prefs.devices:
                dev.use = dev.type == backend
            scene.cycles.device = "GPU"
            break
    except (TypeError, RuntimeError):
        continue
scene.render.resolution_x, scene.render.resolution_y = G.W, G.H
scene.render.resolution_percentage = 100
scene.render.image_settings.color_mode = "RGB"
scene.world = bpy.data.worlds.new("Dim studio")
scene.world.use_nodes = True
scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.17, 0.18, 0.20, 1)
scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0.55
scene.view_settings.view_transform = "Standard"
scene.view_settings.look = "None"
scene.view_settings.exposure = 0.30


def wx(px):
    return (px - G.W / 2.0) / G.PPU


def wy(py, z):
    return ((G.H / 2.0 - py) / G.PPU - z * ST) / CT


C = Vector((0, -ST, CT))                          # towards the camera
UP = Vector((0, CT, ST))                          # up on the screen


def world(px, py, z):
    return Vector((wx(px), wy(py, z), z))


FACE = []                                         # (screen outline, a point of the plane, its normal)
for _, faces, *_ in G.faces(PAGE):
    for f in faces:
        w = [world(*p) for p in f]
        n = sum(((a - w[0]).cross(b - w[0]) for a, b in zip(w[1:], w[2:])), Vector())
        FACE.append(([p[:2] for p in f], w[0], (n if n.z > 0 else -n).normalized()))


def inside(x, y, poly):
    hit = False
    for (xa, ya), (xb, yb) in zip(poly, poly[1:] + poly[:1]):
        if (ya > y) != (yb > y) and x < (xb - xa) * (y - ya) / (yb - ya) + xa:
            hit = not hit
    return hit


def plane(px, py):
    """The sloped face under a screen point: (a point of it, its normal). Inside the funnel: the raised middle."""
    for poly, o, n in FACE:
        if inside(px, py, poly):
            return o, n
    if PAGE == "PAD" and inside(px, py, [(160, 140), (624, 140), (624, 570), (160, 570)]):
        return world(px, py, G.RAISED), Vector((0, 0, 1))
    raise SystemExit("no face under %s, %s" % (px, py))


def on(px, py, dz, pl):
    """The point dz above a plane that the camera sees at px, py."""
    o, n = pl
    p = world(px, py, 0.0)
    return p + C * ((dz - n.dot(p - o)) / n.dot(C))


def axes(pl):
    n = pl[1]
    ex = Vector((n.z, 0, -n.x)).normalized()
    return ex, n.cross(ex), n


def seat(o, px, py, pl, dz=0.0):
    """Stand a part that was made at the origin on a plane."""
    ex, ey, n = axes(pl)
    m = Matrix((ex, ey, n)).transposed().to_4x4()
    m.translation = on(px, py, dz, pl)
    o.matrix_world = m
    return o


def srgb(c):
    return tuple(((v / 255.0) / 12.92) if v / 255.0 <= 0.04045 else (((v / 255.0) + 0.055) / 1.055) ** 2.4 for v in c)


def material(name, color, metal=0.0, rough=0.4, coat=0.0, spec=None):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*color, 1)
    p.inputs["Metallic"].default_value = metal
    p.inputs["Roughness"].default_value = rough
    if coat:
        p.inputs["Coat Weight"].default_value = coat
        p.inputs["Coat Roughness"].default_value = 0.10
    if spec is not None:
        p.inputs["Specular IOR Level"].default_value = spec
    return m


def grain(m, scale, strength):
    nt = m.node_tree
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = scale
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = strength
    bump.inputs["Distance"].default_value = 0.01
    nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], nt.nodes["Principled BSDF"].inputs["Normal"])
    return m


PANEL = srgb(G.PANEL)
black = material("Knob black", (0.012, 0.012, 0.014), 0.0, 0.36, 0.25)
silver = material("Machined silver", (0.58, 0.59, 0.61), 1.0, 0.30)
satin = material("Satin silver", (0.40, 0.41, 0.43), 1.0, 0.50)
bezel = material("Funnel", (0.030, 0.033, 0.038), 0.0, 0.34, 0.25)
rubber = srgb(G.RUBBER)
captop = material("Knob cap", (0.011, 0.011, 0.013), 0.0, 0.48, 0.0, 0.35)
collar = material("Collar", (0.86, 0.88, 0.88), 1.0, 0.14)
nickel = material("Nickel", (0.74, 0.74, 0.72), 1.0, 0.24)
rim = material("Window rim", (0.006, 0.006, 0.007), 0.0, 0.28, 0.4)
slot = material("Slot", (0.002, 0.002, 0.003), 0.0, 0.8)


glass = material("Read-out glass", (0.010, 0.008, 0.006), 0.0, 0.42, 0.0, 0.18)
lens = material("Theatre glass", (0.006, 0.004, 0.006), 0.0, 0.45, 0.0, 0.05)
steel = material("Screw", (0.55, 0.55, 0.54), 1.0, 0.34)
base = material("Chassis", (0.010, 0.010, 0.011), 0.0, 0.6)
trim = material("Trim", (0.7, 0.7, 0.68), 1.0, 0.30)


def projected(m, picture, top_only=None, emit=0.0):
    """Project a picture of the whole screen from the camera, so print lies where it was drawn on any slope."""
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    mp = nt.nodes.new("ShaderNodeCombineXYZ")
    for k, (axis, size) in enumerate((((1, 0, 0), G.W), (tuple(UP), G.H))):
        dot, ma = nt.nodes.new("ShaderNodeVectorMath"), nt.nodes.new("ShaderNodeMath")
        dot.operation, ma.operation = "DOT_PRODUCT", "MULTIPLY_ADD"
        dot.inputs[1].default_value = axis
        ma.inputs[1].default_value, ma.inputs[2].default_value = G.PPU / size, 0.5
        nt.links.new(geo.outputs["Position"], dot.inputs[0])
        nt.links.new(dot.outputs["Value"], ma.inputs[0])
        nt.links.new(ma.outputs[0], mp.inputs[k])
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(str(OUT / picture))
    tex.extension = "EXTEND"
    tex.interpolation = "Cubic"
    nt.links.new(mp.outputs["Vector"], tex.inputs["Vector"])
    out = tex.outputs["Color"]
    if top_only is not None:                       # the walls stay the plain colour
        sep = nt.nodes.new("ShaderNodeSeparateXYZ")
        top = nt.nodes.new("ShaderNodeMapRange")
        top.inputs["From Min"].default_value, top.inputs["From Max"].default_value = 0.55, 0.90
        mix = nt.nodes.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        mix.inputs["A"].default_value = (*top_only, 1)
        nt.links.new(geo.outputs["Normal"], sep.inputs["Vector"])
        nt.links.new(sep.outputs["Z"], top.inputs["Value"])
        nt.links.new(top.outputs["Result"], mix.inputs["Factor"])
        nt.links.new(out, mix.inputs["B"])
        out = mix.outputs["Result"]
    nt.links.new(out, bsdf.inputs["Base Color"])
    if emit:
        nt.links.new(out, bsdf.inputs["Emission Color"])
        bsdf.inputs["Emission Strength"].default_value = emit
    return m


def finish(o, name, mat, bevel=0.0, segments=4):
    o.name = name
    o.data.materials.append(mat)
    if bevel:
        mod = o.modifiers.new("Rolled edge", "BEVEL")
        mod.width, mod.segments = bevel, segments
        normal = o.modifiers.new("Machined normals", "WEIGHTED_NORMAL")
        normal.keep_sharp = True
    return o


def box(name, loc, dims, mat, bevel=0.03, segments=4):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc)
    o = bpy.context.object
    o.dimensions = dims
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return finish(o, name, mat, bevel, segments)


def slab(name, x0, y0, x1, y1, z1, h, mat, bevel=0.03, segments=4, pl=None):
    """A block whose TOP face covers the screen rectangle x0 y0 x1 y1, z1 above the sloped face it stands on."""
    pl = pl or plane((x0 + x1) / 2.0, (y0 + y1) / 2.0)
    top = [on(x, y, z1, pl) for x, y in ((x0, y1), (x1, y1), (x1, y0), (x0, y0))]
    return finish(mesh(name, top + [p - pl[1] * h for p in top], [(0, 1, 2, 3), (7, 6, 5, 4)] + [(k, k + 4, (k + 1) % 4 + 4, (k + 1) % 4) for k in range(4)]), name, mat, bevel, segments)


def mesh(name, verts, faces):
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(v) for v in verts], [], faces)
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    scene.collection.objects.link(o)
    return o


def lathe(name, x, y, z0, profile, mat, flutes=0, depth=0.0, seg=240):
    """A turned part from (z, r, flute weight) rings; flutes > 0 cuts that many grooves where the weight is 1."""
    bm = bmesh.new()
    loops = []
    for zf, rf, kw in profile:
        loop = []
        for i in range(seg):
            a = i * math.tau / seg
            g = (0.5 - 0.5 * math.cos(flutes * a)) ** 1.6 if flutes else 0.0
            r = rf * (1.0 - depth * kw * g)
            loop.append(bm.verts.new((r * math.cos(a), r * math.sin(a), zf)))
        loops.append(loop)
    for la, lb in zip(loops, loops[1:]):
        for i in range(seg):
            j = (i + 1) % seg
            bm.faces.new((la[i], la[j], lb[j], lb[i]))
    bm.faces.new(loops[-1])
    bm.faces.new(list(reversed(loops[0])))
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    for f in me.polygons:
        f.use_smooth = len(f.vertices) == 4
    o = bpy.data.objects.new(name, me)
    o.location = (x, y, z0)
    scene.collection.objects.link(o)
    me.materials.append(mat)
    return o


R, KH = G.KNOB


def knob(px, py):
    """A machined silver knob: a ribbed skirt and a smooth waist, square on the slope it stands on."""
    pl, h = plane(px, py), KH
    parts = [lathe("Knob foot", 0, 0, 0, [(0, 1.0 * R, 0), (0.05 * h, 1.0 * R, 0), (0.06 * h, 0.9 * R, 0)], black),
             lathe("Knob grip", 0, 0, 0, [(0.04 * h, 0.96 * R, 0), (0.08 * h, 0.98 * R, 1), (0.52 * h, 0.95 * R, 1), (0.60 * h, 0.89 * R, 0), (0.64 * h, 0.78 * R, 0)],
                   silver, flutes=36, depth=0.07, seg=576),
             lathe("Knob waist", 0, 0, 0, [(0.60 * h, 0.76 * R, 0), (0.92 * h, 0.71 * R, 0), (0.98 * h, 0.67 * R, 0), (1.0 * h, 0.62 * R, 0)], silver),
             lathe("Knob cap", 0, 0, 0, [(0.99 * h, 0.63 * R, 0), (1.008 * h, 0.60 * R, 0), (1.004 * h, 0.40 * R, 0), (1.0 * h, 0.02 * R, 0)], satin)]
    for o in parts:
        seat(o, px, py, pl)
    ex, ey, n = axes(pl)
    flat = lambda v, k: [round(v.x * k * G.PPU, 2), round(-v.dot(UP) * k * G.PPU, 2)]
    return dict(at=flat(n, KH * 1.006), ax=flat(ex, R * G.CAP), ay=flat(ey, R * G.CAP))


def window(q):
    """A read-out: dark glass a little below a thin black rim."""
    x0, y0, x1, y1 = q
    slab("Well", x0 - 2, y0 - 2, x1 + 2, y1 + 2, 0.004, 0.02, slot, 0)
    slab("Glass", x0, y0, x1, y1, 0.012, 0.02, glass, 0)
    w, pl = 4, plane((x0 + x1) / 2, (y0 + y1) / 2)
    for a in ((x0 - w, y0 - w, x1 + w, y0), (x0 - w, y1, x1 + w, y1 + w), (x0 - w, y0 - w, x0, y1 + w), (x1, y0 - w, x1 + w, y1 + w)):
        slab("Rim", *a, 0.045, 0.06, rim, 0.014, 3, pl)


def body(outline, faces, skirt, drop):
    """The metal: the sloped faces, a skirt that breaks the edge, and straight walls down to the feet."""
    side, back, front = skirt
    xs, ys = [p[0] for p in outline], [p[1] for p in outline]
    ring = []
    for x, y, z in outline:
        px = x - side if x == min(xs) else x + side if x == max(xs) else x
        py = y - back if y == min(ys) else y + front if y == max(ys) else y
        ring.append(world(px, py, z - drop))
    verts, polys = [], []
    def add(ps):
        polys.append(tuple(range(len(verts), len(verts) + len(ps))))
        verts.extend(ps)
    for f in faces:
        add([world(*p) for p in f])
    top, foot = [world(*p) for p in outline], [Vector((p.x, p.y, G.DESK_Z + 0.10)) for p in ring]
    for k in range(len(outline)):
        j = (k + 1) % len(outline)
        add([top[k], top[j], ring[j], ring[k]])
        add([ring[k], ring[j], foot[j], foot[k]])
    o = finish(mesh("Body", verts, polys), "Body", panel_m)
    mod = o.modifiers.new("Folded edges", "BEVEL")
    mod.width, mod.segments, mod.limit_method, mod.angle_limit = 0.022, 4, "ANGLE", math.radians(3)
    mod.use_clamp_overlap = True
    for f in o.data.polygons:
        f.use_smooth = True
    o.modifiers.new("Machined normals", "WEIGHTED_NORMAL").keep_sharp = True
    mx = [p.x for p in ring]
    my = [p.y for p in ring]
    cx, cy, w, h = (min(mx) + max(mx)) / 2, (min(my) + max(my)) / 2, max(mx) - min(mx), max(my) - min(my)
    box("Feet", (cx, cy, G.DESK_Z + 0.06), (w - 0.16, h - 0.16, 0.13), base, 0.03)
    n = 0 if w > 11 else 4 if w > 6 else 2
    for k in range(n):                                          # the sockets at the back
        box("Socket", (cx + (k / (n - 1) - 0.5) * (w - 1.8), max(my) + 0.08, -0.16), (0.34, 0.26, 0.22), nickel, 0.05)


def funnel():
    """The four slopes from the raised middle down to the glass."""
    hi = G.RAISED
    a, b = G.FUNNEL, G.PAD
    r = lambda q, z: [world(q[0], q[1], z), world(q[2], q[1], z), world(q[2], q[3], z), world(q[0], q[3], z)]
    up, low = r(a, hi), r(b, hi - G.SINK)
    o = finish(mesh("Funnel", up + low, [(k, (k + 1) % 4, (k + 1) % 4 + 4, k + 4) for k in range(4)]), "Funnel", bezel)
    for f in o.data.polygons:                                   # an open shell: make every face look up
        if f.normal.z < 0:
            f.flip()
    pl = (world(400, 300, hi - G.SINK), Vector((0, 0, 1)))
    lights = projected(material("Lights", (0.01, 0.01, 0.02), 0.0, 0.42, 0.0, 0.10), "keys_pad.png", emit=0.35)
    slab("Pad", *G.PAD, 0.0, 0.05, lights, 0, pl=pl)


def area(name, loc, power, color, size, height, aim=(0, 0, 0.3)):
    bpy.ops.object.light_add(type="AREA", location=loc)
    o = bpy.context.object
    o.name = name
    o.rotation_euler = (Vector(aim) - o.location).to_track_quat("-Z", "Y").to_euler()
    o.data.energy, o.data.color = power, color
    o.data.shape = "RECTANGLE"
    o.data.size, o.data.size_y = size, height


# ---- the instrument -------------------------------------------------------------------------------------------------
def butcher_block():
    """tools/desk_wood.py's colour and relief, laid flat: oiled, not varnished (handbook references/desk-and-margins.md)."""
    m = material("Butcher block", (0.2, 0.1, 0.05), 0.0, 0.6, 0.10)
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    bsdf.inputs["Coat Roughness"].default_value = 0.34
    geo, mp = nt.nodes.new("ShaderNodeNewGeometry"), nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (1 / 18.0, 1 / 10.0, 1)
    mp.inputs["Location"].default_value = (0.5, 0.5, 0)
    nt.links.new(geo.outputs["Position"], mp.inputs["Vector"])
    tex = []
    for f in ("desk_albedo.png", "desk_height.png"):
        t = nt.nodes.new("ShaderNodeTexImage")
        t.image = bpy.data.images.load(str(OUT / f))
        nt.links.new(mp.outputs["Vector"], t.inputs["Vector"])
        tex.append(t)
    tex[1].image.colorspace_settings.name = "Non-Color"
    bump, rough = nt.nodes.new("ShaderNodeBump"), nt.nodes.new("ShaderNodeMapRange")
    bump.inputs["Strength"].default_value, bump.inputs["Distance"].default_value = 0.22, 0.012
    rough.inputs["To Min"].default_value, rough.inputs["To Max"].default_value = 0.68, 0.50
    nt.links.new(tex[0].outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(tex[1].outputs["Color"], bump.inputs["Height"])
    nt.links.new(tex[1].outputs["Color"], rough.inputs["Value"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    nt.links.new(rough.outputs["Result"], bsdf.inputs["Roughness"])
    return m


box("Desk", (0, 0, G.DESK_Z - 0.1), (18, 10, 0.2), butcher_block(), 0)
panel_m = grain(projected(material("Panel", PANEL, 0.15, 0.44, 0.10, 0.36), "print_%s.png" % PAGE.lower()), 300.0, 0.05)
for one in G.faces(PAGE):
    body(*one)
pointers = {}
for i, cell in G.cells(SHOWN):
    p = G.parts(cell, PAGE)
    pointers[str(i)] = knob(*p["knob"])
    if p["window"]:
        window(p["window"])
name = PAGE.lower()
if PAGE == "PAD":
    funnel()
    window(G.DISPLAY)
    window(G.FADER_GLASS)
    fx, top, bot = G.FADER
    slab("Fader slot", fx - 4, top, fx + 4, bot, 0.006, 0.02, slot, 0)
    if CAP:
        w, h, mid = *G.FADER_CAP, (top + bot) / 2
        slab("Fader cap", fx - w / 2, mid - h / 2, fx + w / 2, mid + h / 2, 0.26, 0.24, black, 0.05, 6)
        slab("Fader line", fx - w / 2 + 5, mid - 2, fx + w / 2 - 5, mid + 2, 0.266, 0.02, material("Line", srgb((236, 238, 240)), 0, 0.4), 0)
if PAGE == "SAMPLES":
    window((46, 126, 582, 458))
    window((46, 98, 582, 124))
    window((46, 464, 582, 490))
if PAGE == "MANGLE":
    for q in G.INFO:
        window(q)
caps = projected(material("Key rubber", rubber, 0.0, 0.62, 0.0, 0.25), "keys_%s.png" % name, top_only=rubber)
for kname, ((x0, y0, x1, y1), *_) in G.keys(SHOWN).items():
    if kname.startswith("brpk"):
        continue                                   # a line of the list: the glass itself is touched
    slab("Key well", x0 - 3, y0 - 3, x1 + 3, y1 + 3, 0.006, 0.02, slot, 0)
    slab("Key cap", x0, y0, x1, y1, 0.09, 0.11, caps, 0.035, 5)

area("Key softbox", (-8, 6, 15), 1150, (1.0, 0.98, 0.95), 9, 6)
area("Front fill", (2, -12, 9), 760, (1.0, 0.99, 0.97), 14, 4)
area("Right edge", (12, 2, 7), 380, (0.80, 0.90, 1.0), 4, 8)
area("Left slope light", (-13, 1, 3.0), 1900, (1.0, 0.98, 0.95), 2.5, 9)
area("Right slope light", (13, 0, 3.0), 90, (0.86, 0.93, 1.0), 2.5, 9)
area("Front slope light", (0, -11, 3.4), 90, (1.0, 0.99, 0.97), 15, 2)
area("Back strip", (0, 10, 7), 340, (1.0, 0.95, 0.88), 13, 1.2)

bpy.ops.object.camera_add(location=(0, -ST * 40, CT * 40), rotation=(T, 0, 0))
cam = bpy.context.object
cam.data.type = "ORTHO"
cam.data.ortho_scale = G.W / G.PPU
cam.data.clip_end = 500
scene.camera = cam

# per knob: where its cap's centre is from its place on the panel, and the cap's two half axes, in screen pixels
if not CAP:
    (OUT / ("pointer_%s.json" % name)).write_text(json.dumps(pointers, indent=1) + "\n")
scene.render.filepath = str(OUT / (("draft_%s.png" if DRAFT else "plate_%s.png") % ("cap" if CAP else PAGE.lower()).replace(" ", "")))
bpy.ops.render.render(write_still=True)
