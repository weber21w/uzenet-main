#!/usr/bin/env python3
"""Small software stand-in for the ESP8266 UzeNet TLS/login path.

Examples:
  # First association: certificate + existing 8-digit device code
  ./uzenet-cert-client.py HOST --cert client.crt --key client.key --code 12345678

  # Normal new-client login: certificate only
  ./uzenet-cert-client.py HOST --cert client.crt --key client.key

The tool deliberately does not validate the UzeNet server CA by default, matching
current ESP-AT Provisioning V2 client-certificate path. Use --ca when testing a CA-verified
configuration.
"""
from __future__ import annotations

import argparse
import socket
import ssl
import sys

UN_CMD_ROM_IDENTIFY = 0x20
UN_CMD_SET_AUTO_FILTER = 0x26
UN_CMD_CHECK_RSVP = 0x35
UN_EVT_RSVP_RESULT = 0x36


def probe(rom: bytes, auto_filter: int, mode: int) -> bytes:
    if len(rom) != 8:
        raise ValueError("ROM ID must be exactly eight ASCII bytes")
    return bytes((UN_CMD_ROM_IDENTIFY,)) + rom + bytes(
        (
            UN_CMD_SET_AUTO_FILTER,
            (auto_filter >> 8) & 0xFF,
            auto_filter & 0xFF,
            UN_CMD_CHECK_RSVP,
            mode & 0xFF,
        )
    )


def receive_rsvp(sock: ssl.SSLSocket) -> bytes:
    first = sock.recv(1)
    if first != bytes((UN_EVT_RSVP_RESULT,)):
        raise RuntimeError(
            "server rejected login/probe" if not first else f"unexpected first byte {first.hex()}"
        )
    # The server uses 3 bytes for TCP-gameplay probes and 10 bytes otherwise.
    sock.settimeout(0.15)
    data = bytearray(first)
    try:
        while len(data) < 10:
            chunk = sock.recv(10 - len(data))
            if not chunk:
                break
            data.extend(chunk)
    except TimeoutError:
        pass
    return bytes(data)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("host")
    parser.add_argument("--port", type=int, default=34567)
    parser.add_argument("--cert", required=True)
    parser.add_argument("--key", required=True)
    parser.add_argument("--ca")
    parser.add_argument("--code", help="8-digit code for first certificate association")
    parser.add_argument("--rom", default="ESPTEST1")
    parser.add_argument("--filter", type=lambda value: int(value, 0), default=0)
    parser.add_argument("--mode", type=lambda value: int(value, 0), default=0)
    args = parser.parse_args()

    if args.code is not None and (len(args.code) != 8 or not args.code.isdigit()):
        parser.error("--code must contain exactly eight decimal digits")
    try:
        rom = args.rom.encode("ascii")
    except UnicodeEncodeError:
        parser.error("--rom must be ASCII")
    if len(rom) != 8:
        parser.error("--rom must contain exactly eight ASCII characters")

    context = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    context.load_cert_chain(args.cert, args.key)
    if args.ca:
        context.load_verify_locations(args.ca)
        context.check_hostname = True
        context.verify_mode = ssl.CERT_REQUIRED
    else:
        context.check_hostname = False
        context.verify_mode = ssl.CERT_NONE

    payload = probe(rom, args.filter, args.mode)
    if args.code is not None:
        payload = args.code.encode("ascii") + payload

    with socket.create_connection((args.host, args.port), timeout=10) as raw:
        with context.wrap_socket(raw, server_hostname=args.host) as tls:
            tls.sendall(payload)
            result = receive_rsvp(tls)
            print(
                f"TLS {tls.version()} · {'associated/login' if args.code else 'certificate-only login'} "
                f"· RSVP {result.hex(' ')}"
            )
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ssl.SSLError, RuntimeError, ValueError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        raise SystemExit(1)
