"""Builds Field Surveyor's models in Blender, exports them as FBX and renders their icons.

    blender -b --factory-startup --python Scripts/Art/blender_build.py -- TEXTURE_DIR OUT_DIR [--previews]

TEXTURE_DIR holds the atlas from make_textures.py. Writes into OUT_DIR:

- SM_FSSurveyStation.fbx: the cabinet, without its dish, which turns (AFSSurveyStation's DishPivot),
  nor its lamps, which the game lights
- SM_FSSurveyDish.fbx: the dish on its turntable, its pivot at the origin
- SM_FSSurveyLamp.fbx: a lamp's lens, its origin at its foot: one for each tile on the station's
  board, and the status beacon on its roof
- SM_FSSurveyTablet.fbx: the tablet, its origin under the middle of its feet
- IC_FSSurveyStation.png, IC_FSSurveyTablet.png: 1024 px icon renders (fit_icons.py sizes them)
- with --previews, Preview_*.png views for checking the look

Units are centimetres. Blender's axes are Unreal's with Y turned round (Unreal's importer flips
it): Unreal +X (forward) is Blender +X, Unreal +Y (right) is Blender -Y. Whoever uses the station
or holds the tablet stands at -X, so a reader facing a front sees Blender -Y on their right.

The parts and their mapping follow Field Architect's Scripts/Art/blender_build.py: metal, paint
and rubber take worn surfaces by projection; small parts map whole into a flat colour cell; the
screens and labels map their drawn region. Collision is UCX_ boxes; Unreal makes the LODs.
Numbers that the game code mirrors are marked "C++".
"""
import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fs_atlas as A  # noqa: E402

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
TEXTURES = os.path.abspath(ARGS[0] if len(ARGS) > 0 else "Saved/Art")
OUT = os.path.abspath(ARGS[1] if len(ARGS) > 1 else "Saved/Art")
PREVIEWS = "--previews" in ARGS

# The game's default swatch, for icons and previews (the game paints the real thing).
PRIMARY = (250 / 255, 149 / 255, 73 / 255)
SECONDARY = (95 / 255, 102 / 255, 140 / 255)
PAINT_GREY = 180  # the albedo under paint (fs_wear.PAINT_ALBEDO)

# Material slots, as unreal_import.py names their instances, with the textures each draws from. A
# lamp's lens is on LAMP_OFF, which the game swaps for a glowing one to light it. The tablet's glass
# is on SCREEN, on textures of its own, which the game draws the live map over.
ATLAS, GLOW, LAMP, LAMP_OFF, SCREEN = 0, 1, 2, 3, 4
ATLAS_TEXTURES = ("T_FSAtlas_BC", "T_FSAtlas_AOMasks", "T_FSAtlas_MRE", "T_FSAtlas_N")
SCREEN_TEXTURES = ("T_FSTabletScreen_BC", "T_FSFlat_AOMasks", "T_FSTabletScreen_MRE", "T_FSFlat_N")
SLOTS = (("MI_FSAtlas", None, ATLAS_TEXTURES), ("MI_FSAtlasGlow", A.PHOSPHOR, ATLAS_TEXTURES),
         ("MI_FSAtlasLamp", A.AMBER, ATLAS_TEXTURES), ("MI_FSLampOff", None, ATLAS_TEXTURES),
         ("MI_FSTabletScreen", A.PHOSPHOR, SCREEN_TEXTURES))

# ---------------------------------------------------------------- scene


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01
    scene.unit_settings.length_unit = "CENTIMETERS"
    return scene


def srgb_to_linear(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def atlas_materials():
    """The slots every model has, drawn as the game draws them with the default swatch: the atlas,
    and the atlas glowing green (the screens) or amber (the lamps). Paint tints the albedo under
    it, so grime shows through; ambient occlusion darkens it all."""
    made = []
    for name, glow, textures in SLOTS:
        mat = bpy.data.materials.get(name)
        if mat:
            made.append(mat)
            continue
        bc, masks, mre, normal = (bpy.data.images.load(os.path.join(TEXTURES, t + ".png"), check_existing=True)
                                  for t in textures)
        for image in (masks, mre, normal):
            image.colorspace_settings.name = "Non-Color"
        mat = bpy.data.materials.new(name)
        mat.use_nodes = True
        nodes, links = mat.node_tree.nodes, mat.node_tree.links
        nodes.clear()
        out = nodes.new("ShaderNodeOutputMaterial")
        bsdf = nodes.new("ShaderNodeBsdfPrincipled")
        links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

        def tex(image):
            node = nodes.new("ShaderNodeTexImage")
            node.image = image
            node.interpolation = "Linear"
            return node

        t_bc, t_masks, t_mre, t_normal = tex(bc), tex(masks), tex(mre), tex(normal)
        split_masks = nodes.new("ShaderNodeSeparateColor")
        split_mre = nodes.new("ShaderNodeSeparateColor")
        links.new(t_masks.outputs["Color"], split_masks.inputs["Color"])
        links.new(t_mre.outputs["Color"], split_mre.inputs["Color"])

        def multiply(factor, a, b):
            node = nodes.new("ShaderNodeMix")
            node.data_type = "RGBA"
            node.blend_type = "MULTIPLY"
            sock = {s.identifier: s for s in node.inputs}
            if isinstance(factor, float):
                sock["Factor_Float"].default_value = factor
            else:
                links.new(factor, sock["Factor_Float"])
            links.new(a, sock["A_Color"])
            if isinstance(b, tuple):
                sock["B_Color"].default_value = b + (1.0,)
            else:
                links.new(b, sock["B_Color"])
            return next(s for s in node.outputs if s.identifier == "Result_Color")

        neutral = srgb_to_linear(PAINT_GREY / 255)
        tint = lambda colour: tuple(srgb_to_linear(c) / neutral for c in colour)  # noqa: E731
        painted = multiply(split_masks.outputs["Green"], t_bc.outputs["Color"], tint(PRIMARY))
        painted = multiply(split_masks.outputs["Blue"], painted, tint(SECONDARY))
        links.new(multiply(1.0, painted, split_masks.outputs["Red"]), bsdf.inputs["Base Color"])
        links.new(split_mre.outputs["Red"], bsdf.inputs["Metallic"])
        links.new(split_mre.outputs["Green"], bsdf.inputs["Roughness"])
        bump = nodes.new("ShaderNodeNormalMap")
        links.new(t_normal.outputs["Color"], bump.inputs["Color"])
        links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
        if glow:
            links.new(t_bc.outputs["Color"], bsdf.inputs["Emission Color"])
            strength = nodes.new("ShaderNodeMath")
            strength.operation = "MULTIPLY"
            strength.inputs[1].default_value = 6.0
            links.new(split_mre.outputs["Blue"], strength.inputs[0])
            links.new(strength.outputs["Value"], bsdf.inputs["Emission Strength"])
        made.append(mat)
    return made


# ---------------------------------------------------------------- parts


class Part:
    """A piece of a model: a bmesh with UVs into the atlas and a material slot.

    A part in a worn colour (fs_atlas.WORN) takes it by projection: its faces facing much the same
    way land together on a patch of the surface, WEAR_DENSITY pixels a centimetre (squeezed if the
    part is bigger than the surface), at a place picked by WEAR_PLACES so no two parts wear alike.
    With edges, the narrow faces of a bevel take the surface's edge variant. Other colours map
    whole into their cell; uv maps each corner itself. paint(face) gives (cell, slot, uv) face by
    face, for parts of more than one colour.
    """

    def __init__(self, bm, cell=None, slot=ATLAS, uv=None, edges=False, paint=None):
        self.bm = bm
        layer = bm.loops.layers.uv.verify()
        bm.normal_update()
        worn = {}
        for face in bm.faces:
            face_cell, face_slot, face_uv = paint(face) if paint else (cell, slot, uv)
            face.material_index = face_slot
            surfaces = A.WORN.get(face_cell) or ((face_cell, face_cell) if face_cell in A.SURFACES else None)
            if surfaces:
                worn.setdefault(surfaces, []).append(face)
                continue
            for loop in face.loops:
                loop[layer].uv = A.cell_uv(face_cell) if face_cell else face_uv(loop.vert.co, face)
        for surfaces, faces in worn.items():
            project(faces, layer, surfaces, edges)

    @staticmethod
    def mapped(bm):
        """A part whose UVs and slots are already set."""
        part = Part.__new__(Part)
        part.bm = bm
        return part

    def transform(self, matrix):
        bmesh.ops.transform(self.bm, matrix=matrix, verts=self.bm.verts)
        return self


WEAR_PLACES = random.Random(612)  # the same places every build, as long as parts are made in order


def project(faces, layer, surfaces, edges):
    groups = {}
    for face in faces:
        n = face.normal
        axis = max(range(3), key=lambda i: abs(n[i]))
        groups.setdefault((axis, edges and abs(n[axis]) < 0.97), []).append(face)
    for (axis, edge), group in sorted(groups.items(), key=lambda item: item[0]):
        x, y, w, h = A.SURFACES[surfaces[1] if edge else surfaces[0]]
        a, b = ((1, 2), (0, 2), (0, 1))[axis]
        pa = [v.co[a] for f in group for v in f.verts]
        pb = [v.co[b] for f in group for v in f.verts]
        a0, b0 = min(pa), min(pb)
        sa, sb = max(max(pa) - a0, 1e-3), max(max(pb) - b0, 1e-3)
        swap = sb > sa  # the face's long side along the surface's long side
        across, down = (sb, sa) if swap else (sa, sb)
        margin = 3
        room_w, room_h = w - 2 * margin, h - 2 * margin
        scale = min(room_w / across, room_h / down, A.WEAR_DENSITY)
        ox = WEAR_PLACES.uniform(0, room_w - across * scale)
        oy = WEAR_PLACES.uniform(0, room_h - down * scale)
        for face in group:
            for loop in face.loops:
                da, db = loop.vert.co[a] - a0, loop.vert.co[b] - b0
                s, t = (db, da) if swap else (da, db)
                loop[layer].uv = A.uv(x + margin + ox + s * scale, y + margin + oy + t * scale)


def facing_frame(centre, facing, up=(0, 0, 1)):
    """A frame at centre whose Z is `facing`, Y as near `up` as it can be, and X the right hand of
    someone looking at it (towards -facing)."""
    facing = Vector(facing).normalized()
    up = Vector(up)
    up = (up - facing * up.dot(facing)).normalized()
    right = up.cross(facing)
    return Matrix.Translation(Vector(centre)) @ Matrix((right, up, facing)).transposed().to_4x4()


def box(size, centre, cell, bevel=0.8, slot=ATLAS):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=Vector(size), verts=bm.verts)
    if bevel > 0:
        bevel = min(bevel, min(size) * 0.3)
        bmesh.ops.bevel(bm, geom=list(bm.edges), offset=bevel, offset_type="OFFSET", segments=2, profile=0.5,
                        affect="EDGES", clamp_overlap=True)
    bmesh.ops.translate(bm, vec=Vector(centre), verts=bm.verts)
    return Part(bm, cell, slot, edges=bevel > 0)


