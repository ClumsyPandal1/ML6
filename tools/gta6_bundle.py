#!/usr/bin/env python3
"""SPDX-License-Identifier: MIT
Made by ClumsyPandali.
gta6_bundle.py — Verify & package ML6 PS5 release & developer SDK archives.

Checks existing build output:
  1. Hub v7 blob entry-point offsets (pad@0x00, str_get@0xA0, script@0xC0, text_find@0x100,
     settings_pop@0x180, settings_tab@0x240), and that both loader ELFs embed that blob
  2. The structural XOM audit of all 16 .g6mod plugins
It does not rebuild anything, so it cannot tell whether a plugin is older than its source: run
`make bundle`, which builds first.

Outputs:
  - dist/ML6-v0.1-alpha.zip      : End-user PS5 release (ML6.elf + preloaded ML6/ folder with 7 mods)
  - dist/ml6-sdk-v0.1-alpha.zip  : Full Developer SDK, all 16 plugins, headers, tools, databases & GPL-3.0 sources

Usage:
  python3 tools/gta6_bundle.py           # verify & build both release zips
  python3 tools/gta6_bundle.py --check   # verify only; also works inside the extracted zip
"""
from __future__ import annotations
import argparse
import re
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
VERSION = "0.1-alpha"

REQUIRED_ELFS = [
    "loader/gta6_modloader.elf",
    "loader/gta6_modloader_daemon.elf",
    "tools/gta6_probe.elf",
]

REQUIRED_PLUGINS = [
    "examples/hello_toast/hello_toast.g6mod",
    "examples/vice_devtools/vice_devtools.g6mod",
    "examples/vehicle_spawner/vehicle_spawner.g6mod",
    "examples/npc_crowd_control/npc_crowd_control.g6mod",
    "examples/bullet_time_cinema/bullet_time_cinema.g6mod",
    "examples/money_spread_lite/money_spread_lite.g6mod",
    "examples/dev_hud_inspector/dev_hud_inspector.g6mod",
    "examples/gps_multistop/gps_multistop.g6mod",
    "examples/rewind_vice/rewind_vice.g6mod",
    "examples/vice_playground/vice_playground.g6mod",
    "examples/vice_tuner/vice_tuner.g6mod",
    "examples/gravity_gun/gravity_gun.g6mod",
    "examples/vice_script_vm/vice_script_vm.g6mod",
    "examples/mesh_importer/mesh_importer.g6mod",
    "examples/vice_car_hud/vice_car_hud.g6mod",
    "examples/no_crash_slowmo/no_crash_slowmo.g6mod",
]

REQUIRED_HEADERS = [
    "sdk", "plugin", "natives", "memory_map", "weapons", "protagonists", "ui_apps", "ui_menu",
    "settings_bridge", "external_bridge", "script_vm", "pools", "draw2d", "fiber", "handling",
    "mesh_swap", "sim", "math", "models", "bones", "clips", "ptwalk",
]

# Sources and build files. The loader ELFs are GPL-3.0: their source must ship with them.
SOURCE_FILES = [
    "Makefile",
    "mk/g6mod.mk",
    "loader/Makefile",
    "loader/g6_hub_rt.ld",
    "loader/g6mod_r.ld",
    "loader/src/g6_hub_rt.c",
    "loader/src/g6_hub_rt_blob.h",
    "loader/src/g6_hub_shared.h",
    "loader/src/g6_patch.c",
    "loader/src/g6_patch.h",
    "loader/src/g6_script.c",
    "loader/src/g6_script.h",
    "loader/src/gta6_modloader.c",
    "loader/src/ptwalk.c",
    "examples/patches/_example_template.g6patch",
    "examples/patches/README.md",
    "examples/scripts/vice_escape.g6s",
    "examples/scripts/midnight_heist.g6s",
    "examples/scripts/README.md",
    "examples/meshes/README.md",
    "examples/meshes/gravity_gun.obj",
    "examples/meshes/gravity_gun.g6mesh",
    "tools/gta6_probe.c",
    "tests/test_sdk.py",
    "README.md",
    "CHANGELOG.md",
    "CONTRIBUTING.md",
    "LICENSE",
    "LICENSE-GPL3",
]

