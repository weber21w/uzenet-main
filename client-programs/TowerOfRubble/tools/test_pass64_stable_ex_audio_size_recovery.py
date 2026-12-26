#!/usr/bin/env python3
"""Regressions for Pass 64 stable EX audio and .UZE headroom recovery."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text(encoding="utf-8")
MAKE = (ROOT / "default" / "Makefile").read_text(encoding="utf-8")
ADPCM_C = (ROOT / "adpcmMixer" / "spiram_adpcm.c").read_text(encoding="utf-8")
ADPCM_H = (ROOT / "adpcmMixer" / "spiram_adpcm.h").read_text(encoding="utf-8")


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def region(start: str, end: str) -> str:
    a = SOURCE.index(start)
    b = SOURCE.index(end, a)
    return SOURCE[a:b]


def main() -> None:
    require("soundMixerCustom.o" in MAKE and "soundMixerSpiRamAdpcm.o" not in MAKE,
            "EX must link the stable frame-bank mixer, not the experimental scanline mixer")
    require("uzeboxVideoEngineEx.o" in MAKE and "tor_spiram_restore.o" in MAKE,
            "EX must restore the smaller SPI-backed Mode 3 video path")
    require("-DSOUND_MIXER=0 -DNO_CHANNELS=1" in MAKE,
            "EX stable audio flags missing")
    require("-DAUDIO_OUT_HSYNC_CYCLES" not in MAKE and "MIXER_TYPE_CUSTOM" not in MAKE,
            "scanline mixer timing ABI should not be compiled into EX")

    quiet = region("static void TorQuietExMixerNow(void)",
                   "static void TorCustomMixerInit(void)")
    require("TorAdpcmStop();" in quiet and
            quiet.count("TorCustomMixerSilence();") >= 2 and
            "TorAdpcmMixInactiveBank();" in quiet,
            "quiet helper must drain/clear both frame-bank mixer banks")

    wait = region("static void TorWaitVsync", "extern bool volatile fadeActive")
    require("TorSpiRestoreBackground();" in wait and
            "TorAdpcmMixInactiveBank();" in wait and
            "Uzenet_Update();" in wait,
            "WaitVsync wrapper must restore sprites, refill audio, and service UzeNet")

    require("void TorAdpcmMixInactiveBank(void);" in ADPCM_H,
            "foreground ADPCM refill API missing from header")
    require("mix_buf[mix_pos+i] = 128;" in ADPCM_C and
            "TorAdpcmDecode2Bit(tor_adpcm_packed & 3)" in ADPCM_C,
            "stable known-good 2-bit ADPCM bank mixer was not restored")
    require("TorAdpcmSfxStartCached" not in SOURCE and "TorAdpcmCacheSfx" not in SOURCE,
            "scanline-only cached SFX path should not remain in TowerOfRubble.c")
    print("PASS: stable EX audio path and size-recovery wiring restored")


if __name__ == "__main__":
    main()