def span(lo, hi):
    """A box's size and centre from its lowest and highest corners."""
    lo, hi = Vector(lo), Vector(hi)
    return tuple(hi - lo), tuple((lo + hi) / 2)


def block(lo, hi, cell, bevel=0.8, slot=ATLAS):
    size, centre = span(lo, hi)
    return box(size, centre, cell, bevel, slot)


def frame_along(p0, p1, up=(0, 0, 1)):
    """A frame at p0 with X towards p1 and Z as near `up` as it can be."""
    p0, p1 = Vector(p0), Vector(p1)
    x = (p1 - p0).normalized()
    z = Vector(up)
    z = (z - x * z.dot(x))
    if z.length < 1e-6:
        z = x.orthogonal()
    z.normalize()
    y = z.cross(x)
    return Matrix.Translation(p0) @ Matrix((x, y, z)).transposed().to_4x4()


def bar(p0, p1, width, height, cell, up=(0, 0, 1), bevel=0.4, overrun=0.0):
    """A square-cut bar from p0 to p1 (running on past each end by overrun): width across, height
    towards `up`."""
    length = (Vector(p1) - Vector(p0)).length + 2 * overrun
    part = box((length, width, height), (length / 2 - overrun, 0, 0), cell, bevel)
    return part.transform(frame_along(p0, p1, up))


def cylinder(p0, p1, radius, cell, segments=16, radius2=None, slot=ATLAS, caps=True):
    """A cylinder (or cone, with radius2) from p0 to p1."""
    p0, p1 = Vector(p0), Vector(p1)
    axis = p1 - p0
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=caps, cap_tris=False, segments=segments, radius1=radius,
                          radius2=radius if radius2 is None else radius2, depth=axis.length)
    rotation = Vector((0, 0, 1)).rotation_difference(axis.normalized()).to_matrix().to_4x4()
    bmesh.ops.transform(bm, matrix=Matrix.Translation((p0 + p1) / 2) @ rotation, verts=bm.verts)
    return Part(bm, cell, slot)


def globe(centre, radius, cell, slot=ATLAS, segments=12):
    """A sphere: a lamp's lens."""
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segments, v_segments=segments // 2 + 2, radius=radius)
    bmesh.ops.translate(bm, vec=Vector(centre), verts=bm.verts)
    return Part(bm, cell, slot)


def side_prism(outline, y0, y1, cell, bevel=0.6, slot=ATLAS):
    """An outline of (x, z) points drawn on the side, run across from y0 to y1: the cabinet's
    side panels and the shapes between them."""
    bm = bmesh.new()
    near = [bm.verts.new((x, y0, z)) for x, z in outline]
    far = [bm.verts.new((x, y1, z)) for x, z in outline]
    bm.faces.new(near)
    bm.faces.new(list(reversed(far)))
    n = len(outline)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new([near[i], near[j], far[j], far[i]])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if bevel > 0:
        bmesh.ops.bevel(bm, geom=list(bm.edges), offset=bevel, offset_type="OFFSET", segments=2, profile=0.5,
                        affect="EDGES", clamp_overlap=True)
    return Part(bm, cell, slot, edges=bevel > 0)


def lathe(profile, cell=None, segments=32, paint=None):
    """A closed outline of (r, h) points turned round the Z axis: points with r = 0 sit on the
    axis. Dishes, domes and rings."""
    bm = bmesh.new()
    angles = [2 * math.pi * k / segments for k in range(segments)]
    rings = []
    for r, h in profile:
        if r <= 1e-6:
            rings.append([bm.verts.new((0.0, 0.0, h))])
        else:
            rings.append([bm.verts.new((r * math.cos(a), r * math.sin(a), h)) for a in angles])
    for i in range(len(profile)):
        a, b = rings[i], rings[(i + 1) % len(profile)]
        if len(a) == 1 and len(b) == 1:
            continue
        for k in range(segments):
            k1 = (k + 1) % segments
            if len(a) == 1:
                bm.faces.new([a[0], b[k1], b[k]])
            elif len(b) == 1:
                bm.faces.new([a[k], a[k1], b[0]])
            else:
                bm.faces.new([a[k], a[k1], b[k1], b[k]])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return Part(bm, cell, paint=paint)


def tube(points, radius, cell, sides=8):
    """A round tube swept through points, capped: a handle, a cable."""
    points = [Vector(p) for p in points]
    bm = bmesh.new()
    tangent = (points[1] - points[0]).normalized()
    normal = tangent.orthogonal().normalized()
    rings = []
    for i, p in enumerate(points):
        ahead = (points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)]).normalized()
        turn = tangent.rotation_difference(ahead)
        normal = (turn @ normal).normalized()
        tangent = ahead
        side = tangent.cross(normal)
        rings.append([bm.verts.new(p + radius * (math.cos(k * 2 * math.pi / sides) * normal
                                                 + math.sin(k * 2 * math.pi / sides) * side))
                      for k in range(sides)])
    for r0, r1 in zip(rings, rings[1:]):
        for k in range(sides):
            bm.faces.new([r0[k], r0[(k + 1) % sides], r1[(k + 1) % sides], r1[k]])
    bm.faces.new(rings[0])
    bm.faces.new(list(reversed(rings[-1])))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return Part(bm, cell)


def decal(centre, facing, width, height, rect, thickness=0.3, back="dark_steel", slot=ATLAS, up=(0, 0, 1)):
    """A thin plate on a face, its front showing a pixel rectangle of the atlas upright to whoever
    faces it (a label, the maker's plate, a screen); `back` round its edges. Only the front takes
    `slot`."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=Vector((width, height, thickness)), verts=bm.verts)
    layer = bm.loops.layers.uv.verify()
    bm.normal_update()
    x, y, w, h = rect
    for face in bm.faces:
        front = face.normal.z > 0.9
        face.material_index = slot if front else ATLAS
        for loop in face.loops:
            co = loop.vert.co
            loop[layer].uv = (A.uv(x + 2 + (0.5 + co.x / width) * (w - 4), y + 2 + (0.5 - co.y / height) * (h - 4))
                              if front else A.cell_uv(back))
    facing = Vector(facing).normalized()
    bmesh.ops.transform(bm, matrix=facing_frame(Vector(centre) + facing * thickness / 2, facing, up), verts=bm.verts)
    return Part.mapped(bm)


def knob(base, facing, radius, length, pointer_turn=0.0):
    """A chunky bakelite knob on a face: a skirt, the grip, a chrome cap, a red pointer line."""
    facing = Vector(facing).normalized()
    base = Vector(base)
    top = base + facing * length
    frame = facing_frame(top, facing)
    pointer = (frame @ Matrix.Rotation(pointer_turn, 4, "Z")
               @ Matrix.Translation((0, radius * 0.45, 0.15)))
    return [cylinder(base, base + facing * length * 0.25, radius * 1.3, "bakelite", 20),
            cylinder(base, top, radius, "bakelite", 20, radius2=radius * 0.88),
            cylinder(top - facing * 0.2, top + facing * 0.15, radius * 0.55, "chrome", 16),
            box((0.5, radius * 0.7, 0.3), (0, 0, 0), "red", 0.0).transform(pointer)]


def bolt(at, facing, across=1.6, cell="dark_steel"):
    facing = Vector(facing).normalized()
    return cylinder(at, Vector(at) + facing * 0.6, across / 2, cell, 6)


def count_inside_out(bm):
    """Closed pieces whose faces point inwards (negative volume): the game would cull their outside."""
    bm.faces.index_update()
    seen = set()
    count = 0
    for start in bm.faces:
        if start.index in seen:
            continue
        island, stack = [], [start]
        seen.add(start.index)
        while stack:
            face = stack.pop()
            island.append(face)
            for edge in face.edges:
                for other in edge.link_faces:
                    if other.index not in seen:
                        seen.add(other.index)
                        stack.append(other)
        if not all(len(edge.link_faces) == 2 for face in island for edge in face.edges):
            continue
        volume = 0.0
        for face in island:
            first = face.verts[0].co
            for a, b in zip(face.verts[1:-1], face.verts[2:]):
                volume += first.dot(a.co.cross(b.co)) / 6.0
        count += volume < 0.0
    return count


def assemble(name, parts, collision=(), scale=1.0):
    """Joins parts into one mesh object, smooth-shaded by angle, with UCX_ boxes beside it.
    collision is (lowest corner, highest corner) pairs. The whole is scaled evenly at the end, so
    round parts stay round."""
    if scale != 1.0:
        for part in parts:
            part.transform(Matrix.Scale(scale, 4))
        collision = [(Vector(lo) * scale, Vector(hi) * scale) for lo, hi in collision]
    bm = bmesh.new()
    for part in parts:
        mesh = bpy.data.meshes.new("tmp")
        part.bm.to_mesh(mesh)
        part.bm.free()
        bm.from_mesh(mesh)
        bpy.data.meshes.remove(mesh)
    # Concave faces (the side panels' outline) are cut into triangles here, where Blender cuts
    # them right, not left to the importer.
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4], quad_method="BEAUTY",
                          ngon_method="BEAUTY")
    inside_out = count_inside_out(bm)
    if inside_out:
        print("FS_PROBLEM %s has %d closed parts facing inwards" % (name, inside_out))
    for edge in bm.edges:
        edge.smooth = edge.is_manifold and edge.calc_face_angle(0.0) <= math.radians(40)
    for face in bm.faces:
        face.smooth = True
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    for mat in atlas_materials():
        mesh.materials.append(mat)
    made = [obj]
    for i, (lo, hi) in enumerate(collision):
        size, centre = span(lo, hi)
        cbm = bmesh.new()
        bmesh.ops.create_cube(cbm, size=1.0)
        bmesh.ops.scale(cbm, vec=Vector(size), verts=cbm.verts)
        bmesh.ops.translate(cbm, vec=Vector(centre), verts=cbm.verts)
        cmesh = bpy.data.meshes.new("UCX_%s_%02d" % (name, i))
        cbm.to_mesh(cmesh)
        cbm.free()
        cobj = bpy.data.objects.new(cmesh.name, cmesh)
        cobj.display_type = "WIRE"
        cobj.hide_render = True
        bpy.context.scene.collection.objects.link(cobj)
        made.append(cobj)
    return made


# ---------------------------------------------------------------- the Survey Station

# An upright cabinet like an arcade machine, its user at -X. The side panels carry the arcade
# profile: the control board juts out at waist height, the round screen above it leans back under
# a hood. The numbers below are design units: the model is built at them, then scaled evenly by
# SCALE, 1.5, so it stands 2.85 m tall, 1.98 m wide and 1.2 m deep (C++: ArtScale, CabinetSize).
SCALE = 1.5
# Nothing reaches past the roof trim's sides, 0.99 m out, so two stations stand side by side 2 m
# apart (C++: ClearanceBox).
OUTER = 99.0 / SCALE
HALF_W = OUTER - 0.6           # the side panels' outer faces, under the trim
PANEL = 2.5                    # side panel thickness
INNER = HALF_W - PANEL         # the body between the panels
FRONT, BACK = -40.0, 40.0
TOP = 190.0
CAP = 2.5                      # the trim on top
HOOD_X, HOOD_BOTTOM = -46.0, 172.0
SCREEN_TOP = Vector((-27.0, 0.0, 167.0))
SCREEN_BOTTOM = Vector((-33.0, 0.0, 108.0))
PANEL_X, PANEL_FRONT_TOP, PANEL_FRONT_BOTTOM = -54.0, 98.0, 92.0
PANEL_UNDER = 86.0             # where the control board's underside meets the front
KICK = 8.0                     # the recessed plinth's height

SIDE_PROFILE = [(FRONT, 0.0), (BACK, 0.0), (BACK, TOP), (HOOD_X, TOP), (HOOD_X, HOOD_BOTTOM),
                (SCREEN_TOP.x, SCREEN_TOP.z), (SCREEN_BOTTOM.x, SCREEN_BOTTOM.z), (PANEL_X, PANEL_FRONT_TOP),
                (PANEL_X, PANEL_FRONT_BOTTOM), (FRONT, PANEL_UNDER)]

# The FICSIT wordmark's width on the hood's front, a quarter as tall.
LOGO_W = 56.0

# The work lights: a strip under the hood, shining down on the screen and the board, and one under
# the board, shining down on the front's slots (C++: HoodLightAt, DeskLightAt, and where each aims,
# HOOD_LIGHT_AIM and DESK_LIGHT_AIM). Each is a housing WORK_LIGHT_HALF either side of the middle,
# standing HOUSING off its panel; the game lights its lens with power and sets a spot light under it.
WORK_LIGHT_HALF = 48.0
HOUSING = 1.6

# The round CRT, centred on the leaning screen face (C++: ScreenDiameter, ScreenHeight).
SCREEN_RADIUS = 27.5
SCREEN_CENTRE_Z = 139.0

# The dish's turntable sits on a short mast on top (C++: DishPivotAt).
DISH_PIVOT = Vector((0.0, 0.0, 202.0))
# The power connector on the roof, at the back between the whips, facing up, as the game's machines
# carry theirs: the station can stand with its back to a wall. Wires attach at its tip (C++:
# PowerSocket). The dish's rim swings no lower than 10 over the roof, and only within 31 of the
# mast, so the connector stands 35 from it and 9 tall.
POWER_SOCKET = Vector((BACK - 5.0, 0.0, TOP + CAP + 9.0))

# The board's 6 x 6 tile lamps, one a tile of the Survey Map, lit when it is charted: column A (the
# west) at the user's left, row 1 (the north) up the slope by the screen. Each sits GRID_RISE above
# the board's slope line, GRID_PITCH from the next (C++: GridPitch, GridRise, TileLampTransform).
GRID_PITCH = 3.2
GRID_RISE = 2.3
# The status beacon on the roof's front corner, at the user's left: the lamp stretched by
# BEACON_SCALE into a tall dome (C++: StatusLampAt, StatusLampScale).
BEACON_SCALE = Vector((4.5, 4.5, 8.0))
BEACON_AT = Vector((HOOD_X + 9.0, 54.0, TOP + CAP + 3.0))
# The lamp's lens: LAMP_RADIUS across its foot, LAMP_HEIGHT tall.
LAMP_RADIUS = 1.2
LAMP_HEIGHT = 1.0


def underside(front, back, t):
    """A point t of the way from a downward panel's front edge (x, z) to its back edge, and the
    panel's outward normal: down, and a little towards the user."""
    front, back = Vector((front[0], 0, front[1])), Vector((back[0], 0, back[1]))
    d = (back - front).normalized()
    return front.lerp(back, t), Vector((d.z, 0, -d.x))


