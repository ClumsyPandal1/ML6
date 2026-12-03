#!/usr/bin/env python3
"""SPDX-License-Identifier: MIT
Made by ClumsyPandali.
gta6_hash.py — GTA VI (RAGE 9 / PS5) Hash Calculator & Live Asset Checker.

Computes:
  1. 32-bit lowercase JOAAT (anim dicts, clips, bone filters, bones, speech, audio, UI types)
  2. 64-bit MurmurHash3-x64-128 low-64, seed 0 (ArchetypeMap models / props / vehicles / peds)

Also checks whether the Murmur3-64 value is listed in database/live_hashes.txt (archetypes
only; clips and dictionaries are not checked, use gta6_search.py clips for those).

Usage:
  python3 gta6_hash.py prop_am_com_cash_pile_pocket_01a
  python3 gta6_hash.py UpperBodyFeathered_Filter SKEL_R_HAND to_2h_landscape_generic_fp
  python3 gta6_hash.py --c-defines prop_am_drink_champagne_01a prop_am_playing_cards_02a
"""
import argparse
import os
import struct
import sys
from pathlib import Path

DB_DIR = Path(__file__).resolve().parent.parent / "database"


def joaat(s: str) -> int:
    h = 0
    for b in s.lower().encode("utf-8"):
        h = (h + b) & 0xFFFFFFFF
        h = (h + ((h << 10) & 0xFFFFFFFF)) & 0xFFFFFFFF
        h ^= (h >> 6)
    h = (h + ((h << 3) & 0xFFFFFFFF)) & 0xFFFFFFFF
    h ^= (h >> 11)
    h = (h + ((h << 15) & 0xFFFFFFFF)) & 0xFFFFFFFF
    return h


def _rotl64(x: int, r: int) -> int:
    return ((x << r) | (x >> (64 - r))) & 0xFFFFFFFFFFFFFFFF


def _fmix64(k: int) -> int:
    k ^= k >> 33
    k = (k * 0xFF51AFD7ED558CCD) & 0xFFFFFFFFFFFFFFFF
    k ^= k >> 33
    k = (k * 0xC4CEB9FE1A85EC53) & 0xFFFFFFFFFFFFFFFF
    k ^= k >> 33
    return k


def murmur3_x64_128_lo64(s: str, seed: int = 0) -> int:
    """RAGE 9 64-bit model/archetype hash: MurmurHash3-x64-128 low 64 bits (lowercase, seed 0)."""
    data = s.lower().encode("utf-8")
    length = len(data)
    nblocks = length // 16
    h1 = seed & 0xFFFFFFFFFFFFFFFF
    h2 = seed & 0xFFFFFFFFFFFFFFFF
    c1 = 0x87C37B91114253D5
    c2 = 0x4CF5AD432745937F

    for i in range(nblocks):
        k1, k2 = struct.unpack_from("<QQ", data, i * 16)
        k1 = (k1 * c1) & 0xFFFFFFFFFFFFFFFF
        k1 = _rotl64(k1, 31)
        k1 = (k1 * c2) & 0xFFFFFFFFFFFFFFFF
        h1 ^= k1
        h1 = _rotl64(h1, 27)
        h1 = (h1 + h2) & 0xFFFFFFFFFFFFFFFF
        h1 = (h1 * 5 + 0x52DCE729) & 0xFFFFFFFFFFFFFFFF

        k2 = (k2 * c2) & 0xFFFFFFFFFFFFFFFF
        k2 = _rotl64(k2, 33)
        k2 = (k2 * c1) & 0xFFFFFFFFFFFFFFFF
        h2 ^= k2
        h2 = _rotl64(h2, 31)
        h2 = (h2 + h1) & 0xFFFFFFFFFFFFFFFF
        h2 = (h2 * 5 + 0x38495AB5) & 0xFFFFFFFFFFFFFFFF

    tail = data[nblocks * 16:]
    k1 = 0
    k2 = 0
    tlen = len(tail)
    if tlen > 8:
        for i in range(tlen - 1, 7, -1):
            k2 = (k2 << 8) | tail[i]
        k2 = (k2 * c2) & 0xFFFFFFFFFFFFFFFF
        k2 = _rotl64(k2, 33)
        k2 = (k2 * c1) & 0xFFFFFFFFFFFFFFFF
        h2 ^= k2
    if tlen > 0:
        for i in range(min(tlen, 8) - 1, -1, -1):
            k1 = (k1 << 8) | tail[i]
        k1 = (k1 * c1) & 0xFFFFFFFFFFFFFFFF
        k1 = _rotl64(k1, 31)
        k1 = (k1 * c2) & 0xFFFFFFFFFFFFFFFF
        h1 ^= k1

    h1 ^= length
    h2 ^= length
    h1 = (h1 + h2) & 0xFFFFFFFFFFFFFFFF
    h2 = (h2 + h1) & 0xFFFFFFFFFFFFFFFF
    h1 = _fmix64(h1)
    h2 = _fmix64(h2)
    h1 = (h1 + h2) & 0xFFFFFFFFFFFFFFFF
    return h1


def load_live_hashes() -> set:
    p = DB_DIR / "live_hashes.txt"
    out = set()
    with p.open("r", encoding="utf-8", errors="ignore") as f:
        for line in f:
            tok = line.strip().split()
            if len(tok) >= 2 and tok[0] == "A":
                try:
                    out.add(int(tok[1], 16))
                except ValueError:
                    pass
            elif tok and tok[0].startswith("0x"):
                try:
                    out.add(int(tok[0], 16))
                except ValueError:
                    pass
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description="GTA VI (RAGE 9) JOAAT-32 & Murmur3-64 hasher; checks database/live_hashes.txt (archetypes only)")
    ap.add_argument("strings", nargs="+", help="Strings to hash")
    ap.add_argument("--c-defines", action="store_true", help="Emit C #define macros (model vs JOAAT is guessed from live_hashes.txt and the name prefix)")
    args = ap.parse_args()

    try:
        live = load_live_hashes()
    except OSError as e:
        live = None
        print(f"WARN: cannot read live_hashes.txt, presence not checked ({e})", file=sys.stderr)
    for s in args.strings:
        j = joaat(s)
        m = murmur3_x64_128_lo64(s)
        in_live = live is not None and m in live
        if args.c_defines:
            ident = "".join(c.upper() if c.isalnum() else "_" for c in s)
            if in_live or s.lower().startswith(("prop_", "w_", "p_", "v_", "a_", "ig_", "cs_")):
                print(f"#define GTA6_MODEL_{ident:<36s} 0x{m:016x}ULL /* {s}{' [LIVE]' if in_live else ''} */")
            else:
                print(f"#define GTA6_HASH_{ident:<37s} 0x{j:08x}u /* {s} */")
        else:
            status = "not checked" if live is None else "in live_hashes.txt" if in_live else "not in live_hashes.txt"
            print(f"{s}")
            print(f"  JOAAT-32 : 0x{j:08x}")
            print(f"  Murmur64 : 0x{m:016x}ULL  ({status})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
