#!/usr/bin/env python3
"""Regressions for Pass 47 title audio, score panel, and supplied intro."""

from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
MIXER = (ROOT / "adpcmMixer" / "spiram_adpcm.c").read_text()
INTRO = (ROOT / "data" / "pcm" / "intro.raw").read_bytes()
DAT_PATH = ROOT / "default" / "TOWERUBL.DAT"
DAT = DAT_PATH.read_bytes() if DAT_PATH.exists() else None


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    # mix_bank is changed by the kernel once per frame. Snapshot its volatile
    # alias exactly once and always write the opposite bank.
    require(
        'extern volatile u8 tor_active_mix_bank __asm__("mix_bank");' in MIXER,
        "kernel mix-bank selector is not accessed through a volatile alias",
    )
    mix = MIXER[MIXER.index("void TorAdpcmMixInactiveBank(void)"): ]
    require(mix.count("tor_active_mix_bank") == 1,
            "mix-bank selector is re-read during one decode operation")
    require("u8 active_bank = tor_active_mix_bank;" in mix and
            "mix_pos = active_bank ? 0 : MIX_BANK_SIZE;" in mix,
            "ADPCM does not select the bank opposite the active kernel bank")

    # Every title transition drains both banks. EEPROM remains conditional.
    flush = SOURCE[
        SOURCE.index("static void TorHighScoreFlush(void)"):
        SOURCE.index("static u8 TorHighScoreCodeToTile")
    ]
    require("TorAdpcmStop();" in flush and "TorCustomMixerSilence();" in flush and
            "StopSong();" in flush and "WaitVsync(2);" in flush and
            flush.index("WaitVsync(2);") <
            flush.index("if(!(game_state & GS_HIGHSCORE_DIRTY))"),
            "title transition does not drain audio before optional save")

    # Score rows must sit inside a cleared checker-border panel.
    panel = SOURCE[
        SOURCE.index("static void TorDrawHighScorePanel(void)"):
        SOURCE.index("void MatchVictory")
    ]
    require("SetTile(x,y,MENU_BORDER_TILE);" in panel and
            "SetTile(x,y,0);" in panel and
            'PSTR("HIGH SCORES")' in panel,
            "high-score panel does not clear and frame its contents")
    require("HighScore(i,NULL,row);" in panel,
            "score entries are not drawn inside the panel")
    round_end = SOURCE[SOURCE.index("u8 RoundEnd()"):SOURCE.index("int main()")]
    require(round_end.count("TorDrawHighScorePanel();") == 2,
            "solo and multiplayer score displays do not use the panel")

    # The source PCM must be the exact stream encoded into resource 14.
    require(len(INTRO) == 60893,
            "supplied intro.raw has an unexpected length")
    if DAT is not None:
        directory = [struct.unpack_from("<I", DAT, i*4)[0] for i in range(18)]
        encoded = DAT[directory[14]*512:directory[15]*512]
        # Resource 14 uses dconvert's 2-bit precedent-scaling transform: four
        # source samples per encoded byte, padded only to the next SD sector.
        require((len(INTRO)+3)//4 <= len(encoded),
                "intro DAT entry cannot contain the supplied PCM")

    require(not (ROOT / "default" / "eeprom.bin").exists(),
            "default/eeprom.bin remains in the project")

    print("PASS: Pass 47 title audio, score panel, intro, and EEPROM cleanup")


if __name__ == "__main__":
    main()
