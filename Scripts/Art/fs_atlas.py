"""The texture atlas every Field Surveyor model shares: where each region, surface and colour cell sits.

The layout follows Field Architect's (its Scripts/Art/fa_atlas.py). One set of textures serves
every model, on instances of the game's own paintable material, so no shader of ours is cooked:

- Albedo (sRGB): colour.
- AOMasks (linear): R ambient occlusion, G primary paint, B secondary paint.
- MRE (linear): R metallic, G roughness, B emission mask.
- Normal: OpenGL style (green up); the Unreal import flips green for the engine.

Regions are drawn pictures: the station's radar scope, the front panel's stencilled labels, the
FICSIT wordmark, a knob's scale. Surfaces are worn materials that parts map onto by projection. Cells are flat
colours that small parts map into whole. Pixel rectangles are (x, y, width, height) with y down,
in an image of SIZE pixels. uv() turns a pixel point into Blender's UV (v up).
"""

SIZE = 2048

# The Survey Map's CRT palette (Source/FieldSurveyor/Private/Presentation/FSUiStyle.h), sRGB.
PHOSPHOR = (0x6B, 0xFF, 0x8E)
SCREEN = (0x04, 0x14, 0x0A)
AMBER = (0xFF, 0xB8, 0x3D)

REGIONS = {
    "scope": (0, 0, 512, 512),           # the station's round radar scope, filling the square
    "labels": (1024, 0, 512, 192),       # three stencilled labels, one under the other
    "logo": (0, 1088, 768, 192),         # the FICSIT wordmark on the hood's front, 4:1
    "dial": (768, 1088, 256, 256),       # a knob's printed scale: ticks round a 270 degree sweep
}

# The tablet's screen has textures of its own, the whole of them on its glass, so the game can draw
# the live map over them (AFSSurveyTablet): its picture and MRE at this size, and flat AOMasks and
# normal textures.
TABLET_SCREEN = (512, 384)
LABELS = ("COUPONS", "POWER", "PRINT")

# Worn surfaces, mapped by projection (blender_build.py's Part): each part's faces facing one way
# land together on a patch of the surface, a few pixels a centimetre. The narrow faces of a
# bevelled edge take the "_edge" surface, which is far more chipped.
SURFACES = {
    "primary": (0, 512, 512, 256),
    "primary_edge": (512, 512, 512, 256),
    "secondary": (1024, 512, 512, 256),
    "secondary_edge": (1536, 512, 512, 256),
    "steel": (0, 768, 512, 256),
    "dark_steel": (512, 768, 512, 256),
    "dark_steel_edge": (1024, 768, 512, 256),
    "rubber": (1536, 768, 512, 256),
    "plate": (1536, 0, 256, 128),        # a riveted maker's plate, stamped
}

# Which surfaces a part in a colour wears (flat faces, edge faces); other colours stay flat cells.
WORN = {
    "painted_primary": ("primary", "primary_edge"),
    "painted_secondary": ("secondary", "secondary_edge"),
    "steel": ("steel", "steel"),
    "dark_steel": ("dark_steel", "dark_steel_edge"),
    "rubber": ("rubber", "rubber"),
}

# Pixels a centimetre where a part's faces fit; bigger ones are squeezed to fit their surface.
WEAR_DENSITY = 4.0

CELL = 64
CELL_TOP = 1024
CELLS_PER_ROW = SIZE // CELL

