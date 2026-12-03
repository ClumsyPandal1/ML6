#!/usr/bin/env python3
"""SPDX-License-Identifier: MIT
Made by ClumsyPandali.
gta6_docgen.py — generate the Markdown API & asset references from database/*.json
and include/gta6/*.h. Never hand-edit the two generated files: change the source instead.

Generates:
  - docs/NATIVE_REFERENCE.md  (natives, engine functions/globals, struct layouts, header helpers, weather)
  - docs/ASSET_REFERENCE.md   (models, protagonists, weapon & weather hashes, bones, filters, memory budget)

Usage:
  python3 tools/gta6_docgen.py           # write both files
  python3 tools/gta6_docgen.py --check   # read-only: exit 1 if either file is stale
"""
from __future__ import annotations
import argparse
import json
import re
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DB = ROOT / "database"
DOCS = ROOT / "docs"
INC = ROOT / "include" / "gta6"


def load_json(name: str) -> dict:
    return json.loads((DB / name).read_text(encoding="utf-8"))


def header_defines(header: str, prefix: str) -> list[tuple[str, str, str]]:
    """(name, value, comment) for each `#define <prefix>...  <hex literal>`, in file order."""
    pat = re.compile(
        rf"^#define\s+({prefix}\w+)\s+(0x[0-9A-Fa-f]+)(?:u|ULL)?[ \t]*(?:/\*\s*(.*?)\s*\*/)?", re.M
    )
    return pat.findall((INC / header).read_text(encoding="utf-8"))


def header_functions(header: str) -> list[str]:
    """Prototype of each `static inline` helper, in file order."""
    text = (INC / header).read_text(encoding="utf-8")
    return [
        " ".join(m.split())
        for m in re.findall(r"^static inline ([^{;]+?\))\s*\{", text, re.M)
    ]


def md(text: object) -> str:
    return str(text).replace("|", "\\|")


def define_table(rows: list[tuple[str, str, str]]) -> list[str]:
    out = ["| SDK Constant | Value | Notes |", "|---|---|---|"]
    out += [f"| `{n}` | `{v}` | {md(c)} |" for n, v, c in rows]
    return out + [""]


def weather_table(wx_db: dict) -> list[str]:
    out = ["| Index | SDK Constant | Name | JOAAT Hash |", "|---|---|---|---|"]
    out += [
        f"| `{w['index']:02d}` | `G6_WEATHER_{w['name']}` | `{w['name']}` | `{w['joaat']}` |"
        for w in wx_db["verified_presets"]
    ]
    return out + [""]


