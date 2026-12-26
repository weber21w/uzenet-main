#!/usr/bin/env python3
"""Hardware regression for the split-phase SPI rollback."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MIXER = (ROOT / "adpcmMixer" / "spiram_adpcm.c").read_text()
MAKEFILE = (ROOT / "default" / "Makefile").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    require("SpiRamSeqReadStart" in MIXER and
            "tor_adpcm_packed = SpiRamSeqReadU8();" in MIXER and
            "SpiRamSeqReadEnd" in MIXER,
            "ADPCM does not use one stock sequential SPI transaction")
    require("SPDR =" not in MIXER and "SPSR &" not in MIXER and
            "spi_pending" not in MIXER,
            "split-phase hardware SPI access returned")
    require("-DSOUND_MIXER=0" in MAKEFILE,
            "recovery changed the stock VSYNC mixer")
    require("-DRAM_TILES_COUNT=31" in MAKEFILE,
            "recovery reduced the RAM tile count")
    print("PASS: Pass 41 blocking SPI hardware recovery")


if __name__ == "__main__":
    main()