HOOD_LIGHT = underside((HOOD_X + 0.8, HOOD_BOTTOM), (SCREEN_TOP.x, SCREEN_TOP.z), 0.45)
DESK_LIGHT = underside((PANEL_X + 0.8, PANEL_FRONT_BOTTOM), (FRONT + 1, PANEL_UNDER), 0.5)
HOOD_LIGHT_AIM = Vector(((SCREEN_BOTTOM.x + 1 + PANEL_X + 0.8) / 2, 0, (SCREEN_BOTTOM.z + PANEL_FRONT_TOP) / 2))
DESK_LIGHT_AIM = Vector((FRONT + 1, 0, 50.0))


def screen_facing():
    along = (SCREEN_TOP - SCREEN_BOTTOM).normalized()
    return Vector((-along.z, 0.0, along.x))


def on_screen_face(z):
    t = (z - SCREEN_BOTTOM.z) / (SCREEN_TOP.z - SCREEN_BOTTOM.z)
    return SCREEN_BOTTOM.lerp(SCREEN_TOP, t)


def cabinet_body():
    """The side panels with their rubber edge, and the body between them."""
    parts = [side_prism(SIDE_PROFILE, INNER, HALF_W, "painted_primary", 0.8),
             side_prism(SIDE_PROFILE, -HALF_W, -INNER, "painted_primary", 0.8)]
    # The rubber edging (T-moulding) along each panel's front edge. The profile runs anticlockwise
    # (seen from -Y), so (d.z, -d.x) is the outward side of each edge.
    # It stops short of the floor by its overrun, which would poke through it.
    front_edge = SIDE_PROFILE[3:] + [(FRONT, 0.6)]
    for y in (INNER + PANEL / 2, -INNER - PANEL / 2):
        for (x0, z0), (x1, z1) in zip(front_edge, front_edge[1:]):
            d = Vector((x1 - x0, 0, z1 - z0)).normalized()
            out = Vector((d.z, 0, -d.x))
            parts.append(bar((x0, y, z0), (x1, y, z1), PANEL + 0.8, 2.2, "rubber", up=out, bevel=0.5, overrun=0.6))
    # The plinth, set back under the body; the lower body; the body behind the screen.
    parts.append(block((FRONT + 5, -INNER, 0), (BACK - 3, INNER, KICK), "dark_steel", 0.5))
    parts.append(block((FRONT + 1, -INNER, KICK), (BACK - 0.5, INNER, PANEL_UNDER), "painted_secondary", 0.8))
    parts.append(block((SCREEN_TOP.x, -INNER, PANEL_UNDER - 1), (BACK - 0.5, INNER, TOP - 0.5), "painted_secondary", 0.8))
    # The control board, sloping down towards the user, and its steel top plate.
    parts.append(side_prism([(FRONT + 1, PANEL_UNDER), (PANEL_X + 0.8, PANEL_FRONT_BOTTOM),
                             (PANEL_X + 0.8, PANEL_FRONT_TOP), (SCREEN_BOTTOM.x + 1, SCREEN_BOTTOM.z),
                             (SCREEN_BOTTOM.x + 1, PANEL_UNDER - 1)], -INNER, INNER, "painted_secondary", 0.6))
    p0, p1, n = slope()
    parts.append(bar(p0 + n * 0.5, p1 + n * 0.5, 2 * INNER - 3, 1.2, "dark_steel", up=n, bevel=0.3))
    # The hood over the screen, and the trim on top.
    parts.append(side_prism([(SCREEN_TOP.x, SCREEN_TOP.z), (HOOD_X + 0.8, HOOD_BOTTOM), (HOOD_X + 0.8, TOP - 0.5),
                             (SCREEN_TOP.x, TOP - 0.5)], -INNER, INNER, "painted_secondary", 0.6))
    parts.append(block((HOOD_X - 0.8, -OUTER, TOP), (BACK + 0.6, OUTER, TOP + CAP), "dark_steel", 0.6))
    # The FICSIT wordmark on the hood's front.
    parts.append(decal((HOOD_X + 0.8, 0, (HOOD_BOTTOM + TOP) / 2), (-1, 0, 0), LOGO_W, LOGO_W / 4, A.REGIONS["logo"]))
    return parts


def work_light(at, n):
    """A long steel housing across a panel's underside, its frosted lens on LAMP_OFF."""
    d = Vector((0, 1, 0))
    parts = [bar(at - d * WORK_LIGHT_HALF + n * HOUSING / 2, at + d * WORK_LIGHT_HALF + n * HOUSING / 2, 5.0, HOUSING,
                 "dark_steel", up=n, bevel=0.4)]
    length = 2 * WORK_LIGHT_HALF - 3.0
    p0 = at - d * length / 2 + n * (HOUSING + 0.2)
    lens = box((length, 2.8, 0.6), (length / 2, 0, 0), "lamp_lens", 0.2, slot=LAMP_OFF)
    parts.append(lens.transform(frame_along(p0, p0 + d * length, n)))
    for side in (-1, 1):
        parts.append(bolt(at + d * side * (WORK_LIGHT_HALF - 1.5) + n * HOUSING, n, 1.1))
    return parts


def work_lights():
    return work_light(*HOOD_LIGHT) + work_light(*DESK_LIGHT)


def light_source(light):
    """Where the game's spot light sits for a work light: just off its lens."""
    at, n = light
    return at + n * (HOUSING + 0.8)


def slope():
    """The control board's top: from the screen's foot down to its front edge (C++: SlopeTop,
    SlopeFront), and its normal."""
    p0 = Vector((SCREEN_BOTTOM.x + 1, 0, SCREEN_BOTTOM.z))
    p1 = Vector((PANEL_X + 0.8, 0, PANEL_FRONT_TOP))
    d = (p1 - p0).normalized()
    return p0, p1, Vector((d.z, 0, -d.x)) if d.z < 0 else Vector((-d.z, 0, d.x))


def tile_lamp_at(column, row):
    """Where the lamp for a tile stands on the board, and which way it faces."""
    p0, p1, n = slope()
    d = (p1 - p0).normalized()
    centre = p0.lerp(p1, 0.5)
    return centre + d * (row - 2.5) * GRID_PITCH + Vector((0, -1, 0)) * (column - 2.5) * GRID_PITCH + n * GRID_RISE, n