def gen_native_reference() -> str:
    nat_db = load_json("natives_verified.json")
    wx_db = load_json("weather_types.json")
    cc = nat_db["calling_convention"]

    lines: list[str] = [
        "# GTA VI RAGE 9 Native & Engine Global Reference",
        "",
        f"> **Build:** `{nat_db['title_id']} v{nat_db['version']}`  ",
        "> **Auto-generated** from `database/natives_verified.json`, `database/weather_types.json` & `include/gta6/*.h` via `tools/gta6_docgen.py`. Do not edit by hand.",
        "",
        "## Calling Convention Summary",
        "",
        "| Property | Value |",
        "|---|---|",
        f"| Context Register | `{cc['ctx_reg']}` (`{cc['ctx_layout']}`) |",
        f"| Entity Handle Width | **{cc['handle_size_bytes']} bytes** (`{{ uint64_t lo, hi; }}`) |",
        f"| Vector3 Slot Width | **{cc['vec3_slot_bytes']} bytes** (`float[4]`, 16-byte return buffer required) |",
        f"| Angles / Headings Unit | **{cc['angles_unit'].upper()}** (`[0, 2*pi]`) |",
        f"| `TASK_SCRIPTED_ANIMATION` Blend | **{cc['anim_blend_unit'].upper()}** (e.g. `0.25f`) |",
        f"| Script Mutex RVA | `{cc['script_mutex_rva']}` (call natives on the script thread) |",
        "",
    ]

    live = sum(bool(n.get("live_tested")) for n in nat_db["natives"])
    total = len(nat_db["natives"])
    meta = nat_db["metadata"]
    lines += ["## How Far to Trust This Table", ""]
    lines += [f"- **{k.replace('_', ' ').capitalize()}:** {v}" for k, v in meta.items()]
    lines.append("")

    unsafe = [n for n in nat_db["natives"] if n.get("warning")]
    lines += ["## Natives Unsafe to Call Directly", ""]
    lines += [f"- **`{n['name']}` (`{n['rva']}`):** {n['warning']}" for n in unsafe]
    lines.append("")

    caution = [n for n in nat_db["natives"] if n.get("caution")]
    lines += ["## Natives With Preconditions", "", "Found by static audit. Not reproduced on a PS5.", ""]
    lines += [f"- **`{n['name']}` (`{n['rva']}`):** {n['caution']}" for n in caution]
    lines.append("")

    # Group natives by category
    by_cat: dict[str, list[dict]] = defaultdict(list)
    for n in nat_db["natives"]:
        by_cat[n.get("category", "misc")].append(n)

    lines.append(f"## Documented Natives ({total} Total — {live} live-tested, {total - live} static disassembly; names are behavioral)")
    lines.append("")
    cat_order = [
        "player", "duo", "group", "wanted", "entity", "physics", "ped", "vehicle", "weapon",
        "inventory", "task", "anim", "object", "streaming", "world", "time", "clock",
        "weather", "waypoint", "camera", "ui", "uiapp", "uiprompt", "databinding",
        "audio", "pad", "misc",
    ]
    seen_cats = set()
    ordered_cats = [c for c in cat_order if c in by_cat] + sorted(
        c for c in by_cat if c not in cat_order
    )

    for cat in ordered_cats:
        if cat in seen_cats:
            continue
        seen_cats.add(cat)
        items = by_cat[cat]
        lines.append(f"### `{cat.upper()}` ({len(items)})")
        lines.append("")
        lines.append("| Native | RVA | Native Hash | Args | Return | Live Tested |")
        lines.append("|---|---|---|---|---|---|")
        for n in items:
            tested = "Yes" if n.get("live_tested") else "Static"
            if n.get("warning"):
                tested += " (**unsafe directly**, see above)"
            elif n.get("caution"):
                tested += " (precondition, see above)"
            nhash = f"`{n['hash']}`" if n.get("hash") else ""
            lines.append(
                f"| `{n['name']}` | `{n['rva']}` | {nhash} | {md(n.get('args', ''))}{' *' + md(n['note']) + '*' if n.get('note') else ''} | `{md(n.get('ret', ''))}` | {tested} |"
            )
        lines.append("")

    # Direct C++ Engine Functions
    lines.append(f"## Direct C++ Engine Functions ({len(nat_db['direct_engine_functions'])})")
    lines.append("")
    lines.append("| Function | RVA | Signature | Live Tested |")
    lines.append("|---|---|---|---|")
    for fn in nat_db["direct_engine_functions"]:
        tested = "Yes" if fn.get("live_tested") else "Static"
        sig = str(fn.get("sig", "")).replace("|", "\\|")
        note = f" {md(fn['note'])}" if fn.get("note") else ""
        lines.append(f"| `{fn['name']}` | `{fn['rva']}` | `{sig}`{note} | {tested} |")
    lines.append("")

    # Engine Globals
    lines.append(f"## Documented Engine Globals ({len(nat_db['engine_globals'])})")
    lines.append("")
    lines.append("| Symbol | RVA | Type / Layout |")
    lines.append("|---|---|---|")
    for g in nat_db["engine_globals"]:
        t = str(g.get("type", "")).replace("|", "\\|")
        lines.append(f"| `{g['name']}` | `{g['rva']}` | `{t}` |")
    lines.append("")

    # Struct layouts
    lines += ["## Documented Struct Offsets (static disassembly)", ""]
    for st in nat_db["struct_layouts"]:
        lines += [f"### `{st['struct']}` (offsets from `{st['base']}`)", ""]
        lines += ["| Field | Offset | Type | Notes |", "|---|---|---|---|"]
        lines += [
            f"| `{f['field']}` | `{st['base']} + {f['offset']}` | `{f['type']}` | {md(f['notes'])} |"
            for f in st["fields"]
        ]
        lines.append("")

    # UI app & settings page hashes
    lines += ["## UI App & Settings Page Hashes (`natives.h`, `ui_apps.h`)", ""]
    lines += define_table(
        header_defines("natives.h", "G6_UIAPP_") + header_defines("ui_apps.h", "G6_SETTINGS_PAGE_")
    )

    # Inline helpers, straight from the headers
    lines += ["## SDK Header Helpers", "", "All are included by `<gta6/sdk.h>`.", ""]
    for header, title in (
        ("natives.h", "Native wrappers"),
        ("weapons.h", "Weapons, inventory & Weapon Wheel renaming"),
        ("protagonists.h", "Jason, Lucia & duo manager"),
        ("ui_apps.h", "CUIAppMgr queries & UIPROMPT"),
        ("pools.h", "RAGE 9 entity pools, packed coords, GUID handles & script globals"),
        ("draw2d.h", "2D quads, sprites, crosshairs, bars & micro-font HUD"),
        ("fiber.h", "Stackful cooperative Script Fibers"),
        ("handling.h", "CHandlingDataMgr, FPS globals & Tier-1 fiDeviceRelative mount"),
        ("mesh_swap.h", "Runtime PS5 RAGE 9 custom 3D mesh (.g6mesh) GPU swapper"),
        ("sim.h", "Pause-safe timers, RNG & distance"),
    ):
        lines += [f"### `{header}`: {title}", "", "```c"]
        lines += [f"{fn};" for fn in header_functions(header)]
        lines += ["```", ""]

    # Live Weather Presets
    lines.append(
        f"## Weather Hashes ({len(wx_db['verified_presets'])} of {wx_db['total_live_weather_types']} CWeather table entries; SET_WEATHER_TYPE is static-only)"
    )
    lines += ["", f"> {wx_db['note']}", ""]
    lines += weather_table(wx_db)

    return "\n".join(lines)


