"""
Proto_00 Phase 2B & Phase 3 — UE 5.9 Boss, Master OVA Shaders, Procedural 16x16 ISM Hangar Sector,
and 50-Enemy Stress Arena Assembly Script.
Run inside Unreal Engine 5.9 Editor: Tools -> Execute Python Script.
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


def create_or_load_data_asset(name: str, folder: str, asset_class):
    ensure_dir(folder)
    path = f"{folder}/{name}"
    if EDITOR_ASSET_LIB.does_asset_exist(path):
        return EDITOR_ASSET_LIB.load_asset(path), path
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", asset_class)
    asset = ASSET_TOOLS.create_asset(name, folder, asset_class, factory)
    return asset, path


def create_or_load_blueprint(name: str, folder: str, parent_class):
    ensure_dir(folder)
    path = f"{folder}/{name}"
    if EDITOR_ASSET_LIB.does_asset_exist(path):
        return EDITOR_ASSET_LIB.load_asset(path), path
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent_class)
    bp = ASSET_TOOLS.create_asset(name, folder, unreal.Blueprint, factory)
    return bp, path


def find_bp_root_handle(bp):
    handles = SUBOBJ_SUBSYS.k2_gather_subobject_data_for_blueprint(bp)
    for h in handles:
        data = SUBOBJ_SUBSYS.k2_find_subobject_data_from_handle(h)
        if data is not None and SUBOBJ_LIB.is_root_component(data):
            return h
    return handles[0] if handles else unreal.SubobjectDataHandle()


def find_bp_subobject_by_name(bp, comp_name: str):
    handles = SUBOBJ_SUBSYS.k2_gather_subobject_data_for_blueprint(bp)
    for h in handles:
        data = SUBOBJ_SUBSYS.k2_find_subobject_data_from_handle(h)
        if data is not None and str(SUBOBJ_LIB.get_variable_name(data)) == comp_name:
            return h, data
    return None, None


def add_bp_part(bp, root_handle, comp_name, rel_loc, rel_scale, rel_rot, mat, mesh_path="/Engine/BasicShapes/Cube.Cube"):
    _, existing_data = find_bp_subobject_by_name(bp, comp_name)
    if existing_data is not None:
        data = existing_data
    else:
        params = unreal.AddNewSubobjectParams()
        params.set_editor_property("parent_handle", root_handle)
        params.set_editor_property("new_class", unreal.StaticMeshComponent)
        params.set_editor_property("blueprint_context", bp)
        new_handle, _ = SUBOBJ_SUBSYS.add_new_subobject(params)
        if not SUBOBJ_LIB.is_handle_valid(new_handle):
            return
        SUBOBJ_SUBSYS.rename_subobject(new_handle, unreal.Text(comp_name))
        data = SUBOBJ_SUBSYS.k2_find_subobject_data_from_handle(new_handle)
        if data is None:
            return
    comp = SUBOBJ_LIB.get_object_for_blueprint(data, bp)
    if comp is None:
        return
    comp.set_static_mesh(unreal.load_asset(mesh_path))
    if mat is not None:
        comp.set_material(0, mat)
    comp.set_relative_location(unreal.Vector(*rel_loc), False, False)
    comp.set_relative_rotation(rel_rot, False, False)
    comp.set_relative_scale3d(unreal.Vector(*rel_scale))
    comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    comp.set_editor_property("generate_overlap_events", False)


def create_phase3_master_materials(mpc):
    ova_dir = "/Game/Materials/OVA"
    ensure_dir(ova_dir)

    # 1. M_Master_Env (Option B SF vertex channels: R=Oil/Wet, G=Soot/Exhaust, B=Armor Scratch/Wear, A=Macro Var)
    env_mat, env_path = create_or_reset_material("M_Master_Env", ova_dir)
    vc = MAT_LIB.create_material_expression(env_mat, unreal.MaterialExpressionVertexColor, -520, -100)
    base_col = MAT_LIB.create_material_expression(env_mat, unreal.MaterialExpressionVectorParameter, -520, 80)
    base_col.set_editor_property("parameter_name", "BaseColor")
    base_col.set_editor_property("default_value", unreal.LinearColor(0.085, 0.120, 0.158, 1.0))

    env_custom = MAT_LIB.create_material_expression(env_mat, unreal.MaterialExpressionCustom, -240, -60)
    env_custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    env_custom.set_editor_property("description", "Option B SF Vertex Blend (R=Oil G=Soot B=Scratch A=Macro)")
    c_in = []
    for nm in ("BaseCol", "VCol"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", nm)
        c_in.append(ci)
    env_custom.set_editor_property("inputs", c_in)
    env_custom.set_editor_property(
        "code",
        """
