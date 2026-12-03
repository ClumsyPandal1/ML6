#!/usr/bin/env python3
"""SPDX-License-Identifier: MIT
Made by ClumsyPandali.
gta6_sdk_doctor.py — One-command environment, toolchain, Hub XOM, plugin, database & doc health check.

Usage:
  python3 tools/gta6_sdk_doctor.py
  python3 tools/gta6_sdk_doctor.py --eboot /path/to/decrypted_eboot.bin
"""
from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def ok(msg: str) -> None:
    print(f"  [OK]   {msg}")


def warn(msg: str) -> None:
    print(f"  [WARN] {msg}")


def fail(msg: str) -> None:
    print(f"  [FAIL] {msg}")


def main() -> int:
    ap = argparse.ArgumentParser(description="Diagnose ML6 SDK, toolchain, builds & databases")
    ap.add_argument("--eboot", type=Path, help="Optional path to decrypted PPSA38500 v01.002.001 eboot.bin")
    args = ap.parse_args()

    errors = 0
    warnings = 0

    print("=== ML6 SDK Doctor ===")

    # 1. Python & Host Compilers
    py_ver = sys.version_info
    if (py_ver.major, py_ver.minor) >= (3, 9):
        ok(f"Python {py_ver.major}.{py_ver.minor}.{py_ver.micro}")
    else:
        fail(f"Python >= 3.9 required (found {py_ver.major}.{py_ver.minor})")
        errors += 1

    host_ccs = [cc for cc in ("clang", "gcc") if shutil.which(cc)]
    if host_ccs:
        ok(f"Host compilers: {', '.join(host_ccs)}")
    else:
        warn("No host clang/gcc found (required for tests/test_sdk.py)")
        warnings += 1

    # 2. PS5 Payload SDK
    sdk_env = os.environ.get("PS5_PAYLOAD_SDK")
    sdk = Path(sdk_env) if sdk_env else Path("/opt/ps5-payload-sdk")
    p_clang = sdk / "bin/prospero-clang"
    p_lld = sdk / "bin/ld.lld"
    if p_clang.is_file() and p_lld.is_file():
        ok(f"PS5_PAYLOAD_SDK ready: {sdk}")
    else:
        warn(f"PS5_PAYLOAD_SDK not found at {sdk} (set PS5_PAYLOAD_SDK=/path/to/sdk to build PS5 binaries)")
        warnings += 1

    # 3. Headers & Databases
    hdrs = sorted((ROOT / "include/gta6").glob("*.h"))
    if hdrs:
        ok(f"SDK headers: {len(hdrs)} files in include/gta6/")
    else:
        fail("No SDK headers found in include/gta6/")
        errors += 1

    try:
        nv = json.loads((ROOT / "database/natives_verified.json").read_text(encoding="utf-8"))
        nf = json.loads((ROOT / "database/natives_ppsa38500_01002001.json").read_text(encoding="utf-8"))
        mm = json.loads((ROOT / "database/memory_map.json").read_text(encoding="utf-8"))
        pc = json.loads((ROOT / "database/props_catalog.json").read_text(encoding="utf-8"))
        cc = json.loads((ROOT / "database/clips_catalog.json").read_text(encoding="utf-8"))
        bf = json.loads((ROOT / "database/bones_and_filters.json").read_text(encoding="utf-8"))
        wt = json.loads((ROOT / "database/weather_types.json").read_text(encoding="utf-8"))
        sg = json.loads((ROOT / "database/signatures.json").read_text(encoding="utf-8"))
        n_full = len(nf.get("natives", nf)) if isinstance(nf, dict) else len(nf)
        ok(
            f"Databases valid (8 JSONs): {len(nv['natives'])} documented / {n_full} dumped natives, "
            f"{mm['executable_code_caves']['summary']['combined_clean_kib']} KiB caves, "
            f"{sum(len(v) for v in pc['curated_live_verified'].values())} curated models, "
            f"{cc['summary']['total_dicts']} clip dicts, {len(bf['skeleton_bones'])} bones, "
            f"{len(wt['verified_presets'])} weather presets, {len(sg['signatures'])} signatures"
        )
    except Exception as e:
        fail(f"Database parse error: {e}")
        errors += 1

    # 4. Hub & Built Binaries
    blob_h = ROOT / "loader/src/g6_hub_rt_blob.h"
    loader_elf = ROOT / "loader/gta6_modloader.elf"
    daemon_elf = ROOT / "loader/gta6_modloader_daemon.elf"
    if blob_h.is_file():
        nbytes = len(re.findall(r"0x[0-9a-fA-F]{2}", blob_h.read_text(encoding="utf-8")))
        if 0x2D0 <= nbytes <= 16384:
            ok(f"Hub XOM blob: {nbytes} / 16,384 bytes ({nbytes * 100 // 16384}%)")
        else:
            fail(f"Hub XOM blob invalid size ({nbytes} B; expected 720..16,384 B)")
            errors += 1
    else:
        warn("Hub blob not yet generated (run `make loader`)")
        warnings += 1

    if loader_elf.is_file() and daemon_elf.is_file():
        ok(f"Loader ELFs built ({loader_elf.stat().st_size:,} B / {daemon_elf.stat().st_size:,} B)")
    else:
        warn("Loader ELFs not built (run `make`)")
        warnings += 1

    # 5. Built Plugins XOM Audit (checks examples/*/*.g6mod, falling back to plugins/*.g6mod in release zip)
    plugins = sorted((ROOT / "examples").glob("*/*.g6mod"))
    if not plugins:
        plugins = sorted((ROOT / "plugins").glob("*.g6mod"))
    if plugins:
        bad_plugs = 0
        for p in plugins:
            r = subprocess.run(
                [sys.executable, str(ROOT / "tools/gta6_xom_check.py"), "--plugin", str(p)],
                capture_output=True, text=True,
            )
            if r.returncode != 0:
                fail(f"XOM audit failed for {p.name}: {r.stdout.strip()} {r.stderr.strip()}")
                bad_plugs += 1
                errors += 1
        if bad_plugs == 0:
            ok(f"All {len(plugins)} built .g6mod plugins pass XOM audit")
    else:
        warn("No built .g6mod plugins found (run `make examples`)")
        warnings += 1

    # 6. Generated docs freshness
    r_doc = subprocess.run([sys.executable, str(ROOT / "tools/gta6_docgen.py"), "--check"],
                           capture_output=True, text=True)
    if r_doc.returncode == 0:
        ok("Generated docs (NATIVE_REFERENCE.md, ASSET_REFERENCE.md) are up to date")
    elif r_doc.returncode == 1:
        fail("Generated docs are STALE (run `make docs`)")
        errors += 1
    else:
        fail(f"gta6_docgen.py error (rc={r_doc.returncode}): {r_doc.stderr.strip() or r_doc.stdout.strip()}")
        errors += 1

    # 7. Optional eboot signature check
    if args.eboot:
        if not args.eboot.is_file():
            fail(f"--eboot file not found: {args.eboot}")
            errors += 1
        else:
            r_sig = subprocess.run(
                [sys.executable, str(ROOT / "tools/gta6_sigscan.py"), str(args.eboot)],
                capture_output=True, text=True,
            )
            if r_sig.returncode == 0:
                last = [ln for ln in r_sig.stdout.splitlines() if "unique matches" in ln]
                ok(last[-1].strip() if last else "eboot signatures matched")
            else:
                fail(f"eboot signature scan failed:\n{r_sig.stdout}\n{r_sig.stderr}")
                errors += 1

    print(f"=== Summary: {errors} error(s), {warnings} warning(s) ===")
    return 1 if errors else 0


if __name__ == "__main__":
    raise SystemExit(main())
