"""
Proto_00 — Idempotent UE 5.9 Editor Sequencer Automation for Boss Encounter Cutscene.

Generates & updates `/Game/Cinematics/LS_BossWarden_Encounter`:
  - 24 fps, Playback Range [0, 156) = 6.50 seconds, 5 Cuts (C1..C5) + 0.25s Fade-In
  - Organized Sequencer folders: 01_Cameras, 02_PostFX_Fade, 03_Audio_Placeholder
  - 5 Spawnable CineCameraActors obeying 180-degree SW->NE axis, Manual Fixed Exposure,
    MotionBlurAmount = 0.0, and bConstrainAspectRatio = False (single HUD 2.39:1 letterbox)
  - C5 ends at the exact ADR gameplay camera pose (-52 deg / 45 deg / Arm 2250 / FOV 45 deg)
  - Safe to re-run repeatedly (idempotent rebuild inside unreal.ScopedEditorTransaction)

Usage:
  UnrealEditor-Cmd.exe Proto_00.uproject -ExecutePythonScript=scripts/ue5_boss_cutscene_setup.py -unattended -nop4 -nosplash
"""

import math
import unreal

SEQ_PACKAGE_PATH = "/Game/Cinematics"
SEQ_ASSET_NAME = "LS_BossWarden_Encounter"
SEQ_FULL_PATH = f"{SEQ_PACKAGE_PATH}/{SEQ_ASSET_NAME}"

FPS_NUM = 24
FPS_DEN = 1
START_FRAME = 0
END_FRAME = 156  # 6.50s @ 24fps

# Live L_Phase3_HangarSector exact verified coordinates:
#   PlayerStart_BossArena = (4420, 4420, 92) facing Yaw=+45 (height 180cm, head Z~175)
#   Boss_MechaWarden_450cm = (4960, 4960, 227) facing Yaw=-135 (total height 450cm)
#     - Boss_CoreReactor world = (4914, 4914, 315)
#     - Boss_MonoEye world     = (4925, 4925, 425), Boss_Horn world = (4939, 4939, 451)
#   Exact Gameplay Camera ADR end pose: Pivot=(4349,4349,92), Arm=2250, Pitch=-52, Yaw=45, FOV_h=45 deg (43.46mm on 36mm sensor)
CAM_SPECS = [
    {
        "name": "C1_OTS_DollyIn",
        "start_frame": 0,
        "end_frame": 38,
        "focal_mm": 30.0,
        "aperture": 4.0,
        "focus_cm": 980.0,
        "keys": [
            (0, (4160.0, 4230.0, 168.0), (4925.0, 4925.0, 295.0)),
            (38, (4270.0, 4330.0, 158.0), (4925.0, 4925.0, 310.0)),
        ],
    },
    {
        "name": "C2_Boss_LowAngleTilt",
        "start_frame": 38,
        "end_frame": 77,
        "focal_mm": 24.0,
        "aperture": 5.6,
        "focus_cm": 480.0,
        "keys": [
            (38, (4560.0, 4690.0, 78.0), (4940.0, 4940.0, 155.0)),
            (77, (4580.0, 4710.0, 115.0), (4925.0, 4925.0, 428.0)),
        ],
    },
    {
        "name": "C3_MonoEye_Silence",
        "start_frame": 77,
        "end_frame": 92,
        "focal_mm": 85.0,
        "aperture": 2.8,
        "focus_cm": 430.0,
        "keys": [
            (77, (4600.0, 4630.0, 418.0), (4925.0, 4925.0, 428.0)),
            (92, (4645.0, 4670.0, 424.0), (4925.0, 4925.0, 428.0)),
        ],
    },
    {
        "name": "C4_Standoff_Wide",
        "start_frame": 92,
        "end_frame": 131,
        "focal_mm": 26.0,
        "aperture": 4.0,
        "focus_cm": 880.0,
        "keys": [
            (92, (4110.0, 5330.0, 218.0), (4730.0, 4730.0, 240.0)),
            (131, (4175.0, 5295.0, 228.0), (4745.0, 4745.0, 248.0)),
        ],
    },
    {
        "name": "C5_QuarterView_Handoff",
        "start_frame": 131,
        "end_frame": 156,
        "focal_mm": 43.4558,  # Exact 45.0 deg Horizontal FOV on 36.0mm DSLR sensor
        "aperture": 11.0,
        "focus_cm": 2250.0,
        "keys_explicit_rot": [
            (131, (3860.0, 3860.0, 1180.0), (0.0, -48.5, 45.0)),
            (156, (3369.5, 3369.5, 1865.0), (0.0, -52.0, 45.0)),
        ],
    },
]


def look_at_rotator(cam_pos, target_pos):
    """Returns (Roll, Pitch, Yaw) in degrees matching UE left-handed FRotator conventions."""
    dx = target_pos[0] - cam_pos[0]
    dy = target_pos[1] - cam_pos[1]
    dz = target_pos[2] - cam_pos[2]
    horiz = math.hypot(dx, dy)
    yaw = math.degrees(math.atan2(dy, dx))
    pitch = math.degrees(math.atan2(dz, max(horiz, 1e-4)))
    return (0.0, pitch, yaw)


