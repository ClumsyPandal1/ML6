#!/usr/bin/env python3
"""SPDX-License-Identifier: MIT
Made by ClumsyPandali.
gta6_watch.py — Rebuild, audit and hot-push a plugin on save; tail its logs (stdlib only).

Watches a plugin directory, include/gta6/, mk/g6mod.mk and loader/g6mod_r.ld. On every save:
  1. Rebuilds via `make`
  2. Runs `gta6_xom_check.py --plugin` on the resulting .g6mod
  3. Pushes it over TCP:9096 to gta6_modloader_daemon.elf
  4. Prints new `api->log()` messages from the Hub ring buffer

Set PS5_PAYLOAD_SDK in the environment so every rebuild uses the same SDK.

Usage:
  python3 tools/gta6_watch.py <PS5_IP> examples/dev_hud_inspector
  python3 tools/gta6_watch.py <PS5_IP> . --no-logs
  python3 tools/gta6_watch.py --build-only examples/dev_hud_inspector
"""
from __future__ import annotations
import argparse
import os
import re
import socket
import struct
import subprocess
import sys
import time
from pathlib import Path

SDK_ROOT = Path(__file__).resolve().parent.parent

PROTO_MAGIC = b"G6LP"
CMD_PUSH = 1
CMD_LOGS = 7


def port_number(text: str) -> int:
    """argparse type: also validates $PS5_MOD_PORT (string defaults go through type=)."""
    port = int(text)
    if not 1 <= port <= 65535:
        raise argparse.ArgumentTypeError("port must be 1..65535")
    return port


def new_log_text(old: str, new: str) -> str:
    """Part of the ring-buffer snapshot `new` that was not in `old` (handles wraparound)."""
    if new.startswith(old):
        return new[len(old):]
    for n in range(min(len(old), len(new)), 15, -1):
        if old.endswith(new[:n]):
            return new[n:]
    return new


def query_daemon(host: str, port: int, cmd: int, name: str = "", payload: bytes = b"") -> tuple[bool, str]:
    name_b = name.encode("utf-8")
    if len(name_b) > 31:  # g6_slot_t.slug is 32 bytes
        return False, "ERR: mod name too long (max 31 bytes)"
    hdr = struct.pack("<4sB3xII", PROTO_MAGIC, cmd, len(name_b), len(payload))
    try:
        with socket.create_connection((host, port), timeout=3.0) as s:
            s.settimeout(15.0 if cmd == CMD_PUSH else 8.0)
            out = bytearray()
            try:
                s.sendall(hdr + name_b + payload)
                s.shutdown(socket.SHUT_WR)
            except OSError:
                pass  # the daemon may have replied ERR and closed early: still read it
            while True:
                chunk = s.recv(4096)
                if not chunk:
                    break
                out.extend(chunk)
        text = out.decode("utf-8", "replace")
        return bool(text) and not text.startswith("ERR"), text or "ERR: no reply from the daemon"
    except (OSError, UnicodeError) as e:
        return False, f"ERR: cannot reach {host}:{port} ({e})"


def snapshot_mtimes(watch_dirs: list[Path], watch_files: tuple[Path, ...] = ()) -> dict[Path, int]:
    snap: dict[Path, int] = {}
    for d in watch_dirs:
        if not d.is_dir():
            continue
        for p in d.rglob("*"):
            if p.suffix in (".c", ".h", ".mk") or p.name == "Makefile":
                try:
                    snap[p] = p.stat().st_mtime_ns
                except OSError:
                    pass
    for p in watch_files:
        try:
            snap[p] = p.stat().st_mtime_ns
        except OSError:
            pass
    return snap


def find_g6mod(mod_dir: Path, explicit: str | None) -> Path | None:
    if explicit:
        p = mod_dir / explicit
        return p if p.is_file() else None
    try:  # the output `make` builds here, not just the newest .g6mod lying around
        m = re.search(r"^MOD_NAME\s*:?=\s*(\S+)", (mod_dir / "Makefile").read_text(encoding="utf-8"), re.M)
    except OSError:
        m = None
    if m:
        p = mod_dir / f"{m[1]}.g6mod"
        return p if p.is_file() else None
    mods = [p for p in mod_dir.glob("*.g6mod") if p.is_file()]
    return max(mods, key=lambda p: p.stat().st_mtime_ns, default=None)


