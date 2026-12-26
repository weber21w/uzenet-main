#!/usr/bin/env python3
"""Regressions for Pass 38/41 end transitions, audio banks, and safe SPI reads."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text(encoding="utf-8")
MIXER = (ROOT / "adpcmMixer" / "spiram_adpcm.c").read_text(encoding="utf-8")


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def region(text: str, start: str, end: str) -> str:
    first = text.index(start)
    return text[first:text.index(end, first)]


def main() -> None:
    # Once gameplay hazards freeze, lava and stars must continue to be drawn
    # before each VSYNC/restore pair through death and high-score entry.
    main_loop = region(SOURCE, "int main()", "return 0;")
    freeze = region(
        main_loop,
        "if(TorLivingGameplayPlayerCount())",
        "WaitVsync(1);",
    )
    require("UpdateMap();" in freeze and
            "else{" in freeze and
            "AnimateStars();" in freeze and
            "AnimateLava();" in freeze,
            "post-death rendering still restores lava without redrawing it")

    # A song transition must scrub both alternating stock-mixer banks, and this
    # must happen even when no high-score EEPROM write is pending.
    clear_banks = region(
        SOURCE,
        "static void TorAudioStopAndClearBanks(void)",
        "static void TorHighScoreFlush(void)",
    )
    require("TorAdpcmStop();" in clear_banks and
            "StopSong();" in clear_banks and
            "WaitVsync(2);" in clear_banks,
            "audio transition does not clear both VSYNC banks")
    loader = region(
        SOURCE,
        "u8 LoadSpiRamSong(u8 song)",
        "static void TorStartTitleMusic()",
    )
    same_song = loader.index(
        "if(tor_adpcm_cache == song && TorAdpcmIsPlaying())")
    scrub = loader.index("TorAudioStopAndClearBanks();")
    prepare = loader.index("if(song == TOR_ADPCM_SONG_TITLE){", same_song + 1)
    require(same_song < scrub < prepare,
            "song switch does not preserve same-song playback then scrub banks")
    require("TorAdpcmMixInactiveBank();" in loader,
            "new decoder is not primed after the clean-bank transition")

    # Persistent-state reductions: 6 ADPCM bytes, 8 high-score blink bytes, and
    # 2 EEPROM wrapper bytes are recovered without reducing RAM_TILES_COUNT.
    require("static u32 tor_adpcm_end;" in MIXER and
            "tor_adpcm_length" not in MIXER and
            "tor_adpcm_bytes_left" not in MIXER,
            "redundant ADPCM length/remaining state was not removed")
    require("static u8 tor_adpcm_flags;" in MIXER and
            "static u8 tor_adpcm_codec;" not in MIXER and
            "static u8 tor_adpcm_loop;" not in MIXER and
            "static u8 tor_adpcm_active;" not in MIXER,
            "ADPCM codec/loop/active flags are not packed")
    require("tor_hiscore_blink_pos" not in SOURCE and
            "tor_hiscore_blink_active" not in SOURCE and
            "if(!py[p])" in SOURCE,
            "high-score blink still reserves duplicate per-player state")
    require("static u8 tor_high_scores[TOR_HIGHSCORE_DATA_BYTES];" in SOURCE and
            "TorHighScoreEepromScratch" in SOURCE,
            "EEPROM wrapper bytes are still permanently reserved")

    # Hardware recovery: keep the complete sequential transaction, but fetch
    # every byte through the stock blocking helper. The Pass 38 direct-SPDR
    # prefetch disturbed sync on real hardware.
    require("tor_adpcm_packed = SpiRamSeqReadU8();" in MIXER,
            "ADPCM no longer uses the stock blocking sequential read")
    for unsafe in (
        "TorAdpcmSpiBeginByte",
        "TorAdpcmSpiFinishByte",
        "spi_pending",
        "SPDR = 0",
    ):
        require(unsafe not in MIXER,
                f"unsafe split-phase SPI path remains: {unsafe}")

    print("PASS: Pass 38/41 end screen, clean banks, and blocking SPI reads")


if __name__ == "__main__":
    main()
