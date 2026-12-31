"""
Imports the 90s Sci-Fi OVA / Ligne Claire dialogue portraits (7 NPC/Hero portraits)
and the panoramic Clamp-07 orbital observation-window backdrop into UE 5.9,
creates an unlit emissive backdrop material M_OVA_OrbitalVista, and places the
giant panoramic orbital window vista into /Game/Maps/L_Morgue_Dock07.
"""

import os
import unreal

ART_DIR = r"C:\Users\delta\.gemini\antigravity\brain\3193c0e7-5a56-43bb-a11c-294568bedb82"
PORTRAIT_DEST = "/Game/Textures/Portraits"
BACKDROP_DEST = "/Game/Textures/Backdrops"
MAT_DEST = "/Game/Materials/OVA"
MAP_PATH = "/Game/Maps/L_Morgue_Dock07"

ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDITOR_ASSET_LIB = unreal.EditorAssetLibrary
MAT_LIB = unreal.MaterialEditingLibrary

PORTRAITS = {
    "T_Portrait_HERO": "protagonist_dialogue_portrait_1798716991998.jpg",
    "T_Portrait_VAUBAN": "emile_vauban_portrait_1798716993904.jpg",
    "T_Portrait_TARSEM": "tar_sem_portrait_final_1798717040558.jpg",
    "T_Portrait_MARCEL": "marcel_portrait_1798717036193.jpg",
    "T_Portrait_NUL": "nul_portrait_1798717036445.jpg",
    "T_Portrait_SERAPH": "seraph9_portrait_1798717045232.jpg",
    "T_Portrait_KYLE": "kyle_ren_portrait_1798717038979.jpg",
}
BACKDROP_FILE = "orbital_vista_backdrop_1798716996213.jpg"
BACKDROP_NAME = "T_OrbitalVista_Dock07"


def ensure_dir(path: str):
    if not EDITOR_ASSET_LIB.does_directory_exist(path):
        EDITOR_ASSET_LIB.make_directory(path)


def import_texture(src_file: str, dest_folder: str, asset_name: str, is_ui: bool = True):
    ensure_dir(dest_folder)
    task = unreal.AssetImportTask()
    task.filename = src_file
    task.destination_path = dest_folder
    task.destination_name = asset_name
    task.replace_existing = True
    task.automated = True
    task.save = True
    ASSET_TOOLS.import_asset_tasks([task])

    asset_path = f"{dest_folder}/{asset_name}"
    tex = EDITOR_ASSET_LIB.load_asset(asset_path)
    if not tex:
        raise RuntimeError(f"Failed to import texture: {asset_path} from {src_file}")

    tex.set_editor_property("srgb", True)
    tex.set_editor_property("never_stream", True)
    if is_ui:
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    else:
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_SKYBOX)
    EDITOR_ASSET_LIB.save_asset(asset_path, only_if_is_dirty=False)
    unreal.log(f"[OVAPilot] Imported texture {asset_path}")
    return tex


