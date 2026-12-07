"""The atlas's worn surfaces (fs_atlas.SURFACES), drawn the way the game's own buildings look after
years on site: paint chipped through to primer and bare steel (most on edges), scratches, grime
gathered in patches, a little rust on bare metal, rubber dusty and scuffed.

Each surface is drawn as float arrays: albedo, AOMasks and MRE (0-255, three channels) and a
height field, which make_textures.py turns into the normal map. Noise is seeded by the surface's
name, so every build draws the same pixels.

Copied from Field Architect's Scripts/Art/fa_wear.py; the maker's plate and WEAR differ, and the
surfaces Field Surveyor has no use for are left out.
"""
import math
import zlib

import numpy as np
from PIL import Image, ImageDraw

# How worn everything is: chips, scratches, scuffs, grime and rust all scale with it. 1 was the
# first pass, judged too much in the game (2026-12-04); 0.35 still scuffed the big side panels too
# much (2026-12-07). Field Architect's buildings wear more.
WEAR = 0.10

PAINT_ALBEDO = 180.0          # under the swatch colour: the same grey as the flat painted cells
PRIMER = (98.0, 86.0, 76.0)   # where paint has flaked to its undercoat
BARE = (152.0, 154.0, 158.0)  # steel under it all


def rng_for(name):
    return np.random.default_rng(zlib.crc32(name.encode()))


def blur(a, r):
    """Three box blurs of radius r (near a Gaussian), keeping the edges."""
    out = a.astype(np.float32)
    if r < 1:
        return out
    n = 2 * r + 1
    for _ in range(3):
        for axis in (0, 1):
            pad = [(0, 0), (0, 0)]
            pad[axis] = (r, r)
            c = np.cumsum(np.pad(out, pad, mode="edge"), axis=axis, dtype=np.float64)
            c = np.insert(c, 0, 0.0, axis=axis)
            size = out.shape[axis]
            hi = np.take(c, np.arange(n, n + size), axis=axis)
            lo = np.take(c, np.arange(0, size), axis=axis)
            out = ((hi - lo) / n).astype(np.float32)
    return out


def noise(rng, h, w, cells, octaves=4, gain=0.5, stretch=1.0):
    """fBm value noise, 0 to 1: cells across the width at its coarsest. stretch draws it out along
    the width (brushed metal)."""
    total = np.zeros((h, w), np.float32)
    amp, norm = 1.0, 0.0
    for octave in range(octaves):
        across = cells * 2 ** octave
        cw = max(2, int(round(across / stretch)))
        ch = max(2, int(round(across * h / w)))
        grid = rng.random((ch, cw)).astype(np.float32)
        total += amp * np.asarray(Image.fromarray(grid, "F").resize((w, h), Image.BICUBIC))
        norm += amp
        amp *= gain
    total /= norm
    lo, hi = np.percentile(total, 1), np.percentile(total, 99)
    return np.clip((total - lo) / (hi - lo), 0.0, 1.0)


def patches(field, cover, softness=0.015):
    """The highest `cover` share of a noise field, with a soft rim."""
    cut = np.quantile(field, 1.0 - max(cover, 1e-4))
    return np.clip((field - cut) / softness, 0.0, 1.0)


def scratches(rng, h, w, count, length, along=0.0, spread=0.35, width=1):
    """Thin, slightly bent strokes, mostly along the width; 0 to 1. count is at full wear."""
    img = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(img)
    for _ in range(max(1, round(count * WEAR))):
        x, y = rng.random() * w, rng.random() * h
        angle = along + rng.normal(0.0, spread) + (math.pi if rng.random() < 0.5 else 0.0)
        step = length * (0.3 + rng.random()) / 3
        points = [(x, y)]
        for _ in range(3):
            angle += rng.normal(0.0, 0.1)
            x, y = x + math.cos(angle) * step, y + math.sin(angle) * step
            points.append((x, y))
        d.line(points, fill=int(90 + rng.random() * 110), width=width)
    return np.asarray(img, np.float32) / 255.0


def rgb(value, h, w):
    return np.broadcast_to(np.asarray(value, np.float32), (h, w, 3)).copy()


def layers(h, w):
    return {"albedo": np.zeros((h, w, 3), np.float32), "masks": np.zeros((h, w, 3), np.float32),
            "mre": np.zeros((h, w, 3), np.float32), "height": np.zeros((h, w), np.float32)}