REQUIRED_FILES = (
    [f"include/gta6/{h}.h" for h in REQUIRED_HEADERS]
    + [
        "database/weather_types.json",
        "database/signatures.json",
        "database/memory_map.json",
        "database/natives_verified.json",
        "database/natives_ppsa38500_01002001.json",
        "database/props_catalog.json",
        "database/clips_catalog.json",
        "database/bones_and_filters.json",
        "database/live_hashes.txt",
        "database/live_clip_dicts.txt",
        "docs/ARCHITECTURE.md",
        "docs/GETTING_STARTED.md",
        "docs/TROUBLESHOOTING.md",
        "docs/NATIVE_REFERENCE.md",
        "docs/ASSET_REFERENCE.md",
        "docs/GTAV_PARITY.md",
        "docs/PS5_TEST_CHECKLIST.md",
    ]
    + SOURCE_FILES
)

HUB_PAD_SIG = bytes([0x50, 0x48, 0x8D, 0x3D])          # push rax; lea rdi, [rip-...]
HUB_STR_SIG = bytes([0x48, 0x8B, 0x47, 0x08, 0xC3])    # mov rax, [rdi+8]; ret
HUB_SCR_SIG = bytes([0x48, 0x83, 0xEC, 0x08])          # sub rsp, 8
HUB_TXT_SIG = bytes([0x8D, 0x86, 0x00, 0xCA])          # lea eax, [rsi - 0x66473600]
HUB_POP_SIG = bytes([0x48, 0x83, 0xEC, 0x08])          # sub rsp, 8
HUB_TAB_SIG = bytes([0x57, 0x48, 0x8D, 0x05])          # push rdi; lea rax, [rip+...]


def hub_version() -> int:
    text = (ROOT / "loader/src/g6_hub_shared.h").read_text(encoding="utf-8")
    m = re.search(r"^#define\s+G6_HUB_VERSION\s+(\d+)u?", text, re.M)
    if not m:
        raise RuntimeError("G6_HUB_VERSION not found in loader/src/g6_hub_shared.h")
    return int(m[1])


def plugin_path(rel: str) -> Path:
    """examples/x/x.g6mod in a checkout, plugins/x.g6mod in an extracted release zip."""
    p = ROOT / rel
    return p if p.is_file() else ROOT / "plugins" / p.name


def verify_hub_blob() -> bool:
    blob_h = ROOT / "loader" / "src" / "g6_hub_rt_blob.h"
    if not blob_h.is_file():
        print("[FAIL] Missing loader/src/g6_hub_rt_blob.h — run `make loader` first.")
        return False
    raw = bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{2})", blob_h.read_text(encoding="utf-8")))
    if len(raw) < 0x2D0 or len(raw) > 16384:
        print(f"[FAIL] Hub blob invalid size: {len(raw)} bytes")
        return False
    if raw[0:4] != HUB_PAD_SIG:
        print(f"[FAIL] Hub pad_entry @ 0x00 mismatch: {raw[0:4].hex()}")
        return False
    if raw[0xA0:0xA5] != HUB_STR_SIG:
        print(f"[FAIL] Hub str_get @ 0xA0 mismatch: {raw[0xA0:0xA5].hex()} (check --static link!)")
        return False
    if raw[0xC0:0xC4] != HUB_SCR_SIG:
        print(f"[FAIL] Hub script_entry @ 0xC0 mismatch: {raw[0xC0:0xC4].hex()} (check --static link!)")
        return False
    if raw[0x100:0x104] != HUB_TXT_SIG:
        print(f"[FAIL] Hub text_find @ 0x100 mismatch: {raw[0x100:0x104].hex()}")
        return False
    if raw[0x180:0x184] != HUB_POP_SIG:
        print(f"[FAIL] Hub settings_pop @ 0x180 mismatch: {raw[0x180:0x184].hex()}")
        return False
    if raw[0x240:0x244] != HUB_TAB_SIG:
        print(f"[FAIL] Hub settings_tab @ 0x240 mismatch: {raw[0x240:0x244].hex()}")
        return False
    # Verify identical blob is actually embedded in both loader ELFs
    for elf_rel in ("loader/gta6_modloader.elf", "loader/gta6_modloader_daemon.elf"):
        elf_bytes = (ROOT / elf_rel).read_bytes()
        if raw not in elf_bytes:
            print(f"[FAIL] {elf_rel} does not contain current Hub blob (stale binary!)")
            return False
    print(f"[OK] Hub XOM blob verified ({len(raw)}/16384 B: pad@0x00, str@0xA0, scr@0xC0, txt@0x100, pop@0x180, tab@0x240 embedded in both ELFs)")
    return True


