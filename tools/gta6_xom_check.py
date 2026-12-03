#!/usr/bin/env python3
"""SPDX-License-Identifier: MIT
Made by ClumsyPandali.
gta6_xom_check.py — structural audit of GTA VI mod objects for PS5 execute-only memory (XOM).

PS5 executable pages (.text) are execute-only: a data read from a code cave (string
literals, float constants, jump tables, static vars) faults.

PASS means the sections, sizes, relocations and g6mod_desc header look loadable. It does not
disassemble code, mirror every loader check, or show that the plugin runs on a PS5.

Modes:
  --strict (default): Verifies standalone flat-blob .o files have ZERO .rodata/.data/.bss
                      and ZERO non-.text / GOT relocations.
  --plugin          : Verifies .g6mod relocatable ELF plugins only use supported
                      relocation types (PC32 / PLT32 / 64 / PC64) that ML6 Core
                      splits into XOM (.text) + RW BSS (.rodata/.data/.bss), with no
                      GOT/TLS and no undefined symbols except memcpy/memset/memmove,
                      which the loader resolves.

Usage:
  python3 gta6_xom_check.py my_runtime.o
  python3 gta6_xom_check.py --plugin my_mod.g6mod
"""
import argparse
import struct
import sys

ELF_MAGIC = b"\x7fELF"
SHT_SYMTAB = 2
SHT_STRTAB = 3
SHT_RELA = 4
SHT_NOBITS = 8
SHT_REL = 9
ET_REL = 1
SHF_ALLOC = 0x2
SHF_EXECINSTR = 0x4
SHF_TLS = 0x400
SHN_UNDEF = 0
SHN_ABS = 0xFFF1
G6MOD_HDR = (0x47364D44, 1)  # G6MOD_MAGIC, G6MOD_ABI_VERSION (include/gta6/plugin.h)
PLUGIN_MAX_SECTIONS = 256  # loader limit

ALLOWED_PLUGIN_RELOCS = {
    0: "R_X86_64_NONE",
    1: "R_X86_64_64",
    2: "R_X86_64_PC32",
    4: "R_X86_64_PLT32",
    24: "R_X86_64_PC64",
}
FORBIDDEN_RELOCS = {
    3: "R_X86_64_GOT32",
    9: "R_X86_64_GOTPCREL",
    10: "R_X86_64_32",
    11: "R_X86_64_32S",
    41: "R_X86_64_GOTPCRELX",
    42: "R_X86_64_REX_GOTPCRELX",
}


# Largest loader slot and per-slot RW arena (loader/src/gta6_modloader.c, memory_map.h)
SLOT_MAX_TEXT = 24928
SLOT_MAX_DATA = 16384


def cstr(buf: bytes, off: int) -> str:
    end = buf.find(b"\x00", off)
    return buf[off:end].decode("utf-8", "replace") if end != -1 else ""


def aligned(v: int, a: int) -> int:
    return v + (-v % a) if a > 1 else v


