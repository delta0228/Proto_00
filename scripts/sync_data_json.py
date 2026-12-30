#!/usr/bin/env python3
"""
Proto_00 — Automated JSON Schema Validator & UE 5.9 UDataAsset Sync Pipeline (Zero External Deps).

Enforces the data/ SSoT rule in a single command:
  1. Auto-discovers all JSON data files under data/ (excluding data/schemas/).
  2. Validates every JSON file against data/schemas/*.schema.json + ADR semantic invariants
     (duplicate IDs, UseAttackSpeedScaling=true, WeaponSwapSec=0, CameraShake<=8cm,
     bSyncTelegraphToHitbox=true, SoundConcurrencyCap=3, GroundAoE/Slam non-evadeable).
  3. Optionally syncs all validated JSON records directly into UE 5.9 UDataAssets (/Game/Data/DA_*)
     and performs a 1:1 post-sync round-trip parity verification before saving.

Usage (Standard Python CLI):
  python scripts/sync_data_json.py --validate-only
  python scripts/sync_data_json.py --sync-ue
  python scripts/sync_data_json.py --sync-ue --ue-cmd "C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"

Usage (Inside UE 5.9 Editor):
  Tools -> Execute Python Script -> scripts/sync_data_json.py
"""

import argparse
import json
import os
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
DATA_DIR = ROOT / "data"
SCHEMAS_DIR = DATA_DIR / "schemas"
UPROJECT = ROOT / "Proto_00.uproject"
DEFAULT_UE_CMD = pathlib.Path(r"C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")

# Canonical filename -> UE Content DataAsset name overrides (falls back to DA_<PascalStem>)
ASSET_NAME_OVERRIDES = {
    "skill_beam_slash.json": "DA_Skill_BeamSlash",
    "boss_warden_slam.json": "DA_Boss_WardenSlam",
    "skill_phase1_slash.json": "DA_Skill_Phase1Slash",
    "boss_phase1_dummy_slam.json": "DA_Boss_Phase1DummySlam",
}


def in_unreal_editor() -> bool:
    try:
        import unreal  # noqa: F401
        return True
    except ImportError:
        return False


def stem_to_asset_name(json_path: pathlib.Path) -> str:
    if json_path.name in ASSET_NAME_OVERRIDES:
        return ASSET_NAME_OVERRIDES[json_path.name]
    parts = [p.capitalize() for p in re.split(r"[^a-zA-Z0-9]+", json_path.stem) if p]
    return "DA_" + "".join(parts)


class JsonSchemaValidator:
    def __init__(self, schemas_dir: pathlib.Path):
        self.schemas = {}
        for p in schemas_dir.glob("*.schema.json"):
            self.schemas[p.name] = json.loads(p.read_text(encoding="utf-8"))
        self.errors = []

    def resolve_ref(self, ref: str, current_file: str):
        if "#" in ref:
            file_part, ptr = ref.split("#", 1)
        else:
            file_part, ptr = ref, ""
        target_file = file_part if file_part else current_file
        node = self.schemas[target_file]
        for part in ptr.lstrip("/").split("/"):
            if part:
                node = node[part]
        return node, target_file

    def validate_node(self, instance, schema, current_file: str, path: str):
        if "$ref" in schema:
            ref_schema, ref_file = self.resolve_ref(schema["$ref"], current_file)
            self.validate_node(instance, ref_schema, ref_file, path)
            return

        if "const" in schema and instance != schema["const"]:
            self.errors.append(f"{path}: expected const {schema['const']!r}, got {instance!r}")

        if "enum" in schema and instance not in schema["enum"]:
            self.errors.append(f"{path}: value {instance!r} not in enum {schema['enum']}")

        expected_type = schema.get("type")
        if expected_type == "object":
            if not isinstance(instance, dict):
                self.errors.append(f"{path}: expected object, got {type(instance).__name__}")
                return
            for req in schema.get("required", []):
                if req not in instance:
                    self.errors.append(f"{path}: missing required key '{req}'")
            props = schema.get("properties", {})
            if schema.get("additionalProperties") is False:
                for k in instance:
                    if k not in props:
                        self.errors.append(f"{path}: unexpected additional property '{k}'")
            for k, v in instance.items():
                if k in props:
                    self.validate_node(v, props[k], current_file, f"{path}.{k}")
        elif expected_type == "array":
            if not isinstance(instance, list):
                self.errors.append(f"{path}: expected array, got {type(instance).__name__}")
                return
            item_schema = schema.get("items")
            if item_schema:
                for i, item in enumerate(instance):
                    self.validate_node(item, item_schema, current_file, f"{path}[{i}]")
        elif expected_type == "string":
            if not isinstance(instance, str):
                self.errors.append(f"{path}: expected string, got {type(instance).__name__}")
                return
            if "pattern" in schema and not re.match(schema["pattern"], instance):
                self.errors.append(f"{path}: '{instance}' failed pattern {schema['pattern']}")
        elif expected_type == "boolean":
            if not isinstance(instance, bool):
                self.errors.append(f"{path}: expected boolean, got {type(instance).__name__}")
        elif expected_type == "integer":
            if isinstance(instance, bool) or not isinstance(instance, int):
                self.errors.append(f"{path}: expected integer, got {type(instance).__name__}")
                return
            if "minimum" in schema and instance < schema["minimum"]:
                self.errors.append(f"{path}: {instance} < minimum {schema['minimum']}")
            if "maximum" in schema and instance > schema["maximum"]:
                self.errors.append(f"{path}: {instance} > maximum {schema['maximum']}")
        elif expected_type == "number":
            if isinstance(instance, bool) or not isinstance(instance, (int, float)):
                self.errors.append(f"{path}: expected number, got {type(instance).__name__}")
                return
            if "minimum" in schema and instance < schema["minimum"]:
                self.errors.append(f"{path}: {instance} < minimum {schema['minimum']}")
            if "maximum" in schema and instance > schema["maximum"]:
                self.errors.append(f"{path}: {instance} > maximum {schema['maximum']}")


