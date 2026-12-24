"""Collect a release after a build of both versions:

    pio run -e cyd -e cyd2usb
    python tools/release.py

dist/files  goes to the GitHub release: updates over Wi-Fi, and complete images for esptool
dist/site   is the installer page for GitHub Pages, with its firmware
dist/notes.md  is this version's part of CHANGELOG.md
"""
import glob
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(os.environ.get("PLATFORMIO_WORKSPACE_DIR") or os.path.join(ROOT, ".pio"), "build")
PACKAGES = os.path.join(os.environ.get("PLATFORMIO_CORE_DIR") or os.path.expanduser("~/.platformio"), "packages")
DIST = os.path.join(ROOT, "dist")
# env, ending of the file names, what the installer calls it
VERSIONS = [("cyd", "", "Almanac"), ("cyd2usb", "-st7789", "Almanac (always ST7789)")]
# Where the parts go. 0x9000 is left out: the settings are there.
OFFSETS = {"bootloader": 0x1000, "partitions": 0x8000, "boot_app0": 0xE000, "firmware": 0x10000}


def text(*path):
    with open(os.path.join(ROOT, *path), encoding="utf-8") as f:
        return f.read()


version = re.search(r'#define FW_VERSION "([^"]+)"', text("src", "model.h")).group(1)
notes = re.search(rf"^## {re.escape(version)}\b[^\n]*\n(.*?)(?=^## |\Z)", text("CHANGELOG.md"), re.M | re.S)
if not notes:
    sys.exit(f"CHANGELOG.md says nothing about {version}")

shutil.rmtree(DIST, ignore_errors=True)
files, site = os.path.join(DIST, "files"), os.path.join(DIST, "site")
os.makedirs(files)
os.makedirs(site)

for env, end, name in VERSIONS:
    parts = {k: os.path.join(BUILD, env, k + ".bin") for k in ("bootloader", "partitions", "firmware")}
    parts["boot_app0"] = os.path.join(PACKAGES, "framework-arduinoespressif32", "tools", "partitions", "boot_app0.bin")
    with open(parts["firmware"], "rb") as f:
        if version.encode() not in f.read():
            sys.exit(f"{parts['firmware']} is not version {version}: build it first")
    # esptool sets the flash speed and size in the boot loader, which a browser can't
    full = os.path.join(files, f"almanac-{version}{end}-usb.bin")
    subprocess.run([sys.executable, os.path.join(PACKAGES, "tool-esptoolpy", "esptool.py"), "--chip", "esp32", "merge_bin", "-o", full,
                    "--flash_mode", "dio", "--flash_freq", "40m", "--flash_size", "4MB"]
                   + [x for k, o in OFFSETS.items() for x in (hex(o), parts[k])], check=True, stdout=subprocess.DEVNULL)
    with open(full, "rb") as f:
        image = f.read()
    manifest = {"name": name, "version": version, "new_install_prompt_erase": True, "new_install_improv_wait_time": 0,
                "builds": [{"chipFamily": "ESP32", "parts": []}]}
    for k, o in OFFSETS.items():
        part = f"{k}{end}-{version}.bin"
        with open(os.path.join(site, part), "wb") as f:
            f.write(image[o:o + os.path.getsize(parts[k])])
        manifest["builds"][0]["parts"].append({"path": part, "offset": o})
    with open(os.path.join(site, f"manifest{end}.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(manifest, f, indent=1)
    shutil.copy(parts["firmware"], os.path.join(files, f"almanac-{version}{end}.bin"))

with open(os.path.join(files, "SHA256SUMS.txt"), "w", newline="\n") as f:
    for p in sorted(glob.glob(os.path.join(files, "*.bin"))):
        with open(p, "rb") as b:
            f.write(f"{hashlib.sha256(b.read()).hexdigest()}  {os.path.basename(p)}\n")
with open(os.path.join(site, "index.html"), "w", encoding="utf-8", newline="\n") as f:
    f.write(text("web", "install.html").replace("{{VERSION}}", version))
for p in ("home", "weather", "markets", "timer-run"):
    shutil.copy(os.path.join(ROOT, "docs", "images", p + ".png"), site)
with open(os.path.join(DIST, "notes.md"), "w", encoding="utf-8", newline="\n") as f:
    f.write(notes.group(1).strip() + "\n")
print(f"Almanac {version}: dist/files, dist/site")
