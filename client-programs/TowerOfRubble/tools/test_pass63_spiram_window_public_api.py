#!/usr/bin/env python3
"""Historical Pass 63 guard.

Pass 64 deliberately backs out the experimental scanline SPI-RAM mixer because
hardware testing reported unrecognizable audio and the EX image exceeded the
.UZE size limit. Keep this test as a regression that TowerOfRubble.c no longer
depends on the scanline mixer's private SPI gate.
"""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text(encoding="utf-8")
MAKE = (ROOT / "default" / "Makefile").read_text(encoding="utf-8")
HEADER = (ROOT / "adpcmMixer" / "spiram_adpcm.h").read_text(encoding="utf-8")


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def region(start: str, end: str) -> str:
    a = SOURCE.index(start)
    b = SOURCE.index(end, a)
    return SOURCE[a:b]


def main() -> None:
    window = region("static void TorSpiRamReadWindowed", "/* gconvert emits")
    require("spiram_adpcm_spi_enabled" not in SOURCE,
            "TowerOfRubble.c must not access the private scanline-mixer SPI gate")
    require("TorAdpcmPauseScanlineSpi" not in SOURCE and
            "TorAdpcmResumeScanlineSpi" not in SOURCE,
            "TowerOfRubble.c should not depend on scanline mixer pause/resume APIs")
    require("SpiRamAdpcmWaitSpiRamWindow" not in window,
            "stable frame-bank mixer does not need scanline SPI window waits")
    require("soundMixerCustom.o" in MAKE and "soundMixerSpiRamAdpcm.o" not in MAKE,
            "EX should use the stable frame-bank mixer after the Pass 64 rollback")
    require("TorAdpcmMixInactiveBank" in HEADER,
            "stable mixer foreground refill API is missing")
    print("PASS: Tower no longer depends on private scanline SPI gate")


if __name__ == "__main__":
    main()