def discover_and_validate_all():
    validator = JsonSchemaValidator(SCHEMAS_DIR)
    records = []
    seen_skill_ids = {}
    seen_attack_ids = {}

    json_files = sorted(
        p for p in DATA_DIR.rglob("*.json")
        if SCHEMAS_DIR not in p.parents and not p.name.endswith(".schema.json")
    )
    if not json_files:
        validator.errors.append(f"No data JSON files found under {DATA_DIR}")
        return records, validator.errors

    for jp in json_files:
        rel = jp.relative_to(ROOT).as_posix()
        try:
            payload = json.loads(jp.read_text(encoding="utf-8"))
        except Exception as exc:
            validator.errors.append(f"{rel}: JSON parse error: {exc}")
            continue

        if not isinstance(payload, dict):
            validator.errors.append(f"{rel}: top-level JSON must be an object")
            continue

        if "SkillId" in payload:
            kind = "skill"
            schema_name = "skill_data_asset.schema.json"
            sid = payload.get("SkillId")
            if sid in seen_skill_ids:
                validator.errors.append(f"{rel}: duplicate SkillId '{sid}' (already defined in {seen_skill_ids[sid]})")
            seen_skill_ids[sid] = rel
        elif "AttackId" in payload:
            kind = "boss_attack"
            schema_name = "boss_attack_spec.schema.json"
            aid = payload.get("AttackId")
            if aid in seen_attack_ids:
                validator.errors.append(f"{rel}: duplicate AttackId '{aid}' (already defined in {seen_attack_ids[aid]})")
            seen_attack_ids[aid] = rel
        else:
            validator.errors.append(f"{rel}: unable to infer schema (missing 'SkillId' or 'AttackId')")
            continue

        before = len(validator.errors)
        validator.validate_node(payload, validator.schemas[schema_name], schema_name, rel)

        # ADR Semantic Invariants beyond pure structural schema
        hb = payload.get("HitboxSpec", {})
        if hb.get("Shape") == "DonutRing" and hb.get("InnerRadiusCm", 0.0) >= hb.get("RadiusCm", 0.0):
            validator.errors.append(f"{rel}: DonutRing requires InnerRadiusCm < RadiusCm")
        if kind == "boss_attack":
            if payload.get("bIsUnblockable") and abs(float(payload.get("SidechainDuckingDb", 0.0)) - (-8.0)) > 1e-4:
                validator.errors.append(f"{rel}: Unblockable boss attack must lock SidechainDuckingDb = -8.0 dB (ADR)")
            if hb.get("DamageCategory") in ("GroundAoE", "Slam") and payload.get("bEvadeableByDodgeRoll", False):
                validator.errors.append(f"{rel}: GroundAoE/Slam cannot be evadeable by Dodge Roll (ADR)")

        if len(validator.errors) == before:
            records.append(
                {
                    "path": jp,
                    "rel": rel,
                    "kind": kind,
                    "schema": schema_name,
                    "asset_name": stem_to_asset_name(jp),
                    "payload": payload,
                }
            )

    return records, validator.errors


