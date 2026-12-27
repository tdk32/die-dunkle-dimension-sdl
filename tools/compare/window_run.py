"""Startet das echte Programm im Fenster, drueckt Tasten, macht Bildschirmfotos und schreibt den Ton mit (nur Windows).
    python tools/compare/window_run.py <Ausgabeordner> [--sound]     Datei script: siehe STEPS
Ohne --sound laeuft der Ton in eine Rohdatei (44100 Hz, stereo, float) statt in die Lautsprecher."""
import ctypes, ctypes.wintypes as w, os, subprocess, sys, time
from pathlib import Path
from PIL import Image
ROOT = Path(__file__).resolve().parents[2]
u, k = ctypes.windll.user32, ctypes.windll.kernel32
u.SetProcessDPIAware()
u.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
KEYS = {"space": 0x20, "enter": 0x0D, "esc": 0x1B, "f11": 0x7A, "up": 0x26, "down": 0x28, "left": 0x25, "right": 0x27}
STEPS = [("wait", 6), ("shot", "intro"), ("key", "space"), ("wait", 3), ("shot", "danach"), ("key", "space"), ("wait", 4), ("shot", "titel"),
         ("key", "f11"), ("wait", 2), ("shot", "vollbild"), ("key", "f11"), ("wait", 2), ("shot", "fenster"), ("cpu", 5)]


def window_of(pid):
    found = []
    @ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
    def visit(h, _):
        p = w.DWORD(); u.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u.IsWindowVisible(h): found.append(h)
        return True
    u.EnumWindows(visit, 0)
    return found[0] if found else None


def press(h, name):
    vk = KEYS.get(name) or ord(name.upper())
    scan = u.MapVirtualKeyW(vk, 0)
    extended = 1 << 24 if name in ("up", "down", "left", "right") else 0
    u.PostMessageW(h, 0x100, vk, 1 | scan << 16 | extended)
    time.sleep(0.06)
    u.PostMessageW(h, 0x101, vk, 0xC0000001 | scan << 16 | extended)


def grab(h, path):
    """PrintWindow statt Bildschirmfoto: geht auch bei verdecktem Fenster und gesperrtem Rechner."""
    g = ctypes.windll.gdi32
    for f in (u.GetDC, g.CreateCompatibleDC, g.CreateCompatibleBitmap, g.SelectObject): f.restype = ctypes.c_void_p
    r = w.RECT(); u.GetWindowRect(h, ctypes.byref(r)); size = r.right - r.left, r.bottom - r.top
    screen = u.GetDC(None); dc = g.CreateCompatibleDC(ctypes.c_void_p(screen)); bitmap = g.CreateCompatibleBitmap(ctypes.c_void_p(screen), *size)
    g.SelectObject(ctypes.c_void_p(dc), ctypes.c_void_p(bitmap))
    u.PrintWindow(h, ctypes.c_void_p(dc), 2)
    head = (ctypes.c_uint32 * 10)(40, size[0], -size[1] & 0xFFFFFFFF, 1 | 32 << 16)
    data = ctypes.create_string_buffer(size[0] * size[1] * 4)
    g.GetDIBits(ctypes.c_void_p(dc), ctypes.c_void_p(bitmap), 0, size[1], data, head, 0)
    image = Image.frombuffer("RGB", size, data, "raw", "BGRX"); image.save(path)
    print(path.name, size, len(image.getcolors(1 << 24)), "Farben")


def cpu_seconds(handle):
    t = [w.FILETIME() for _ in range(4)]
    k.GetProcessTimes(handle, *[ctypes.byref(x) for x in t])
    return sum((x.dwHighDateTime << 32 | x.dwLowDateTime) / 1e7 for x in t[2:])


out = Path(sys.argv[1]).resolve(); out.mkdir(parents=True, exist_ok=True)
env = dict(os.environ, DDD_USER_DIR=str(out / "user"))
if "--sound" not in sys.argv:
    env.update(SDL_AUDIO_DRIVER="disk", SDL_AUDIO_DISK_OUTPUT_FILE=str(out / "ton.raw"))
exe = Path(os.environ.get("DDD_EXE", ROOT / "build/win/die-dunkle-dimension.exe"))
p = subprocess.Popen([str(exe)], env=env, cwd=env.get("DDD_CWD", str(ROOT)))
try:
    for _ in range(50):
        time.sleep(0.1)
        if h := window_of(p.pid): break
    print("Fenster", h)
    for kind, value in STEPS:
        if p.poll() is not None: print("beendet", p.returncode); break
        if kind == "wait": time.sleep(value)
        elif kind == "key": press(h, value)
        elif kind == "shot":
            grab(h, out / f"{value}.png")
        elif kind == "cpu":
            a = cpu_seconds(int(p._handle)); time.sleep(value); print("CPU %.1f %% eines Kerns" % ((cpu_seconds(int(p._handle)) - a) / value * 100))
    u.PostMessageW(h, 0x10, 0, 0)
    print("Ende", p.wait(5))
finally:
    if p.poll() is None: p.kill(); print("musste beendet werden")
