#!/usr/bin/env python3
"""SPDX-License-Identifier: MIT
Made by ClumsyPandali.
gta6_sigscan.py — masked AOB signature scanner for GTA VI eboot.bin.

Scans any decrypted PS5 GTA VI `eboot.bin` (ELF64) using the masked AOB byte
signatures in `database/signatures.json` and reports unique matches. It can write the
matched RVAs to a C header. The signatures come from v01.002.001 and have not been tried on
any other build; globals, struct layouts and build checks are not ported.

Pattern syntax: space-separated hex bytes; a wildcard byte is a single `?` (not `??`).

Usage:
  python3 tools/gta6_sigscan.py /path/to/eboot.bin
  python3 tools/gta6_sigscan.py /path/to/new_eboot.bin --emit-header ported_rvas.h
  python3 tools/gta6_sigscan.py /path/to/eboot.bin --filter hook
"""
from __future__ import annotations
import argparse
import json
import struct
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_SIGS = ROOT / "database" / "signatures.json"


def load_text_segment(elf_path: Path) -> tuple[bytes, int]:
    with elf_path.open("rb") as f:
        eh = f.read(64)
        if len(eh) < 64 or eh[:4] != b"\x7fELF":
            raise ValueError(f"Not an ELF file (decrypt the SELF first): {elf_path}")
        if eh[4] != 2:
            raise ValueError(f"Not an ELF64 file (EI_CLASS={eh[4]}): {elf_path}")
        if eh[5] != 1:
            raise ValueError(f"Not a little-endian ELF (EI_DATA={eh[5]}): {elf_path}")
        e_machine, = struct.unpack_from("<H", eh, 18)
        if e_machine != 62:
            raise ValueError(f"Not an x86-64 ELF (e_machine={e_machine}): {elf_path}")
        e_phoff, = struct.unpack_from("<Q", eh, 32)
        e_phentsize, e_phnum = struct.unpack_from("<HH", eh, 54)
        if e_phentsize < 56:
            raise ValueError(f"Bad program header size {e_phentsize}: {elf_path}")
        for i in range(e_phnum):
            f.seek(e_phoff + i * e_phentsize)
            ph = f.read(e_phentsize)
            if len(ph) < 56:
                raise ValueError(f"Truncated program header table: {elf_path}")
            p_type, p_flags, p_off, p_vaddr, _, p_filesz, _, _ = struct.unpack("<IIQQQQQQ", ph[:56])
            if p_type == 1 and (p_flags & 1):  # PT_LOAD | PF_X
                f.seek(p_off)
                blob = f.read(p_filesz)
                if len(blob) != p_filesz:
                    raise ValueError(f"Truncated executable segment: {elf_path}")
                return blob, p_vaddr
    raise ValueError(f"No executable PT_LOAD segment found in {elf_path}")


def scan_pattern(blob: bytes, base_vaddr: int, pattern: str) -> list[int]:
    toks = pattern.split()
    best_s = best_l = cur_s = cur_l = 0
    for i, t in enumerate(toks):
        if t != "?":
            if cur_l == 0:
                cur_s = i
            cur_l += 1
            if cur_l > best_l:
                best_s, best_l = cur_s, cur_l
        else:
            cur_l = 0
    if best_l == 0:
        return []
    anchor = bytes(int(toks[i], 16) for i in range(best_s, best_s + best_l))
    checks = [(i, int(t, 16)) for i, t in enumerate(toks) if t != "?"]
    plen = len(toks)
    blen = len(blob)

    hits: list[int] = []
    pos = 0
    while True:
        idx = blob.find(anchor, pos)
        if idx < 0:
            break
        pos = idx + 1
        start = idx - best_s
        if start < 0 or start + plen > blen:
            continue
        ok = True
        for off, val in checks:
            if blob[start + off] != val:
                ok = False
                break
        if ok:
            hits.append(start + base_vaddr)
            if len(hits) >= 4:
                break
    return hits


