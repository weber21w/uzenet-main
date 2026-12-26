#!/usr/bin/env python3
"""Regressions for bot-menu input, EEPROM isolation, and ADPCM loop continuity."""

from __future__ import annotations

import re
import struct
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text(encoding="utf-8")
HEADER = (ROOT / "TowerOfRubble.h").read_text(encoding="utf-8")
DAT_PATH = ROOT / "default" / "TOWERUBL.DAT"
DAT = DAT_PATH.read_bytes() if DAT_PATH.exists() else None


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def region(start: str, end: str) -> str:
    first = SOURCE.index(start)
    return SOURCE[first:SOURCE.index(end, first)]


def decode_state(data: bytes) -> tuple[int, int, int, int, int]:
    accumulator = 0x80
    slope = 2
    up_count = 0
    down_count = 0
    neutral_count = 0

    for packed in data:
        for _ in range(4):
            code = packed & 3
            packed >>= 2

            if code & 2:
                accumulator = (accumulator + slope) & 0xFF
                up_count += 1
                down_count = 0
            else:
                accumulator = (accumulator - slope) & 0xFF
                down_count += 1
                up_count = 0

            if code & 1:
                accumulator = (accumulator + slope // 2) & 0xFF
                up_count += 1
                down_count = 0
            else:
                accumulator = (accumulator - slope // 2) & 0xFF
                down_count += 1
                up_count = 0

            neutral_count += 1
            if neutral_count == 4:
                up_count = down_count = neutral_count = 0
                if slope > 2:
                    slope -= 1

            if up_count == 2 or down_count == 2:
                up_count = down_count = neutral_count = 0
                if slope < 16:
                    slope += 1

    return accumulator, slope, up_count, down_count, neutral_count


def main() -> None:
    # Controller 1's physical state remains available when pad[0] contains AI.
    require("static u8 tor_bot_menu_start;" in SOURCE,
            "bot-match menu edge state is missing")
    bot_poll = region(
        "static u8 TorBotMenuPressed(void)",
        "static void TorPrepareTitlePracticePlayers(void)",
    )
    require("ReadJoypad(0) & BTN_START" in bot_poll,
            "bot menu polling does not read physical controller 1")
    main = region("int main()", "return 0;")
    require("(ptype & 1) && TorBotMenuPressed()" in main,
            "player-1 AI matches cannot open the in-game menu")
    require("InGameMenu(menu_instigator)" in main,
            "physical bot-menu controller is not passed to the menu")
    require("last_pad[0] = 0;" in main and
            "pad[0] = BTN_START;" in main,
            "bot menu can treat its opening START as an immediate close")
    require("TorArmBotMenuPad();" in main,
            "held START can leak from setup into the bot-match menu")

    # EEPROM is touched only by boot initialization and the faded title flush.
    high_score = region("u8 HighScore(", "u8 IsSolidT(")
    players = region("u8 UpdatePlayers()", "void LoadMap(")
    round_end = region("u8 RoundEnd()", "int main()")
    require("EepromReadBlock" not in high_score and
            "EepromWriteBlock" not in high_score,
            "HighScore still performs direct EEPROM I/O")
    require("EepromReadBlock" not in players and
            "EepromWriteBlock" not in players,
            "UpdatePlayers still performs EEPROM I/O")
    require("EepromReadBlock" not in round_end and
            "EepromWriteBlock" not in round_end,
            "RoundEnd still performs EEPROM I/O")
    require("static struct EepromBlockStruct tor_high_scores;" in SOURCE,
            "complete high-score table is not cached in SRAM")
    require("TorHighScoreInit();" in main,
            "EEPROM table is not loaded once at boot")
    flush = region(
        "static void TorHighScoreFlush(void)",
        "static u8 TorHighScoreCodeToTile",
    )
    require("TorAdpcmStop();" in flush and "TorCustomMixerSilence();" in flush and
            "StopSong();" in flush and "WaitVsync(2);" in flush and
            "EepromWriteBlock" in flush,
            "variant audio paths do not stop and drain before EEPROM")
    require(
        re.search(
            r"FadeOut\(1,1\);\s*TorHighScoreFlush\(\);"
            r"\s*title_needs_fade_in = 1;",
            main,
        ) is not None,
        "high-score flush is not confined to a faded title transition",
    )

    # The selected loop offset must be a byte boundary whose predictor state is
    # exactly the 2-bit decoder reset state.
    match = re.search(
        r"#define\s+TOR_ADPCM_LEVEL_LOOP_SKIP_BYTES\s+(\d+)UL",
        HEADER,
    )
    require(match is not None, "level loop skip is missing")
    skip = int(match.group(1))
    require(skip == 100, "level loop skip changed unexpectedly")
    if DAT is not None:
        directory = [
            struct.unpack_from("<I", DAT, index * 4)[0] for index in range(18)
        ]
        level = DAT[directory[16] * 512:directory[17] * 512]
        require(decode_state(level[:skip]) == (128, 2, 0, 0, 0),
                "level loop skip does not land on a clean decoder reset state")
    loader = region("u8 LoadSpiRamSong(u8 song)", "static void TorStartTitleMusic")
    require("start_offset = TOR_ADPCM_LEVEL_LOOP_SKIP_BYTES;" in loader and
            "SPIROFF_AUDIO_START+start_offset" in loader and
            "byte_length -= start_offset;" in loader,
            "level playback does not omit the reset-safe silent prefix")
    require("TorCustomMixerSilence();" in loader and
            loader.index("TorCustomMixerSilence();") <
            loader.index("TorAdpcmStart(") and
            "TorAdpcmMixInactiveBank();" in loader,
            "new ADPCM playback is not primed from clean custom-mixer banks")

    print(
        "PASS: bot-match abort input, gameplay-free EEPROM, deferred save, "
        "and reset-safe ADPCM loop"
    )


if __name__ == "__main__":
    main()
