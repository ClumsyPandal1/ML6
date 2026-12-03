#!/usr/bin/env python3
"""SPDX-License-Identifier: MIT
Made by ClumsyPandali.
gta6_deploy.py — Send an ELF payload to a PS5 elfldr over LAN and stream its output (stdlib only).

Usage:
  python3 gta6_deploy.py 192.168.1.50 my_mod.elf
  python3 gta6_deploy.py 192.168.1.50 my_mod.elf --port 9021 --timeout 30
  PS5_HOST=192.168.1.50 python3 gta6_deploy.py my_mod.elf
"""
import argparse
import os
import socket
import sys
import time
from pathlib import Path


def port_number(text: str) -> int:
    """argparse type: also validates $PS5_PORT (string defaults go through type=)."""
    port = int(text)
    if not 1 <= port <= 65535:
        raise argparse.ArgumentTypeError("port must be 1..65535")
    return port


def timeout_seconds(text: str) -> float:
    value = float(text)
    if not 0.0 < value <= 3600.0:  # also rejects NaN
        raise argparse.ArgumentTypeError("timeout must be over 0 and at most 3600 seconds")
    return value


def send_elf(host: str, port: int, elf_path: Path, timeout: float) -> int:
    data = elf_path.read_bytes()
    if data[:4] != b"\x7fELF":
        print(f"ERROR: {elf_path} is not an ELF file", file=sys.stderr)
        return 2
    print(f"[gta6-deploy] sending {elf_path.name} ({len(data):,} bytes) -> {host}:{port} ...", flush=True)
    t0 = time.monotonic()
    with socket.create_connection((host, port), timeout=timeout) as sock:
        sock.settimeout(timeout)
        sock.sendall(data)
        sock.shutdown(socket.SHUT_WR)
        out = ""  # whole reply: a marker may be split over two chunks
        while True:
            chunk = sock.recv(4096)
            if not chunk:
                break
            text = chunk.decode("utf-8", "replace")
            sys.stdout.write(text)
            sys.stdout.flush()
            out += text
            if "Daemon listening on TCP:" in out:
                dt = time.monotonic() - t0
                print(f"[gta6-deploy] daemon online in {dt:.2f}s (detached cleanly)", flush=True)
                return 1 if "ERROR:" in out else 0
    dt = time.monotonic() - t0
    print(f"[gta6-deploy] done in {dt:.2f}s", flush=True)
    return 1 if "ERROR:" in out else 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Upload & run a PS5 ELF payload over elfldr TCP")
    ap.add_argument("target", nargs="+", help="[HOST] ELF_PATH (HOST may come from the PS5_HOST env var)")
    ap.add_argument("-p", "--port", type=port_number, default=os.environ.get("PS5_PORT", "9021"))
    ap.add_argument("-t", "--timeout", type=timeout_seconds, default=30.0)
    args = ap.parse_args()
    if len(args.target) > 2:
        ap.error("expected [HOST] ELF_PATH")
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(errors="replace")

    if len(args.target) == 1:
        host = os.environ.get("PS5_HOST")
        if not host:
            print("ERROR: specify HOST or set PS5_HOST environment variable", file=sys.stderr)
            return 2
        elf = Path(args.target[0])
    else:
        host = args.target[0]
        elf = Path(args.target[1])

    if not elf.is_file():
        print(f"ERROR: file not found: {elf}", file=sys.stderr)
        return 2

    try:
        return send_elf(host, args.port, elf, args.timeout)
    except (OSError, UnicodeError) as e:  # UnicodeError: host is not a valid name
        print(f"[gta6-deploy] connection error: {e}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