def screen_parts():
    """The bezel the screen sits in, the CRT's chrome ring and its domed glass, which shows the
    radar scope on the green glow slot; a speaker grille at its left and two gauges at its right."""
    facing = screen_facing()
    parts = [bar(SCREEN_BOTTOM + facing * -0.6, SCREEN_TOP + facing * -0.6, 2 * INNER, 2.0, "dark_steel",
                 up=facing, bevel=0.4)]
    centre = on_screen_face(SCREEN_CENTRE_Z) + facing * 0.4
    frame = facing_frame(centre, facing)
    r = SCREEN_RADIUS
    ring = lathe([(r - 0.2, -0.6), (r - 0.2, 2.2), (r + 1.0, 3.0), (r + 3.6, 3.0), (r + 5.0, 1.8), (r + 5.0, -0.6)],
                 "dark_steel", 48)
    parts.append(ring.transform(frame))

    def glass(face):
        if face.normal.z > 0.3:
            return None, GLOW, lambda co, _: A.region_uv("scope", 0.5 + co.x / (2 * r), 0.5 - co.y / (2 * r))
        return "glass_off", ATLAS, None

    dome = [(0.0, 2.0)] + [(r * k / 6, 2.0 - 1.8 * (k / 6) ** 2) for k in range(1, 7)] + [(r, -0.6), (0.0, -0.6)]
    parts.append(lathe(dome, segments=48, paint=glass).transform(frame))
    # Four bolts hold the ring's corners to the bezel.
    for a in (45, 135, 225, 315):
        local = Vector(((r + 8) * math.cos(math.radians(a)), (r + 8) * math.sin(math.radians(a)), 0.0))
        parts.append(bolt(frame @ local, facing))
    # The speaker grille, at the user's left of the screen.
    grille = on_screen_face(SCREEN_CENTRE_Z) + Vector((0, 50.0, 0)) + facing * 0.4
    gframe = facing_frame(grille, facing)
    parts.append(box((22.0, 38.0, 1.2), (0, 0, 0), "dark_steel", 0.4).transform(gframe))
    for k in range(9):
        y = -15.0 + k * 3.75
        parts.append(box((18.0, 1.3, 0.9), (0, y, 0.9), "steel", 0.2).transform(gframe))
    for sx, sy in ((-9.5, -17), (9.5, -17), (-9.5, 17), (9.5, 17)):
        parts.append(bolt(gframe @ Vector((sx, sy, 0.6)), facing, 1.2))
    # Two gauges at its right: a chrome bezel, a dark face and a red needle.
    for z, turn in ((SCREEN_CENTRE_Z + 11.0, 0.5), (SCREEN_CENTRE_Z - 11.0, -0.8)):
        gauge = on_screen_face(z) + Vector((0, -50.0, 0)) + facing * 0.4
        g = facing_frame(gauge, facing)
        parts.append(lathe([(0.0, 0.6), (7.0, 0.6), (7.6, 1.6), (8.6, 1.6), (9.2, 0.0), (0.0, 0.0)], "chrome", 32)
                     .transform(g))
        parts.append(cylinder(g @ Vector((0, 0, 0.5)), g @ Vector((0, 0, 0.7)), 6.9, "glass_off", 32))
        needle = g @ Matrix.Rotation(turn, 4, "Z") @ Matrix.Translation((0, 2.4, 0.9))
        parts.append(box((0.5, 5.0, 0.2), (0, 0, 0), "red", 0.0).transform(needle))
        parts.append(cylinder(g @ Vector((0, 0, 0.7)), g @ Vector((0, 0, 1.2)), 0.8, "chrome", 12))
    return parts


def push_button(at, n, cap, size=1.6):
    """A square push button in a steel collar."""
    frame = facing_frame(at, n)
    return [box((size * 2 + 1.2, size * 2 + 1.2, 0.8), (0, 0, 0.4), "steel", 0.3).transform(frame),
            box((size * 2, size * 2, 1.4), (0, 0, 1.3), cap, 0.4).transform(frame)]


def throw_lever(at, n, d, throw, ball):
    """A big lever in a slotted housing: its shaft leans `throw` radians down the slope."""
    parts = [bar(at - d * 4.5 + n * 0.6, at + d * 4.5 + n * 0.6, 4.0, 1.2, "dark_steel", up=n, bevel=0.3),
             bar(at - d * 3.5 + n * 1.25, at + d * 3.5 + n * 1.25, 1.2, 0.1, "slot", up=n, bevel=0.0)]
    pivot = at + n * 1.2
    shaft = (n * math.cos(throw) + d * math.sin(throw)).normalized()
    tip = pivot + shaft * 9.0
    parts.append(cylinder(pivot, tip, 0.5, "chrome", 10))
    parts.append(globe(tip, 1.5, ball, segments=14))
    return parts


def control_parts():
    """The control board: the 6 x 6 tile lamps in the middle (their sockets here, their lenses the
    game's lamps), chunky knobs, push buttons and toggles at the user's left, the sweep button with
    its amber lamp and four levers at their right."""
    p0, p1, n = slope()
    d = (p1 - p0).normalized()
    on = lambda t, y: p0.lerp(p1, t) + Vector((0, y, 0)) + n * 1.1  # noqa: E731
    parts = []
    # The tile lamps' plate, raised on the board, and a steel collar round each lamp.
    centre = p0.lerp(p1, 0.5)
    half = 3.0 * GRID_PITCH + 0.9
    parts.append(bar(centre - d * half + n * 1.5, centre + d * half + n * 1.5, 2 * half, 0.8, "dark_steel", up=n,
                     bevel=0.3))
    for row in range(6):
        for column in range(6):
            at, _ = tile_lamp_at(column, row)
            base = at - n * (GRID_RISE - 1.9)
            parts.append(cylinder(base, base + n * 0.7, LAMP_RADIUS + 0.35, "steel", 16))
    # At the user's left: a column of push buttons, three knobs, two toggles.
    for t, cap in ((0.28, "red"), (0.5, "bakelite"), (0.72, "chrome")):
        parts += push_button(on(t, 17.0), n, cap)
    for y, turn in ((28.0, 0.6), (40.0, -0.9), (52.0, 2.1)):
        parts += knob(on(0.5, y), n, 3.4, 4.2, turn)
    for t in (0.32, 0.68):
        base = on(t, 60.0)
        parts.append(cylinder(base, base + n * 1.0, 1.4, "steel", 12))
        lever = base + n * 1.0
        parts.append(cylinder(lever, lever + (n + Vector((-0.5, 0, 0))).normalized() * 3.6, 0.45, "chrome", 8,
                              radius2=0.35))
    # At their right: the sweep button, an amber dome in a steel collar, then four levers.
    button = on(0.5, -20.0)
    parts.append(cylinder(button, button + n * 1.4, 5.2, "steel", 24))
    parts.append(lathe([(0.0, 3.2), (2.4, 3.0), (3.6, 2.2), (4.2, 0.0), (0.0, 0.0)], segments=24,
                       paint=lambda face: ("lamp_amber", LAMP, None)).transform(facing_frame(button + n * 1.4, n)))
    for y, throw, ball in ((-31.0, -0.45, "red"), (-39.0, 0.2, "bakelite"), (-47.0, -0.45, "bakelite"),
                           (-55.0, 0.5, "red")):
        parts += throw_lever(on(0.5, y), n, d, throw, ball)
    return parts


def front_parts():
    """The front under the control board: the Coupon slot and the Power slot at either side, the
    Print tray in the middle, each with its label, and a vent grille low down."""
    face = FRONT + 1
    out = Vector((-1, 0, 0))
    parts = []
    # The Coupon slot (the user's left) and the Power slot (their right), each on a steel door.
    for y, label, lamp in ((34.0, 0, "lamp_amber"), (-34.0, 1, "lamp_green")):
        parts.append(block((face - 1.5, y - 11, 36), (face + 0.2, y + 11, 66), "dark_steel", 0.6))
        for dy in (-9, 9):
            for z in (38.5, 63.5):
                parts.append(bolt((face - 1.5, y + dy, z), out, 1.2))
        lx, ly, lw, lh = A.label_rect(label)
        parts.append(decal((face - 1.5, y, 60.5), out, 17.0, 2.1, (lx, ly, lw, lh)))
        lens = lamp == "lamp_amber" and LAMP or GLOW
        parts.append(globe((face - 1.7, y - 7.5 if y > 0 else y + 7.5, 55.0), 1.0, lamp, lens))
        if label == 0:
            # A card slot in a raised steel lip, and the cup that hands coupons back.
            parts.append(block((face - 2.6, y - 7, 49.5), (face - 1.4, y + 7, 53.5), "steel", 0.4))
            parts.append(block((face - 2.8, y - 5.5, 51.0), (face - 2.4, y + 5.5, 52.0), "slot", 0.0))
            parts.append(block((face - 2.4, y - 5, 40), (face - 1.4, y + 5, 46), "steel", 0.4))
            parts.append(block((face - 2.6, y - 4, 41), (face - 2.2, y + 4, 44.5), "slot", 0.0))
        else:
            # A round port that takes a slug or a shard.
            port = Vector((face - 1.5, y, 47.0))
            parts.append(cylinder(port, port + out * 1.6, 5.0, "steel", 24))
            parts.append(cylinder(port + out * 1.0, port + out * 1.8, 3.4, "slot", 24))
    # The Print tray: a letterbox with a shelf under it.
    parts.append(block((face - 1.2, -26, 71), (face + 0.2, 26, 80), "dark_steel", 0.5))
    parts.append(block((face - 1.6, -22, 75.0), (face - 1.1, 22, 76.4), "slot", 0.0))
    parts.append(block((face - 6.0, -24, 71.5), (face - 1.0, 24, 73.0), "steel", 0.4))
    lx, ly, lw, lh = A.label_rect(A.LABELS.index("PRINT"))
    parts.append(decal((face - 1.2, 0, 78.4), out, 13.0, 1.6, (lx, ly, lw, lh)))
    # The vent grille.
    for k in range(6):
        z = 14.0 + k * 3.0
        parts.append(bar((face, -52, z), (face, 52, z), 1.2, 1.6, "dark_steel", up=out, bevel=0.3))
    return parts


def power_connector():
    """The power connector on the roof: a bolted plate, the yellow ring and the post, wires at its
    tip."""
    up = Vector((0, 0, 1))
    base = TOP + CAP
    x = POWER_SOCKET.x
    parts = [block((x - 4.5, -9.0, base), (x + 4.5, 9.0, base + 1.6), "dark_steel", 0.5)]
    for dx, dy in ((-3.2, -7.2), (3.2, -7.2), (-3.2, 7.2), (3.2, 7.2)):
        parts.append(bolt((x + dx, dy, base + 1.6), up, 1.1))
    parts.append(cylinder((x, 0, base + 1.6), (x, 0, base + 2.4), 4.2, "power_yellow", 32))
    parts.append(cylinder((x, 0, base + 2.4), (x, 0, POWER_SOCKET.z - 0.6), 3.0, "steel", 24))
    parts.append(cylinder((x, 0, POWER_SOCKET.z - 0.6), POWER_SOCKET, 1.9, "brass", 16))
    return parts


def back_parts():
    """Two vented access panels, and the maker's plate on the side."""
    out = Vector((1, 0, 0))
    parts = []
    for y in (-45.0, 45.0):
        parts.append(block((BACK - 0.5, y - 14, 120), (BACK + 0.8, y + 14, 176), "painted_secondary", 0.5))
        for k in range(7):
            z = 130.0 + k * 5.5
            parts.append(bar((BACK + 0.8, y - 10, z), (BACK + 0.8, y + 10, z), 2.6, 1.2, "dark_steel", up=out,
                             bevel=0.3))
        for dy, dz in ((-12, 123), (12, 123), (-12, 173), (12, 173)):
            parts.append(bolt((BACK + 0.8, y + dy, dz), out, 1.2))
    # The maker's plate, on the panel at the user's right.
    parts.append(decal((14.0, -HALF_W, 34.0), (0, -1, 0), 22.0, 11.0, A.SURFACES["plate"], back="steel"))
    return parts


def whip_antenna(base):
    """A whip antenna on a sprung foot, a red ball on its tip."""
    base = Vector(base)
    up = Vector((0, 0, 1))
    return [cylinder(base, base + up * 3.0, 2.2, "dark_steel", 16),
            cylinder(base + up * 3.0, base + up * 7.0, 1.2, "steel", 12),
            cylinder(base + up * 7.0, base + up * 62.0, 0.5, "chrome", 8, radius2=0.2),
            globe(base + up * 62.0, 0.8, "red", segments=10)]