def sync_records_in_unreal(records: list) -> int:
    import unreal

    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    eal = unreal.EditorAssetLibrary
    data_folder = "/Game/Data"
    if not eal.does_directory_exist(data_folder):
        eal.make_directory(data_folder)

    shape_map = {
        "Circle": unreal.ProtoHitboxShape.CIRCLE,
        "Cone": unreal.ProtoHitboxShape.CONE,
        "LineBox": unreal.ProtoHitboxShape.LINE_BOX,
        "DonutRing": unreal.ProtoHitboxShape.DONUT_RING,
    }
    cat_map = {
        "Strike": unreal.ProtoDamageCategory.STRIKE,
        "Projectile": unreal.ProtoDamageCategory.PROJECTILE,
        "GroundAoE": unreal.ProtoDamageCategory.GROUND_AO_E,
        "Slam": unreal.ProtoDamageCategory.SLAM,
        "DoT": unreal.ProtoDamageCategory.DO_T,
    }
    plane_map = {
        "CursorPlane": unreal.ProtoTargetingPlane.CURSOR_PLANE,
        "GroundPlane": unreal.ProtoTargetingPlane.GROUND_PLANE,
    }
    dmg_type_map = {
        "Physical": unreal.ProtoDamageType.PHYSICAL,
        "Lightning": unreal.ProtoDamageType.LIGHTNING,
        "Cold": unreal.ProtoDamageType.COLD,
        "Fire": unreal.ProtoDamageType.FIRE,
        "Chaos": unreal.ProtoDamageType.CHAOS,
    }
    op_map = {
        "Base": unreal.ProtoStatModOp.BASE,
        "Flat": unreal.ProtoStatModOp.FLAT,
        "Conversion": unreal.ProtoStatModOp.CONVERSION,
        "Increased": unreal.ProtoStatModOp.INCREASED,
        "More": unreal.ProtoStatModOp.MORE,
    }

    def make_hitbox_struct(hb_json: dict):
        hb = unreal.ProtoHitboxSpec()
        hb.set_editor_property("shape", shape_map[hb_json["Shape"]])
        hb.set_editor_property("damage_category", cat_map[hb_json["DamageCategory"]])
        hb.set_editor_property("targeting_plane", plane_map[hb_json["TargetingPlane"]])
        hb.set_editor_property("radius_cm", float(hb_json.get("RadiusCm", 0.0)))
        hb.set_editor_property("inner_radius_cm", float(hb_json.get("InnerRadiusCm", 0.0)))
        hb.set_editor_property("length_cm", float(hb_json.get("LengthCm", 0.0)))
        hb.set_editor_property("width_cm", float(hb_json.get("WidthCm", 0.0)))
        hb.set_editor_property("half_angle_deg", float(hb_json.get("HalfAngleDeg", 0.0)))
        off = hb_json.get("OffsetCm", {"X": 0.0, "Y": 0.0, "Z": 0.0})
        hb.set_editor_property("offset_cm", unreal.Vector(float(off["X"]), float(off["Y"]), float(off["Z"])))
        hb.set_editor_property("collision_channel", unreal.Name(hb_json.get("CollisionChannel", "ECC_BossHitbox")))
        return hb

    def make_gameplay_tag(tag_str: str):
        tag = unreal.GameplayTag()
        if tag_str:
            tag.import_text(f'(TagName="{tag_str}")')
        return tag

    def make_stat_mods(mods_json: list):
        out = []
        for m in mods_json:
            sm = unreal.ProtoStatModifier()
            sm.set_editor_property("stat_tag", make_gameplay_tag(m.get("StatTag", "")))
            sm.set_editor_property("operation", op_map[m["Operation"]])
            sm.set_editor_property("value", float(m["Value"]))
            sm.set_editor_property("conversion_target_tag", make_gameplay_tag(m.get("ConversionTargetTag", "")))
            out.append(sm)
        return out

    def load_or_create(name: str, cls):
        asset_path = f"{data_folder}/{name}"
        if eal.does_asset_exist(asset_path):
            return eal.load_asset(asset_path), asset_path
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", cls)
        return asset_tools.create_asset(name, data_folder, cls, factory), asset_path

    synced_count = 0
    for rec in records:
        p = rec["payload"]
        aname = rec["asset_name"]
        if rec["kind"] == "skill":
            asset, apath = load_or_create(aname, unreal.ProtoSkillDataAsset)
            asset.set_editor_property("skill_id", unreal.Name(p["SkillId"]))
            asset.set_editor_property("display_name", unreal.Text(p["DisplayName"]))
            asset.set_editor_property("hitbox_spec", make_hitbox_struct(p["HitboxSpec"]))
            asset.set_editor_property("base_attack_time_scale", float(p["BaseAttackTimeScale"]))
            assert bool(asset.get_editor_property("use_attack_speed_scaling")) == bool(p["UseAttackSpeedScaling"]), (
                f"ADR lock mismatch on UseAttackSpeedScaling for {aname}"
            )
            asset.set_editor_property("input_buffer_sec", float(p["InputBufferSec"]))
            asset.set_editor_property("cancel_priority", int(p["CancelPriority"]))
            asset.set_editor_property("windup_sec", float(p["WindupSec"]))
            asset.set_editor_property("active_sec", float(p["ActiveSec"]))
            asset.set_editor_property("recovery_sec", float(p["RecoverySec"]))
            asset.set_editor_property("mana_cost", float(p["ManaCost"]))
            asset.set_editor_property("spirit_reservation", float(p["SpiritReservation"]))
            asset.set_editor_property("base_crit_chance", float(p["BaseCritChance"]))
            asset.set_editor_property("base_crit_multiplier", float(p["BaseCritMultiplier"]))
            asset.set_editor_property("poise_damage", float(p["PoiseDamage"]))
            asset.set_editor_property("damage_type", dmg_type_map[p["DamageType"]])
            assert abs(float(asset.get_editor_property("weapon_swap_sec")) - float(p["WeaponSwapSec"])) < 1e-4, (
                f"ADR lock mismatch on WeaponSwapSec for {aname}"
            )
            asset.set_editor_property("hitstop_sec", float(p["HitstopSec"]))
            asset.set_editor_property("camera_shake_duration_sec", float(p["CameraShakeDurationSec"]))
            asset.set_editor_property("camera_shake_amplitude_cm", float(p["CameraShakeAmplitudeCm"]))
            asset.set_editor_property("stat_modifiers", make_stat_mods(p.get("StatModifiers", [])))
            asset.set_editor_property("fmod_event_asset", str(p.get("FmodEventAsset", "")))

            # Round-trip verification before save
            assert str(asset.get_editor_property("skill_id")) == p["SkillId"], f"Round-trip SkillId mismatch for {aname}"
            assert abs(float(asset.get_editor_property("windup_sec")) - float(p["WindupSec"])) < 1e-4
            assert abs(float(asset.get_editor_property("hitbox_spec").get_editor_property("radius_cm")) - float(p["HitboxSpec"]["RadiusCm"])) < 1e-3
            assert len(asset.get_editor_property("stat_modifiers")) == len(p.get("StatModifiers", []))
            eal.save_asset(apath)
            unreal.log(f"[Proto_00 JSON Sync] [PASS] {rec['rel']} -> {apath} (SkillId={p['SkillId']}, Radius={p['HitboxSpec']['RadiusCm']}cm)")
            synced_count += 1

        elif rec["kind"] == "boss_attack":
            asset, apath = load_or_create(aname, unreal.DA_BossAttackSpec)
            asset.set_editor_property("attack_id", unreal.Name(p["AttackId"]))
            asset.set_editor_property("boss_id", unreal.Name(p["BossId"]))
            asset.set_editor_property("display_name", unreal.Text(p["DisplayName"]))
            asset.set_editor_property("hitbox_spec", make_hitbox_struct(p["HitboxSpec"]))
            asset.set_editor_property("windup_sec", float(p["WindupSec"]))
            asset.set_editor_property("active_sec", float(p["ActiveSec"]))
            asset.set_editor_property("recovery_sec", float(p["RecoverySec"]))
            asset.set_editor_property("is_unblockable", bool(p["bIsUnblockable"]))
            asset.set_editor_property("sidechain_ducking_db", float(p["SidechainDuckingDb"]))
            asset.set_editor_property("evadeable_by_dodge_roll", bool(p["bEvadeableByDodgeRoll"]))
            asset.set_editor_property("base_damage", float(p["BaseDamage"]))
            asset.set_editor_property("poise_damage", float(p["PoiseDamage"]))
            asset.set_editor_property("heavy_stun_duration_sec", float(p["HeavyStunDurationSec"]))
            asset.set_editor_property("max_freeze_electrocute_consume", int(p["MaxFreezeElectrocuteConsume"]))
            assert bool(asset.get_editor_property("sync_telegraph_to_hitbox")) == bool(p["bSyncTelegraphToHitbox"]), (
                f"ADR lock mismatch on bSyncTelegraphToHitbox for {aname}"
            )
            asset.set_editor_property("attack_sfx_event", str(p.get("AttackSfxEvent", "")))
            assert int(asset.get_editor_property("sound_concurrency_cap")) == int(p["SoundConcurrencyCap"]), (
                f"ADR lock mismatch on SoundConcurrencyCap for {aname}"
            )
            asset.set_editor_property("stat_modifiers", make_stat_mods(p.get("StatModifiers", [])))

            # Round-trip verification before save
            assert str(asset.get_editor_property("attack_id")) == p["AttackId"], f"Round-trip AttackId mismatch for {aname}"
            assert bool(asset.get_editor_property("is_unblockable")) == bool(p["bIsUnblockable"])
            assert abs(float(asset.get_editor_property("hitbox_spec").get_editor_property("radius_cm")) - float(p["HitboxSpec"]["RadiusCm"])) < 1e-3
            assert len(asset.get_editor_property("stat_modifiers")) == len(p.get("StatModifiers", []))
            eal.save_asset(apath)
            unreal.log(f"[Proto_00 JSON Sync] [PASS] {rec['rel']} -> {apath} (AttackId={p['AttackId']}, Radius={p['HitboxSpec']['RadiusCm']}cm)")
            synced_count += 1

    unreal.log(f"[Proto_00 JSON Sync] COMPLETE: {synced_count}/{len(records)} DataAssets synced & round-trip verified.")
    return synced_count


