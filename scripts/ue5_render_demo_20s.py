"""
Proto_00 — 20-Second UE 5.9 Real-Time Choreography & Frame Capture Script (Polished OVA Edition).
Renders 480 deterministic frames @ 24 fps (20.00 s) of /Game/Maps/L_Phase3_HangarSector
in Option B (80s-90s SF Mecha OVA) lookdev with ADR camera (-52 deg / 45 deg / FOV 45 / Arm 2250 cm).

Usage (UE 5.9):
  UnrealEditor-Cmd.exe Proto_00.uproject -ExecutePythonScript=scripts/ue5_render_demo_20s.py -unattended -nosplash
"""

import math
import os
import traceback
import unreal

EDITOR_ASSET_LIB = unreal.EditorAssetLibrary
ACTOR_SUBSYS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LEVEL_SUBSYS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
UNREAL_EDITOR_SUBSYS = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)

DEFAULT_OUT_DIR = os.path.abspath(os.path.join(unreal.Paths.project_saved_dir(), "DemoFrames"))
OUT_DIR = os.environ.get("PROTO_DEMO_OUT_DIR", DEFAULT_OUT_DIR)
PREVIEW_ONLY = os.environ.get("PROTO_DEMO_PREVIEW_ONLY", "0") == "1"
WIDTH = int(os.environ.get("PROTO_DEMO_WIDTH", "1280"))
HEIGHT = int(os.environ.get("PROTO_DEMO_HEIGHT", "720"))
FPS = int(os.environ.get("PROTO_DEMO_FPS", "24"))
DURATION = float(os.environ.get("PROTO_DEMO_DURATION", "20.0"))
TOTAL_FRAMES = int(round(FPS * DURATION))

PREVIEW_FRAMES = [12, 106, 152, 232, 246, 308, 396, 468]

ARENA_CENTER = unreal.Vector(4800.0, 4800.0, 0.0)
PITCH_RAD = math.radians(52.0)
YAW_RAD = math.radians(45.0)
CAMERA_ARM = 2250.0
CAMERA_HORIZ = CAMERA_ARM * math.cos(PITCH_RAD)
CAMERA_HEIGHT = CAMERA_ARM * math.sin(PITCH_RAD)


def clamp(v, lo, hi):
    return max(lo, min(hi, v))


def lerp(a, b, t):
    return a + (b - a) * t


