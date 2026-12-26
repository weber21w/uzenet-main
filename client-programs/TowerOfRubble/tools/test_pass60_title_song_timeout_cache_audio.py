#!/usr/bin/env python3
"""Regressions for Pass 60 title-song attract timeout and EX cache-load silence."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
STATUS = (ROOT / "BUILD_STATUS.md").read_text()
AUDIO_DOC = (ROOT / "TOR_AUDIO_MODES.md").read_text()
UZENET_DOC = (ROOT / "docs" / "UzenetCompactProtocol.md").read_text()
UZENET_C = (ROOT / "uzenet.c").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def region(start: str, end: str) -> str:
    a = SOURCE.index(start)
    b = SOURCE.index(end, a)
    return SOURCE[a:b]


def main() -> None:
    require("#if TOR_BUILD_EX" in SOURCE and
            "TOR_ADPCM_TITLE_BYTES*TOR_ADPCM_SAMPLES_PER_BYTE" in SOURCE and
            "MIX_BANK_SIZE-1UL" in SOURCE,
            "EX title music frame count is not derived from the ADPCM title length")
    require("#define TOR_TITLE_MUSIC_FRAMES ((u16)990U)" in SOURCE,
            "BASE title timeout must use a BASE-safe title-loop fallback")
    require("#define TOR_ATTRACT_TIMEOUT_FRAMES ((u16)(TOR_TITLE_MUSIC_FRAMES*3U))" in SOURCE,
            "attract timeout is not three title-song lengths")

    quiet = region("static void TorQuietExMixerNow(void)",
                   "static void TorCustomMixerInit(void)")
    require("TorAdpcmStop();" in quiet and
            quiet.count("TorCustomMixerSilence();") >= 2 and
            "TorAdpcmMixInactiveBank();" in quiet,
            "EX cache-load quiet helper does not stop and clear the mixer ring")

    title_cache = region("static u8 TorPrepareTitleCache(void)",
                         "static u8 TorPrepareLevelCache(void)")
    require("TorQuietExMixerNow();" in title_cache and
            title_cache.index("TorQuietExMixerNow();") < title_cache.index("TorCopyResourceRangeToSpi"),
            "title cache repair does not silence stale audio before blocking SPI/SD copies")

    level_cache = region("static u8 TorPrepareLevelCache(void)",
                         "u8 LoadSpiRamSong(u8 song)")
    require("TorQuietExMixerNow();" in level_cache and
            level_cache.index("TorQuietExMixerNow();") < level_cache.index("TorCopyResourceRangeToSpi"),
            "level cache repair does not silence stale audio before blocking SPI/SD copies")

    require("Pass 60" in STATUS and "title-song loops" in STATUS,
            "Pass 60 status notes are missing")
    require("Pass 60" in AUDIO_DOC and "blocking title-cache" in AUDIO_DOC,
            "Pass 60 audio notes are missing")
    require("UN_AP_JOIN_WAIT" in UZENET_C and "un_wifi_ip" not in UZENET_C and
            "WIFI GOT IP" not in UZENET_C,
            "client still uses detailed ESP WIFI GOT IP phrase parsing")
    require("server-level" in UZENET_DOC and "does not keep" in UZENET_DOC,
            "ESP/UzeNet startup recommendation is not documented")

    print("PASS: title attract timeout and EX cache-load audio silence are wired")


if __name__ == "__main__":
    main()
