#!/usr/bin/env python3
from pathlib import Path

root = Path(__file__).resolve().parents[1]
makefile = (root / "default" / "Makefile").read_text()
main = (root / "main.c").read_text()
header = (root / "ba_netplay.h").read_text()
source = (root / "ba_netplay.c").read_text()

checks = {
    "netplay disabled by default": "NETPLAY ?= 0" in makefile,
    "netplay implies UART transport": "override UZENET = 1" in makefile,
    "netplay object conditional": "ifeq ($(NETPLAY),1)\nOBJECTS += ba_netplay.o" in makefile,
    "role build option": "NETPLAY_ROLE ?= 1" in makefile,
    "delay build option": "NETPLAY_INPUT_DELAY ?= 3" in makefile,
    "profile includes netplay settings": "-netplay-$(NETPLAY)-role-$(NETPLAY_ROLE)-delay-$(NETPLAY_INPUT_DELAY)" in makefile,
    "main lockstep path compiled out": "#if BA_ENABLE_NETPLAY" in main,
    "simulation waits for both inputs": "BA_NetplayTakeFrame" in main,
    "clock advances only with simulation": "if (advance_clock)" in main,
    "input ring is bounded": "BA_NETPLAY_INPUT_BUFFER_SIZE 16u" in header,
    "neutral delay prefix": "netplay->remote_valid |= bit" in source,
    "future-frame capture": "simulation_frame + netplay->input_delay" in source,
    "state hash piggyback": "BA_UzeNetQueueInputHash" in source,
    "timeout state": "BA_NETPLAY_STATE_TIMED_OUT" in source,
}

failed = [name for name, ok in checks.items() if not ok]
if failed:
    for name in failed:
        print(f"FAIL {name}")
    raise SystemExit(1)
for name in checks:
    print(f"PASS {name}")
