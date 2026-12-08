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

# A one-handed scope: a round CRT in a round painted housing, held upright by a grip that runs down
# from its lower right, where the housing's corner is filled in square. Its face is at -X, towards
# whoever holds it; the user's right is -Y. The origin is the middle of the round screen (C++:
# TabletCentreZ is 0). The glass shows its own texture (SCREEN), round in its square, which the
# game draws the live map over. In the hand the grip runs down out of the view.
BODY_RADIUS = 10.5
BODY_DEPTH = 5.0
BODY_BEVEL = 1.2
CORNER_RADIUS = 1.6     # the filled corner's own rounding
FACE_RADIUS = 9.6       # the dark face plate the screen sits on
BEZEL_RADIUS = 8.2      # the chrome ring round the glass
GLASS_RADIUS = 7.2
GRIP_RADIUS = 1.75
GRIP_LENGTH = 11.0
GRIP_U = BODY_RADIUS - 2.3      # the grip's axis, right of the middle
TABLET_MIDDLE_Z = 0.0           # C++: TabletCentreZ
# A knob's printed scale: its ticks stand clear of the knob's skirt.
DIAL_RADIUS = 2.32
# Where the game holds it before the camera, in Unreal's terms: its middle forward, right and down
# of the eye (cm), and its pitch, yaw and roll (degrees), its face turned to the eye (C++:
# HeldOffset, HeldTilt). For the first-person preview.
HELD_OFFSET = Vector((42.0, 14.5, -6.5))
HELD_TILT = (-8.0, 19.0, -6.0)


