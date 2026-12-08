"""Draws the atlas textures (see fs_atlas.py).

    python3 -I Scripts/Art/make_textures.py OUT_DIR

Writes T_FSAtlas_BC.png (albedo), T_FSAtlas_AOMasks.png, T_FSAtlas_MRE.png and T_FSAtlas_N.png; and
the tablet screen's own T_FSTabletScreen_BC.png and T_FSTabletScreen_MRE.png, with the flat
T_FSFlat_AOMasks.png and T_FSFlat_N.png beside them.
Needs Pillow and numpy.

The screens are drawn in the Survey Map's palette: a radar scope for the station, a corner of the
map for the tablet. Their emission mask follows the picture, so the lines glow and the glass
between them only a little. The worn surfaces are seeded noise, so every build draws the same
pixels.
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fs_atlas as A  # noqa: E402
import fs_wear as W  # noqa: E402

SS = 2  # supersampling for the drawn regions


def font(size):
    for path in ["/usr/share/fonts/google-roboto/Roboto-Bold.ttf",
                 "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans-Bold.ttf",
                 "/usr/share/fonts/liberation-sans-fonts/LiberationSans-Bold.ttf"]:
        if os.path.exists(path):
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()


def mono(size):
    for path in ["/usr/share/fonts/dejavu-sans-mono-fonts/DejaVuSansMono-Bold.ttf",
                 "/usr/share/fonts/liberation-mono-fonts/LiberationMono-Bold.ttf",
                 "/usr/share/fonts/google-roboto-mono-fonts/RobotoMono-Bold.ttf"]:
        if os.path.exists(path):
            return ImageFont.truetype(path, size)
    return font(size)


def phosphor_picture(glow):
    """A screen from its glow (0-1, float): albedo, emission mask and roughness. The glass is dark
    green where nothing is drawn; drawn lines are phosphor green, white-hot where brightest."""
    h, w = glow.shape
    # A soft bloom round each line, as on a real tube.
    bloom = np.asarray(Image.fromarray((glow * 255).astype(np.uint8), "L").filter(ImageFilter.GaussianBlur(3 * SS)),
                       np.float32) / 255.0
    light = np.clip(glow + bloom * 0.6, 0.0, 1.0)
    # Scanlines: every third row a little darker.
    rows = (np.arange(h) // SS) % 3 == 0
    light = light * np.where(rows[:, None], 0.82, 1.0)
    screen = np.asarray(A.SCREEN, np.float32)
    green = np.asarray(A.PHOSPHOR, np.float32)
    hot = np.asarray((220.0, 255.0, 228.0), np.float32)
    albedo = (screen + (green - screen) * np.clip(light, 0, 1)[..., None]
              + (hot - green) * np.clip(light - 0.85, 0, 1)[..., None] / 0.15)
    emission = 40.0 + 215.0 * light
    return albedo, emission


def vignette(h, w, strength=0.55):
    """1 in the middle, darker towards the corners: the tube's curve."""
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    r = np.hypot((x - w / 2) / (w / 2), (y - h / 2) / (h / 2))
    return np.clip(1.0 - strength * np.clip(r - 0.55, 0.0, 1.0) ** 1.5, 0.0, 1.0)