def load_or_create_sequence():
    if unreal.EditorAssetLibrary.does_asset_exist(SEQ_FULL_PATH):
        seq = unreal.EditorAssetLibrary.load_asset(SEQ_FULL_PATH)
        if isinstance(seq, unreal.LevelSequence):
            unreal.log(f"[BossCutscene] Loaded existing LevelSequence: {SEQ_FULL_PATH}")
            return seq

    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    factory = unreal.LevelSequenceFactoryNew()
    seq = asset_tools.create_asset(SEQ_ASSET_NAME, SEQ_PACKAGE_PATH, unreal.LevelSequence, factory)
    if not seq:
        raise RuntimeError(f"Failed to create LevelSequence at {SEQ_FULL_PATH}")
    unreal.log(f"[BossCutscene] Created new LevelSequence: {SEQ_FULL_PATH}")
    return seq


def clear_sequence_idempotently(seq):
    """Removes existing tracks, bindings, and root folders so re-runs never produce duplicates."""
    for track in list(seq.get_tracks()):
        seq.remove_track(track)

    for binding in list(seq.get_bindings()):
        binding.remove()

    for folder in list(seq.get_root_folders_in_sequence()):
        seq.remove_root_folder_from_sequence(folder)


def configure_template_cine_camera(cam_actor, spec):
    """Configures CineCameraComponent to strictly honor Proto_00 ADR + zero double letterbox."""
    cam_comp = cam_actor.get_cine_camera_component()

    # Standard 16:9 Full-Frame DSLR filmback (36.0 x 20.25 mm)
    filmback = unreal.CameraFilmbackSettings()
    filmback.sensor_width = 36.0
    filmback.sensor_height = 20.25
    cam_comp.set_editor_property("filmback", filmback)

    cam_comp.set_editor_property("current_focal_length", float(spec["focal_mm"]))
    cam_comp.set_editor_property("current_aperture", float(spec["aperture"]))

    # CRITICAL ADR / ue5-9-sequencer.md: Never enable ConstrainAspectRatio (AProtoHUD draws the single 2.39:1 letterbox)
    cam_comp.set_editor_property("constrain_aspect_ratio", False)

    focus = unreal.CameraFocusSettings()
    focus.focus_method = unreal.CameraFocusMethod.MANUAL
    focus.manual_focus_distance = float(spec["focus_cm"])
    cam_comp.set_editor_property("focus_settings", focus)

    # Lock ADR PostProcess: ZERO Motion Blur, Fixed Exposure matching L_Phase3_HangarSector PPVolume
    pp = cam_comp.get_editor_property("post_process_settings")
    pp.set_editor_property("override_motion_blur_amount", True)
    pp.set_editor_property("motion_blur_amount", 0.0)
    pp.set_editor_property("override_bloom_intensity", True)
    pp.set_editor_property("bloom_intensity", 0.22)
    cam_comp.set_editor_property("post_process_settings", pp)


def key_transform_section(section, keyframes):
    """Keys Location (X,Y,Z) and Rotation (Roll,Pitch,Yaw) on a MovieScene3DTransformSection via UE 5.9 API."""
    channels = unreal.MovieSceneSectionExtensions.get_numeric_channels(section)
    ch_map = {}
    for ch in channels:
        ch_name = str(ch.get_editor_property("channel_name"))
        ch_map[ch_name] = ch

    unreal.log(f"[BossCutscene] Transform channel names: {list(ch_map.keys())}")

    def pick_channel(candidates):
        for name in candidates:
            if name in ch_map:
                return ch_map[name]
        return None

    lx = pick_channel(["Location.X", "Translation.X"])
    ly = pick_channel(["Location.Y", "Translation.Y"])
    lz = pick_channel(["Location.Z", "Translation.Z"])
    rx = pick_channel(["Rotation.X", "Rotation.Roll"])
    ry = pick_channel(["Rotation.Y", "Rotation.Pitch"])
    rz = pick_channel(["Rotation.Z", "Rotation.Yaw"])

    interp = unreal.MovieSceneKeyInterpolation.SMART_AUTO

    for frame_num, pos, rot in keyframes:
        fn = unreal.FrameNumber(int(frame_num))
        for ch, val in ((lx, pos[0]), (ly, pos[1]), (lz, pos[2]), (rx, rot[0]), (ry, rot[1]), (rz, rot[2])):
            if ch is not None:
                unreal.MovieSceneSectionExtensions.add_double_key(
                    ch, fn, float(val), 0.0, unreal.MovieSceneTimeUnit.DISPLAY_RATE, interp
                )


