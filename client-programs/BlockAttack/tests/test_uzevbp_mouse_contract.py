#!/usr/bin/env python3
from pathlib import Path

root = Path(__file__).resolve().parents[1]
source = (root / "ba_input_device.c").read_text()
header = (root / "ba_input_device.h").read_text()
main = (root / "main.c").read_text()
make = (root / "default" / "Makefile").read_text()

assert "#define MOUSE_SIGNATURE 0x8000u" in header
assert "#define BA_MOUSE_SIGNATURE ((u16)MOUSE_SIGNATURE)" in header
assert "#define BA_MOUSE_LEFT_RAW  ((u16)BTN_MOUSE_LEFT)" in header
assert "#define BA_MOUSE_RIGHT_RAW ((u16)BTN_MOUSE_RIGHT)" in header
assert "for(i=0;i<8+1;i++) BA_WAIT_200NS();" in source
assert "for(u8 j=0;j<33+1;j++) BA_WAIT_200NS();" in source
assert "if(!((joypad1_status_lo | joypad2_status_lo) & BA_MOUSE_SIGNATURE)) return;" in source
assert "joypad1_status_lo >>= 1;" in source and "joypad1_status_hi <<= 1;" in source
assert "-DCONTROLLERS_VSYNC_READ=0" in make
assert "BTN_START+BTN_SELECT+BTN_Y+BTN_B" in source
assert "-DBA_ENABLE_MOUSE=1" in make
assert "MOUSE_STEP ?= 8" in make
assert "-DBA_MOUSE_COUNTS_PER_CELL=$(MOUSE_STEP)" in make
# Stock SNES_MOUSE must not be enabled by the build; only the explanatory
# comment may mention it.
active = [ln for ln in make.splitlines() if "SNES_MOUSE" in ln and not ln.lstrip().startswith("#")]
assert not active
assert "ReadJoypad(" not in main
assert main.count("BA_InputDevicePoll();") >= 3
assert "BA_WaitFrame();\n\t\tBA_InputDevicePoll();" in main
assert "BA_NetworkWaitVsync(&ba_netplay, 1u);" in main

print("UzeVBP mouse timing/build contract: ok")
