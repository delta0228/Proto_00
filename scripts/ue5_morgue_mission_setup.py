"""
Proto_00 (alpha_00) — Patlabor / Ghost in the Shell Ligne Claire Industrial Real-Robot Map Builder.

Assembles `/Game/Maps/L_Morgue_Dock07` with:
  1. `/Game/Materials/OVA/M_PP_LigneClaire_RealRobot`:
     - Bold 2.0px comic silhouette ink contour (8-tap Depth Sobel)
     - Fine 1.0px Ligne Claire mechanical crease/panel ink (WorldNormal + Luminance)
     - Flat 2.5-band cel quantization + Tokyo-Bay overcast industrial teal-slate grading + subtle 35mm grain
  2. `/Game/Materials/OVA/M_OVA_LaborDeckFloor`:
     - Patlabor Labor-Bay matte concrete/steel expansion plates, recessed grating, & ochre safety lanes
  3. Industrial Real-Robot Hangar Storytelling Props (Overhead Yellow Gantry Cranes, Night Swallow
     Sealed Docking Airlock, 45cm Recycling Waste Hatch Alcove, Coolant Tanks, Cargo Containers)
  4. Korean 3D Evidence Consoles (EV-01..EV-05), 6 3D Interactive RPG Story NPCs (loaded from
     data/story/morgue_dock07_dialogue.json), 4 Korean Radio Comms Trigger Zones, & Dynamic RecastNavMesh
     (eliminates `NAVMESH NEEDS TO BE REBUILT` completely!).

Usage:
  UnrealEditor-Cmd.exe Proto_00.uproject -ExecutePythonScript=scripts/ue5_morgue_mission_setup.py -unattended -nop4 -nosplash -nullrhi
"""

import unreal

SRC_MAP = "/Game/Maps/L_Phase3_HangarSector"
DST_MAP = "/Game/Maps/L_Morgue_Dock07"
OVA_DIR = "/Game/Materials/OVA"

ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDITOR_ASSET_LIB = unreal.EditorAssetLibrary
MAT_LIB = unreal.MaterialEditingLibrary

CLUE_SPECS = [
    {
        "index": 0,
        "code": "EV-01",
        "title": "클램프-07 질량 센서 로그 (-84 kg)",
        "summary": "02:26 나이트 스왈로우 도킹 하중이 연료·냉각수 배출 없이 18,420 kg → 18,336 kg(-84 kg) 급감.",
        "vauban": "사람은 거짓말을 해도 질량 센서는 거짓말을 못 해. 성인 남성 한 명과 작업용 외골격 무게야.",
        "pos": (4680.0, 4260.0, 0.0),
    },
    {
        "index": 1,
        "code": "EV-02",
        "title": "무중력 천장 자석 부츠 & 냉각수",
        "summary": "천장 궤도에 굽 없는 자석 부츠 자국과 달콤한 금속성의 인간용 작업 외골격 관절 냉각수 검출.",
        "vauban": "이중 관절인 벨라리 팔은 인간용 외골격을 못 입어. 범인은 리깅을 착용한 인간이다.",
        "pos": (4230.0, 4720.0, 0.0),
    },
    {
        "index": 2,
        "code": "EV-03",
        "title": "45cm 재활용 해치 & 인공 근섬유",
        "summary": "45cm 폐기물 해치 패킹의 신선한 긁힘 자국과 구형 인양 외골격에서 떨어져 나온 인공 근섬유 조각.",
        "vauban": "잠긴 문은 문을 쓰는 사람만 막아. 무중력에 익숙한 인양 기사에게 45cm는 훌륭한 뒷문이지.",
        "pos": (5080.0, 4340.0, 0.0),
    },
    {
        "index": 3,
        "code": "EV-04",
        "title": "비상 번역기 송출 로그 (02:17)",
        "summary": "입력: 셀레스트 모르그 → 동시 송출: 제국 공용어, 벨라리 이중음색, 오르핀 선체진동, 기계수도사 파형.",
        "vauban": "네 종족 목격자 전원이 진실을 말했어. 범인의 고함이 아니라 셀레스트의 마지막 경고였어.",
        "pos": (4340.0, 5120.0, 0.0),
    },
    {
        "index": 4,
        "code": "EV-05",
        "title": "찢어진 성도 메모 & 블랙 걸 출항 기록",
        "summary": "자필 메모: 「침묵 항로, 제3 중력우물, 카일에게는 절대 비밀.」 카일의 블랙 걸 호 03:05 출항 예약.",
        "vauban": "카일이 반쪽짜리 항로 수정체를 노렸어. 이제 클램프-07에서 그와 정면 대질할 차례다!",
        "pos": (4980.0, 4720.0, 0.0),
    },
]

