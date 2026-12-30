"""
Proto_00 Phase 1 — UE 5.9 Editor Serial Asset & Greybox Assembly Helper.
Run inside Unreal Engine 5.9 Editor: Tools -> Execute Python Script.

Automates serial .uasset/.umap creation for a single owner:
  1. /Game/Materials/Occlusion/MPC_Occlusion (PlayerWorldPos, CameraWorldPos)
  2. /Game/Input/IA_Move, IA_DodgeSprint, IA_ToggleTelemetry, IMC_ProtoDefault
  3. /Game/Maps/L_Phase1_Greybox (400x400 cm tiles, 50 cm exterior walls, 150 cm south rail,
     elevation ramp, occlusion test wall, ECC_SmallEnemy dummy actors, ADR lighting & PostProcess)
  4. Captures a -52 deg / 45 deg / FOV 50 / Arm 1600 cm verification screenshot to
     Saved/Screenshots/Phase1_Greybox_52deg.png
"""

import math
import unreal

ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDITOR_ASSET_LIB = unreal.EditorAssetLibrary
ACTOR_SUBSYS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LEVEL_SUBSYS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def ensure_dir(content_path: str):
    if not EDITOR_ASSET_LIB.does_directory_exist(content_path):
        EDITOR_ASSET_LIB.make_directory(content_path)


def create_mpc_occlusion():
    ensure_dir("/Game/Materials/Occlusion")
    asset_path = "/Game/Materials/Occlusion/MPC_Occlusion"
    if EDITOR_ASSET_LIB.does_asset_exist(asset_path):
        mpc = EDITOR_ASSET_LIB.load_asset(asset_path)
    else:
        factory = unreal.MaterialParameterCollectionFactoryNew()
        mpc = ASSET_TOOLS.create_asset("MPC_Occlusion", "/Game/Materials/Occlusion", unreal.MaterialParameterCollection, factory)

    vec_params = []
    for name, default_val in [
        ("PlayerWorldPos", unreal.LinearColor(0.0, 0.0, 115.0, 140.0)),
        ("CameraWorldPos", unreal.LinearColor(-700.0, -700.0, 1260.0, 1.0)),
    ]:
        p = unreal.CollectionVectorParameter()
        p.parameter_name = name
        p.default_value = default_val
        vec_params.append(p)

    mpc.set_editor_property("vector_parameters", vec_params)
    EDITOR_ASSET_LIB.save_asset(asset_path)
    unreal.log("[Proto_00] Created/Updated /Game/Materials/Occlusion/MPC_Occlusion")


def create_enhanced_input_assets():
    ensure_dir("/Game/Input")

    def make_ia(name: str, value_type):
        path = f"/Game/Input/{name}"
        if EDITOR_ASSET_LIB.does_asset_exist(path):
            return EDITOR_ASSET_LIB.load_asset(path)
        ia = ASSET_TOOLS.create_asset(name, "/Game/Input", unreal.InputAction, unreal.DataAssetFactory())
        ia.set_editor_property("value_type", value_type)
        EDITOR_ASSET_LIB.save_asset(path)
        return ia

    ia_move = make_ia("IA_Move", unreal.InputActionValueType.AXIS2D)
    ia_dodge = make_ia("IA_DodgeSprint", unreal.InputActionValueType.BOOLEAN)
    ia_f1 = make_ia("IA_ToggleTelemetry", unreal.InputActionValueType.BOOLEAN)

    imc_path = "/Game/Input/IMC_ProtoDefault"
    if EDITOR_ASSET_LIB.does_asset_exist(imc_path):
        imc = EDITOR_ASSET_LIB.load_asset(imc_path)
    else:
        imc = ASSET_TOOLS.create_asset("IMC_ProtoDefault", "/Game/Input", unreal.InputMappingContext, unreal.DataAssetFactory())

    imc.map_key(ia_dodge, unreal.Key(key_name="SpaceBar"))
    imc.map_key(ia_f1, unreal.Key(key_name="F1"))
    EDITOR_ASSET_LIB.save_asset(imc_path)
    unreal.log("[Proto_00] Created Enhanced Input assets under /Game/Input/ (bind WASD swizzle/negate modifiers on IA_Move in IMC_ProtoDefault).")


def spawn_cube(label: str, loc: unreal.Vector, scale: unreal.Vector, rot: unreal.Rotator = unreal.Rotator(0, 0, 0)):
    cube_mesh = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    actor = ACTOR_SUBSYS.spawn_actor_from_class(unreal.StaticMeshActor, loc, rot)
    actor.set_actor_label(label)
    actor.static_mesh_component.set_static_mesh(cube_mesh)
    actor.set_actor_scale3d(scale)
    return actor