# name: (albedo sRGB, (ao, primary, secondary), (metallic, roughness, emission)), all 0-255.
CELLS = {
    "painted_primary": ((180, 180, 180), (255, 255, 0), (0, 120, 0)),
    "painted_secondary": ((180, 180, 180), (255, 0, 255), (0, 120, 0)),
    "steel": ((150, 153, 158), (255, 0, 0), (255, 95, 0)),
    "dark_steel": ((58, 61, 66), (255, 0, 0), (220, 135, 0)),
    "rubber": ((30, 31, 33), (255, 0, 0), (0, 235, 0)),
    "bakelite": ((22, 20, 19), (255, 0, 0), (0, 70, 0)),          # the knobs, glossy black
    "chrome": ((210, 212, 215), (255, 0, 0), (255, 35, 0)),        # knob caps, the handle's grip ends
    "slot": ((6, 6, 7), (90, 0, 0), (0, 240, 0)),                  # the dark inside of a slot
    "dish": ((222, 224, 220), (255, 0, 0), (0, 150, 0)),           # the dish's face, matt white
    "cable": ((24, 24, 26), (255, 0, 0), (0, 160, 0)),
    "brass": ((190, 146, 78), (255, 0, 0), (255, 80, 0)),
    "glass_off": ((10, 22, 14), (255, 0, 0), (0, 20, 0)),          # dark CRT glass round the picture
    "lamp_amber": (AMBER, (255, 0, 0), (0, 60, 255)),              # on the amber glow slot
    "lamp_green": (PHOSPHOR, (255, 0, 0), (0, 60, 255)),           # on the green glow slot
    "red": ((196, 44, 36), (255, 0, 0), (0, 90, 0)),               # a knob's pointer, the feed horn's cap
    # A lamp's frosted lens, which the station lights by its material (AFSSurveyStation): pale
    # when off, the glow colour when on, so one lens serves every colour.
    "lamp_lens": ((176, 184, 172), (255, 0, 0), (0, 40, 255)),
    "power_yellow": ((232, 178, 28), (255, 0, 0), (0, 110, 0)),    # the ring round the power connector
    "paint_white": ((232, 230, 222), (255, 0, 0), (0, 150, 0)),    # a knob's pointer line
    # The pioneer's hands that hold the tablet (SM_FSTabletHands): work gloves, the suit's sleeve.
    "glove": ((54, 52, 50), (255, 0, 0), (0, 205, 0)),
    "glove_pad": ((30, 30, 31), (255, 0, 0), (0, 175, 0)),        # knuckle and finger pads
    "suit": ((186, 188, 184), (255, 0, 0), (0, 225, 0)),
    "suit_orange": ((228, 116, 36), (255, 0, 0), (0, 185, 0)),    # the glove's strap, the sleeve's cuff
}

# The screens: no paint, glossy glass; the emission mask is drawn with the picture.
GLASS_MASKS = (255, 0, 0)


def cell_rect(name):
    index = list(CELLS).index(name)
    assert index < CELLS_PER_ROW, "one row of cells: the surfaces start below it"
    return ((index % CELLS_PER_ROW) * CELL, CELL_TOP + (index // CELLS_PER_ROW) * CELL, CELL, CELL)


def uv(px, py):
    """A pixel point (y down) as a Blender UV (v up)."""
    return (px / SIZE, 1.0 - py / SIZE)


def cell_uv(name):
    """The centre of a colour cell, where every vertex of a part in that colour maps."""
    x, y, w, h = cell_rect(name)
    return uv(x + w / 2, y + h / 2)


def region_uv(name, s, t):
    """A point in a region, s across and t down (both 0-1), as a Blender UV."""
    x, y, w, h = REGIONS[name]
    # Two texels in from the edges, so filtering never reaches the next region.
    s = min(max(s, 0.0), 1.0)
    t = min(max(t, 0.0), 1.0)
    return uv(x + 2 + s * (w - 4), y + 2 + t * (h - 4))


def label_rect(index):
    """The pixel rectangle of one label in the labels region."""
    x, y, w, h = REGIONS["labels"]
    each = h // len(LABELS)
    return (x, y + index * each, w, each)


def check_layout():
    """Regions, surfaces and the cell row must not overlap."""
    rects = list(REGIONS.items()) + list(SURFACES.items())
    rects.append(("cells", (0, CELL_TOP, CELL * CELLS_PER_ROW, CELL)))
    for i, (a, (ax, ay, aw, ah)) in enumerate(rects):
        assert ax >= 0 and ay >= 0 and ax + aw <= SIZE and ay + ah <= SIZE, a
        for b, (bx, by, bw, bh) in rects[i + 1:]:
            assert ax + aw <= bx or bx + bw <= ax or ay + ah <= by or by + bh <= ay, (a, b)


check_layout()
