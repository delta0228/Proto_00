"""
Proto_00 (alpha_00) — Wave 1-2 Visual Reality & Believability Overhaul for `/Game/Maps/L_Morgue_Dock07`.

Directly addresses every core visual believability gap:
  1. Dawn-02:17 Lighting Contrast (ADR compliant: 1 Movable DirectionalLight + SkyLight + Shadow-OFF local PointLights):
     - Cold pre-dawn orbital steel-blue key light + deep twilight skylight
     - Warm sodium-amber spill pouring from Night Swallow's sealed airlock & Clamp-07
     - Crimson emergency hazard lights at the Mecha Warden berth & 45cm waste hatch
     - Built-in white-cyan forensic worklights on all 5 evidence stands
  2. Material Differentiation (Weathered Industrial Floor):
     - `M_OVA_LaborDeckFloor` now drives BOTH BaseColor AND dynamic Roughness/Metallic:
       glossy oil/coolant puddles (Roughness 0.16) reflecting amber/red lights vs dry scuffed
       concrete/steel plates (Roughness 0.78), cable trenches, drainage grates, & bay markings!
  3. Narrative Crime-Scene Centerpiece:
     - Night Swallow Shuttle Hull + Clamp-07 Hydraulic Collar + Warm Lit Viewport + Sealed Airlock
     - Yellow-black Bureau crime-scene containment stanchions & cables/hoses/tool crates/ladder
     - Overhead Zero-G Rigging Rail above EV-02 & 45cm Recycling Waste Hatch at EV-03
     - Distant Orbital Docking Ring & Star-Bay backdrop for true Space-Opera scale!
  4. Hero Investigator Visual Upgrade:
     - Upgrades `BP_ProtoPlayerCharacter` into a grounded Imperial Bureau Orbital Investigator
       (slate-navy armored field coat, utility vest, field backpack + antenna, angled visor head,
       forensic cyan wrist scanner, grounded boots — replaces toy blue/white block mannequin).

Usage:
  UnrealEditor-Cmd.exe Proto_00.uproject -ExecutePythonScript=scripts/ue5_morgue_mission_setup.py -unattended -nop4 -nosplash
"""

import unreal

SRC_MAP = "/Game/Maps/L_Phase3_HangarSector"
DST_MAP = "/Game/Maps/L_Morgue_Dock07"
OVA_DIR = "/Game/Materials/OVA"

ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDITOR_ASSET_LIB = unreal.EditorAssetLibrary
MAT_LIB = unreal.MaterialEditingLibrary
BP_LIB = unreal.BlueprintEditorLibrary
SUBOBJ_SUBSYS = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SUBOBJ_LIB = unreal.SubobjectDataBlueprintFunctionLibrary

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
        "line": "밤제비호의 7번 도킹 클램프가 아직 차갑군. 현장의 물증을 감식하고[E] 목격자들의 모순을 파헤쳐 봐.",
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
        "line": "저 450cm 붉은 메카 워든 앞이 카일 렌이야. 다섯 가지 물증을 모두 확보한 뒤 정면으로 대질해!",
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
    """Creates refined Patlabor/GITS Ligne Claire Post-Process & weathered oil-stained Labor-Bay deck material."""
    # 1. M_PP_LigneClaire_RealRobot (Crisp 1.35px silhouette + 0.9px panel ink + dramatic dawn shadow contrast)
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
    pp_custom.set_editor_property("description", "Patlabor/GITS Dawn Ligne Claire Ink + Atmospheric Cel")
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

// 1. Refined 3-band Ligne Claire cel response preserving real local light falloff & specular oil glints
float lumCol = dot(col, float3(0.2126, 0.7152, 0.0722));
float lumDiff = dot(diff, float3(0.2126, 0.7152, 0.0722));
float isEmissive = step(1.45, lumCol);

float lightRatio = clamp(lumCol / max(lumDiff, 0.012), 0.0, 4.5);
float celRatio = 0.28;
if (lightRatio > 1.35)
    celRatio = 1.62;
else if (lightRatio > 0.50)
    celRatio = 0.98;
else
    celRatio = 0.30;

float3 celCol = col * (celRatio / max(lightRatio, 0.001));
// Blend 54% cel so local warm shuttle lights, red hazard beacons, & wet floor reflections remain rich!
float3 graded = lerp(lerp(col, celCol, 0.54), col, isEmissive);

// Dawn 02:17 Tokyo-Bay / Orbital Dock cool deep-cyan shadow contrast vs warm sodium highlights
float shadowMask = 1.0 - smoothstep(0.06, 0.38, lumCol);
graded *= lerp(float3(1.03, 1.00, 0.96), float3(0.76, 0.92, 1.12), shadowMask);