def top_parts():
    """The dish's mast, two whip antennas at the back corners with the power connector between them, a
    yagi on its own mast, and the status beacon's socket at the front corner."""
    base = TOP + CAP
    parts = [cylinder((DISH_PIVOT.x, 0, base), (DISH_PIVOT.x, 0, base + 1.6), 11.0, "dark_steel", 24),
             cylinder((DISH_PIVOT.x, 0, base), DISH_PIVOT, 5.5, "steel", 20)]
    for y in (56.0, -56.0):
        parts += whip_antenna((BACK - 6.0, y, base))
    parts += power_connector()
    # The yagi: out of the dish's reach as it turns.
    mast = Vector((22.0, -50.0, base))
    boom_z = base + 18.0
    parts.append(cylinder(mast, mast + Vector((0, 0, 1.6)), 3.0, "dark_steel", 16))
    parts.append(cylinder(mast, (mast.x, mast.y, boom_z), 1.1, "steel", 12))
    parts.append(cylinder((10.0, mast.y, boom_z), (34.0, mast.y, boom_z), 0.6, "steel", 10))
    for x, half in ((12.0, 9.0), (18.0, 8.0), (24.0, 7.0), (30.0, 6.0), (34.0, 5.0)):
        parts.append(cylinder((x, mast.y - half, boom_z), (x, mast.y + half, boom_z), 0.35, "chrome", 8))
    # The beacon's socket, and a wire cage round its lamp, which the game sets on the socket.
    foot = BEACON_AT - Vector((0, 0, 3.0))
    r = LAMP_RADIUS * BEACON_SCALE.x
    tall = LAMP_HEIGHT * BEACON_SCALE.z
    parts.append(cylinder(foot, foot + Vector((0, 0, 2.0)), r + 2.5, "dark_steel", 24))
    parts.append(cylinder(foot + Vector((0, 0, 2.0)), BEACON_AT + Vector((0, 0, 0.3)), r + 0.6, "steel", 24))
    for a in range(0, 360, 60):
        out = Vector((math.cos(math.radians(a)), math.sin(math.radians(a)), 0))
        parts.append(cylinder(BEACON_AT + out * (r + 0.5), BEACON_AT + out * (r + 0.5) + Vector((0, 0, tall * 0.8)),
                              0.3, "steel", 6))
        parts.append(cylinder(BEACON_AT + out * (r + 0.5) + Vector((0, 0, tall * 0.8)),
                              BEACON_AT + Vector((0, 0, tall + 0.6)), 0.3, "steel", 6))
    parts += wire_ring(BEACON_AT + Vector((0, 0, tall * 0.45)), r + 0.5, 0.3)
    return parts


def wire_ring(centre, radius, thickness, segments=24):
    """A thin level wire ring round a centre, as short cylinders."""
    centre = Vector(centre)
    at = [centre + Vector((radius * math.cos(2 * math.pi * k / segments), radius * math.sin(2 * math.pi * k / segments), 0))
          for k in range(segments)]
    return [cylinder(a, b, thickness, "steel", 6) for a, b in zip(at, at[1:] + at[:1])]


def survey_station():
    parts = (cabinet_body() + screen_parts() + control_parts() + front_parts() + back_parts() + top_parts()
             + work_lights())
    collision = (((FRONT, -HALF_W, 0), (BACK, HALF_W, TOP + CAP)),
                 ((PANEL_X, -HALF_W, PANEL_UNDER), (FRONT, HALF_W, SCREEN_BOTTOM.z)),
                 ((HOOD_X, -HALF_W, HOOD_BOTTOM), (FRONT, HALF_W, TOP + CAP)))
    return assemble("SM_FSSurveyStation", parts, collision, scale=SCALE)


def survey_lamp(lit=False):
    """A lamp's lens, its foot at the origin, facing +Z: off on LAMP_OFF, which the game swaps for a
    glowing slot. The lit one is for the icon and previews only."""
    lens = lathe([(0.0, LAMP_HEIGHT), (LAMP_RADIUS * 0.55, LAMP_HEIGHT * 0.92), (LAMP_RADIUS * 0.9, LAMP_HEIGHT * 0.6),
                  (LAMP_RADIUS, LAMP_HEIGHT * 0.2), (LAMP_RADIUS, 0.0), (0.0, 0.0)], segments=16,
                 paint=lambda face: ("lamp_lens", LAMP_OFF, None))
    made = assemble("SM_FSSurveyLamp" + ("_Lit" if lit else ""), [lens], scale=SCALE)
    if lit:
        made[0].data.materials[LAMP_OFF] = lit_material(A.PHOSPHOR)
    return made


# The work lights' warm white (C++: WorkLightColour), for the renders.
WORK_LIGHT = (255, 226, 178)


def lit_material(colour):
    """A lamp lit in a colour, as the game draws it with a glowing slot: for the renders only."""
    mat = bpy.data.materials.new("Lit")
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes["Principled BSDF"]
    linear = tuple(srgb_to_linear(c / 255) for c in colour) + (1.0,)
    bsdf.inputs["Base Color"].default_value = linear
    bsdf.inputs["Emission Color"].default_value = linear
    bsdf.inputs["Emission Strength"].default_value = 5.0
    bsdf.inputs["Roughness"].default_value = 0.3
    return mat


# ---------------------------------------------------------------- the dish

# A small dish on a turntable, its axis raised ELEVATION above the horizon, facing -X at rest; the
# station turns it round its pivot (the origin) during a sweep.
DISH_RADIUS = 32.0
DISH_DEPTH = 8.5
DISH_FOCUS = DISH_RADIUS ** 2 / (4 * DISH_DEPTH)
DISH_SHELL = 1.4
ELEVATION = math.radians(35)
HINGE_Z = 20.0


def survey_dish():
    parts = [cylinder((0, 0, 0), (0, 0, 1.4), 10.5, "steel", 32),
             cylinder((0, 0, 1.4), (0, 0, 5.0), 8.5, "dark_steel", 32),
             cylinder((0, 0, 5.0), (0, 0, HINGE_Z), 3.4, "steel", 16)]
    # The hinge: a block across the post's top, with a lug each side.
    parts.append(block((-3, -6.5, HINGE_Z - 2.5), (3, 6.5, HINGE_Z + 2.5), "dark_steel", 0.5))
    axis = Vector((-math.cos(ELEVATION), 0, math.sin(ELEVATION)))
    hinge = Vector((0, 0, HINGE_Z))
    vertex = hinge + axis * 4.0
    frame = facing_frame(vertex, axis)
    for y in (-5.0, 5.0):
        parts.append(bar(hinge + Vector((0, y, 0)), vertex + Vector((0, y, 0)), 2.0, 4.0, "dark_steel",
                         up=Vector((0, 0, 1)), bevel=0.3, overrun=1.5))
    # The bowl: a paraboloid shell, matt white inside, painted behind.
    steps = 12
    front = [(DISH_RADIUS * k / steps, (DISH_RADIUS * k / steps) ** 2 / (4 * DISH_FOCUS) + DISH_SHELL)
             for k in range(steps + 1)]
    rim = [(DISH_RADIUS + 1.0, DISH_DEPTH + DISH_SHELL), (DISH_RADIUS + 1.0, DISH_DEPTH - 0.6)]
    back = [(DISH_RADIUS * k / steps, (DISH_RADIUS * k / steps) ** 2 / (4 * DISH_FOCUS)) for k in range(steps, -1, -1)]

    def bowl(face):
        return ("dish" if face.normal.z > 0.25 else "painted_secondary"), ATLAS, None

    parts.append(lathe(front + rim + back, segments=40, paint=bowl).transform(frame))
    parts.append(cylinder(vertex - axis * 2.5, vertex + axis * 0.2, 6.0, "dark_steel", 20))
    # The feed horn at the focus, opening towards the bowl, on three struts from the rim.
    feed = vertex + axis * (DISH_FOCUS + DISH_SHELL)
    parts.append(cylinder(feed - axis * 3.0, feed + axis * 2.0, 3.6, "steel", 16, radius2=2.0))
    parts.append(cylinder(feed + axis * 2.0, feed + axis * 2.8, 2.0, "red", 16))
    for a in (90, 210, 330):
        local = Vector((DISH_RADIUS * 0.97 * math.cos(math.radians(a)), DISH_RADIUS * 0.97 * math.sin(math.radians(a)),
                        DISH_DEPTH + DISH_SHELL))
        parts.append(cylinder(frame @ local, feed - axis * 1.0, 0.55, "steel", 8))
    # A counterweight behind the hinge.
    parts.append(block((3, -5, HINGE_Z - 4), (10, 5, HINGE_Z + 1), "painted_secondary", 0.6))
    return assemble("SM_FSSurveyDish", parts, scale=SCALE)


# ---------------------------------------------------------------- the Survey Tablet

# A small CRT in a rounded, painted case with a carrying handle on top: a field gadget, its screen at
# -X towards whoever holds it. The screen is on the user's left, the knobs, lamp and speaker in a
# column at their right. The origin is under the middle of its feet (C++: TabletCentreZ is the
# case's middle, above it). The screen's glass shows its own texture whole (SCREEN), which the game
# draws the live map over.
CASE = Vector((12.0, 28.0, 19.0))   # depth (X), width (Y), height (Z)
CASE_RADIUS = 2.4
FEET = 0.8
CASE_MIDDLE_Z = FEET + CASE.z / 2   # C++: TabletCentreZ
# The glass, 4:3 as its texture, and the chrome frame round it.
GLASS = (12.4, 9.3)
GLASS_Y = 3.2
FRAME_BORDER = 0.9
# A knob's printed scale: its ticks stand clear of the knob's skirt.
DIAL_RADIUS = 2.32
# Where the game holds it before the camera, in Unreal's terms: its middle forward, right and down
# of the eye (cm), and its pitch and yaw (degrees), turned to face the eye (C++: HeldOffset,
# HeldTilt). For the first-person preview.
HELD_OFFSET = Vector((48.0, 0.0, -12.5))
HELD_TILT = (-22.0, 0.0)
# The handles: a steel bar standing off either side of the case, its grip straight for HANDLE_GRIP
# about the case's middle, then bent round into lugs on the side, HANDLE_RAIL above and below it.
HANDLE_OUT = 3.6       # the bar's axis from the case's side
HANDLE_RAIL = 6.5
HANDLE_BEND = 2.0
HANDLE_BAR = 0.6
GRIP_RADIUS = 1.15
# Where the fingers wrap the grip, index to little finger, about the case's middle.
FINGERS = ((3.3, 0.95, 228), (1.15, 1.0, 232), (-1.0, 0.95, 222), (-3.15, 0.85, 208))  # height, radius, tip angle