NPC_SPECS = [
    {
        "id": "VAUBAN",
        "label": "NPC_EmileVauban_Partner",
        "archetype": unreal.ProtoNpcArchetype.VAUBAN_PARTNER,
        "pos": (4340.0, 4330.0, 0.0),
        "yaw": 45.0,
    },
    {
        "id": "MARCEL",
        "label": "NPC_Marcel_HumanSupervisor",
        "archetype": unreal.ProtoNpcArchetype.HUMAN_OFFICER,
        "pos": (4810.0, 4440.0, 0.0),
        "yaw": -150.0,
    },
    {
        "id": "TARSEM",
        "label": "NPC_TarSem_BelariWorker",
        "archetype": unreal.ProtoNpcArchetype.BELARI_WORKER,
        "pos": (4180.0, 4920.0, 0.0),
        "yaw": -35.0,
    },
    {
        "id": "NUL",
        "label": "NPC_Nul_OrpinEngineer",
        "archetype": unreal.ProtoNpcArchetype.ORPIN_ENGINEER,
        "pos": (5210.0, 4520.0, 0.0),
        "yaw": 145.0,
    },
    {
        "id": "SERAPH9",
        "label": "NPC_Seraph9_MachineMonk",
        "archetype": unreal.ProtoNpcArchetype.MACHINE_MONK,
        "pos": (4560.0, 5240.0, 0.0),
        "yaw": -65.0,
    },
    {
        "id": "KYLE",
        "label": "NPC_KyleRen_SalvageSuspect",
        "archetype": unreal.ProtoNpcArchetype.KYLE_SUSPECT,
        "pos": (4860.0, 4880.0, 0.0),
        "yaw": -135.0,
    },
]

TRIGGER_ZONE_SPECS = [
    {
        "id": "Zone_Clamp07_MainDeck",
        "label": "StoryZone_Clamp07_MainDeck",
        "pos": (4560.0, 4540.0, 90.0),
        "speaker": "에밀 보방 [무선 통신]",
        "line": "나이트 스왈로우의 도킹 클램프가 아직 차갑군. 네 종족 목격자와 대화하고[E], 물증을 확보하면 그들의 모순을 직접 반박해 봐.",
        "flag": "Flag.Zone.MainDeck",
    },
    {
        "id": "Zone_ZeroG_Catwalk",
        "label": "StoryZone_ZeroG_Catwalk",
        "pos": (4260.0, 4840.0, 90.0),
        "speaker": "에밀 보방 [무선 통신]",
        "line": "타르-셈 구역 위쪽 무중력 천장 레일을 봐. 인간용 자석 부츠 흔적은 벨라리 인부가 남길 수 없어.",
        "flag": "Flag.Zone.ZeroGCatwalk",
    },
    {
        "id": "Zone_RecyclingHatch_Alcove",
        "label": "StoryZone_RecyclingHatch_Alcove",
        "pos": (5120.0, 4440.0, 90.0),
        "speaker": "눌 [음향 링크]",
        "line": "45cm 폐기물 덕트의 잔향에 귀를 기울여라… 02시 26분, 인공 근섬유가 패킹을 긁고 빠져나갔다.",
        "flag": "Flag.Zone.RecyclingHatch",
    },
    {
        "id": "Zone_Warden_Berth",
        "label": "StoryZone_Warden_Berth",
        "pos": (4860.0, 4860.0, 90.0),
        "speaker": "에밀 보방 [무선 통신]",
        "line": "저 450cm 붉은 메카 워든 앞이 카일 렌이야. 빈손으로 몰아붙이지 말고 다섯 가지 물증을 모두 확보한 뒤 대질해!",
        "flag": "Flag.Zone.WardenBerth",
    },
]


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


