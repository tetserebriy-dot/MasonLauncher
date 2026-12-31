"""Starts the built launcher on Windows and checks its window frame: size, dragging, edges, maximizing.

Usage: python window_check.py <folder with the launcher> <folder for pictures>
"""
import base64
import ctypes
import json
import os
import subprocess
import sys
import tempfile
import time
from ctypes import wintypes
from pathlib import Path

from PIL import ImageGrab

user32 = ctypes.windll.user32
user32.SetProcessDPIAware()
user32.SendMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
user32.SendMessageW.restype = ctypes.c_ssize_t
user32.GetWindowLongPtrW.restype = ctypes.c_ssize_t
user32.GetWindowLongPtrW.argtypes = [wintypes.HWND, ctypes.c_int]

HTCLIENT, HTCAPTION, HTLEFT, HTTOP, HTBOTTOMRIGHT = 1, 2, 10, 12, 17
TITLE = 34
BORDER = 4
failures = []


def check(name, actual, expected):
    good = actual == expected
    print(f"{'ok  ' if good else 'FAIL'} {name}: {actual}" + ("" if good else f", expected {expected}"))
    if not good:
        failures.append(name)
        print(f"::error::{name}: {actual}, expected {expected}")


def make_data(folder):
    (folder / "masonlauncher.cfg").write_text(
        "[General]\nConfigVersion=1.3\nLanguage=ru\nIgnoreJavaWizard=true\nPastebinURL=\n"
        "UserAskedAboutAutomaticJavaDownload=true\nAutomaticJavaDownload=false\nFlameKeyShouldBeFetchedOnStartup=false\n"
        "SelectedInstance=test\nThemeSounds=false\n", encoding="utf-8")
    account = {"accounts": [{"active": True, "type": "Offline", "entitlement": {"canPlayMinecraft": True, "ownsMinecraft": True},
                             "profile": {"id": "0" * 32, "name": "Tester", "capes": [], "skin": {"id": "", "url": "", "variant": ""}},
                             "ygg": {"extra": {"clientToken": "0" * 32, "userName": "Tester"}, "iat": 0, "token": "0"}}],
               "formatVersion": 3}
    (folder / "accounts.json").write_text(json.dumps(account), encoding="utf-8")
    instance = folder / "instances" / "test"
    (instance / "minecraft").mkdir(parents=True)
    (instance / "instance.cfg").write_text(
        "[General]\nConfigVersion=1.3\nInstanceType=OneSix\niconKey=default\nname=Test\n", encoding="utf-8")
    components = [{"uid": "net.minecraft", "version": "1.21.1", "cachedName": "Minecraft", "cachedVersion": "1.21.1",
                   "important": True},
                  {"uid": "net.fabricmc.fabric-loader", "version": "0.16.0", "cachedName": "Fabric Loader",
                   "cachedVersion": "0.16.0"}]
    (instance / "mmc-pack.json").write_text(json.dumps({"components": components, "formatVersion": 1}), encoding="utf-8")


def windows_of(pid):
    found = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def each(window, _):
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(window, ctypes.byref(owner))
        if owner.value == pid and user32.IsWindowVisible(window):
            text = ctypes.create_unicode_buffer(200)
            user32.GetWindowTextW(window, text, 200)
            found.append((window, text.value))
        return True

    user32.EnumWindows(each, 0)
    return found


def rect_of(window):
    rect = wintypes.RECT()
    user32.GetWindowRect(window, ctypes.byref(rect))
    return rect.left, rect.top, rect.right, rect.bottom


def client_of(window):
    rect = wintypes.RECT()
    user32.GetClientRect(window, ctypes.byref(rect))
    corner = wintypes.POINT(0, 0)
    user32.ClientToScreen(window, ctypes.byref(corner))
    return corner.x, corner.y, corner.x + rect.right, corner.y + rect.bottom


def hit(window, x, y):
    return user32.SendMessageW(window, 0x0084, 0, ((y & 0xFFFF) << 16) | (x & 0xFFFF))


def click(x, y, times=1):
    user32.SetCursorPos(x, y)
    time.sleep(0.2)
    for _ in range(times):
        user32.mouse_event(2, 0, 0, 0, 0)
        user32.mouse_event(4, 0, 0, 0, 0)
        time.sleep(0.05)
    time.sleep(1)


def press(key):
    user32.keybd_event(key, 0, 0, 0)
    user32.keybd_event(key, 0, 2, 0)
    time.sleep(0.4)


