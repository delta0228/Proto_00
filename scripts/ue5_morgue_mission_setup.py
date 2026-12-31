"""
Proto_00 — Integrated Morgue Route Story Mission Map Builder (feat/morgue-integration).

Creates `/Game/Maps/L_Morgue_Dock07` by duplicating `/Game/Maps/L_Phase3_HangarSector`
(preserving all 80s-90s Military Mecha OVA lighting, post-process, NavMesh, Boss Warden, and Hangar geometry)
and placing the 5 interactable 3D Morgue Route Clues (EV-01..EV-05) around the Belfort Clamp-07 arena approach!

Usage:
  UnrealEditor-Cmd.exe Proto_00.uproject -ExecutePythonScript=scripts/ue5_morgue_mission_setup.py -unattended -nop4 -nosplash -nullrhi
"""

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
        "pos": (4510.0, 4340.0, 0.0),
    },
    {
        "index": 1,
        "code": "EV-02",
        "title": "Zero-G Ceiling Mag-Boot & Coolant",
        "summary": "Heelless magnetic boot prints on ceiling with sweet metallic human work-exoskeleton joint coolant.",
        "vauban": "Belari multi-joint arms cannot wear human exoskeletons. The killer is a human in a rig.",
        "pos": (4310.0, 4560.0, 0.0),
    },
    {
        "index": 2,
        "code": "EV-03",
        "title": "45cm Recycling Hatch & Muscle Fiber",
        "summary": "Fresh scratches on 45cm waste hatch seal + shed artificial muscle fibers from an old salvage rig.",
        "vauban": "Locked doors only stop people who use doors. To a salvage engineer in zero-G, 45cm is a doorway.",
        "pos": (4680.0, 4220.0, 0.0),
    },
    {
        "index": 3,
        "code": "EV-04",
        "title": "Emergency Translator Log (02:17)",
        "summary": "Input: Celeste Morgue -> Simultaneous output: Imperial Common, Belari dual-tone, Orpin vibration, Monk code.",
        "vauban": "All 4 witnesses spoke the truth. Those were not the killer's shouts—it was Celeste's final warning.",
        "pos": (4230.0, 4760.0, 0.0),
    },
    {
        "index": 4,
        "code": "EV-05",
        "title": "Torn Star Chart Memo & Black Gull Log",
        "summary": "Handwritten note: 'Silent Route, 3rd Gravity Well, Do Not Tell Kyle.' Kyle's Black Gull departed 03:05.",
        "vauban": "Kyle stole the half-coordinate crystal—now confront him on Belfort Clamp-07!",
        "pos": (4720.0, 4640.0, 0.0),
    },
]


def build_morgue_dock07_map():
    if not unreal.EditorAssetLibrary.does_asset_exist(SRC_MAP):
        raise RuntimeError(f"Source map missing: {SRC_MAP}")

    if unreal.EditorAssetLibrary.does_asset_exist(DST_MAP):
        unreal.EditorAssetLibrary.delete_asset(DST_MAP)

    if not unreal.EditorAssetLibrary.duplicate_asset(SRC_MAP, DST_MAP):
        raise RuntimeError(f"Failed to duplicate {SRC_MAP} -> {DST_MAP}")
    unreal.EditorAssetLibrary.save_asset(DST_MAP, only_if_is_dirty=False)

    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if not level_sub.load_level(DST_MAP):
        raise RuntimeError(f"Failed to load {DST_MAP}")

    # Remove any old clues for clean idempotency
    for act in list(actor_sub.get_all_level_actors()):
        if isinstance(act, unreal.ProtoClueInteractable):
            actor_sub.destroy_actor(act)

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
        unreal.log(f"[MorgueMap] Placed {spec['code']} at ({x:.0f}, {y:.0f}, {z:.0f}) — {spec['title']}")

    level_sub.save_current_level()
    unreal.log(f"[MorgueMap] SUCCESS! Saved {DST_MAP} with {len(CLUE_SPECS)} 3D Morgue Route clues.")


if __name__ == "__main__":
    build_morgue_dock07_map()