def audit_elf(path: str, plugin_mode: bool, max_text: int, max_data: int) -> int:
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] != ELF_MAGIC or data[4] != 2 or data[5] != 1:
        print(f"FAIL: {path} is not a 64-bit little-endian ELF")
        return 1

    e_type, e_machine = struct.unpack_from("<HH", data, 16)
    e_shoff, = struct.unpack_from("<Q", data, 40)
    e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", data, 58)
    if e_machine != 62:
        print(f"FAIL: unsupported machine {e_machine} (expected x86-64=62)")
        return 1

    if e_type != ET_REL:
        # A linked ELF has no relocations left to audit: it would pass vacuously
        print(f"FAIL: {path} is not a relocatable object (e_type={e_type}, expected ET_REL=1)")
        return 1

    secs = []
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        fields = struct.unpack_from("<IIQQQQIIQQ", data, off)
        secs.append({
            "idx": i, "name_off": fields[0], "type": fields[1], "flags": fields[2],
            "addr": fields[3], "offset": fields[4], "size": fields[5],
            "link": fields[6], "info": fields[7], "align": fields[8], "entsize": fields[9],
        })
    shstr = data[secs[e_shstrndx]["offset"]:secs[e_shstrndx]["offset"] + secs[e_shstrndx]["size"]]
    for s in secs:
        s["name"] = cstr(shstr, s["name_off"])

    symtab = next((s for s in secs if s["type"] == SHT_SYMTAB), None)
    syms = []
    if symtab:
        strsec = secs[symtab["link"]]
        strbuf = data[strsec["offset"]:strsec["offset"] + strsec["size"]]
        n = symtab["size"] // symtab["entsize"]
        for i in range(n):
            st_name, st_info, st_other, st_shndx, st_val, st_sz = struct.unpack_from(
                "<IBBHQQ", data, symtab["offset"] + i * symtab["entsize"]
            )
            syms.append({
                "name": cstr(strbuf, st_name), "bind": st_info >> 4,
                "type": st_info & 0xF, "shndx": st_shndx, "val": st_val, "size": st_sz,
            })

    errors = []
    for s in secs:
        if s["type"] != SHT_NOBITS and s["offset"] + s["size"] > len(data):
            errors.append(f"section '{s['name']}' extends past the end of the file")
        if s["size"] and s["flags"] & SHF_ALLOC and s["flags"] & SHF_TLS:
            errors.append(f"TLS section '{s['name']}' is not supported")
        if s["type"] == SHT_REL:
            errors.append(f"'{s['name']}': SHT_REL relocations are not supported (the loader applies SHT_RELA only)")
    if plugin_mode and len(secs) > PLUGIN_MAX_SECTIONS:
        errors.append(f"{len(secs)} sections exceed the loader limit of {PLUGIN_MAX_SECTIONS}")
    text_bytes = 0
    data_bytes = 0

    for s in secs:
        if not (s["flags"] & SHF_ALLOC) or s["size"] == 0:
            continue
        if s["flags"] & SHF_EXECINSTR:
            text_bytes = aligned(text_bytes, s["align"]) + s["size"]
        else:
            data_bytes = aligned(data_bytes, s["align"]) + s["size"]
            if not plugin_mode:
                errors.append(
                    f"Non-executable ALLOC section '{s['name']}' ({s['size']} B) — "
                    f"will SIGSEGV on PS5 XOM! Move strings/floats/statics into RW BSS or use --plugin."
                )

    for s in secs:
        if s["type"] != SHT_RELA:
            continue
        target = secs[s["info"]]
        if not (target["flags"] & SHF_ALLOC):
            continue
        n = s["size"] // s["entsize"]
        for i in range(n):
            r_off, r_info, r_add = struct.unpack_from("<QQq", data, s["offset"] + i * s["entsize"])
            r_sym = r_info >> 32
            r_type = r_info & 0xFFFFFFFF
            sym = syms[r_sym] if r_sym < len(syms) else {"name": "?", "shndx": 0}
            sym_sec = secs[sym["shndx"]]["name"] if sym["shndx"] < len(secs) else f"shndx={sym['shndx']}"

            if r_type in FORBIDDEN_RELOCS:
                errors.append(f"{s['name']}+0x{r_off:x}: forbidden reloc {FORBIDDEN_RELOCS[r_type]} -> {sym['name']} (build with -fPIE -fplt -fdirect-access-external-data -fvisibility=hidden -fvisibility-nodllstorageclass=hidden)")
            elif plugin_mode:
                if r_type not in ALLOWED_PLUGIN_RELOCS:
                    errors.append(f"{s['name']}+0x{r_off:x}: unsupported plugin reloc type {r_type} -> {sym['name']}")
                if sym["shndx"] == SHN_UNDEF and sym["name"] not in ("", "memcpy", "memset", "memmove"):
                    errors.append(f"{s['name']}+0x{r_off:x}: undefined external symbol '{sym['name']}' (plugins must be freestanding!)")
                elif sym["shndx"] >= len(secs) and sym["shndx"] != SHN_ABS:
                    errors.append(f"{s['name']}+0x{r_off:x}: unsupported symbol section 0x{sym['shndx']:x} -> {sym['name']}")
                width = 8 if r_type in (1, 24) else 4
                if r_type != 0 and r_off + width > target["size"]:
                    errors.append(f"{s['name']}+0x{r_off:x}: relocation outside '{target['name']}'")
            else:
                if r_type not in (2, 4):
                    errors.append(f"{s['name']}+0x{r_off:x}: reloc type {r_type} -> {sym['name']} ({sym_sec}) not allowed in strict flat XOM blob")
                elif sym["shndx"] < len(secs) and not (secs[sym["shndx"]]["flags"] & SHF_EXECINSTR):
                    errors.append(f"{s['name']}+0x{r_off:x}: reloc targets non-exec section '{sym_sec}' ({sym['name']})")

    if plugin_mode:
        max_text = max_text or SLOT_MAX_TEXT
        max_data = max_data or SLOT_MAX_DATA
        desc = next((y for y in syms if y["name"] == "g6mod_desc" and 0 < y["shndx"] < len(secs)
                     and secs[y["shndx"]]["flags"] & SHF_ALLOC
                     and not secs[y["shndx"]]["flags"] & SHF_EXECINSTR), None)
        if desc is None:
            errors.append("no g6mod_desc in a data section (use G6MOD_DEFINE)")
        else:
            sec = secs[desc["shndx"]]
            if sec["type"] == SHT_NOBITS or desc["val"] + 64 > sec["size"]:
                errors.append("g6mod_desc is not 64 initialized bytes")
            elif struct.unpack_from("<II", data, sec["offset"] + desc["val"]) != G6MOD_HDR:
                errors.append("g6mod_desc magic/ABI mismatch (use G6MOD_DEFINE)")

    if max_text and text_bytes > max_text:
        errors.append(f".text size {text_bytes} B exceeds budget {max_text} B")
    if max_data and data_bytes > max_data:
        errors.append(f"RW data/rodata/bss size {data_bytes} B exceeds budget {max_data} B")

    mode_str = "PLUGIN (split XOM .text + RW .rodata/.data/.bss)" if plugin_mode else "STRICT (pure XOM .text)"
    if errors:
        print(f"XOM AUDIT FAILED [{mode_str}] for {path}:")
        for e in errors:
            print(f"  [ERROR] {e}")
        return 1

    print(f"XOM AUDIT PASS [{mode_str}]: {path} (.text={text_bytes} B, rw_data={data_bytes} B)")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="PS5 XOM safety auditor for GTA VI mods")
    ap.add_argument("elf", help="Path to .o or .g6mod ELF file")
    ap.add_argument("--plugin", action="store_true", help="Allow split-section .rodata/.data/.bss relocated into RW BSS")
    ap.add_argument("--max-text", type=int, default=0, help="Optional max .text byte budget")
    ap.add_argument("--max-data", type=int, default=0, help="Optional max RW data byte budget")
    args = ap.parse_args()
    try:
        return audit_elf(args.elf, args.plugin, args.max_text, args.max_data)
    except (OSError, struct.error, IndexError, ZeroDivisionError, TypeError) as e:
        print(f"FAIL: {args.elf}: unreadable or malformed ELF ({e})")
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
