"""
Proto_00 (alpha_00) — Genuine Live-Play 20.0s RPG Story Demo Recorder (ZERO Post-Processing).

Flow (100% live UE 5.9 + real Windows SendInput OS keys, unobstructed camera framing):
  1. 0.0s-1.8s: Act I Banner, Radio Comms, Vauban Quest Marker (!) & Overhead Speech Bark
  2. 1.8s-5.4s: [E] Talk to Emile Vauban -> Smooth Two-Shot Camera Zoom -> Pick [1] [LOGIC] Stance -> Pullback
  3. 5.4s-9.2s: Live WASD walk to 3D Clue EV-02 (4230, 4720) -> [E] Collect EV-02 (Beacon turns Cyan, Clues 1/5!)
  4. 9.2s-15.6s: Walk to Belari Witness Tar-Sem (4180, 4920) -> [E] RPG Dialogue Zoom ->
                 Pick UNLOCKED [2] [EVIDENCE: EV-02] -> Live Rebuttal (MOOD: ANXIOUS -> GRATEFUL)! -> Pullback
  5. 15.6s-20.0s: Walk toward Clamp-07 center/Kyle Ren -> Trigger Radio Comms -> [TAB] Case Notebook (EV-02 VERIFIED)!
"""

import ctypes
from ctypes import wintypes
import json
import math
import pathlib
import subprocess
import sys
import time
import imageio_ffmpeg

ROOT = pathlib.Path(__file__).resolve().parent.parent
UPROJECT = ROOT / "Proto_00.uproject"
STATE_JSON = ROOT / "Saved" / "LiveBotState.json"
OUT_SAVED = ROOT / "Saved" / "Video" / "Proto_00_Alpha00_RPG_Story_20s.mp4"
OUT_DOCS = ROOT / "docs" / "media" / "Proto_00_Alpha00_RPG_Story_20s.mp4"
UE_EDITOR_EXE = pathlib.Path(r"C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe")

DURATION_SEC = 20.0
RES_W = 1600
RES_H = 900

# Live world coordinates from scripts/ue5_morgue_mission_setup.py (L_Morgue_Dock07)
TARGET_EV02 = (4230.0, 4720.0)
TARGET_TARSEM = (4180.0, 4920.0)
TARGET_CENTER = (4620.0, 4620.0)

user32 = ctypes.windll.user32
try:
    ctypes.windll.shcore.SetProcessDpiAwareness(2)
except Exception:
    try:
        user32.SetProcessDPIAware()
    except Exception:
        pass

INPUT_MOUSE = 0
INPUT_KEYBOARD = 1
KEYEVENTF_SCANCODE = 0x0008
KEYEVENTF_KEYUP = 0x0002
MOUSEEVENTF_LEFTDOWN = 0x0002
MOUSEEVENTF_LEFTUP = 0x0004

VK_W = 0x57
VK_A = 0x41
VK_S = 0x53
VK_D = 0x44
VK_E = 0x45
VK_1 = 0x31
VK_2 = 0x32
VK_SPACE = 0x20
VK_TAB = 0x09

ULONG_PTR = ctypes.c_ulonglong if ctypes.sizeof(ctypes.c_void_p) == 8 else ctypes.c_ulong


class MOUSEINPUT(ctypes.Structure):
    _fields_ = [
        ("dx", wintypes.LONG),
        ("dy", wintypes.LONG),
        ("mouseData", wintypes.DWORD),
        ("dwFlags", wintypes.DWORD),
        ("time", wintypes.DWORD),
        ("dwExtraInfo", ULONG_PTR),
    ]


class KEYBDINPUT(ctypes.Structure):
    _fields_ = [
        ("wVk", wintypes.WORD),
        ("wScan", wintypes.WORD),
        ("dwFlags", wintypes.DWORD),
        ("time", wintypes.DWORD),
        ("dwExtraInfo", ULONG_PTR),
    ]


class HARDWAREINPUT(ctypes.Structure):
    _fields_ = [
        ("uMsg", wintypes.DWORD),
        ("wParamL", wintypes.WORD),
        ("wParamH", wintypes.WORD),
    ]


class INPUT_UNION(ctypes.Union):
    _fields_ = [("mi", MOUSEINPUT), ("ki", KEYBDINPUT), ("hi", HARDWAREINPUT)]


class INPUT(ctypes.Structure):
    _fields_ = [("type", wintypes.DWORD), ("union", INPUT_UNION)]


def send_key(vk: int, down: bool):
    scan = user32.MapVirtualKeyW(vk, 0)
    flags = KEYEVENTF_SCANCODE | (0 if down else KEYEVENTF_KEYUP)
    inp = INPUT(type=INPUT_KEYBOARD, union=INPUT_UNION(ki=KEYBDINPUT(wVk=0, wScan=scan, dwFlags=flags, time=0, dwExtraInfo=0)))
    user32.SendInput(1, ctypes.byref(inp), ctypes.sizeof(INPUT))


