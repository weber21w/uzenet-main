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
        conn.request("GET", "/s")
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
            if st and st.get("ok"):
                return st
        except (OSError, http.client.HTTPException, ValueError):
            pass
        if time.monotonic() >= deadline:
            raise TimeoutError(f"Timed out waiting for Bootloader 6 on {host}:{port}")
        if not announced:
            print(f"Waiting for Bootloader 6 on {host}:{port} ...", file=sys.stderr)
            announced = True
        time.sleep(0.3)


def lz4_compress_block(src: bytes) -> bytes:
    """Standard LZ4 raw block compressor (pure Python, zero dependencies)."""
    n = len(src)
    if n == 0:
        return b""
    out = bytearray()
    ht = {}
    anchor = 0
    i = 0
    limit = n - 5
    while i <= limit:
        key = src[i:i + 4]
        ref = ht.get(key)
        ht[key] = i
        if ref is not None and i - ref <= 65535 and src[ref:ref + 4] == key:
            ml = 4
            while i + ml < n and src[ref + ml] == src[i + ml]:
                ml += 1
            lit_len = i - anchor
            tok = (min(lit_len, 15) << 4) | min(ml - 4, 15)
            out.append(tok)
            if lit_len >= 15:
                rem = lit_len - 15
                while rem >= 255:
                    out.append(255)
                    rem -= 255
                out.append(rem)
            if lit_len:
                out.extend(src[anchor:i])
            out.extend(struct.pack("<H", i - ref))
            if ml - 4 >= 15:
                rem = (ml - 4) - 15
                while rem >= 255:
                    out.append(255)
                    rem -= 255
                out.append(rem)
            i += ml
            anchor = i
        else:
            i += 1
    lit_len = n - anchor
    out.append(min(lit_len, 15) << 4)
    if lit_len >= 15:
        rem = lit_len - 15
        while rem >= 255:
            out.append(255)
            rem -= 255
        out.append(rem)
    if lit_len:
        out.extend(src[anchor:n])
    return bytes(out)


def lz4_encode_512_stream(data: bytes) -> bytes:
    """Encode data as 512-byte chunked LZ4 frames: [u16_le clen][lz4_block]..."""
    out = bytearray()
    for off in range(0, len(data), 512):
        blk = lz4_compress_block(data[off:off + 512])
        out.extend(struct.pack("<H", len(blk)))
        out.extend(blk)
    return bytes(out)


def push_rom(host: str, port: int, data: bytes, title: str, save_name: str,
             timeout: float, use_lz4: bool = False):
    crc = zlib.crc32(data) & 0xFFFFFFFF
    body = data
    path = "/p"
    if save_name:
        path = "/p?f=" + urllib.parse.quote(save_name, safe="._-")
    headers = {
        "C": f"{crc:08X}",
        "Connection": "close",
    }
    if use_lz4:
        comp = lz4_encode_512_stream(data)
        if len(comp) < len(data):
            body = comp
            headers["Z"] = "1"
            headers["U"] = str(len(data))
    headers["Content-Length"] = str(len(body))
    if title:
        headers["T"] = title

    t0 = time.monotonic()
    conn = http.client.HTTPConnection(host, port, timeout=timeout)
    try:
        conn.request("POST", path, body=body, headers=headers)
        resp = conn.getresponse()
        raw = resp.read().decode("utf-8", errors="replace").strip()
    finally:
        conn.close()
    dt = time.monotonic() - t0

    try:
        payload = json.loads(raw) if raw else {}
    except ValueError:
        payload = {"ok": 0, "e": raw or f"HTTP {resp.status}"}
    return resp.status, payload, dt, len(body)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Push a .UZE ROM to Uzebox Bootloader 6 over LAN")
    ap.add_argument("host", help="Uzebox IPv4 address (shown in BL6 Settings)")
    ap.add_argument("rom", help="Path to .UZE file")
    ap.add_argument("--port", type=int, default=6060, help="BL6 LAN Push TCP port (default: 6060)")
    ap.add_argument("--save", metavar="NAME.UZE", default="",
                    help="Save to SD root as 8.3 filename and boot from SD (required for >60K / .DEP ROMs)")
    ap.add_argument("--wait", action="store_true",
                    help="Poll GET /s until Bootloader 6 is open and ready")
    ap.add_argument("--timeout", type=float, default=30.0,
                    help="Timeout in seconds for --wait and upload (default: 30)")
    ap.add_argument("--lz4", action="store_true",
                    help="Compress 512 B blocks with LZ4 (faster Wi-Fi upload)")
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
        return 0 if (st and st.get("ok")) else 1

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

    use_lz4 = args.lz4
    if args.wait:
        try:
            st = wait_for_ready(args.host, args.port, args.timeout)
            if save_name and not st.get("sd"):
                print("error: Uzebox reports no SD card inserted (--save requires SD)", file=sys.stderr)
                return 1
            if st.get("lz4"):
                use_lz4 = True
        except Exception as exc:
            print(f"error: {exc}", file=sys.stderr)
            return 1

    mode = f"save+run ({save_name})" if save_name else "direct flash"
    print(f"Pushing {os.path.basename(args.rom)} ({len(data)} B, {mode}) -> {args.host}:{args.port} ...")
    try:
        status, payload, dt, wire_len = push_rom(
            args.host, args.port, data, title, save_name, args.timeout, use_lz4=use_lz4
        )
    except (OSError, socket.error, http.client.HTTPException) as exc:
        print(f"error: connection failed: {exc}", file=sys.stderr)
        return 1

    if status == 200 and payload.get("ok"):
        written = payload.get("w", 0)
        unchanged = payload.get("u", 0)
        ztag = f", lz4 {wire_len}B" if wire_len < len(data) else ""
        if save_name:
            print(f"OK in {dt:.2f}s (saved {save_name} to SD and booting{ztag})")
        else:
            print(f"OK in {dt:.2f}s ({written} pages flashed, {unchanged} unchanged; booting{ztag})")
        return 0

    err = payload.get("e") or f"HTTP {status}"
    print(f"error: Uzebox rejected push: {err}", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