def rounded_box(size, centre, cell, radius, segments=6, slot=ATLAS):
    """A box with every edge and corner rounded, in segments fine enough that it shades smooth."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=Vector(size), verts=bm.verts)
    bmesh.ops.bevel(bm, geom=list(bm.edges), offset=min(radius, min(size) * 0.49), offset_type="OFFSET",
                    segments=segments, profile=0.5, affect="EDGES", clamp_overlap=True)
    bmesh.ops.translate(bm, vec=Vector(centre), verts=bm.verts)
    return Part(bm, cell, slot, edges=True)


def rounded_rect(w, h, r, per_corner=8):
    """The outline of a w x h rectangle with corners of radius r, anticlockwise, as (x, y) points."""
    r = min(r, w / 2 - 1e-3, h / 2 - 1e-3)
    points = []
    for cx, cy, a0 in ((w / 2 - r, h / 2 - r, 0), (-w / 2 + r, h / 2 - r, 90), (-w / 2 + r, -h / 2 + r, 180),
                       (w / 2 - r, -h / 2 + r, 270)):
        for k in range(per_corner + 1):
            a = math.radians(a0 + 90 * k / per_corner)
            points.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return points


def ring_frame(centre, facing, profile, cell, per_corner=8):
    """A rounded-rectangle frame standing off a face, in one piece, so nothing overlaps at its
    corners. profile is its cross-section as (width, height, corner radius, height off the face)
    loops: from its outer edge on the face, over its top, down to its inner edge; the face side
    closes it."""
    bm = bmesh.new()
    loops = [[bm.verts.new((x, y, z)) for x, y in rounded_rect(w, h, r, per_corner)] for w, h, r, z in profile]
    n = len(loops[0])
    for a, b in zip(loops, loops[1:] + loops[:1]):
        for k in range(n):
            bm.faces.new([a[k], a[(k + 1) % n], b[(k + 1) % n], b[k]])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bmesh.ops.transform(bm, matrix=facing_frame(centre, facing), verts=bm.verts)
    return Part(bm, cell)


def crt_glass(centre, facing, w, h, bulge, slot, nx=24, ny=18):
    """A tube's glass: a w x h sheet bulging `bulge` out in its middle, showing its slot's texture
    whole, upright to whoever faces it."""
    bm = bmesh.new()
    layer = bm.loops.layers.uv.verify()
    rows = [[bm.verts.new((w * (i / nx - 0.5), h * (j / ny - 0.5),
                           bulge * (1 - (2 * i / nx - 1) ** 2) * (1 - (2 * j / ny - 1) ** 2)))
             for i in range(nx + 1)] for j in range(ny + 1)]
    for j in range(ny):
        for i in range(nx):
            face = bm.faces.new([rows[j][i], rows[j][i + 1], rows[j + 1][i + 1], rows[j + 1][i]])
            face.material_index = slot
            for loop in face.loops:
                co = loop.vert.co
                loop[layer].uv = (0.5 + co.x / w, 0.5 + co.y / h)
    bmesh.ops.transform(bm, matrix=facing_frame(centre, facing), verts=bm.verts)
    return Part.mapped(bm)


def printed_disc(centre, facing, radius, rect, thickness=0.06, segments=48):
    """A thin disc on a face, its front showing a square pixel rectangle of the atlas (a knob's
    scale); its edge dark steel."""
    bm = bmesh.new()
    layer = bm.loops.layers.uv.verify()
    ring0 = [bm.verts.new((radius * math.cos(2 * math.pi * k / segments), radius * math.sin(2 * math.pi * k / segments), 0))
             for k in range(segments)]
    ring1 = [bm.verts.new((v.co.x, v.co.y, thickness)) for v in ring0]
    front = bm.faces.new(ring1)
    bm.faces.new(list(reversed(ring0)))
    for k in range(segments):
        bm.faces.new([ring0[k], ring0[(k + 1) % segments], ring1[(k + 1) % segments], ring1[k]])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    x, y, w, h = rect
    for face in bm.faces:
        for loop in face.loops:
            co = loop.vert.co
            loop[layer].uv = (A.uv(x + (0.5 + co.x / (2 * radius)) * w, y + (0.5 - co.y / (2 * radius)) * h)
                              if face is front else A.cell_uv("dark_steel"))
    bmesh.ops.transform(bm, matrix=facing_frame(centre, facing), verts=bm.verts)
    return Part.mapped(bm)


def fluted(base, facing, radius, height, flutes=18, depth=0.08, taper=0.92, segments=72, rings=4, cell="bakelite"):
    """A knob's grip: a short cylinder with `flutes` rounded grooves round it, a little narrower at
    the top."""
    bm = bmesh.new()
    loops = []
    for j in range(rings + 1):
        t = j / rings
        r0 = radius * (1 + (taper - 1) * t)
        loops.append([bm.verts.new((r * math.cos(a), r * math.sin(a), height * t))
                      for a, r in ((2 * math.pi * k / segments, r0 * (1 - depth * (0.5 + 0.5 * math.cos(flutes * 2 * math.pi * k / segments))))
                                   for k in range(segments))])
    for a, b in zip(loops, loops[1:]):
        for k in range(segments):
            bm.faces.new([a[k], a[(k + 1) % segments], b[(k + 1) % segments], b[k]])
    bm.faces.new(list(reversed(loops[0])))
    bm.faces.new(loops[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bmesh.ops.transform(bm, matrix=facing_frame(base, facing), verts=bm.verts)
    return Part(bm, cell)


def tablet_knob(base, facing, radius, turn):
    """A knob on its printed scale: a bakelite skirt with a chrome rim, a fluted grip, a flat top
    with a polished insert and a white pointer line, turned `turn` radians from straight up."""
    facing = Vector(facing).normalized()
    base = Vector(base)
    frame = facing_frame(base, facing)
    grip_h = radius * 1.05
    skirt_h = 0.4
    top_r = radius * 0.92
    parts = [printed_disc(base, facing, DIAL_RADIUS, A.REGIONS["dial"]),
             lathe([(0.0, 0.0), (radius * 1.3, 0.0), (radius * 1.3, skirt_h * 0.55), (radius * 1.18, skirt_h),
                    (0.0, skirt_h)], "bakelite", 40).transform(frame),
             lathe([(radius * 1.24, skirt_h * 0.5), (radius * 1.34, skirt_h * 0.5), (radius * 1.34, skirt_h * 0.62),
                    (radius * 1.24, skirt_h * 0.62)], "chrome", 40).transform(frame),
             fluted(base + facing * skirt_h, facing, radius, grip_h)]
    top = frame @ Matrix.Translation((0, 0, skirt_h + grip_h + 0.01))
    parts.append(lathe([(0.0, 0.36), (top_r * 0.86, 0.36), (top_r * 0.95, 0.3), (top_r, 0.16), (top_r, 0.0), (0.0, 0.0)],
                       "bakelite", 48).transform(top))
    parts.append(lathe([(0.0, 0.46), (top_r * 0.3, 0.44), (top_r * 0.34, 0.38), (top_r * 0.34, 0.3), (0.0, 0.3)],
                       "chrome", 24).transform(top))
    pointer = top @ Matrix.Rotation(turn, 4, "Z") @ Matrix.Translation((0, top_r * 0.62, 0.37))
    parts.append(box((0.18, top_r * 0.42, 0.06), (0, 0, 0), "paint_white", 0.0).transform(pointer))
    return parts


def limb(points, radii, cell, sides=12):
    """A round tube through points, its radius changing from point to point, with round ends: a
    finger, a sleeve."""
    points = [Vector(p) for p in points]
    bm = bmesh.new()
    tangent = (points[1] - points[0]).normalized()
    normal = tangent.orthogonal().normalized()
    rings = []
    for i, (p, r) in enumerate(zip(points, radii)):
        ahead = (points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)]).normalized()
        normal = (tangent.rotation_difference(ahead) @ normal).normalized()
        tangent = ahead
        side = tangent.cross(normal)
        rings.append([bm.verts.new(p + r * (math.cos(k * 2 * math.pi / sides) * normal
                                            + math.sin(k * 2 * math.pi / sides) * side)) for k in range(sides)])
    for r0, r1 in zip(rings, rings[1:]):
        for k in range(sides):
            bm.faces.new([r0[k], r0[(k + 1) % sides], r1[(k + 1) % sides], r1[k]])
    # Round ends: a cone of rings closing to a point.
    for ring, p, r, outward in ((rings[0], points[0], radii[0], -(points[1] - points[0]).normalized()),
                                (rings[-1], points[-1], radii[-1], (points[-1] - points[-2]).normalized())):
        last = ring
        for step in (0.45, 0.8):
            centre = p + outward * r * step
            shrink = math.sqrt(max(0.0, 1 - step * step))
            new = [bm.verts.new(centre + (v.co - p) * shrink) for v in ring]
            for k in range(sides):
                bm.faces.new([last[k], last[(k + 1) % sides], new[(k + 1) % sides], new[k]])
            last = new
        tip = bm.verts.new(p + outward * r)
        for k in range(sides):
            bm.faces.new([last[k], last[(k + 1) % sides], tip])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return Part(bm, cell)


def side_handle(side, middle_z):
    """One of the tablet's two handles, on the side towards +Y (1) or -Y (-1)."""
    wall = side * CASE.y / 2
    bar = side * (CASE.y / 2 + HANDLE_OUT)
    parts = []
    path = []
    for top in (1, -1):
        rail_z = middle_z + top * HANDLE_RAIL
        parts.append(rounded_box((3.0, 1.6, 2.4), (0, wall + side * 0.5, rail_z), "dark_steel", 0.6, 4))
        cap = Vector((0, wall + side * 1.3, rail_z))
        parts.append(lathe([(0.0, 0.3), (0.42, 0.28), (0.85, 0.12), (0.85, 0.0), (0.0, 0.0)], "chrome", 20)
                     .transform(facing_frame(cap, (0, side, 0))))
        # Out from the lug, round the bend, down (or up) to the grip's end.
        leg = [Vector((0, wall + side * 1.0, rail_z)), Vector((0, bar - side * HANDLE_BEND, rail_z))]
        for k in range(1, 12):
            a = math.radians(90 * k / 12)
            leg.append(Vector((0, bar - side * HANDLE_BEND * math.cos(a), rail_z - top * HANDLE_BEND * (1 - math.sin(a)))))
        leg.append(Vector((0, bar, rail_z - top * HANDLE_BEND)))
        path.append(leg)
    parts.append(tube(path[0] + list(reversed(path[1])), HANDLE_BAR, "steel", 18))
    # The grip, a groove for each finger.
    grip_l = 2 * (HANDLE_RAIL - HANDLE_BEND) - 0.6
    profile = [(0.0, -grip_l / 2)]
    for i in range(49):
        t = i / 48
        z = -grip_l / 2 + grip_l * t
        flare = max(0.0, 1 - min(t, 1 - t) * 10) * 0.2
        groove = min(abs(z - (f[0] - 0.0)) for f in FINGERS)
        profile.append((GRIP_RADIUS + 0.12 * min(1.0, groove / 1.05) - 0.06 + flare, z))
    profile.append((0.0, grip_l / 2))
    parts.append(lathe(profile, "rubber", 28).transform(Matrix.Translation((0, bar, middle_z))))
    return parts