def scope():
    """The station's radar scope: range rings, bearings, the sweep arm with its fading trail, and
    a few blips just behind it. Outside the circle is dark glass."""
    n = 512 * SS
    c = n / 2
    radius = n / 2 - 6 * SS
    lines = Image.new("L", (n, n), 0)
    d = ImageDraw.Draw(lines)
    for k in (1, 2, 3, 4):
        r = radius * k / 4
        d.ellipse([c - r, c - r, c + r, c + r], outline=150 if k < 4 else 230, width=(2 if k < 4 else 4) * SS)
    d.line([(c - radius, c), (c + radius, c)], fill=90, width=SS)
    d.line([(c, c - radius), (c, c + radius)], fill=90, width=SS)
    for degree in range(0, 360, 5):
        a = math.radians(degree)
        long = degree % 30 == 0
        inner = radius * (0.9 if long else 0.95)
        d.line([(c + inner * math.cos(a), c + inner * math.sin(a)), (c + radius * math.cos(a), c + radius * math.sin(a))],
               fill=220 if long else 120, width=(3 if long else 1) * SS)
    glow = np.asarray(lines, np.float32) / 255.0

    # The sweep: an arm at ARM degrees (clockwise from north), its trail fading over TRAIL degrees.
    arm, trail = 52.0, 75.0
    y, x = np.mgrid[0:n, 0:n].astype(np.float32)
    r = np.hypot(x - c, y - c)
    bearing = (np.degrees(np.arctan2(x - c, -(y - c))) + 360.0) % 360.0
    behind = (arm - bearing) % 360.0
    inside = r <= radius
    wash = np.where(inside & (behind < trail), (1.0 - behind / trail) ** 2 * 0.45, 0.0)
    beam = np.where(inside, np.clip(1.0 - behind / 1.2, 0.0, 1.0) * (behind < 1.2), 0.0)
    glow = np.maximum(glow * 0.75, wash) + beam

    blips = Image.new("L", (n, n), 0)
    b = ImageDraw.Draw(blips)
    for at, distance, size in ((40, 0.62, 9), (20, 0.35, 7), (3, 0.8, 8), (-30, 0.5, 6), (-70, 0.7, 7), (150, 0.4, 5)):
        fade = ((arm - at) % 360.0) / 360.0
        strength = max(0.15, 1.0 - fade * 1.4)
        a = math.radians(at - 90.0)
        px, py = c + radius * distance * math.cos(a), c + radius * distance * math.sin(a)
        s = size * SS
        b.ellipse([px - s, py - s, px + s, py + s], fill=int(255 * strength))
    glow = np.maximum(glow, np.asarray(blips.filter(ImageFilter.GaussianBlur(SS)), np.float32) / 255.0)
    glow = np.clip(glow, 0.0, 1.0) * vignette(n, n, 0.3)

    albedo, emission = phosphor_picture(glow)
    outside = ~inside
    albedo[outside] = A.CELLS["glass_off"][0]
    emission[outside] = 0.0
    return albedo, emission


