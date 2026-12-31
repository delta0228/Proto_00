"""
Imports Blender-sculpted hard-surface 90s OVA mecha-humanoid meshes
(SM_OVA_Hero_Investigator.fbx and SM_OVA_Vauban_Veteran.fbx) into UE 5.9,
swaps BP_ProtoPlayerCharacter to use SM_OVA_Hero_Investigator (hiding old cube parts),
and re-saves /Game/Maps/L_Morgue_Dock07 so Vauban picks up SM_OVA_Vauban_Veteran.
"""

import os
import unreal

MESH_SRC_DIR = r"C:\Users\delta\.gemini\antigravity\scratch\Proto_00\Content\Meshes\Characters"
MESH_DEST = "/Game/Meshes/Characters"
HERO_BP_PATH = "/Game/Blueprints/BP_ProtoPlayerCharacter"
MAP_PATH = "/Game/Maps/L_Morgue_Dock07"

ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDITOR_ASSET_LIB = unreal.EditorAssetLibrary
BP_LIB = unreal.BlueprintEditorLibrary
SUBOBJ_SUBSYS = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SUBOBJ_LIB = unreal.SubobjectDataBlueprintFunctionLibrary


def ensure_dir(path: str):
    if not EDITOR_ASSET_LIB.does_directory_exist(path):
        EDITOR_ASSET_LIB.make_directory(path)


def import_fbx_static_mesh(fbx_name: str, asset_name: str):
    ensure_dir(MESH_DEST)
    src_path = os.path.join(MESH_SRC_DIR, fbx_name)
    if not os.path.isfile(src_path):
        raise FileNotFoundError(f"Missing FBX: {src_path}")

    opts = unreal.FbxImportUI()
    opts.import_mesh = True
    opts.import_as_skeletal = False
    opts.import_materials = True
    opts.import_textures = False
    opts.static_mesh_import_data.combine_meshes = True
    opts.static_mesh_import_data.auto_generate_collision = False
    opts.static_mesh_import_data.generate_lightmap_u_vs = False

    task = unreal.AssetImportTask()
    task.filename = src_path
    task.destination_path = MESH_DEST
    task.destination_name = asset_name
    task.replace_existing = True
    task.automated = True
    task.save = True
    task.options = opts
    ASSET_TOOLS.import_asset_tasks([task])

    asset_path = f"{MESH_DEST}/{asset_name}"
    mesh = EDITOR_ASSET_LIB.load_asset(asset_path)
    if not mesh:
        raise RuntimeError(f"Failed to import mesh {asset_path}")
    EDITOR_ASSET_LIB.save_asset(asset_path, only_if_is_dirty=False)
    unreal.log(f"[OVABlender] Imported StaticMesh {asset_path}")
    return mesh


def upgrade_hero_blueprint_to_blender_mesh(hero_mesh):
    bp = EDITOR_ASSET_LIB.load_asset(HERO_BP_PATH)
    if not bp:
        raise RuntimeError(f"Missing Hero BP: {HERO_BP_PATH}")

    bp.modify()
    handles = SUBOBJ_SUBSYS.k2_gather_subobject_data_for_blueprint(bp)
    root_handle = None
    existing_custom_data = None

    for h in handles:
        data = SUBOBJ_SUBSYS.k2_find_subobject_data_from_handle(h)
        if data is None:
            continue
        if SUBOBJ_LIB.is_root_component(data):
            root_handle = h
        name = str(SUBOBJ_LIB.get_variable_name(data))
        obj = SUBOBJ_LIB.get_object_for_blueprint(data, bp)
        if name == "OVA_BlenderHeroMesh":
            existing_custom_data = data
        elif name.startswith("OVA_") and isinstance(obj, unreal.StaticMeshComponent):
            obj.modify()
            obj.set_visibility(False)
            obj.set_hidden_in_game(True)
            obj.set_relative_scale3d(unreal.Vector(0.001, 0.001, 0.001))

    if existing_custom_data is None:
        if root_handle is None:
            root_handle = handles[0]
        params = unreal.AddNewSubobjectParams()
        params.set_editor_property("parent_handle", root_handle)
        params.set_editor_property("new_class", unreal.StaticMeshComponent)
        params.set_editor_property("blueprint_context", bp)
        new_handle, fail_reason = SUBOBJ_SUBSYS.add_new_subobject(params)
        if not SUBOBJ_LIB.is_handle_valid(new_handle):
            raise RuntimeError(f"Failed to add OVA_BlenderHeroMesh: {fail_reason}")
        SUBOBJ_SUBSYS.rename_subobject(new_handle, unreal.Text("OVA_BlenderHeroMesh"))
        existing_custom_data = SUBOBJ_SUBSYS.k2_find_subobject_data_from_handle(new_handle)

    comp = SUBOBJ_LIB.get_object_for_blueprint(existing_custom_data, bp)
    comp.modify()
    comp.set_static_mesh(hero_mesh)
    # Capsule HalfHeight = 90 cm -> feet snapped to Z=0 in Blender -> place at Z=-90 cm!
    comp.set_relative_location(unreal.Vector(0.0, 0.0, -90.0), False, False)
    comp.set_relative_rotation(unreal.Rotator(0.0, 0.0, 0.0), False, False)
    comp.set_relative_scale3d(unreal.Vector(1.0, 1.0, 1.0))
    comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    comp.set_visibility(True)
    comp.set_hidden_in_game(False)

    BP_LIB.compile_blueprint(bp)
    EDITOR_ASSET_LIB.save_asset(HERO_BP_PATH, only_if_is_dirty=False)
    unreal.log("[OVABlender] Replaced BP_ProtoPlayerCharacter visual with SM_OVA_Hero_Investigator!")


def refresh_vauban_in_map():
    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level_sub.load_level(MAP_PATH):
        raise RuntimeError(f"Failed to load {MAP_PATH}")

    updated = 0
    for act in list(actor_sub.get_all_level_actors()):
        if isinstance(act, unreal.ProtoStoryNPC) and str(act.get_editor_property("npc_id")) == "VAUBAN":
            act.configure_for_npc_profile("VAUBAN", unreal.ProtoNpcArchetype.VAUBAN_PARTNER)
            updated += 1

    level_sub.save_current_level()
    unreal.log(f"[OVABlender] Refreshed {updated} VAUBAN NPC(s) in L_Morgue_Dock07!")


if __name__ == "__main__":
    hero_mesh = import_fbx_static_mesh("SM_OVA_Hero_Investigator.fbx", "SM_OVA_Hero_Investigator")
    vauban_mesh = import_fbx_static_mesh("SM_OVA_Vauban_Veteran.fbx", "SM_OVA_Vauban_Veteran")
    upgrade_hero_blueprint_to_blender_mesh(hero_mesh)
    refresh_vauban_in_map()
    unreal.log("[OVABlender] SUCCESS! Both Blender hard-surface characters are live in UE 5.9!")
