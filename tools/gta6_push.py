#!/usr/bin/env python3
"""SPDX-License-Identifier: MIT
Made by ClumsyPandali.
gta6_push.py — Zero-dependency LAN hot-reload client for ML6 Core (TCP port 9096).

Commands:
  python3 gta6_push.py <PS5_IP> push my_mod.g6mod
  python3 gta6_push.py <PS5_IP> unload my_mod
  python3 gta6_push.py <PS5_IP> patch my_tweak.g6patch
  python3 gta6_push.py <PS5_IP> unpatch my_tweak
  python3 gta6_push.py <PS5_IP> patches
  python3 gta6_push.py <PS5_IP> script my_script.g6s
  python3 gta6_push.py <PS5_IP> mesh my_model.g6mesh
  python3 gta6_push.py <PS5_IP> unmesh [donor_preset|0xHASH]
  python3 gta6_push.py <PS5_IP> list
  python3 gta6_push.py <PS5_IP> status
  python3 gta6_push.py <PS5_IP> reload-disk
  python3 gta6_push.py <PS5_IP> logs
  python3 gta6_push.py <PS5_IP> quit

The daemon has no authentication: anyone it accepts can run native code in the game.
Restrict it with /data/gta6_mods/daemon_peers.txt on the PS5.
"""
import argparse
import os
import socket
import struct
import sys
from pathlib import Path

PROTO_MAGIC = b"G6LP"
CMD_PUSH = 1
CMD_UNLOAD = 2
CMD_LIST = 3
CMD_STATUS = 4
CMD_RELOAD_DISK = 5
CMD_QUIT = 6
CMD_LOGS = 7
CMD_PATCH = 8
CMD_UNPATCH = 9
CMD_LIST_PATCHES = 10
CMD_SCRIPT = 11
CMD_MESH = 12
CMD_UNMESH = 13
MAX_PAYLOAD = 256 * 1024  # daemon limit
MAX_PATCH_PAYLOAD = 64 * 1024
MAX_SCRIPT_PAYLOAD = 32 * 1024
MAX_MESH_PAYLOAD = 4 * 1024 * 1024


def port_number(text: str) -> int:
    """argparse type: also validates $PS5_MOD_PORT (string defaults go through type=)."""
    port = int(text)
    if not 1 <= port <= 65535:
        raise argparse.ArgumentTypeError("port must be 1..65535")
    return port


def exit_code(text: str) -> int:
    """0 = confirmed, 1 = error or no reply, 3 = staged but not confirmed."""
    if not text or text.startswith("ERR"):
        return 1
    return 3 if text.startswith("WARN") else 0


def send_cmd(host: str, port: int, cmd: int, name: str = "", payload: bytes = b"", flags: int = 0) -> int:
    name_b = name.encode("utf-8")
    if len(name_b) > 31:  # g6_slot_t.slug is 32 bytes
        print("ERR: mod name too long (max 31 bytes)", file=sys.stderr)
        return 2
    hdr = struct.pack("<4sBB2xII", PROTO_MAGIC, cmd, flags & 0xFF, len(name_b), len(payload))
    with socket.create_connection((host, port), timeout=10.0) as s:
        s.settimeout(120.0 if cmd == CMD_RELOAD_DISK else 15.0)
        out = bytearray()
        failure = None
        try:
            s.sendall(hdr + name_b + payload)
            s.shutdown(socket.SHUT_WR)
        except OSError as e:
            failure = e  # the daemon may have replied ERR and closed early: still read it
        try:
            while True:
                chunk = s.recv(4096)
                if not chunk:
                    break
                out.extend(chunk)
        except OSError as e:
            failure = failure or e
    if failure:
        if out:
            print(out.decode("utf-8", "replace").rstrip("\n"))
        print(f"ERR: connection to {host}:{port} failed before the reply was complete ({failure})", file=sys.stderr)
        return 1
    text = out.decode("utf-8", "replace")
    if text:
        sys.stdout.write(text)
        if not text.endswith("\n"):
            sys.stdout.write("\n")
    else:
        print("ERR: no reply from the daemon (is this PC listed in daemon_peers.txt?)", file=sys.stderr)
    return exit_code(text)