def grime_of(rng, h, w, amount=0.8):
    """Dirt gathered in patches, with a fine speckle: 0 clean to about 1 filthy (amount is at full
    wear)."""
    grime = noise(rng, h, w, 3, 5, 0.55)
    speckle = noise(rng, h, w, 90, 2)
    return np.clip(np.clip((grime - 0.55) / 0.4, 0.0, 1.0) ** 1.6 * amount * WEAR + (speckle - 0.5) * 0.06 * WEAR,
                   0.0, 1.0)


def painted(name, w, h, channel, edge):
    """Paint (the swatch colour, mask `channel` 1 or 2) over primer over steel. Flat faces carry
    a few chips and scratches; edge faces are knocked through in long runs."""
    rng = rng_for(name)
    out = layers(h, w)
    fine = noise(rng, h, w, 48, 3)
    chips = noise(rng, h, w, 10 if edge else 6, 5, 0.62)
    bare = patches(chips, (0.3 if edge else 0.025) * WEAR)
    rim = patches(chips, (0.42 if edge else 0.04) * WEAR, 0.01)
    scratched = scratches(rng, h, w, 80 if edge else 35, 70 if edge else 50)
    bare = np.maximum(bare, scratched * 0.7)
    primer = np.clip(rim - bare, 0.0, 1.0)
    paint = np.clip(1.0 - bare - primer, 0.0, 1.0)
    dirt = grime_of(rng, h, w, 0.5)

    steel = rgb(BARE, h, w) * (0.85 + 0.3 * fine[..., None])
    albedo = (paint[..., None] * (PAINT_ALBEDO + (fine[..., None] - 0.5) * 18.0)
              + primer[..., None] * np.asarray(PRIMER, np.float32) + bare[..., None] * steel)
    out["albedo"] = albedo * (1.0 - 0.35 * dirt[..., None]) * np.asarray((1.0, 0.98, 0.94), np.float32) ** dirt[..., None]
    out["masks"][..., 0] = 255.0 * (1.0 - 0.25 * dirt)
    out["masks"][..., channel] = 255.0 * paint
    out["mre"][..., 0] = 235.0 * bare
    out["mre"][..., 1] = paint * (112.0 + fine * 26.0) + primer * 205.0 + bare * 92.0 + dirt * 55.0
    out["height"] = paint * 1.0 + primer * 0.55 - scratched * 0.25 + (noise(rng, h, w, 4, 3) - 0.5) * 0.4
    return out


def steel(name, w, h, base, metallic, roughness, edge, rust_cover):
    """Bare metal: brushed, scratched (more on edges), rubbed bright where handled, rust here and
    there, grime."""
    rng = rng_for(name)
    out = layers(h, w)
    brushed = noise(rng, h, w, 80, 3, 0.5, stretch=14)
    fine = noise(rng, h, w, 48, 3)
    rubbed = patches(noise(rng, h, w, 5, 4), (0.4 if edge else 0.12) * WEAR, 0.2)
    scratched = scratches(rng, h, w, 90 if edge else 45, 45)
    rust_field = noise(rng, h, w, 9, 5, 0.62)
    rust = patches(rust_field, rust_cover * WEAR, 0.04)
    dirt = grime_of(rng, h, w, 0.5) * (1.0 - rubbed * 0.6)

    metal = rgb(base, h, w) * (0.9 + 0.2 * brushed[..., None])
    metal += rubbed[..., None] * 30.0 + scratched[..., None] * 30.0
    rusty = np.asarray((118.0, 62.0, 32.0), np.float32) * (0.7 + 0.5 * fine[..., None])
    albedo = metal * (1.0 - rust[..., None]) + rusty * rust[..., None]
    out["albedo"] = albedo * (1.0 - 0.38 * dirt[..., None])
    out["masks"][..., 0] = 255.0 * (1.0 - 0.3 * dirt)
    out["mre"][..., 0] = metallic * (1.0 - rust)
    rough = roughness + (brushed - 0.5) * 22.0 - rubbed * 30.0 - scratched * 35.0
    out["mre"][..., 1] = rough * (1.0 - rust) + 225.0 * rust + dirt * 45.0
    out["height"] = -scratched * 0.3 + rust * (0.3 + 0.4 * fine) + (brushed - 0.5) * 0.15
    return out