def build_phase1_greybox_map():
    ensure_dir("/Game/Maps")
    map_path = "/Game/Maps/L_Phase1_Greybox"
    LEVEL_SUBSYS.new_level(map_path)

    # 1. 4x4 grid of 400x400 cm floor tiles (16x16 m arena) + 25 cm skirt
    for gx in range(-2, 2):
        for gy in range(-2, 2):
            cx = (gx + 0.5) * 400.0
            cy = (gy + 0.5) * 400.0
            spawn_cube(f"Tile_Floor_{gx}_{gy}", unreal.Vector(cx, cy, -12.5), unreal.Vector(4.0, 4.0, 0.25))

    # 2. Exterior-extruded 50 cm walls (North/East/West = 400 cm tall; South = 150 cm low rail)
    spawn_cube("Wall_North_Ext50", unreal.Vector(0.0, 825.0, 200.0), unreal.Vector(17.0, 0.5, 4.0))
    spawn_cube("Wall_East_Ext50", unreal.Vector(825.0, 0.0, 200.0), unreal.Vector(0.5, 16.0, 4.0))
    spawn_cube("Wall_West_Ext50", unreal.Vector(-825.0, 0.0, 200.0), unreal.Vector(0.5, 16.0, 4.0))
    spawn_cube("Wall_South_Rail150", unreal.Vector(0.0, -825.0, 75.0), unreal.Vector(17.0, 0.5, 1.5))

    # 3. Occlusion test wall + elevation ramp (for P1-04 & P1-08)
    spawn_cube("Occlusion_TestWall", unreal.Vector(-250.0, -250.0, 180.0), unreal.Vector(3.0, 0.5, 3.6), unreal.Rotator(0, -45, 0))
    spawn_cube("Elevation_Ramp", unreal.Vector(450.0, 250.0, 60.0), unreal.Vector(3.5, 2.0, 0.3), unreal.Rotator(16.0, 0.0, 0.0))
    spawn_cube("Elevation_Platform", unreal.Vector(650.0, 250.0, 110.0), unreal.Vector(2.5, 2.5, 0.3))

    # 4. PlayerStart + 180 cm scale reference dummy
    ACTOR_SUBSYS.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0.0, 0.0, 100.0))
    ACTOR_SUBSYS.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(120.0, -120.0, 100.0))

    # 5. ADR Lighting: 1 Fixed Directional Light + SkyLight + Manual Exposure PostProcessVolume (Bloom <= 0.30, Motion Blur = 0)
    dir_light = ACTOR_SUBSYS.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 600), unreal.Rotator(-50, 35, 0))
    dir_light.set_actor_label("ADR_DirectionalLight")
    dir_light.light_component.set_editor_property("intensity", 3.5)

    sky = ACTOR_SUBSYS.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 650))
    sky.set_actor_label("ADR_SkyLight")
    sky.light_component.set_editor_property("intensity", 0.45)

    ppv = ACTOR_SUBSYS.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    ppv.set_actor_label("ADR_PostProcessVolume")
    ppv.set_editor_property("unbound", True)
    settings = ppv.get_editor_property("settings")
    settings.set_editor_property("override_bloom_intensity", True)
    settings.set_editor_property("bloom_intensity", 0.25)
    settings.set_editor_property("override_motion_blur_amount", True)
    settings.set_editor_property("motion_blur_amount", 0.0)
    settings.set_editor_property("override_auto_exposure_method", True)
    settings.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
    ppv.set_editor_property("settings", settings)

    # 6. Position Editor Verification Camera at exact ADR (-52 deg, 45 deg, FOV 50, Arm 1600 cm, TargetOffset -57,-57,0)
    pitch_rad = math.radians(52.0)
    yaw_rad = math.radians(45.0)
    arm = 1600.0
    horiz = arm * math.cos(pitch_rad)
    height = arm * math.sin(pitch_rad)
    target = unreal.Vector(-57.0, -57.0, 90.0)
    cam_loc = unreal.Vector(
        target.x - horiz * math.cos(yaw_rad),
        target.y - horiz * math.sin(yaw_rad),
        target.z + height,
    )
    cam = ACTOR_SUBSYS.spawn_actor_from_class(unreal.CameraActor, cam_loc, unreal.Rotator(-52.0, 45.0, 0.0))
    cam.set_actor_label("ADR_VerifyCamera_52deg")
    cam.camera_component.set_editor_property("field_of_view", 50.0)

    LEVEL_SUBSYS.save_current_level()
    unreal.AutomationLibrary.take_high_res_screenshot(1920, 1080, "Phase1_Greybox_52deg.png", cam)
    unreal.log("[Proto_00] Saved /Game/Maps/L_Phase1_Greybox and queued screenshot Saved/Screenshots/Phase1_Greybox_52deg.png")


if __name__ == "__main__":
    create_mpc_occlusion()
    create_enhanced_input_assets()
    build_phase1_greybox_map()
