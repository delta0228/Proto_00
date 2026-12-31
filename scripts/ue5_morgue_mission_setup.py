"""
Proto_00 — Integrated Morgue Route Interactive RPG Story Map Builder.

Creates `/Game/Maps/L_Morgue_Dock07` by duplicating `/Game/Maps/L_Phase3_HangarSector`
(preserving all 80s-90s Military Mecha OVA lighting, post-process, NavMesh, Boss Warden, and Hangar geometry),
clearing the Phase 3 stress-test drone clutter from the Clamp-07 investigation hub (keeping 4 escort drones
stationed cleanly around the far NE Boss Warden berth), and placing with generous RPG spacing:
  - 5 interactable 3D Morgue Route Evidence Beacons (EV-01..EV-05)
  - 6 3D Interactive RPG Story NPCs (Vauban, Marcel, Tar-Sem, Nul, Seraph-9, Kyle Ren)
  - 4 Spatial Story Trigger Zones (non-blocking Radio Comms & Act environmental storytelling)

Usage:
  UnrealEditor-Cmd.exe Proto_00.uproject -ExecutePythonScript=scripts/ue5_morgue_mission_setup.py -unattended -nop4 -nosplash -nullrhi
"""

import math
import unreal

SRC_MAP = "/Game/Maps/L_Phase3_HangarSector"
DST_MAP = "/Game/Maps/L_Morgue_Dock07"

CLUE_SPECS = [
    {
        "index": 0,
        "code": "EV-01",
        "title": "Clamp-07 Mass Sensor Log (-84 kg)",
        "summary": "Night Swallow docking load fell 18,420 kg -> 18,336 kg (-84 kg) at 02:26 with zero fuel/water vent.",
        "vauban": "People lie, but mass records stay honest. That is one adult male plus a work exoskeleton.",
        "pos": (4680.0, 4260.0, 0.0),
    },
    {
        "index": 1,
        "code": "EV-02",
        "title": "Zero-G Ceiling Mag-Boot & Coolant",
        "summary": "Heelless magnetic boot prints on ceiling with sweet metallic human work-exoskeleton joint coolant.",
        "vauban": "Belari multi-joint arms cannot wear human exoskeletons. The killer is a human in a rig.",
        "pos": (4230.0, 4720.0, 0.0),
    },
    {
        "index": 2,
        "code": "EV-03",
        "title": "45cm Recycling Hatch & Muscle Fiber",
        "summary": "Fresh scratches on 45cm waste hatch seal + shed artificial muscle fibers from an old salvage rig.",
        "vauban": "Locked doors only stop people who use doors. To a salvage engineer in zero-G, 45cm is a doorway.",
        "pos": (5080.0, 4340.0, 0.0),
    },
    {
        "index": 3,
        "code": "EV-04",
        "title": "Emergency Translator Log (02:17)",
        "summary": "Input: Celeste Morgue -> Simultaneous output: Imperial Common, Belari dual-tone, Orpin vibration, Monk code.",
        "vauban": "All 4 witnesses spoke the truth. Those were not the killer's shouts—it was Celeste's final warning.",
        "pos": (4340.0, 5120.0, 0.0),
    },
    {
        "index": 4,
        "code": "EV-05",
        "title": "Torn Star Chart Memo & Black Gull Log",
        "summary": "Handwritten note: 'Silent Route, 3rd Gravity Well, Do Not Tell Kyle.' Kyle's Black Gull departed 03:05.",
        "vauban": "Kyle stole the half-coordinate crystal—now confront him on Belfort Clamp-07!",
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
        "speaker": "EMILE VAUBAN [COMMS]",
        "line": "Night Swallow's docking clamp is still cold. Talk to all four species witnesses [E] and present physical clues when their stories wobble.",
        "flag": "Flag.Zone.MainDeck",
    },
    {
        "id": "Zone_ZeroG_Catwalk",
        "label": "StoryZone_ZeroG_Catwalk",
        "pos": (4260.0, 4840.0, 90.0),
        "speaker": "EMILE VAUBAN [COMMS]",
        "line": "Notice the ceiling rigging above Tar-Sem's bay—human magnetic boots leave marks Belari workers could never make.",
        "flag": "Flag.Zone.ZeroGCatwalk",
    },
    {
        "id": "Zone_RecyclingHatch_Alcove",
        "label": "StoryZone_RecyclingHatch_Alcove",
        "pos": (5120.0, 4440.0, 90.0),
        "speaker": "NUL [ACOUSTIC LINK]",
        "line": "Listen to the 45cm waste duct... polymer fibers scraped right across the gasket at 02:26.",
        "flag": "Flag.Zone.RecyclingHatch",
    },
    {
        "id": "Zone_Warden_Berth",
        "label": "StoryZone_Warden_Berth",
        "pos": (4860.0, 4860.0, 90.0),
        "speaker": "EMILE VAUBAN [COMMS]",
        "line": "That's Kyle Ren standing in front of his 450cm Mecha Warden. Don't corner him empty-handed—bring all 5 clues!",
        "flag": "Flag.Zone.WardenBerth",
    },
]


