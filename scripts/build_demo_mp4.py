"""
Proto_00 — 20-Second Demo Audio Synthesizer & FFmpeg OVA HUD Encoder.
Synthesizes synced 80s-90s SF Mecha OVA SFX (with -8 dB sidechain ducking during Boss Red-Flash)
and encodes the 480 UE 5.9 frames (1280x720 @ 24fps) into H.264/AAC MP4.

Usage:
  python scripts/build_demo_mp4.py
"""

import array
import math
import os
import pathlib
import random
import subprocess
import wave
import imageio_ffmpeg

ROOT = pathlib.Path(__file__).resolve().parent.parent
FRAMES_DIR = pathlib.Path(os.environ.get("PROTO_DEMO_FRAMES_DIR", str(ROOT / "Saved" / "DemoFrames")))
WAV_PATH = ROOT / "Saved" / "Video" / "proto00_demo_20s.wav"
OUT_MP4_SAVED = ROOT / "Saved" / "Video" / "Proto_00_Demo_20s.mp4"
OUT_MP4_DOCS = ROOT / "docs" / "media" / "Proto_00_Demo_20s.mp4"

SR = 44100
DURATION = 20.0
NUM_SAMPLES = int(SR * DURATION)


def clamp(v, lo, hi):
    return max(lo, min(hi, v))


