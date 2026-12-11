#!/usr/bin/env python3
from __future__ import annotations
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parent.parent
metadata = json.loads((ROOT / "official-rom.json").read_text())
config = (ROOT / "radio_config.h").read_text()
source = (ROOT / "UzenetRadio.c").read_text()
makefile = (ROOT / "default" / "Makefile").read_text()
match = re.search(r'^#define\s+UZENET_RADIO_ROM_ID\s+"([^"]+)"', config, re.M)
assert match, "UZENET_RADIO_ROM_ID default missing"
assert metadata["room_rom_id"] == match.group(1)
assert len(metadata["room_rom_id"].encode("ascii")) == 8
assert metadata["file_name"] == "UN_RADIO.UZE"
assert isinstance(metadata["build"], int) and 1 <= metadata["build"] <= 0xffffffff
assert 'uzenet_rom_metadata.py ../official-rom.json --field build' in makefile, \
    "release build is not sourced from official-rom.json"
assert '-DUZENET_RADIO_BUILD=$(ROM_BUILD)UL' in makefile, \
    "release build is not injected into AVR compile"
header = (ROOT / 'uzenet_rom_identity.h').read_text()
assert '#define UZENET_ROM_IDENTITY_MAGIC "UZROMID1"' in header
assert 'UZENET_ROM_IDENTITY_DEFINE(radio_release_metadata, UZENET_RADIO_ROM_ID, UZENET_RADIO_BUILD)' in source, \
    "shared embedded release marker missing"
print("PASS: official ROM identity/build drives release compile and embedded marker")