def create_unlit_backdrop_material(vista_tex):
    ensure_dir(MAT_DEST)
    mat_path = f"{MAT_DEST}/M_OVA_OrbitalVista"
    if EDITOR_ASSET_LIB.does_asset_exist(mat_path):
        mat = EDITOR_ASSET_LIB.load_asset(mat_path)
        MAT_LIB.delete_all_material_expressions(mat)
    else:
        mat = ASSET_TOOLS.create_asset("M_OVA_OrbitalVista", MAT_DEST, unreal.Material, unreal.MaterialFactoryNew())

    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)

    uv = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -420, 0)
    tex_node = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -200, 0)
    tex_node.set_editor_property("texture", vista_tex)
    MAT_LIB.connect_material_expressions(uv, "", tex_node, "UVs")

    # Gentle brightness multiplier calibrated for AEM_MANUAL EV=0 (vivid without blowing out!)
    mult = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, 60, 0)
    mult.set_editor_property("const_b", 0.92)
    MAT_LIB.connect_material_expressions(tex_node, "RGB", mult, "A")
    MAT_LIB.connect_material_property(mult, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    MAT_LIB.recompile_material(mat)
    EDITOR_ASSET_LIB.save_asset(mat_path, only_if_is_dirty=False)
    unreal.log(f"[OVAPilot] Created unlit backdrop material {mat_path}")
    return mat


def place_orbital_vista_window_in_map(vista_mat):
    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level_sub.load_level(MAP_PATH):
        raise RuntimeError(f"Failed to load {MAP_PATH}")

    # Clean old vista actors for idempotency
    for act in list(actor_sub.get_all_level_actors()):
        if act.get_actor_label().startswith("OVAVista_"):
            actor_sub.destroy_actor(act)

    plane_mesh = unreal.load_asset("/Engine/BasicShapes/Plane.Plane")
    cube_mesh = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    m_dark = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_BulkheadDark")

    # Place a giant panoramic hangar observation window behind the NE orbital dock edge
    # Camera looks from SW (-X, -Y) toward NE (+X, +Y) at Yaw +45 deg, Pitch -52 deg.
    vista_loc = unreal.Vector(5760.0, 5760.0, 420.0)
    vista_rot = unreal.Rotator(roll=0.0, pitch=-48.0, yaw=45.0)
    vista_act = actor_sub.spawn_actor_from_class(unreal.StaticMeshActor, vista_loc, vista_rot)
    vista_act.set_actor_label("OVAVista_OrbitalRingWindow")
    smc = vista_act.static_mesh_component
    smc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    smc.set_static_mesh(plane_mesh)
    smc.set_material(0, vista_mat)
    smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    smc.set_editor_property("cast_shadow", False)
    # Plane default is 100x100 cm; scale 36 x 20.25 -> 36m x 20.25m (16:9!)
    vista_act.set_actor_scale3d(unreal.Vector(20.25, 36.0, 1.0))

    # Secondary NW hangar window overlooking the orbital horizon (visible during Vauban & EV-02 / Tar-Sem OTS cuts!)
    vista_nw = actor_sub.spawn_actor_from_class(
        unreal.StaticMeshActor,
        unreal.Vector(3720.0, 5580.0, 340.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0),
    )
    vista_nw.set_actor_label("OVAVista_Clamp07_WestWindow")
    nw_smc = vista_nw.static_mesh_component
    nw_smc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    nw_smc.set_static_mesh(plane_mesh)
    nw_smc.set_material(0, vista_mat)
    nw_smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    nw_smc.set_editor_property("cast_shadow", False)
    vista_nw.set_actor_scale3d(unreal.Vector(14.0, 24.8, 1.0))
    # Rotate plane upright facing +X/-Y toward Clamp-07 center
    vista_nw.set_actor_rotation(unreal.Rotator(roll=90.0, pitch=0.0, yaw=18.0), True)

    # Heavy structural frame around NW observation window
    frame_act = actor_sub.spawn_actor_from_class(
        unreal.StaticMeshActor,
        unreal.Vector(3690.0, 5580.0, 620.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=18.0),
    )
    frame_act.set_actor_label("OVAVista_Clamp07_FrameTop")
    f_smc = frame_act.static_mesh_component
    f_smc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    f_smc.set_static_mesh(cube_mesh)
    if m_dark:
        f_smc.set_material(0, m_dark)
    f_smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    frame_act.set_actor_scale3d(unreal.Vector(0.8, 25.0, 0.8))

    level_sub.save_current_level()
    unreal.log("[OVAPilot] Placed panoramic Orbital Vista observation windows in L_Morgue_Dock07!")


if __name__ == "__main__":
    for asset_name, fname in PORTRAITS.items():
        full_path = os.path.join(ART_DIR, fname)
        if not os.path.isfile(full_path):
            raise FileNotFoundError(f"Missing portrait file: {full_path}")
        import_texture(full_path, PORTRAIT_DEST, asset_name, is_ui=True)

    backdrop_path = os.path.join(ART_DIR, BACKDROP_FILE)
    if not os.path.isfile(backdrop_path):
        raise FileNotFoundError(f"Missing backdrop file: {backdrop_path}")
    vista_tex = import_texture(backdrop_path, BACKDROP_DEST, BACKDROP_NAME, is_ui=False)
    vista_mat = create_unlit_backdrop_material(vista_tex)
    place_orbital_vista_window_in_map(vista_mat)
    unreal.log("[OVAPilot] ALL 7 portraits + Orbital Vista backdrop imported & applied!")
