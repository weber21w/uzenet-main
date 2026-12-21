#!/usr/bin/env python3
"""Compile the Super Mouse decoder and audit UzeVBP/manual polling modes."""

from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main() -> None:
    with tempfile.TemporaryDirectory() as tmp_name:
        tmp = Path(tmp_name)
        (tmp / "avr").mkdir()
        (tmp / "avr" / "pgmspace.h").write_text(
            "#ifndef AVR_PGMSPACE_H\n#define AVR_PGMSPACE_H\n"
            "#define PROGMEM\n#define PSTR(s) (s)\n"
            "#endif\n"
        )
        (tmp / "uzebox.h").write_text(
            "#ifndef UZEBOX_H\n#define UZEBOX_H\n#include <stdint.h>\n"
            "typedef uint8_t u8; typedef uint16_t u16;\n#endif\n"
        )
        (tmp / "keyboard.h").write_text("#ifndef KEYBOARD_H\n#define KEYBOARD_H\n#endif\n")
        harness = tmp / "test.c"
        harness.write_text(
            '#include <assert.h>\n#include "SuperMouse.h"\n'
            "int main(void){ int8_t turn = 99;\n"
            "  assert(SuperMouse_ApplyMotion(0, 0x8181, INPUT_A, 4, &turn) == INPUT_A);\n"
            "  assert(turn == 0);\n"
            "  assert(SuperMouse_ApplyMotion(SUPER_MOUSE_LEFT_BUTTON, 0, 0, 4, &turn) == 0);\n"
            "  assert(SuperMouse_ApplyMotion(SUPER_MOUSE_SIGNATURE, 0, INPUT_B, 4, &turn) == INPUT_B);\n"
            "  assert(SuperMouse_ApplyMotion(SUPER_MOUSE_SIGNATURE | SUPER_MOUSE_LEFT_BUTTON, 0, 0, 4, &turn) == INPUT_B);\n"
            "  assert(SuperMouse_ApplyMotion(SUPER_MOUSE_SIGNATURE, 0x007f, 0, 4, &turn) == 0);\n"
            "  assert(turn == 32);\n"
            "  assert(SuperMouse_ApplyMotion(SUPER_MOUSE_SIGNATURE, 0x00ff, 0, 4, &turn) == 0);\n"
            "  assert(turn == -32);\n"
            "  assert(SuperMouse_ApplyMotion(SUPER_MOUSE_SIGNATURE, 0x0001, 0, 4, &turn) == 0);\n"
            "  assert(turn == 1);\n"
            "  assert(SuperMouse_ApplyMotion(SUPER_MOUSE_SIGNATURE, 0x0081, 0, 4, &turn) == 0);\n"
            "  assert(turn == -1);\n"
            "  assert(SuperMouse_ApplyMotion(SUPER_MOUSE_SIGNATURE, 0x0004, 0, 1, &turn) == 0);\n"
            "  assert(turn == 1);\n"
            "  assert(SuperMouse_ApplyMotion(SUPER_MOUSE_SIGNATURE, 0x0004, 0, 8, &turn) == 0);\n"
            "  assert(turn == 8);\n"
            "  assert(SuperMouse_ApplyMotion(SUPER_MOUSE_SIGNATURE, 0x7f00, INPUT_A, 4, &turn) == INPUT_A);\n"
            "  assert(turn == 0);\n"
            "  return 0;\n}\n"
        )
        exe = tmp / "test"
        subprocess.run([
            "gcc", "-std=gnu99", "-O2", "-Wall", "-Wextra", "-Werror",
            "-DWITH_SUPER_MOUSE=1", "-DSUPER_MOUSE_MAX_TURN=32", f"-I{tmp}", f"-I{ROOT}",
            str(ROOT / "SuperMouse.c"), str(harness), "-o", str(exe),
        ], check=True)
        subprocess.run([str(exe)], check=True)

    makefile = (ROOT / "default" / "Makefile").read_text()
    screen = (ROOT / "Screen.c").read_text()
    header = (ROOT / "SuperMouse.h").read_text()
    assert "-DCONTROLLERS_VSYNC_READ=0" in makefile
    assert "SNES_MOUSE" not in makefile
    assert "SUPER_MOUSE_HALF_MAGNITUDE" not in makefile
    assert "SUPER_MOUSE_FULL_MAGNITUDE" not in makefile
    assert "SUPER_MOUSE_MAX_TURN ?= 32" in makefile
    assert "SUPER_MOUSE_MIN_MAGNITUDE" not in makefile
    assert "magnitude != 0U" in (ROOT / "SuperMouse.c").read_text()
    assert "Input_mouseSensitivity" in screen
    assert "ReadJoypad(" not in screen and "ReadJoypadExt(" not in screen
    assert '#define INPUT_WAIT_200NS() asm volatile("lpm\\n\\tlpm\\n\\t")' in screen
    assert "for(i = 0; i < 9; i++)" in screen
    assert "for(j = 0; j < 34; j++)" in screen
    gate = screen.index("if(Input_controlMode != INPUT_CONTROL_SUPER_MOUSE)")
    ext = screen.index("joypad1_status_hi <<= 1;")
    assert gate < ext, "JOYPAD mode must return before the extended mouse clocks"
    assert "Input_SelectJoypadReport" in screen
    assert "input |= INPUT_STRAFE_LEFT;" in screen
    assert "input |= INPUT_STRAFE_RIGHT;" in screen
    assert "#define SUPER_MOUSE_LEFT_BUTTON 0x0100U" in header
    print("Super Mouse/control-mode regression OK")


if __name__ == "__main__":
    main()