def tablet_screen():
    """The tablet's round screen as the game draws it live (AFSSurveyTablet), for the icon, the item
    on a belt and the moment before the first picture: the Survey Map round the player, who stays in
    the middle. A tile's corner crosses the view: the charted tile with contour lines and its name,
    the rest a dim grid; node markers; the player's dot with the way they look, and YOU. Over it,
    as on the station's scope, faint range rings and bearing ticks round the edge."""
    n = A.TABLET_SCREEN[0] * SS
    c = n / 2
    radius = n / 2 - 4 * SS
    lines = Image.new("L", (n, n), 0)
    d = ImageDraw.Draw(lines)
    # At the hand's zoom a tile is wider than the screen: its corner sits up and to the left.
    cx, cy = n * 0.36, n * 0.38
    tile = n * 1.3
    for hx, hy in ((cx + tile * 0.22, cy + tile * 0.24), (cx + tile * 0.5, cy + tile * 0.1)):
        for k in range(1, 7):
            rr = tile * 0.045 * k
            pts = []
            for step in range(60):
                a = step / 60 * 2 * math.pi
                wobble = 1.0 + 0.16 * math.sin(3 * a + k) + 0.08 * math.sin(5 * a + 2 * k)
                pts.append((hx + rr * wobble * math.cos(a), hy + rr * wobble * 0.75 * math.sin(a)))
            d.line(pts + pts[:1], fill=75, width=SS)
    quarter = tile / 4
    for k in range(-4, 8):
        x = cx + k * quarter
        y = cy + k * quarter
        if x < cx:
            d.line([(x, 0), (x, n)], fill=32, width=SS)
        else:
            d.line([(x, 0), (x, cy)], fill=32, width=SS)
        if y < cy:
            d.line([(0, y), (n, y)], fill=32, width=SS)
        else:
            d.line([(0, y), (cx, y)], fill=32, width=SS)
    d.line([(cx, 0), (cx, n)], fill=150, width=2 * SS)
    d.line([(0, cy), (n, cy)], fill=150, width=2 * SS)
    d.text((cx + 8 * SS, cy + 6 * SS), "C3", font=mono(18 * SS), fill=210, anchor="lt")
    s = 17 * SS
    for (u, v, kind) in ((0.7, 0.58, "ring"), (0.27, 0.72, "ring"), (0.7, 0.8, "square"), (0.56, 0.22, "dim")):
        px, py = n * u, n * v
        if kind == "square":
            d.rounded_rectangle([px - s, py - s, px + s, py + s], radius=3 * SS, outline=230, width=2 * SS)
        else:
            d.ellipse([px - s, py - s, px + s, py + s], outline=230 if kind == "ring" else 110, width=2 * SS)
        d.ellipse([px - s * 0.45, py - s * 0.45, px + s * 0.45, py + s * 0.45], fill=200 if kind == "ring" else 90)
    # Range rings and bearing ticks.
    for k in (1, 2):
        rr = radius * k / 3
        d.ellipse([c - rr, c - rr, c + rr, c + rr], outline=55, width=SS)
    for degree in range(0, 360, 10):
        a = math.radians(degree)
        long = degree % 30 == 0
        inner = radius * (0.9 if long else 0.94)
        d.line([(c + inner * math.cos(a), c + inner * math.sin(a)), (c + radius * 0.97 * math.cos(a), c + radius * 0.97 * math.sin(a))],
               fill=150 if long else 80, width=(2 if long else 1) * SS)
    # The player, in the middle, looking up and to the right.
    r = 6 * SS
    d.ellipse([c - r, c - r, c + r, c + r], fill=255)
    a = math.radians(-60)
    d.line([(c, c), (c + math.cos(a) * 26 * SS, c + math.sin(a) * 26 * SS)], fill=255, width=2 * SS)
    d.text((c + 12 * SS, c - 2 * SS), "YOU", font=mono(14 * SS), fill=255, anchor="lm")
    y, x = np.mgrid[0:n, 0:n].astype(np.float32)
    inside = np.hypot(x - c, y - c) <= radius
    glow = np.asarray(lines, np.float32) / 255.0 * vignette(n, n, 0.5)
    albedo, emission = phosphor_picture(glow)
    albedo[~inside] = A.CELLS["glass_off"][0]
    emission[~inside] = 0.0
    return albedo, emission


def dial():
    """A knob's printed scale: white ticks round a 270 degree sweep on dark steel, long ones at
    every tenth."""
    x, y, w, h = A.REGIONS["dial"]
    w, h = w * SS, h * SS
    ink = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(ink)
    cx, cy, r = w / 2, h / 2, w / 2
    for k in range(51):
        a = math.radians(135 + 270 * k / 50)
        long = k % 5 == 0
        r0 = r * (0.7 if long else 0.78)
        d.line([(cx + math.cos(a) * r0, cy + math.sin(a) * r0), (cx + math.cos(a) * r * 0.9, cy + math.sin(a) * r * 0.9)],
               fill=255, width=(4 if long else 2) * SS)
    d.arc([cx - r * 0.9, cy - r * 0.9, cx + r * 0.9, cy + r * 0.9], 135, 405, fill=255, width=2 * SS)
    paint = np.asarray(ink, np.float32) / 255.0
    steel = np.asarray(A.CELLS["dark_steel"][0], np.float32)
    white = np.asarray((228.0, 226.0, 218.0), np.float32)
    albedo = steel + (white - steel) * paint[..., None]
    mre = np.zeros((h, w, 3), np.float32)
    mre[..., 0] = 220.0 * (1.0 - paint)
    mre[..., 1] = 135.0 + 30.0 * paint
    return albedo, mre