def verify_all() -> bool:
    ok = True
    for rel in REQUIRED_ELFS + REQUIRED_PLUGINS:
        p = plugin_path(rel) if rel in REQUIRED_PLUGINS else ROOT / rel
        if not p.is_file() or p.stat().st_size == 0:
            print(f"[FAIL] Missing or empty build artifact: {rel}")
            ok = False
    for rel in REQUIRED_FILES:
        p = ROOT / rel
        if not p.is_file() or p.stat().st_size == 0:
            print(f"[FAIL] Missing or empty SDK file: {rel}")
            ok = False
    if not ok:
        print("Hint: run `make` in the repository root first.")
        return False

    if not verify_hub_blob():
        return False

    for rel in REQUIRED_PLUGINS:
        r = subprocess.run(
            [sys.executable, str(ROOT / "tools/gta6_xom_check.py"), "--plugin", str(plugin_path(rel))],
            capture_output=True,
            text=True,
        )
        if r.returncode != 0:
            print(f"[FAIL] XOM audit failed for {rel}:\n{r.stdout}\n{r.stderr}")
            return False
        print(f"[OK] {r.stdout.strip()}")
    return True


RELEASE_PLUGINS = [
    "examples/gravity_gun/gravity_gun.g6mod",
    "examples/vice_car_hud/vice_car_hud.g6mod",
    "examples/vehicle_spawner/vehicle_spawner.g6mod",
    "examples/no_crash_slowmo/no_crash_slowmo.g6mod",
    "examples/bullet_time_cinema/bullet_time_cinema.g6mod",
    "examples/rewind_vice/rewind_vice.g6mod",
    "examples/gps_multistop/gps_multistop.g6mod",
]

