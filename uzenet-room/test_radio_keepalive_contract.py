#!/usr/bin/env python3
"""Cross-service regression for long-lived UzeSpy radio sessions."""

from pathlib import Path
import re


ROOT = Path(__file__).resolve().parent
ROOM = (ROOT / "uzenet-room-server.c").read_text()
RADIO = (ROOT.parent / "uzenet-radio" / "uzenet-radio-server.c").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


timeout = re.search(
    r"now_us\(\) - c->last_activity_us > ([0-9]+)ULL", ROOM
)
require(timeout is not None, "room inactivity timeout is missing")
require(int(timeout.group(1)) >= 30_000_000,
        "room inactivity timeout is unexpectedly shorter than 30 seconds")
require('strcmp(cmd, "Ping") == 0' in RADIO and '"PONG"' in RADIO,
        "radio sidecar no longer implements the client keepalive command")
require("c->last_activity_us = now_us();" in ROOM,
        "room does not refresh activity after reading client traffic")
require("UZ_PERM_RADIO_USE" in ROOM and "static const uint8_t denied[]" in ROOM,
        "room no longer enforces the Radio permission")
require("UZ_PERM_ROOM_USE" in ROOM and "tunnel_permission_bit" in ROOM,
        "room login or per-tunnel permission enforcement is missing")
require("TUNNEL_LICHESS" in ROOM and "UZ_PERM_LICHESS_USE" in ROOM,
        "Room tunnel 6 is not protected by the Lichess permission")
require("default: return 0;" in ROOM,
        "unknown service tunnels are not denied by default")
require("#define ALLOW_PLAINTEXT 0" in ROOM,
        "production Room unexpectedly accepts plaintext device credentials")

clock_body=re.search(r'static uint64_t now_us\(void\)\{(.*?)\n\}',ROOM,re.S).group(1)
require('CLOCK_MONOTONIC' in clock_body and 'gettimeofday' not in clock_body,
        'elapsed timers must not expire when NTP moves the wall clock backwards')

print("PASS: keepalive, Room/tunnel permissions, deny-by-default, and TLS")