// Subtle orbital dock aerial depth haze separating far gantry / backdrop from active crime scene
float haze = smoothstep(2300.0, 6800.0, d0) * 0.34 * (1.0 - isEmissive);
graded = lerp(graded, float3(0.032, 0.056, 0.082), haze);

// 2. Refined Ligne Claire Ink (clean 1.4px silhouette + crisp 1.0px mechanical panel crease)
float2 off1[4] = { float2(px.x, 0.0), float2(-px.x, 0.0), float2(0.0, px.y), float2(0.0, -px.y) };
float2 off2[4] = {
    float2(px.x * 1.40, px.y * 1.40),
    float2(-px.x * 1.40, px.y * 1.40),
    float2(px.x * 1.40, -px.y * 1.40),
    float2(-px.x * 1.40, -px.y * 1.40)
};

float depthEdge = 0.0;
float normalEdge = 0.0;
[unroll]
for (int i = 0; i < 4; i++)
{
    float2 su = uv + off1[i];
    float ds = SceneTextureLookup(su, 1, false).r;
    float3 ns = normalize(SceneTextureLookup(su, 8, false).rgb + float3(0.0, 0.0, 0.0001));
    depthEdge = max(depthEdge, abs(d0 - ds) / max(d0, 1.0));
    normalEdge = max(normalEdge, 1.0 - dot(n0, ns));
}
[unroll]
for (int j = 0; j < 4; j++)
{
    float2 su2 = uv + off2[j];
    float ds2 = SceneTextureLookup(su2, 1, false).r;
    depthEdge = max(depthEdge, abs(d0 - ds2) / max(d0, 1.0));
}

float distInkFade = 1.0 - smoothstep(2800.0, 5600.0, d0) * 0.62;
float boldSilhouette = smoothstep(0.012, 0.026, depthEdge);
float fineCrease = smoothstep(0.24, 0.48, normalEdge) * 0.72;
float inkMask = saturate(max(boldSilhouette, fineCrease)) * distInkFade * (1.0 - isEmissive * 0.88);

float3 comicInk = float3(0.007, 0.012, 0.019);
graded = lerp(graded, comicInk, inkMask * 0.88);