def gen_asset_reference() -> str:
    props = load_json("props_catalog.json")
    bones = load_json("bones_and_filters.json")
    clips = load_json("clips_catalog.json")
    mem = load_json("memory_map.json")
    wx_db = load_json("weather_types.json")

    cur = props["curated_live_verified"]
    total_curated = sum(len(v) for v in cur.values())

    lines: list[str] = [
        "# GTA VI Asset, Skeleton & Memory Reference",
        "",
        f"> **Build:** `{props['title_id']} v{props['version']}`  ",
        f"> **Model Hash Algorithm:** `{props['hash_algorithm']}`  ",
        f"> **Archetype Hashes Found in Memory:** `{props['total_live_archetypes']:,}` (`database/live_hashes.txt`)  ",
        f"> **Clip Dictionaries Found in Memory:** `{clips['summary']['total_dicts']:,}` dicts / `{clips['summary']['total_clips']:,}` clips (`database/live_clip_dicts.txt`); `{clips['summary']['clips_with_corrupt_names']:,}` clip names are corrupt and `{clips['summary']['dicts_with_no_clips']:,}` dicts list no clips",
        "",
        "Use `python3 tools/gta6_search.py {clips,props,natives,bones,memory} <keyword>` to search the databases.",
        "",
        f"## Curated Models ({total_curated} entries)",
        "",
        "Every hash is in the live archetype dump. That shows the archetype was resident, not that it spawns or drives.",
        "",
    ]

    section_titles = {
        "cash": "Cash & Bill Props",
        "luxury_and_handheld": "Luxury & Handheld Props",
        "weapons": "Melee & Thrown Weapon Models",
        "story_peds": "Story & Cutscene Ped Models",
        "vehicles_top": "Top Vice City Vehicles",
    }

    for key, title in section_titles.items():
        items = cur.get(key, [])
        lines.append(f"### {title} ({len(items)})")
        lines.append("")
        lines.append("| Model Name | MurmurHash3-64 | Notes |")
        lines.append("|---|---|---|")
        for it in items:
            note = str(it.get("notes", "")).replace("|", "\\|")
            lines.append(f"| `{it['name']}` | `{it['hash']}` | {note} |")
        lines.append("")

    lines += ["## Protagonists: Jason & Lucia (`protagonists.h`)", ""]
    lines += define_table(
        header_defines("protagonists.h", "G6_CHAR_") + header_defines("protagonists.h", "G6_MODEL_")
    )
    lines += [
        "## Weapon Wheel Groups & 32-bit Weapon Hashes (`weapons.h`)",
        "",
        "Weapon natives take these 32-bit JOAAT hashes, not the 64-bit `G6_WPN_*` prop models in `models.h`. `G6_WPN_HASH_SPEARGUN` (`0x9C7767FE`) was live-verified in `CItemInfo` on PS5; other `G6_WPN_HASH_*` values are code-referenced constants.",
        "",
    ]
    for prefix in ("G6_GROUP_", "G6_WPN_HASH_", "G6_LOADOUT_"):
        lines += define_table(header_defines("weapons.h", prefix))
    lines += [f"## Weather Hashes ({len(wx_db['verified_presets'])} found in the live CWeather table)", "", "`SET_WEATHER_TYPE` itself is static-only: no weather change has been confirmed on a PS5.", ""]
    lines += weather_table(wx_db)

    # Frame Filters
    fd = bones["filter_dict"]
    lines.append(f"## Animation Frame Filters (`{fd['name']}` = `{fd['hash']}`)")
    lines.append("")
    lines.append("| Filter Name | JOAAT Hash | Notes |")
    lines.append("|---|---|---|")
    for f in bones["frame_filters"]:
        note = str(f.get("notes", "")).replace("|", "\\|")
        lines.append(f"| `{f['name']}` | `{f['hash']}` | {note} |")
    lines.append("")

    # Skeleton Bones
    lines.append(f"## Core Skeleton Bones ({len(bones['skeleton_bones'])} curated)")
    lines += ["", "Names and hashes come from static analysis. `FACIAL_*` hashes match the `FACIAL_C_*` names below, not the shortened macro names in `bones.h`."]
    lines.append("")
    lines.append("| Bone Name | JOAAT Hash | Group |")
    lines.append("|---|---|---|")
    for b in bones["skeleton_bones"]:
        lines.append(f"| `{b['name']}` | `{b['hash']}` | `{b.get('group', '')}` |")
    lines.append("")

    # Safe Memory Summary
    cave_sum = mem["executable_code_caves"]["summary"]
    lines.append("## Memory Budget Summary")
    lines.append("")
    lines.append(
        f"- **Catalogued boot-only `.ctors` code caves:** `{cave_sum['combined_clean_kib']}` KiB (`{cave_sum['combined_clean_bytes']:,}` bytes, static analysis). {cave_sum['tier_b']}"
    )
    lines.append("- **RW memory:** `496 KiB` static `.bss` range (`0x0E068000..0x0E0E4000`) inside the coredump scratch buffer (`256 KiB` plugin arena + `16 KiB` Settings UI/G6SB + `8 KiB` Hub v7 state at `0x0E0AC000..0x0E0AE000`). No direct code references were found, but the crash handler reads that buffer: do not submit crash reports.")
    # 184,304 B across the 16 G6_SLOT_MEM entries in loader/src/gta6_modloader.c
    lines.append("- **Loader capacity:** Hub (`16 KiB` XOM + `8 KiB` RW + `16 KiB` Settings UI/G6SB) + 16 plugin slots (`180 KiB` XOM + `256 KiB` RW). Up to 14 plugins have been built and tested together.")
    lines.append("")

    return "\n".join(lines)


