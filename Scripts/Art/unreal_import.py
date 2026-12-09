"""Imports Field Surveyor's art into the plugin's Content (/FieldSurveyor/Art), headless.

    UnrealEditor-Cmd FactoryGame.uproject -ExecutePythonScript="Scripts/Art/unreal_import.py ART_DIR REPORT"
        -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -unattended -nullrhi -nosplash -nosound

Field Architect's Scripts/Art/unreal_import.py is the pattern. It runs in the editor, not the
pythonscript commandlet: LOD generation needs the editor's static mesh subsystem. The script quits
the editor when done (Scripts/build-art.sh runs it).

ART_DIR holds what make_textures.py, blender_build.py and fit_icons.py made. REPORT gets one line
per asset (bounds, LODs, collision) and any problem, since the editor's log is noisy.

Materials are instances of the game's own paintable material instances, overriding only textures
and colours. They add no shader permutation, so the cook compiles no shaders of ours, and the
game's real materials (the starter project has stubs) draw them in game.
"""
import os
import sys

import unreal

ARGS = sys.argv[1:]
ART = os.path.abspath(ARGS[0] if ARGS else "Saved/Art")
REPORT = open(ARGS[1] if len(ARGS) > 1 else os.path.join(ART, "import-report.txt"), "w")

ROOT = "/FieldSurveyor/Art"
PAINTABLE = "/Game/FactoryGame/Buildable/Factory/Barrier/Material/MI_Barrier_01"
PAINTABLE_GLOW = "/Game/FactoryGame/Buildable/Factory/BlueprintDesigner/Material/MI_BlueprintDesigner_Computer_01"
# The glow colours, linear: the Survey Map's phosphor green (FSUiStyle::Phosphor) and lamp amber;
# the status beacon's red; the work lights' warm white; black for a lamp that is off.
PHOSPHOR = unreal.LinearColor(0.15, 1.0, 0.27, 1.0)
AMBER = unreal.LinearColor(1.0, 0.48, 0.05, 1.0)
RED = unreal.LinearColor(1.0, 0.06, 0.03, 1.0)
# The work lights' warm white (blender_build.py's WORK_LIGHT; C++ WorkLightColour).
WARM = unreal.LinearColor(1.0, 0.76, 0.44, 1.0)
DARK = unreal.LinearColor(0.0, 0.0, 0.0, 1.0)
# The tablet's glass glows a good deal less: the game's material multiplies the glow by 5.96, and
# the whole picture is its mask. The same as FS.TabletScreenGlow's default in the hand (AFSSurveyTablet).
TABLET_GLOW = 0.15

assets = unreal.AssetToolsHelpers.get_asset_tools()
library = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def say(text):
    REPORT.write(text + "\n")
    REPORT.flush()


def import_file(path, folder, options=None):
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = folder
    task.automated = True
    task.replace_existing = True
    task.save = False
    if options:
        task.options = options
    assets.import_asset_tasks([task])
    paths = list(task.imported_object_paths)
    if not paths:
        say("PROBLEM nothing imported from %s" % path)
        return None
    return unreal.load_asset(paths[0])


def texture(name, folder, srgb, compression, ui=False, flip_green=False):
    tex = import_file(os.path.join(ART, name + ".png"), folder)
    if tex is None:
        return None
    tex.set_editor_property("srgb", srgb)
    tex.set_editor_property("compression_settings", compression)
    # The normal map is drawn OpenGL style (green up, as Blender shows it); Unreal's is DirectX.
    tex.set_editor_property("flip_green_channel", flip_green)
    if ui:
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property("never_stream", True)
    say("texture %s %dx%d" % (tex.get_path_name(), tex.blueprint_get_size_x(), tex.blueprint_get_size_y()))
    return tex