// 3. Ultra-fine 35mm theatrical film grain + subtle theatrical vignette
float grainSeed = dot(floor(ScreenUV.xy * float2(1920.0, 1080.0)), float2(12.9898, 78.233));
float grain = (frac(sin(grainSeed) * 43758.5453) - 0.5) * 0.014;
float2 vigUV = ScreenUV.xy - 0.5;
float vig = 1.0 - dot(vigUV, vigUV) * 0.36;
graded = max(graded * vig + grain * (0.35 + lumCol * 0.65), 0.0);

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

    # 2. M_OVA_LaborDeckFloor (Weathered steel-concrete bay + oil/coolant puddles [low roughness!] + cable trenches + docking lanes)
    deck_mat, deck_path = create_or_reset_material("M_OVA_LaborDeckFloor", OVA_DIR)
    wpos_f = MAT_LIB.create_material_expression(deck_mat, unreal.MaterialExpressionWorldPosition, -580, -60)

    # BaseColor custom node: weathered plates, oil stains, drainage grates, cable grooves, docking markings
    custom_f = MAT_LIB.create_material_expression(deck_mat, unreal.MaterialExpressionCustom, -240, -100)
    custom_f.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom_f.set_editor_property("description", "Weathered Clamp-07 Industrial Dock Deck BaseColor")
    inp_wp = unreal.CustomInput()
    inp_wp.set_editor_property("input_name", "WPos")
    custom_f.set_editor_property("inputs", [inp_wp])
    custom_f.set_editor_property(
        "code",
        """
float2 p = WPos.xy;
float2 tile400 = abs(frac((p + 200.0) / 400.0) - 0.5) * 400.0;
float seam400 = step(196.0, max(tile400.x, tile400.y));
float2 tid = floor(p / 400.0);
float h = frac(sin(dot(tid, float2(12.9898, 78.233))) * 43758.5453);

// Organic multi-frequency scuffing & coolant/oil puddle mask (breaks uniform dev-grid look!)
float n1 = sin(p.x * 0.0085 + sin(p.y * 0.006)) * cos(p.y * 0.0095 - cos(p.x * 0.005));
float n2 = sin((p.x + p.y) * 0.023) * cos((p.x - p.y) * 0.019);
float oilPuddle = smoothstep(0.32, 0.62, n1 * 0.7 + n2 * 0.35);
float wearLane = smoothstep(-0.2, 0.5, sin(p.x * 0.004 - p.y * 0.004));

// Base weathered orbital concrete/steel
float3 baseCol = lerp(float3(0.082, 0.106, 0.128), float3(0.124, 0.148, 0.168), h * 0.6 + wearLane * 0.4);
// Darken oil/coolant puddles
baseCol = lerp(baseCol, float3(0.028, 0.042, 0.054), oilPuddle * 0.72);

// Recessed steel drainage grates & cable channels running parallel to Clamp-07
float cableChannel = step(abs(p.y - 4600.0), 22.0) + step(abs(p.x - 4540.0), 18.0);
float grateRib = step(0.55, frac((p.x + p.y) / 14.0));
baseCol = lerp(baseCol, lerp(float3(0.02, 0.028, 0.036), float3(0.16, 0.19, 0.21), grateRib), saturate(cableChannel) * 0.85);

// Yellow-ochre Clamp-07 docking perimeter hazard chevrons around (4800, 4800)
float2 relBay = abs(p - float2(4800.0, 4800.0));
float bayEdge = max(relBay.x, relBay.y);
float safetyBand = step(548.0, bayEdge) * (1.0 - step(576.0, bayEdge));
float chevron = step(0.5, frac((p.x + p.y) / 56.0));
float3 hazardCol = lerp(float3(0.04, 0.05, 0.06), float3(0.64, 0.44, 0.06), chevron);
// Scuffed paint wear on hazard lines
baseCol = lerp(baseCol, hazardCol, safetyBand * (0.78 - oilPuddle * 0.35));

// Subtle white-putty docking alignment guide lines leading toward Night Swallow (NW)
float dockGuide = step(abs(p.y - 5120.0), 8.0) * step(4150.0, p.x) * step(p.x, 4700.0);
baseCol = lerp(baseCol, float3(0.45, 0.48, 0.46), dockGuide * 0.55);

// Crisp weathered plate expansion joints (no sterile uniform dev checkerboard!)
baseCol = lerp(baseCol, float3(0.012, 0.018, 0.024), seam400 * 0.88);
return baseCol;
""".strip(),
    )
    MAT_LIB.connect_material_expressions(wpos_f, "", custom_f, "WPos")

    # Roughness custom node: wet oil/coolant puddles = 0.14 glossy sheen, dry concrete/steel = 0.78!
    custom_r = MAT_LIB.create_material_expression(deck_mat, unreal.MaterialExpressionCustom, -240, 120)
    custom_r.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    custom_r.set_editor_property("description", "Oil Puddle vs Dry Deck Roughness")
    inp_wpr = unreal.CustomInput()
    inp_wpr.set_editor_property("input_name", "WPos")
    custom_r.set_editor_property("inputs", [inp_wpr])
    custom_r.set_editor_property(
        "code",
        """
float2 p = WPos.xy;
float n1 = sin(p.x * 0.0085 + sin(p.y * 0.006)) * cos(p.y * 0.0095 - cos(p.x * 0.005));
float n2 = sin((p.x + p.y) * 0.023) * cos((p.x - p.y) * 0.019);
float oilPuddle = smoothstep(0.32, 0.62, n1 * 0.7 + n2 * 0.35);
return lerp(0.78, 0.14, oilPuddle);
""".strip(),
    )
    MAT_LIB.connect_material_expressions(wpos_f, "", custom_r, "WPos")

    f_metal = MAT_LIB.create_material_expression(deck_mat, unreal.MaterialExpressionConstant, -240, 260)
    f_metal.set_editor_property("r", 0.34)
    MAT_LIB.connect_material_property(custom_f, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(f_metal, "", unreal.MaterialProperty.MP_METALLIC)
    MAT_LIB.connect_material_property(custom_r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MAT_LIB.recompile_material(deck_mat)
    EDITOR_ASSET_LIB.save_asset(deck_path)

    # 3. Warm Sodium-Amber Emissive Material for Night Swallow Interior Light Spill & Amber Cordon Tape
    amber_mat, amber_path = create_or_reset_material("M_OVA_WarmAmberEmissive", OVA_DIR)
    a_base = MAT_LIB.create_material_expression(amber_mat, unreal.MaterialExpressionConstant3Vector, -300, -60)
    a_base.set_editor_property("constant", unreal.LinearColor(1.0, 0.62, 0.18, 1.0))
    a_em = MAT_LIB.create_material_expression(amber_mat, unreal.MaterialExpressionConstant3Vector, -300, 80)
    a_em.set_editor_property("constant", unreal.LinearColor(2.4, 1.15, 0.25, 1.0))
    MAT_LIB.connect_material_property(a_base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(a_em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MAT_LIB.recompile_material(amber_mat)
    EDITOR_ASSET_LIB.save_asset(amber_path)

    unreal.log("[MorgueMap] Built M_PP_LigneClaire_RealRobot, weathered M_OVA_LaborDeckFloor, & M_OVA_WarmAmberEmissive.")
    return pp_mat, deck_mat, amber_mat


def upgrade_hero_investigator_blueprint():
    """
    Re-styles BP_ProtoPlayerCharacter from a toy white/blue block mannequin into a grounded
    Imperial Bureau Orbital Investigator (dark slate-navy armored coat, matte utility vest,
    field backpack with comms antenna, angled visor helmet, glowing cyan wrist scanner, heavy boots).
    """
    bp_path = "/Game/Blueprints/BP_ProtoPlayerCharacter"
    bp = EDITOR_ASSET_LIB.load_asset(bp_path)
    if not bp:
        return

    m_dark = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_BulkheadDark")
    m_bulk = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_Bulkhead")
    m_joint = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_JointDark")
    m_white = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_ArmorWhite")
    m_cyan = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_BeamCyan")
    m_yellow = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_ArmorYellow")
    m_olive = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_DroneOlive")

    # Re-skin existing subobjects on BP_ProtoPlayerCharacter to grounded Investigator palette
    bp.modify()
    handles = SUBOBJ_SUBSYS.k2_gather_subobject_data_for_blueprint(bp)
    for h in handles:
        data = SUBOBJ_SUBSYS.k2_find_subobject_data_from_handle(h)
        if data is None:
            continue
        name = str(SUBOBJ_LIB.get_variable_name(data))
        obj = SUBOBJ_LIB.get_object_for_blueprint(data, bp)
        if not isinstance(obj, unreal.StaticMeshComponent):
            continue
        obj.modify()
        # Grounded Patlabor-2 / GITS Imperial Orbital Investigator silhouette & palette (all 21 OVA_* parts!)
        if name in ("OVA_Torso", "OVA_ArmL", "OVA_ArmR"):
            if m_olive:
                obj.set_material(0, m_olive)
        elif name in ("OVA_ChestHatch", "OVA_Pelvis", "OVA_ShinL", "OVA_ShinR", "OVA_ThighL", "OVA_ThighR"):
            if m_dark:
                obj.set_material(0, m_dark)
        elif name in ("OVA_FootL", "OVA_FootR"):
            if m_joint:
                obj.set_material(0, m_joint)
        elif name == "OVA_WaistRed":
            if m_yellow:
                obj.set_material(0, m_yellow)
        elif name in ("OVA_ShoulderL", "OVA_ShoulderR"):
            # Slim human-scale coat shoulders instead of blocky Gundam pauldrons
            obj.set_relative_scale3d(unreal.Vector(0.18, 0.14, 0.14))
            if m_dark:
                obj.set_material(0, m_dark)
        elif name == "OVA_Backpack":
            # Compact forensic field pack
            obj.set_relative_location(unreal.Vector(-15.0, 0.0, 44.0), False, False)
            obj.set_relative_scale3d(unreal.Vector(0.12, 0.24, 0.28))
            if m_dark:
                obj.set_material(0, m_dark)
        elif name == "OVA_Head":
            if m_bulk:
                obj.set_material(0, m_bulk)
        elif name == "OVA_Visor":
            if m_cyan:
                obj.set_material(0, m_cyan)
        elif name == "OVA_Crest":
            obj.set_relative_scale3d(unreal.Vector(0.08, 0.10, 0.04))
            if m_yellow:
                obj.set_material(0, m_yellow)
        elif name == "OVA_SaberHilt":
            # Repurpose left-hand hilt into a glowing cyan wrist forensic scanner pad!
            obj.set_relative_location(unreal.Vector(16.0, -25.0, 26.0), False, False)
            obj.set_relative_rotation(unreal.Rotator(0.0, -22.0, 12.0), False, False)
            obj.set_relative_scale3d(unreal.Vector(0.12, 0.14, 0.04))
            if m_cyan:
                obj.set_material(0, m_cyan)
        elif name == "OVA_BeamSaber":
            # Completely stow/hide the giant beam saber rod so it never photobombs OTS conversations
            obj.set_relative_location(unreal.Vector(0.0, 0.0, 0.0), False, False)
            obj.set_relative_scale3d(unreal.Vector(0.001, 0.001, 0.001))
            obj.set_visibility(False)
            obj.set_hidden_in_game(True)
        elif name == "OVA_BeamRifle":
            # Holster investigator sidearm neatly at right hip instead of waving a rifle during interrogation
            obj.set_relative_location(unreal.Vector(-2.0, 21.0, 14.0), False, False)
            obj.set_relative_rotation(unreal.Rotator(0.0, -78.0, 0.0), False, False)
            obj.set_relative_scale3d(unreal.Vector(0.22, 0.055, 0.095))
            if m_joint:
                obj.set_material(0, m_joint)

    BP_LIB.compile_blueprint(bp)
    EDITOR_ASSET_LIB.save_asset(bp_path, only_if_is_dirty=False)
    unreal.log("[MorgueMap] Upgraded BP_ProtoPlayerCharacter to grounded Orbital Investigator silhouette & palette.")


def spawn_prop(actor_sub, label, mesh_path, loc, scale, rot, mat):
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


def spawn_dawn_point_light(actor_sub, label, loc, color_rgb, intensity, radius):
    light = actor_sub.spawn_actor_from_class(unreal.PointLight, unreal.Vector(*loc), unreal.Rotator(0.0, 0.0, 0.0))
    if not light:
        return None
    light.set_actor_label(label)
    lc = light.point_light_component
    lc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    lc.set_editor_property("cast_shadows", False)  # Strictly obeys ADR: local PointLight shadow OFF!
    lc.set_editor_property("intensity_units", unreal.LightUnits.UNITLESS)
    lc.set_editor_property("intensity", float(intensity))
    lc.set_editor_property("attenuation_radius", float(radius))
    lc.set_editor_property("light_color", unreal.Color(color_rgb[0], color_rgb[1], color_rgb[2], 255))
    return light


def spawn_crime_scene_set_dressing(actor_sub, amber_mat):
    """Builds a cohesive Clamp-07 Orbital Crime Scene: Night Swallow hull, cordon, cables, 45cm hatch, cranes & star-bay."""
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
    m_olive = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_DroneOlive")

    # 1. NIGHT SWALLOW SEALED SHUTTLE CENTERPIECE (NW Deck Landmark — massive hull + warm lit viewport + Clamp-07 collar!)
    spawn_prop(actor_sub, "LaborProp_NightSwallow_MainHull", cube, (4020.0, 5260.0, 175.0), (2.4, 5.2, 3.2), (0.0, 0.0, 0.0), m_bulk)
    spawn_prop(actor_sub, "LaborProp_NightSwallow_UpperFairing", cube, (3990.0, 5260.0, 345.0), (1.7, 4.4, 0.9), (0.0, 0.0, 0.0), m_dark)
    spawn_prop(actor_sub, "LaborProp_NightSwallow_WarmViewport", cube, (4142.0, 5360.0, 225.0), (0.08, 1.35, 0.34), (0.0, 0.0, 0.0), amber_mat)
    # 7th Docking Clamp heavy hydraulic collar & dual clamp jaws
    spawn_prop(actor_sub, "LaborProp_Clamp07_Collar", cyl, (4155.0, 5140.0, 145.0), (2.2, 2.2, 0.42), (0.0, 90.0, 0.0), m_caution)
    spawn_prop(actor_sub, "LaborProp_Clamp07_SealedDoor", cyl, (4168.0, 5140.0, 145.0), (1.65, 1.65, 0.22), (0.0, 90.0, 0.0), m_dark)
    spawn_prop(actor_sub, "LaborProp_Clamp07_RedLockBar", cube, (4184.0, 5140.0, 252.0), (0.12, 0.88, 0.12), (0.0, 0.0, 0.0), m_sensor)
    spawn_prop(actor_sub, "LaborProp_Clamp07_UpperJaw", cube, (4215.0, 5140.0, 280.0), (1.1, 0.42, 0.28), (0.0, -14.0, 0.0), m_yellow)
    spawn_prop(actor_sub, "LaborProp_Clamp07_LowerRamp", cube, (4240.0, 5140.0, 14.0), (1.6, 1.9, 0.26), (0.0, 8.0, 0.0), m_joint)

    # 2. CRIME SCENE CONTAINMENT CORDON (Bureau Yellow-Amber Stanchions & Tape Rails framing the sealed shuttle zone!)
    stanchions = [
        (4340.0, 4960.0),
        (4480.0, 4960.0),
        (4480.0, 5100.0),
        (4480.0, 5240.0),
    ]
    for idx, (sx, sy) in enumerate(stanchions):
        spawn_prop(actor_sub, f"LaborProp_CordonPost_{idx+1}", cyl, (sx, sy, 48.0), (0.10, 0.10, 0.96), (0.0, 0.0, 0.0), m_caution)
    spawn_prop(actor_sub, "LaborProp_CordonTape_1", cube, (4410.0, 4960.0, 80.0), (1.42, 0.04, 0.06), (0.0, 0.0, 0.0), amber_mat)
    spawn_prop(actor_sub, "LaborProp_CordonTape_2", cube, (4480.0, 5100.0, 80.0), (0.04, 2.82, 0.06), (0.0, 0.0, 0.0), amber_mat)

    # 3. OVERHEAD ZERO-G RIGGING RAIL ABOVE EV-02 (visualizes the ceiling magnetic boot track!)
    spawn_prop(actor_sub, "LaborProp_ZeroGRail_PostA", cube, (4110.0, 4660.0, 195.0), (0.28, 0.28, 3.9), (0.0, 0.0, 0.0), m_dark)
    spawn_prop(actor_sub, "LaborProp_ZeroGRail_PostB", cube, (4110.0, 4920.0, 195.0), (0.28, 0.28, 3.9), (0.0, 0.0, 0.0), m_dark)
    spawn_prop(actor_sub, "LaborProp_ZeroGRail_OverheadBeam", cube, (4170.0, 4790.0, 385.0), (1.4, 3.1, 0.22), (0.0, 0.0, 0.0), m_bulk)
    spawn_prop(actor_sub, "LaborProp_ZeroGRail_BootPrint1", cube, (4215.0, 4735.0, 372.0), (0.26, 0.14, 0.04), (0.0, 0.0, 12.0), m_cyan)
    spawn_prop(actor_sub, "LaborProp_ZeroGRail_BootPrint2", cube, (4215.0, 4805.0, 372.0), (0.26, 0.14, 0.04), (0.0, 0.0, -8.0), m_cyan)

    # 4. 45CM RECYCLING WASTE HATCH ALCOVE (SE Bay right beside EV-03 & Nul!)
    spawn_prop(actor_sub, "LaborProp_WasteDuct_Housing", cube, (5340.0, 4340.0, 125.0), (1.2, 2.2, 2.5), (0.0, 0.0, 0.0), m_dark)
    spawn_prop(actor_sub, "LaborProp_WasteHatch_45cmRing", cyl, (5272.0, 4340.0, 108.0), (0.85, 0.85, 0.24), (0.0, 90.0, 0.0), m_caution)
    spawn_prop(actor_sub, "LaborProp_WasteHatch_45cmCover", cyl, (5260.0, 4340.0, 108.0), (0.56, 0.56, 0.16), (0.0, 90.0, 0.0), m_joint)
    spawn_prop(actor_sub, "LaborProp_WasteHatch_RedWarning", cube, (5272.0, 4340.0, 178.0), (0.12, 0.36, 0.12), (0.0, 0.0, 0.0), m_sensor)
    spawn_prop(actor_sub, "LaborProp_WasteHatch_Pipe", cyl, (5340.0, 4210.0, 220.0), (0.36, 0.36, 4.2), (0.0, 0.0, 0.0), m_bulk)

    # 5. FLOOR CABLES, WORK PLATFORM, CARGO CRATES & INDUSTRIAL GANTRY (every prop serves the work deck!)
    spawn_prop(actor_sub, "LaborProp_FloorCable_1", cyl, (4450.0, 4600.0, 6.0), (0.10, 0.10, 5.2), (0.0, 90.0, 0.0), m_joint)
    spawn_prop(actor_sub, "LaborProp_FloorCable_2", cyl, (4650.0, 4490.0, 6.0), (0.10, 0.10, 3.8), (0.0, 90.0, 42.0), m_joint)
    spawn_prop(actor_sub, "LaborProp_WorkCrate_1", cube, (4940.0, 4120.0, 62.0), (2.2, 1.1, 1.24), (0.0, 0.0, 8.0), m_olive)
    spawn_prop(actor_sub, "LaborProp_WorkCrate_2", cube, (5310.0, 4760.0, 68.0), (1.2, 2.1, 1.36), (0.0, 0.0, -5.0), m_red)
    spawn_prop(actor_sub, "LaborProp_CoolantTank_01", cyl, (4660.0, 5400.0, 110.0), (0.78, 0.78, 2.2), (0.0, 0.0, 0.0), m_bulk)
    spawn_prop(actor_sub, "LaborProp_CoolantTank_02", cyl, (4765.0, 5400.0, 110.0), (0.78, 0.78, 2.2), (0.0, 0.0, 0.0), m_yellow)

    # 6. MASSIVE ORBITAL DOCKING GANTRY & BACKGROUND SCALE SILHOUETTES (far N/E perimeter -> Space-Opera scale!)
    for i, (px, py) in enumerate([(4040.0, 5480.0), (5480.0, 4120.0), (5480.0, 5480.0)]):
        spawn_prop(actor_sub, f"LaborProp_GantryPillar_{i+1}", cube, (px, py, 320.0), (0.72, 0.72, 6.4), (0.0, 0.0, 0.0), m_dark)
        spawn_prop(actor_sub, f"LaborProp_GantryBase_{i+1}", cube, (px, py, 32.0), (1.02, 1.02, 0.64), (0.0, 0.0, 0.0), m_caution)
    spawn_prop(actor_sub, "LaborProp_OverheadCraneBeam_N", cube, (4760.0, 5480.0, 560.0), (15.2, 0.62, 0.62), (0.0, 0.0, 0.0), m_yellow)
    spawn_prop(actor_sub, "LaborProp_OverheadCraneBeam_E", cube, (5480.0, 4800.0, 560.0), (0.62, 14.6, 0.62), (0.0, 0.0, 0.0), m_yellow)
    spawn_prop(actor_sub, "LaborProp_CraneHoistCarriage", cube, (5050.0, 5480.0, 510.0), (1.4, 0.95, 0.62), (0.0, 0.0, 0.0), m_joint)

    # Distant colossal orbital dock superstructure beam looming beyond the hangar bay
    spawn_prop(actor_sub, "LaborProp_OrbitalRing_FarBeam", cube, (5920.0, 5920.0, 720.0), (24.0, 1.8, 1.8), (0.0, 0.0, -45.0), m_dark)
    spawn_prop(actor_sub, "LaborProp_OrbitalRing_NavLight1", cube, (5820.0, 6020.0, 720.0), (0.4, 0.4, 0.4), (0.0, 0.0, 0.0), m_sensor)
    spawn_prop(actor_sub, "LaborProp_OrbitalRing_NavLight2", cube, (6020.0, 5820.0, 720.0), (0.4, 0.4, 0.4), (0.0, 0.0, 0.0), amber_mat)

    # 7. DAWN 02:17 LOCAL DRAMATIC LIGHTS (Shadow OFF, Unitless calibrated for AEM_MANUAL EV=0!)
    spawn_dawn_point_light(actor_sub, "LaborLight_NightSwallow_WarmSpill", (4320.0, 5140.0, 220.0), (255, 162, 68), 38.0, 980.0)
    spawn_dawn_point_light(actor_sub, "LaborLight_VaubanBriefing_CoolKey", (4380.0, 4380.0, 250.0), (165, 212, 255), 14.0, 680.0)
    spawn_dawn_point_light(actor_sub, "LaborLight_WardenBerth_RedHazard", (4980.0, 4980.0, 280.0), (255, 44, 32), 26.0, 860.0)
    spawn_dawn_point_light(actor_sub, "LaborLight_WasteHatch_RedPulse", (5180.0, 4360.0, 195.0), (255, 58, 40), 16.0, 580.0)


def build_morgue_dock07_map():
    if not EDITOR_ASSET_LIB.does_asset_exist(SRC_MAP):
        raise RuntimeError(f"Source map missing: {SRC_MAP}")

    pp_ligne, deck_mat, amber_mat = create_patlabor_ligne_claire_materials()
    upgrade_hero_investigator_blueprint()

    if not EDITOR_ASSET_LIB.does_asset_exist(DST_MAP):
        if not EDITOR_ASSET_LIB.duplicate_asset(SRC_MAP, DST_MAP):
            raise RuntimeError(f"Failed to duplicate {SRC_MAP} -> {DST_MAP}")
        EDITOR_ASSET_LIB.save_asset(DST_MAP, only_if_is_dirty=False)

    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if not level_sub.load_level(DST_MAP):
        raise RuntimeError(f"Failed to load {DST_MAP}")

    # 1. Clean old story/clue/prop/light/drone actors for strict idempotency
    for act in list(actor_sub.get_all_level_actors()):
        lbl = act.get_actor_label()
        if isinstance(act, (unreal.ProtoClueInteractable, unreal.ProtoStoryNPC, unreal.ProtoStoryTriggerZone)):
            actor_sub.destroy_actor(act)
        elif isinstance(act, unreal.ProtoEnemyCharacter) and not isinstance(act, unreal.ProtoBossCharacter):
            actor_sub.destroy_actor(act)
        elif lbl.startswith("LaborProp_") or lbl.startswith("LaborLight_"):
            actor_sub.destroy_actor(act)

    # 2. Apply Dawn 02:17 Dramatic Lighting + Ligne Claire Post-Process + Weathered Oil-Stained Deck
    for act in list(actor_sub.get_all_level_actors()):
        if isinstance(act, unreal.PostProcessVolume):
            settings = act.get_editor_property("settings")
            settings.set_editor_property("override_bloom_intensity", True)
            settings.set_editor_property("bloom_intensity", 0.22)
            settings.set_editor_property("override_motion_blur_amount", True)
            settings.set_editor_property("motion_blur_amount", 0.0)
            settings.set_editor_property("override_auto_exposure_method", True)
            settings.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
            settings.set_editor_property("override_auto_exposure_bias", True)
            settings.set_editor_property("auto_exposure_bias", 0.0)
            settings.set_editor_property(
                "weighted_blendables",
                unreal.WeightedBlendables(array=[unreal.WeightedBlendable(weight=1.0, object=pp_ligne)]),
            )
            act.set_editor_property("settings", settings)
        elif isinstance(act, unreal.DirectionalLight):
            # Cold 02:17 pre-dawn angled key light (readable weathered deck + dramatic contrast with local warm/red pools!)
            act.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
            act.light_component.set_editor_property("intensity", 2.35)
            act.light_component.set_editor_property("light_color", unreal.Color(172, 208, 248, 255))
        elif isinstance(act, unreal.SkyLight):
            act.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
            act.light_component.set_editor_property("intensity", 0.42)
            act.light_component.set_editor_property("light_color", unreal.Color(102, 140, 192, 255))
        elif isinstance(act, unreal.ProtoDungeonGenerator):
            act.set_editor_property("floor_material", deck_mat)
            act.generate_hangar_sector(1991)
        elif isinstance(act, unreal.RecastNavMesh):
            act.set_editor_property("runtime_generation", unreal.RuntimeGenerationType.DYNAMIC)
        elif isinstance(act, unreal.ProtoBossCharacter):
            act.set_actor_location(unreal.Vector(5120.0, 5120.0, 227.0), False, True)
            act.set_actor_rotation(unreal.Rotator(0.0, -135.0, 0.0), True)

    # 3. 4 Escort Drones behind far NE Boss Berth
    bp_enemy = EDITOR_ASSET_LIB.load_asset("/Game/Blueprints/BP_ProtoDummySmallEnemy")
    if bp_enemy:
        enemy_cls = bp_enemy.generated_class()
        for idx, (ex, ey, ez) in enumerate([
            (5320.0, 5020.0, 92.0),
            (5020.0, 5320.0, 92.0),
            (5360.0, 5240.0, 92.0),
            (5240.0, 5360.0, 92.0),
        ]):
            e = actor_sub.spawn_actor_from_class(enemy_cls, unreal.Vector(ex, ey, ez), unreal.Rotator(0.0, -135.0, 0.0))
            if e:
                e.set_actor_label(f"WardenEscortDrone_{idx + 1:02d}")

    # 4. Crime Scene Centerpiece Set Dressing + Dawn Local Lighting
    spawn_crime_scene_set_dressing(actor_sub, amber_mat)

    # 5. 5 Grounded Forensic Evidence Stations (with built-in white-cyan worklights & scan pulse!)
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

    # 6. 6 Silhouette-Distinct Articulated RPG Story NPCs
    npc_cls = unreal.ProtoStoryNPC
    for spec in NPC_SPECS:
        x, y, z = spec["pos"]
        npc = actor_sub.spawn_actor_from_class(npc_cls, unreal.Vector(x, y, z), unreal.Rotator(0.0, 0.0, spec["yaw"]))
        if not npc:
            raise RuntimeError(f"Failed to spawn NPC {spec['id']}")
        npc.set_actor_label(spec["label"])
        npc.configure_for_npc_profile(spec["id"], spec["archetype"])

    # 7. 4 Spatial Story Trigger Zones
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

    try:
        ed_world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        if ed_world:
            nav_sys = unreal.NavigationSystemV1.get_navigation_system(ed_world)
            if nav_sys:
                nav_sys.build()
    except Exception as exc:
        unreal.log_warning(f"[MorgueMap] NavMesh build note: {exc}")

    level_sub.save_current_level()
    unreal.log("[MorgueMap] SUCCESS! Saved Wave 1-2 Dawn-02:17 Crime Scene L_Morgue_Dock07.")


if __name__ == "__main__":
    build_morgue_dock07_map()
