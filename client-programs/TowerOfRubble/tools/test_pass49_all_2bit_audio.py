#!/usr/bin/env python3
"""Regressions for all-2-bit EX audio and pause-menu effects."""

from pathlib import Path
import math
import re


ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
HEADER = (ROOT / "TowerOfRubble.h").read_text()
MIXER = (ROOT / "adpcmMixer" / "spiram_adpcm.c").read_text()
MIXER_H = (ROOT / "adpcmMixer" / "spiram_adpcm.h").read_text()
CFG = (ROOT / "data" / "sd-resource-gen.cfg").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    title = (ROOT / "data" / "pcm" / "title.raw").read_bytes()
    click = (ROOT / "data" / "pcm" / "menu-click.raw").read_bytes()
    blip = (ROOT / "data" / "pcm" / "menu-blip.raw").read_bytes()

    title_bytes = math.ceil(len(title) / 4)
    click_bytes = math.ceil(len(click) / 4)
    blip_bytes = math.ceil(len(blip) / 4)
    require((title_bytes, click_bytes, blip_bytes) == (64791, 162, 469),
            "2-bit encoded lengths do not match the source PCM")

    for resource in ("intro.raw", "title.raw", "map.raw",
                     "menu-click.raw", "menu-blip.raw"):
        require(f"{resource},0,0,6,NULL" in CFG,
                f"{resource} is not configured for 2-bit ADPCM")
    require(",0,0,5,NULL" not in CFG,
            "a 1-bit dconvert resource remains")

    require("TOR_ADPCM_CODEC_1BIT" not in MIXER_H + MIXER and
            "TorAdpcmDecode1Bit" not in MIXER,
            "1-bit decoder code remains")
    require(re.search(
        r"void TorAdpcmStart\(u32 start, u32 length, u8 volume, u8 loop\)",
        MIXER,
    ), "obsolete codec argument remains in TorAdpcmStart")
    require("tor_adpcm_symbols_left = 4;" in MIXER and
            "tor_sfx_symbols_left = 4;" in MIXER,
            "music and SFX are not both four-symbol packed streams")
    require("TorAdpcmDecode2Bit(tor_adpcm_packed & 3)" in MIXER and
            "TorAdpcmDecodeSfx(tor_sfx_packed & 3)" in MIXER,
            "music or SFX does not consume 2-bit symbols")

    require("#define TOR_ADPCM_TITLE_BYTES\t64791UL" in HEADER and
            "#define TOR_ADPCM_MENU_CLICK_BYTES\t162U" in HEADER and
            "#define TOR_ADPCM_MENU_BLIP_BYTES\t469U" in HEADER,
            "exact encoded-length constants are stale")
    require("TOR_SPI_SFX_END_OFFSET <= 0xFE00U" in HEADER,
            "shortened 2-bit effects are not range-checked")
    require(64225 + click_bytes + blip_bytes == 64856 and
            65024 - 64856 == 168,
            "SPI tail calculation changed")

    menu = SOURCE[
        SOURCE.index("u8 InGameMenu(u8 instigator)"):
        SOURCE.index("const char uzenet_test_user")
    ]
    require("TorTriggerFx(TOR_PATCH_MENU_MOVE,200,1);" in menu and
            "TorTriggerFx(TOR_PATCH_MENU_ADJUST,200,1);" in menu,
            "pause menu does not trigger movement and confirmation effects")

    print("PASS: title, level, intro, and menu effects use 2-bit ADPCM")


if __name__ == "__main__":
    main()