def main() -> int:
    ap = argparse.ArgumentParser(description="Generate docs/NATIVE_REFERENCE.md and docs/ASSET_REFERENCE.md")
    ap.add_argument("--check", action="store_true", help="Write nothing; exit 1 if a generated file is stale")
    args = ap.parse_args()
    try:
        generated = {"NATIVE_REFERENCE.md": gen_native_reference(), "ASSET_REFERENCE.md": gen_asset_reference()}
    except (OSError, ValueError, KeyError, TypeError) as e:
        print(f"ERR: cannot generate docs ({e!r})", file=sys.stderr)
        return 2

    stale = 0
    for name, text in generated.items():
        path = DOCS / name
        try:
            if args.check:
                ok = path.is_file() and path.read_text(encoding="utf-8") == text
                stale += not ok
                print(f"[gta6-docgen] {name}: {'up to date' if ok else 'STALE (run python3 tools/gta6_docgen.py)'}")
            else:
                DOCS.mkdir(parents=True, exist_ok=True)
                path.write_text(text, encoding="utf-8")
                print(f"[gta6-docgen] wrote {path} ({len(text):,} chars)")
        except OSError as e:
            print(f"ERR: {path}: {e}", file=sys.stderr)
            return 2
    return 1 if stale else 0


if __name__ == "__main__":
    raise SystemExit(main())
