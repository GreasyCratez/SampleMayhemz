"""Sounds mode tile and Track Edit icon: our pad, its four corners lit in their colours, then tools/make_tile.py."""
import subprocess, sys
from pathlib import Path
import numpy as np
from PIL import Image
root = Path(__file__).resolve().parents[1]; sdk = root.parents[1]; sys.path.insert(0, str(root / "tools"))
import panel_geom as G
W, H = 810, 330
yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
im = np.zeros((H, W, 3), np.float32) + (20, 46, 39)
for k, c in enumerate(G.CORNER):
    cx, cy = (0 if k in (0, 2) else W), (0 if k < 2 else H)
    f = np.clip(1 - np.hypot((xx - cx) / (W * 0.62), (yy - cy) / (H * 0.95)), 0, 1)[..., None] ** 1.1
    im = im * (1 - f) + np.array(c, np.float32) * f
cell = (np.minimum(xx % 45, 44 - xx % 45) >= 3) & (np.minimum(yy % 41, 40 - yy % 41) >= 3)
im *= np.where(cell, 1.0, 0.55)[..., None]
(root / "build/tmp").mkdir(parents=True, exist_ok=True)
art = root / "build/tmp/tile_art.png"; Image.fromarray(im.clip(0, 255).astype(np.uint8)).save(art)
subprocess.run([sys.executable, str(sdk / "tools/make_tile.py"), str(root), "--background", str(art), "--accent", "ff2ed6be", "--font", str(root / "tools/fonts/TitilliumWeb-Black.ttf"), "--preview", str(root / "build/tmp/tile_grid.png")], check=True)

# the name on two lines, bigger than make_tile would set it
from PIL import ImageDraw, ImageFont, ImageFilter
S = 4
base = Image.open(art).resize((270 * S, 110 * S), Image.LANCZOS).convert("RGBA")
font = lambda s: ImageFont.truetype(str(root / "tools/fonts/TitilliumWeb-Black.ttf"), s * S)
glow = Image.new("RGBA", base.size); ink = Image.new("RGBA", base.size)
for text, size, y, colour in (("SAMPLE", 34, 34, (110, 255, 232)), ("MAYHEMZ", 40, 74, (255, 255, 255))):
    ImageDraw.Draw(glow).text((135 * S, y * S), text, font=font(size), fill=(0, 0, 0, 255), anchor="mm", stroke_width=3 * S)
    ImageDraw.Draw(ink).text((135 * S, y * S), text, font=font(size), fill=colour + (255,), anchor="mm")
glow = glow.filter(ImageFilter.GaussianBlur(3 * S)); glow.putalpha(glow.getchannel("A").point(lambda v: int(v * 0.8)))
base.alpha_composite(glow); base.alpha_composite(ink)
tile = base.resize((270, 110), Image.LANCZOS)
mask = Image.new("L", (270 * S, 110 * S)); ImageDraw.Draw(mask).rounded_rectangle((0, 0, 270 * S - 1, 110 * S - 1), 4 * S, fill=255)
tile.putalpha(mask.resize((270, 110), Image.LANCZOS)); tile.save(root / "browser_images/soundsmode.png")

# the Track Edit icon: all four corner colours, the white arrow
src = Image.open(art).convert("RGB")
quad = Image.new("RGB", (2, 2))
for k, c in enumerate(G.CORNER):
    quad.putpixel((k % 2, k // 2), tuple(c))
icon = quad.resize((64 * S, 64 * S), Image.BILINEAR).convert("RGBA")
d = ImageDraw.Draw(icon)
arrow = [(16, 28), (32, 28), (32, 18), (50, 32), (32, 46), (32, 36), (16, 36)]
d.line([(x * S, y * S) for x, y in arrow + arrow[:2]], fill=(10, 20, 18, 255), width=5 * S, joint="curve")
d.polygon([(x * S, y * S) for x, y in arrow], fill=(255, 255, 255, 255))
mask = Image.new("L", icon.size); ImageDraw.Draw(mask).ellipse((0, 0, 64 * S - 1, 64 * S - 1), fill=255); icon.putalpha(mask)
icon.resize((64, 64), Image.LANCZOS).save(root / "browser_images/trackedit.png")