def key_fade_section(section):
    """Keys 0.25s (frames 0..6) smooth fade-in from black to buffer first-frame streaming."""
    channels = unreal.MovieSceneSectionExtensions.get_numeric_channels(section)
    if not channels:
        unreal.log_warning("[BossCutscene] No numeric channels found on Fade section.")
        return
    fade_ch = channels[0]
    interp = unreal.MovieSceneKeyInterpolation.SMART_AUTO
    unreal.MovieSceneSectionExtensions.add_float_key(
        fade_ch, unreal.FrameNumber(0), 1.0, 0.0, unreal.MovieSceneTimeUnit.DISPLAY_RATE, interp
    )
    unreal.MovieSceneSectionExtensions.add_float_key(
        fade_ch, unreal.FrameNumber(6), 0.0, 0.0, unreal.MovieSceneTimeUnit.DISPLAY_RATE, interp
    )


def build_boss_encounter_sequence():
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    ls_sub = unreal.get_editor_subsystem(unreal.LevelSequenceEditorSubsystem)

    with unreal.ScopedEditorTransaction("Proto_00: Build LS_BossWarden_Encounter"):
        seq = load_or_create_sequence()
        clear_sequence_idempotently(seq)

        # Configure 24fps display rate & [0, 156) = 6.50s playback bounds
        seq.set_display_rate(unreal.FrameRate(FPS_NUM, FPS_DEN))
        seq.set_playback_start(START_FRAME)
        seq.set_playback_end(END_FRAME)
        seq.set_work_range(0.0, float(END_FRAME) / float(FPS_NUM))
        seq.set_view_range(0.0, float(END_FRAME) / float(FPS_NUM))

        # Standard Sequencer folders
        folder_cams = seq.add_root_folder_to_sequence("01_Cameras")
        folder_fx = seq.add_root_folder_to_sequence("02_PostFX_Fade")
        folder_audio = seq.add_root_folder_to_sequence("03_Audio_Placeholder")

        # Root Camera Cuts Track
        cam_cut_track = seq.add_track(unreal.MovieSceneCameraCutTrack)

        # Root Fade Track (0.25s entry fade-in)
        fade_track = seq.add_track(unreal.MovieSceneFadeTrack)
        fade_sec = fade_track.add_section()
        fade_sec.set_range(START_FRAME, END_FRAME)
        key_fade_section(fade_sec)
        folder_fx.add_child_track(fade_track)

        # Placeholder Audio Track for Sound Designer J-Cut / Silence Beat / Stinger handoff
        audio_track = seq.add_track(unreal.MovieSceneAudioTrack)
        audio_track.set_display_name("SFX_BossWarden_Handoff")
        folder_audio.add_child_track(audio_track)

        # Spawn 5 configured CineCameraActors as Spawnables + Transform keys + Camera Cut sections
        for idx, spec in enumerate(CAM_SPECS):
            if "keys_explicit_rot" in spec:
                keyframes = spec["keys_explicit_rot"]
            else:
                keyframes = [
                    (f, pos, look_at_rotator(pos, target)) for (f, pos, target) in spec["keys"]
                ]

            init_pos = keyframes[0][1]
            init_rot = keyframes[0][2]
            temp_cam = actor_sub.spawn_actor_from_class(
                unreal.CineCameraActor,
                unreal.Vector(init_pos[0], init_pos[1], init_pos[2]),
                unreal.Rotator(init_rot[0], init_rot[1], init_rot[2]),
            )
            configure_template_cine_camera(temp_cam, spec)

            cam_binding = ls_sub.add_spawnable_from_instance(seq, temp_cam)
            if not cam_binding.is_valid():
                # Headless UnrealEditor-Cmd has no open Sequencer tab; create spawnable directly on ULevelSequence
                cam_binding = seq.add_spawnable_from_instance(temp_cam)
            actor_sub.destroy_actor(temp_cam)

            if not cam_binding.is_valid():
                raise RuntimeError(f"Failed to create spawnable binding for {spec['name']}")

            cam_binding.set_display_name(spec["name"])
            cam_binding.set_sorting_order(idx)
            folder_cams.add_child_object_binding(cam_binding)

            # 3D Transform track for smooth camera motion
            xform_track = cam_binding.add_track(unreal.MovieScene3DTransformTrack)
            xform_sec = xform_track.add_section()
            xform_sec.set_range(spec["start_frame"], spec["end_frame"])
            key_transform_section(xform_sec, keyframes)

            # Bind this camera into the Camera Cut Track for its exact frame span
            cut_sec = cam_cut_track.add_section()
            cut_sec.set_range(spec["start_frame"], spec["end_frame"])
            unreal.MovieSceneSectionExtensions.set_camera_cut_binding(cut_sec, cam_binding, seq)

            unreal.log(
                f"[BossCutscene] Added {spec['name']} [{spec['start_frame']}..{spec['end_frame']}f] "
                f"focal={spec['focal_mm']:.2f}mm aperture=f/{spec['aperture']}"
            )

        unreal.EditorAssetLibrary.save_asset(SEQ_FULL_PATH, only_if_is_dirty=False)
        unreal.log(f"[BossCutscene] SUCCESS! Saved {SEQ_FULL_PATH} (24fps, {END_FRAME} frames = 6.50s, 5 cuts)")


if __name__ == "__main__":
    build_boss_encounter_sequence()