float3 c = BaseCol.rgb;
// R=Oil/Wet darkening (0.6x), G=Exhaust soot, B=Scratched brushed alloy, A=Macro variation
c = lerp(c, c * 0.60, VCol.r);
c = lerp(c, float3(0.04, 0.045, 0.05), VCol.g * 0.75);
c = lerp(c, float3(0.28, 0.31, 0.35), VCol.b * 0.55);
c *= lerp(0.92, 1.08, VCol.a);
return c;
""".strip(),
    )
    MAT_LIB.connect_material_expressions(base_col, "", env_custom, "BaseCol")
    MAT_LIB.connect_material_expressions(vc, "", env_custom, "VCol")

    r_const = MAT_LIB.create_material_expression(env_mat, unreal.MaterialExpressionConstant, -240, 120)
    r_const.set_editor_property("r", 0.62)
    m_const = MAT_LIB.create_material_expression(env_mat, unreal.MaterialExpressionConstant, -240, 200)
    m_const.set_editor_property("r", 0.30)
    MAT_LIB.connect_material_property(env_custom, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(r_const, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MAT_LIB.connect_material_property(m_const, "", unreal.MaterialProperty.MP_METALLIC)
    MAT_LIB.recompile_material(env_mat)
    EDITOR_ASSET_LIB.save_asset(env_path)

    # 2. M_Master_Char (Option B 3-band cel ready + Fresnel rim + HitFlash + DeathDissolve)
    char_mat, char_path = create_or_reset_material("M_Master_Char", ova_dir)
    c_base = MAT_LIB.create_material_expression(char_mat, unreal.MaterialExpressionVectorParameter, -460, -180)
    c_base.set_editor_property("parameter_name", "BaseColor")
    c_base.set_editor_property("default_value", unreal.LinearColor(0.74, 0.76, 0.72, 1.0))

    c_hit = MAT_LIB.create_material_expression(char_mat, unreal.MaterialExpressionScalarParameter, -460, 20)
    c_hit.set_editor_property("parameter_name", "HitFlash")
    c_hit.set_editor_property("default_value", 0.0)

    c_rim = MAT_LIB.create_material_expression(char_mat, unreal.MaterialExpressionFresnel, -460, 120)
    c_rim.set_editor_property("exponent", 3.5)

    char_em = MAT_LIB.create_material_expression(char_mat, unreal.MaterialExpressionCustom, -200, 60)
    char_em.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    char_em.set_editor_property("description", "OVA Rim Highlight & HitFlash")
    em_in = []
    for nm in ("HitFlash", "Rim"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", nm)
        em_in.append(ci)
    char_em.set_editor_property("inputs", em_in)
    char_em.set_editor_property(
        "code",
        "return float3(0.75, 0.88, 1.0) * Rim * 0.12 + float3(2.4, 2.2, 1.8) * saturate(HitFlash);",
    )
    MAT_LIB.connect_material_expressions(c_hit, "", char_em, "HitFlash")
    MAT_LIB.connect_material_expressions(c_rim, "", char_em, "Rim")

    c_rough = MAT_LIB.create_material_expression(char_mat, unreal.MaterialExpressionConstant, -200, -60)
    c_rough.set_editor_property("r", 0.46)
    MAT_LIB.connect_material_property(c_base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(c_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MAT_LIB.connect_material_property(char_em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MAT_LIB.recompile_material(char_mat)
    EDITOR_ASSET_LIB.save_asset(char_path)

    # 3. M_Master_ClearRadiusEffect (ADR Clear Radius 300 cm -> opacity attenuated to 0.30 around PlayerWorldPos)
    cr_mat, cr_path = create_or_reset_material("M_Master_ClearRadiusEffect", ova_dir)
    cr_mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    cr_col = MAT_LIB.create_material_expression(cr_mat, unreal.MaterialExpressionVectorParameter, -460, -160)
    cr_col.set_editor_property("parameter_name", "EffectColor")
    cr_col.set_editor_property("default_value", unreal.LinearColor(0.95, 0.22, 0.15, 1.0))

    mpc_p = MAT_LIB.create_material_expression(cr_mat, unreal.MaterialExpressionCollectionParameter, -520, 40)
    mpc_p.set_editor_property("collection", mpc)
    mpc_p.set_editor_property("parameter_name", "PlayerWorldPos")
    wpos = MAT_LIB.create_material_expression(cr_mat, unreal.MaterialExpressionWorldPosition, -520, 160)

    cr_custom = MAT_LIB.create_material_expression(cr_mat, unreal.MaterialExpressionCustom, -220, 80)
    cr_custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    cr_custom.set_editor_property("description", "ADR Clear Radius 300 cm (0.30 alpha inside)")
    cr_in = []
    for nm in ("PlayerPos", "WPos"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", nm)
        cr_in.append(ci)
    cr_custom.set_editor_property("inputs", cr_in)
    cr_custom.set_editor_property(
        "code",
        """
