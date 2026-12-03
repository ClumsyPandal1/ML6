#!/usr/bin/env python3
"""SPDX-License-Identifier: MIT
Made by ClumsyPandali.
gta6_patch.py — Authoring compiler, validator, and multi-update AOB porter for
ML6 Core drop-in .g6patch files.

Subcommands:
  validate <file.g6patch> [--eboot eboot.bin] [--memmap database/memory_map.json]
  compile  <recipe.g6patch.in> --eboot eboot.bin --build PPSA38500_01002001 -o out.g6patch
  port     <recipe.g6patch.in> --eboot new_eboot.bin --build PPSA38500_NEW -o out.g6patch
  inspect  <file.g6patch>

Supported write operations (all require exact orig= bytes in compiled .g6patch files):
  hex:<HEX>       raw little-endian bytes (e.g. hex:9090909090)
  f32:<FLOAT>     IEEE-754 single-precision float (rejects NaN/Inf)
  u32:<UINT>      unsigned 32-bit integer (decimal or 0x...)
  i32:<INT>       signed 32-bit integer (decimal or -...)
  u64:<UINT>      unsigned 64-bit integer (decimal or 0x...)
  nop:<N>         N bytes of 0x90 (1..256)
  ret             C3 (1 byte)
  ret0            31 C0 C3 (3 bytes: xor eax,eax; ret)
  ret1            B8 01 00 00 00 C3 (6 bytes: mov eax,1; ret)
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
import struct
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Dict, List, Optional, Tuple

MAX_FILE_BYTES = 64 * 1024
MAX_WRITES = 64
MAX_PATCH_LEN = 256

REQUIRED_META = ("format", "id", "build", "name", "author", "version", "description", "category", "toggle", "default")
VALID_TOGGLES = ("none", "rw", "daemon")
VALID_DEFAULTS = ("off", "on")

# Protected RVA ranges [start, end) for PPSA38500 v01.002.001 (supplemented by memory_map.json)
CORE_PROTECTED: List[Tuple[int, int, str]] = [
    (0x04790000, 0x04794000, "Hub XOM cave"),
    (0x0E068000, 0x0E0A8000, "Plugin RW arena"),
    (0x0E0A8000, 0x0E0AC000, "Hub Settings UI & G6SB"),
    (0x0E0AC000, 0x0E0AE000, "Hub v7 state BSS"),
    (0x08412402, 0x08412409, "Hub PAD hook"),
    (0x06C7C29B, 0x06C7C2A0, "Hub SCRIPT1 hook"),
    (0x06C7C1FB, 0x06C7C200, "Hub SCRIPT2 hook"),
    (0x01F6B340, 0x01F6B346, "Hub TextDb::Find hook"),
    (0x052BF070, 0x052BF075, "Hub Settings Populate hook"),
    (0x051D2470, 0x051D2475, "Hub Settings MODS Tab hook"),
]


@dataclass
class ElfSegment:
    vaddr: int
    filesz: int
    memsz: int
    offset: int
    flags: int

    @property
    def is_exec(self) -> bool:
        return bool(self.flags & 1)

    @property
    def is_write(self) -> bool:
        return bool(self.flags & 2)


@dataclass
class PatchWrite:
    rva: int
    op_raw: str
    patch_bytes: bytes
    orig_bytes: bytes
    segment: str
    line_no: int
    aob_ref: Optional[str] = None


def load_elf_segments(eboot_path: Path) -> Tuple[bytes, List[ElfSegment], str]:
    data = eboot_path.read_bytes()
    if len(data) < 64 or data[:4] != b"\x7fELF":
        raise ValueError(f"{eboot_path} is not a valid ELF file")
    if data[4] != 2 or data[5] != 1:
        raise ValueError(f"{eboot_path} is not little-endian ELF64")
    e_machine = struct.unpack_from("<H", data, 18)[0]
    if e_machine != 62:
        raise ValueError(f"{eboot_path} is not x86-64 (e_machine={e_machine})")
    e_phoff = struct.unpack_from("<Q", data, 32)[0]
    e_phentsize, e_phnum = struct.unpack_from("<HH", data, 54)
    if e_phentsize < 56 or e_phoff + e_phentsize * e_phnum > len(data):
        raise ValueError("corrupt ELF program headers")
    segs: List[ElfSegment] = []
    for i in range(e_phnum):
        p_type, p_flags, p_offset, p_vaddr, _p_paddr, p_filesz, p_memsz, _p_align = struct.unpack_from(
            "<IIQQQQQQ", data, e_phoff + i * e_phentsize
        )
        if p_type == 1:  # PT_LOAD
            if p_offset + p_filesz > len(data):
                raise ValueError(f"PT_LOAD[{i}] exceeds file length")
            segs.append(ElfSegment(p_vaddr, p_filesz, p_memsz, p_offset, p_flags))
    digest = hashlib.sha256(data).hexdigest()
    return data, segs, digest


def elf_read_va(data: bytes, segs: List[ElfSegment], rva: int, length: int) -> Tuple[Optional[bytes], Optional[ElfSegment]]:
    for seg in segs:
        if seg.vaddr <= rva and rva + length <= seg.vaddr + seg.memsz:
            rel = rva - seg.vaddr
            if rel + length <= seg.filesz:
                off = seg.offset + rel
                return data[off : off + length], seg
            # BSS tail (file has no bytes; zero-initialized at boot)
            return None, seg
    return None, None


def encode_op(op_str: str) -> bytes:
    s = op_str.strip()
    if s == "ret":
        return b"\xc3"
    if s == "ret0":
        return b"\x31\xc0\xc3"
    if s == "ret1":
        return b"\xb8\x01\x00\x00\x00\xc3"
    if ":" not in s:
        raise ValueError(f"unknown operation '{s}'")
    kind, val = s.split(":", 1)
    kind = kind.strip().lower()
    val = val.strip()
    if kind == "hex":
        cleaned = val.replace(" ", "")
        if not cleaned or (len(cleaned) & 1) != 0:
            raise ValueError(f"invalid hex payload '{val}'")
        raw = bytes.fromhex(cleaned)
    elif kind == "f32":
        f = float(val)
        if not math.isfinite(f):
            raise ValueError(f"non-finite f32 '{val}'")
        raw = struct.pack("<f", f)
    elif kind == "u32":
        v = int(val, 0)
        if not (0 <= v <= 0xFFFFFFFF):
            raise ValueError(f"u32 out of range: {val}")
        raw = struct.pack("<I", v)
    elif kind == "i32":
        v = int(val, 0)
        if not (-0x80000000 <= v <= 0x7FFFFFFF):
            raise ValueError(f"i32 out of range: {val}")
        raw = struct.pack("<i", v)
    elif kind == "u64":
        v = int(val, 0)
        if not (0 <= v <= 0xFFFFFFFFFFFFFFFF):
            raise ValueError(f"u64 out of range: {val}")
        raw = struct.pack("<Q", v)
    elif kind == "nop":
        n = int(val, 0)
        if not (1 <= n <= MAX_PATCH_LEN):
            raise ValueError(f"nop count out of range (1..{MAX_PATCH_LEN}): {n}")
        raw = b"\x90" * n
    else:
        raise ValueError(f"unsupported op kind '{kind}'")
    if len(raw) == 0 or len(raw) > MAX_PATCH_LEN:
        raise ValueError(f"patch length {len(raw)} out of range (1..{MAX_PATCH_LEN})")
    return raw


def parse_hex_exact(s: str) -> bytes:
    cleaned = s.strip().replace(" ", "")
    if not cleaned or (len(cleaned) & 1) != 0:
        raise ValueError(f"invalid orig hex '{s}'")
    return bytes.fromhex(cleaned)


def load_protected_ranges(memmap_path: Optional[Path]) -> List[Tuple[int, int, str]]:
    ranges = list(CORE_PROTECTED)
    if memmap_path and memmap_path.is_file():
        mm = json.loads(memmap_path.read_text(encoding="utf-8"))
        for slot in mm.get("plugin_caves", []):
            start = int(slot["rva"], 16) if isinstance(slot["rva"], str) else int(slot["rva"])
            size = int(slot["size"])
            ranges.append((start, start + size, f"Plugin cave {slot.get('name', slot.get('slot', '?'))}"))
        for cm in mm.get("reserved_community_mods", []):
            for key in ("code_rva", "bss_rva"):
                if key in cm and cm[key]:
                    rva = int(cm[key], 16) if isinstance(cm[key], str) else int(cm[key])
                    sz_key = "code_size" if key == "code_rva" else "bss_size"
                    sz = int(cm.get(sz_key, 0x4000))
                    ranges.append((rva, rva + sz, f"Community mod {cm.get('name', '?')} ({key})"))
    return ranges


def scan_aob(data: bytes, segs: List[ElfSegment], seg_kind: str, pattern: str) -> List[int]:
    tokens = pattern.strip().split()
    if not tokens:
        raise ValueError("empty AOB pattern")
    pat_b: List[int] = []
    mask_b: List[int] = []
    for tok in tokens:
        if tok in ("?", "??"):
            pat_b.append(0)
            mask_b.append(0)
        else:
            pat_b.append(int(tok, 16))
            mask_b.append(0xFF)
    plen = len(pat_b)
    # Find longest fixed anchor for fast scanning
    anchor_idx = next((i for i, m in enumerate(mask_b) if m == 0xFF), -1)
    if anchor_idx < 0:
        raise ValueError("AOB pattern has no fixed bytes")
    anchor = pat_b[anchor_idx]

    hits: List[int] = []
    for seg in segs:
        if seg_kind == "text" and not seg.is_exec:
            continue
        if seg_kind == "rw" and not seg.is_write:
            continue
        blob = data[seg.offset : seg.offset + seg.filesz]
        pos = anchor_idx
        end = len(blob) - (plen - anchor_idx)
        while pos <= end:
            idx = blob.find(anchor, pos, end + 1)
            if idx < 0:
                break
            start = idx - anchor_idx
            ok = True
            for j in range(plen):
                if mask_b[j] and blob[start + j] != pat_b[j]:
                    ok = False
                    break
            if ok:
                hits.append(seg.vaddr + start)
            pos = idx + 1
    return hits


def parse_g6patch(text: str, allow_aob: bool = False) -> Tuple[Dict[str, str], List[PatchWrite], Dict[str, Dict[str, str]]]:
    if "\x00" in text:
        raise ValueError("NUL byte found in .g6patch")
    meta: Dict[str, str] = {}
    writes: List[PatchWrite] = []
    aobs: Dict[str, Dict[str, str]] = {}
    section: Optional[str] = None
    seen_sections = set()

    for line_no, raw in enumerate(text.splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#") or line.startswith(";"):
            continue
        if line.startswith("[") and line.endswith("]"):
            sec = line[1:-1].strip()
            if sec in seen_sections:
                raise ValueError(f"line {line_no}: duplicate section [{sec}]")
            seen_sections.add(sec)
            section = sec
            if sec.startswith("aob."):
                if not allow_aob:
                    raise ValueError(f"line {line_no}: authoring section [{sec}] not allowed in compiled .g6patch")
                aobs[sec[4:]] = {}
            elif sec not in ("g6patch", "writes"):
                raise ValueError(f"line {line_no}: unknown section [{sec}]")
            continue
        if section is None:
            raise ValueError(f"line {line_no}: key outside section")
        if "=" not in line:
            raise ValueError(f"line {line_no}: expected key=value")
        k, v = line.split("=", 1)
        k = k.strip()
        v = v.strip()
        if section == "g6patch":
            if k in meta:
                raise ValueError(f"line {line_no}: duplicate metadata key '{k}'")
            meta[k] = v
        elif section.startswith("aob."):
            aobs[section[4:]][k] = v
        elif section == "writes":
            parts = [p.strip() for p in v.split("|")]
            op_raw = parts[0]
            patch_bytes = encode_op(op_raw)
            attrs: Dict[str, str] = {}
            for p in parts[1:]:
                if "=" not in p:
                    raise ValueError(f"line {line_no}: bad attribute '{p}'")
                ak, av = p.split("=", 1)
                ak = ak.strip().lower()
                if ak in attrs:
                    raise ValueError(f"line {line_no}: duplicate attribute '{ak}'")
                attrs[ak] = av.strip()
            seg = attrs.get("segment", "").lower()
            if seg not in ("text", "rw"):
                raise ValueError(f"line {line_no}: segment must be 'text' or 'rw'")
            if k.startswith("aob:"):
                if not allow_aob:
                    raise ValueError(f"line {line_no}: unresolved aob target '{k}' in compiled .g6patch")
                aob_ref = k[4:].strip()
                orig_bytes = parse_hex_exact(attrs["orig"]) if "orig" in attrs else b""
                writes.append(PatchWrite(0, op_raw, patch_bytes, orig_bytes, seg, line_no, aob_ref=aob_ref))
            else:
                rva = int(k, 0)
                if rva <= 0 or rva > 0xFFFFFFFF:
                    raise ValueError(f"line {line_no}: invalid RVA '{k}'")
                if "orig" not in attrs:
                    raise ValueError(f"line {line_no}: mandatory orig= missing")
                orig_bytes = parse_hex_exact(attrs["orig"])
                if len(orig_bytes) != len(patch_bytes):
                    raise ValueError(
                        f"line {line_no}: orig length ({len(orig_bytes)}) != patch length ({len(patch_bytes)})"
                    )
                writes.append(PatchWrite(rva, op_raw, patch_bytes, orig_bytes, seg, line_no))

    for req in REQUIRED_META:
        if req not in meta or not meta[req]:
            raise ValueError(f"missing required [g6patch] key '{req}'")
    if meta["format"] != "1":
        raise ValueError(f"unsupported format={meta['format']} (expected 1)")
    if meta["toggle"] not in VALID_TOGGLES:
        raise ValueError(f"toggle must be one of {VALID_TOGGLES}")
    if meta["default"] not in VALID_DEFAULTS:
        raise ValueError(f"default must be one of {VALID_DEFAULTS}")
    if not writes:
        raise ValueError("[writes] section has no patch entries")
    if len(writes) > MAX_WRITES:
        raise ValueError(f"too many writes ({len(writes)} > {MAX_WRITES})")
    if meta["toggle"] == "rw":
        if len(writes) != 1 or writes[0].segment != "rw" or len(writes[0].patch_bytes) not in (4, 8):
            raise ValueError("toggle=rw requires exactly 1 naturally aligned 4- or 8-byte rw write")
    return meta, writes, aobs


def validate_writes(
    meta: Dict[str, str],
    writes: List[PatchWrite],
    protected: List[Tuple[int, int, str]],
    eboot: Optional[Tuple[bytes, List[ElfSegment], str]] = None,
) -> None:
    seen: List[Tuple[int, int, int]] = []
    for w in writes:
        lo, hi = w.rva, w.rva + len(w.patch_bytes)
        if meta["toggle"] == "rw" and (lo % len(w.patch_bytes)) != 0:
            raise ValueError(f"line {w.line_no}: toggle=rw RVA 0x{lo:x} is not {len(w.patch_bytes)}-byte aligned")
        for p_lo, p_hi, label in protected:
            if lo < p_hi and hi > p_lo:
                raise ValueError(
                    f"line {w.line_no}: write [0x{lo:x}, 0x{hi:x}) overlaps protected region '{label}' [0x{p_lo:x}, 0x{p_hi:x})"
                )
        for s_lo, s_hi, s_line in seen:
            if lo < s_hi and hi > s_lo:
                raise ValueError(
                    f"line {w.line_no}: write [0x{lo:x}, 0x{hi:x}) overlaps write on line {s_line} [0x{s_lo:x}, 0x{s_hi:x})"
                )
        seen.append((lo, hi, w.line_no))

        if eboot is not None:
            data, segs, _ = eboot
            actual, seg = elf_read_va(data, segs, w.rva, len(w.orig_bytes))
            if seg is None:
                raise ValueError(f"line {w.line_no}: RVA 0x{w.rva:x} does not fall inside any PT_LOAD segment")
            if w.segment == "text" and not seg.is_exec:
                raise ValueError(f"line {w.line_no}: segment=text but RVA 0x{w.rva:x} is not executable")
            if w.segment == "rw" and not seg.is_write:
                raise ValueError(f"line {w.line_no}: segment=rw but RVA 0x{w.rva:x} is not writable")
            if actual is not None and actual != w.orig_bytes:
                raise ValueError(
                    f"line {w.line_no}: orig mismatch at 0x{w.rva:x}: expected {w.orig_bytes.hex().upper()}, "
                    f"eboot has {actual.hex().upper()}"
                )


def resolve_aob_writes(
    writes: List[PatchWrite], aobs: Dict[str, Dict[str, str]], data: bytes, segs: List[ElfSegment]
) -> List[PatchWrite]:
    resolved: List[PatchWrite] = []
    for w in writes:
        if not w.aob_ref:
            resolved.append(w)
            continue
        if w.aob_ref not in aobs:
            raise ValueError(f"line {w.line_no}: unknown aob reference '{w.aob_ref}'")
        spec = aobs[w.aob_ref]
        seg_kind = spec.get("segment", "text").lower()
        hits = scan_aob(data, segs, seg_kind, spec["pattern"])
        if len(hits) != 1:
            raise ValueError(
                f"aob.{w.aob_ref}: expected exactly 1 unique match, found {len(hits)}"
                + (f" ({', '.join(hex(h) for h in hits[:4])})" if hits else "")
            )
        base_va = hits[0] + int(spec.get("offset", "0"), 0)
        mode = spec.get("resolve", "match").lower()
        if mode == "match":
            rva = base_va
        elif mode in ("riprel32", "callrel32"):
            disp_off = int(spec.get("disp_offset", "1" if mode == "callrel32" else "3"), 0)
            ins_len = int(spec.get("ins_len", "5" if mode == "callrel32" else "7"), 0)
            raw_disp, _ = elf_read_va(data, segs, base_va + disp_off, 4)
            if raw_disp is None:
                raise ValueError(f"aob.{w.aob_ref}: cannot read displacement at 0x{base_va + disp_off:x}")
            disp = struct.unpack("<i", raw_disp)[0]
            rva = base_va + ins_len + disp + int(spec.get("target_offset", "0"), 0)
        else:
            raise ValueError(f"aob.{w.aob_ref}: unsupported resolve mode '{mode}'")

        actual, seg = elf_read_va(data, segs, rva, len(w.patch_bytes))
        if seg is None:
            raise ValueError(f"aob.{w.aob_ref}: resolved RVA 0x{rva:x} outside PT_LOAD")
        orig = w.orig_bytes
        if not orig:
            if actual is None:
                raise ValueError(f"aob.{w.aob_ref}: BSS target 0x{rva:x} requires explicit orig= bytes")
            orig = actual
        if len(orig) != len(w.patch_bytes):
            raise ValueError(f"aob.{w.aob_ref}: orig length != patch length")
        resolved.append(PatchWrite(rva, w.op_raw, w.patch_bytes, orig, w.segment, w.line_no))
    return resolved


def emit_compiled(meta: Dict[str, str], writes: List[PatchWrite], build: str, digest: str) -> str:
    lines = [
        f"# Compiled by gta6_patch.py for {build} (eboot sha256={digest[:16]}...)",
        "[g6patch]",
    ]
    for k in REQUIRED_META:
        v = build if k == "build" else meta[k]
        lines.append(f"{k}={v}")
    lines.append("")
    lines.append("[writes]")
    for w in writes:
        lines.append(f"0x{w.rva:08X}=hex:{w.patch_bytes.hex().upper()} | orig={w.orig_bytes.hex().upper()} | segment={w.segment}")
    return "\n".join(lines) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description="Compile, validate, and port ML6 Core .g6patch files")
    sub = ap.add_subparsers(dest="cmd", required=True)

    for name in ("validate", "inspect"):
        p = sub.add_parser(name)
        p.add_argument("patch", type=Path)
        p.add_argument("--eboot", type=Path, default=None)
        p.add_argument("--memmap", type=Path, default=Path(__file__).resolve().parent.parent / "database" / "memory_map.json")

    for name in ("compile", "port"):
        p = sub.add_parser(name)
        p.add_argument("recipe", type=Path)
        p.add_argument("--eboot", type=Path, required=True)
        p.add_argument("--build", required=True)
        p.add_argument("-o", "--output", type=Path, required=True)
        p.add_argument("--memmap", type=Path, default=Path(__file__).resolve().parent.parent / "database" / "memory_map.json")

    args = ap.parse_args()
    try:
        protected = load_protected_ranges(args.memmap)
        if args.cmd in ("validate", "inspect"):
            raw = args.patch.read_bytes()
            if len(raw) > MAX_FILE_BYTES:
                raise ValueError(f"file exceeds {MAX_FILE_BYTES} B limit")
            meta, writes, _ = parse_g6patch(raw.decode("utf-8"), allow_aob=False)
            eboot = load_elf_segments(args.eboot) if args.eboot else None
            validate_writes(meta, writes, protected, eboot=eboot)
            print(f"OK: {meta['id']} ({meta['name']} v{meta['version']}) build={meta['build']} toggle={meta['toggle']} writes={len(writes)}")
            if args.cmd == "inspect":
                for w in writes:
                    print(f"  0x{w.rva:08X} [{w.segment:4s}] {w.orig_bytes.hex().upper()} -> {w.patch_bytes.hex().upper()} ({w.op_raw})")
        else:
            raw = args.recipe.read_bytes()
            if len(raw) > MAX_FILE_BYTES:
                raise ValueError(f"recipe exceeds {MAX_FILE_BYTES} B limit")
            meta, writes, aobs = parse_g6patch(raw.decode("utf-8"), allow_aob=True)
            data, segs, digest = load_elf_segments(args.eboot)
            resolved = resolve_aob_writes(writes, aobs, data, segs)
            meta["build"] = args.build
            validate_writes(meta, resolved, protected, eboot=(data, segs, digest))
            out_txt = emit_compiled(meta, resolved, args.build, digest)
            args.output.write_text(out_txt, encoding="utf-8")
            print(f"OK: compiled {args.recipe.name} -> {args.output} ({len(resolved)} verified write(s), build={args.build})")
    except Exception as e:
        print(f"ERR: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