def create_patlabor_ligne_claire_materials():
    """Creates Ligne Claire bold-outline comic Post-Process & Patlabor Labor-Bay industrial deck materials."""
    # 1. M_PP_LigneClaire_RealRobot (1989-1995 Patlabor Movie / Ghost in the Shell bold ink + flat cel)
    pp_mat, pp_path = create_or_reset_material("M_PP_LigneClaire_RealRobot", OVA_DIR)
    pp_mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    pp_mat.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_BEFORE_DOF)

    st_color = MAT_LIB.create_material_expression(pp_mat, unreal.MaterialExpressionSceneTexture, -640, -240)
    st_color.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    st_diffuse = MAT_LIB.create_material_expression(pp_mat, unreal.MaterialExpressionSceneTexture, -640, -80)
    st_diffuse.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_DIFFUSE_COLOR)
    st_depth = MAT_LIB.create_material_expression(pp_mat, unreal.MaterialExpressionSceneTexture, -640, 80)
    st_depth.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_SCENE_DEPTH)
    st_normal = MAT_LIB.create_material_expression(pp_mat, unreal.MaterialExpressionSceneTexture, -640, 240)
    st_normal.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_WORLD_NORMAL)
    screen_pos = MAT_LIB.create_material_expression(pp_mat, unreal.MaterialExpressionScreenPosition, -640, 400)

    pp_custom = MAT_LIB.create_material_expression(pp_mat, unreal.MaterialExpressionCustom, -240, 0)
    pp_custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    pp_custom.set_editor_property("description", "Patlabor/GITS Ligne Claire Bold Ink + Real-Robot Cel")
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

// 1. Ligne Claire flat 3-step cel shading (crisp graphic bands, preserves emissive CRT/beam highlights)
float lumCol = dot(col, float3(0.2126, 0.7152, 0.0722));
float lumDiff = dot(diff, float3(0.2126, 0.7152, 0.0722));
float isEmissive = step(1.55, lumCol);

float lightRatio = clamp(lumCol / max(lumDiff, 0.015), 0.0, 4.0);
float celRatio = 0.40;
if (lightRatio > 1.38)
    celRatio = 1.52;
else if (lightRatio > 0.56)
    celRatio = 0.96;
else
    celRatio = 0.40;

float3 celCol = col * (celRatio / max(lightRatio, 0.001));
// Strong flat Ligne Claire blend (0.72) while keeping emissive beacons pure
float3 graded = lerp(lerp(col, celCol, 0.72), col, isEmissive);

// Patlabor Movie 1-2 / Ghost in the Shell overcast Tokyo-Bay steel-teal shadows & matte industrial tone
float shadowMask = 1.0 - smoothstep(0.08, 0.42, lumCol);
graded *= lerp(float3(1.01, 1.00, 0.97), float3(0.82, 0.96, 1.07), shadowMask);

// Subtle cool industrial hangar depth haze for foreground/background plane separation
float haze = smoothstep(2600.0, 7200.0, d0) * 0.24 * (1.0 - isEmissive);
graded = lerp(graded, float3(0.065, 0.095, 0.118), haze);

// 2. Dual-Weight Ligne Claire Ink Lines:
//    - Outer Bold Comic Contour (1.85 px dilated depth Sobel)
//    - Inner Fine Mechanical Panel/Crease Line (1.0 px WorldNormal + Diffuse edge)
float2 off1[4] = { float2(px.x, 0.0), float2(-px.x, 0.0), float2(0.0, px.y), float2(0.0, -px.y) };
float2 off2[4] = {
    float2(px.x * 1.75, px.y * 1.75),
    float2(-px.x * 1.75, px.y * 1.75),
    float2(px.x * 1.75, -px.y * 1.75),
    float2(-px.x * 1.75, -px.y * 1.75)
};

