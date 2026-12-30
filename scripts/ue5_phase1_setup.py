"""
Proto_00 Phase 1 — UE 5.9 Complete Serial Asset, Blueprint & Option B OVA Greybox Assembly Helper.
Run inside Unreal Engine 5.9 Editor: Tools -> Execute Python Script.

Automates full Phase 1 serial .uasset/.umap creation for a single owner:
  1. /Game/Materials/Occlusion/MPC_Occlusion & M_Master_OcclusionDither (P1-08, 140 cm Masked Dither)
  2. /Game/Materials/OVA/ (M_OVA_Base + Military Mecha MIs, M_OVA_HangarFloor,
     M_OVA_CautionStripe, M_PP_OVA_AnalogAnime Sobel ink + 3-band cel + 35mm film grain)
  3. /Game/Input/ (IA_Move, IA_DodgeSprint, IA_ToggleTelemetry, IMC_ProtoDefault with full WASD + Space + F1)
  4. /Game/Blueprints/ (BP_ProtoPlayerController, BP_ProtoPlayerCharacter with 180 cm 8.5-head OVA visual,
     BP_ProtoDummySmallEnemy with tracked assault drone visual, BP_ProtoGameMode)
  5. /Game/Maps/L_Phase1_Greybox (400x400 cm gunmetal hangar deck with ECC_AimGround Block,
     50 cm exterior bulkheads, 150 cm south deck rail, cargo ramp & catwalk, M_Master_OcclusionDither
     pillar with ECC_CameraOcclusion Block, 4 playable BP_ProtoDummySmallEnemy actors, 2 PlayerStarts,
     WorldSettings GameMode override = BP_ProtoGameMode, ADR lighting & OVA PostProcess)
  6. Captures -52 deg / 45 deg / FOV 45 / Arm 2250 cm / TargetOffset(-71,-71,0) verification screenshot
     to Saved/Screenshots/Phase1_Greybox_52deg.png
"""

import math
import os
import unreal

ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDITOR_ASSET_LIB = unreal.EditorAssetLibrary
MAT_LIB = unreal.MaterialEditingLibrary
BP_LIB = unreal.BlueprintEditorLibrary
SUBOBJ_SUBSYS = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SUBOBJ_LIB = unreal.SubobjectDataBlueprintFunctionLibrary
ACTOR_SUBSYS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LEVEL_SUBSYS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

# Matches Config/DefaultEngine.ini 1:1 (P1-05): ECC_GameTraceChannel1..3 = enum indices 14..16
CH_AIM_GROUND = unreal.CollisionChannel.cast(14)
CH_ENEMY_TARGET = unreal.CollisionChannel.cast(15)
CH_CAMERA_OCCLUSION = unreal.CollisionChannel.cast(16)


def ensure_dir(content_path: str):
    if not EDITOR_ASSET_LIB.does_directory_exist(content_path):
        EDITOR_ASSET_LIB.make_directory(content_path)


def create_or_reset_material(name: str, folder: str):
    ensure_dir(folder)
    path = f"{folder}/{name}"
    if EDITOR_ASSET_LIB.does_asset_exist(path):
        mat = EDITOR_ASSET_LIB.load_asset(path)
        MAT_LIB.delete_all_material_expressions(mat)
    else:
        mat = ASSET_TOOLS.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    return mat, path


def create_or_update_mi(name: str, folder: str, parent_mat, base_color, roughness=0.58, metallic=0.25, emissive=None):
    ensure_dir(folder)
    path = f"{folder}/{name}"
    if EDITOR_ASSET_LIB.does_asset_exist(path):
        mi = EDITOR_ASSET_LIB.load_asset(path)
    else:
        mi = ASSET_TOOLS.create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MAT_LIB.set_material_instance_parent(mi, parent_mat)
    MAT_LIB.set_material_instance_vector_parameter_value(mi, "BaseColor", unreal.LinearColor(*base_color))
    MAT_LIB.set_material_instance_scalar_parameter_value(mi, "Roughness", float(roughness))
    MAT_LIB.set_material_instance_scalar_parameter_value(mi, "Metallic", float(metallic))
    if emissive is not None:
        MAT_LIB.set_material_instance_vector_parameter_value(mi, "EmissiveColor", unreal.LinearColor(*emissive))
    else:
        MAT_LIB.set_material_instance_vector_parameter_value(mi, "EmissiveColor", unreal.LinearColor(0.0, 0.0, 0.0, 1.0))
    EDITOR_ASSET_LIB.save_asset(path)
    return mi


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
        ("CameraWorldPos", unreal.LinearColor(-1050.0, -1050.0, 1863.0, 1.0)),
    ]:
        p = unreal.CollectionVectorParameter()
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", default_val)
        vec_params.append(p)

    mpc.set_editor_property("vector_parameters", vec_params)
    EDITOR_ASSET_LIB.save_asset(asset_path)
    unreal.log("[Proto_00] Created/Updated /Game/Materials/Occlusion/MPC_Occlusion")
    return mpc