def survey_tablet():
    c = Vector((0, 0, CASE_MIDDLE_Z))
    front = -CASE.x / 2
    out = Vector((-1, 0, 0))
    parts = [rounded_box(CASE, c, "painted_primary", CASE_RADIUS)]
    # The front plate, a little proud of the case, and four screws holding it.
    plate_w, plate_h = CASE.y - 2 * CASE_RADIUS + 0.6, CASE.z - 2 * CASE_RADIUS + 0.6
    face = front - 0.7
    parts.append(rounded_box((1.4, plate_w, plate_h), (front - 0.0, 0, c.z), "dark_steel", 0.7, 4))
    for sy in (1, -1):
        for sz in (1, -1):
            # On the plate's flat face, clear of its bevel (0.7 all round).
            at = Vector((face, sy * (plate_w / 2 - 1.3), c.z + sz * (plate_h / 2 - 1.3)))
            parts.append(lathe([(0.0, 0.28), (0.34, 0.24), (0.45, 0.1), (0.45, 0.0), (0.0, 0.0)], "chrome", 16)
                         .transform(facing_frame(at, out)))
    # The screen: the glass, bulging a little, in a one-piece chrome frame on a rubber gasket.
    gw, gh = GLASS
    screen = Vector((face, GLASS_Y, c.z + 0.5))
    fw, fh = gw + 2 * FRAME_BORDER, gh + 2 * FRAME_BORDER
    parts.append(ring_frame(screen, out, [(fw + 0.3, fh + 0.3, 1.2, 0.0), (fw + 0.3, fh + 0.3, 1.2, 0.08),
                                          (gw + 0.2, gh + 0.2, 0.45, 0.08), (gw + 0.2, gh + 0.2, 0.45, 0.0)], "rubber"))
    parts.append(ring_frame(screen + out * 0.08, out, [
        (fw, fh, 1.0, 0.0), (fw, fh, 1.0, 0.25), (fw - 0.12, fh - 0.12, 0.94, 0.48), (fw - 0.4, fh - 0.4, 0.8, 0.6),
        (gw + 0.6, gh + 0.6, 0.5, 0.6), (gw + 0.25, gh + 0.25, 0.4, 0.5), (gw, gh, 0.3, 0.3), (gw, gh, 0.3, 0.0)],
        "chrome"))
    parts.append(crt_glass(screen + out * 0.05, out, gw + 0.3, gh + 0.3, 0.32, SCREEN))
    # Under the screen, the FICSIT wordmark.
    parts.append(decal((face, GLASS_Y, c.z - (fh / 2 + 0.5 + plate_h / 2) / 2 + 0.5), out, 4.8, 1.2, A.REGIONS["logo"],
                       0.08))
    # The column at the user's right: the power lamp in a chrome bezel, two knobs on their scales,
    # the speaker's holes.
    column = -(plate_w / 2 - 3.4)
    lamp = Vector((face, column, c.z + 5.6))
    parts.append(lathe([(0.75, 0.0), (1.15, 0.0), (1.15, 0.3), (0.95, 0.5), (0.75, 0.42)], "chrome", 24)
                 .transform(facing_frame(lamp, out)))
    parts.append(globe(lamp + out * 0.15, 0.8, "lamp_green", GLOW, segments=16))
    # The scales may not overlap: their faces would fight.
    for z, turn in ((2.0, math.radians(35)), (-2.7, math.radians(-50))):
        parts += tablet_knob(Vector((face, column, c.z + z)), out, 1.2, turn)
    for i in (-1, 0, 1):
        for j in (0, 1):
            hole = Vector((face, column + i * 0.95, c.z - 5.6 - j * 0.85))
            parts.append(cylinder(hole - out * 0.1, hole + out * 0.04, 0.3, "slot", 12))
    # The tube's back: a rounded housing behind the case, a dark cap with vent slots.
    back = CASE.x / 2
    parts.append(rounded_box((4.0, 20.0, 14.0), (back + 1.2, 0, c.z), "painted_secondary", 1.6, 5))
    parts.append(rounded_box((1.6, 13.0, 8.4), (back + 3.4, 0, c.z), "dark_steel", 0.6, 4))
    for k in range(5):
        z = c.z - 2.8 + k * 1.4
        parts.append(rounded_box((0.4, 9.0, 0.5), (back + 4.2, 0, z), "slot", 0.2, 2))
    # The handles, one on either side for both hands: a steel bar bent round from two lugs, with a
    # rubber grip moulded for the fingers.
    for side in (1, -1):
        parts += side_handle(side, c.z)
    # Screws on the sides, between the handle's lugs, and rubber feet.
    for y in (CASE.y / 2, -CASE.y / 2):
        side = Vector((0, 1 if y > 0 else -1, 0))
        for x in (-3.2, 3.2):
            for z in (c.z,):
                parts.append(lathe([(0.0, 0.22), (0.3, 0.18), (0.38, 0.06), (0.38, 0.0), (0.0, 0.0)], "chrome", 14)
                             .transform(facing_frame((x, y, z), side)))
    for x in (-3.4, 3.4):
        for y in (-CASE.y / 2 + 3.0, CASE.y / 2 - 3.0):
            parts.append(lathe([(0.0, 0.0), (1.2, 0.0), (1.4, 0.2), (1.4, FEET), (1.1, FEET + 0.3), (0.0, FEET + 0.3)],
                               "rubber", 20).transform(Matrix.Translation((x, y, 0))))
    return assemble("SM_FSSurveyTablet", parts)


def tablet_hands():
    """The pioneer's gloved hands round the tablet's grips, as the player sees them holding it: a
    mesh of its own, held with the tablet (AFSSurveyTablet), so the tablet alone is the item on a
    belt and in its icon. Each hand has its thumb up and its fingers round the far side of its grip,
    the tips between grip and case, and the forearm reaching back down towards the player."""
    parts = []
    middle = CASE_MIDDLE_Z
    for side in (1, -1):
        out = Vector((0, side, 0))
        far = Vector((1, 0, 0))
        up = Vector((0, 0, 1))
        axis = Vector((0, side * (CASE.y / 2 + HANDLE_OUT), 0))

        def around(theta, r, z):
            t = math.radians(theta)
            return axis + r * (math.cos(t) * out + math.sin(t) * far) + up * (middle + z)

        knuckles = []
        for i, (z, r, tip) in enumerate(FINGERS):
            centre = GRIP_RADIUS + r + 0.05
            # From the knuckle on the grip's outer side round the far side, a little down as it goes.
            angles = [18, 45, 75, 105, 135, 165, 195, tip]
            points = [around(a, centre + (0.9 if a == 18 else 0.35 if a == 45 else 0.0), z - 0.35 * (a - 18) / 210)
                      for a in angles]
            radii = [r * 1.12, r * 1.06, r, r, r * 0.97, r * 0.94, r * 0.9, r * 0.86]
            parts.append(limb(points, radii, "glove", 12))
            # A grippy pad over the fingertip.
            pad = [points[-1] + (points[-2] - points[-1]) * t for t in (1.1, 0.55, 0.0)]
            parts.append(limb(pad, [r * 0.93, r * 0.93, r * 0.89], "glove_pad", 12))
            knuckles.append(around(18, centre + 0.9, z))
        # The hand's own frame: across it from index to little finger, along it towards the wrist,
        # and out of its back.
        across = (knuckles[-1] - knuckles[0]).normalized()
        along = out * 0.17 - far * 0.98 - up * 0.62
        along = (along - across * along.dot(across)).normalized()
        back = along.cross(across)
        if back.dot(out) < 0:
            back = -back
        knuckle_row = (knuckles[0] + knuckles[-1]) / 2
        length, width, thick = 9.0, 9.2, 3.1
        palm_at = knuckle_row + along * (length / 2 - 0.6) - back * 0.35
        frame = Matrix((along, across, back)).transposed()
        if frame.determinant() < 0:
            frame = Matrix((along, -across, back)).transposed()
        frame = Matrix.Translation(palm_at) @ frame.to_4x4()
        palm = rounded_box((length, width, thick), (0, 0, 0), "glove", 1.4, 5)
        # Narrower at the wrist than across the knuckles.
        for v in palm.bm.verts:
            v.co.y *= 1.0 - 0.3 * max(0.0, (v.co.x + length / 2) / length)
        parts.append(palm.transform(frame))
        # The thumb: from the ball of the thumb, round the grip's near side, over the index finger.
        index_z = FINGERS[0][0]
        ball = palm_at - across * (width / 2 - 1.6) + along * 0.6 - back * 0.9
        parts.append(globe(ball, 2.1, "glove", segments=14))
        thumb = [ball + (around(330, GRIP_RADIUS + 1.6, index_z + 0.9) - ball) * 0.35,
                 around(318, GRIP_RADIUS + 1.25, index_z + 0.85), around(285, GRIP_RADIUS + 1.08, index_z + 0.75),
                 around(255, GRIP_RADIUS + 1.04, index_z + 0.7), around(232, GRIP_RADIUS + 1.02, index_z + 0.6)]
        parts.append(limb(thumb, [1.35, 1.2, 1.1, 1.02, 0.95], "glove", 12))
        parts.append(globe(around(282, GRIP_RADIUS + 1.12, index_z + 0.75), 1.08, "glove_pad", segments=12))
        # The wrist bends down to the forearm, which reaches back down towards the player: the glove's
        # cuff with its orange strap, then the sleeve, its folds and its orange hem.
        wrist = palm_at + along * (length / 2 - 0.6)
        down = (along - up * 1.3 - out * 0.15).normalized()
        bend = wrist + along * 0.9
        cuff = [wrist - along * 1.2, bend, bend + down * 1.4, bend + down * 3.0]
        parts.append(limb(cuff, [2.85, 2.95, 3.05, 3.15], "glove", 16))
        parts.append(limb([bend + down * 0.8, bend + down * 1.8], [3.4, 3.4], "suit_orange", 20))
        hem = bend + down * 2.9
        parts.append(limb([hem, hem + down * 1.2], [3.7, 3.75], "suit_orange", 24))
        sleeve = [hem + down * (1.1 + 4.0 * k) for k in range(8)]
        radii = [3.55 + 0.1 * k + (0.16 if k % 2 else 0.0) for k in range(8)]
        parts.append(limb(sleeve, radii, "suit", 24))
    return assemble("SM_FSTabletHands", parts)


def held_transform():
    """Where the game holds the tablet before the camera (HELD_OFFSET, HELD_TILT), as a Blender
    matrix: Unreal's left-handed frame is Blender's with Y turned round."""
    pitch, yaw = (math.radians(a) for a in HELD_TILT)
    x_axis = Vector((math.cos(pitch) * math.cos(yaw), math.cos(pitch) * math.sin(yaw), math.sin(pitch)))
    y_axis = Vector((-math.sin(yaw), math.cos(yaw), 0.0))
    z_axis = Vector((-math.sin(pitch) * math.cos(yaw), -math.sin(pitch) * math.sin(yaw), math.cos(pitch)))
    flip = Matrix.Diagonal((1, -1, 1))
    unreal = Matrix((x_axis, y_axis, z_axis)).transposed()
    rotation = (flip @ unreal @ flip).to_4x4()
    return Matrix.Translation(flip @ HELD_OFFSET) @ rotation @ Matrix.Translation((0, 0, -CASE_MIDDLE_Z))


