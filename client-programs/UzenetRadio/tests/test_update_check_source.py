#!/usr/bin/env python3
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
source = (ROOT / "UzenetRadio.c").read_text() + (ROOT / "radio_mode3_ui.h").read_text()
protocol = (ROOT / "radio_client_protocol.h").read_text()
config = (ROOT / "radio_config.h").read_text()

required = [
    "send_rom_update_check",
    "UR_TUNNEL_UPDATER",
    "UR_UPDATER_CMD_CHECK",
    "UZENET_RADIO_BUILD",
    "UR_UPDATER_CHECK_UPDATE",
    'PSTR("UPDATE: SR TO RUN UZESPY")',
]
for token in required:
    if token not in source and token not in protocol and token not in config:
        raise SystemExit(f"FAIL: missing ROM update-check token {token}")

if "UART_DEF" in source or "CIPSTART" in source or "UZENET_RADIO_ROOM_HOST" in source:
    raise SystemExit("FAIL: update check reintroduced ESP bootstrap ownership into Radio")

# Check packet remains compact: updater tunnel frame + 13-byte binary payload.
if "const uint8_t payload_len = 1u + 8u + 4u;" not in source:
    raise SystemExit("FAIL: Radio update query is no longer compact ROMID+build")

print("PASS: Radio uses compact tunnel-5 official ROM update check without bootstrap duplication")