def build_morgue_dock07_map():
    if not unreal.EditorAssetLibrary.does_asset_exist(SRC_MAP):
        raise RuntimeError(f"Source map missing: {SRC_MAP}")

    if not unreal.EditorAssetLibrary.does_asset_exist(DST_MAP):
        if not unreal.EditorAssetLibrary.duplicate_asset(SRC_MAP, DST_MAP):
            raise RuntimeError(f"Failed to duplicate {SRC_MAP} -> {DST_MAP}")
        unreal.EditorAssetLibrary.save_asset(DST_MAP, only_if_is_dirty=False)

    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if not level_sub.load_level(DST_MAP):
        raise RuntimeError(f"Failed to load {DST_MAP}")

    # 1. Clean old story/clue actors and remove StressEnemy drones from the peaceful RPG investigation hub
    for act in list(actor_sub.get_all_level_actors()):
        if isinstance(act, (unreal.ProtoClueInteractable, unreal.ProtoStoryNPC, unreal.ProtoStoryTriggerZone)):
            actor_sub.destroy_actor(act)
        elif isinstance(act, unreal.ProtoEnemyCharacter) and not isinstance(act, unreal.ProtoBossCharacter):
            actor_sub.destroy_actor(act)

    # 2. Place Boss Warden cleanly at the far NE berth (5120, 5120) + 4 quiet escort drones behind it
    for act in list(actor_sub.get_all_level_actors()):
        if isinstance(act, unreal.ProtoBossCharacter):
            act.set_actor_location(unreal.Vector(5120.0, 5120.0, 227.0), False, True)
            act.set_actor_rotation(unreal.Rotator(0.0, -135.0, 0.0), True)

    bp_enemy = unreal.EditorAssetLibrary.load_asset("/Game/Blueprints/BP_ProtoDummySmallEnemy")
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

    # 3. Spawn 5 Physical 3D Clues spaced cleanly around Clamp-07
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
        unreal.log(f"[MorgueMap] Placed Clue {spec['code']} at ({x:.0f}, {y:.0f}, {z:.0f})")

    # 4. Spawn 6 Interactive 3D RPG Story NPCs with clear sightlines & zero nameplate overlap
    npc_cls = unreal.ProtoStoryNPC
    for spec in NPC_SPECS:
        x, y, z = spec["pos"]
        npc = actor_sub.spawn_actor_from_class(npc_cls, unreal.Vector(x, y, z), unreal.Rotator(0.0, 0.0, spec["yaw"]))
        if not npc:
            raise RuntimeError(f"Failed to spawn NPC {spec['id']}")
        npc.set_actor_label(spec["label"])
        npc.configure_for_npc_profile(spec["id"], spec["archetype"])
        unreal.log(f"[MorgueMap] Placed RPG NPC {spec['id']} ({spec['label']}) at ({x:.0f}, {y:.0f}, {z:.0f})")

    # 5. Spawn 4 Spatial Story Trigger Zones (Radio Comms environmental storytelling)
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
        unreal.log(f"[MorgueMap] Placed StoryTriggerZone {spec['id']} at ({x:.0f}, {y:.0f}, {z:.0f})")

    level_sub.save_current_level()
    unreal.log(
        f"[MorgueMap] SUCCESS! Saved clean RPG hub {DST_MAP} with {len(CLUE_SPECS)} Clues, "
        f"{len(NPC_SPECS)} RPG Story NPCs, 4 Escort Drones at Boss Berth, and {len(TRIGGER_ZONE_SPECS)} Trigger Zones."
    )


if __name__ == "__main__":
    build_morgue_dock07_map()
