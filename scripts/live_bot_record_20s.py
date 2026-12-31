"""
Proto_00 — Live UE 5.9 Reactive OS-Input Bot & Real-Time Screen Recorder (20.0s, ZERO Post-Processing).

Guarantees:
  1. Launches the REAL UE 5.9 Listen Server game window (-game /Game/Maps/L_Phase3_HangarSector?listen -ProtoBotTelemetry).
  2. ZERO scripted actor choreography, ZERO actor teleporting, ZERO frame-by-frame capture.
  3. Reactive Bot reads live read-only HUD telemetry (Saved/LiveBotState.json) at 30 Hz and sends
     genuine Windows OS-level SendInput keyboard (WASD/Space/F1) and mouse (Cursor/LMB/RMB) events.
  4. FFmpeg records the live UE 5.9 game window in real time via gdigrab for 20.0 seconds with ZERO
     post-processing overlays — every pixel (world, VFX, HUD, telemetry) is rendered live by UE 5.9.
"""

import ctypes
from ctypes import wintypes
import json
import math
import os
import pathlib
import subprocess
import sys
import time
import imageio_ffmpeg

ROOT = pathlib.Path(__file__).resolve().parent.parent
UPROJECT = ROOT / "Proto_00.uproject"
STATE_JSON = ROOT / "Saved" / "LiveBotState.json"
OUT_SAVED = ROOT / "Saved" / "Video" / "Proto_00_LiveBot_20s.mp4"
OUT_DOCS = ROOT / "docs" / "media" / "Proto_00_Demo_20s.mp4"
UE_EDITOR_EXE = pathlib.Path(r"C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe")

DURATION_SEC = 20.0
RES_W = 1280
RES_H = 720

# ============================================================================
# Windows OS-Level SendInput Wrappers (Real Hardware Scan Codes for UE5 EnhancedInput)
# ============================================================================
user32 = ctypes.windll.user32

# Enable DPI awareness so GetClientRect / ClientToScreen / SetCursorPos match gdigrab pixel coordinates 1:1
try:
    ctypes.windll.shcore.SetProcessDpiAwareness(2)  # PROCESS_PER_MONITOR_DPI_AWARE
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
MOUSEEVENTF_RIGHTDOWN = 0x0008
MOUSEEVENTF_RIGHTUP = 0x0010

VK_W = 0x57
VK_A = 0x41
VK_S = 0x53
VK_D = 0x44
VK_SPACE = 0x20
VK_F1 = 0x70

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


def send_mouse_button(flag: int):
    inp = INPUT(type=INPUT_MOUSE, union=INPUT_UNION(mi=MOUSEINPUT(dx=0, dy=0, mouseData=0, dwFlags=flag, time=0, dwExtraInfo=0)))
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
            if rect.right >= 640 and rect.bottom >= 480:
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
    """
    Projects a desired world 2D movement vector (dx, dy) onto Proto_00's fixed 45 deg isometric camera axes:
      ScreenUp (W)    = (+cos45, +sin45)
      ScreenRight (D) = (-sin45, +cos45)  [UE left-handed Yaw=+45 deg Y axis]
    Wait: in UE FRotationMatrix(FRotator(0,45,0)):
      X_axis (ScreenUp/W)    = (cos45,  sin45) = (+0.707, +0.707)
      Y_axis (ScreenRight/D) = (-sin45, cos45) = (-0.707, +0.707)
    """
    c = 0.70710678
    up = dx * c + dy * c
    right = -dx * c + dy * c
    norm = math.hypot(up, right)
    if norm < 1e-3:
        return set()
    up /= norm
    right /= norm
    keys = set()
    if up > 0.32:
        keys.add(VK_W)
    elif up < -0.32:
        keys.add(VK_S)
    if right > 0.32:
        keys.add(VK_D)
    elif right < -0.32:
        keys.add(VK_A)
    return keys


