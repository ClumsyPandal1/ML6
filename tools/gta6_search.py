#!/usr/bin/env python3
"""SPDX-License-Identifier: MIT
Made by ClumsyPandali.
gta6_search.py — Search the GTA VI ModSupport databases.

Searches:
  - clips       : database/live_clip_dicts.txt (1,917 dicts / 3,511 resident clips)
  - props       : database/props_catalog.json (cracked live ArchetypeMap props/models)
  - models      : alias for props (vehicles, peds, props, weapons in props_catalog.json)
  - natives     : database/natives_verified.json (documented natives; names are behavioral)
  - all_natives : database/natives_ppsa38500_01002001.json (all 6,828 dumped hash/RVA pairs)
  - bones       : database/bones_and_filters.json (skeleton bones & 0x6F0783F5 filters)
  - memory      : database/memory_map.json

Exit codes: 0 = searched (even with no match), 2 = bad arguments or unreadable database.

Usage:
  python3 gta6_search.py clips _fp
  python3 gta6_search.py clips dance
  python3 gta6_search.py models banshee
  python3 gta6_search.py props cash
  python3 gta6_search.py natives first_person
  python3 gta6_search.py all_natives 0x06b7f960
  python3 gta6_search.py bones hand
"""
import argparse
import json
import sys
from pathlib import Path

DB_DIR = Path(__file__).resolve().parent.parent / "database"


def search_clips(query: str, limit: int) -> None:
    p = DB_DIR / "live_clip_dicts.txt"
    q = query.lower()
    cur_dict = ""
    hits = 0
    with p.open("r", encoding="utf-8", errors="ignore") as f:
        for line in f:
            s = line.strip()
            if s.startswith("D "):
                parts = s.split(None, 3)
                dhash = parts[1] if len(parts) > 1 else ""
                dname = parts[3] if len(parts) > 3 else "<unnamed>"
                cur_dict = f"0x{dhash} ({dname})"
                if q in s.lower():
                    print(f"[DICT] {cur_dict}")
                    hits += 1
            elif s.startswith("C "):
                if q in s.lower() or q in cur_dict.lower():
                    parts = s.split(None, 3)
                    chash = parts[1] if len(parts) > 1 else ""
                    dur = parts[2] if len(parts) > 2 else ""
                    cname = parts[3] if len(parts) > 3 else ""
                    print(f"  {cur_dict}  ::  0x{chash}  {dur}s  {cname}")
                    hits += 1
            if hits >= limit:
                print(f"... (showing first {limit} matches; pass --limit to see more)")
                break
    if hits == 0:
        print(f"No clip matches for '{query}'")


def search_json(fname: str, query: str, limit: int) -> None:
    p = DB_DIR / fname
    data = json.loads(p.read_text(encoding="utf-8"))
    q = query.lower()
    hits = 0

    def walk(obj, prefix=""):
        nonlocal hits
        if hits >= limit:
            return
        if isinstance(obj, list):
            for item in obj:
                if hits >= limit:
                    return
                txt = json.dumps(item)
                if q in txt.lower():
                    print(f"{prefix}{txt}")
                    hits += 1
        elif isinstance(obj, dict):
            for k, v in obj.items():
                if hits >= limit:
                    return
                if isinstance(v, (dict, list)):
                    walk(v, prefix=f"[{k}] ")
                elif q in k.lower() or q in str(v).lower():
                    print(f"{prefix}{k}: {v}")
                    hits += 1

    walk(data)
    if hits == 0:
        print(f"No matches in {fname} for '{query}'")


def positive_int(text: str) -> int:
    value = int(text)
    if value <= 0:
        raise argparse.ArgumentTypeError("must be at least 1")
    return value


def main() -> int:
    ap = argparse.ArgumentParser(description="Search the ML6 SDK asset & native databases")
    ap.add_argument("category", choices=["clips", "props", "models", "natives", "all_natives", "bones", "memory"])
    ap.add_argument("query", help="Substring or hex hash to search")
    ap.add_argument("--limit", type=positive_int, default=40)
    args = ap.parse_args()

    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(errors="replace")
    files = {
        "props": "props_catalog.json",
        "models": "props_catalog.json",
        "natives": "natives_verified.json",
        "all_natives": "natives_ppsa38500_01002001.json",
        "bones": "bones_and_filters.json",
        "memory": "memory_map.json",
    }
    try:
        if args.category == "clips":
            search_clips(args.query, args.limit)
        else:
            search_json(files[args.category], args.query, args.limit)
    except (OSError, ValueError) as e:  # ValueError: invalid JSON or encoding
        print(f"ERR: cannot read the {args.category} database ({e})", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
