#!/usr/bin/env python3
"""Push and run a .UZE ROM directly on Uzebox hardware running Bootloader 6.

Requires Bootloader 6 Settings -> "LAN Push: ON (:6060)" on the Uzebox.
Zero external dependencies (Python 3 standard library only).

Examples:
    # Fast direct flash (<= 60 KiB, no SD writes, < 0.5 s):
    ./bl6_push.py 192.168.1.42 build/game.uze

    # Wait for Uzebox to enter BL6 (e.g. from a Makefile test target):
    ./bl6_push.py 192.168.1.42 build/game.uze --wait

    # ROM with extra data / dependency tail (> 60 KiB): save to SD + boot:
    ./bl6_push.py 192.168.1.42 build/UN_TOOL.UZE --save UN_TOOL.UZE
"""
import argparse
import http.client
import json
import os
import re
import socket
import struct
import sys
import time
import urllib.parse
import zlib


MAX_DIRECT_PROG = 60 * 1024  # 61,440 B (240 x 256-byte AVR flash pages)


def parse_uze_header(data: bytes):
    if len(data) < 512 or data[:6] != b"UZEBOX":
        raise ValueError("Not a valid .UZE file (missing 512-byte UZEBOX header)")
    prog_size = struct.unpack_from("<I", data, 8)[0]
    dep_len = struct.unpack_from("<I", data, 0x195)[0]
    raw_name = data[0x0E:0x2E].split(b"\x00", 1)[0]
    title = "".join(chr(b) for b in raw_name if 0x20 <= b <= 0x7E).strip()[:28]
    return prog_size, dep_len, title


def sanitize_save_name(name: str) -> str:
    clean = name.strip().upper()
    if not clean or len(clean) > 12 or not re.fullmatch(r"[A-Z0-9._-]+", clean):
        raise ValueError(f"Invalid 8.3 SD filename: {name!r}")
    return clean


def fetch_status(host: str, port: int, timeout: float):
    conn = http.client.HTTPConnection(host, port, timeout=timeout)
    try:
        conn.request("GET", "/status")
        resp = conn.getresponse()
        body = resp.read().decode("utf-8", errors="replace")
        if resp.status != 200:
            return None
        return json.loads(body)
    finally:
        conn.close()


def wait_for_ready(host: str, port: int, timeout: float):
    deadline = time.monotonic() + timeout
    announced = False
    while True:
        try:
            st = fetch_status(host, port, timeout=min(1.5, max(0.3, deadline - time.monotonic())))
            if st and st.get("ready"):
                return st
        except (OSError, http.client.HTTPException, ValueError):
            pass
        if time.monotonic() >= deadline:
            raise TimeoutError(f"Timed out waiting for Bootloader 6 on {host}:{port}")
        if not announced:
            print(f"Waiting for Bootloader 6 on {host}:{port} ...", file=sys.stderr)
            announced = True
        time.sleep(0.3)


def push_rom(host: str, port: int, data: bytes, title: str, save_name: str, timeout: float):
    crc = zlib.crc32(data) & 0xFFFFFFFF
    path = "/run"
    if save_name:
        path = "/run?save=" + urllib.parse.quote(save_name, safe="._-")
    headers = {
        "Content-Type": "application/octet-stream",
        "Content-Length": str(len(data)),
        "X-Uze-CRC32": f"{crc:08X}",
        "Connection": "close",
    }
    if title:
        headers["X-Uze-Title"] = title

    t0 = time.monotonic()
    conn = http.client.HTTPConnection(host, port, timeout=timeout)
    try:
        conn.request("POST", path, body=data, headers=headers)
        resp = conn.getresponse()
        raw = resp.read().decode("utf-8", errors="replace").strip()
    finally:
        conn.close()
    dt = time.monotonic() - t0

    try:
        payload = json.loads(raw) if raw else {}
    except ValueError:
        payload = {"ok": False, "error": raw or f"HTTP {resp.status}"}
    return resp.status, payload, dt


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Push a .UZE ROM to Uzebox Bootloader 6 over LAN")
    ap.add_argument("host", help="Uzebox IPv4 address (shown in BL6 Settings)")
    ap.add_argument("rom", help="Path to .UZE file")
    ap.add_argument("--port", type=int, default=6060, help="BL6 LAN Push TCP port (default: 6060)")
    ap.add_argument("--save", metavar="NAME.UZE", default="",
                    help="Save to SD root as 8.3 filename and boot from SD (required for >60K / .DEP ROMs)")
    ap.add_argument("--wait", action="store_true",
                    help="Poll GET /status until Bootloader 6 is open and ready")
    ap.add_argument("--timeout", type=float, default=30.0,
                    help="Timeout in seconds for --wait and upload (default: 30)")
    ap.add_argument("--status", action="store_true",
                    help="Only query GET /status and exit (ignores rom argument if '-')")
    args = ap.parse_args(argv)

    if args.status:
        try:
            st = wait_for_ready(args.host, args.port, args.timeout) if args.wait else fetch_status(args.host, args.port, args.timeout)
        except Exception as exc:
            print(f"error: {exc}", file=sys.stderr)
            return 1
        print(json.dumps(st))
        return 0 if (st and st.get("ready")) else 1

    try:
        with open(args.rom, "rb") as f:
            data = f.read()
        prog_size, dep_len, title = parse_uze_header(data)
    except Exception as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2

    save_name = ""
    if args.save:
        try:
            save_name = sanitize_save_name(args.save)
        except ValueError as exc:
            print(f"error: {exc}", file=sys.stderr)
            return 2
    else:
        if prog_size == 0 or prog_size > MAX_DIRECT_PROG:
            print(f"error: ROM prog_size={prog_size} exceeds 60 KiB direct flash limit; pass --save NAME.UZE",
                  file=sys.stderr)
            return 2
        if dep_len != 0 or len(data) > 512 + MAX_DIRECT_PROG:
            print(f"error: ROM has extra/dependency data (len={len(data)}, dep={dep_len}); pass --save NAME.UZE",
                  file=sys.stderr)
            return 2

    if not title:
        title = os.path.basename(args.rom)[:28]

    if args.wait:
        try:
            st = wait_for_ready(args.host, args.port, args.timeout)
            if save_name and not st.get("sd_ok"):
                print("error: Uzebox reports no SD card inserted (--save requires SD)", file=sys.stderr)
                return 1
        except Exception as exc:
            print(f"error: {exc}", file=sys.stderr)
            return 1

    mode = f"save+run ({save_name})" if save_name else "direct flash"
    print(f"Pushing {os.path.basename(args.rom)} ({len(data)} B, {mode}) -> {args.host}:{args.port} ...")
    try:
        status, payload, dt = push_rom(args.host, args.port, data, title, save_name, args.timeout)
    except (OSError, socket.error, http.client.HTTPException) as exc:
        print(f"error: connection failed: {exc}", file=sys.stderr)
        return 1

    if status == 200 and payload.get("ok"):
        written = payload.get("written", 0)
        unchanged = payload.get("unchanged", 0)
        if save_name:
            print(f"OK in {dt:.2f}s (saved {save_name} to SD and booting)")
        else:
            print(f"OK in {dt:.2f}s ({written} pages flashed, {unchanged} unchanged; booting)")
        return 0

    err = payload.get("error") or f"HTTP {status}"
    print(f"error: Uzebox rejected push: {err}", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