def main() -> int:
    ap = argparse.ArgumentParser(description="Hot-push/manage .g6mod plugins on a running ML6 Core daemon")
    ap.add_argument("host", help="PS5 IP address (e.g. 192.168.1.50)")
    ap.add_argument("action", choices=["push", "unload", "patch", "unpatch", "patches", "script", "mesh", "unmesh", "list", "status", "reload-disk", "logs", "quit"])
    ap.add_argument("target", nargs="?", default="", help=".g6mod/.g6patch/.g6s/.g6mesh path or mod/patch name")
    ap.add_argument("--port", type=port_number, default=os.environ.get("PS5_MOD_PORT", "9096"))
    ap.add_argument("--off", action="store_true", help="Load pushed .g6mod in OFF (disabled) state until enabled in Settings -> MODS")
    args = ap.parse_args()
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(errors="replace")  # Windows code pages cannot print every log byte

    try:
        if args.action in ("list", "status", "patches", "reload-disk", "logs", "quit") and args.target:
            print(f"ERR: '{args.action}' does not take an extra argument ('{args.target}')", file=sys.stderr)
            return 2

        if args.action == "push":
            if not args.target:
                print("ERR: specify a .g6mod file to push", file=sys.stderr)
                return 2
            p = Path(args.target)
            if not p.is_file():
                print(f"ERR: file not found: {p}", file=sys.stderr)
                return 2
            try:
                payload = p.read_bytes()
            except OSError as e:
                print(f"ERR: cannot read {p} ({e})", file=sys.stderr)
                return 2
            if payload[:4] != b"\x7fELF":
                print(f"ERR: {p} is not a .g6mod ELF", file=sys.stderr)
                return 2
            if len(payload) > MAX_PAYLOAD:
                print(f"ERR: {p} is {len(payload):,} B (daemon limit {MAX_PAYLOAD:,} B)", file=sys.stderr)
                return 2
            return send_cmd(args.host, args.port, CMD_PUSH, p.stem, payload, flags=(1 if args.off else 0))
        elif args.action == "unload":
            if not args.target:
                print("ERR: specify mod name to unload", file=sys.stderr)
                return 2
            return send_cmd(args.host, args.port, CMD_UNLOAD, args.target)
        elif args.action == "patch":
            if not args.target:
                print("ERR: specify a .g6patch file to push", file=sys.stderr)
                return 2
            p = Path(args.target)
            if not p.is_file():
                print(f"ERR: patch file not found: {p}", file=sys.stderr)
                return 2
            try:
                payload = p.read_bytes()
            except OSError as e:
                print(f"ERR: cannot read {p} ({e})", file=sys.stderr)
                return 2
            if b"[g6patch]" not in payload:
                print(f"ERR: {p} does not look like a .g6patch file (missing [g6patch])", file=sys.stderr)
                return 2
            if len(payload) > MAX_PATCH_PAYLOAD:
                print(f"ERR: {p} is {len(payload):,} B (patch limit {MAX_PATCH_PAYLOAD:,} B)", file=sys.stderr)
                return 2
            return send_cmd(args.host, args.port, CMD_PATCH, p.stem[:31], payload)
        elif args.action == "unpatch":
            if not args.target:
                print("ERR: specify patch id or name to revert", file=sys.stderr)
                return 2
            return send_cmd(args.host, args.port, CMD_UNPATCH, args.target)
        elif args.action == "patches":
            return send_cmd(args.host, args.port, CMD_LIST_PATCHES)
        elif args.action == "script":
            if not args.target:
                print("ERR: specify a .g6s script file to push", file=sys.stderr)
                return 2
            p = Path(args.target)
            if not p.is_file():
                print(f"ERR: script file not found: {p}", file=sys.stderr)
                return 2
            try:
                payload = p.read_bytes()
            except OSError as e:
                print(f"ERR: cannot read {p} ({e})", file=sys.stderr)
                return 2
            if len(payload) == 0 or len(payload) > MAX_SCRIPT_PAYLOAD:
                print(f"ERR: {p} is empty or exceeds {MAX_SCRIPT_PAYLOAD:,} B", file=sys.stderr)
                return 2
            if b"\x00" in payload:
                print(f"ERR: {p} contains NUL bytes (expected plain-text .g6s script)", file=sys.stderr)
                return 2
            return send_cmd(args.host, args.port, CMD_SCRIPT, p.stem[:31], payload)
        elif args.action == "mesh":
            if not args.target:
                print("ERR: specify a .g6mesh file to push", file=sys.stderr)
                return 2
            p = Path(args.target)
            if not p.is_file():
                print(f"ERR: mesh file not found: {p}", file=sys.stderr)
                return 2
            try:
                payload = p.read_bytes()
            except OSError as e:
                print(f"ERR: cannot read {p} ({e})", file=sys.stderr)
                return 2
            if len(payload) < 0x90 or payload[:4] != b"G6MS":
                print(f"ERR: {p} is not a valid .g6mesh file (compile .obj with tools/gta6_mesh.py)", file=sys.stderr)
                return 2
            if len(payload) > MAX_MESH_PAYLOAD:
                print(f"ERR: {p} is {len(payload):,} B (mesh limit {MAX_MESH_PAYLOAD:,} B)", file=sys.stderr)
                return 2
            _m, ver, _donor, _nv, _nt, _nm, _flg, vb_b, ms_b = struct.unpack_from("<IIQIIIIII", payload, 0)
            if ver != 1 or 0x90 + vb_b + ms_b > len(payload):
                print(f"ERR: {p} has truncated or unsupported .g6mesh header (v{ver}, vb={vb_b}, mslt={ms_b})", file=sys.stderr)
                return 2
            return send_cmd(args.host, args.port, CMD_MESH, p.stem[:31], payload)
        elif args.action == "unmesh":
            tgt = (args.target or "").strip()
            if tgt:
                # Matches tools/gta6_mesh.py DONOR_PRESETS (live-verified 64-bit Murmur3 hashes)
                presets = {
                    "speargun": "0x66a4ce75755e9ea6",
                    "flaregun": "0xa28c51b248ebef6e",
                    "drill": "0x99d2ae3f5c3fac90",
                    "blowtorch": "0xd06eb4d2bca80540",
                    "metaldetector": "0xc4dc79aa0aaa98be",
                    "cone": "0x3505fbfe0f42198f",
                    "cash": "0xefffd54f1d2716a5",
                }
                if tgt.lower() in presets:
                    tgt = presets[tgt.lower()]
                else:
                    try:
                        val = int(tgt, 16) if tgt.lower().startswith("0x") else int(tgt, 10)
                        if val <= 0 or val > 0xFFFFFFFFFFFFFFFF:
                            raise ValueError
                        tgt = f"0x{val:016x}"
                    except ValueError:
                        print(f"ERR: invalid donor '{tgt}' (use preset: {', '.join(presets)} or 64-bit 0xHASH, or omit to revert all)", file=sys.stderr)
                        return 2
            return send_cmd(args.host, args.port, CMD_UNMESH, tgt)
        elif args.action == "list":
            return send_cmd(args.host, args.port, CMD_LIST)
        elif args.action == "status":
            return send_cmd(args.host, args.port, CMD_STATUS)
        elif args.action == "reload-disk":
            return send_cmd(args.host, args.port, CMD_RELOAD_DISK)
        elif args.action == "logs":
            return send_cmd(args.host, args.port, CMD_LOGS)
        elif args.action == "quit":
            return send_cmd(args.host, args.port, CMD_QUIT)
    except (OSError, UnicodeError) as e:  # UnicodeError: host is not a valid name
        print(f"ERR: cannot reach ML6 Core at {args.host}:{args.port} ({e})", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