def find_game_window(target_pid: int):
    found = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def enum_cb(hwnd, lparam):
        if not user32.IsWindowVisible(hwnd):
            return True
        pid = wintypes.DWORD(0)
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
        if pid.value == target_pid:
            buf = ctypes.create_unicode_buffer(256)
            user32.GetWindowTextW(hwnd, buf, 256)
            rect = wintypes.RECT()
            user32.GetClientRect(hwnd, ctypes.byref(rect))
            if rect.right >= 800 and rect.bottom >= 500:
                found.append((hwnd, buf.value, rect.right, rect.bottom))
        return True

    user32.EnumWindows(enum_cb, 0)
    return found[0] if found else None


def get_client_screen_rect(hwnd):
    rect = wintypes.RECT()
    user32.GetClientRect(hwnd, ctypes.byref(rect))
    pt = wintypes.POINT(0, 0)
    user32.ClientToScreen(hwnd, ctypes.byref(pt))
    return pt.x, pt.y, rect.right, rect.bottom


def read_live_state():
    if not STATE_JSON.exists():
        return None
    try:
        return json.loads(STATE_JSON.read_text(encoding="utf-8"))
    except Exception:
        return None


def world_vec_to_wasd(dx: float, dy: float):
    """Projects world 2D vector onto Proto_00's fixed Yaw=45 deg isometric axes (W=(+c,+c), D=(-c,+c))."""
    c = 0.70710678
    up = dx * c + dy * c
    right = -dx * c + dy * c
    norm = math.hypot(up, right)
    if norm < 1e-3:
        return set()
    up /= norm
    right /= norm
    keys = set()
    if up > 0.30:
        keys.add(VK_W)
    elif up < -0.30:
        keys.add(VK_S)
    if right > 0.30:
        keys.add(VK_D)
    elif right < -0.30:
        keys.add(VK_A)
    return keys


