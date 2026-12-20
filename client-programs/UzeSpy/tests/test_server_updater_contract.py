#!/usr/bin/env python3
from pathlib import Path
import os
import re

root = Path(__file__).resolve().parents[1]
server = os.environ.get("UZENET_SERVER_DIR", str(root.parents[1]))
if not server:
    print("SKIP: set UZENET_SERVER_DIR for live UzeNet updater contract check")
    raise SystemExit(0)

header = Path(server) / "uzenet-roms" / "uzenet-roms-protocol.h"
room = Path(server) / "uzenet-room" / "uzenet-room-server.c"
if not header.is_file() or not room.is_file():
    raise SystemExit(f"invalid UZENET_SERVER_DIR: {server}")
text = header.read_text()
room_text = room.read_text()
client_h = (root / "RomUpdater.h").read_text()
client_c = (root / "RomUpdater.c").read_text()

def val(name: str) -> int:
    m = re.search(rf"^#define\s+{re.escape(name)}\s+([^\s/]+)", text, re.M)
    if not m:
        raise AssertionError(name)
    token = re.sub(r"[uUlL]+$", "", m.group(1))
    return int(token, 0)

assert val("UZENET_ROMS_TUNNEL_ID") == 5
assert val("UZENET_ROMS_PADDED_UZE_SIZE") == 61952
assert val("UZENET_ROMS_CHUNK_BYTES") == 64
assert val("UZENET_ROMS_CMD_CHECK") == 0x01
assert val("UZENET_ROMS_CMD_CATALOG") == 0x02
assert val("UZENET_ROMS_CMD_GET") == 0x03
assert "#define US_TUNNEL_ROMS 5u" in client_h
assert "#define RU_IMAGE_BYTES          61952UL" in client_c
assert "#define RU_CHUNK_MAX            64u" in client_c
assert "#define RU_CMD_CHECK            0x01u" in client_c
assert "#define RU_CMD_CATALOG          0x02u" in client_c
assert "#define RU_CMD_GET              0x03u" in client_c
assert "TUNNEL_UPDATER" in room_text and "5" in room_text
assert val("UZENET_ROMS_GET_BYTES") == 25
assert val("UZENET_ROMS_MAX_ENTRIES") == 512
assert "#define US_ROM_MAX_ENTRIES 512u" in client_h
assert val("UZENET_ROMS_MAX_TRANSFER") >= 16777216
print("PASS: updater command/constants contract (wire and transfers covered by runtime tests)")
