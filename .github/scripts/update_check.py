"""Updates a portable launcher the way the "Update" button does it.

Usage: python update_check.py <folder with the launcher> <expected version> [--newer]
Without --newer there is no older release yet, so the same version is installed again.
"""
import subprocess
import sys
import time
from pathlib import Path

sys.stdout.reconfigure(encoding="utf-8")
folder, expected, newer = Path(sys.argv[1]).resolve(), sys.argv[2], "--newer" in sys.argv
updater = str(folder / "masonlauncher_updater.exe")


def fail(text):
    print(f"::error::{text}")
    for name in sorted(folder.glob(".prism*")) + sorted(folder.glob("logs/*.log")) + sorted(folder.glob("prism_launcher_update_release/logs/*")):
        tail = name.read_text(encoding="utf-8", errors="replace")[-2500:] if name.is_file() else ""
        print(f"::warning title={name.name}::" + tail.replace("%", "%25").replace("\r", "").replace("\n", "%0A"))
    running = subprocess.run(["tasklist", "/fi", "imagename eq mason*"], capture_output=True, text=True).stdout
    print("::notice title=running::" + running.replace("\r", "").replace("\n", "%0A"))
    sys.exit(1)


found = subprocess.run([updater, "--check-only", "--dir", str(folder), "--debug"], timeout=120).returncode
if found != (100 if newer else 0):
    fail(f"The check for updates returned {found}")

subprocess.run([updater, "--dir", str(folder), "--debug"] + ([] if newer else ["--force"]), timeout=600)


def installed():
    # the marker file is deleted by the launcher when it starts, so the log is checked
    return any("Update succeed" in log.read_text(encoding="utf-8", errors="replace") for log in folder.glob("logs/*Updater*.log"))


# the unpacked updater works after the first one is closed
for _ in range(120):
    if installed():
        break
    time.sleep(1)
else:
    fail("The update is not installed")

time.sleep(5)
subprocess.run(["taskkill", "/f", "/im", "masonlauncher.exe"])
time.sleep(1)
version = subprocess.run([str(folder / "masonlauncher.exe"), "--version"], capture_output=True, text=True, timeout=60).stdout
print("Installed:", version)
if expected not in version:
    fail(f"Version after the update: {version!r}, expected {expected}")
print("::notice::The update works")
