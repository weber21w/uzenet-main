#!/usr/bin/env python3
"""Regressions for Pass 62 title preload prefix-skip optimization."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text(encoding="utf-8")
STATUS = (ROOT / "BUILD_STATUS.md").read_text(encoding="utf-8")
AUDIO_DOC = (ROOT / "TOR_AUDIO_MODES.md").read_text(encoding="utf-8")


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def region(start: str, end: str) -> str:
    a = SOURCE.index(start)
    b = SOURCE.index(end, a)
    return SOURCE[a:b]


def main() -> None:
    title_cache = region(
        "static u8 TorPrepareTitleCache(void)",
        "static u8 TorPrepareLevelCache(void)",
    )
    require("u16 title_sectors = title_end-title_first;" in title_cache,
            "title cache does not compute the sector-rounded title span")
    require("u16 level_tail_first = level_first+title_sectors;" in title_cache,
            "title cache does not skip the level prefix overwritten by title")
    require("level_tail_first < level_end" in title_cache,
            "title cache does not guard empty/short level tails")
    require("SPIROFF_AUDIO_START+((u32)title_sectors*512UL)" in title_cache,
            "level tail is not written at the matching SPI-RAM offset")
    require("level_first,\n\t\t\tlevel_end,\n\t\t\tSPIROFF_AUDIO_START" not in title_cache,
            "cold title cache still performs the old full-level foreground copy")
    require("tor_adpcm_cache = TOR_ADPCM_SONG_TITLE;" in title_cache,
            "partial preload must still mark the title-over-level-tail cache")

    level_cache = region(
        "static u8 TorPrepareLevelCache(void)",
        "u8 LoadSpiRamSong(u8 song)",
    )
    require("u16 repair_end = level_first+(level_first-title_first);" in level_cache,
            "title-to-level transition no longer repairs the overwritten prefix")
    require("level_first,\n\t\t\trepair_end,\n\t\t\tSPIROFF_AUDIO_START" in level_cache,
            "level repair must rewrite the prefix that title occupied")

    intro = region("void Intro()", "void PopulateStars()")
    require("level tail" in intro and "TorPrepareTitleCache();" in intro,
            "intro notes do not describe the reduced preload")
    require("Pass 62" in STATUS and "120-sector" in STATUS,
            "Pass 62 status notes are missing the sector reduction")
    require("Pass 62" in AUDIO_DOC and "skips the 127-sector level prefix" in AUDIO_DOC,
            "Pass 62 audio notes are missing")

    print("PASS: cold title preload skips the level prefix overwritten by title")


if __name__ == "__main__":
    main()