float d = length(WPos.xy - PlayerPos.xy);
float outsideMask = smoothstep(240.0, 300.0, d);
return lerp(0.30, 0.85, outsideMask);
""".strip(),
    )
    MAT_LIB.connect_material_expressions(mpc_p, "", cr_custom, "PlayerPos")
    MAT_LIB.connect_material_expressions(wpos, "", cr_custom, "WPos")
    MAT_LIB.connect_material_property(cr_col, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MAT_LIB.connect_material_property(cr_custom, "", unreal.MaterialProperty.MP_OPACITY)
    MAT_LIB.recompile_material(cr_mat)
    EDITOR_ASSET_LIB.save_asset(cr_path)

    unreal.log("[Proto_00] Created Phase 3 Master Materials (M_Master_Env, M_Master_Char, M_Master_ClearRadiusEffect).")
    return {"env": env_mat, "char": char_mat, "clear_radius": cr_mat}


def create_phase2_data_assets():
    data_dir = "/Game/Data"
    ensure_dir(data_dir)

    # 1. DA_Skill_BeamSlash
    skill, skill_path = create_or_load_data_asset("DA_Skill_BeamSlash", data_dir, unreal.ProtoSkillDataAsset)
    skill.set_editor_property("skill_id", "SKILL_PHASE1_SLASH")
    skill.set_editor_property("display_name", unreal.Text("Beam Saber Slash"))
    skill.set_editor_property("windup_sec", 0.18)
    skill.set_editor_property("active_sec", 0.08)
    skill.set_editor_property("recovery_sec", 0.22)
    skill.set_editor_property("mana_cost", 6.0)
    skill.set_editor_property("poise_damage", 18.0)
    EDITOR_ASSET_LIB.save_asset(skill_path)

    # 2. DA_Boss_WardenSlam
    boss_atk, boss_atk_path = create_or_load_data_asset("DA_Boss_WardenSlam", data_dir, unreal.DA_BossAttackSpec)
    boss_atk.set_editor_property("attack_id", "BOSS_WARDEN_OVERDRIVE_SLAM")
    boss_atk.set_editor_property("boss_id", "BOSS_MECHA_WARDEN")
    boss_atk.set_editor_property("display_name", unreal.Text("Heavy Orbital Slam (Unblockable)"))
    boss_atk.set_editor_property("windup_sec", 1.10)
    boss_atk.set_editor_property("active_sec", 0.15)
    boss_atk.set_editor_property("recovery_sec", 0.65)
    boss_atk.set_editor_property("is_unblockable", True)
    boss_atk.set_editor_property("evadeable_by_dodge_roll", False)
    boss_atk.set_editor_property("base_damage", 95.0)
    boss_atk.set_editor_property("poise_damage", 45.0)
    EDITOR_ASSET_LIB.save_asset(boss_atk_path)

    # 3. DA_TestLoadout_OVA
    loadout, loadout_path = create_or_load_data_asset("DA_TestLoadout_OVA", data_dir, unreal.DA_ProtoTestLoadout)
    loadout.set_editor_property("equipped_spirit_bonus", 25.0)
    loadout.set_editor_property("weapon_base_attack_time_sec", 0.80)
    loadout.set_editor_property("attack_speed_bonus", 0.25)
    EDITOR_ASSET_LIB.save_asset(loadout_path)

    unreal.log("[Proto_00] Created Phase 2 DataAssets under /Game/Data/ (DA_Skill_BeamSlash, DA_Boss_WardenSlam, DA_TestLoadout_OVA).")
    return {"skill": skill, "boss_atk": boss_atk, "loadout": loadout}


def create_phase2_boss_and_projectile_bps(data_assets: dict):
    bp_dir = "/Game/Blueprints"
    ensure_dir(bp_dir)
    z_rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0)

    m_dark = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_BulkheadDark")
    m_bulk = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_Bulkhead")
    m_red = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_ArmorRed")
    m_yellow = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_ArmorYellow")
    m_joint = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_JointDark")
    m_sensor = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_SensorRed")
    m_cyan = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_BeamCyan")

    # 1. BP_ProtoBossWarden (450 cm Heavy Military Mecha Boss — capsule half-height = 225 cm, ground at Z = -225)
    bp_boss, boss_path = create_or_load_blueprint("BP_ProtoBossWarden", bp_dir, unreal.ProtoBossCharacter)
    root_b = find_bp_root_handle(bp_boss)
    boss_parts = [
        ("Boss_FootL", (10, -70, -205), (0.95, 0.55, 0.40), z_rot, m_joint, "/Engine/BasicShapes/Cube.Cube"),
        ("Boss_FootR", (10, 70, -205), (0.95, 0.55, 0.40), z_rot, m_joint, "/Engine/BasicShapes/Cube.Cube"),
        ("Boss_LegL", (0, -70, -110), (0.65, 0.58, 1.55), z_rot, m_dark, "/Engine/BasicShapes/Cube.Cube"),
        ("Boss_LegR", (0, 70, -110), (0.65, 0.58, 1.55), z_rot, m_dark, "/Engine/BasicShapes/Cube.Cube"),
        ("Boss_Pelvis", (0, 0, -20), (0.95, 1.55, 0.55), z_rot, m_bulk, "/Engine/BasicShapes/Cube.Cube"),
        ("Boss_Torso", (0, 0, 85), (1.25, 1.85, 1.65), z_rot, m_red, "/Engine/BasicShapes/Cube.Cube"),
        ("Boss_CoreReactor", (65, 0, 88), (0.18, 0.55, 0.55), z_rot, m_sensor, "/Engine/BasicShapes/Sphere.Sphere"),
        ("Boss_ShoulderL", (0, -135, 145), (1.15, 0.90, 0.95), z_rot, m_red, "/Engine/BasicShapes/Cube.Cube"),
        ("Boss_ShoulderR", (0, 135, 145), (1.15, 0.90, 0.95), z_rot, m_red, "/Engine/BasicShapes/Cube.Cube"),
        ("Boss_CannonL", (55, -135, 210), (1.60, 0.28, 0.28), z_rot, m_joint, "/Engine/BasicShapes/Cube.Cube"),
        ("Boss_CannonR", (55, 135, 210), (1.60, 0.28, 0.28), z_rot, m_joint, "/Engine/BasicShapes/Cube.Cube"),
        ("Boss_ArmL", (35, -135, 45), (0.55, 0.50, 1.35), z_rot, m_dark, "/Engine/BasicShapes/Cube.Cube"),
        ("Boss_ArmR", (35, 135, 45), (0.55, 0.50, 1.35), z_rot, m_dark, "/Engine/BasicShapes/Cube.Cube"),
        ("Boss_Head", (15, 0, 195), (0.68, 0.72, 0.60), z_rot, m_dark, "/Engine/BasicShapes/Cube.Cube"),
        ("Boss_MonoEye", (50, 0, 198), (0.14, 0.45, 0.16), z_rot, m_sensor, "/Engine/BasicShapes/Cube.Cube"),
        ("Boss_Horn", (30, 0, 224), (0.45, 0.12, 0.20), z_rot, m_yellow, "/Engine/BasicShapes/Cube.Cube"),
    ]
    for nm, loc, scl, rot, mat, mp in boss_parts:
        add_bp_part(bp_boss, root_b, nm, loc, scl, rot, mat, mp)
    BP_LIB.compile_blueprint(bp_boss)
    boss_cdo = unreal.get_default_object(bp_boss.generated_class())
    boss_cdo.set_editor_property("phase1_attacks", [data_assets["boss_atk"]])
    boss_cdo.set_editor_property("phase2_attacks", [data_assets["boss_atk"]])
    boss_cdo.set_editor_property("ai_controller_class", unreal.ProtoEnemyAIController)
    boss_cdo.set_editor_property("auto_possess_ai", unreal.AutoPossessAI.PLACED_IN_WORLD_OR_SPAWNED)
    BP_LIB.compile_blueprint(bp_boss)
    EDITOR_ASSET_LIB.save_asset(boss_path)

    # Wire BP_ProtoDummySmallEnemy to AProtoEnemyAIController so all 50 drones genuinely run Swarm AI live!
    bp_enemy = EDITOR_ASSET_LIB.load_asset("/Game/Blueprints/BP_ProtoDummySmallEnemy")
    if bp_enemy:
        enemy_cdo = unreal.get_default_object(bp_enemy.generated_class())
        enemy_cdo.set_editor_property("ai_controller_class", unreal.ProtoEnemyAIController)
        enemy_cdo.set_editor_property("auto_possess_ai", unreal.AutoPossessAI.PLACED_IN_WORLD_OR_SPAWNED)
        BP_LIB.compile_blueprint(bp_enemy)
        EDITOR_ASSET_LIB.save_asset("/Game/Blueprints/BP_ProtoDummySmallEnemy")

    # 2. BP_ProtoProjectile (Glowing cyan beam bolt)
    bp_proj, proj_path = create_or_load_blueprint("BP_ProtoProjectile", bp_dir, unreal.ProtoProjectile)
    root_p = find_bp_root_handle(bp_proj)
    add_bp_part(bp_proj, root_p, "BeamBoltMesh", (0, 0, 0), (0.85, 0.14, 0.14), z_rot, m_cyan, "/Engine/BasicShapes/Cube.Cube")
    BP_LIB.compile_blueprint(bp_proj)
    EDITOR_ASSET_LIB.save_asset(proj_path)

    # Wire BP_ProtoPlayerCharacter secondary projectile class to BP_ProtoProjectile (glowing OVA cyan beam bolt!)
    bp_hero = EDITOR_ASSET_LIB.load_asset("/Game/Blueprints/BP_ProtoPlayerCharacter")
    if bp_hero:
        hero_cdo = unreal.get_default_object(bp_hero.generated_class())
        hero_cdo.set_editor_property("secondary_projectile_class", bp_proj.generated_class())
        BP_LIB.compile_blueprint(bp_hero)
        EDITOR_ASSET_LIB.save_asset("/Game/Blueprints/BP_ProtoPlayerCharacter")

    # 3. BP_ProtoTelegraphActor
    bp_tele, tele_path = create_or_load_blueprint("BP_ProtoTelegraphActor", bp_dir, unreal.ProtoTelegraphActor)
    BP_LIB.compile_blueprint(bp_tele)
    EDITOR_ASSET_LIB.save_asset(tele_path)

    unreal.log("[Proto_00] Created Phase 2/3 Blueprints: BP_ProtoBossWarden, BP_ProtoProjectile, BP_ProtoTelegraphActor.")
    return {"boss": bp_boss, "projectile": bp_proj, "telegraph": bp_tele}


def build_phase3_hangar_sector_map(bps: dict):
    ensure_dir("/Game/Maps")
    map_path = "/Game/Maps/L_Phase3_HangarSector"
    if EDITOR_ASSET_LIB.does_asset_exist(map_path):
        LEVEL_SUBSYS.load_level(map_path)
        for existing in list(ACTOR_SUBSYS.get_all_level_actors()):
            if existing is not None and not isinstance(existing, unreal.WorldSettings):
                ACTOR_SUBSYS.destroy_actor(existing)
    else:
        LEVEL_SUBSYS.new_level(map_path)

    bp_gm = EDITOR_ASSET_LIB.load_asset("/Game/Blueprints/BP_ProtoGameMode")
    bp_char = EDITOR_ASSET_LIB.load_asset("/Game/Blueprints/BP_ProtoPlayerCharacter")
    bp_enemy = EDITOR_ASSET_LIB.load_asset("/Game/Blueprints/BP_ProtoDummySmallEnemy")

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if world and bp_gm:
        world.get_world_settings().set_editor_property("default_game_mode", bp_gm.generated_class())

    # 1. Spawn Procedural 16x16 A* + 4-Rotation Safe ISM Hangar Sector Generator
    gen = ACTOR_SUBSYS.spawn_actor_from_class(unreal.ProtoDungeonGenerator, unreal.Vector(0, 0, 0))
    gen.set_actor_label("AProtoDungeonGenerator_Seed1991")
    gen.set_editor_property("floor_material", EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/M_OVA_HangarFloor"))
    gen.set_editor_property("bulkhead_material", EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_Bulkhead"))
    gen.set_editor_property("caution_material", EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/M_OVA_CautionStripe"))
    gen.set_editor_property("south_rail_material", EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_Rail"))
    layout = gen.generate_hangar_sector(1991)

    # Boss Super Tile center = cells (10..13, 10..13) -> center at (12.0 * 400, 12.0 * 400) = (4800, 4800)
    boss_arena_center = unreal.Vector(4800.0, 4800.0, 0.0)
    entrance_center = gen.grid_cell_to_world_center(1, 1)

    # 2. Primary PlayerStart right at Boss Super Tile SW approach so live combat starts immediately!
    ps_boss = ACTOR_SUBSYS.spawn_actor_from_class(
        unreal.PlayerStart,
        boss_arena_center + unreal.Vector(-380, -380, 92),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=45.0),
    )
    ps_boss.set_actor_label("PlayerStart_BossArena")

    # 2b. NavMeshBoundsVolume covering entire 16x16 Hangar Sector (6400x6400 cm) for live RecastNavMesh AI!
    nav_vol = ACTOR_SUBSYS.spawn_actor_from_class(
        unreal.NavMeshBoundsVolume,
        unreal.Vector(3200.0, 3200.0, 200.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
    )
    if nav_vol:
        nav_vol.set_actor_label("NavMeshBoundsVolume_HangarSector")
        nav_vol.set_actor_scale3d(unreal.Vector(36.0, 36.0, 6.0))

    # 3. Spawn 450 cm Boss Warden in the 16x16 m Super Tile Boss Arena
    boss_actor = ACTOR_SUBSYS.spawn_actor_from_class(
        bps["boss"].generated_class(),
        boss_arena_center + unreal.Vector(160.0, 160.0, 227.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=-135.0),
    )
    boss_actor.set_actor_label("Boss_MechaWarden_450cm")

    # 4. Spawn 50 playable BP_ProtoDummySmallEnemy units across walkable cells (Phase 3 50-unit stress test!)
    walkable_cells = [c for c in layout.get_editor_property("cells") if c.get_editor_property("walkable")]
    enemy_class = bp_enemy.generated_class()
    spawned = 0
    for idx in range(50):
        # Put 8 escort drones around Boss Super Tile & distribute remaining 42 across sector bays
        if idx < 8:
            angle = (idx / 8.0) * math.tau
            dist = 460.0 if (idx % 2 == 0) else 610.0
            loc = boss_arena_center + unreal.Vector(math.cos(angle) * dist, math.sin(angle) * dist, 92.0)
        else:
            cell = walkable_cells[idx % len(walkable_cells)]
            cx = (cell.get_editor_property("x") + 0.5) * 400.0 + ((idx % 3) - 1) * 90.0
            cy = (cell.get_editor_property("y") + 0.5) * 400.0 + (((idx // 3) % 3) - 1) * 90.0
            loc = unreal.Vector(cx, cy, 92.0)
        e = ACTOR_SUBSYS.spawn_actor_from_class(enemy_class, loc, unreal.Rotator(roll=0.0, pitch=0.0, yaw=-135.0))
        e.set_actor_label(f"StressEnemy_{idx + 1:02d}")
        spawned += 1

    # 5. ADR Option B OVA Lighting + PostProcess
    dir_light = ACTOR_SUBSYS.spawn_actor_from_class(
        unreal.DirectionalLight,
        boss_arena_center + unreal.Vector(0, 0, 900),
        unreal.Rotator(roll=0.0, pitch=-50.0, yaw=35.0),
    )
    dir_light.set_actor_label("ADR_DirectionalLight")
    dir_light.light_component.set_editor_property("intensity", 4.2)
    dir_light.light_component.set_editor_property("light_color", unreal.Color(242, 248, 255, 255))

    sky = ACTOR_SUBSYS.spawn_actor_from_class(unreal.SkyLight, boss_arena_center + unreal.Vector(0, 0, 950))
    sky.set_actor_label("ADR_SkyLight")
    cubemap = unreal.load_asset("/Engine/MapTemplates/Sky/DaylightAmbientCubemap.DaylightAmbientCubemap")
    if cubemap:
        sky.light_component.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
        sky.light_component.set_editor_property("cubemap", cubemap)
    sky.light_component.set_editor_property("intensity", 0.55)
    sky.light_component.set_editor_property("light_color", unreal.Color(168, 200, 242, 255))

    ppv = ACTOR_SUBSYS.spawn_actor_from_class(unreal.PostProcessVolume, boss_arena_center)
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
    pp_ova = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/M_PP_OVA_AnalogAnime")
    if pp_ova:
        settings.set_editor_property("weighted_blendables", unreal.WeightedBlendables(array=[unreal.WeightedBlendable(weight=1.0, object=pp_ova)]))
    ppv.set_editor_property("settings", settings)

    # 6. ADR -52 deg / 45 deg / FOV 45 / Arm 2250 cm Verification Camera centered on Boss Super Tile Arena
    pitch_rad = math.radians(52.0)
    yaw_rad = math.radians(45.0)
    arm = 2250.0
    horiz = arm * math.cos(pitch_rad)
    height = arm * math.sin(pitch_rad)
    target = boss_arena_center + unreal.Vector(-71.0, -71.0, 90.0)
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
    cam.set_actor_label("ADR_BossArenaCamera_52deg")
    cam.camera_component.set_editor_property("field_of_view", 45.0)

    LEVEL_SUBSYS.save_current_level()

    # Transient Hero preview for scale comparison (180 cm 8.5-head hero vs 450 cm Boss Warden!)
    if bp_char:
        hero_prev = ACTOR_SUBSYS.spawn_actor_from_class(
            bp_char.generated_class(),
            boss_arena_center + unreal.Vector(-220.0, -220.0, 92.0),
            unreal.Rotator(roll=0.0, pitch=0.0, yaw=45.0),
        )
        hero_prev.set_actor_label("Transient_HeroPreview_NotSaved")

    if os.environ.get("PROTO_SKIP_MATS") != "1":
        screenshot_dir = os.path.join(unreal.Paths.project_saved_dir(), "Screenshots")
        os.makedirs(screenshot_dir, exist_ok=True)
        screenshot_path = os.path.abspath(os.path.join(screenshot_dir, "Phase3_HangarSector_52deg.png"))
        unreal.AutomationLibrary.take_high_res_screenshot(1920, 1080, screenshot_path, cam, delay=1.5)
    unreal.log(f"[Proto_00] Saved /Game/Maps/L_Phase3_HangarSector (Seed=1991, Boss+50 Stress Enemies={spawned})")


if __name__ == "__main__":
    mpc = EDITOR_ASSET_LIB.load_asset("/Game/Materials/Occlusion/MPC_Occlusion")
    if os.environ.get("PROTO_SKIP_MATS") != "1":
        create_phase3_master_materials(mpc)
    data_assets = create_phase2_data_assets()
    bps = create_phase2_boss_and_projectile_bps(data_assets)
    build_phase3_hangar_sector_map(bps)