class RPGStoryLivePlayer:
    def __init__(self, cx: int = 0, cy: int = 0, cw: int = 1600, ch: int = 900):
        self.cx = cx
        self.cy = cy
        self.cw = cw
        self.ch = ch
        self.held_keys = set()
        self.stage = "INTRO_WAIT"
        self.stage_enter_t = 0.0
        self.actions_log = []
        self.hover_moved = False

    def click_lmb(self):
        inp_dn = INPUT(type=INPUT_MOUSE, union=INPUT_UNION(mi=MOUSEINPUT(dx=0, dy=0, mouseData=0, dwFlags=MOUSEEVENTF_LEFTDOWN, time=0, dwExtraInfo=0)))
        inp_up = INPUT(type=INPUT_MOUSE, union=INPUT_UNION(mi=MOUSEINPUT(dx=0, dy=0, mouseData=0, dwFlags=MOUSEEVENTF_LEFTUP, time=0, dwExtraInfo=0)))
        user32.SendInput(1, ctypes.byref(inp_dn), ctypes.sizeof(INPUT))
        time.sleep(0.03)
        user32.SendInput(1, ctypes.byref(inp_up), ctypes.sizeof(INPUT))

    def set_stage(self, new_stage: str, t: float, note: str = ""):
        self.stage = new_stage
        self.stage_enter_t = t
        entry = f"{t:5.2f}s -> {new_stage}" + (f" ({note})" if note else "")
        self.actions_log.append(entry)
        print(f"[RPGDemo] {entry}")

    def set_held_wasd(self, desired: set):
        for k in (VK_W, VK_A, VK_S, VK_D):
            if k in desired and k not in self.held_keys:
                send_key(k, True)
                self.held_keys.add(k)
            elif k not in desired and k in self.held_keys:
                send_key(k, False)
                self.held_keys.remove(k)

    def release_all(self):
        for k in list(self.held_keys):
            send_key(k, False)
        self.held_keys.clear()

    def tap(self, vk: int, hold: float = 0.07):
        send_key(vk, True)
        time.sleep(hold)
        send_key(vk, False)

    def steer_toward(self, px: float, py: float, target_xy, stop_dist: float) -> bool:
        dx = target_xy[0] - px
        dy = target_xy[1] - py
        dist = math.hypot(dx, dy)
        if dist <= stop_dist:
            self.set_held_wasd(set())
            return True
        self.set_held_wasd(world_vec_to_wasd(dx, dy))
        return False

    def step(self, state: dict, elapsed: float):
        if not state:
            return
        px = float(state.get("px", 4420.0))
        py = float(state.get("py", 4420.0))
        dt_stage = elapsed - self.stage_enter_t

        if self.stage == "INTRO_WAIT":
            if elapsed >= 1.85:
                self.tap(VK_E)
                self.set_stage("VAUBAN_DIALOGUE_OPEN", elapsed, f"pos={px:.0f},{py:.0f}")

        elif self.stage == "VAUBAN_DIALOGUE_OPEN":
            if dt_stage >= 2.05:
                self.tap(VK_1)  # Pick [1] [LOGIC] Stance
                self.set_stage("VAUBAN_LOGIC_RESPONSE", elapsed)

        elif self.stage == "VAUBAN_LOGIC_RESPONSE":
            # Use E (or ESC) to close dialogue cleanly without ever triggering Spacebar DodgeRoll!
            if dt_stage >= 1.65:
                self.tap(VK_E)  # Complete typewriter if still typing (or close if finished)
                time.sleep(0.18)
                self.tap(0x1B)  # VK_ESCAPE guarantees clean dialogue exit (idempotent no-op if already closed)
                self.set_stage("WALK_TO_EV02", elapsed, f"pos={px:.0f},{py:.0f}")

        elif self.stage == "WALK_TO_EV02":
            # Stop right on top of EV-02 (<= 78 cm) so EV-02 is guaranteed closer than Tar-Sem!
            if self.steer_toward(px, py, TARGET_EV02, 78.0) or dt_stage >= 3.2:
                self.set_held_wasd(set())
                time.sleep(0.18)
                self.tap(VK_E)  # Collect 3D Clue EV-02!
                self.set_stage("INSPECT_EV02_HOLD", elapsed, f"pos={px:.0f},{py:.0f}")

        elif self.stage == "INSPECT_EV02_HOLD":
            # Hold 2.3s to showcase Mode 3 Forensic Close-Up Camera + Live Human vs Belari Biomechanical Diagram, then close with E!
            if dt_stage >= 2.30:
                self.tap(VK_E)
                time.sleep(0.15)
                self.set_stage("WALK_TO_TARSEM", elapsed)

        elif self.stage == "WALK_TO_TARSEM":
            # Walk up to Belari Worker Tar-Sem in unobstructed wide-open bay
            if self.steer_toward(px, py, TARGET_TARSEM, 125.0) or dt_stage >= 2.2:
                self.set_held_wasd(set())
                time.sleep(0.20)
                self.tap(VK_E)  # Talk to Tar-Sem -> Two-shot camera zoom!
                self.set_stage("TARSEM_OPEN", elapsed, f"pos={px:.0f},{py:.0f}")

        elif self.stage == "TARSEM_OPEN":
            # Move real OS mouse cursor over Choice [2] ([증거: EV-02]) to show Ligne Claire hover ▶, then LEFT-CLICK it!
            if not self.hover_moved and dt_stage >= 1.15:
                self.hover_moved = True
                # Choice 2 sits inside bottom dialogue panel (PanelH = 198 + 3*35 = 303, Choice 2 Y = H - 18 - 12 - 2*35 + 14)
                mx = self.cx + int(self.cw * 0.52)
                my = self.cy + self.ch - 82
                user32.SetCursorPos(mx, my)
            if dt_stage >= 2.25:
                self.click_lmb()
                self.set_stage("TARSEM_EVIDENCE_REBUTTAL", elapsed, "mouse-clicked EV-02")

        elif self.stage == "TARSEM_EVIDENCE_REBUTTAL":
            # Let Tar-Sem's GRATEFUL response play out cleanly, then close with E + ESC
            if dt_stage >= 2.25:
                self.tap(VK_E)
                time.sleep(0.18)
                self.tap(0x1B)  # VK_ESCAPE guarantees clean exit without triggering DodgeRoll
                self.set_stage("WALK_TO_CENTER", elapsed)

        elif self.stage == "WALK_TO_CENTER":
            # Walk smoothly back toward Clamp-07 center (camera pulls back + triggers Radio Comms!)
            self.steer_toward(px, py, TARGET_CENTER, 120.0)
            if elapsed >= 17.35:
                self.set_held_wasd(set())
                self.tap(VK_TAB)  # Showcase Case Notebook with [VERIFIED] EV-02!
                self.set_stage("NOTEBOOK_SHOWCASE", elapsed)

        elif self.stage == "NOTEBOOK_SHOWCASE":
            if elapsed >= 19.35:
                self.tap(VK_TAB)
                self.set_stage("FINALE", elapsed)


