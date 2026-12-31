"""
Imports the weapon-free rigged Meshy AI mecha (SK_Meshy_MechaHero.fbx)
plus Idle & Run animations (Anim_MeshyHero_Idle.fbx, Anim_MeshyHero_Run.fbx) into UE 5.9,
and assigns the SkeletalMesh to BP_ProtoPlayerCharacter's built-in Mesh component
while hiding all old static OVA_* / OVA_BlenderHeroMesh components.
"""

import os
import unreal

MESH_DIR = r"C:\Users\delta\.gemini\antigravity\scratch\Proto_00\Content\Meshes\Characters"
DEST = "/Game/Meshes/Characters"
HERO_BP_PATH = "/Game/Blueprints/BP_ProtoPlayerCharacter"

ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDITOR_ASSET_LIB = unreal.EditorAssetLibrary
BP_LIB = unreal.BlueprintEditorLibrary
SUBOBJ_SUBSYS = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SUBOBJ_LIB = unreal.SubobjectDataBlueprintFunctionLibrary


def import_skeletal_mesh():
    src = os.path.join(MESH_DIR, "SK_Meshy_MechaHero.fbx")
    if not os.path.isfile(src):
        raise FileNotFoundError(src)

    opts = unreal.FbxImportUI()
    opts.import_mesh = True
    opts.import_as_skeletal = True
    opts.import_animations = False
    opts.import_materials = True
    opts.import_textures = False
    opts.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    opts.skeletal_mesh_import_data.set_editor_property("update_skeleton_reference_pose", False)

    task = unreal.AssetImportTask()
    task.filename = src
    task.destination_path = DEST
    task.destination_name = "SK_Meshy_MechaHero"
    task.replace_existing = True
    task.automated = True
    task.save = True
    task.options = opts
    ASSET_TOOLS.import_asset_tasks([task])

    sk_path = f"{DEST}/SK_Meshy_MechaHero"
    sk = EDITOR_ASSET_LIB.load_asset(sk_path)
    if not sk:
        raise RuntimeError(f"Failed to import SkeletalMesh {sk_path}")
    EDITOR_ASSET_LIB.save_asset(sk_path, only_if_is_dirty=False)
    skeleton = sk.get_editor_property("skeleton")
    unreal.log(f"[MeshyRig] Imported SkeletalMesh {sk_path} (Skeleton={skeleton.get_path_name()})")
    return sk, skeleton


def import_anim(fbx_name: str, asset_name: str, skeleton):
    src = os.path.join(MESH_DIR, fbx_name)
    if not os.path.isfile(src):
        raise FileNotFoundError(src)

    opts = unreal.FbxImportUI()
    opts.import_mesh = False
    opts.import_as_skeletal = False
    opts.import_animations = True
    opts.import_materials = False
    opts.import_textures = False
    opts.skeleton = skeleton
    opts.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION
    opts.anim_sequence_import_data.set_editor_property("import_meshes_in_bone_hierarchy", False)
    try:
        opts.anim_sequence_import_data.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    except Exception:
        pass
    try:
        opts.anim_sequence_import_data.set_editor_property("remove_redundant_keys", False)
    except Exception:
        pass

    task = unreal.AssetImportTask()
    task.filename = src
    task.destination_path = DEST
    task.destination_name = asset_name
    task.replace_existing = True
    task.automated = True
    task.save = True
    task.options = opts
    ASSET_TOOLS.import_asset_tasks([task])

    anim_path = f"{DEST}/{asset_name}"
    anim = EDITOR_ASSET_LIB.load_asset(anim_path)
    if not anim:
        raise RuntimeError(f"Failed to import AnimSequence {anim_path}")
    EDITOR_ASSET_LIB.save_asset(anim_path, only_if_is_dirty=False)
    unreal.log(f"[MeshyRig] Imported AnimSequence {anim_path}")
    return anim


def assign_to_hero_bp(sk_mesh):
    bp = EDITOR_ASSET_LIB.load_asset(HERO_BP_PATH)
    if not bp:
        raise RuntimeError(f"Missing Hero BP: {HERO_BP_PATH}")

    bp.modify()
    handles = SUBOBJ_SUBSYS.k2_gather_subobject_data_for_blueprint(bp)
    for h in handles:
        data = SUBOBJ_SUBSYS.k2_find_subobject_data_from_handle(h)
        if data is None:
            continue
        name = str(SUBOBJ_LIB.get_variable_name(data))
        obj = SUBOBJ_LIB.get_object_for_blueprint(data, bp)
        if name.startswith("OVA_") and isinstance(obj, unreal.StaticMeshComponent):
            obj.modify()
            obj.set_visibility(False)
            obj.set_hidden_in_game(True)
            obj.set_relative_scale3d(unreal.Vector(0.001, 0.001, 0.001))
        elif name == "Mesh" and isinstance(obj, unreal.SkeletalMeshComponent):
            obj.modify()
            obj.set_skeletal_mesh_asset(sk_mesh)
            obj.set_relative_location(unreal.Vector(0.0, 0.0, -90.0), False, False)
            obj.set_relative_rotation(unreal.Rotator(0.0, 0.0, 0.0), False, False)
            obj.set_relative_scale3d(unreal.Vector(1.0, 1.0, 1.0))
            obj.set_visibility(True)
            obj.set_hidden_in_game(False)
            unreal.log("[MeshyRig] Assigned SK_Meshy_MechaHero to built-in Mesh SkeletalMeshComponent!")

    BP_LIB.compile_blueprint(bp)
    EDITOR_ASSET_LIB.save_asset(HERO_BP_PATH, only_if_is_dirty=False)


if __name__ == "__main__":
    sk, skeleton = import_skeletal_mesh()
    import_anim("Anim_MeshyHero_Idle.fbx", "Anim_MeshyHero_Idle", skeleton)
    import_anim("Anim_MeshyHero_Run.fbx", "Anim_MeshyHero_Run", skeleton)
    assign_to_hero_bp(sk)
    unreal.log("[MeshyRig] SUCCESS! Rigged SkeletalMesh + Idle/Run animations ready in UE 5.9!")
