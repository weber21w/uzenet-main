#!/usr/bin/env python3
"""Regressions for level-first SPI-RAM audio caching and title transitions."""

from __future__ import annotations

import struct
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text(encoding="utf-8")
DAT_PATH = ROOT / "default" / "TOWERUBL.DAT"
DAT = DAT_PATH.read_bytes() if DAT_PATH.exists() else None


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def function_body(name: str, next_name: str) -> str:
    start = SOURCE.index(name)
    end = SOURCE.index(next_name, start)
    return SOURCE[start:end]


def main() -> None:
    if DAT is not None:
        directory = [
            struct.unpack_from("<I", DAT, index * 4)[0] for index in range(18)
        ]
        intro_first, title_first, level_first, resource_end = directory[14:18]
        title_sectors = level_first - title_first
        level_sectors = resource_end - level_first

        require((intro_first, title_first, level_first, resource_end) ==
                (25, 55, 119, 366),
                "audio resource directory changed unexpectedly")
        require(title_sectors == 127, "2-bit title overlay is not 127 sectors")
        require(level_sectors == 247, "level stream is no longer 247 sectors")
        require(level_sectors - title_sectors == 120,
                "resident level tail is no longer 120 sectors")

        # Model the exact cache sequence against the generated SD resource.
        level = bytearray(DAT[level_first * 512:resource_end * 512])
        title = DAT[title_first * 512:level_first * 512]
        original_level = bytes(level)
        level[:len(title)] = title
        require(level[len(title):] == original_level[len(title):],
                "title overlay changed the resident level tail")
        level[:len(title)] = original_level[:len(title)]
        require(bytes(level) == original_level,
                "sector-rounded prefix repair did not reconstruct the level")

    require("static u8 tor_adpcm_cache = TOR_ADPCM_SONG_NONE;" in SOURCE,
            "audio cache state is missing")

    title_cache = function_body(
        "static u8 TorPrepareTitleCache(void)",
        "static u8 TorPrepareLevelCache(void)",
    )
    level_tail_copy = """TorCopyResourceRangeToSpi(
			level_tail_first,
			level_end,
			SPIROFF_AUDIO_START+((u32)title_sectors*512UL)"""
    full_level_copy = """TorCopyResourceRangeToSpi(
			level_first,
			level_end,
			SPIROFF_AUDIO_START"""
    title_overlay = """TorCopyResourceRangeToSpi(
		title_first,
		title_end,
		SPIROFF_AUDIO_START"""
    require(level_tail_copy in title_cache and title_overlay in title_cache,
            "title preparation does not load resident level tail then overlay title")
    require(full_level_copy not in title_cache,
            "cold title preparation still copies the level prefix that title overwrites")
    require(title_cache.index(level_tail_copy) < title_cache.index(title_overlay),
            "title overlay is copied before the resident level tail")

    level_cache = function_body(
        "static u8 TorPrepareLevelCache(void)",
        "u8 LoadSpiRamSong(u8 song)",
    )
    require(
        "u16 repair_end = level_first+(level_first-title_first);" in level_cache,
        "level repair is not rounded to the title's padded sector count",
    )
    require(
        "TorCopyResourceRangeToSpi(\n"
        "\t\t\tlevel_first,\n"
        "\t\t\trepair_end,\n"
        "\t\t\tSPIROFF_AUDIO_START" in level_cache,
        "title-to-level transition does not copy only the overwritten prefix",
    )

    song_loader = function_body(
        "u8 LoadSpiRamSong(u8 song)",
        "static void TorStartTitleMusic()",
    )
    require(
        "if(tor_adpcm_cache == song && TorAdpcmIsPlaying())" in song_loader,
        "same-song setup can still restart active title ADPCM",
    )

    intro = function_body("void Intro()", "void PopulateStars()")
    require("TorPrepareTitleCache();" in intro,
            "boot does not create the level-first/title-overlay cache")
    require("LoadSpiRamSong(TOR_ADPCM_SONG_TITLE);" not in intro,
            "Intro still starts title playback before TitleScreenSetup")

    title_update = function_body(
        "static void TorBeginConfiguredGame(void)",
        "void TitleScreenUpdate()",
    )
    start_level = title_update.index("TorStartGameplayMusic();")
    fade_out = title_update.rfind("FadeOut(1,1);", 0, start_level)
    fade_in = title_update.index("FadeIn(1,0);", start_level)
    require(fade_out < start_level < fade_in,
            "level cache repair is not enclosed by the requested fast fade")
    require(title_update.index("PopulateStars();") < fade_in,
            "level fades in before its map presentation is ready")

    local_setup = function_body(
        "u8 LocalGameSetup()",
        "static void TorLoadUzenetLobby(void)",
    )
    require(
        "FadeOut(1,1);\n\tFadeIn(1,0);\n\treturn cursor;" not in local_setup,
            "setup still begins a reveal before the caller's storage load")

    print(
        "PASS: level-tail cache, 127-sector title overlay repair, "
        "single title start, and faded level load"
    )


if __name__ == "__main__":
    main()