def create_occlusion_dither_material(mpc):
    """P1-08: Masked material reading MPC_Occlusion (140 cm camera-to-player segment) with Bayer dither."""
    mat, path = create_or_reset_material("M_Master_OcclusionDither", "/Game/Materials/Occlusion")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("opacity_mask_clip_value", 0.3333)

    p_color = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -320, -240)
    p_color.set_editor_property("parameter_name", "BaseColor")
    p_color.set_editor_property("default_value", unreal.LinearColor(0.19, 0.24, 0.29, 1.0))

    p_metal = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -320, -80)
    p_metal.set_editor_property("parameter_name", "Metallic")
    p_metal.set_editor_property("default_value", 0.28)

    p_rough = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -320, 20)
    p_rough.set_editor_property("parameter_name", "Roughness")
    p_rough.set_editor_property("default_value", 0.62)

    mpc_player = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionCollectionParameter, -580, 140)
    mpc_player.set_editor_property("collection", mpc)
    mpc_player.set_editor_property("parameter_name", "PlayerWorldPos")

    mpc_cam = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionCollectionParameter, -580, 260)
    mpc_cam.set_editor_property("collection", mpc)
    mpc_cam.set_editor_property("parameter_name", "CameraWorldPos")

    wpos = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -580, 380)
    spos = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionScreenPosition, -580, 480)

    dither_custom = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionCustom, -240, 220)
    dither_custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    dither_custom.set_editor_property("description", "P1-08 140cm Camera-Player Segment Dither Mask")
    in_defs = []
    for n in ("PlayerPos", "CamPos", "WPos", "ScreenUV"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        in_defs.append(ci)
    dither_custom.set_editor_property("inputs", in_defs)
    dither_custom.set_editor_property(
        "code",
        """
float3 cam = CamPos.xyz;
float3 ply = PlayerPos.xyz;
float radius = max(PlayerPos.w, 140.0);
float3 seg = ply - cam;
float segLenSq = max(dot(seg, seg), 1.0);
float t = clamp(dot(WPos - cam, seg) / segLenSq, 0.0, 1.0);
float3 closest = cam + seg * t;
float dist = length(WPos - closest);

// Only cutout geometry strictly between camera and player within 140 cm cylinder
float inFront = step(t, 0.96) * step(0.05, t);
float fade = inFront * (1.0 - smoothstep(radius * 0.55, radius, dist));
float alpha = 1.0 - fade * 0.88;

int2 px = int2(fmod(abs(ScreenUV.xy * float2(1920.0, 1080.0)), 4.0));
float bayer[16] = {
    0.0625, 0.5625, 0.1875, 0.6875,
    0.8125, 0.3125, 0.9375, 0.4375,
    0.2500, 0.7500, 0.1250, 0.6250,
    1.0000, 0.5000, 0.8750, 0.3750
};
float threshold = bayer[px.y * 4 + px.x];
return step(threshold, alpha);
""".strip(),
    )

    MAT_LIB.connect_material_expressions(mpc_player, "", dither_custom, "PlayerPos")
    MAT_LIB.connect_material_expressions(mpc_cam, "", dither_custom, "CamPos")
    MAT_LIB.connect_material_expressions(wpos, "", dither_custom, "WPos")
    MAT_LIB.connect_material_expressions(spos, "", dither_custom, "ScreenUV")

    MAT_LIB.connect_material_property(p_color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(p_metal, "", unreal.MaterialProperty.MP_METALLIC)
    MAT_LIB.connect_material_property(p_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MAT_LIB.connect_material_property(dither_custom, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    MAT_LIB.recompile_material(mat)
    EDITOR_ASSET_LIB.save_asset(path)
    unreal.log("[Proto_00] Created/Updated /Game/Materials/Occlusion/M_Master_OcclusionDither")
    return mat


def create_ova_materials(mpc):
    ova_dir = "/Game/Materials/OVA"
    ensure_dir(ova_dir)

    # 1. Master OVA Base Material (matte painted hard-surface cel base)
    base_mat, base_path = create_or_reset_material("M_OVA_Base", ova_dir)
    p_color = MAT_LIB.create_material_expression(base_mat, unreal.MaterialExpressionVectorParameter, -320, -160)
    p_color.set_editor_property("parameter_name", "BaseColor")
    p_color.set_editor_property("default_value", unreal.LinearColor(0.25, 0.30, 0.36, 1.0))

    p_metal = MAT_LIB.create_material_expression(base_mat, unreal.MaterialExpressionScalarParameter, -320, 40)
    p_metal.set_editor_property("parameter_name", "Metallic")
    p_metal.set_editor_property("default_value", 0.25)

    p_rough = MAT_LIB.create_material_expression(base_mat, unreal.MaterialExpressionScalarParameter, -320, 140)
    p_rough.set_editor_property("parameter_name", "Roughness")
    p_rough.set_editor_property("default_value", 0.58)

    p_emissive = MAT_LIB.create_material_expression(base_mat, unreal.MaterialExpressionVectorParameter, -320, 260)
    p_emissive.set_editor_property("parameter_name", "EmissiveColor")
    p_emissive.set_editor_property("default_value", unreal.LinearColor(0.0, 0.0, 0.0, 1.0))

    MAT_LIB.connect_material_property(p_color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(p_metal, "", unreal.MaterialProperty.MP_METALLIC)
    MAT_LIB.connect_material_property(p_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MAT_LIB.connect_material_property(p_emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MAT_LIB.recompile_material(base_mat)
    EDITOR_ASSET_LIB.save_asset(base_path)

    # 2. Procedural Hangar Floor Material (400x400 cm gunmetal-blue deck with panel seams & tactical markings)
    floor_mat, floor_path = create_or_reset_material("M_OVA_HangarFloor", ova_dir)
    wpos_f = MAT_LIB.create_material_expression(floor_mat, unreal.MaterialExpressionWorldPosition, -520, -60)
    custom_f = MAT_LIB.create_material_expression(floor_mat, unreal.MaterialExpressionCustom, -240, -60)
    custom_f.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom_f.set_editor_property("description", "OVA Hangar Deck Plates")
    inp_wp = unreal.CustomInput()
    inp_wp.set_editor_property("input_name", "WPos")
    custom_f.set_editor_property("inputs", [inp_wp])
    custom_f.set_editor_property(
        "code",
        """
float2 p = WPos.xy;
float2 tile400 = abs(frac((p + 200.0) / 400.0) - 0.5) * 400.0;
float seam400 = step(196.5, max(tile400.x, tile400.y));
float2 tile100 = abs(frac(p / 100.0) - 0.5) * 100.0;
float seam100 = step(48.8, max(tile100.x, tile100.y));

float2 tid = floor(p / 400.0);
float h = frac(sin(dot(tid, float2(12.9898, 78.233))) * 43758.5453);

// Cool OVA gunmetal-blue deck in 20-32% luminance band for crisp combat readability
float3 baseCol = lerp(float3(0.068, 0.100, 0.135), float3(0.092, 0.130, 0.172), h);

// Subtle brushed plate panel variation inside 400x400 tile
float innerBorder = step(168.0, max(tile400.x, tile400.y)) * (1.0 - step(175.0, max(tile400.x, tile400.y)));
baseCol = lerp(baseCol, float3(0.15, 0.20, 0.25), innerBorder * 0.65);

// Tactical painted perimeter lane line (amber-white OVA deck guide at +-660 cm)
float maxCoord = max(abs(p.x), abs(p.y));
float laneLine = step(644.0, maxCoord) * (1.0 - step(664.0, maxCoord));
baseCol = lerp(baseCol, float3(0.36, 0.39, 0.38), laneLine * 0.70);

// Crisp dark mechanical seams
baseCol = lerp(baseCol, float3(0.014, 0.020, 0.028), saturate(seam400 * 0.95 + seam100 * 0.55));
return baseCol;
""".strip(),
    )
    MAT_LIB.connect_material_expressions(wpos_f, "", custom_f, "WPos")
    f_metal = MAT_LIB.create_material_expression(floor_mat, unreal.MaterialExpressionConstant, -240, 120)
    f_metal.set_editor_property("r", 0.25)
    f_rough = MAT_LIB.create_material_expression(floor_mat, unreal.MaterialExpressionConstant, -240, 200)
    f_rough.set_editor_property("r", 0.68)
    MAT_LIB.connect_material_property(custom_f, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(f_metal, "", unreal.MaterialProperty.MP_METALLIC)
    MAT_LIB.connect_material_property(f_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MAT_LIB.recompile_material(floor_mat)
    EDITOR_ASSET_LIB.save_asset(floor_path)

    # 3. Procedural Military Caution Chevron Stripe Material (Yellow-Ochre & Dark Charcoal)
    caution_mat, caution_path = create_or_reset_material("M_OVA_CautionStripe", ova_dir)
    wpos_c = MAT_LIB.create_material_expression(caution_mat, unreal.MaterialExpressionWorldPosition, -520, -60)
    custom_c = MAT_LIB.create_material_expression(caution_mat, unreal.MaterialExpressionCustom, -240, -60)
    custom_c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom_c.set_editor_property("description", "OVA Caution Stripes")
    inp_wpc = unreal.CustomInput()
    inp_wpc.set_editor_property("input_name", "WPos")
    custom_c.set_editor_property("inputs", [inp_wpc])
    custom_c.set_editor_property(
        "code",
        """
float s = frac((WPos.x + WPos.y + WPos.z * 0.8) / 48.0);
float stripe = step(0.5, s);
return lerp(float3(0.045, 0.050, 0.058), float3(0.62, 0.44, 0.05), stripe);
""".strip(),
    )
    MAT_LIB.connect_material_expressions(wpos_c, "", custom_c, "WPos")
    c_rough = MAT_LIB.create_material_expression(caution_mat, unreal.MaterialExpressionConstant, -240, 120)
    c_rough.set_editor_property("r", 0.55)
    MAT_LIB.connect_material_property(custom_c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(c_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MAT_LIB.recompile_material(caution_mat)
    EDITOR_ASSET_LIB.save_asset(caution_path)

    # 4. Option B OVA Analog Anime Post-Process Material (Sobel Ink Outlines + 3-Band Cel + 35mm Film Grain)
    pp_mat, pp_path = create_or_reset_material("M_PP_OVA_AnalogAnime", ova_dir)
    pp_mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    pp_mat.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_BEFORE_DOF)

    st_color = MAT_LIB.create_material_expression(pp_mat, unreal.MaterialExpressionSceneTexture, -620, -240)
    st_color.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    st_diffuse = MAT_LIB.create_material_expression(pp_mat, unreal.MaterialExpressionSceneTexture, -620, -80)
    st_diffuse.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_DIFFUSE_COLOR)
    st_depth = MAT_LIB.create_material_expression(pp_mat, unreal.MaterialExpressionSceneTexture, -620, 80)
    st_depth.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_SCENE_DEPTH)
    st_normal = MAT_LIB.create_material_expression(pp_mat, unreal.MaterialExpressionSceneTexture, -620, 240)
    st_normal.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_WORLD_NORMAL)
    screen_pos = MAT_LIB.create_material_expression(pp_mat, unreal.MaterialExpressionScreenPosition, -620, 400)

    pp_custom = MAT_LIB.create_material_expression(pp_mat, unreal.MaterialExpressionCustom, -240, 0)
    pp_custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    pp_custom.set_editor_property("description", "OVA Analog Cel & Ink Outline")
    inputs = []
    for in_name in ("InColor", "InDiffuse", "InDepth", "InNormal", "InvSize", "ScreenUV"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", in_name)
        inputs.append(ci)
    pp_custom.set_editor_property("inputs", inputs)
    pp_custom.set_editor_property(
        "code",
        """
float2 uv = GetDefaultSceneTextureUV(Parameters, 1);
float2 px = InvSize.xy;

float3 col = InColor.rgb;
float3 diff = max(InDiffuse.rgb, float3(0.004, 0.004, 0.004));
float d0 = InDepth.r;
float3 n0 = normalize(InNormal.rgb + float3(0.0, 0.0, 0.0001));

// 1. Crisp 3-band OVA cel quantization on lighting ratio (preserves emissive beams/sensors)
float lumCol = dot(col, float3(0.2126, 0.7152, 0.0722));
float lumDiff = dot(diff, float3(0.2126, 0.7152, 0.0722));
float isEmissive = step(1.6, lumCol);

float lightRatio = clamp(lumCol / max(lumDiff, 0.015), 0.0, 4.0);
float celRatio = 0.28;
if (lightRatio > 1.35)
    celRatio = 1.65;
else if (lightRatio > 0.55)
    celRatio = 0.96;
else
    celRatio = 0.34;

float3 celCol = col * (celRatio / max(lightRatio, 0.001));
float3 graded = lerp(lerp(col, celCol, 0.58), col, isEmissive);

// Cool shadow tint characteristic of 80s-90s space-opera OVA film stock
float shadowMask = 1.0 - smoothstep(0.10, 0.45, lumCol);
graded *= lerp(float3(1.0, 1.0, 1.0), float3(0.90, 0.96, 1.08), shadowMask);

// 2. Crisp Depth + WorldNormal Sobel ink outline (1.0 px razor-sharp mechanical lines)
float2 off[4] = { float2(px.x, 0.0), float2(-px.x, 0.0), float2(0.0, px.y), float2(0.0, -px.y) };
float depthEdge = 0.0;
float normalEdge = 0.0;
[unroll]
for (int i = 0; i < 4; i++)
{
    float2 su = uv + off[i];
    float ds = SceneTextureLookup(su, 1, false).r;
    float3 ns = normalize(SceneTextureLookup(su, 8, false).rgb + float3(0.0, 0.0, 0.0001));
    depthEdge = max(depthEdge, abs(d0 - ds) / max(d0, 1.0));
    normalEdge = max(normalEdge, 1.0 - dot(n0, ns));
}
float edgeD = smoothstep(0.012, 0.028, depthEdge);
float edgeN = smoothstep(0.22, 0.45, normalEdge);
float inkMask = saturate(max(edgeD, edgeN * 0.85)) * (1.0 - isEmissive * 0.85);
float3 inkColor = float3(0.012, 0.016, 0.024);
graded = lerp(graded, inkColor, inkMask * 0.82);

// 3. Subtle 35mm analog film grain
float grainSeed = dot(floor(ScreenUV.xy * float2(1920.0, 1080.0)), float2(12.9898, 78.233));
float grain = (frac(sin(grainSeed) * 43758.5453) - 0.5) * 0.022;
graded = max(graded + grain * (0.35 + lumCol * 0.65), 0.0);

return graded;
""".strip(),
    )

    MAT_LIB.connect_material_expressions(st_color, "Color", pp_custom, "InColor")
    MAT_LIB.connect_material_expressions(st_diffuse, "Color", pp_custom, "InDiffuse")
    MAT_LIB.connect_material_expressions(st_depth, "Color", pp_custom, "InDepth")
    MAT_LIB.connect_material_expressions(st_normal, "Color", pp_custom, "InNormal")
    MAT_LIB.connect_material_expressions(st_depth, "InvSize", pp_custom, "InvSize")
    MAT_LIB.connect_material_expressions(screen_pos, "", pp_custom, "ScreenUV")
    MAT_LIB.connect_material_property(pp_custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MAT_LIB.recompile_material(pp_mat)
    EDITOR_ASSET_LIB.save_asset(pp_path)

    # 5. Material Instances + P1-08 Occlusion Dither Material
    dither_mat = create_occlusion_dither_material(mpc)
    mats = {
        "floor": floor_mat,
        "caution": caution_mat,
        "pp_ova": pp_mat,
        "occlusion_dither": dither_mat,
        "bulkhead": create_or_update_mi("MI_OVA_Bulkhead", ova_dir, base_mat, (0.19, 0.24, 0.29, 1.0), 0.62, 0.28),
        "bulkhead_dark": create_or_update_mi("MI_OVA_BulkheadDark", ova_dir, base_mat, (0.09, 0.12, 0.15, 1.0), 0.55, 0.40),
        "rail": create_or_update_mi("MI_OVA_Rail", ova_dir, base_mat, (0.16, 0.20, 0.24, 1.0), 0.48, 0.45),
        "armor_white": create_or_update_mi("MI_OVA_ArmorWhite", ova_dir, base_mat, (0.74, 0.76, 0.72, 1.0), 0.46, 0.14),
        "armor_cobalt": create_or_update_mi("MI_OVA_ArmorCobalt", ova_dir, base_mat, (0.08, 0.21, 0.50, 1.0), 0.46, 0.22),
        "armor_red": create_or_update_mi("MI_OVA_ArmorRed", ova_dir, base_mat, (0.64, 0.10, 0.10, 1.0), 0.44, 0.16),
        "armor_yellow": create_or_update_mi("MI_OVA_ArmorYellow", ova_dir, base_mat, (0.78, 0.58, 0.10, 1.0), 0.42, 0.20),
        "joint_dark": create_or_update_mi("MI_OVA_JointDark", ova_dir, base_mat, (0.07, 0.08, 0.10, 1.0), 0.52, 0.48),
        "beam_cyan": create_or_update_mi("MI_OVA_BeamCyan", ova_dir, base_mat, (0.65, 0.96, 1.0, 1.0), 0.10, 0.0, (2.2, 8.5, 12.0, 1.0)),
        "drone_olive": create_or_update_mi("MI_OVA_DroneOlive", ova_dir, base_mat, (0.18, 0.22, 0.16, 1.0), 0.58, 0.28),
        "sensor_red": create_or_update_mi("MI_OVA_SensorRed", ova_dir, base_mat, (1.0, 0.15, 0.12, 1.0), 0.10, 0.0, (12.0, 1.0, 0.8, 1.0)),
    }
    unreal.log("[Proto_00] Created Option B OVA Materials & OcclusionDither under /Game/Materials/")
    return mats


def make_key(key_name: str) -> unreal.Key:
    key = unreal.Key()
    key.import_text(key_name)
    return key


def create_enhanced_input_assets():
    """Creates IA_* and IMC_ProtoDefault with full WASD axis modifiers matching ProtoPlayerController::HandleMoveInput."""
    ensure_dir("/Game/Input")

    def make_ia(name: str, value_type):
        path = f"/Game/Input/{name}"
        if EDITOR_ASSET_LIB.does_asset_exist(path):
            ia = EDITOR_ASSET_LIB.load_asset(path)
        else:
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

    # Idempotent rebuild of all mappings with exact WASD swizzle/negate modifiers:
    # HandleMoveInput: MoveAxis.Y -> ScreenUpDir (+Yaw 45 X), MoveAxis.X -> ScreenRightDir (+Yaw 45 Y)
    imc.unmap_all()

    def make_swizzle():
        mod = unreal.InputModifierSwizzleAxis(outer=imc)
        mod.set_editor_property("order", unreal.InputAxisSwizzle.YXZ)
        return mod

    def make_negate():
        mod = unreal.InputModifierNegate(outer=imc)
        mod.set_editor_property("x", True)
        mod.set_editor_property("y", True)
        mod.set_editor_property("z", True)
        return mod

    imc.map_key(ia_move, make_key("W"))
    imc.map_key(ia_move, make_key("S"))
    imc.map_key(ia_move, make_key("D"))
    imc.map_key(ia_move, make_key("A"))
    imc.map_key(ia_dodge, make_key("SpaceBar"))
    imc.map_key(ia_f1, make_key("F1"))

    # Attach modifiers to the persisted mappings array (struct-by-value update)
    mappings = list(imc.get_editor_property("mappings"))
    key_modifiers = {
        "W": [make_swizzle()],
        "S": [make_swizzle(), make_negate()],
        "D": [],
        "A": [make_negate()],
    }
    for m in mappings:
        k_str = m.get_editor_property("key").export_text().strip('"')
        if k_str in key_modifiers:
            m.set_editor_property("modifiers", key_modifiers[k_str])
    imc.set_editor_property("mappings", mappings)
    EDITOR_ASSET_LIB.save_asset(imc_path)

    unreal.log("[Proto_00] Updated /Game/Input/IMC_ProtoDefault with full WASD (Swizzle/Negate) + SpaceBar + F1 mappings.")
    return {"imc": imc, "ia_move": ia_move, "ia_dodge": ia_dodge, "ia_f1": ia_f1}


def create_or_load_blueprint(name: str, folder: str, parent_class):
    ensure_dir(folder)
    path = f"{folder}/{name}"
    if EDITOR_ASSET_LIB.does_asset_exist(path):
        bp = EDITOR_ASSET_LIB.load_asset(path)
        return bp, path
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent_class)
    bp = ASSET_TOOLS.create_asset(name, folder, unreal.Blueprint, factory)
    return bp, path


def find_bp_subobject_by_name(bp, comp_name: str):
    handles = SUBOBJ_SUBSYS.k2_gather_subobject_data_for_blueprint(bp)
    for h in handles:
        data = SUBOBJ_SUBSYS.k2_find_subobject_data_from_handle(h)
        if data is not None:
            vname = str(SUBOBJ_LIB.get_variable_name(data))
            if vname == comp_name:
                return h, data
    return None, None


def add_bp_static_mesh_part(bp, root_handle, comp_name: str, rel_loc, rel_scale, rel_rot, mat, mesh_path="/Engine/BasicShapes/Cube.Cube"):
    existing_h, existing_data = find_bp_subobject_by_name(bp, comp_name)
    if existing_data is not None:
        data = existing_data
    else:
        params = unreal.AddNewSubobjectParams()
        params.set_editor_property("parent_handle", root_handle)
        params.set_editor_property("new_class", unreal.StaticMeshComponent)
        params.set_editor_property("blueprint_context", bp)
        new_handle, fail_reason = SUBOBJ_SUBSYS.add_new_subobject(params)
        if not SUBOBJ_LIB.is_handle_valid(new_handle):
            unreal.log_warning(f"[Proto_00] Failed to add BP subobject {comp_name}: {fail_reason}")
            return
        SUBOBJ_SUBSYS.rename_subobject(new_handle, unreal.Text(comp_name))
        data = SUBOBJ_SUBSYS.k2_find_subobject_data_from_handle(new_handle)
        if data is None:
            return
    comp = SUBOBJ_LIB.get_object_for_blueprint(data, bp)
    if comp is None:
        return
    mesh = unreal.load_asset(mesh_path)
    comp.set_static_mesh(mesh)
    if mat is not None:
        comp.set_material(0, mat)
    comp.set_relative_location(rel_loc, False, False)
    comp.set_relative_rotation(rel_rot, False, False)
    comp.set_relative_scale3d(rel_scale)
    comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    comp.set_editor_property("generate_overlap_events", False)


def find_bp_root_handle(bp):
    handles = SUBOBJ_SUBSYS.k2_gather_subobject_data_for_blueprint(bp)
    for h in handles:
        data = SUBOBJ_SUBSYS.k2_find_subobject_data_from_handle(h)
        if data is not None and SUBOBJ_LIB.is_root_component(data):
            return h
    return handles[0] if handles else unreal.SubobjectDataHandle()


def create_phase1_blueprints(mpc, input_assets: dict, mats: dict):
    """Creates playable Phase 1 Blueprints under /Game/Blueprints/ for 2-player Listen Server PIE."""
    bp_dir = "/Game/Blueprints"
    ensure_dir(bp_dir)
    z_rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0)

    # 1. BP_ProtoPlayerController
    bp_pc, pc_path = create_or_load_blueprint("BP_ProtoPlayerController", bp_dir, unreal.ProtoPlayerController)
    pc_cdo = unreal.get_default_object(bp_pc.generated_class())
    pc_cdo.set_editor_property("default_mapping_context", input_assets["imc"])
    pc_cdo.set_editor_property("move_action", input_assets["ia_move"])
    pc_cdo.set_editor_property("dodge_sprint_action", input_assets["ia_dodge"])
    pc_cdo.set_editor_property("toggle_telemetry_action", input_assets["ia_f1"])
    BP_LIB.compile_blueprint(bp_pc)
    EDITOR_ASSET_LIB.save_asset(pc_path)

    # 2. BP_ProtoPlayerCharacter (180 cm 8.5-Head Option B OVA Mobile Armor visual attached to Capsule Z=-90..+90)
    bp_char, char_path = create_or_load_blueprint("BP_ProtoPlayerCharacter", bp_dir, unreal.ProtoPlayerCharacter)
    root_char = find_bp_root_handle(bp_char)
    # Local offsets relative to capsule center (Z = 90 cm -> ground is at Z = -90 cm, top of head is at Z = +90 cm)
    hero_parts = [
        ("OVA_FootL", (4, -15, -83), (0.24, 0.12, 0.14), z_rot, mats["armor_cobalt"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_FootR", (-6, 16, -83), (0.24, 0.12, 0.14), z_rot, mats["armor_cobalt"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_ShinL", (2, -15, -54), (0.14, 0.13, 0.44), z_rot, mats["armor_white"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_ShinR", (-4, 15, -54), (0.14, 0.13, 0.44), z_rot, mats["armor_white"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_ThighL", (0, -13, -12), (0.15, 0.14, 0.40), z_rot, mats["armor_white"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_ThighR", (-2, 13, -12), (0.15, 0.14, 0.40), z_rot, mats["armor_white"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_Pelvis", (0, 0, 15), (0.20, 0.34, 0.14), z_rot, mats["armor_white"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_WaistRed", (2, 0, 19), (0.22, 0.12, 0.10), z_rot, mats["armor_red"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_Torso", (0, 0, 44), (0.24, 0.38, 0.42), z_rot, mats["armor_cobalt"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_ChestHatch", (11, 0, 46), (0.08, 0.14, 0.24), z_rot, mats["armor_red"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_ShoulderL", (0, -28, 58), (0.22, 0.18, 0.18), z_rot, mats["armor_white"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_ShoulderR", (0, 28, 58), (0.22, 0.18, 0.18), z_rot, mats["armor_white"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_ArmL", (8, -28, 36), (0.12, 0.11, 0.36), z_rot, mats["armor_white"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_ArmR", (6, 28, 34), (0.12, 0.11, 0.36), z_rot, mats["armor_white"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_Backpack", (-17, 0, 48), (0.14, 0.30, 0.34), z_rot, mats["joint_dark"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_Head", (1, 0, 79.5), (0.19, 0.17, 0.21), z_rot, mats["armor_white"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_Visor", (10, 0, 81), (0.04, 0.14, 0.06), z_rot, mats["beam_cyan"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_Crest", (4, 0, 89), (0.14, 0.04, 0.05), z_rot, mats["armor_yellow"], "/Engine/BasicShapes/Cube.Cube"),
        ("OVA_SaberHilt", (16, -29, 28), (0.055, 0.055, 0.22), unreal.Rotator(roll=0.0, pitch=45.0, yaw=-18.0), mats["joint_dark"], "/Engine/BasicShapes/Cylinder.Cylinder"),
        ("OVA_BeamSaber", (50, -40, 62), (0.042, 0.042, 1.15), unreal.Rotator(roll=0.0, pitch=45.0, yaw=-18.0), mats["beam_cyan"], "/Engine/BasicShapes/Cylinder.Cylinder"),
        ("OVA_BeamRifle", (36, 30, 24), (0.62, 0.08, 0.14), z_rot, mats["joint_dark"], "/Engine/BasicShapes/Cube.Cube"),
    ]
    for cname, loc, scl, rot, mat, mesh_p in hero_parts:
        add_bp_static_mesh_part(bp_char, root_char, cname, unreal.Vector(*loc), unreal.Vector(*scl), rot, mat, mesh_p)

    BP_LIB.compile_blueprint(bp_char)
    char_cdo = unreal.get_default_object(bp_char.generated_class())
    rig_comp = char_cdo.get_editor_property("camera_rig_component")
    if rig_comp is not None:
        rig_comp.set_editor_property("occlusion_mpc", mpc)
    BP_LIB.compile_blueprint(bp_char)
    EDITOR_ASSET_LIB.save_asset(char_path)

    # 3. BP_ProtoDummySmallEnemy (Playable AProtoEnemyCharacter with OVA Military Tracked Assault Drone visual)
    bp_enemy, enemy_path = create_or_load_blueprint("BP_ProtoDummySmallEnemy", bp_dir, unreal.ProtoEnemyCharacter)
    root_enemy = find_bp_root_handle(bp_enemy)
    drone_parts = [
        ("Drone_TrackL", (0, -42, -72), (0.95, 0.24, 0.34), z_rot, mats["joint_dark"], "/Engine/BasicShapes/Cube.Cube"),
        ("Drone_TrackR", (0, 42, -72), (0.95, 0.24, 0.34), z_rot, mats["joint_dark"], "/Engine/BasicShapes/Cube.Cube"),
        ("Drone_Hull", (0, 0, -44), (0.88, 0.72, 0.42), z_rot, mats["drone_olive"], "/Engine/BasicShapes/Cube.Cube"),
        ("Drone_Turret", (-4, 0, -8), (0.62, 0.56, 0.34), z_rot, mats["drone_olive"], "/Engine/BasicShapes/Cube.Cube"),
        ("Drone_PodL", (-8, -40, -6), (0.45, 0.20, 0.28), z_rot, mats["bulkhead_dark"], "/Engine/BasicShapes/Cube.Cube"),
        ("Drone_PodR", (-8, 40, -6), (0.45, 0.20, 0.28), z_rot, mats["bulkhead_dark"], "/Engine/BasicShapes/Cube.Cube"),
        ("Drone_Cannon", (48, 22, -8), (0.65, 0.08, 0.08), z_rot, mats["joint_dark"], "/Engine/BasicShapes/Cube.Cube"),
        ("Drone_MonoEye", (31, 0, -8), (0.06, 0.14, 0.14), z_rot, mats["sensor_red"], "/Engine/BasicShapes/Sphere.Sphere"),
    ]
    for cname, loc, scl, rot, mat, mesh_p in drone_parts:
        add_bp_static_mesh_part(bp_enemy, root_enemy, cname, unreal.Vector(*loc), unreal.Vector(*scl), rot, mat, mesh_p)
    BP_LIB.compile_blueprint(bp_enemy)
    EDITOR_ASSET_LIB.save_asset(enemy_path)

    # 4. BP_ProtoGameMode
    bp_gm, gm_path = create_or_load_blueprint("BP_ProtoGameMode", bp_dir, unreal.ProtoCombatGameMode)
    gm_cdo = unreal.get_default_object(bp_gm.generated_class())
    gm_cdo.set_editor_property("default_pawn_class", bp_char.generated_class())
    gm_cdo.set_editor_property("player_controller_class", bp_pc.generated_class())
    gm_cdo.set_editor_property("player_state_class", unreal.ProtoPlayerState)
    gm_cdo.set_editor_property("game_state_class", unreal.ProtoGameStateBase)
    gm_cdo.set_editor_property("hud_class", unreal.ProtoHUD)
    BP_LIB.compile_blueprint(bp_gm)
    EDITOR_ASSET_LIB.save_asset(gm_path)

    unreal.log("[Proto_00] Created & compiled Phase 1 Blueprints under /Game/Blueprints/ (PC, Character, DummySmallEnemy, GameMode).")
    return {
        "pc": bp_pc,
        "char": bp_char,
        "enemy": bp_enemy,
        "gm": bp_gm,
    }


def spawn_shape(
    label: str,
    loc: unreal.Vector,
    scale: unreal.Vector,
    rot: unreal.Rotator = unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
    mat=None,
    mesh_path: str = "/Engine/BasicShapes/Cube.Cube",
    block_aim_ground: bool = False,
    block_camera_occlusion: bool = False,
):
    mesh = unreal.load_asset(mesh_path)
    actor = ACTOR_SUBSYS.spawn_actor_from_class(unreal.StaticMeshActor, loc, rot)
    actor.set_actor_label(label)
    smc = actor.static_mesh_component
    smc.set_static_mesh(mesh)
    actor.set_actor_scale3d(scale)
    if mat is not None:
        smc.set_material(0, mat)
    if block_aim_ground:
        smc.set_collision_response_to_channel(CH_AIM_GROUND, unreal.CollisionResponseType.ECR_BLOCK)
    if block_camera_occlusion:
        smc.set_collision_response_to_channel(CH_CAMERA_OCCLUSION, unreal.CollisionResponseType.ECR_BLOCK)
    return actor


def build_phase1_greybox_map(mats: dict, blueprints: dict):
    ensure_dir("/Game/Maps")
    map_path = "/Game/Maps/L_Phase1_Greybox"
    if EDITOR_ASSET_LIB.does_asset_exist(map_path):
        LEVEL_SUBSYS.load_level(map_path)
        for existing in list(ACTOR_SUBSYS.get_all_level_actors()):
            if existing is not None and not isinstance(existing, unreal.WorldSettings):
                ACTOR_SUBSYS.destroy_actor(existing)
    else:
        LEVEL_SUBSYS.new_level(map_path)

    # Set World Settings -> GameMode Override = BP_ProtoGameMode
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if world:
        world.get_world_settings().set_editor_property("default_game_mode", blueprints["gm"].generated_class())

    # 1. 4x4 grid of 400x400 cm gunmetal hangar floor tiles (ECC_AimGround = Block)
    for gx in range(-2, 2):
        for gy in range(-2, 2):
            cx = (gx + 0.5) * 400.0
            cy = (gy + 0.5) * 400.0
            spawn_shape(
                f"Tile_Floor_{gx}_{gy}",
                unreal.Vector(cx, cy, -12.5),
                unreal.Vector(4.0, 4.0, 0.25),
                mat=mats["floor"],
                block_aim_ground=True,
            )

    # 2. Exterior-extruded 50 cm military bulkheads + 150 cm south low deck rail
    spawn_shape("Wall_North_Ext50", unreal.Vector(0.0, 825.0, 200.0), unreal.Vector(17.0, 0.5, 4.0), mat=mats["bulkhead"], block_camera_occlusion=True)
    spawn_shape("Wall_East_Ext50", unreal.Vector(825.0, 0.0, 200.0), unreal.Vector(0.5, 16.0, 4.0), mat=mats["bulkhead"], block_camera_occlusion=True)
    spawn_shape("Wall_West_Ext50", unreal.Vector(-825.0, 0.0, 200.0), unreal.Vector(0.5, 16.0, 4.0), mat=mats["bulkhead"], block_camera_occlusion=True)
    spawn_shape("Wall_South_Rail150", unreal.Vector(0.0, -825.0, 55.0), unreal.Vector(17.0, 0.35, 1.1), mat=mats["rail"])
    spawn_shape("Wall_South_TopBar", unreal.Vector(0.0, -825.0, 145.0), unreal.Vector(17.0, 0.14, 0.12), mat=mats["bulkhead_dark"])

    # Yellow-black OVA hazard caution trim bands + structural bulkhead buttress ribs
    spawn_shape("Trim_North_Caution", unreal.Vector(0.0, 798.0, 24.0), unreal.Vector(16.0, 0.08, 0.48), mat=mats["caution"])
    spawn_shape("Trim_East_Caution", unreal.Vector(798.0, 0.0, 24.0), unreal.Vector(0.08, 16.0, 0.48), mat=mats["caution"])
    for idx, pos in enumerate([-600.0, -200.0, 200.0, 600.0]):
        spawn_shape(f"Rib_North_{idx}", unreal.Vector(pos, 790.0, 200.0), unreal.Vector(0.45, 0.35, 4.0), mat=mats["bulkhead_dark"])
        spawn_shape(f"Rib_East_{idx}", unreal.Vector(790.0, pos, 200.0), unreal.Vector(0.35, 0.45, 4.0), mat=mats["bulkhead_dark"])

    # 3. Occlusion test bulkhead pillar (P1-08: M_Master_OcclusionDither + ECC_CameraOcclusion Block) + cargo ramp & catwalk
    occ_rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=-45.0)
    spawn_shape(
        "Occlusion_TestWall",
        unreal.Vector(-460.0, 120.0, 140.0),
        unreal.Vector(2.0, 0.55, 2.8),
        occ_rot,
        mat=mats["occlusion_dither"],
        block_camera_occlusion=True,
    )
    spawn_shape("Occlusion_TestWall_Trim", unreal.Vector(-460.0, 120.0, 20.0), unreal.Vector(2.08, 0.62, 0.40), occ_rot, mat=mats["caution"])

    ramp_rot = unreal.Rotator(roll=0.0, pitch=16.0, yaw=0.0)
    spawn_shape("Elevation_Ramp", unreal.Vector(420.0, 480.0, 56.0), unreal.Vector(3.6, 2.0, 0.25), ramp_rot, mat=mats["bulkhead"], block_aim_ground=True)
    spawn_shape("Elevation_Ramp_Border", unreal.Vector(420.0, 375.0, 60.0), unreal.Vector(3.6, 0.14, 0.26), ramp_rot, mat=mats["caution"])
    spawn_shape("Elevation_Platform", unreal.Vector(660.0, 480.0, 108.0), unreal.Vector(2.4, 2.6, 0.28), mat=mats["bulkhead_dark"], block_aim_ground=True)
    spawn_shape("Elevation_Platform_Rail", unreal.Vector(660.0, 355.0, 165.0), unreal.Vector(2.4, 0.10, 0.12), mat=mats["rail"])

    # 4. Two PlayerStarts for 2-Player Listen Server PIE + 4 Playable BP_ProtoDummySmallEnemy Actors
    ps1 = ACTOR_SUBSYS.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-60.0, -40.0, 92.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=25.0))
    ps1.set_actor_label("PlayerStart_Host")
    ps2 = ACTOR_SUBSYS.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-180.0, 60.0, 92.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=25.0))
    ps2.set_actor_label("PlayerStart_Client")

    enemy_class = blueprints["enemy"].generated_class()
    enemy_spawns = [
        ("DummySmallEnemy_1", (220.0, 140.0, 92.0), -150.0),
        ("DummySmallEnemy_2", (320.0, -110.0, 92.0), -168.0),
        ("DummySmallEnemy_3", (40.0, 290.0, 92.0), -120.0),
        ("DummySmallEnemy_4", (460.0, 80.0, 92.0), -155.0),
    ]
    for elabel, eloc, eyaw in enemy_spawns:
        e_actor = ACTOR_SUBSYS.spawn_actor_from_class(
            enemy_class,
            unreal.Vector(*eloc),
            unreal.Rotator(roll=0.0, pitch=0.0, yaw=eyaw),
        )
        e_actor.set_actor_label(elabel)

    # 5. ADR Lighting: 1 Fixed Directional Light (Hard OVA Key) + Cool Cubemap SkyLight + Manual Exposure OVA PostProcessVolume
    dir_light = ACTOR_SUBSYS.spawn_actor_from_class(
        unreal.DirectionalLight,
        unreal.Vector(0, 0, 700),
        unreal.Rotator(roll=0.0, pitch=-50.0, yaw=35.0),
    )
    dir_light.set_actor_label("ADR_DirectionalLight")
    dir_light.light_component.set_editor_property("intensity", 4.2)
    dir_light.light_component.set_editor_property("light_color", unreal.Color(242, 248, 255, 255))

    sky = ACTOR_SUBSYS.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 750))
    sky.set_actor_label("ADR_SkyLight")
    cubemap = unreal.load_asset("/Engine/MapTemplates/Sky/DaylightAmbientCubemap.DaylightAmbientCubemap")
    if cubemap:
        sky.light_component.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
        sky.light_component.set_editor_property("cubemap", cubemap)
    sky.light_component.set_editor_property("intensity", 0.55)
    sky.light_component.set_editor_property("light_color", unreal.Color(168, 200, 242, 255))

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
    settings.set_editor_property("override_auto_exposure_apply_physical_camera_exposure", True)
    settings.set_editor_property("auto_exposure_apply_physical_camera_exposure", False)
    settings.set_editor_property("override_auto_exposure_bias", True)
    settings.set_editor_property("auto_exposure_bias", 0.0)

    wb = unreal.WeightedBlendable(weight=1.0, object=mats["pp_ova"])
    settings.set_editor_property("weighted_blendables", unreal.WeightedBlendables(array=[wb]))
    ppv.set_editor_property("settings", settings)

    # 6. Position Editor Verification Camera at updated ADR (-52 deg, 45 deg, FOV 45, Arm 2250 cm, TargetOffset -71,-71,0)
    pitch_rad = math.radians(52.0)
    yaw_rad = math.radians(45.0)
    arm = 2250.0
    horiz = arm * math.cos(pitch_rad)
    height = arm * math.sin(pitch_rad)
    target = unreal.Vector(-71.0, -71.0, 90.0)
    cam_loc = unreal.Vector(
        target.x - horiz * math.cos(yaw_rad),
        target.y - horiz * math.sin(yaw_rad),
        target.z + height,
    )
    cam = ACTOR_SUBSYS.spawn_actor_from_class(
        unreal.CameraActor,
        cam_loc,
        unreal.Rotator(roll=0.0, pitch=-52.0, yaw=45.0),
    )
    cam.set_actor_label("ADR_VerifyCamera_52deg")
    cam.camera_component.set_editor_property("field_of_view", 45.0)

    # Save clean playable PIE level BEFORE spawning the transient screenshot preview pawn
    LEVEL_SUBSYS.save_current_level()

    # Spawn a transient playable BP_ProtoPlayerCharacter preview ONLY for the verification screenshot (not saved to disk)
    preview_hero = ACTOR_SUBSYS.spawn_actor_from_class(
        blueprints["char"].generated_class(),
        unreal.Vector(-60.0, -40.0, 92.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=25.0),
    )
    preview_hero.set_actor_label("Transient_HeroPreview_NotSaved")

    screenshot_dir = os.path.join(unreal.Paths.project_saved_dir(), "Screenshots")
    os.makedirs(screenshot_dir, exist_ok=True)
    screenshot_path = os.path.abspath(os.path.join(screenshot_dir, "Phase1_Greybox_52deg.png"))
    unreal.AutomationLibrary.take_high_res_screenshot(1920, 1080, screenshot_path, cam, delay=1.5)
    unreal.log(f"[Proto_00] Saved playable /Game/Maps/L_Phase1_Greybox (BP_ProtoGameMode + 4 DummySmallEnemy + OcclusionDither) and queued screenshot {screenshot_path}")


if __name__ == "__main__":
    mpc = create_mpc_occlusion()
    ova_mats = create_ova_materials(mpc)
    input_assets = create_enhanced_input_assets()
    bps = create_phase1_blueprints(mpc, input_assets, ova_mats)
    build_phase1_greybox_map(ova_mats, bps)