def build_and_push(mod_dir: Path, host: str | None, port: int, mod_file: str | None, build_only: bool) -> bool:
    t0 = time.monotonic()
    ts = time.strftime("%H:%M:%S")
    print(f"\n[{ts}] Building {mod_dir.name} ...")
    try:
        r = subprocess.run(["make"], cwd=str(mod_dir))
    except OSError as e:
        print(f"[{ts}] ERR: cannot run make ({e})")
        return False
    if r.returncode != 0:
        print(f"[{ts}] BUILD FAILED (rc={r.returncode}) — waiting for next save...")
        return False

    g6 = find_g6mod(mod_dir, mod_file)
    if not g6:
        print(f"[{ts}] ERR: no .g6mod file produced in {mod_dir}")
        return False

    try:
        audit = subprocess.run([sys.executable, str(SDK_ROOT / "tools" / "gta6_xom_check.py"), "--plugin", str(g6)])
    except OSError as e:
        print(f"[{ts}] ERR: cannot run the XOM audit ({e})")
        return False
    if audit.returncode != 0:
        print(f"[{ts}] XOM AUDIT FAILED for {g6.name} (rc={audit.returncode}), not pushed")
        return False

    if build_only or not host:
        dt = time.monotonic() - t0
        print(f"[{ts}] BUILD + XOM OK: {g6.name} ({g6.stat().st_size:,} B) in {dt:.2f}s")
        return True

    try:
        payload = g6.read_bytes()
    except OSError as e:
        print(f"[{ts}] ERR: cannot read {g6} ({e})")
        return False
    ok, resp = query_daemon(host, port, CMD_PUSH, g6.stem, payload)
    dt = time.monotonic() - t0
    status = "PUSH FAILED" if not ok else "STAGED" if resp.startswith("WARN") else "HOT-PUSHED"
    print(f"[{ts}] BUILD + XOM OK; {status} {g6.name} -> {host}:{port} in {dt:.2f}s | {resp.strip()}")
    return ok


def main() -> int:
    ap = argparse.ArgumentParser(description="Watch .g6mod source files, auto-build, hot-push & tail PS5 logs")
    ap.add_argument("host", nargs="?", default=None, help="PS5 IP address (omit with --build-only)")
    ap.add_argument("mod_dir", nargs="?", default=".", help="Plugin project directory (default: .)")
    ap.add_argument("--port", type=port_number, default=os.environ.get("PS5_MOD_PORT", "9096"))
    ap.add_argument("--mod", default=None, help="Explicit .g6mod filename if multiple exist")
    ap.add_argument("--interval", type=float, default=0.35, help="Poll interval seconds (default: 0.35)")
    ap.add_argument("--no-logs", action="store_true", help="Disable live api->log() polling")
    ap.add_argument("--build-only", action="store_true", help="Only rebuild & XOM-audit locally without pushing")
    ap.add_argument("--once", action="store_true", help="Run one build+push cycle and exit")
    args = ap.parse_args()
    if not 0.05 <= args.interval <= 3600.0:
        ap.error("--interval must be 0.05..3600 seconds")
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(errors="replace")  # Windows code pages cannot print every log byte

    if args.build_only and args.host and args.mod_dir == "." and Path(args.host).is_dir():
        args.mod_dir = args.host
        args.host = None
    if not args.build_only and not args.host:
        ap.error("provide <PS5_IP> or pass --build-only")

    mod_dir = Path(args.mod_dir).resolve()
    if not mod_dir.is_dir():
        print(f"ERR: directory not found: {mod_dir}", file=sys.stderr)
        return 2

    sdk_inc = SDK_ROOT / "include" / "gta6"
    watch_files = (SDK_ROOT / "mk" / "g6mod.mk", SDK_ROOT / "loader" / "g6mod_r.ld")
    watch_dirs = [mod_dir] + ([sdk_inc] if sdk_inc.is_dir() else [])

    print(f"[gta6-watch] watching {mod_dir} (Ctrl+C to stop)")
    prev = snapshot_mtimes(watch_dirs, watch_files)  # before the first build, so a save during it is not lost
    ok = build_and_push(mod_dir, args.host, args.port, args.mod, args.build_only)
    if args.once:
        return 0 if ok else 1

    last_log_snapshot = ""
    last_log_poll = 0.0

    try:
        while True:
            time.sleep(args.interval)
            cur = snapshot_mtimes(watch_dirs, watch_files)
            if cur != prev:
                changed = [p.name for p, mt in cur.items() if prev.get(p) != mt]
                changed += [f"{p.name} (deleted)" for p in prev if p not in cur]
                prev = cur
                print(f"[gta6-watch] changed: {', '.join(changed[:5])}")
                build_and_push(mod_dir, args.host, args.port, args.mod, args.build_only)

            if not args.build_only and not args.no_logs and args.host:
                now = time.monotonic()
                if now - last_log_poll >= 1.5:
                    last_log_poll = now
                    ok, txt = query_daemon(args.host, args.port, CMD_LOGS)
                    if ok and txt:
                        # Strip volatile "--- ML6 Core Logs (N lines) ---" header before diffing
                        body = txt.split("\n", 1)[1] if txt.startswith("---") and "\n" in txt else txt
                        if body != last_log_snapshot:
                            fresh = new_log_text(last_log_snapshot, body) if last_log_snapshot else body
                            lines = [ln for ln in fresh.splitlines() if ln.strip()]
                            if not last_log_snapshot or fresh == body:
                                lines = lines[-6:]  # first poll, or the ring was fully overwritten
                            for line in lines:
                                print(f"  [PS5 LOG] {line}")
                            last_log_snapshot = body
    except KeyboardInterrupt:
        print("\n[gta6-watch] stopped.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
