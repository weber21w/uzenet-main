#!/usr/bin/env python3
"""Regressions for Pass 58 EX audio drain before loading/bootload handoff."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
ADPCM_C = (ROOT / "adpcmMixer" / "spiram_adpcm.c").read_text()
ADPCM_H = (ROOT / "adpcmMixer" / "spiram_adpcm.h").read_text()
STATUS = (ROOT / "BUILD_STATUS.md").read_text()
AUDIO_DOC = (ROOT / "TOR_AUDIO_MODES.md").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def region(start: str, end: str) -> str:
    a = SOURCE.index(start)
    b = SOURCE.index(end, a)
    return SOURCE[a:b]


def main() -> None:
    require("u8 TorAdpcmSfxIsPlaying(void)" in ADPCM_C and
            "void TorAdpcmSfxStop(void)" in ADPCM_C and
            "u8 TorAdpcmSfxIsPlaying(void);" in ADPCM_H and
            "void TorAdpcmSfxStop(void);" in ADPCM_H,
            "EX mixer does not expose a small SFX drain/stop API")

    helper = region("static void TorQuietExAudioBeforeLoad(void)",
                    "static u32 tor_resource_cluster")
    require("TorAdpcmSfxIsPlaying()" in helper and "i<16" in helper,
            "handoff helper does not wait for the short menu SFX voice")
    quiet = region("static void TorQuietExMixerNow(void)",
                   "static void TorCustomMixerInit(void)")
    require("TorQuietExMixerNow();" in helper and "TorAdpcmStop();" in quiet,
            "handoff helper does not stop residual SFX and music state")
    require(quiet.count("TorCustomMixerSilence();") >= 2 and
            "TorAdpcmMixInactiveBank();" in quiet,
            "handoff helper does not clear both mixer banks")

    start_game = region("static void TorBeginConfiguredGame(void)",
                        "void TitleScreenUpdate()")
    require(start_game.index("TorQuietExAudioBeforeLoad();") <
            start_game.index("TorStartGameplayMusic();"),
            "START GAME does not silence EX audio before level-cache loading")

    lobby = region("static void TorLoadUzenetLobby(void)",
                   "static u8 TorUzenetRoomSetup(void)")
    require(lobby.index("TorQuietExAudioBeforeLoad();") <
            lobby.index("Bootld_Request(&sd_struct);"),
            "UzeNet lobby bootload handoff does not silence EX audio first")

    require("Pass 58 EX audio handoff" in STATUS and
            "ESP8266" in STATUS and
            "transparent mode" in STATUS,
            "Pass 58 audio/ESP handoff notes are not in BUILD_STATUS")
    require("Pass 58" in AUDIO_DOC and "mixer banks" in AUDIO_DOC,
            "Pass 58 EX audio drain is not documented")

    print("PASS: EX audio is drained/silenced before gameplay and lobby handoff")


if __name__ == "__main__":
    main()