def main() -> int:
    ap = argparse.ArgumentParser(description="Scan decrypted GTA VI eboot.bin with masked AOB signatures")
    ap.add_argument("eboot", type=Path, help="Path to decrypted GTA VI eboot.bin (ELF64)")
    ap.add_argument("--sigs", type=Path, default=DEFAULT_SIGS, help="Path to signatures.json (wildcard byte = single ?)")
    ap.add_argument("--filter", default="", help="Optional substring filter on name/category")
    ap.add_argument("--emit-header", type=Path, default=None, help="Write resolved RVAs to a C header file")
    args = ap.parse_args()

    t0 = time.monotonic()
    try:
        sigs = json.loads(args.sigs.read_text(encoding="utf-8"))["signatures"]
    except (OSError, ValueError, KeyError, TypeError) as e:
        print(f"ERR: cannot load signatures from {args.sigs} ({e})", file=sys.stderr)
        return 2
    if args.filter:
        q = args.filter.lower()
        sigs = [s for s in sigs if q in s["name"].lower() or q in s.get("category", "").lower()]

    if not sigs:
        print(f"ERR: no signature matches --filter {args.filter!r}", file=sys.stderr)
        return 2

    try:
        blob, base_vaddr = load_text_segment(args.eboot)
    except (OSError, ValueError) as e:
        print(f"ERR: {e}", file=sys.stderr)
        return 2
    print(f"[gta6-sigscan] loaded {args.eboot.name} .text ({len(blob):,} bytes, base=0x{base_vaddr:x})")
    print(f"[gta6-sigscan] scanning {len(sigs)} masked AOB signatures...\n")

    ok_cnt = 0
    shifted_cnt = 0
    fail_cnt = 0
    resolved: list[tuple[str, int, str]] = []

    print(f"{'STATUS':8s} {'NAME':27s} {'FOUND RVA':12s} {'BASELINE':12s} {'DELTA':10s}")
    print("-" * 74)
    for s in sigs:
        try:
            hits = scan_pattern(blob, base_vaddr, s["pattern"])
            base_rva = int(s["rva_01002001"], 16)
            adj = int(s.get("match_offset", 0))
        except (KeyError, TypeError, ValueError) as e:
            print(f"ERR: bad signature {s.get('name')!r}: {e!r} (wildcards are a single '?')", file=sys.stderr)
            return 2
        if len(hits) == 1:
            found = hits[0] + adj
            delta = found - base_rva
            tag = "EXACT" if delta == 0 else "PORTED"
            if delta != 0:
                shifted_cnt += 1
            ok_cnt += 1
            resolved.append((s["name"], found, s.get("note", "")))
            print(f"{tag:8s} {s['name']:27s} 0x{found:08x}   0x{base_rva:08x}   {delta:+d}")
        elif len(hits) == 0:
            fail_cnt += 1
            print(f"{'MISS':8s} {s['name']:27s} {'(none)':12s} 0x{base_rva:08x}   -")
        else:
            fail_cnt += 1
            print(f"{'AMBIG':8s} {s['name']:27s} ({len(hits)}+ hits)   0x{base_rva:08x}   -")

    dt = time.monotonic() - t0
    print("-" * 74)
    print(f"[gta6-sigscan] {ok_cnt}/{len(sigs)} unique matches ({shifted_cnt} shifted, {fail_cnt} failed) in {dt:.2f}s")

    if args.emit_header:
        hdr = [
            "/* Auto-generated by gta6_sigscan.py */",
            "#pragma once",
            "",
        ]
        for name, rva, note in resolved:
            safe_note = note.replace("*/", "* /")  # kept out of the f-string: Python < 3.12
            hdr.append(f"#define G6_PORT_{name:27s} 0x{rva:08X}u /* {safe_note} */")
        try:
            args.emit_header.write_text("\n".join(hdr) + "\n", encoding="utf-8")
        except OSError as e:
            print(f"ERR: cannot write {args.emit_header} ({e})", file=sys.stderr)
            return 2
        if fail_cnt:
            print(f"WARN: {fail_cnt} unresolved signatures are missing from the header", file=sys.stderr)
        print(f"[gta6-sigscan] wrote {len(resolved)} resolved RVAs -> {args.emit_header}")

    return 0 if fail_cnt == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