def shoot_held(scene, objects, path, aim=(1, 0, 0), fov=90):
    """The tablet as the player sees it held, in their hands: from the eye, with the game's 90
    degree field of view across a 16:9 screen; or, aimed somewhere else (in Unreal's camera frame)
    and narrower, a close look from the same eye."""
    held = []
    for obj in objects:
        copy = obj.copy()
        copy.matrix_world = held_transform()
        scene.collection.objects.link(copy)
        held.append(copy)
    only(scene, held)
    cam_data = bpy.data.cameras.new("Eye")
    cam_data.sensor_fit = "HORIZONTAL"
    cam_data.angle = math.radians(fov)
    cam_data.clip_start = 1
    cam = bpy.data.objects.new("Eye", cam_data)
    cam.rotation_euler = Vector((aim[0], -aim[1], aim[2])).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(cam)
    scene.camera = cam
    scene.render.resolution_x, scene.render.resolution_y = 960, 540
    scene.render.film_transparent = False
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    scene.render.film_transparent = True
    bpy.data.objects.remove(cam)
    for copy in held:
        bpy.data.objects.remove(copy)


# ---------------------------------------------------------------- export and render


def export(objects, path):
    bpy.ops.object.select_all(action="DESELECT")
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                             apply_scale_options="FBX_SCALE_UNITS", mesh_smooth_type="FACE", use_mesh_modifiers=True,
                             add_leaf_bones=False, bake_anim=False, axis_forward="-Z", axis_up="Y")


def studio(scene):
    """Soft three-light studio on a transparent background, like the game's icons."""
    world = bpy.data.worlds.new("Studio")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.55, 0.6, 0.7, 1)
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.35
    scene.world = world
    for name, energy, rotation in (("Key", 3.2, (50, 0, -35)), ("Fill", 1.0, (65, 0, 120)), ("Rim", 2.0, (30, 0, 160))):
        light = bpy.data.lights.new(name, "SUN")
        light.energy = energy
        light.angle = math.radians(8)
        obj = bpy.data.objects.new(name, light)
        obj.rotation_euler = [math.radians(a) for a in rotation]
        scene.collection.objects.link(obj)
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 96
    scene.cycles.use_denoising = True
    scene.render.film_transparent = True
    scene.view_settings.view_transform = "Standard"
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"


def shoot(scene, objects, path, size, yaw, pitch, lens=70, margin=1.12, frame=None):
    """Renders the objects framed from a direction (yaw round Z from +X, pitch down), or just the
    sphere frame = (centre, radius) of them."""
    lo = Vector((1e9, 1e9, 1e9))
    hi = -lo
    for obj in objects:
        if obj.hide_render:
            continue
        for v in obj.data.vertices:
            co = obj.matrix_world @ v.co
            lo = Vector(map(min, lo, co))
            hi = Vector(map(max, hi, co))
    centre = (lo + hi) / 2 if frame is None else Vector(frame[0])
    radius = (hi - lo).length / 2 if frame is None else frame[1]
    cam_data = bpy.data.cameras.new("Cam")
    cam_data.lens = lens
    cam_data.clip_start = 1
    cam_data.clip_end = 100000
    cam = bpy.data.objects.new("Cam", cam_data)
    scene.collection.objects.link(cam)
    direction = Vector((math.cos(math.radians(pitch)) * math.cos(math.radians(yaw)),
                        math.cos(math.radians(pitch)) * math.sin(math.radians(yaw)),
                        math.sin(math.radians(pitch))))
    fov = 2 * math.atan(18 / lens)
    cam.location = centre + direction * radius * margin / math.sin(fov / 2)
    cam.rotation_euler = (-direction).to_track_quat("-Z", "Y").to_euler()
    scene.camera = cam
    scene.render.resolution_x = scene.render.resolution_y = size
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(cam)


def only(scene, objects):
    for obj in scene.collection.objects:
        if obj.type == "MESH":
            obj.hide_render = obj not in objects or obj.name.startswith("UCX_")


def report(name, objects):
    obj = objects[0]
    tris = sum(len(p.vertices) - 2 for p in obj.data.polygons)
    lo = Vector(map(min, *[v.co for v in obj.data.vertices]))
    hi = Vector(map(max, *[v.co for v in obj.data.vertices]))
    print("FS_MODEL %s triangles=%d collision=%d min=(%.1f, %.1f, %.1f) max=(%.1f, %.1f, %.1f)" % (
        name, tris, len(objects) - 1, lo.x, lo.y, lo.z, hi.x, hi.y, hi.z))


def main():
    os.makedirs(OUT, exist_ok=True)
    scene = reset_scene()
    studio(scene)
    models = {
        "SM_FSSurveyStation": survey_station(),
        "SM_FSSurveyDish": survey_dish(),
        "SM_FSSurveyLamp": survey_lamp(),
        "SM_FSSurveyTablet": survey_tablet(),
        "SM_FSTabletHands": tablet_hands(),
    }
    lit_lamp = survey_lamp(lit=True)[0]
    for name, objects in models.items():
        export(objects, os.path.join(OUT, name + ".fbx"))
        report(name, objects)
    for name, light, aim in (("hood", HOOD_LIGHT, HOOD_LIGHT_AIM), ("desk", DESK_LIGHT, DESK_LIGHT_AIM)):
        source = light_source(light)
        facing = (aim - source).normalized()
        print("FS_MODEL work light %s at=(%.2f, %.2f, %.2f) facing=(%.4f, %.4f, %.4f)" % (
            name, *(source * SCALE), *facing))
    for column, row in ((0, 0), (5, 5)):
        at, n = tile_lamp_at(column, row)
        print("FS_MODEL tile lamp %d,%d at=(%.2f, %.2f, %.2f) facing=(%.3f, %.3f, %.3f)" % (
            column, row, *(at * SCALE), *n))
    # The station whole, as the build menu shows it: its dish set on the mast, turned a little,
    # some tiles charted and its beacon green.
    dish = models["SM_FSSurveyDish"][0].copy()
    dish.location = DISH_PIVOT * SCALE
    dish.rotation_euler = (0, 0, math.radians(-25))
    scene.collection.objects.link(dish)
    station = [models["SM_FSSurveyStation"][0], dish]
    charted = {(2, 2), (3, 2), (2, 3), (3, 3), (1, 2), (4, 4), (3, 1)}
    for row in range(6):
        for column in range(6):
            at, n = tile_lamp_at(column, row)
            lamp = (lit_lamp if (column, row) in charted else models["SM_FSSurveyLamp"][0]).copy()
            lamp.location = at * SCALE
            lamp.rotation_euler = n.to_track_quat("Z", "Y").to_euler()
            scene.collection.objects.link(lamp)
            station.append(lamp)
    # Its work lights lit, as the game lights them with power.
    models["SM_FSSurveyStation"][0].data.materials[LAMP_OFF] = lit_material(WORK_LIGHT)
    beacon = lit_lamp.copy()
    beacon.location = BEACON_AT * SCALE
    beacon.scale = BEACON_SCALE
    scene.collection.objects.link(beacon)
    station.append(beacon)
    bpy.context.view_layer.update()
    # Icons: three-quarter views from the user's side (-X), a little to the left; fit_icons.py
    # crops them to their outline and makes each size.
    only(scene, station)
    shoot(scene, station, os.path.join(OUT, "IC_FSSurveyStation.png"), 1024, 205, 18)
    tablet = models["SM_FSSurveyTablet"]
    only(scene, tablet)
    shoot(scene, tablet, os.path.join(OUT, "IC_FSSurveyTablet.png"), 1024, 210, 22)
    if PREVIEWS:
        only(scene, station)
        for i, (yaw, pitch) in enumerate(((180, 8), (150, 25), (30, 20), (270, 5))):
            shoot(scene, station, os.path.join(OUT, "Preview_SM_FSSurveyStation_%d.png" % i), 768, yaw, pitch)
        shoot(scene, station, os.path.join(OUT, "Preview_SM_FSSurveyStation_Panel.png"), 768, 195, 30,
              frame=(Vector((-48, 0, 100)) * SCALE, 75 * SCALE))
        shoot(scene, station, os.path.join(OUT, "Preview_SM_FSSurveyStation_Lamps.png"), 768, 185, 40,
              frame=(Vector((-44, 0, 104)) * SCALE, 16 * SCALE))
        shoot(scene, station, os.path.join(OUT, "Preview_SM_FSSurveyStation_Front.png"), 768, 200, 10,
              frame=(Vector((-40, 0, 50)) * SCALE, 60 * SCALE))
        shoot(scene, station, os.path.join(OUT, "Preview_SM_FSSurveyStation_Top.png"), 768, 220, 25,
              frame=(Vector((0, 0, 215)) * SCALE, 85 * SCALE))
        # The work lights, from below.
        shoot(scene, station, os.path.join(OUT, "Preview_SM_FSSurveyStation_Lights.png"), 768, 200, -12,
              frame=(Vector((-45, 0, 130)) * SCALE, 65 * SCALE))
        shoot(scene, station, os.path.join(OUT, "Preview_SM_FSSurveyStation_Logo.png"), 768, 185, 5,
              frame=(Vector((-46, 0, 181)) * SCALE, 36 * SCALE))
        # The back, with the power connector on the roof.
        shoot(scene, station, os.path.join(OUT, "Preview_SM_FSSurveyStation_Back.png"), 768, 25, 30,
              frame=(Vector((30, 0, 175)) * SCALE, 45 * SCALE))
        only(scene, tablet)
        for i, (yaw, pitch) in enumerate(((180, 10), (330, 20), (90, 5), (205, 35))):
            shoot(scene, tablet, os.path.join(OUT, "Preview_SM_FSSurveyTablet_%d.png" % i), 768, yaw, pitch)
        shoot(scene, tablet, os.path.join(OUT, "Preview_SM_FSSurveyTablet_Knobs.png"), 768, 200, 15,
              frame=(Vector((-6, -10.6, CASE_MIDDLE_Z)), 5.5))
        shoot(scene, tablet, os.path.join(OUT, "Preview_SM_FSSurveyTablet_Corner.png"), 768, 215, 25,
              frame=(Vector((-6, 11, CASE_MIDDLE_Z + 6)), 5.0))
        hands = models["SM_FSTabletHands"]
        shoot_held(scene, [tablet[0], hands[0]], os.path.join(OUT, "Preview_SM_FSSurveyTablet_Held.png"))
        shoot_held(scene, [tablet[0], hands[0]], os.path.join(OUT, "Preview_SM_FSTabletHands_Eye.png"),
                   aim=(46, 22, -15), fov=34)
        only(scene, tablet + hands)
        for i, (yaw, pitch) in enumerate(((180, 20), (215, 30), (120, 15))):
            shoot(scene, tablet + hands, os.path.join(OUT, "Preview_SM_FSTabletHands_%d.png" % i), 768, yaw, pitch)
        shoot(scene, tablet + hands, os.path.join(OUT, "Preview_SM_FSTabletHands_Grip.png"), 768, 235, 20,
              frame=(Vector((0, -(CASE.y / 2 + HANDLE_OUT), CASE_MIDDLE_Z)), 8.0))


main()