def main() -> int:
    if not UE_EDITOR_EXE.exists():
        print(f"[FAIL] UE 5.9 Editor not found at {UE_EDITOR_EXE}")
        return 1

    if STATE_JSON.exists():
        STATE_JSON.unlink()

    OUT_SAVED.parent.mkdir(parents=True, exist_ok=True)
    OUT_DOCS.parent.mkdir(parents=True, exist_ok=True)

    ue_cmd = [
        str(UE_EDITOR_EXE),
        str(UPROJECT),
        "/Game/Maps/L_Morgue_Dock07?listen",
        "-game",
        "-windowed",
        f"-ResX={RES_W}",
        f"-ResY={RES_H}",
        "-WinX=80",
        "-WinY=40",
        "-NoVSync",
        "-nosplash",
        "-ProtoBotTelemetry",
    ]
    print("[RPGDemo] Launching REAL UE 5.9 Listen Server on /Game/Maps/L_Morgue_Dock07...")
    ue_proc = subprocess.Popen(ue_cmd)
    ffmpeg_proc = None
    player = None

    try:
        t_wait = time.time()
        hwnd = None
        while time.time() - t_wait < 60.0:
            if ue_proc.poll() is not None:
                print(f"[FAIL] UE 5.9 exited prematurely with code {ue_proc.returncode}")
                return 1
            win = find_game_window(ue_proc.pid)
            st = read_live_state()
            if win and st and float(st.get("t", 0.0)) > 0.15:
                hwnd = win[0]
                print(f"[RPGDemo] Live game ready! Window='{win[1]}' ({win[2]}x{win[3]}), t={st['t']:.2f}s")
                break
            time.sleep(0.10)

        if not hwnd:
            print("[FAIL] Timed out waiting for UE 5.9 live game window")
            return 1

        user32.ShowWindow(hwnd, 9)
        user32.SetForegroundWindow(hwnd)
        time.sleep(0.25)

        cx, cy, cw, ch = get_client_screen_rect(hwnd)
        cw_even = cw - (cw % 2)
        ch_even = ch - (ch % 2)
        # Click once inside game viewport so UE5 EnhancedInput receives continuous WASD holds cleanly
        user32.SetCursorPos(cx + cw_even // 2, cy + ch_even // 2)
        inp_dn = INPUT(type=INPUT_MOUSE, union=INPUT_UNION(mi=MOUSEINPUT(dx=0, dy=0, mouseData=0, dwFlags=0x0002, time=0, dwExtraInfo=0)))
        inp_up = INPUT(type=INPUT_MOUSE, union=INPUT_UNION(mi=MOUSEINPUT(dx=0, dy=0, mouseData=0, dwFlags=0x0004, time=0, dwExtraInfo=0)))
        user32.SendInput(1, ctypes.byref(inp_dn), ctypes.sizeof(INPUT))
        time.sleep(0.03)
        user32.SendInput(1, ctypes.byref(inp_up), ctypes.sizeof(INPUT))
        time.sleep(0.25)

        ffmpeg_exe = imageio_ffmpeg.get_ffmpeg_exe()
        ff_cmd = [
            ffmpeg_exe,
            "-y",
            "-f", "gdigrab",
            "-framerate", "30",
            "-offset_x", str(cx),
            "-offset_y", str(cy),
            "-video_size", f"{cw_even}x{ch_even}",
            "-draw_mouse", "1",
            "-i", "desktop",
            "-t", f"{DURATION_SEC:.2f}",
            "-c:v", "libx264",
            "-preset", "veryfast",
            "-crf", "18",
            "-pix_fmt", "yuv420p",
            "-movflags", "+faststart",
            str(OUT_SAVED),
        ]
        print(f"[RPGDemo] Recording 20.0s LIVE gdigrab ({cw_even}x{ch_even} @ 30fps, ZERO post-processing)...")
        ffmpeg_proc = subprocess.Popen(ff_cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)

        player = RPGStoryLivePlayer(cx, cy, cw_even, ch_even)
        rec_start = time.time()
        while ffmpeg_proc.poll() is None:
            elapsed = time.time() - rec_start
            if elapsed > DURATION_SEC + 6.0:
                break
            st = read_live_state()
            player.step(st, elapsed)
            time.sleep(0.033)

        player.release_all()
        ff_out, ff_err = ffmpeg_proc.communicate(timeout=15)
        if ffmpeg_proc.returncode != 0:
            print(f"[FAIL] FFmpeg exited with {ffmpeg_proc.returncode}\n{ff_err}")
            return ffmpeg_proc.returncode

        OUT_DOCS.write_bytes(OUT_SAVED.read_bytes())
        sz_mb = OUT_SAVED.stat().st_size / (1024 * 1024)
        print(f"[RPGDemo] SUCCESS! Recorded 20.0s live RPG story demo -> {OUT_DOCS} ({sz_mb:.2f} MB)")
        print("[RPGDemo] Timeline:", " | ".join(player.actions_log))
        return 0

    finally:
        if player is not None:
            player.release_all()
        if ffmpeg_proc is not None and ffmpeg_proc.poll() is None:
            ffmpeg_proc.terminate()
        if ue_proc.poll() is None:
            ue_proc.terminate()
            try:
                ue_proc.wait(timeout=8)
            except Exception:
                ue_proc.kill()


if __name__ == "__main__":
    sys.exit(main())