def main():
    launcher, pictures = Path(sys.argv[1]), Path(sys.argv[2])
    pictures.mkdir(parents=True, exist_ok=True)

    def picture(name):
        time.sleep(0.7)
        ImageGrab.grab().save(pictures / f"{name}.webp", quality=45, method=6)

    data = Path(tempfile.mkdtemp())
    make_data(data)
    process = subprocess.Popen([str(launcher / "masonlauncher.exe"), "-d", str(data)])
    try:
        window = None
        for _ in range(60):
            time.sleep(1)
            window = next((w for w, title in windows_of(process.pid) if title.startswith("Mason Launcher")), None)
            if window:
                break
        time.sleep(5)
        picture("main")
        print("windows:", windows_of(process.pid))
        if not window:
            check("main window is shown", False, True)
            return
        user32.SetWindowPos(window, 0, 10, 10, 1000, 700, 0x0004)
        time.sleep(1)
        user32.SetForegroundWindow(window)

        rect = rect_of(window)
        left, top, right, bottom = rect
        check("no system frame", client_of(window), rect)
        middle = (left + right) // 2
        check("title moves the window", hit(window, middle, top + BORDER + TITLE // 2), HTCAPTION)
        check("close button is a button", hit(window, right - 25, top + BORDER + TITLE // 2), HTCLIENT)
        check("content", hit(window, middle, top + 300), HTCLIENT)
        check("left edge", hit(window, left + 2, top + 300), HTLEFT)
        check("top edge", hit(window, middle, top + 2), HTTOP)
        check("corner", hit(window, right - 2, bottom - 2), HTBOTTOMRIGHT)
        check("can be resized and snapped", bool(user32.GetWindowLongPtrW(window, -16) & 0x00040000), True)

        user32.SetCursorPos(middle, top + 20)
        user32.mouse_event(2, 0, 0, 0, 0)
        for step in range(1, 11):
            user32.SetCursorPos(middle + step, top + 20 + step)
            time.sleep(0.05)
        user32.mouse_event(4, 0, 0, 0, 0)
        time.sleep(1)
        moved = rect_of(window)
        check("dragging keeps the size", (moved[2] - moved[0], moved[3] - moved[1]), (right - left, bottom - top))
        check("dragging moves", moved[0] > left, True)

        work = wintypes.RECT()
        user32.SystemParametersInfoW(0x0030, 0, ctypes.byref(work), 0)
        maximize_at = (moved[2] - 59, moved[1] + 20)
        click(*maximize_at)
        check("maximized", bool(user32.IsZoomed(window)), True)
        check("maximized fills the screen without the taskbar", client_of(window), (work.left, work.top, work.right, work.bottom))
        picture("maximized")
        click((work.left + work.right) // 2, work.top + 16, 2)
        check("double click restores", bool(user32.IsZoomed(window)), False)
        check("restored size", rect_of(window), moved)

        click(moved[0] + 370, moved[1] + 195)
        time.sleep(12)
        picture("download")
        print("windows:", windows_of(process.pid))
        dialog = next((w for w, title in windows_of(process.pid) if not title.startswith("Mason Launcher")), None)
        check("download window is shown", dialog is not None, True)
        press(0x1B)

        click(moved[0] + 240, moved[1] + 74)
        time.sleep(4)
        dialog = next((w for w, title in windows_of(process.pid) if not title.startswith("Mason Launcher")), None)
        check("new instance window is shown", dialog is not None, True)
        if dialog:
            place = rect_of(dialog)
            click(place[0] + 500, place[1] + 134)
            picture("sources")
            for _ in range(6):  # Modrinth
                press(0x28)
            press(0x0D)
            time.sleep(12)
            click(place[0] + 200, place[1] + 330)
            time.sleep(5)
            picture("new-instance")
        check("still running", process.poll(), None)
    finally:
        process.kill()
        for log in data.glob("logs/*.log"):
            print(log.read_text(encoding="utf-8", errors="replace")[-3000:])


main()
if os.environ.get("PRINT_PICTURES"):
    levels = ["notice", "warning", "error"]
    for level, name in zip(levels, ["sources", "new-instance", "download"]):
        text = base64.b64encode((Path(sys.argv[2]) / f"{name}.webp").read_bytes()).decode()
        for number in range(0, min(len(text), 39000), 3900):
            print(f"::{level} title={name}-{number // 3900:02}::{text[number:number + 3900]}")
sys.exit(1 if failures else 0)