def material_instance(name, parent_path, textures, vectors=None):
    folder = ROOT + "/Materials"
    path = folder + "/" + name
    mi = unreal.load_asset(path) if library.does_asset_exist(path) else assets.create_asset(
        name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    parent = unreal.load_asset(parent_path)
    if parent is None:
        say("PROBLEM no parent %s" % parent_path)
        return mi
    mel.set_material_instance_parent(mi, parent)
    mel.clear_all_material_instance_parameters(mi)
    for param, tex in textures.items():
        mel.set_material_instance_texture_parameter_value(mi, param, tex)
    for param, colour in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(mi, param, colour)
    mel.update_material_instance(mi)
    # Only texture and colour parameters are set: never a static switch, which would need shaders.
    say("material %s parent=%s" % (mi.get_path_name(), parent.get_name()))
    return mi


def mesh(name, materials, lods=()):
    """Imports a model; materials maps each slot's name (the Blender material's) to its instance."""
    options = unreal.FbxImportUI()
    options.import_mesh = True
    options.import_as_skeletal = False
    options.import_materials = False
    options.import_textures = False
    options.import_animations = False
    options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    data = options.static_mesh_import_data
    data.combine_meshes = True
    data.auto_generate_collision = False
    data.one_convex_hull_per_ucx = True
    data.generate_lightmap_u_vs = False
    data.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    data.convert_scene = True
    data.force_front_x_axis = False
    data.convert_scene_unit = False
    data.import_uniform_scale = 1.0
    sm = import_file(os.path.join(ART, name + ".fbx"), ROOT + "/Meshes", options)
    if sm is None:
        return None
    subsystem = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    if lods:
        reduction = unreal.StaticMeshReductionOptions()
        reduction.auto_compute_lod_screen_size = False
        settings = []
        for percent, screen in lods:
            s = unreal.StaticMeshReductionSettings()
            s.percent_triangles = percent
            s.screen_size = screen
            settings.append(s)
        reduction.reduction_settings = settings
        if subsystem.set_lods(sm, reduction) != len(lods):
            say("PROBLEM LODs not made for %s" % name)
    # Unreal keeps only the slots a model uses, so they are matched by name, not position.
    static_materials = sm.get_editor_property("static_materials")
    for i, slot in enumerate(static_materials):
        slot_name = str(slot.material_slot_name)
        if slot_name not in materials:
            say("PROBLEM %s has an unknown material slot %s" % (name, slot_name))
            continue
        sm.set_material(i, materials[slot_name])
    slots = [s.material_interface.get_name() if s.material_interface else None
             for s in sm.get_editor_property("static_materials")]
    box = sm.get_bounding_box()
    body = sm.get_editor_property("body_setup")
    convex = len(body.get_editor_property("agg_geom").get_editor_property("convex_elems")) if body else 0
    say("mesh %s lods=%d slots=%s convex=%d min=(%.1f, %.1f, %.1f) max=(%.1f, %.1f, %.1f)" % (
        sm.get_path_name(), sm.get_num_lods(), slots, convex,
        box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z))
    return sm


def main():
    # The legacy FBX importer honours FbxImportUI (UCX collision, no materials); Interchange would not.
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX False")
    tex = ROOT + "/Textures"
    tc = unreal.TextureCompressionSettings
    textures = {
        "Albedo": texture("T_FSAtlas_BC", tex, True, tc.TC_DEFAULT),
        "AOMasks": texture("T_FSAtlas_AOMasks", tex, False, tc.TC_MASKS),
        "ReflectionMap": texture("T_FSAtlas_MRE", tex, False, tc.TC_MASKS),
        "Normal": texture("T_FSAtlas_N", tex, False, tc.TC_NORMALMAP, flip_green=True),
    }
    icons = ROOT + "/Icons"
    for name in ("IC_FSSurveyStation_256", "IC_FSSurveyStation_512", "IC_FSSurveyTablet_64", "IC_FSSurveyTablet_256"):
        texture(name, icons, True, tc.TC_EDITOR_ICON, ui=True)

    slots = {
        "MI_FSAtlas": material_instance("MI_FSAtlas", PAINTABLE, textures),
        "MI_FSAtlasGlow": material_instance("MI_FSAtlasGlow", PAINTABLE_GLOW, textures, {"Emissive Color": PHOSPHOR}),
        "MI_FSAtlasLamp": material_instance("MI_FSAtlasLamp", PAINTABLE_GLOW, textures, {"Emissive Color": AMBER}),
        # A lamp the station lights by swapping these (AFSSurveyStation): the same glowing parent,
        # so off is only a black glow colour.
        "MI_FSLampOff": material_instance("MI_FSLampOff", PAINTABLE_GLOW, textures, {"Emissive Color": DARK}),
    }
    # The tablet's glass: textures of its own, its whole picture, which the game swaps for the live
    # map while the tablet is held (AFSSurveyTablet).
    screen = {
        "Albedo": texture("T_FSTabletScreen_BC", tex, True, tc.TC_DEFAULT),
        "AOMasks": texture("T_FSFlat_AOMasks", tex, False, tc.TC_MASKS),
        "ReflectionMap": texture("T_FSTabletScreen_MRE", tex, False, tc.TC_MASKS),
        "Normal": texture("T_FSFlat_N", tex, False, tc.TC_NORMALMAP, flip_green=True),
    }
    slots["MI_FSTabletScreen"] = material_instance(
        "MI_FSTabletScreen", PAINTABLE_GLOW, screen,
        {"Emissive Color": unreal.LinearColor(PHOSPHOR.r * TABLET_GLOW, PHOSPHOR.g * TABLET_GLOW,
                                              PHOSPHOR.b * TABLET_GLOW, 1.0)})
    material_instance("MI_FSLampRed", PAINTABLE_GLOW, textures, {"Emissive Color": RED})
    # The station's work lights' lenses, lit while it has power.
    material_instance("MI_FSWorkLight", PAINTABLE_GLOW, textures, {"Emissive Color": WARM})
    mesh("SM_FSSurveyStation", slots, lods=((1.0, 1.0), (0.5, 0.35), (0.2, 0.12)))
    mesh("SM_FSSurveyDish", slots, lods=((1.0, 1.0), (0.5, 0.3)))
    mesh("SM_FSSurveyLamp", slots)
    mesh("SM_FSSurveyTablet", slots, lods=((1.0, 1.0), (0.5, 0.2)))
    # The same, lying on its back, for belts.
    mesh("SM_FSSurveyTabletItem", slots, lods=((1.0, 1.0), (0.5, 0.2)))

    saved = library.save_directory(ROOT, only_if_is_dirty=False, recursive=True)
    say("saved %s" % saved)
    REPORT.close()


try:
    main()
finally:
    unreal.SystemLibrary.quit_editor()