def synthesize_audio(wav_path: pathlib.Path):
    wav_path.parent.mkdir(parents=True, exist_ok=True)
    rng = random.Random(1988)
    buf_l = [0.0] * NUM_SAMPLES
    buf_r = [0.0] * NUM_SAMPLES

    for i in range(NUM_SAMPLES):
        t = i / SR
        # ADR Sidechain Ducking: -8 dB (~0.398x) on background during Boss Red-Flash Telegraph
        duck = 0.398 if (8.65 <= t <= 10.22) else 1.0
        hum = (
            0.055 * math.sin(2.0 * math.pi * 55.0 * t)
            + 0.028 * math.sin(2.0 * math.pi * 110.0 * t + 0.4)
            + 0.014 * math.sin(2.0 * math.pi * 165.0 * t)
            + 0.010 * (rng.random() * 2.0 - 1.0)
        )
        beat_phase = (t * 4.0) % 1.0
        bass_env = math.exp(-beat_phase * 7.5)
        bass_freq = 73.42 if (int(t * 0.5) % 2 == 0) else 65.41
        bass = 0.075 * bass_env * math.sin(2.0 * math.pi * bass_freq * t + 0.7 * math.sin(2.0 * math.pi * bass_freq * 2.0 * t))
        v = (hum + bass) * duck
        buf_l[i] += v
        buf_r[i] += v

    def add_sfx(start_t, dur_t, fn, pan=0.0):
        i0 = max(0, int(start_t * SR))
        i1 = min(NUM_SAMPLES, int((start_t + dur_t) * SR))
        gl = math.sqrt(0.5 * (1.0 - pan))
        gr = math.sqrt(0.5 * (1.0 + pan))
        for idx in range(i0, i1):
            lt = (idx - i0) / SR
            s = fn(lt, dur_t)
            buf_l[idx] += s * gl
            buf_r[idx] += s * gr

    def thruster_fn(lt, dur):
        u = lt / dur
        env = math.sin(min(1.0, u / 0.15) * math.pi * 0.5) * math.exp(-u * 3.8)
        freq = 180.0 + 480.0 * (1.0 - u)
        return 0.28 * env * (0.55 * (rng.random() * 2.0 - 1.0) + 0.45 * math.sin(2.0 * math.pi * freq * lt))

    for t_dodge, pan in [(4.00, -0.25), (9.15, -0.35), (16.00, 0.15)]:
        add_sfx(t_dodge, 0.55, thruster_fn, pan)

    def beam_slash_fn(lt, dur):
        u = lt / dur
        env = math.sin(u * math.pi) * math.exp(-u * 1.4)
        f = 520.0 + 980.0 * math.sin(u * math.pi)
        mod = 2.2 * math.sin(2.0 * math.pi * 195.0 * lt)
        return 0.26 * env * (0.75 * math.sin(2.0 * math.pi * f * lt + mod) + 0.25 * (rng.random() * 2.0 - 1.0))

    for t_slash, pan in [(5.45, -0.1), (6.02, 0.1), (11.35, -0.15), (11.95, 0.15), (12.48, 0.0), (17.70, 0.0)]:
        add_sfx(t_slash, 0.34, beam_slash_fn, pan)

    def bolt_fn(lt, dur):
        u = lt / dur
        env = math.exp(-u * 6.5)
        f = 1650.0 * math.exp(-u * 2.6) + 240.0
        return 0.22 * env * math.sin(2.0 * math.pi * f * lt)

    for idx_b, t_bolt in enumerate([6.55, 6.80, 7.15, 7.40, 7.70, 11.10, 11.50, 12.10, 16.45, 16.85]):
        add_sfx(t_bolt, 0.19, bolt_fn, -0.2 + (idx_b % 3) * 0.2)

    def drone_boom_fn(lt, dur):
        u = lt / dur
        env = math.exp(-u * 5.2)
        f = 135.0 * math.exp(-u * 3.0) + 36.0
        return 0.34 * env * (0.65 * (rng.random() * 2.0 - 1.0) + 0.35 * math.sin(2.0 * math.pi * f * lt))

    add_sfx(6.20, 0.48, drone_boom_fn, 0.25)
    add_sfx(7.45, 0.48, drone_boom_fn, -0.20)

    def alarm_chirp_fn(lt, dur):
        u = lt / dur
        env = math.sin(min(1.0, u / 0.1) * math.pi * 0.5) * math.exp(-u * 2.5)
        f = 980.0 if (u < 0.5) else 1320.0
        return 0.32 * env * (0.8 * math.sin(2.0 * math.pi * f * lt) + 0.2 * math.sin(2.0 * math.pi * f * 2.0 * lt))

    for k in range(5):
        add_sfx(8.68 + k * 0.29, 0.16, alarm_chirp_fn, 0.0)

    def boss_slam_fn(lt, dur):
        u = lt / dur
        env = math.exp(-u * 3.2)
        f = 95.0 * math.exp(-u * 4.5) + 28.0
        crack = math.exp(-u * 16.0) * (rng.random() * 2.0 - 1.0)
        rumble = 0.45 * (rng.random() * 2.0 - 1.0) * math.exp(-u * 2.4)
        return 0.58 * (env * math.sin(2.0 * math.pi * f * lt) + 0.6 * crack + 0.4 * rumble)

    add_sfx(10.18, 1.05, boss_slam_fn, 0.0)

    def poise_break_fn(lt, dur):
        u = lt / dur
        env = math.exp(-u * 2.8)
        gong = (
            0.45 * math.sin(2.0 * math.pi * 220.0 * lt)
            + 0.30 * math.sin(2.0 * math.pi * 348.0 * lt)
            + 0.25 * math.sin(2.0 * math.pi * 512.0 * lt)
        )
        blast = 0.65 * math.exp(-u * 6.0) * (rng.random() * 2.0 - 1.0)
        return 0.50 * (env * gong + blast)

    add_sfx(12.60, 1.15, poise_break_fn, 0.0)

    pcm = array.array("h")
    for i in range(NUM_SAMPLES):
        t = i / SR
        fade = 1.0
        if t < 0.35:
            fade = t / 0.35
        elif t > DURATION - 0.85:
            fade = max(0.0, (DURATION - t) / 0.85)
        l = math.tanh(buf_l[i] * fade * 1.15) * 0.88
        r = math.tanh(buf_r[i] * fade * 1.15) * 0.88
        pcm.append(int(clamp(l * 32767.0, -32767, 32767)))
        pcm.append(int(clamp(r * 32767.0, -32767, 32767)))

    with wave.open(str(wav_path), "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(SR)
        wf.writeframes(pcm.tobytes())
    print(f"[Audio] Synthesized 20.00s stereo OVA SFX -> {wav_path}")


def encode_mp4():
    ffmpeg = imageio_ffmpeg.get_ffmpeg_exe()
    font = "C\\:/Windows/Fonts/consolab.ttf"

    def dt(text, x, y, size, color, enable=None):
        esc = text.replace("\\", "\\\\").replace(":", "\\:").replace("'", "\\'")
        part = f"drawtext=fontfile='{font}':expansion=none:text='{esc}':x={x}:y={y}:fontsize={size}:fontcolor={color}"
        if enable:
            part += f":enable='{enable}'"
        return part

    filters = [
        "drawbox=x=18:y=16:w=415:h=34:color=0x0b1118@0.72:t=fill",
        "drawbox=x=18:y=16:w=415:h=34:color=0x4cc9f0@0.65:t=1",
        dt("PROTO_00 // UE5.9 OPTION-B OVA // 52deg FOV45", 28, 25, 15, "0xd8f3ff"),
        "drawbox=x=456:y=16:w=368:h=52:color=0x0b1118@0.76:t=fill:enable='gte(t,3.0)'",
        "drawbox=x=456:y=16:w=368:h=52:color=0xe63946@0.75:t=1:enable='gte(t,3.0)'",
        dt("BOSS: MECHA WARDEN [450cm]", 468, 22, 13, "0xffd6d6", "between(t,3.0,12.69)"),
        dt("BOSS: MECHA WARDEN [PHASE 2 OVERDRIVE]", 468, 22, 13, "0xff6b6b", "gte(t,12.7)"),
        "drawbox=x=468:y=40:w=344:h=11:color=0x261419@0.9:t=fill:enable='gte(t,3.0)'",
        "drawbox=x=468:y=40:w=344:h=11:color=0xd90429@0.95:t=fill:enable='between(t,3.0,7.2)'",
        "drawbox=x=468:y=40:w=285:h=11:color=0xd90429@0.95:t=fill:enable='between(t,7.2,11.3)'",
        "drawbox=x=468:y=40:w=210:h=11:color=0xd90429@0.95:t=fill:enable='between(t,11.3,12.6)'",
        "drawbox=x=468:y=40:w=158:h=11:color=0xef233c@0.95:t=fill:enable='between(t,12.6,17.8)'",
        "drawbox=x=468:y=40:w=118:h=11:color=0xef233c@0.95:t=fill:enable='gte(t,17.8)'",
        "drawbox=x=468:y=55:w=344:h=6:color=0x1e1a12@0.9:t=fill:enable='gte(t,3.0)'",
        "drawbox=x=468:y=55:w=85:h=6:color=0xf4a261@0.95:t=fill:enable='between(t,7.2,11.3)'",
        "drawbox=x=468:y=55:w=255:h=6:color=0xf77f00@0.98:t=fill:enable='between(t,11.3,12.6)'",
        "drawbox=x=468:y=55:w=344:h=6:color=0xffbe0b@1.0:t=fill:enable='between(t,12.6,14.8)'",
        "drawbox=x=468:y=55:w=60:h=6:color=0xf4a261@0.85:t=fill:enable='gte(t,14.8)'",
        "drawbox=x=475:y=74:w=330:h=24:color=0x9d0208@0.86:t=fill:enable='between(t,8.65,10.18)'",
        dt("! UNBLOCKABLE RED-FLASH SLAM !", 502, 79, 15, "0xffffff", "between(t,8.65,10.18)"),
        "drawbox=x=475:y=74:w=330:h=24:color=0xc87d00@0.88:t=fill:enable='between(t,12.60,14.60)'",
        dt("HEAVY STUN! ARMOR SHATTERED", 504, 79, 15, "0xffffff", "between(t,12.60,14.60)"),
        "drawbox=x=848:y=16:w=414:h=34:color=0x0b1118@0.72:t=fill",
        "drawbox=x=848:y=16:w=414:h=34:color=0xffc300@0.70:t=1",
        dt("[P3] 16x16 A* SAFE-ISM HANGAR SECTOR", 862, 25, 15, "0xffe066", "lt(t,4.0)"),
        dt("[P1] ASYMMETRIC DODGE (4.6m / 52.9%)", 862, 25, 15, "0x72efdd", "between(t,4.0,5.35)"),
        dt("[P2] BEAM SLASH + 3D BOLTS + RVO AI", 862, 25, 15, "0x90e0ef", "between(t,5.35,8.65)"),
        dt("[P2] SSoT HITBOX TELEGRAPH + EVADE", 862, 25, 15, "0xff758f", "between(t,8.65,11.15)"),
        dt("[P2] 8-STAGE DMG + POISE HEAVY STUN", 862, 25, 15, "0xffd166", "between(t,11.15,14.5)"),
        dt("[P3] CLEAR RADIUS 300cm + 50 UNITS", 862, 25, 15, "0xff9f1c", "between(t,14.5,18.7)"),
        dt("PROTO_00 // PHASE 1-3 VERIFIED", 862, 25, 15, "0x80ffdb", "gte(t,18.7)"),
        "drawbox=x=190:y=642:w=900:h=62:color=0x0a1017@0.76:t=fill",
        "drawbox=x=190:y=642:w=900:h=62:color=0x4cc9f0@0.55:t=1",
        dt("UNIT: RX-00 [180cm 8.5-HEAD]", 210, 652, 14, "0xcaf0f8"),
        "drawbox=x=210:y=674:w=230:h=16:color=0x1b263b@0.95:t=fill",
        "drawbox=x=210:y=674:w=230:h=16:color=0x2ec4b6@0.95:t=fill",
        dt("HP 1000/1000", 265, 675, 13, "0x071018"),
        "drawbox=x=460:y=674:w=185:h=16:color=0x1b263b@0.95:t=fill",
        "drawbox=x=460:y=674:w=160:h=16:color=0x3a86ff@0.95:t=fill",
        dt("EN 182/200", 512, 675, 13, "0xffffff"),
        dt("STATE: EVADING [52.9% I-FRAME]", 670, 654, 14, "0x72efdd", "between(t,4.0,4.62)+between(t,9.15,9.75)+between(t,16.0,16.65)"),
        dt("STATE: COMBAT // GAS PREDICTED", 670, 654, 14, "0xadb5bd", "not(between(t,4.0,4.62)+between(t,9.15,9.75)+between(t,16.0,16.65))"),
        dt("[LMB] BEAM SLASH   [RMB] 3D BOLT   [SPACE] DODGE/SPRINT", 670, 677, 12, "0x90e0ef"),
        "fade=t=in:st=0:d=0.35",
        "fade=t=out:st=19.4:d=0.60",
    ]

    OUT_MP4_SAVED.parent.mkdir(parents=True, exist_ok=True)
    OUT_MP4_DOCS.parent.mkdir(parents=True, exist_ok=True)

    cmd = [
        ffmpeg,
        "-y",
        "-framerate", "24",
        "-i", str(FRAMES_DIR / "frame_%04d.png"),
        "-i", str(WAV_PATH),
        "-vf", ",".join(filters),
        "-c:v", "libx264",
        "-preset", "medium",
        "-crf", "18",
        "-pix_fmt", "yuv420p",
        "-c:a", "aac",
        "-b:a", "192k",
        "-shortest",
        "-movflags", "+faststart",
        str(OUT_MP4_SAVED),
    ]
    subprocess.run(cmd, check=True)
    OUT_MP4_DOCS.write_bytes(OUT_MP4_SAVED.read_bytes())
    print(f"[FFmpeg] SUCCESS -> {OUT_MP4_SAVED} & {OUT_MP4_DOCS}")


if __name__ == "__main__":
    synthesize_audio(WAV_PATH)
    encode_mp4()