def rubber(name, w, h):
    """Black rubber, scuffed, with dust settled on it (dust is lighter than rubber)."""
    rng = rng_for(name)
    out = layers(h, w)
    fine = noise(rng, h, w, 40, 3)
    dust = grime_of(rng, h, w, 0.9)
    scuffs = blur(scratches(rng, h, w, 30, 40, width=3), 1)
    base = rgb((30.0, 31.0, 33.0), h, w) * (0.9 + 0.2 * fine[..., None])
    albedo = base + scuffs[..., None] * 26.0
    albedo = albedo * (1.0 - 0.55 * dust[..., None]) + np.asarray((86.0, 82.0, 76.0), np.float32) * 0.55 * dust[..., None]
    out["albedo"] = albedo
    out["masks"][..., 0] = 255.0
    out["mre"][..., 1] = 232.0 + dust * 18.0 - scuffs * 30.0
    out["height"] = -scuffs * 0.4 + (fine - 0.5) * 0.3
    return out


def maker_plate(name, w, h, bold, small):
    """A riveted aluminium plate, stamped with the maker and a serial number."""
    rng = rng_for(name)
    out = layers(h, w)
    brushed = noise(rng, h, w, 80, 3, 0.5, stretch=14)
    ink = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(ink)
    d.rectangle([8, 8, w - 9, h - 9], outline=255, width=2)
    d.text((w / 2, h * 0.36), "FIELD SURVEYOR", font=bold, fill=255, anchor="mm")
    d.line([(26, h * 0.55), (w - 26, h * 0.55)], fill=255, width=2)
    d.text((w / 2, h * 0.72), "RADAR WORKS  No. 0612", font=small, fill=255, anchor="mm")
    stamped = blur(np.asarray(ink, np.float32) / 255.0, 0)
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    rivets = np.zeros((h, w), np.float32)
    for rx, ry in ((16, 16), (w - 17, 16), (16, h - 17), (w - 17, h - 17)):
        r = np.hypot(x - rx, y - ry)
        rivets = np.maximum(rivets, np.clip(1.0 - (r / 7.0) ** 2, 0.0, 1.0))
    dirt = grime_of(rng, h, w, 0.6)
    metal = rgb((194.0, 197.0, 200.0), h, w) * (0.9 + 0.2 * brushed[..., None])
    albedo = metal * (1.0 - stamped[..., None]) + np.asarray((44.0, 44.0, 48.0), np.float32) * stamped[..., None]
    out["albedo"] = albedo * (1.0 - 0.4 * dirt[..., None]) * (1.0 - 0.25 * (rivets > 0)[..., None])
    out["masks"][..., 0] = 255.0 * (1.0 - 0.3 * dirt)
    out["mre"][..., 0] = 255.0 * (1.0 - stamped)
    out["mre"][..., 1] = 85.0 + (brushed - 0.5) * 20.0 + stamped * 120.0 + dirt * 50.0
    out["height"] = -stamped * 0.8 + np.sqrt(rivets) * 2.0
    return out


def draw(name, w, h, fonts):
    """The named surface (fs_atlas.SURFACES) as albedo, masks, MRE and height."""
    if name in ("primary", "primary_edge"):
        return painted(name, w, h, 1, name.endswith("_edge"))
    if name in ("secondary", "secondary_edge"):
        return painted(name, w, h, 2, name.endswith("_edge"))
    if name == "steel":
        return steel(name, w, h, (150.0, 153.0, 158.0), 255.0, 100.0, False, 0.015)
    if name in ("dark_steel", "dark_steel_edge"):
        return steel(name, w, h, (58.0, 61.0, 66.0), 220.0, 135.0, name.endswith("_edge"), 0.012)
    if name == "rubber":
        return rubber(name, w, h)
    if name == "plate":
        return maker_plate(name, w, h, *fonts)
    raise KeyError(name)


def normals(height, strength):
    """An OpenGL-style normal map (green up) from a height field, image rows running down."""
    smooth = blur(height, 1)
    dy, dx = np.gradient(smooth)
    n = np.dstack((-dx * strength, dy * strength, np.ones_like(smooth)))
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return n * 127.5 + 127.5
