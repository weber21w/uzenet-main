#!/usr/bin/env python3
"""
UNOS Unattended Home-LAN Print Bridge (unos_print_bridge.py)
Zero external dependencies (Python 3 stdlib only).

Connects outbound over WSS to https://uzenet.us/print/ws and forwards every
print job sent from UNOS directly to your home LAN network printer (Raw
JetDirect TCP 9100, PCL, PostScript, PDF) or local CUPS queue (`lp`).

Examples:
  python3 unos_print_bridge.py --code 4821 --printer 192.168.1.50:9100
  python3 unos_print_bridge.py --user alice --printer 192.168.1.50:9100 --format ps
  python3 unos_print_bridge.py --code 4821 --cups HP_LaserJet
"""
import argparse
import base64
import hashlib
import json
import os
import socket
import ssl
import struct
import subprocess
import sys
import time


def ws_connect(host: str, port: int, path: str, use_tls: bool = True):
    raw = socket.create_connection((host, port), timeout=15)
    if use_tls:
        ctx = ssl.create_default_context()
        sock = ctx.wrap_socket(raw, server_hostname=host)
    else:
        sock = raw
    key = base64.b64encode(os.urandom(16)).decode("ascii")
    req = (
        f"GET {path} HTTP/1.1\r\n"
        f"Host: {host}\r\n"
        f"Upgrade: websocket\r\n"
        f"Connection: Upgrade\r\n"
        f"Sec-WebSocket-Key: {key}\r\n"
        f"Sec-WebSocket-Version: 13\r\n\r\n"
    ).encode("ascii")
    sock.sendall(req)
    buf = b""
    while b"\r\n\r\n" not in buf:
        ch = sock.recv(4096)
        if not ch:
            raise ConnectionError("WebSocket handshake closed")
        buf += ch
    hdr = buf.split(b"\r\n\r\n", 1)[0].decode("latin1")
    if "101 " not in hdr.splitlines()[0]:
        raise ConnectionError(f"Handshake rejected: {hdr.splitlines()[0]}")
    return sock, bytearray(buf.split(b"\r\n\r\n", 1)[1])


def ws_send_text(sock, text: str):
    payload = text.encode("utf-8")
    mask = os.urandom(4)
    n = len(payload)
    if n < 126:
        hdr = bytes([0x81, 0x80 | n])
    elif n < 65536:
        hdr = struct.pack("!BBH", 0x81, 0xFE, n)
    else:
        hdr = struct.pack("!BBQ", 0x81, 0xFF, n)
    masked = bytes(payload[i] ^ mask[i & 3] for i in range(n))
    sock.sendall(hdr + mask + masked)


def ws_recv_frame(sock, buf: bytearray):
    def need(k):
        while len(buf) < k:
            ch = sock.recv(4096)
            if not ch:
                return False
            buf.extend(ch)
        return True

    while True:
        if not need(2):
            return None, b""
        b0, b1 = buf[0], buf[1]
        op = b0 & 0x0F
        masked = (b1 & 0x80) != 0
        ln = b1 & 0x7F
        pos = 2
        if ln == 126:
            if not need(4):
                return None, b""
            ln = struct.unpack("!H", buf[2:4])[0]
            pos = 4
        elif ln == 127:
            if not need(10):
                return None, b""
            ln = struct.unpack("!Q", buf[2:10])[0]
            pos = 10
        mkey = b""
        if masked:
            if not need(pos + 4):
                return None, b""
            mkey = bytes(buf[pos:pos + 4])
            pos += 4
        if not need(pos + ln):
            return None, b""
        data = bytes(buf[pos:pos + ln])
        del buf[:pos + ln]
        if masked:
            data = bytes(data[i] ^ mkey[i & 3] for i in range(ln))
        if op == 0x09:  # ping -> pong
            sock.sendall(bytes([0x8A, 0x80]) + os.urandom(4))
            continue
        if op == 0x08:
            return None, b""
        return op, data


def spool_job(job: dict, printer: str | None, cups: str | None, fmt: str):
    title = job.get("title", "UNOS_DOC")
    if fmt == "pdf":
        payload = base64.b64decode(job["pdf_b64"])
    elif fmt == "ps":
        payload = job.get("ps", "").encode("latin1", "ignore")
    elif fmt == "pcl":
        payload = b"\x1bE" + job.get("text", "").replace("\n", "\r\n").encode("ascii", "ignore") + b"\r\n\f\x1bE"
    else:
        payload = job.get("text", "").replace("\n", "\r\n").encode("ascii", "ignore") + b"\r\n\f"

    if cups:
        cmd = ["lp", "-d", cups, "-t", title]
        subprocess.run(cmd, input=payload, check=True)
        print(f"[PRINT] Spooled '{title}' ({len(payload)} B) to CUPS queue '{cups}'", flush=True)
        return

    if printer:
        host, _, pstr = printer.partition(":")
        port = int(pstr) if pstr else 9100
        with socket.create_connection((host, port), timeout=10) as s:
            s.sendall(payload)
        print(f"[PRINT] Sent '{title}' ({len(payload)} B, {fmt.upper()}) -> {host}:{port}", flush=True)


def main():
    ap = argparse.ArgumentParser(description="UNOS Unattended Home-LAN Print Bridge")
    ap.add_argument("--server", default="uzenet.us", help="UzeNet server host (default: uzenet.us)")
    ap.add_argument("--code", default="", help="4-digit pairing code shown in UNOS PRINT.UAP")
    ap.add_argument("--user", default="", help="UzeNet username (for logged-in H:/ accounts)")
    ap.add_argument("--printer", default="", help="LAN JetDirect printer host[:port] (e.g. 192.168.1.50:9100)")
    ap.add_argument("--cups", default="", help="Local CUPS printer queue name (uses `lp -d`)")
    ap.add_argument("--format", choices=["pdf", "ps", "pcl", "raw"], default="pdf",
                    help="Wire format for JetDirect 9100 (default: pdf; use ps/pcl/raw for older printers)")
    args = ap.parse_args()
    if not args.printer and not args.cups:
        ap.error("Specify --printer <ip:9100> or --cups <queue>")
    if not args.code and not args.user:
        ap.error("Specify --code <4-digit> or --user <username>")

    print(f"UNOS Print Bridge listening on wss://{args.server}/print/ws ...", flush=True)
    while True:
        try:
            sock, buf = ws_connect(args.server, 443, "/print/ws", use_tls=True)
            ws_send_text(sock, json.dumps({"op": "sub", "code": args.code, "user": args.user}))
            print("Connected! Waiting for print jobs from UNOS...", flush=True)
            while True:
                op, data = ws_recv_frame(sock, buf)
                if op is None:
                    break
                if op == 1:
                    msg = json.loads(data.decode("utf-8", "ignore"))
                    if msg.get("type") == "job":
                        try:
                            spool_job(msg, args.printer or None, args.cups or None, args.format)
                        except Exception as exc:
                            print(f"[ERR] Print failed: {exc}", file=sys.stderr, flush=True)
        except KeyboardInterrupt:
            return
        except Exception as exc:
            print(f"[RECONNECT] {exc} — retrying in 4s...", file=sys.stderr, flush=True)
            time.sleep(4)


if __name__ == "__main__":
    main()
