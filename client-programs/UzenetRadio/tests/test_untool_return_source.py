"""The Radio's handoff to UN_TOOL must name the file UN_TOOL loads to return.

UN_TOOL turns the packed 8.3 target in the record into "/NAME.EXT" and loads
it, so the target must be the Makefile's RETURN_UZE. The reason byte must map
the network results UN_TOOL can act on, and a no-saved-link failure must not
retry by itself.
"""
from pathlib import Path
import re
root = Path(__file__).resolve().parents[1]
make = (root / "default/Makefile").read_text()
radio = (root / "UzenetRadio.c").read_text()
task = (root / "radio_network_task.h").read_text()
header = (root / "uzenet_boot_handoff.h").read_text()

ret = re.search(r"^RETURN_UZE\s*=\s*(\S+)", make, re.M).group(1)
name, ext = ret.split(".")
packed = name.ljust(8) + ext.ljust(3)
assert f'PSTR("{packed}")' in radio, (ret, packed)
assert len(packed) == int(re.search(r"UZ_BOOT_HANDOFF_TARGET_LEN\s+(\d+)u", header).group(1))
# The record is written only for UN_TOOL, from the borrowed sector buffer.
body = radio[radio.index("static void boot_sd_utility("):]
body = body[:body.index("FS_Init(")]
assert "RADIO_BOOT_TARGET_UZESPY" in body and "SpiRamSeqWriteStart(UZ_BOOT_HANDOFF_BANK,UZ_BOOT_HANDOFF_ADDR)" in body
assert "boot_sector+UZ_BOOT_HANDOFF_SIZE" in body
# Reasons: Wi-Fi and missing link map to UN_TOOL's steps; others are manual.
assert "r==RADIO_NET_WIFI?UZ_BOOT_REASON_NO_WIFI:" in task
assert "r==RADIO_NET_SETUP?UZ_BOOT_REASON_NO_LINK:UZ_BOOT_REASON_MANUAL" in task
assert re.search(r"retry=\(.*\)\s*&&\s*\n\s*result!=RADIO_NET_SETUP;", task)
# The first link check pings before any reset, once per start.
begin = task[task.index("static void network_begin("):task.index("static void network_failed(")]
assert begin.index("network_link(120u)") < begin.index("network_start_reset()")
print("PASS: Radio return record names RETURN_UZE, maps setup reasons, and the first link check pings before resetting")