float depthEdgeThin = 0.0;
float normalEdge = 0.0;
[unroll]
for (int i = 0; i < 4; i++)
{
    float2 su = uv + off1[i];
    float ds = SceneTextureLookup(su, 1, false).r;
    float3 ns = normalize(SceneTextureLookup(su, 8, false).rgb + float3(0.0, 0.0, 0.0001));
    depthEdgeThin = max(depthEdgeThin, abs(d0 - ds) / max(d0, 1.0));
    normalEdge = max(normalEdge, 1.0 - dot(n0, ns));
}

float depthEdgeBold = depthEdgeThin;
[unroll]
for (int j = 0; j < 4; j++)
{
    float2 su2 = uv + off2[j];
    float ds2 = SceneTextureLookup(su2, 1, false).r;
    depthEdgeBold = max(depthEdgeBold, abs(d0 - ds2) / max(d0, 1.0));
}

// Fade distant ink slightly so far floor tiles never turn into dark noise
float distInkFade = 1.0 - smoothstep(3200.0, 6200.0, d0) * 0.55;
float boldSilhouette = smoothstep(0.011, 0.025, depthEdgeBold);
float fineCrease = smoothstep(0.20, 0.42, normalEdge) * 0.82;
float inkMask = saturate(max(boldSilhouette, fineCrease)) * distInkFade * (1.0 - isEmissive * 0.82);

float3 comicInk = float3(0.009, 0.013, 0.020);
graded = lerp(graded, comicInk, inkMask * 0.92);

// 3. Subtle 35mm theatrical cel print grain
float grainSeed = dot(floor(ScreenUV.xy * float2(1920.0, 1080.0)), float2(12.9898, 78.233));
float grain = (frac(sin(grainSeed) * 43758.5453) - 0.5) * 0.016;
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

    # 2. M_OVA_LaborDeckFloor (Patlabor concrete/steel expansion bay + ochre hazard borders + floor grating)
    deck_mat, deck_path = create_or_reset_material("M_OVA_LaborDeckFloor", OVA_DIR)
    wpos_f = MAT_LIB.create_material_expression(deck_mat, unreal.MaterialExpressionWorldPosition, -540, -60)
    custom_f = MAT_LIB.create_material_expression(deck_mat, unreal.MaterialExpressionCustom, -240, -60)
    custom_f.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom_f.set_editor_property("description", "Patlabor Industrial Labor-Bay Concrete & Steel Deck")
    inp_wp = unreal.CustomInput()
    inp_wp.set_editor_property("input_name", "WPos")
    custom_f.set_editor_property("inputs", [inp_wp])
    custom_f.set_editor_property(
        "code",
        """
float2 p = WPos.xy;
float2 tile400 = abs(frac((p + 200.0) / 400.0) - 0.5) * 400.0;
float seam400 = step(195.5, max(tile400.x, tile400.y));
float2 tile100 = abs(frac(p / 100.0) - 0.5) * 100.0;
float seam100 = step(48.8, max(tile100.x, tile100.y));

float2 tid = floor(p / 400.0);
float h = frac(sin(dot(tid, float2(12.9898, 78.233))) * 43758.5453);

// Matte Patlabor Tokyo-Bay Labor-Bay steel-concrete slate (clean Ligne Claire mid-low luminance)
float3 baseCol = lerp(float3(0.115, 0.145, 0.168), float3(0.148, 0.178, 0.198), h);

// Industrial bolted plate border inside each 400x400 bay module
float innerFrame = step(172.0, max(tile400.x, tile400.y)) * (1.0 - step(180.0, max(tile400.x, tile400.y)));
baseCol = lerp(baseCol, float3(0.20, 0.23, 0.25), innerFrame * 0.55);

// Yellow-ochre Clamp-07 safety lane framing the Boss Arena center (4800, 4800) at +-560 cm
float2 relBay = abs(p - float2(4800.0, 4800.0));
float bayEdge = max(relBay.x, relBay.y);
float safetyBand = step(548.0, bayEdge) * (1.0 - step(574.0, bayEdge));
float chevron = step(0.5, frac((p.x + p.y) / 64.0));
float3 hazardCol = lerp(float3(0.05, 0.06, 0.07), float3(0.66, 0.48, 0.08), chevron);
baseCol = lerp(baseCol, hazardCol, safetyBand * 0.88);

// Inner white-putty tactical walkway guide at +-300 cm
float walkGuide = step(294.0, bayEdge) * (1.0 - step(306.0, bayEdge));
baseCol = lerp(baseCol, float3(0.42, 0.46, 0.46), walkGuide * 0.55);

// Crisp Ligne Claire inked deck seams
baseCol = lerp(baseCol, float3(0.014, 0.020, 0.028), saturate(seam400 * 0.96 + seam100 * 0.48));
return baseCol;
""".strip(),
    )
    MAT_LIB.connect_material_expressions(wpos_f, "", custom_f, "WPos")
    f_metal = MAT_LIB.create_material_expression(deck_mat, unreal.MaterialExpressionConstant, -240, 120)
    f_metal.set_editor_property("r", 0.20)
    f_rough = MAT_LIB.create_material_expression(deck_mat, unreal.MaterialExpressionConstant, -240, 200)
    f_rough.set_editor_property("r", 0.74)
    MAT_LIB.connect_material_property(custom_f, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(f_metal, "", unreal.MaterialProperty.MP_METALLIC)
    MAT_LIB.connect_material_property(f_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MAT_LIB.recompile_material(deck_mat)
    EDITOR_ASSET_LIB.save_asset(deck_path)

    unreal.log("[MorgueMap] Built M_PP_LigneClaire_RealRobot & M_OVA_LaborDeckFloor.")
    return pp_mat, deck_mat


def spawn_industrial_prop(actor_sub, label, mesh_path, loc, scale, rot, mat):
    act = actor_sub.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc), unreal.Rotator(*rot))
    if not act:
        return None
    act.set_actor_label(label)
    smc = act.static_mesh_component
    smc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    smc.set_static_mesh(unreal.load_asset(mesh_path))
    if mat:
        smc.set_material(0, mat)
    act.set_actor_scale3d(unreal.Vector(*scale))
    smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    return act