def rounded_box(size, centre, cell, radius, segments=6, slot=ATLAS):
    """A box with every edge and corner rounded, in segments fine enough that it shades smooth."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=Vector(size), verts=bm.verts)
    bmesh.ops.bevel(bm, geom=list(bm.edges), offset=min(radius, min(size) * 0.49), offset_type="OFFSET",
                    segments=segments, profile=0.5, affect="EDGES", clamp_overlap=True)
    bmesh.ops.translate(bm, vec=Vector(centre), verts=bm.verts)
    return Part(bm, cell, slot, edges=True)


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


def tablet_knob(base, facing, radius, turn, dial=DIAL_RADIUS):
    """A knob on its printed scale: a bakelite skirt with a chrome rim, a fluted grip, a flat top
    with a polished insert and a white pointer line, turned `turn` radians from straight up."""
    facing = Vector(facing).normalized()
    base = Vector(base)
    frame = facing_frame(base, facing)
    grip_h = radius * 1.05
    skirt_h = 0.4
    top_r = radius * 0.92
    parts = [printed_disc(base, facing, dial, A.REGIONS["dial"]),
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


def tablet_outline(steps=72):
    """The housing's outline, seen from the front, as (u right, v up) points anticlockwise: the
    round body, its lower right quarter filled in square with a rounded corner."""
    r, c = BODY_RADIUS, CORNER_RADIUS
    points = []
    for k in range(steps * 3 // 4 + 1):          # from the right, over the top, round to the bottom
        a = 2 * math.pi * k / steps
        points.append((r * math.cos(a), r * math.sin(a)))
    for k in range(1, 6):                       # along the bottom to the corner
        points.append(((r - c) * k / 6, -r))
    for k in range(9):                          # round the corner
        a = math.radians(270 + 90 * k / 8)
        points.append((r - c + c * math.cos(a), -r + c + c * math.sin(a)))
    for k in range(1, 6):                       # up the right side, back to the start
        points.append((r, -r + c + (r - c) * k / 6))
    points.pop()
    return points


def outline_slab(outline, depth, bevel, cell, segments=5):
    """A slab of the outline, `depth` deep along X about the origin, its rims rounded."""
    bm = bmesh.new()
    front = [bm.verts.new((-depth / 2, -u, v)) for u, v in outline]
    back = [bm.verts.new((depth / 2, -u, v)) for u, v in outline]
    faces = [bm.faces.new(front), bm.faces.new(list(reversed(back)))]
    n = len(outline)
    for k in range(n):
        bm.faces.new([front[k], back[k], back[(k + 1) % n], front[(k + 1) % n]])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    rims = list({e for f in faces for e in f.edges})
    bmesh.ops.bevel(bm, geom=rims, offset=bevel, offset_type="OFFSET", segments=segments, profile=0.5,
                    affect="EDGES", clamp_overlap=True)
    return Part(bm, cell, edges=True)


def survey_tablet():
    out = Vector((-1, 0, 0))
    up = Vector((0, 0, 1))

    def at(u, v, x=0.0):
        """A point from the front's own terms: u to the user's right, v up, x behind the face."""
        return Vector((x, -u, v))

    front = -BODY_DEPTH / 2
    parts = [outline_slab(tablet_outline(), BODY_DEPTH, BODY_BEVEL, "painted_primary")]
    # The face plate, a little proud, held by four screws.
    plate = facing_frame(at(0, 0, front + 0.05), out)
    plate_h = 0.6
    parts.append(lathe([(0.0, 0.0), (FACE_RADIUS, 0.0), (FACE_RADIUS, 0.3), (FACE_RADIUS - 0.3, plate_h), (0.0, plate_h)],
                       "dark_steel", 72).transform(plate))
    ring = (BEZEL_RADIUS + FACE_RADIUS) / 2
    face = front + 0.05 - plate_h
    for a in (45, 135, 225, 315):
        t = math.radians(a)
        parts.append(lathe([(0.0, 0.26), (0.3, 0.22), (0.4, 0.09), (0.4, 0.0), (0.0, 0.0)], "chrome", 16)
                     .transform(facing_frame(at(ring * math.cos(t), ring * math.sin(t), face), out)))
    # The tube: its domed glass in a chrome bezel, as the station's scope.
    screen = facing_frame(at(0, 0, face), out)
    r, b = GLASS_RADIUS, BEZEL_RADIUS
    parts.append(lathe([(r - 0.15, 0.0), (r - 0.15, 0.95), (r + 0.25, 1.4), (r + 0.7, 1.5), (b - 0.25, 1.2),
                        (b, 0.7), (b, 0.0)], "chrome", 72).transform(screen))

    def glass(face_):
        if face_.normal.z > 0.3:
            return None, SCREEN, lambda co, _: (0.5 + co.x / (2 * r), 0.5 + co.y / (2 * r))
        return "glass_off", ATLAS, None

    bulge = 0.55
    dome = ([(0.0, 0.6 + bulge)] + [(r * k / 10, 0.6 + bulge * (1 - (k / 10) ** 2)) for k in range(1, 11)]
            + [(r, -0.2), (0.0, -0.2)])
    parts.append(lathe(dome, segments=72, paint=glass).transform(screen))
    # Under the screen, the FICSIT wordmark.
    parts.append(decal(at(0, -ring, face), out, 3.0, 0.75, A.REGIONS["logo"], 0.08))
    # In the filled corner, the zoom knob on its scale.
    corner = math.hypot(BODY_RADIUS - CORNER_RADIUS, BODY_RADIUS - CORNER_RADIUS) + CORNER_RADIUS
    knob_at = (FACE_RADIUS + corner - BODY_BEVEL) / 2 + 0.1
    t = math.radians(-45)
    parts += tablet_knob(at(knob_at * math.cos(t), knob_at * math.sin(t), front - 0.01), out, 0.72, math.radians(40),
                         dial=1.38)
    # On the rim: the power lamp, upper left, and a stub antenna, upper right.
    t = math.radians(118)
    normal = at(math.cos(t), math.sin(t))
    lamp = facing_frame(at(BODY_RADIUS * math.cos(t), BODY_RADIUS * math.sin(t)) - normal * 0.15, normal)
    parts.append(lathe([(0.5, 0.0), (0.9, 0.0), (0.9, 0.28), (0.74, 0.45), (0.5, 0.38)], "chrome", 24).transform(lamp))
    parts.append(globe(lamp @ Vector((0, 0, 0.3)), 0.58, "lamp_green", GLOW, segments=16))
    t = math.radians(64)
    rim = at(BODY_RADIUS * math.cos(t), BODY_RADIUS * math.sin(t)) - at(math.cos(t), math.sin(t)) * 0.3
    aim = (at(math.cos(t) * 0.45, 1.0, 0.12)).normalized()
    base = facing_frame(rim, aim)
    parts.append(lathe([(0.0, 0.0), (1.05, 0.0), (1.05, 0.5), (0.85, 0.7), (0.85, 1.1), (0.6, 1.25), (0.0, 1.25)],
                       "dark_steel", 6).transform(base))
    whip = [(0.0, 1.2)]
    for i in range(25):
        h = 1.2 + 8.0 * i / 24
        rib = 0.05 * (1 if i % 4 == 2 else 0)
        whip.append((0.52 - 0.17 * i / 24 + rib, h))
    whip += [(0.3, 9.35), (0.18, 9.55), (0.0, 9.6)]
    parts.append(lathe(whip, "rubber", 16).transform(base))
    # Behind: the tube's neck, narrowing to a dark cap with vents.
    neck = facing_frame(at(0, 0, BODY_DEPTH / 2 - 0.1), -out)
    parts.append(lathe([(0.0, 0.0), (8.0, 0.0), (7.9, 0.8), (7.2, 2.3), (5.7, 3.8), (4.4, 5.0), (4.0, 6.0),
                        (0.0, 6.0)], "painted_secondary", 64).transform(neck))
    cap = neck @ Matrix.Translation((0, 0, 5.8))
    parts.append(lathe([(0.0, 0.0), (3.55, 0.0), (3.55, 0.7), (3.25, 1.0), (0.0, 1.0)], "dark_steel", 48).transform(cap))
    for k in range(6):
        vent = cap @ Matrix.Rotation(math.radians(30 * k), 4, "Z") @ Matrix.Translation((0, 0, 1.02))
        parts.append(box((4.4, 0.45, 0.3), (0, 0, 0), "slot", 0.1).transform(vent))
    # The grip, down from the filled corner: a collar into the housing, a rubber grip moulded for
    # four fingers, a little deeper than wide, and a pommel with a lanyard loop.
    top = at(GRIP_U, -BODY_RADIUS + 0.6)
    down = facing_frame(top, (0, 0, -1), up=(1, 0, 0))
    parts.append(lathe([(0.0, -0.6), (2.1, -0.6), (2.1, 1.0), (1.95, 1.35), (0.0, 1.35)], "dark_steel", 40)
                 .transform(down))
    parts.append(lathe([(1.82, 1.25), (2.02, 1.25), (2.02, 1.5), (1.82, 1.5)], "chrome", 40).transform(down))
    profile = [(0.0, 1.4)]
    for i in range(61):
        t = i / 60
        swell = 0.12 * math.sin(math.pi * t)
        groove = 0.09 * math.cos(2 * math.pi * 4 * t)
        flare = max(0.0, 1 - min(t, 1 - t) * 14) * 0.15
        profile.append((GRIP_RADIUS + swell + groove + flare, 1.4 + GRIP_LENGTH * t))
    profile.append((0.0, 1.4 + GRIP_LENGTH))
    oval = Matrix.Diagonal((1.0, 1.12, 1.0, 1.0))
    parts.append(lathe(profile, "rubber", 36).transform(down @ oval))
    end = down @ Matrix.Translation((0, 0, 1.3 + GRIP_LENGTH))
    parts.append(lathe([(0.0, 0.0), (2.0, 0.0), (2.08, 0.4), (1.9, 1.0), (1.2, 1.3), (0.0, 1.35)], "dark_steel", 40)
                 .transform(end))
    loop = [end @ Vector((0, 0.78 * math.sin(2 * math.pi * k / 24), 1.9 - 0.78 * math.cos(2 * math.pi * k / 24)))
            for k in range(25)]
    parts.append(tube(loop, 0.17, "steel", 10))
    return assemble("SM_FSSurveyTablet", parts)


def belt_tablet(tablet):
    """The tablet as it rides a belt: lying on its back, its face up, centred over the origin."""
    mesh = tablet.data.copy()
    mesh.name = "SM_FSSurveyTabletItem"
    mesh.transform(Matrix.Rotation(math.radians(90), 4, "Y"))
    lo = Vector(map(min, *[v.co for v in mesh.vertices]))
    hi = Vector(map(max, *[v.co for v in mesh.vertices]))
    mesh.transform(Matrix.Translation((-(lo.x + hi.x) / 2, -(lo.y + hi.y) / 2, -lo.z)))
    obj = bpy.data.objects.new(mesh.name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    return [obj]


def held_transform():
    """Where the game holds the tablet before the camera (HELD_OFFSET, HELD_TILT), as a Blender
    matrix: Unreal's left-handed frame is Blender's with Y turned round."""
    p, y, r = (math.radians(a) for a in HELD_TILT)
    sp, cp, sy, cy, sr, cr = math.sin(p), math.cos(p), math.sin(y), math.cos(y), math.sin(r), math.cos(r)
    # Unreal's FRotationMatrix: the rotated X, Y and Z axes.
    x_axis = Vector((cp * cy, cp * sy, sp))
    y_axis = Vector((sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp))
    z_axis = Vector((-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp))
    flip = Matrix.Diagonal((1, -1, 1))
    unreal = Matrix((x_axis, y_axis, z_axis)).transposed()
    rotation = (flip @ unreal @ flip).to_4x4()
    return Matrix.Translation(flip @ HELD_OFFSET) @ rotation @ Matrix.Translation((0, 0, -TABLET_MIDDLE_Z))


def shoot_held(scene, objects, path, aim=(1, 0, 0), fov=90):
    """The tablet as the player sees it held: from the eye, with the game's 90 degree field of view
    across a 16:9 screen; or, aimed somewhere else (in Unreal's camera frame) and narrower, a close
    look from the same eye."""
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
    }
    models["SM_FSSurveyTabletItem"] = belt_tablet(models["SM_FSSurveyTablet"][0])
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
        for i, (yaw, pitch) in enumerate(((180, 8), (215, 25), (90, 5), (330, 20))):
            shoot(scene, tablet, os.path.join(OUT, "Preview_SM_FSSurveyTablet_%d.png" % i), 768, yaw, pitch)
        corner = (BODY_RADIUS - 2.6) * 0.75
        shoot(scene, tablet, os.path.join(OUT, "Preview_SM_FSSurveyTablet_Knob.png"), 768, 200, 15,
              frame=(Vector((-3.0, -corner, -corner)), 4.5))
        shoot(scene, tablet, os.path.join(OUT, "Preview_SM_FSSurveyTablet_Bezel.png"), 768, 215, 25,
              frame=(Vector((-3.0, -4.0, 5.0)), 5.5))
        shoot(scene, tablet, os.path.join(OUT, "Preview_SM_FSSurveyTablet_Top.png"), 768, 200, 45,
              frame=(Vector((0.0, 0.0, 12.0)), 9.0))
        shoot_held(scene, [tablet[0]], os.path.join(OUT, "Preview_SM_FSSurveyTablet_Held.png"))
        belt = models["SM_FSSurveyTabletItem"]
        only(scene, belt)
        shoot(scene, belt, os.path.join(OUT, "Preview_SM_FSSurveyTabletItem.png"), 768, 200, 35)

main()
