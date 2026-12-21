#!/usr/bin/env python3
from __future__ import annotations

import re
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def generated_bytes(text: str) -> bytes:
    body = text.split("const uint8_t demo0[] PROGMEM = {", 1)[1].split("};", 1)[0]
    return bytes(int(value, 16) for value in re.findall(r"0x([0-9a-fA-F]{2})", body))


def main() -> None:
    demo_c = (ROOT / "Demo.c").read_text()
    demo_h = (ROOT / "Demo.h").read_text()
    defines_h = (ROOT / "Defines.h").read_text()
    game_c = (ROOT / "Game.c").read_text()
    makefile = (ROOT / "default" / "Makefile").read_text()

    assert "DEMO_RECORD ?= 0" in makefile
    assert "ifeq ($(DEMO_RECORD),1)" in makefile
    assert "EEPROM_TARGET = $(PROJECT).eep" in makefile
    assert "all: $(RESOURCES) $(EXTERNAL_RESOURCES) $(TARGET) $(PROJECT).hex $(EEPROM_TARGET)" in makefile
    assert "WITH_ATTRACT_DEMOS ?= 1" in makefile
    assert "ATTRACT_IDLE_FRAMES ?= 900" in makefile
    assert "DEMO_PAD_ONLY ?= 1" in makefile
    assert "-DDEMO_PAD_ONLY=$(DEMO_PAD_ONLY)" in makefile
    assert "#define DEMO_PAD_ONLY 1" in defines_h
    assert "#define WITH_ATTRACT_DEMOS 1" in defines_h
    assert "#define ATTRACT_IDLE_FRAMES 900" in defines_h
    assert "Demo_RecordStart(seed, Game_IsMultiplayer())" in game_c
    menu_c = (ROOT / "Menu.c").read_text()
    assert "if(Demo_HasAny() && input == 0)" in menu_c
    assert "Menu_DrawAttractCountdown" not in menu_c
    assert "DEMO IN" not in menu_c
    assert "menu->fizzleFade < ATTRACT_IDLE_FRAMES" in menu_c
    assert "if(Demo_HasAny() && joy == 0)" not in menu_c
    assert "-DVM23_ENABLE_TEXT=$(VM23_ENABLE_TEXT)" in makefile
    assert "-DSPI_RAM=$(SPI_RAM_ENABLED)" in makefile
    assert "Sound_SetSfxEnabled(false);" in game_c
    assert "Sound_SetMusicEnabled(false);" in game_c
    assert "Sound_SetSfxEnabled((Game_demoAudioFlags & GAME_DEMO_AUDIO_SFX) != 0);" in game_c
    assert "Sound_SetMusicEnabled((Game_demoAudioFlags & GAME_DEMO_AUDIO_MUSIC) != 0);" in game_c
    assert "Demo_RecordFrame(input0, turn0, input1, turn1)" in game_c
    assert "BTN_START | BTN_SELECT" in game_c
    assert "SpiStore_Write(DEMO_RECORD_SPI_PAGE" in demo_c
    assert "Demo_recordUseSpi = SpiStore_IsAvailable()" in demo_c
    assert "Development fallback for hardware/emulators without SPI RAM" in demo_c
    assert "Mouse motion deliberately does not split RLE runs" in demo_c
    assert "Font_PrintString(PSTR(\"REC\")" in game_c
    assert "WaitVsync(30)" in game_c
    assert "before any input from the next level" in game_c
    assert "Game_SaveDemoRecording();" in game_c
    assert "Demo_RecordEepromWrite(DEMO_EEPROM_MAGIC_ADDR, DEMO_EEPROM_MAGIC)" in demo_c
    assert "#define DEMO_FLAG_TURN_VALUES 0x02" in demo_h
    assert "#if DEMO_RECORD\n#define DEMO_FLAG_TRUNCATED" in demo_h
    assert "DEMO_DATA_HAS_TURN_VALUES" in demo_c
    assert "DEMO_DATA_PACKED_PAD" in demo_c
    assert "Demo_inputDictionary" in demo_c

    # Attract input must remain authoritative for the whole gameplay tick.
    # The old control flow read Demo_ReadInputs(), then fell through to the
    # ordinary single-player branch and replaced input0 with localInput (zero
    # while the attract demo is unattended).
    demo_input_branch = re.search(
        r"if\(Demo_IsActive\(\)\)\{.*?Demo_ReadInputs.*?\}else\s*#endif\s*\{(.*?)\n\t\}",
        game_c,
        re.S,
    )
    assert demo_input_branch is not None
    assert "input0 = localInput;" in demo_input_branch.group(1)
    assert game_c.index("Demo_ReadInputs") < game_c.index("// Only live games consume controller or network input")

    image = bytearray([0xFF] * 2048)
    image[0:4] = bytes((0xD3, 0x02, 0x34, 0x12))
    # 30 neutral frames, then two records with identical pad input but
    # different mouse turns. Pad-only conversion should merge those records.
    image[4:14] = bytes((30, 0x00, 0, 3, 0x04, 2, 5, 0x04, 3, 0))

    with tempfile.TemporaryDirectory() as temporary:
        temporary_path = Path(temporary)
        eeprom = temporary_path / "demo.eep"
        output = temporary_path / "DemoData.inc.h"
        eeprom.write_bytes(image)
        result = subprocess.run(
            [
                "python3",
                str(ROOT / "Tools" / "eeprom_demo_to_inc.py"),
                str(eeprom),
                "-o",
                str(output),
            ],
            check=True,
            text=True,
            capture_output=True,
        )
        generated = output.read_text()
        data = generated_bytes(generated)
        assert "#define DEMO_COUNT 1" in generated
        assert "#define DEMO_DATA_HAS_TURN_VALUES 0" in generated
        assert "#define DEMO_DATA_PACKED_PAD 1" in generated
        assert "#define DEMO_DATA_OMIT_FLAGS 1" in generated
        assert data == bytes((0x34, 0x12, 0x1e, 0x28, 0x00))
        assert "frames=38" in result.stdout
        assert "pad-only" in result.stdout
        assert "flash_bytes=5" in result.stdout
        assert "saved=8" in result.stdout

        full_output = temporary_path / "DemoDataFull.inc.h"
        full = subprocess.run(
            [
                "python3",
                str(ROOT / "Tools" / "eeprom_demo_to_inc.py"),
                str(eeprom),
                "--keep-turn-values",
                "-o",
                str(full_output),
            ],
            check=True,
            text=True,
            capture_output=True,
        )
        full_generated = full_output.read_text()
        assert "#define DEMO_DATA_HAS_TURN_VALUES 1" in full_generated
        assert "#define DEMO_DATA_PACKED_PAD 0" in full_generated
        assert "#define DEMO_DATA_OMIT_FLAGS 0" in full_generated
        assert generated_bytes(full_generated) == bytes(
            (0x02, 0x34, 0x12, 30, 0x00, 0, 3, 0x04, 2, 5, 0x04, 3, 0)
        )
        assert "pad+turn" in full.stdout

        trimmed_output = temporary_path / "DemoDataTrimmed.inc.h"
        trimmed = subprocess.run(
            [
                "python3",
                str(ROOT / "Tools" / "eeprom_demo_to_inc.py"),
                str(eeprom),
                "--trim-frames",
                "3",
                "-o",
                str(trimmed_output),
            ],
            check=True,
            text=True,
            capture_output=True,
        )
        assert "frames=35" in trimmed.stdout
        assert "trimmed=3" in trimmed.stdout

        neutral_output = temporary_path / "DemoDataNeutralTrimmed.inc.h"
        neutral = subprocess.run(
            [
                "python3",
                str(ROOT / "Tools" / "eeprom_demo_to_inc.py"),
                str(eeprom),
                "--trim-tail-neutral",
                "-o",
                str(neutral_output),
            ],
            check=True,
            text=True,
            capture_output=True,
        )
        assert "frames=38" in neutral.stdout
        assert "trimmed=" not in neutral.stdout

    print("demo recorder/converter source regression OK")


if __name__ == "__main__":
    main()