USER_RELEASE_README = """ML6 v0.1-alpha — Native GTA VI Mod Loader & 7-Mod Pack (PS5 FW 11.60, PPSA38500 v01.002.001)
Made by ClumsyPandali

WHAT IS INSIDE THIS ZIP
-----------------------
  ML6.elf      - The PS5 mod loader payload (ptrace-free Hub v7 + Pause -> Settings -> MODS UI)
  ML6/         - Preloaded mods folder containing 7 curated plugins:
                   * gravity_gun.g6mod        (v1.7.0)  Half-Life 2 Gravity Gun
                   * vice_car_hud.g6mod       (v2.1.0)  Racing Cockpit HUD (6 themes, OEM default)
                   * vehicle_spawner.g6mod    (v2.1.0)  56-Vehicle Spawner & Garage
                   * no_crash_slowmo.g6mod    (v2.0.0)  Removes Crash / Hitch Auto Slow-Mo
                   * bullet_time_cinema.g6mod (v1.2.0)  Matrix Bullet Time & Weather/Clock
                   * rewind_vice.g6mod        (v2.2.0)  8-Second Forza Rewind
                   * gps_multistop.g6mod      (v2.1.0)  Multi-Stop GPS Route Planner
  README.txt   - This quick-start guide
  LICENSE      - MIT License (plugins & SDK)
  LICENSE-GPL3 - GNU GPL v3 License (ML6.elf links GPL-3.0 components)

INSTALL IN 3 STEPS
------------------
1. Copy the entire `ML6` folder onto either:
     - USB drive root:       /ML6/         (shows as /mnt/usb0/ML6/ on PS5)
     - OR internal PS5 HDD:  /data/ML6/    (via FTP)
2. Launch GTA VI on your jailbroken PS5 and load into Story Mode.
3. Inject `ML6.elf` to your PS5's payload loader (e.g. port 9021).
   When ready, you will see the "ML6 BY CLUMSYPANDALI" toast and a new `MODS`
   (+ `MOD OPTIONS`) tab inside Pause -> Settings right after AUDIO!

MOD CONTROLS CHEAT SHEET
------------------------
All mods load OFF safely by default. Enable any mod in Pause -> Settings -> MODS!

* Gravity Gun         : Select from L1 Weapon Wheel (or L1+L3). Hold L2 + R1 Grab,
                        D-Pad Up/Down Push/Pull, R2 Launch/Punt, Circle/release L2 Drop.
* Vice Car HUD        : Automatic in vehicles. Press R3 + R1 in car to cycle 6 themes
                        (OEM Rockstar, Vice Neon, Midnight, Sunset Gold, Matrix, Stealth).
                        Scale/Position/Units inside Pause -> Settings -> MOD OPTIONS.
* Vehicle Spawner     : Press R3 + D-Pad Right to open 56-vehicle menu + Fix/Nitro/Engine.
* No Crash Slow-Mo    : Automatic once enabled. Optional "Real-Time Weapon Wheel" in MOD OPTIONS.
* Bullet Time Cinema  : Hold L3 + R1 for Matrix slow-mo. L3 + L1 weather, L3 + Square time.
* 8s Forza Rewind     : Hold R3 + D-Pad Left anytime on foot or driving to rewind at 2x.
* GPS Multi-Stop      : Drop pins on the Pause Map (up to 8 stops). Whisper HUD sits quietly
                        in the bottom-right corner. Press R3 + D-Pad Down for Route Planner.
* Emergency Panic     : Hold L1 + Touchpad for ~3 seconds to turn ALL mods OFF cleanly.

SAFETY & SOURCE CODE
--------------------
- Early alpha software: back up your saves and disable autosave before testing.
- Use in Story Mode / offline testing only.
- Source code & Developer SDK: https://github.com/ClumsyPandal1/ML6 (tag v0.1-alpha)
"""