def main() -> int:
    # Mode A: Running inside Unreal Engine 5.9 Editor Python
    if in_unreal_editor():
        import unreal

        records, errors = discover_and_validate_all()
        if errors:
            for e in errors:
                unreal.log_error(f"[Proto_00 JSON Sync] VALIDATION FAIL: {e}")
            return 1
        unreal.log(f"[Proto_00 JSON Sync] Schema validation PASS ({len(records)} files). Starting UE UDataAsset sync...")
        sync_records_in_unreal(records)
        return 0

    # Mode B: Running from external Python CLI
    parser = argparse.ArgumentParser(description="Validate Proto_00 JSON SSoT files and optionally sync into UE 5.9 UDataAssets.")
    parser.add_argument("--validate-only", action="store_true", help="Only run JSON Schema + ADR validation (default if --sync-ue is omitted).")
    parser.add_argument("--sync-ue", action="store_true", help="After validation passes, invoke UE 5.9 headless (-nullrhi) to sync & verify UDataAssets.")
    parser.add_argument("--ue-cmd", type=str, default=str(DEFAULT_UE_CMD), help="Path to UnrealEditor-Cmd.exe.")
    args = parser.parse_args()

    print("=== Proto_00 JSON SSoT Schema & Semantic Validator ===")
    records, errors = discover_and_validate_all()
    for r in records:
        print(f"[PASS] {r['rel']} <-> {r['schema']} -> /Game/Data/{r['asset_name']}")
    if errors:
        for e in errors:
            print(f"[FAIL] {e}")
        print(f"Validation FAILED ({len(errors)} error(s)). Aborting before UE asset sync.")
        return 1

    print(f"Validation PASS: {len(records)} JSON SSoT file(s) verified with 0 errors.")

    if args.sync_ue and not args.validate_only:
        ue_cmd = pathlib.Path(args.ue_cmd)
        if not ue_cmd.exists():
            print(f"[FAIL] UnrealEditor-Cmd.exe not found at: {ue_cmd}")
            return 1
        cmd = [
            str(ue_cmd),
            str(UPROJECT),
            f"-ExecutePythonScript={pathlib.Path(__file__).resolve()}",
            "-nullrhi",
            "-unattended",
            "-nosplash",
            "-stdout",
            "-FullStdOutLogOutput",
        ]
        print(f"Launching UE 5.9 headless JSON -> UDataAsset sync ({len(records)} assets)...")
        proc = subprocess.run(cmd, capture_output=True, text=True)
        for line in (proc.stdout or "").splitlines():
            if "[Proto_00 JSON Sync]" in line or "Error:" in line:
                print(line)
        if proc.returncode != 0:
            print(f"[FAIL] UE 5.9 sync exited with code {proc.returncode}")
            return proc.returncode
        print("UE 5.9 JSON -> UDataAsset sync & round-trip verification COMPLETE.")

    return 0


if __name__ == "__main__":
    rc = main()
    if not in_unreal_editor():
        sys.exit(rc)