def labels():
    """The front panel's stencilled labels: white paint on dark steel, a rule round each."""
    x, y, w, h = A.REGIONS["labels"]
    each = h // len(A.LABELS)
    albedo = np.zeros((h * SS, w * SS, 3), np.float32)
    mre = np.zeros((h * SS, w * SS, 3), np.float32)
    for index, text in enumerate(A.LABELS):
        ink = Image.new("L", (w * SS, each * SS), 0)
        d = ImageDraw.Draw(ink)
        d.rectangle([3 * SS, 3 * SS, w * SS - 4 * SS, each * SS - 4 * SS], outline=255, width=2 * SS)
        d.text((w * SS / 2, each * SS / 2), text, font=font(40 * SS), fill=255, anchor="mm")
        paint = np.asarray(ink, np.float32) / 255.0
        rows = slice(index * each * SS, (index + 1) * each * SS)
        steel = np.asarray(A.CELLS["dark_steel"][0], np.float32)
        white = np.asarray((228.0, 226.0, 218.0), np.float32)
        albedo[rows] = steel + (white - steel) * paint[..., None]
        mre[rows, :, 0] = 220.0 * (1.0 - paint)
        mre[rows, :, 1] = 135.0 + 40.0 * paint
    return albedo, mre


def logo():
    """The FICSIT wordmark for the hood's front: square-cut letters in the primary paint, so they
    take the building's swatch, on dark steel, with a painted rule round the plate."""
    x, y, w, h = A.REGIONS["logo"]
    w, h = w * SS, h * SS
    ink = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(ink)
    d.rectangle([5 * SS, 5 * SS, w - 6 * SS, h - 6 * SS], outline=255, width=3 * SS)
    tall = round(h * 0.56)
    stroke = round(tall * 0.21)
    cut = round(stroke * 0.8)       # the chamfer on a letter's turning corners
    gap = round(tall * 0.17)
    widths = {"F": 0.82, "I": stroke / tall, "C": 0.92, "S": 0.92, "T": 0.96}
    word = "FICSIT"
    total = sum(round(widths[c] * tall) for c in word) + gap * (len(word) - 1)
    left, top = (w - total) // 2, (h - tall) // 2

    def rect(x0, y0, x1, y1):
        d.rectangle([left + x0, top + y0, left + x1 - 1, top + y1 - 1], fill=255)

    def chamfer(cx, cy, dx, dy):
        """Cuts the corner at (cx, cy); (dx, dy) points into the letter."""
        cx, cy = left + cx, top + cy
        d.polygon([(cx - dx, cy - dy), (cx + dx * cut, cy - dy), (cx - dx, cy + dy * cut)], fill=0)

    middle = (tall - stroke) // 2
    for c in word:
        lw = round(widths[c] * tall)
        if c == "F":
            rect(0, 0, stroke, tall)
            rect(0, 0, lw, stroke)
            rect(0, middle, round(lw * 0.8), middle + stroke)
        elif c == "I":
            rect(0, 0, stroke, tall)
        elif c == "C":
            rect(0, 0, stroke, tall)
            rect(0, 0, lw, stroke)
            rect(0, tall - stroke, lw, tall)
            chamfer(0, 0, 1, 1)
            chamfer(0, tall, 1, -1)
        elif c == "S":
            rect(0, 0, lw, stroke)
            rect(0, 0, stroke, middle + stroke)
            rect(0, middle, lw, middle + stroke)
            rect(lw - stroke, middle, lw, tall)
            rect(0, tall - stroke, lw, tall)
            chamfer(0, 0, 1, 1)
            chamfer(lw, tall, -1, -1)
        elif c == "T":
            rect(0, 0, lw, stroke)
            rect((lw - stroke) // 2, 0, (lw + stroke) // 2, tall)
        left += lw + gap
    paint = np.asarray(ink, np.float32) / 255.0
    steel = np.asarray(A.CELLS["dark_steel"][0], np.float32)
    albedo = steel + (W.PAINT_ALBEDO - steel) * paint[..., None]
    masks = np.zeros((h, w, 3), np.float32)
    masks[..., 0] = 255.0
    masks[..., 1] = 255.0 * paint
    mre = np.zeros((h, w, 3), np.float32)
    mre[..., 0] = 220.0 * (1.0 - paint)
    mre[..., 1] = 135.0 - 15.0 * paint
    return albedo, masks, mre


def paste(image, array, rect):
    x, y, w, h = rect
    small = Image.fromarray(np.clip(array, 0, 255).round().astype(np.uint8), "RGB").resize((w, h), Image.LANCZOS)
    image.paste(small, (x, y))


def screen_layers(albedo, emission):
    """MRE for a screen: glossy glass, glowing as drawn."""
    mre = np.zeros(albedo.shape, np.float32)
    mre[..., 1] = 28.0
    mre[..., 2] = emission
    return mre


def main(out_dir):
    os.makedirs(out_dir, exist_ok=True)
    albedo = Image.new("RGB", (A.SIZE, A.SIZE), (128, 128, 128))
    masks = Image.new("RGB", (A.SIZE, A.SIZE), A.GLASS_MASKS)
    mre = Image.new("RGB", (A.SIZE, A.SIZE), (0, 200, 0))
    normal = Image.new("RGB", (A.SIZE, A.SIZE), (128, 128, 255))

    colour, emission = scope()
    paste(albedo, colour, A.REGIONS["scope"])
    paste(mre, screen_layers(colour, emission), A.REGIONS["scope"])
    colour, surface = dial()
    paste(albedo, colour, A.REGIONS["dial"])
    paste(mre, surface, A.REGIONS["dial"])
    colour, surface = labels()
    paste(albedo, colour, A.REGIONS["labels"])
    paste(mre, surface, A.REGIONS["labels"])
    colour, paint, surface = logo()
    for image, layer in ((albedo, colour), (masks, paint), (mre, surface)):
        paste(image, layer, A.REGIONS["logo"])

    for name, (colour, mask, surface) in A.CELLS.items():
        x, y, w, h = A.cell_rect(name)
        albedo.paste(colour, (x, y, x + w, y + h))
        masks.paste(mask, (x, y, x + w, y + h))
        mre.paste(surface, (x, y, x + w, y + h))

    # The worn surfaces. Masks and surface vary pixel by pixel there, so all four textures are
    # full size.
    fonts = (font(22), font(12))
    for name, (x, y, w, h) in A.SURFACES.items():
        drawn = W.draw(name, w, h, fonts)
        for image, layer in ((albedo, drawn["albedo"]), (masks, drawn["masks"]), (mre, drawn["mre"]),
                             (normal, W.normals(drawn["height"], 1.6))):
            image.paste(Image.fromarray(np.clip(layer, 0, 255).round().astype(np.uint8), "RGB"), (x, y))

    albedo.save(os.path.join(out_dir, "T_FSAtlas_BC.png"))
    masks.save(os.path.join(out_dir, "T_FSAtlas_AOMasks.png"))
    mre.save(os.path.join(out_dir, "T_FSAtlas_MRE.png"))
    normal.save(os.path.join(out_dir, "T_FSAtlas_N.png"))

    # The tablet's screen, and the flat textures beside it (fs_atlas.TABLET_SCREEN).
    size = A.TABLET_SCREEN
    colour, emission = tablet_screen()
    for name, layer in (("T_FSTabletScreen_BC", colour), ("T_FSTabletScreen_MRE", screen_layers(colour, emission))):
        screen = Image.new("RGB", size)
        paste(screen, layer, (0, 0) + size)
        screen.save(os.path.join(out_dir, name + ".png"))
    Image.new("RGB", (4, 4), A.GLASS_MASKS).save(os.path.join(out_dir, "T_FSFlat_AOMasks.png"))
    Image.new("RGB", (4, 4), (128, 128, 255)).save(os.path.join(out_dir, "T_FSFlat_N.png"))


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "Saved/Art")
