#!/usr/bin/env python3
from pathlib import Path
root = Path(__file__).resolve().parents[1]
game = (root / "Game.c").read_text()
screen = (root / "Screen.c").read_text()
defines = (root / "Defines.h").read_text()
serial_h = (root / "SerialLink.h").read_text()
makefile = (root / "default" / "Makefile").read_text()

assert "rawLocalInput = Input_ReadLocalGameplay(&joy, &rawLocalTurn);" in game
block = game[game.index("static bool Game_TickInGame"):game.index("bool Game_Tick(void)")]
assert block.count("Input_ReadLocalGameplay(&joy, &rawLocalTurn)") == 1, "network gameplay must read one controller report"
assert "ReadJoypad(0)" not in block, "gameplay must use the paired low/extended reader"
assert "uint8_t Input_FromJoypad(u16 joy)" in screen
assert "uint8_t Input_ReadLocalGameplay(u16 *joyOut, int8_t *mouseTurn)" in screen
assert "static u16 Input_SelectJoypadReport(void)" in screen
assert "ReadJoypad(0)" not in screen
assert "ReadJoypadExt(0)" not in screen
assert "void Input_Poll(void)" in screen
assert "-DCONTROLLERS_VSYNC_READ=0" in makefile
assert "SNES_MOUSE" not in makefile
assert "#define WITH_LINK_CHAT 0" in defines
assert "SERIAL_LINK_PROTOCOL_VERSION" not in serial_h
assert "UART_RX_BUFFER_SIZE=64" in makefile
assert "UART_TX_BUFFER_SIZE=16" in makefile
print("movement baseline audit OK")

assert "SerialLink_BeginGameplay(readyToken)" in game
assert "SERIAL_LINK_READY" in (root / "SerialLink.c").read_text()
assert "WITH_LINK_CHAT ?= 0" in makefile