def build_user_release_zip() -> Path:
    dist_dir = ROOT / "dist"
    dist_dir.mkdir(parents=True, exist_ok=True)
    out_zip = dist_dir / f"ML6-v{VERSION}.zip"
    tmp_zip = out_zip.with_suffix(".zip.tmp")
    prefix = f"ML6-v{VERSION}"

    expected = {
        f"{prefix}/ML6.elf",
        f"{prefix}/README.txt",
        f"{prefix}/LICENSE",
        f"{prefix}/LICENSE-GPL3",
    } | {f"{prefix}/ML6/{Path(rel).name}" for rel in RELEASE_PLUGINS}

    try:
        with zipfile.ZipFile(tmp_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
            zf.write(ROOT / "loader/gta6_modloader.elf", f"{prefix}/ML6.elf")
            for rel in RELEASE_PLUGINS:
                p = plugin_path(rel)
                zf.write(p, f"{prefix}/ML6/{p.name}")
            zf.writestr(f"{prefix}/README.txt", USER_RELEASE_README)
            zf.write(ROOT / "LICENSE", f"{prefix}/LICENSE")
            zf.write(ROOT / "LICENSE-GPL3", f"{prefix}/LICENSE-GPL3")

        with zipfile.ZipFile(tmp_zip, "r") as zf:
            names = set(zf.namelist())
        if names != expected:
            raise RuntimeError(f"user release zip mismatch: got {sorted(names)}, expected {sorted(expected)}")
        tmp_zip.replace(out_zip)
        return out_zip
    except Exception:
        if tmp_zip.exists():
            tmp_zip.unlink()
        raise


def build_zip() -> Path:
    dist_dir = ROOT / "dist"
    dist_dir.mkdir(parents=True, exist_ok=True)
    out_zip = dist_dir / f"ml6-sdk-v{VERSION}.zip"
    tmp_zip = out_zip.with_suffix(".zip.tmp")  # an interrupted run must not leave a broken release
    prefix = f"ml6-sdk-v{VERSION}"

    try:
        with zipfile.ZipFile(tmp_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
            for rel in REQUIRED_ELFS:
                zf.write(ROOT / rel, f"{prefix}/{rel}")

            for rel in REQUIRED_PLUGINS:
                p = plugin_path(rel)
                zf.write(p, f"{prefix}/plugins/{p.name}")
                src_dir = (ROOT / rel).parent
                for src in sorted([*src_dir.glob("*.[ch]"), src_dir / "Makefile"]):
                    zf.write(src, f"{prefix}/{src.relative_to(ROOT).as_posix()}")

            for p in sorted((ROOT / "include" / "gta6").glob("*.h")):
                zf.write(p, f"{prefix}/include/gta6/{p.name}")
            for rel in SOURCE_FILES:
                zf.write(ROOT / rel, f"{prefix}/{rel}")

            for p in sorted((ROOT / "tools").glob("*.py")):
                zf.write(p, f"{prefix}/tools/{p.name}")

            for p in sorted((ROOT / "database").glob("*.json")):
                zf.write(p, f"{prefix}/database/{p.name}")
            for txt_name in ("live_hashes.txt", "live_clip_dicts.txt"):
                tp = ROOT / "database" / txt_name
                if tp.is_file():
                    zf.write(tp, f"{prefix}/database/{txt_name}")

            for p in sorted((ROOT / "docs").glob("*.md")):
                zf.write(p, f"{prefix}/docs/{p.name}")

        with zipfile.ZipFile(tmp_zip) as zf:
            names = set(zf.namelist())
        missing = [rel for rel in REQUIRED_FILES if f"{prefix}/{rel}" not in names]
        if missing:
            raise RuntimeError(f"release zip is missing: {', '.join(missing)}")
        tmp_zip.replace(out_zip)
        return out_zip
    except Exception:
        if tmp_zip.exists():
            tmp_zip.unlink()
        raise


def main() -> int:
    ap = argparse.ArgumentParser(description="Check build output and bundle the ML6 release zip")
    ap.add_argument("--check", action="store_true", help="Verify builds, Hub offsets, and XOM audits only")
    args = ap.parse_args()

    try:
        if not verify_all():
            return 1
        if args.check:
            print(f"[gta6-bundle] --check passed: Hub v{hub_version()} blob layout, 3 ELFs present, {len(REQUIRED_PLUGINS)} .g6mod structural audits. Nothing was run on a PS5.")
            return 0

        user_zip = build_user_release_zip()
        with zipfile.ZipFile(user_zip, "r") as zf:
            ucount = len(zf.namelist())
        print(f"[gta6-bundle] created {user_zip} ({user_zip.stat().st_size:,} bytes, {ucount} files)")

        sdk_zip = build_zip()
        with zipfile.ZipFile(sdk_zip, "r") as zf:
            scount = len(zf.namelist())
        print(f"[gta6-bundle] created {sdk_zip} ({sdk_zip.stat().st_size:,} bytes, {scount} files)")
        return 0
    except (OSError, RuntimeError, zipfile.BadZipFile) as e:
        print(f"[FAIL] {e}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