class ReactiveInputBot:
    def __init__(self, client_x: int, client_y: int, client_w: int, client_h: int):
        self.cx = client_x
        self.cy = client_y
        self.cw = client_w
        self.ch = client_h
        self.held_keys = set()
        self.last_dodge_t = -5.0
        self.last_lmb_t = -5.0
        self.last_rmb_t = -5.0
        self.strafe_sign = 1.0
        self.last_strafe_flip_t = 0.0
        self.f1_opened = False
        self.f1_closed = False
        self.dodge_count = 0
        self.lmb_count = 0
        self.rmb_count = 0
        self.last_pos_check_t = 0.0
        self.last_pos_check_xy = None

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

    def aim_at_screen(self, sx: float, sy: float, vw: int, vh: int):
        scale_x = self.cw / max(1, vw)
        scale_y = self.ch / max(1, vh)
        tx = int(self.cx + max(40, min(self.cw - 40, sx * scale_x)))
        ty = int(self.cy + max(40, min(self.ch - 120, sy * scale_y)))
        user32.SetCursorPos(tx, ty)

    def tap_key(self, vk: int, hold_sec: float = 0.05):
        send_key(vk, True)
        time.sleep(hold_sec)
        send_key(vk, False)

    def click_lmb(self):
        send_mouse_button(MOUSEEVENTF_LEFTDOWN)
        time.sleep(0.025)
        send_mouse_button(MOUSEEVENTF_LEFTUP)
        self.lmb_count += 1

    def click_rmb(self):
        send_mouse_button(MOUSEEVENTF_RIGHTDOWN)
        time.sleep(0.025)
        send_mouse_button(MOUSEEVENTF_RIGHTUP)
        self.rmb_count += 1

    def step(self, state: dict, elapsed_sec: float):
        if not state:
            return

        # Never interfere during the live in-engine Boss Encounter Cutscene (0.0s..6.5s)
        if state.get("cutscene", False):
            self.set_held_wasd(set())
            return

        # Toggle real F1 UE 5.9 Telemetry Overlay live during combat between 14.0s and 18.0s
        if not self.f1_opened and elapsed_sec >= 14.0:
            self.f1_opened = True
            self.tap_key(VK_F1, 0.04)
        elif not self.f1_closed and elapsed_sec >= 18.0:
            self.f1_closed = True
            self.tap_key(VK_F1, 0.04)

        if state.get("dead", False):
            self.set_held_wasd(set())
            return

        px = float(state.get("px", 0.0))
        py = float(state.get("py", 0.0))
        vw = int(state.get("w", self.cw))
        vh = int(state.get("h", self.ch))
        dodging = bool(state.get("dodging", False))
        enemies = state.get("enemies", [])
        telegraphs = state.get("telegraphs", [])

        if elapsed_sec - self.last_strafe_flip_t > 3.2:
            self.strafe_sign *= -1.0
            self.last_strafe_flip_t = elapsed_sec

        # 1. REACTIVE EVASION: Escape active Boss Red-Flash Telegraph!
        urgent_tele = None
        for tele in telegraphs:
            if tele.get("inside", False) and float(tele.get("prog", 0.0)) >= 0.20:
                urgent_tele = tele
                break

        # Reactive stuck recovery: if blocked by small enemy wall for >0.7s, Dodge Roll THROUGH them (ECC_SmallEnemy=Overlap!)
        if self.last_pos_check_xy is None:
            self.last_pos_check_xy = (px, py)
            self.last_pos_check_t = elapsed_sec
        elif (elapsed_sec - self.last_pos_check_t) >= 0.75:
            moved = math.hypot(px - self.last_pos_check_xy[0], py - self.last_pos_check_xy[1])
            self.last_pos_check_xy = (px, py)
            self.last_pos_check_t = elapsed_sec
            if moved < 35.0 and not dodging and (elapsed_sec - self.last_dodge_t) >= 1.3:
                # Phase-roll back toward open Boss Arena center (4900, 4900)!
                self.set_held_wasd(world_vec_to_wasd(4900.0 - px, 4900.0 - py))
                self.last_dodge_t = elapsed_sec
                self.dodge_count += 1
                self.tap_key(VK_SPACE, 0.06)
                return

        if urgent_tele is not None:
            esc_dx = px - float(urgent_tele["x"])
            esc_dy = py - float(urgent_tele["y"])
            if math.hypot(esc_dx, esc_dy) < 10.0:
                esc_dx, esc_dy = 1.0, -1.0
            # Bias escape orthogonally inside the open 16x16 m Boss Super Tile rather than backing into a corridor
            if px < 4300.0:
                esc_dx = abs(esc_dx) + 250.0
            if py < 4300.0:
                esc_dy = abs(esc_dy) + 250.0
            self.set_held_wasd(world_vec_to_wasd(esc_dx, esc_dy))
            if not dodging and (elapsed_sec - self.last_dodge_t) >= 1.35:
                self.last_dodge_t = elapsed_sec
                self.dodge_count += 1
                self.tap_key(VK_SPACE, 0.06)
            return

        if not enemies:
            # Patrol toward Boss Super Tile center (4800, 4800) if no enemies visible
            self.set_held_wasd(world_vec_to_wasd(4800.0 - px, 4800.0 - py))
            return

        # 2. TARGET SELECTION: Prefer nearby live drone (<360cm) to clear swarm, otherwise focus Boss or nearest threat
        target = enemies[0]
        boss_entry = next((e for e in enemies if e.get("boss", False)), None)
        close_drone = next((e for e in enemies if not e.get("boss", False) and float(e["dist"]) < 360.0), None)
        if close_drone is not None:
            target = close_drone
        elif boss_entry is not None and float(boss_entry["dist"]) < 1100.0:
            target = boss_entry

        tx = float(target["x"])
        ty = float(target["y"])
        dist = float(target["dist"])
        is_boss = bool(target.get("boss", False))

        # Aim real OS cursor onto target's live projected screen position
        self.aim_at_screen(float(target["sx"]), float(target["sy"]), vw, vh)

        # Reactive close-quarters Dodge Roll when surrounded/pressured by enemy
        if dist < 165.0 and not is_boss and not dodging and (elapsed_sec - self.last_dodge_t) >= 2.6:
            # Dodge tangentially around threat!
            dx = tx - px
            dy = ty - py
            tang_x = -dy * self.strafe_sign
            tang_y = dx * self.strafe_sign
            self.set_held_wasd(world_vec_to_wasd(tang_x, tang_y))
            self.last_dodge_t = elapsed_sec
            self.dodge_count += 1
            self.tap_key(VK_SPACE, 0.06)
            return

        # 3. REACTIVE MOVEMENT & ATTACK SELECTION
        dx = tx - px
        dy = ty - py
        melee_engage_dist = 275.0 if is_boss else 210.0

        if dist > melee_engage_dist:
            # Close distance diagonally while firing 3D ballistic beam bolts (RMB)
            tang_x = -dy * self.strafe_sign * 0.35
            tang_y = dx * self.strafe_sign * 0.35
            self.set_held_wasd(world_vec_to_wasd(dx + tang_x, dy + tang_y))
            if (elapsed_sec - self.last_rmb_t) >= 0.42:
                self.last_rmb_t = elapsed_sec
                self.click_rmb()
        else:
            # Strafe orbit around target while weaving Beam Slashes (LMB) and occasional 3D Bolts (RMB)
            tang_x = -dy * self.strafe_sign
            tang_y = dx * self.strafe_sign
            radial_bias = -0.25 if dist < (melee_engage_dist * 0.65) else 0.15
            self.set_held_wasd(world_vec_to_wasd(tang_x + dx * radial_bias, tang_y + dy * radial_bias))
            if (elapsed_sec - self.last_lmb_t) >= 0.52:
                self.last_lmb_t = elapsed_sec
                self.click_lmb()
            elif (elapsed_sec - self.last_rmb_t) >= 1.35:
                self.last_rmb_t = elapsed_sec
                self.click_rmb()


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
        "/Game/Maps/L_Phase3_HangarSector?listen",
        "-game",
        "-windowed",
        f"-ResX={RES_W}",
        f"-ResY={RES_H}",
        "-WinX=100",
        "-WinY=60",
        "-NoVSync",
        "-nosplash",
        "-ProtoBotTelemetry",
    ]
    print("[LiveBot] Launching REAL UE 5.9 Listen Server game window...")
    ue_proc = subprocess.Popen(ue_cmd)
    ffmpeg_proc = None
    bot = None

    try:
        # 1. Wait for live UE 5.9 HUD telemetry & window
        t_start_wait = time.time()
        hwnd = None
        while time.time() - t_start_wait < 60.0:
            if ue_proc.poll() is not None:
                print(f"[FAIL] UE 5.9 exited prematurely with code {ue_proc.returncode}")
                return 1
            win = find_game_window(ue_proc.pid)
            st = read_live_state()
            if win and st and float(st.get("t", 0.0)) > 0.05:
                hwnd = win[0]
                print(f"[LiveBot] Live game ready! Window='{win[1]}' ({win[2]}x{win[3]}), t={st['t']:.2f}s, cutscene={st.get('cutscene', False)}")
                break
            time.sleep(0.10)

        if not hwnd:
            print("[FAIL] Timed out waiting for UE 5.9 live game window & LiveBotState.json")
            return 1

        # Focus window immediately so gdigrab captures the entire Boss Encounter Cutscene from Cut 1
        user32.ShowWindow(hwnd, 9)  # SW_RESTORE
        user32.SetForegroundWindow(hwnd)
        time.sleep(0.20)

        cx, cy, cw, ch = get_client_screen_rect(hwnd)
        # Ensure even dimensions for libx264 yuv420p
        cw_even = cw - (cw % 2)
        ch_even = ch - (ch % 2)
        print(f"[LiveBot] Capturing LIVE client rect ({cx}, {cy}, {cw_even}x{ch_even}) via FFmpeg gdigrab (ZERO post-processing)...")

        # Click center once to ensure game viewport has keyboard/mouse focus
        user32.SetCursorPos(cx + cw_even // 2, cy + ch_even // 2)
        send_mouse_button(MOUSEEVENTF_LEFTDOWN)
        time.sleep(0.03)
        send_mouse_button(MOUSEEVENTF_LEFTUP)

        # 2. Start real-time FFmpeg gdigrab capture of the live UE 5.9 window (20.0s, NO overlays!)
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
        ffmpeg_proc = subprocess.Popen(ff_cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)

        # 3. Drive real-time reactive OS-level input loop until FFmpeg completes 20.0s capture
        bot = ReactiveInputBot(cx, cy, cw_even, ch_even)
        rec_start = time.time()
        while ffmpeg_proc.poll() is None:
            elapsed = time.time() - rec_start
            if elapsed > DURATION_SEC + 6.0:
                break
            st = read_live_state()
            bot.step(st, elapsed)
            time.sleep(0.033)

        bot.release_all()
        ff_out, ff_err = ffmpeg_proc.communicate(timeout=15)
        if ffmpeg_proc.returncode != 0:
            print(f"[FAIL] FFmpeg exited with {ffmpeg_proc.returncode}\n{ff_err}")
            return ffmpeg_proc.returncode

        print(
            f"[LiveBot] 20.0s LIVE recording complete! "
            f"OS Actions sent: Dodges={bot.dodge_count}, LMB_Slashes={bot.lmb_count}, RMB_Bolts={bot.rmb_count}"
        )

        # Copy raw live-captured MP4 directly (no re-encoding / no post-processing)
        OUT_DOCS.write_bytes(OUT_SAVED.read_bytes())
        sz_mb = OUT_SAVED.stat().st_size / (1024 * 1024)
        print(f"[LiveBot] Saved -> {OUT_SAVED} & {OUT_DOCS} ({sz_mb:.2f} MB)")
        return 0

    finally:
        if bot is not None:
            bot.release_all()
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
