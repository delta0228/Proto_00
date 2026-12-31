"""
Imports optimized game-ready Meshy AI mecha warrior (SM_Meshy_MechaWarrior.fbx, 24k tris)
into UE 5.9 and assigns it directly to BP_ProtoPlayerCharacter (protagonist).
"""

import os
import unreal

MESH_SRC = r"C:\Users\delta\.gemini\antigravity\scratch\Proto_00\Content\Meshes\Characters\SM_Meshy_MechaWarrior.fbx"
MESH_DEST = "/Game/Meshes/Characters"
ASSET_NAME = "SM_Meshy_MechaWarrior"
HERO_BP_PATH = "/Game/Blueprints/BP_ProtoPlayerCharacter"

ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDITOR_ASSET_LIB = unreal.EditorAssetLibrary
BP_LIB = unreal.BlueprintEditorLibrary
SUBOBJ_SUBSYS = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SUBOBJ_LIB = unreal.SubobjectDataBlueprintFunctionLibrary


def import_meshy_hero():
    if not os.path.isfile(MESH_SRC):
        raise FileNotFoundError(f"Missing FBX: {MESH_SRC}")
    if not EDITOR_ASSET_LIB.does_directory_exist(MESH_DEST):
        EDITOR_ASSET_LIB.make_directory(MESH_DEST)

    opts = unreal.FbxImportUI()
    opts.import_mesh = True
    opts.import_as_skeletal = False
    opts.import_materials = True
    opts.import_textures = False
    opts.static_mesh_import_data.combine_meshes = True
    opts.static_mesh_import_data.auto_generate_collision = False
    opts.static_mesh_import_data.generate_lightmap_u_vs = False

    task = unreal.AssetImportTask()
    task.filename = MESH_SRC
    task.destination_path = MESH_DEST
    task.destination_name = ASSET_NAME
    task.replace_existing = True
    task.automated = True
    task.save = True
    task.options = opts
    ASSET_TOOLS.import_asset_tasks([task])

    asset_path = f"{MESH_DEST}/{ASSET_NAME}"
    mesh = EDITOR_ASSET_LIB.load_asset(asset_path)
    if not mesh:
        raise RuntimeError(f"Failed to import {asset_path}")
    EDITOR_ASSET_LIB.save_asset(asset_path, only_if_is_dirty=False)
    unreal.log(f"[MeshyHero] Imported {asset_path}")
    return mesh


def assign_to_hero_bp(meshy_mesh):
    bp = EDITOR_ASSET_LIB.load_asset(HERO_BP_PATH)
    if not bp:
        raise RuntimeError(f"Missing BP: {HERO_BP_PATH}")

    bp.modify()
    handles = SUBOBJ_SUBSYS.k2_gather_subobject_data_for_blueprint(bp)
    target_data = None
    root_handle = None

    for h in handles:
        data = SUBOBJ_SUBSYS.k2_find_subobject_data_from_handle(h)
        if data is None:
            continue
        if SUBOBJ_LIB.is_root_component(data):
            root_handle = h
        name = str(SUBOBJ_LIB.get_variable_name(data))
        obj = SUBOBJ_LIB.get_object_for_blueprint(data, bp)
        if name == "OVA_BlenderHeroMesh":
            target_data = data
        elif name.startswith("OVA_") and isinstance(obj, unreal.StaticMeshComponent):
            obj.modify()
            obj.set_visibility(False)
            obj.set_hidden_in_game(True)
            obj.set_relative_scale3d(unreal.Vector(0.001, 0.001, 0.001))

    if target_data is None:
        params = unreal.AddNewSubobjectParams()
        params.set_editor_property("parent_handle", root_handle or handles[0])
        params.set_editor_property("new_class", unreal.StaticMeshComponent)
        params.set_editor_property("blueprint_context", bp)
        new_handle, fail_reason = SUBOBJ_SUBSYS.add_new_subobject(params)
        if not SUBOBJ_LIB.is_handle_valid(new_handle):
            raise RuntimeError(f"Failed to add OVA_BlenderHeroMesh: {fail_reason}")
        SUBOBJ_SUBSYS.rename_subobject(new_handle, unreal.Text("OVA_BlenderHeroMesh"))
        target_data = SUBOBJ_SUBSYS.k2_find_subobject_data_from_handle(new_handle)

    comp = SUBOBJ_LIB.get_object_for_blueprint(target_data, bp)
    comp.modify()
    comp.set_static_mesh(meshy_mesh)
    comp.set_relative_location(unreal.Vector(0.0, 0.0, -90.0), False, False)
    comp.set_relative_rotation(unreal.Rotator(0.0, 0.0, 0.0), False, False)
    comp.set_relative_scale3d(unreal.Vector(1.0, 1.0, 1.0))
    comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    comp.set_visibility(True)
    comp.set_hidden_in_game(False)

    BP_LIB.compile_blueprint(bp)
    EDITOR_ASSET_LIB.save_asset(HERO_BP_PATH, only_if_is_dirty=False)
    unreal.log("[MeshyHero] Assigned SM_Meshy_MechaWarrior to BP_ProtoPlayerCharacter!")


if __name__ == "__main__":
    mesh = import_meshy_hero()
    assign_to_hero_bp(mesh)
    unreal.log("[MeshyHero] SUCCESS!")