def spawn_industrial_real_robot_props(actor_sub):
    """Places Patlabor/GITS industrial hangar architecture around Clamp-07 perimeter (zero walkway obstruction)."""
    cube = "/Engine/BasicShapes/Cube.Cube"
    cyl = "/Engine/BasicShapes/Cylinder.Cylinder"

    m_dark = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_BulkheadDark")
    m_bulk = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_Bulkhead")
    m_joint = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_JointDark")
    m_yellow = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_ArmorYellow")
    m_caution = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/M_OVA_CautionStripe")
    m_cyan = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_BeamCyan")
    m_red = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_ArmorRed")
    m_sensor = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_SensorRed")

    # 1. Overhead Industrial Gantry Crane Pillars & High Yellow Cross-Beam (placed on NW/NE/SE perimeter so SW camera sightline is 100% clear!)
    pillar_coords = [
        (4040.0, 5480.0),
        (5480.0, 4120.0),
        (5480.0, 5480.0),
    ]
    for i, (px, py) in enumerate(pillar_coords):
        spawn_industrial_prop(actor_sub, f"LaborProp_GantryPillar_{i+1}", cube, (px, py, 270.0), (0.65, 0.65, 5.4), (0.0, 0.0, 0.0), m_dark)
        spawn_industrial_prop(actor_sub, f"LaborProp_GantryBase_{i+1}", cube, (px, py, 32.0), (0.95, 0.95, 0.64), (0.0, 0.0, 0.0), m_caution)

    # High overhead crane girder rail spanning North-East bay (Z = 520 cm, cleanly above camera sightline)
    spawn_industrial_prop(actor_sub, "LaborProp_OverheadCraneBeam_N", cube, (4760.0, 5480.0, 520.0), (14.8, 0.55, 0.55), (0.0, 0.0, 0.0), m_yellow)
    spawn_industrial_prop(actor_sub, "LaborProp_OverheadCraneBeam_E", cube, (5480.0, 4800.0, 520.0), (0.55, 14.2, 0.55), (0.0, 0.0, 0.0), m_yellow)
    spawn_industrial_prop(actor_sub, "LaborProp_CraneHoistCarriage", cube, (5050.0, 5480.0, 475.0), (1.3, 0.9, 0.55), (0.0, 0.0, 0.0), m_joint)

    # 2. Night Swallow Sealed Shuttle Docking Collar (NW Bay Bulkhead landmark near Tar-Sem & EV-04)
    spawn_industrial_prop(actor_sub, "LaborProp_NightSwallow_Hull", cube, (4060.0, 5280.0, 180.0), (1.8, 3.8, 3.4), (0.0, 0.0, 0.0), m_bulk)
    spawn_industrial_prop(actor_sub, "LaborProp_NightSwallow_ClampCollar", cyl, (4155.0, 5280.0, 155.0), (2.2, 2.2, 0.45), (0.0, 90.0, 0.0), m_caution)
    spawn_industrial_prop(actor_sub, "LaborProp_NightSwallow_AirlockDoor", cyl, (4165.0, 5280.0, 155.0), (1.7, 1.7, 0.25), (0.0, 90.0, 0.0), m_dark)
    spawn_industrial_prop(actor_sub, "LaborProp_NightSwallow_LockLight", cube, (4180.0, 5280.0, 255.0), (0.12, 0.75, 0.14), (0.0, 0.0, 0.0), m_sensor)

    # 3. 45cm Recycling Waste Hatch Alcove (SE Bay near Nul & EV-03 — visual environmental storytelling!)
    spawn_industrial_prop(actor_sub, "LaborProp_WasteDuct_Housing", cube, (5340.0, 4340.0, 120.0), (1.2, 2.0, 2.4), (0.0, 0.0, 0.0), m_dark)
    spawn_industrial_prop(actor_sub, "LaborProp_WasteHatch_45cmRing", cyl, (5275.0, 4340.0, 105.0), (0.85, 0.85, 0.25), (0.0, 90.0, 0.0), m_caution)
    spawn_industrial_prop(actor_sub, "LaborProp_WasteHatch_45cmCover", cyl, (5265.0, 4340.0, 105.0), (0.55, 0.55, 0.18), (0.0, 90.0, 0.0), m_joint)
    spawn_industrial_prop(actor_sub, "LaborProp_WasteHatch_Pipe", cyl, (5340.0, 4210.0, 210.0), (0.38, 0.38, 3.8), (0.0, 0.0, 0.0), m_bulk)

    # 4. Industrial Hydraulic Coolant Tanks & Salvage Cargo Containers along back/far bay walls (zero foreground occlusion!)
    spawn_industrial_prop(actor_sub, "LaborProp_CoolantTank_01", cyl, (4620.0, 5400.0, 110.0), (0.85, 0.85, 2.2), (0.0, 0.0, 0.0), m_bulk)
    spawn_industrial_prop(actor_sub, "LaborProp_CoolantTank_02", cyl, (4730.0, 5400.0, 110.0), (0.85, 0.85, 2.2), (0.0, 0.0, 0.0), m_yellow)
    spawn_industrial_prop(actor_sub, "LaborProp_CargoContainer_01", cube, (4960.0, 4090.0, 75.0), (2.4, 1.2, 1.5), (0.0, 0.0, 0.0), m_red)
    spawn_industrial_prop(actor_sub, "LaborProp_CargoContainer_02", cube, (5320.0, 4760.0, 75.0), (1.3, 2.2, 1.5), (0.0, 0.0, 0.0), m_bulk)
    spawn_industrial_prop(actor_sub, "LaborProp_BerthStatusPylon", cube, (4960.0, 5360.0, 145.0), (0.45, 0.45, 2.9), (0.0, 0.0, 0.0), m_joint)
    spawn_industrial_prop(actor_sub, "LaborProp_BerthStatusBeacon", cube, (4960.0, 5360.0, 295.0), (0.50, 0.50, 0.20), (0.0, 0.0, 0.0), m_cyan)