def smoothstep(edge0, edge1, x):
    t = clamp((x - edge0) / max(1e-6, edge1 - edge0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def v_lerp(a: unreal.Vector, b: unreal.Vector, t: float) -> unreal.Vector:
    return unreal.Vector(lerp(a.x, b.x, t), lerp(a.y, b.y, t), lerp(a.z, b.z, t))


def v_dist2d(a: unreal.Vector, b: unreal.Vector) -> float:
    return math.hypot(a.x - b.x, a.y - b.y)


def yaw_to(src: unreal.Vector, dst: unreal.Vector) -> float:
    return math.degrees(math.atan2(dst.y - src.y, dst.x - src.x))


def dodge_curve_progress(u: float) -> float:
    """Exact Proto_00 asymmetric dodge roll integral (1.65x [0..0.35], ramp, 0.35x [0.65..1.0])."""
    u = clamp(u, 0.0, 1.0)
    if u <= 0.35:
        return 1.65 * u
    elif u <= 0.65:
        du = u - 0.35
        v_end = 1.65 - (1.30 / 0.30) * du
        return 0.5775 + 0.5 * (1.65 + v_end) * du
    else:
        du = u - 0.65
        return 0.8775 + 0.35 * du


def spawn_mesh_actor(label, mesh_path, mat, loc, scale, rot=None):
    if rot is None:
        rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0)
    act = ACTOR_SUBSYS.spawn_actor_from_class(unreal.StaticMeshActor, loc, rot)
    act.set_actor_label(label)
    smc = act.static_mesh_component
    smc.set_mobility(unreal.ComponentMobility.MOVABLE)
    mesh = unreal.load_asset(mesh_path)
    if mesh:
        smc.set_static_mesh(mesh)
    if mat:
        smc.set_material(0, mat)
    smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    smc.set_editor_property("generate_overlap_events", False)
    act.set_actor_scale3d(unreal.Vector(*scale))
    return act


def set_hidden(actor, hidden: bool):
    if actor is not None:
        actor.set_actor_hidden_in_game(hidden)
        actor.set_is_temporarily_hidden_in_editor(hidden)


class StarburstVFX:
    """Classic 80s-90s OVA anime crisp starburst cross flash (4 intersecting emissive blades)."""

    def __init__(self, prefix, mat_primary, mat_accent):
        self.rays = []
        for i in range(4):
            m = mat_primary if i < 2 else mat_accent
            r = spawn_mesh_actor(
                f"{prefix}_Ray{i}",
                "/Engine/BasicShapes/Cube.Cube",
                m,
                ARENA_CENTER,
                (0.01, 0.01, 0.01),
            )
            set_hidden(r, True)
            self.rays.append(r)

    def update(self, visible: bool, loc: unreal.Vector, radius_scale: float, spin_deg: float):
        if not visible or radius_scale <= 0.05:
            for r in self.rays:
                set_hidden(r, True)
            return
        angles = [
            (0.0, 0.0, spin_deg),
            (0.0, 0.0, spin_deg + 90.0),
            (0.0, 42.0, spin_deg + 45.0),
            (0.0, -42.0, spin_deg + 135.0),
        ]
        for i, r in enumerate(self.rays):
            set_hidden(r, False)
            r.set_actor_location(loc, False, False)
            ro, pi, ya = angles[i]
            r.set_actor_rotation(unreal.Rotator(roll=ro, pitch=pi, yaw=ya), False)
            length = radius_scale * (1.35 if i < 2 else 0.95)
            thick = max(0.06, radius_scale * 0.11)
            r.set_actor_scale3d(unreal.Vector(length, thick, thick))


class DemoChoreographer:
    def __init__(self):
        self.world = None
        self.mpc = None
        self.cam = None
        self.hero = None
        self.boss = None
        self.drones = []
        self.escort_drones = []
        self.escort_base_angles = []

        self.slash_blades = []
        self.projectiles = []
        self.thruster_ribbons = []
        self.telegraph_ring_segs = []
        self.telegraph_fill = None
        self.telegraph_beacon = None
        self.shockwave_segs = []
        self.impact_burst = None
        self.boss_shards = []
        self.hazard_slab = None
        self.hit_bursts = []
        self.boss_shoulder_comps = []

        self.cam_focus = unreal.Vector(4420.0, 4420.0, 90.0)
        self.boss_base_pos = ARENA_CENTER + unreal.Vector(135.0, 135.0, 227.0)

        self.frame_list = PREVIEW_FRAMES if PREVIEW_ONLY else list(range(TOTAL_FRAMES))
        self.list_idx = 0
        self.phase = "SETUP_FRAME"
        self.settle_ticks = 0
        self.wait_ticks = 0
        self.current_shot_path = ""
        self.tick_handle = None

    def setup_scene(self):
        os.makedirs(OUT_DIR, exist_ok=True)
        LEVEL_SUBSYS.load_level("/Game/Maps/L_Phase3_HangarSector")
        self.world = UNREAL_EDITOR_SUBSYS.get_editor_world()
        self.mpc = EDITOR_ASSET_LIB.load_asset("/Game/Materials/Occlusion/MPC_Occlusion")

        mat_cyan = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_BeamCyan")
        mat_red = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_SensorRed")
        mat_yellow = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_ArmorYellow")
        mat_armor_red = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/MI_OVA_ArmorRed")
        mat_clear_radius = EDITOR_ASSET_LIB.load_asset("/Game/Materials/OVA/M_Master_ClearRadiusEffect")

        bp_char = EDITOR_ASSET_LIB.load_asset("/Game/Blueprints/BP_ProtoPlayerCharacter")
        bp_proj = EDITOR_ASSET_LIB.load_asset("/Game/Blueprints/BP_ProtoProjectile")

        for a in ACTOR_SUBSYS.get_all_level_actors():
            if a is None:
                continue
            lbl = a.get_actor_label()
            if lbl == "ADR_BossArenaCamera_52deg":
                self.cam = a
            elif lbl == "Boss_MechaWarden_450cm":
                self.boss = a
            elif lbl.startswith("StressEnemy_"):
                self.drones.append(a)
            elif lbl == "Transient_HeroPreview_NotSaved":
                ACTOR_SUBSYS.destroy_actor(a)

        self.drones.sort(key=lambda x: x.get_actor_label())

        if self.boss:
            self.boss.set_actor_location(self.boss_base_pos, False, False)
            self.boss.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=-135.0), False)
            for comp in self.boss.get_components_by_class(unreal.StaticMeshComponent):
                if "Boss_Shoulder" in comp.get_name():
                    self.boss_shoulder_comps.append(comp)

        for i, d in enumerate(self.drones):
            if i < 10:
                ang = (i / 10.0) * math.tau + 0.32
                rad = 560.0 if (i % 2 == 0) else 720.0
                pos = ARENA_CENTER + unreal.Vector(math.cos(ang) * rad, math.sin(ang) * rad, 92.0)
                d.set_actor_location(pos, False, False)
                self.escort_drones.append(d)
                self.escort_base_angles.append(ang)
            else:
                loc = d.get_actor_location()
                if v_dist2d(loc, ARENA_CENTER) < 760.0:
                    ang = ((i - 10) / 40.0) * math.tau
                    pos = ARENA_CENTER + unreal.Vector(math.cos(ang) * 960.0, math.sin(ang) * 960.0, 92.0)
                    d.set_actor_location(pos, False, False)

        self.hero = ACTOR_SUBSYS.spawn_actor_from_class(
            bp_char.generated_class(),
            ARENA_CENTER + unreal.Vector(-520.0, -520.0, 92.0),
            unreal.Rotator(roll=0.0, pitch=0.0, yaw=45.0),
        )
        self.hero.set_actor_label("Demo_Hero_MobileArmor")

        for i in range(5):
            blade = spawn_mesh_actor(f"Demo_SlashArc_{i}", "/Engine/BasicShapes/Cube.Cube", mat_cyan, ARENA_CENTER, (0.01, 0.01, 0.01))
            set_hidden(blade, True)
            self.slash_blades.append(blade)

        for i in range(10):
            p = ACTOR_SUBSYS.spawn_actor_from_class(
                bp_proj.generated_class(),
                ARENA_CENTER + unreal.Vector(0, 0, -500),
                unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
            )
            p.set_actor_label(f"Demo_BeamBolt_{i}")
            set_hidden(p, True)
            self.projectiles.append(p)

        for i in range(4):
            tr = spawn_mesh_actor(f"Demo_VernierStreak_{i}", "/Engine/BasicShapes/Cube.Cube", mat_cyan, ARENA_CENTER, (1.8, 0.08, 0.08))
            set_hidden(tr, True)
            self.thruster_ribbons.append(tr)

        for i in range(24):
            seg = spawn_mesh_actor(f"Demo_TelegraphRing_{i:02d}", "/Engine/BasicShapes/Cube.Cube", mat_red, ARENA_CENTER, (1.25, 0.22, 0.08))
            set_hidden(seg, True)
            self.telegraph_ring_segs.append(seg)

        self.telegraph_fill = spawn_mesh_actor("Demo_TelegraphFill", "/Engine/BasicShapes/Cylinder.Cylinder", mat_red, ARENA_CENTER, (0.1, 0.1, 0.03))
        set_hidden(self.telegraph_fill, True)
        self.telegraph_beacon = StarburstVFX("Demo_RedFlashBeacon", mat_red, mat_yellow)

        for i in range(16):
            sw = spawn_mesh_actor(
                f"Demo_Shockwave_{i:02d}",
                "/Engine/BasicShapes/Cube.Cube",
                mat_red if i % 2 == 0 else mat_yellow,
                ARENA_CENTER,
                (1.5, 0.24, 0.45),
            )
            set_hidden(sw, True)
            self.shockwave_segs.append(sw)

        self.impact_burst = StarburstVFX("Demo_SlamStarburst", mat_red, mat_yellow)

        for i in range(4):
            sh = spawn_mesh_actor(
                f"Demo_BossShard_{i}",
                "/Engine/BasicShapes/Cube.Cube",
                mat_armor_red if i < 2 else mat_yellow,
                ARENA_CENTER,
                (0.95, 0.72, 0.68) if i < 2 else (0.32, 0.32, 0.32),
            )
            set_hidden(sh, True)
            self.boss_shards.append(sh)

        for i in range(4):
            mat_a = mat_cyan if i < 2 else mat_red
            self.hit_bursts.append(StarburstVFX(f"Demo_HitBurst_{i}", mat_a, mat_yellow))

        self.hazard_slab = spawn_mesh_actor(
            "Demo_HazardPlasma_Single",
            "/Engine/BasicShapes/Cylinder.Cylinder",
            mat_clear_radius,
            ARENA_CENTER + unreal.Vector(0.0, 0.0, 36.0),
            (13.8, 13.8, 0.05),
        )
        set_hidden(self.hazard_slab, True)

        if self.cam:
            self.cam.camera_component.set_editor_property("field_of_view", 45.0)

        unreal.log(f"[Proto_00 Demo] Polished OVA scene ready. Frames: {len(self.frame_list)} ({WIDTH}x{HEIGHT} @ {FPS}fps)")

    def compute_hero_pose(self, t: float):
        p0 = ARENA_CENTER + unreal.Vector(-540.0, -520.0, 92.0)
        p1 = ARENA_CENTER + unreal.Vector(-280.0, -250.0, 92.0)
        p2 = ARENA_CENTER + unreal.Vector(-170.0, 175.0, 92.0)
        p3 = ARENA_CENTER + unreal.Vector(-15.0, 10.0, 92.0)
        p4 = ARENA_CENTER + unreal.Vector(-385.0, -195.0, 92.0)
        p5 = ARENA_CENTER + unreal.Vector(-65.0, -45.0, 92.0)
        p6 = ARENA_CENTER + unreal.Vector(-220.0, 225.0, 92.0)
        p7 = ARENA_CENTER + unreal.Vector(-245.0, -230.0, 92.0)

        evading = 0.0
        dodge_dir = unreal.Vector(1.0, 0.0, 0.0)
        pitch_lean = 0.0
        roll_lean = 0.0

        if t < 4.0:
            u = smoothstep(0.0, 4.0, t)
            pos = v_lerp(p0, p1, u)
            pos.z += abs(math.sin(t * 7.5)) * 7.0
            yaw = 45.0 + math.sin(t * 2.2) * 14.0
            pitch_lean = 5.0
        elif t < 5.15:
            u = (t - 4.0) / 1.15
            pos = v_lerp(p1, p2, dodge_curve_progress(u))
            pos.z += math.sin(u * math.pi) * 24.0
            yaw = yaw_to(p1, p2)
            pitch_lean = 22.0 * (1.0 - u)
            roll_lean = 18.0 * math.sin(u * math.pi)
            if u <= 0.529:
                evading = 1.0 - (u / 0.529) * 0.30
            dvec = p2 - p1
            dlen = max(1.0, math.hypot(dvec.x, dvec.y))
            dodge_dir = unreal.Vector(dvec.x / dlen, dvec.y / dlen, 0.0)
        elif t < 8.5:
            u = smoothstep(5.15, 8.5, t)
            pos = v_lerp(p2, p3, u)
            pos.x += math.sin((t - 5.15) * 3.8) * 30.0
            pos.y += math.cos((t - 5.15) * 3.2) * 24.0
            pos.z += abs(math.sin(t * 8.0)) * 5.0
            yaw = yaw_to(pos, self.boss_base_pos) + math.sin(t * 9.0) * 14.0
            pitch_lean = 7.0
        elif t < 9.15:
            u = smoothstep(8.5, 9.15, t)
            pos = v_lerp(p3, p3 + unreal.Vector(-30.0, -30.0, 0.0), u)
            yaw = yaw_to(pos, self.boss_base_pos)
            pitch_lean = -4.0
        elif t < 10.25:
            u = (t - 9.15) / 1.10
            pos = v_lerp(p3 + unreal.Vector(-30.0, -30.0, 0.0), p4, dodge_curve_progress(u))
            pos.z += math.sin(u * math.pi) * 26.0
            yaw = yaw_to(p3, p4)
            pitch_lean = 24.0 * (1.0 - u)
            roll_lean = -18.0 * math.sin(u * math.pi)
            if u <= 0.529:
                evading = 1.0
            dvec = p4 - p3
            dlen = max(1.0, math.hypot(dvec.x, dvec.y))
            dodge_dir = unreal.Vector(dvec.x / dlen, dvec.y / dlen, 0.0)
        elif t < 11.15:
            u = smoothstep(10.25, 11.15, t)
            pos = v_lerp(p4, p5, u)
            pos.z += abs(math.sin(t * 11.0)) * 8.0
            yaw = yaw_to(pos, self.boss_base_pos)
            pitch_lean = 12.0
        elif t < 14.5:
            orbit_t = (t - 11.15) / 3.35
            ang = math.radians(-140.0 + orbit_t * 72.0)
            rad = 265.0 + math.sin(t * 6.0) * 24.0
            pos = unreal.Vector(
                self.boss_base_pos.x + math.cos(ang) * rad,
                self.boss_base_pos.y + math.sin(ang) * rad,
                92.0 + abs(math.sin(t * 9.0)) * 6.0,
            )
            yaw = yaw_to(pos, self.boss_base_pos)
            pitch_lean = 9.0
        elif t < 17.6:
            u = smoothstep(14.5, 17.6, t)
            pos = v_lerp(p5, p6, u * 2.0) if u < 0.5 else v_lerp(p6, p7, (u - 0.5) * 2.0)
            pos.z += abs(math.sin(t * 10.5)) * 7.5
            if 16.0 <= t <= 16.70:
                evading = 0.85
                dvec = p7 - p6
                dlen = max(1.0, math.hypot(dvec.x, dvec.y))
                dodge_dir = unreal.Vector(dvec.x / dlen, dvec.y / dlen, 0.0)
            yaw = yaw_to(pos, self.boss_base_pos)
            pitch_lean = 11.0
        else:
            u = smoothstep(17.6, 18.4, t)
            pos = v_lerp(p7, p7 + unreal.Vector(25.0, 25.0, 0.0), u)
            pos.z += math.sin(t * 3.0) * 2.0
            yaw = yaw_to(pos, self.boss_base_pos)
            pitch_lean = 3.0

        return pos, yaw, pitch_lean, roll_lean, evading, dodge_dir

    def update_scene_for_time(self, t: float, dt: float):
        hero_pos, hero_yaw, hero_pitch, hero_roll, evading, dodge_dir = self.compute_hero_pose(t)

        if self.hero:
            self.hero.set_actor_location(hero_pos, False, False)
            self.hero.set_actor_rotation(unreal.Rotator(roll=hero_roll, pitch=hero_pitch, yaw=hero_yaw), False)

        if self.world and self.mpc:
            unreal.MaterialLibrary.set_vector_parameter_value(
                self.world,
                self.mpc,
                "PlayerWorldPos",
                unreal.LinearColor(hero_pos.x, hero_pos.y, hero_pos.z + 90.0, 1.0),
            )

        perp = unreal.Vector(-dodge_dir.y, dodge_dir.x, 0.0)
        d_yaw = math.degrees(math.atan2(dodge_dir.y, dodge_dir.x))
        ribbon_offsets = [(-22.0, 12.0, 2.3), (22.0, 12.0, 2.3), (0.0, 32.0, 3.0), (0.0, -14.0, 1.8)]
        for i, tr in enumerate(self.thruster_ribbons):
            if evading > 0.05:
                set_hidden(tr, False)
                lat, z_off, base_len = ribbon_offsets[i]
                streak_len = base_len * evading
                back_shift = 45.0 + streak_len * 45.0
                tpos = unreal.Vector(
                    hero_pos.x - dodge_dir.x * back_shift + perp.x * lat,
                    hero_pos.y - dodge_dir.y * back_shift + perp.y * lat,
                    hero_pos.z + z_off,
                )
                tr.set_actor_location(tpos, False, False)
                tr.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=d_yaw), False)
                tr.set_actor_scale3d(unreal.Vector(streak_len, 0.09, 0.09))
            else:
                set_hidden(tr, True)

        boss_pos = unreal.Vector(self.boss_base_pos.x, self.boss_base_pos.y, self.boss_base_pos.z)
        boss_yaw = yaw_to(boss_pos, hero_pos)
        boss_pitch = 0.0
        boss_roll = 0.0

        if 8.5 <= t < 10.15:
            wu = smoothstep(8.5, 10.15, t)
            boss_pos = v_lerp(self.boss_base_pos, ARENA_CENTER + unreal.Vector(55.0, 55.0, 227.0), wu)
            boss_pos.z += math.sin(wu * math.pi * 0.5) * 38.0
            boss_pitch = -13.0 * wu
        elif 10.15 <= t < 10.75:
            su = clamp((t - 10.15) / 0.18, 0.0, 1.0)
            boss_pos = ARENA_CENTER + unreal.Vector(55.0, 55.0, 227.0 - 22.0 * math.sin(su * math.pi))
            boss_pitch = 19.0 * (1.0 - smoothstep(10.35, 10.75, t))
        elif 10.75 <= t < 12.6:
            boss_pos = ARENA_CENTER + unreal.Vector(55.0, 55.0, 227.0)
            if 11.2 <= t <= 12.6:
                boss_pos.x += math.sin(t * 52.0) * 12.0
                boss_pos.y += math.cos(t * 48.0) * 12.0
                boss_pitch = -5.5
        elif 12.6 <= t < 14.8:
            bu = smoothstep(12.6, 13.0, t)
            rec = smoothstep(14.2, 14.8, t)
            stagger = bu * (1.0 - rec)
            boss_pos = ARENA_CENTER + unreal.Vector(55.0 + 70.0 * stagger, 55.0 + 70.0 * stagger, 227.0 - 16.0 * stagger)
            boss_pitch = -20.0 * stagger + math.sin(t * 20.0) * 3.0 * stagger
            boss_roll = 11.0 * stagger
        else:
            if t >= 14.8:
                boss_pos = ARENA_CENTER + unreal.Vector(115.0, 115.0, 227.0 + math.sin(t * 4.5) * 9.0)
                boss_pitch = 5.0
            else:
                boss_pos.z += math.sin(t * 2.5) * 5.0

        if self.boss:
            self.boss.set_actor_location(boss_pos, False, False)
            self.boss.set_actor_rotation(unreal.Rotator(roll=boss_roll, pitch=boss_pitch, yaw=boss_yaw), False)
            phase2 = (t >= 12.70)
            for sc in self.boss_shoulder_comps:
                sc.set_visibility(not phase2, True)

        for i, shard in enumerate(self.boss_shards):
            if 12.70 <= t <= 14.40:
                st = t - 12.70
                set_hidden(shard, False)
                side = -1.0 if (i % 2 == 0) else 1.0
                vx = side * (220.0 + i * 45.0)
                vy = 180.0 if i < 2 else -190.0
                vz = 340.0 + (i % 2) * 80.0
                sx = boss_pos.x + vx * st
                sy = boss_pos.y + vy * st
                sz = max(38.0, (boss_pos.z + 130.0) + vz * st - 490.0 * st * st)
                shard.set_actor_location(unreal.Vector(sx, sy, sz), False, False)
                shard.set_actor_rotation(unreal.Rotator(roll=st * 340.0, pitch=st * 260.0, yaw=st * 210.0), False)
            else:
                set_hidden(shard, True)

        tele_center = ARENA_CENTER + unreal.Vector(-10.0, -10.0, 8.0)
        tele_radius = 460.0
        if 8.65 <= t <= 10.18:
            tu = clamp((t - 8.65) / (10.18 - 8.65), 0.0, 1.0)
            for i, seg in enumerate(self.telegraph_ring_segs):
                set_hidden(seg, False)
                ang = (i / 24.0) * math.tau
                px = tele_center.x + math.cos(ang) * tele_radius
                py = tele_center.y + math.sin(ang) * tele_radius
                seg.set_actor_location(unreal.Vector(px, py, 8.0), False, False)
                seg.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=math.degrees(ang) + 90.0), False)
                pulse = 1.0 + 0.25 * math.sin(t * 28.0)
                seg.set_actor_scale3d(unreal.Vector(1.22, 0.22 * pulse, 0.09))

            set_hidden(self.telegraph_fill, False)
            self.telegraph_fill.set_actor_location(unreal.Vector(tele_center.x, tele_center.y, 4.0), False, False)
            fill_s = max(0.2, (tele_radius * 2.0 / 100.0) * tu)
            self.telegraph_fill.set_actor_scale3d(unreal.Vector(fill_s, fill_s, 0.03))
            bs = 1.4 + 0.9 * abs(math.sin(t * 26.0))
            self.telegraph_beacon.update(True, boss_pos + unreal.Vector(0.0, 0.0, 265.0), bs, t * 140.0)
        else:
            for seg in self.telegraph_ring_segs:
                set_hidden(seg, True)
            set_hidden(self.telegraph_fill, True)
            self.telegraph_beacon.update(False, ARENA_CENTER, 0.0, 0.0)

        if 10.18 <= t <= 10.95:
            su = clamp((t - 10.18) / (10.95 - 10.18), 0.0, 1.0)
            rad = lerp(110.0, tele_radius + 30.0, smoothstep(0.0, 0.72, su))
            h_scl = max(0.06, (1.0 - su) * 1.15)
            for i, sw in enumerate(self.shockwave_segs):
                set_hidden(sw, False)
                ang = (i / 16.0) * math.tau + su * 0.22
                sw.set_actor_location(
                    unreal.Vector(tele_center.x + math.cos(ang) * rad, tele_center.y + math.sin(ang) * rad, 34.0 * h_scl),
                    False,
                    False,
                )
                sw.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=math.degrees(ang) + 90.0), False)
                sw.set_actor_scale3d(unreal.Vector(1.85, 0.28, 0.72 * h_scl))
            burst_s = (1.0 - su / 0.42) * 3.8 if su <= 0.42 else 0.0
            self.impact_burst.update(su <= 0.42, unreal.Vector(tele_center.x, tele_center.y, 78.0), burst_s, su * 190.0)
        else:
            for sw in self.shockwave_segs:
                set_hidden(sw, True)
            self.impact_burst.update(False, ARENA_CENTER, 0.0, 0.0)

        drone_positions = []
        for idx, drone in enumerate(self.escort_drones):
            base_ang = self.escort_base_angles[idx]
            if idx == 0 and t >= 6.20:
                dt_die = t - 6.20
                if dt_die < 0.70:
                    dpos = drone.get_actor_location()
                    drone.set_actor_location(unreal.Vector(dpos.x + 22.0, dpos.y + 14.0, max(20.0, 92.0 - dt_die * 110.0)), False, False)
                    drone.set_actor_rotation(unreal.Rotator(roll=dt_die * 180.0, pitch=dt_die * 120.0, yaw=0.0), False)
                else:
                    set_hidden(drone, True)
                drone_positions.append(None)
                continue
            if idx == 1 and t >= 7.45:
                dt_die = t - 7.45
                if dt_die < 0.70:
                    dpos = drone.get_actor_location()
                    drone.set_actor_location(unreal.Vector(dpos.x - 18.0, dpos.y + 22.0, max(20.0, 92.0 - dt_die * 110.0)), False, False)
                    drone.set_actor_rotation(unreal.Rotator(roll=-dt_die * 180.0, pitch=dt_die * 140.0, yaw=0.0), False)
                else:
                    set_hidden(drone, True)
                drone_positions.append(None)
                continue

            set_hidden(drone, False)
            is_attacker = (idx < 4)
            orbit_speed = 0.44 if is_attacker else -0.28
            ang = base_ang + t * orbit_speed
            if t < 4.0:
                rad = lerp(620.0, 345.0 if is_attacker else 530.0, smoothstep(0.5, 3.8, t))
                center = hero_pos
            elif t < 14.5:
                rad = 365.0 if is_attacker else 575.0
                center = v_lerp(hero_pos, ARENA_CENTER, 0.55)
            else:
                rad = lerp(540.0, 390.0, smoothstep(14.5, 19.0, t)) if is_attacker else 610.0
                center = v_lerp(hero_pos, ARENA_CENTER, 0.35)

            dx = center.x + math.cos(ang) * rad
            dy = center.y + math.sin(ang) * rad
            if math.hypot(dx - boss_pos.x, dy - boss_pos.y) < 305.0:
                ang_b = math.atan2(dy - boss_pos.y, dx - boss_pos.x)
                dx = boss_pos.x + math.cos(ang_b) * 315.0
                dy = boss_pos.y + math.sin(ang_b) * 315.0
            drone_positions.append([dx, dy])

        for _ in range(3):
            for i in range(len(drone_positions)):
                if drone_positions[i] is None:
                    continue
                for j in range(i + 1, len(drone_positions)):
                    if drone_positions[j] is None:
                        continue
                    ddx = drone_positions[j][0] - drone_positions[i][0]
                    ddy = drone_positions[j][1] - drone_positions[i][1]
                    dist = math.hypot(ddx, ddy)
                    if 1e-3 < dist < 205.0:
                        push = (205.0 - dist) * 0.5
                        nx, ny = ddx / dist, ddy / dist
                        drone_positions[i][0] -= nx * push
                        drone_positions[i][1] -= ny * push
                        drone_positions[j][0] += nx * push
                        drone_positions[j][1] += ny * push

        for idx, drone in enumerate(self.escort_drones):
            if drone_positions[idx] is not None:
                dpos = unreal.Vector(drone_positions[idx][0], drone_positions[idx][1], 92.0)
                drone.set_actor_location(dpos, False, False)
                drone.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw_to(dpos, hero_pos)), False)

        slash_windows = [
            (5.45, 5.78, 1.0),
            (6.02, 6.38, -1.0),
            (11.35, 11.68, 1.0),
            (11.95, 12.28, -1.0),
            (12.48, 12.90, 1.35),
            (17.70, 18.22, 1.25),
        ]
        active_slash = None
        for t0, t1, direction in slash_windows:
            if t0 <= t <= t1:
                active_slash = ((t - t0) / (t1 - t0), direction)
                break

        for i, blade in enumerate(self.slash_blades):
            if active_slash is not None:
                su, sdir = active_slash
                set_hidden(blade, False)
                sweep = lerp(-72.0, 72.0, su) * (1.0 if sdir >= 0 else -1.0)
                ang_deg = hero_yaw + sweep - i * 11.0 * (1.0 if sdir >= 0 else -1.0)
                ang_rad = math.radians(ang_deg)
                rad_b = (155.0 + i * 13.0) * abs(sdir)
                bx = hero_pos.x + math.cos(ang_rad) * rad_b
                by = hero_pos.y + math.sin(ang_rad) * rad_b
                bz = hero_pos.z + 24.0 + (i - 2) * 3.0
                blade.set_actor_location(unreal.Vector(bx, by, bz), False, False)
                blade.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=ang_deg + 90.0), False)
                fade = math.sin(su * math.pi) * (1.0 - i * 0.14)
                blade.set_actor_scale3d(unreal.Vector(1.60 * abs(sdir), 0.19 * fade, 0.10))
            else:
                set_hidden(blade, True)

        d1_loc = self.escort_drones[1].get_actor_location() if len(self.escort_drones) > 1 else boss_pos
        bolt_specs = [
            (6.55, 7.25, d1_loc),
            (6.80, 7.45, d1_loc),
            (7.15, 7.85, boss_pos),
            (7.40, 8.10, boss_pos),
            (7.70, 8.38, boss_pos),
            (11.10, 11.65, boss_pos),
            (11.50, 12.05, boss_pos),
            (12.10, 12.65, boss_pos),
            (16.45, 17.15, boss_pos),
            (16.85, 17.55, boss_pos),
        ]
        for idx, p in enumerate(self.projectiles):
            t0, t1, target_pt = bolt_specs[idx]
            if t0 <= t <= t1:
                u = (t - t0) / (t1 - t0)
                set_hidden(p, False)
                start_pt = hero_pos + unreal.Vector(0.0, 0.0, 28.0)
                end_pt = unreal.Vector(target_pt.x, target_pt.y, 125.0)
                bp = v_lerp(start_pt, end_pt, u)
                bp.z += math.sin(u * math.pi) * 58.0
                p.set_actor_location(bp, False, False)
                p.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=(0.5 - u) * 18.0, yaw=yaw_to(start_pt, end_pt)), False)
                p.set_actor_scale3d(unreal.Vector(1.5, 1.5, 1.5))
            else:
                set_hidden(p, True)

        d0_loc = self.escort_drones[0].get_actor_location() if len(self.escort_drones) > 0 else hero_pos
        flash_events = [
            (6.18, 6.48, d0_loc + unreal.Vector(0.0, 0.0, 35.0), 2.3),
            (7.42, 7.72, d1_loc + unreal.Vector(0.0, 0.0, 35.0), 2.4),
            (12.55, 13.02, boss_pos + unreal.Vector(-70.0, -70.0, 45.0), 3.6),
            (17.90, 18.24, boss_pos + unreal.Vector(-75.0, -75.0, 35.0), 2.6),
        ]
        for i, burst in enumerate(self.hit_bursts):
            t0, t1, loc, max_s = flash_events[i]
            if t0 <= t <= t1:
                u = (t - t0) / (t1 - t0)
                burst.update(True, loc, math.sin(u * math.pi) * max_s, u * 135.0 + i * 30.0)
            else:
                burst.update(False, ARENA_CENTER, 0.0, 0.0)

        hazard_on = (14.50 <= t <= 18.80)
        set_hidden(self.hazard_slab, not hazard_on)
        if hazard_on:
            hu = smoothstep(14.50, 15.10, t) * (1.0 - smoothstep(18.10, 18.80, t))
            sc = 14.0 * max(0.1, hu)
            self.hazard_slab.set_actor_location(
                ARENA_CENTER + unreal.Vector(math.sin(t * 1.2) * 20.0, math.cos(t * 1.1) * 20.0, 34.0),
                False,
                False,
            )
            self.hazard_slab.set_actor_scale3d(unreal.Vector(sc, sc, 0.04))

        boss_weight = lerp(0.18, 0.42, smoothstep(1.5, 4.2, t))
        desired_focus = v_lerp(hero_pos, boss_pos, boss_weight)
        desired_focus.z = 95.0

        if PREVIEW_ONLY:
            self.cam_focus = desired_focus
        else:
            alpha = 1.0 - math.exp(-12.0 * dt)
            self.cam_focus = v_lerp(self.cam_focus, desired_focus, alpha)
            dx = self.cam_focus.x - desired_focus.x
            dy = self.cam_focus.y - desired_focus.y
            d_lag = math.hypot(dx, dy)
            if d_lag > 120.0:
                scale_back = 120.0 / d_lag
                self.cam_focus.x = desired_focus.x + dx * scale_back
                self.cam_focus.y = desired_focus.y + dy * scale_back

        shake = unreal.Vector(0.0, 0.0, 0.0)
        if 10.18 <= t <= 10.65:
            amp = 7.8 * (1.0 - (t - 10.18) / 0.47)
            shake = unreal.Vector(math.sin(t * 95.0) * amp, math.cos(t * 112.0) * amp, math.sin(t * 78.0) * amp * 0.5)
        elif 12.60 <= t <= 13.05:
            amp = 6.5 * (1.0 - (t - 12.60) / 0.45)
            shake = unreal.Vector(math.sin(t * 88.0) * amp, math.cos(t * 104.0) * amp, 0.0)

        target = self.cam_focus + unreal.Vector(-71.0, -71.0, 0.0) + shake
        cam_loc = unreal.Vector(
            target.x - CAMERA_HORIZ * math.cos(YAW_RAD),
            target.y - CAMERA_HORIZ * math.sin(YAW_RAD),
            target.z + CAMERA_HEIGHT,
        )
        if self.cam:
            self.cam.set_actor_location(cam_loc, False, False)
            self.cam.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=-52.0, yaw=45.0), False)

    def on_tick(self, delta_seconds):
        try:
            if self.list_idx >= len(self.frame_list):
                unreal.log(f"[Proto_00 Demo] ALL {len(self.frame_list)} FRAMES CAPTURED SUCCESSFULLY -> {OUT_DIR}")
                self.finish()
                return

            frame_idx = self.frame_list[self.list_idx]
            t = frame_idx / float(FPS)

            if self.phase == "SETUP_FRAME":
                self.update_scene_for_time(t, 1.0 / float(FPS))
                self.settle_ticks = 0
                self.phase = "WAIT_SETTLE"
            elif self.phase == "WAIT_SETTLE":
                self.settle_ticks += 1
                needed = 8 if self.list_idx == 0 else 1
                if self.settle_ticks >= needed:
                    self.current_shot_path = os.path.abspath(os.path.join(OUT_DIR, f"frame_{frame_idx:04d}.png"))
                    if os.path.exists(self.current_shot_path):
                        os.remove(self.current_shot_path)
                    unreal.AutomationLibrary.take_high_res_screenshot(WIDTH, HEIGHT, self.current_shot_path, self.cam, delay=0.0)
                    self.wait_ticks = 0
                    self.phase = "WAIT_FILE"
            elif self.phase == "WAIT_FILE":
                self.wait_ticks += 1
                if os.path.exists(self.current_shot_path) and os.path.getsize(self.current_shot_path) > 10000:
                    if (self.list_idx + 1) % 48 == 0 or PREVIEW_ONLY or self.list_idx == 0:
                        unreal.log(f"[Proto_00 Demo] Captured {self.list_idx + 1}/{len(self.frame_list)} (frame={frame_idx:04d}, t={t:5.2f}s)")
                    self.list_idx += 1
                    self.phase = "SETUP_FRAME"
                elif self.wait_ticks > 600:
                    unreal.log_error(f"[Proto_00 Demo] Timeout waiting for {self.current_shot_path}")
                    self.finish()
        except Exception:
            unreal.log_error("[Proto_00 Demo] Exception in on_tick:\n" + traceback.format_exc())
            self.finish()

    def finish(self):
        if self.tick_handle is not None:
            unreal.unregister_slate_post_tick_callback(self.tick_handle)
            self.tick_handle = None
        unreal.EditorPythonScripting.set_keep_python_script_alive(False)
        unreal.SystemLibrary.quit_editor()

    def start(self):
        unreal.EditorPythonScripting.set_keep_python_script_alive(True)
        self.setup_scene()
        self.tick_handle = unreal.register_slate_post_tick_callback(self.on_tick)


if __name__ == "__main__":
    try:
        CHOREO = DemoChoreographer()
        CHOREO.start()
    except Exception:
        unreal.log_error("[Proto_00 Demo] Fatal startup exception:\n" + traceback.format_exc())
        unreal.EditorPythonScripting.set_keep_python_script_alive(False)
        unreal.SystemLibrary.quit_editor()
