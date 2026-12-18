#!/usr/bin/env python3
from pathlib import Path

root = Path(__file__).resolve().parents[1]
makefile = (root / "default" / "Makefile").read_text()
main = (root / "main.c").read_text()
header = (root / "ba_uzenet.h").read_text()
source = (root / "ba_uzenet.c").read_text()

checks = {
    "optional network build switch": "UZENET ?= 0" in makefile,
    "kernel UART enabled only for network build": "-DUART=1" in makefile,
    "receive ring configured": "UART_RX_BUFFER_SIZE=$(UZENET_RX_BUFFER_SIZE)" in makefile,
    "transmit ring configured": "UART_TX_BUFFER_SIZE=$(UZENET_TX_BUFFER_SIZE)" in makefile,
    "inline mixer retained": "-DSOUND_MIXER=MIXER_TYPE_INLINE" in makefile,
    "fifth channel disabled for UART cycles": "-DSOUND_CHANNEL_5_ENABLE=0" in makefile,
    "network object conditional": "ifeq ($(UZENET),1)\nOBJECTS += ba_uzenet.o" in makefile,
    "normal frontend calls compiled out": "#if BA_ENABLE_UZENET" in main,
    "profile changes force rebuild": "PROFILE_STAMP = .build-profile-uzenet-$(UZENET)" in makefile,
    "frontend initializes transport": "BA_UzeNetInit();" in main,
    "frontend services transport": "BA_UzeNetPoll();" in main,
    "nonblocking kernel RX API": "UartReadChar()" in source,
    "nonblocking kernel TX API": "UartSendChar(" in source,
    "AVR RX interrupt not enabled": "RXCIE0" not in source,
    "bounded payload": "BA_UZENET_MAX_PAYLOAD 24u" in header,
}

failed = [name for name, ok in checks.items() if not ok]
if failed:
    for name in failed:
        print(f"FAIL {name}")
    raise SystemExit(1)

for name in checks:
    print(f"PASS {name}")