def build_morgue_dock07_map():
    if not EDITOR_ASSET_LIB.does_asset_exist(SRC_MAP):
        raise RuntimeError(f"Source map missing: {SRC_MAP}")

    pp_ligne, deck_mat = create_patlabor_ligne_claire_materials()

    if not EDITOR_ASSET_LIB.does_asset_exist(DST_MAP):
        if not EDITOR_ASSET_LIB.duplicate_asset(SRC_MAP, DST_MAP):
            raise RuntimeError(f"Failed to duplicate {SRC_MAP} -> {DST_MAP}")
        EDITOR_ASSET_LIB.save_asset(DST_MAP, only_if_is_dirty=False)

    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if not level_sub.load_level(DST_MAP):
        raise RuntimeError(f"Failed to load {DST_MAP}")

    # 1. Clean old story/clue/prop/drone actors for strict idempotency
    for act in list(actor_sub.get_all_level_actors()):
        lbl = act.get_actor_label()
        if isinstance(act, (unreal.ProtoClueInteractable, unreal.ProtoStoryNPC, unreal.ProtoStoryTriggerZone)):
            actor_sub.destroy_actor(act)
        elif isinstance(act, unreal.ProtoEnemyCharacter) and not isinstance(act, unreal.ProtoBossCharacter):
            actor_sub.destroy_actor(act)
        elif lbl.startswith("LaborProp_"):
            actor_sub.destroy_actor(act)

    # 2. Apply Patlabor/GITS Ligne Claire Post-Process & Industrial Labor-Bay Deck Material + Lighting
    for act in list(actor_sub.get_all_level_actors()):
        if isinstance(act, unreal.PostProcessVolume):
            settings = act.get_editor_property("settings")
            settings.set_editor_property("override_bloom_intensity", True)
            settings.set_editor_property("bloom_intensity", 0.18)
            settings.set_editor_property("override_motion_blur_amount", True)
            settings.set_editor_property("motion_blur_amount", 0.0)
            settings.set_editor_property("override_auto_exposure_method", True)
            settings.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
            settings.set_editor_property("override_auto_exposure_bias", True)
            settings.set_editor_property("auto_exposure_bias", 0.15)
            settings.set_editor_property(
                "weighted_blendables",
                unreal.WeightedBlendables(array=[unreal.WeightedBlendable(weight=1.0, object=pp_ligne)]),
            )
            act.set_editor_property("settings", settings)
            unreal.log("[MorgueMap] Applied M_PP_LigneClaire_RealRobot to ADR_PostProcessVolume.")
        elif isinstance(act, unreal.DirectionalLight):
            # Crisp overcast Tokyo-Bay angled key light (Movable = ADR dynamic shadows, zero unbuilt lighting warning!)
            act.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
            act.light_component.set_editor_property("intensity", 4.6)
            act.light_component.set_editor_property("light_color", unreal.Color(238, 246, 255, 255))
        elif isinstance(act, unreal.SkyLight):
            act.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
            act.light_component.set_editor_property("intensity", 0.68)
            act.light_component.set_editor_property("light_color", unreal.Color(156, 198, 224, 255))
        elif isinstance(act, unreal.ProtoDungeonGenerator):
            act.set_editor_property("floor_material", deck_mat)
            act.generate_hangar_sector(1991)
            unreal.log("[MorgueMap] Regenerated Hangar Sector with M_OVA_LaborDeckFloor.")
        elif isinstance(act, unreal.RecastNavMesh):
            act.set_editor_property("runtime_generation", unreal.RuntimeGenerationType.DYNAMIC)
            unreal.log("[MorgueMap] Set RecastNavMesh RuntimeGeneration = DYNAMIC (zero rebuild warning!).")
        elif isinstance(act, unreal.ProtoBossCharacter):
            act.set_actor_location(unreal.Vector(5120.0, 5120.0, 227.0), False, True)
            act.set_actor_rotation(unreal.Rotator(0.0, -135.0, 0.0), True)

    # 3. Spawn 4 Escort Drones cleanly behind the NE Boss Warden Berth
    bp_enemy = EDITOR_ASSET_LIB.load_asset("/Game/Blueprints/BP_ProtoDummySmallEnemy")
    if bp_enemy:
        enemy_cls = bp_enemy.generated_class()
        escort_positions = [
            (5320.0, 5020.0, 92.0),
            (5020.0, 5320.0, 92.0),
            (5360.0, 5240.0, 92.0),
            (5240.0, 5360.0, 92.0),
        ]
        for idx, (ex, ey, ez) in enumerate(escort_positions):
            e = actor_sub.spawn_actor_from_class(enemy_cls, unreal.Vector(ex, ey, ez), unreal.Rotator(0.0, -135.0, 0.0))
            if e:
                e.set_actor_label(f"WardenEscortDrone_{idx + 1:02d}")

    # 4. Spawn Patlabor / GITS Industrial Real-Robot Hangar Props
    spawn_industrial_real_robot_props(actor_sub)

    # 5. Spawn 5 Physical 3D Korean Clues
    clue_cls = unreal.ProtoClueInteractable
    for spec in CLUE_SPECS:
        x, y, z = spec["pos"]
        act = actor_sub.spawn_actor_from_class(clue_cls, unreal.Vector(x, y, z), unreal.Rotator(0.0, 0.0, 0.0))
        if not act:
            raise RuntimeError(f"Failed to spawn {spec['code']}")
        act.set_actor_label(f"Clue_{spec['code']}_{spec['index']}")
        act.set_editor_property("clue_index", int(spec["index"]))
        act.set_editor_property("clue_code", spec["code"])
        act.set_editor_property("clue_title", spec["title"])
        act.set_editor_property("clue_summary", spec["summary"])
        act.set_editor_property("vauban_note", spec["vauban"])

    # 6. Spawn 6 Interactive 3D RPG Story NPCs (profiles auto-loaded from data/story/morgue_dock07_dialogue.json)
    npc_cls = unreal.ProtoStoryNPC
    for spec in NPC_SPECS:
        x, y, z = spec["pos"]
        npc = actor_sub.spawn_actor_from_class(npc_cls, unreal.Vector(x, y, z), unreal.Rotator(0.0, 0.0, spec["yaw"]))
        if not npc:
            raise RuntimeError(f"Failed to spawn NPC {spec['id']}")
        npc.set_actor_label(spec["label"])
        npc.configure_for_npc_profile(spec["id"], spec["archetype"])

    # 7. Spawn 4 Spatial Story Trigger Zones (Korean Radio Comms)
    zone_cls = unreal.ProtoStoryTriggerZone
    for spec in TRIGGER_ZONE_SPECS:
        x, y, z = spec["pos"]
        zone = actor_sub.spawn_actor_from_class(zone_cls, unreal.Vector(x, y, z), unreal.Rotator(0.0, 0.0, 0.0))
        if not zone:
            raise RuntimeError(f"Failed to spawn TriggerZone {spec['id']}")
        zone.set_actor_label(spec["label"])
        zone.set_editor_property("zone_id", spec["id"])
        zone.set_editor_property("comms_speaker", spec["speaker"])
        zone.set_editor_property("comms_line", spec["line"])
        zone.set_editor_property("grant_story_flag", spec["flag"])

    # 8. Build Navigation cleanly in editor before saving so NavMesh is immediately ready with ZERO warning
    try:
        ed_world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        if ed_world:
            nav_sys = unreal.NavigationSystemV1.get_navigation_system(ed_world)
            if nav_sys:
                nav_sys.build()
                unreal.log("[MorgueMap] Triggered NavigationSystemV1.build() cleanly.")
    except Exception as exc:
        unreal.log_warning(f"[MorgueMap] Optional editor NavMesh build note: {exc}")

    level_sub.save_current_level()
    unreal.log(
        f"[MorgueMap] SUCCESS! Saved Patlabor/GITS Ligne Claire {DST_MAP} "
        f"({len(CLUE_SPECS)} Korean Clues, {len(NPC_SPECS)} JSON RPG NPCs, 4 Trigger Zones, Industrial Props)."
    )


if __name__ == "__main__":
    build_morgue_dock07_map()
