#!/usr/bin/env python3
"""Regressions for Pass 59 RSVP break-in and title attract mode."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
STATUS = (ROOT / "BUILD_STATUS.md").read_text()
UZENET_DOC = (ROOT / "docs" / "UzenetCompactProtocol.md").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def region(start: str, end: str) -> str:
    a = SOURCE.index(start)
    b = SOURCE.index(end, a)
    return SOURCE[a:b]


def main() -> None:
    require("TOR_ATTRACT_TIMEOUT_FRAMES ((u16)(TOR_TITLE_MUSIC_FRAMES*3U))" in SOURCE,
            "title attract timeout is not three title-song loops")
    require("tor_attract_backup_pads" in SOURCE and
            "tor_attract_backup_ptype" in SOURCE and
            "tor_attract_backup_pmax" in SOURCE and
            "tor_attract_backup_game_state" in SOURCE,
            "attract mode does not back up the local player/rule state")

    begin_attract = region("static void TorBeginAttractMode(void)",
                           "static void TorEndAttractMode(void)")
    require("pads_active = (u8)((1U<<MAX_PLAYERS)-1U);" in begin_attract and
            "ptype = pads_active;" in begin_attract,
            "attract mode does not temporarily enable all slots as AI")
    require("game_state |= GS_SCORING" in begin_attract,
            "attract mode does not use all-players-dead scoring flow")

    end_attract = region("static void TorEndAttractMode(void)",
                         "static u8 TorAttractAbortPressed(void)")
    require("pads_active = tor_attract_backup_pads;" in end_attract and
            "ptype = tor_attract_backup_ptype;" in end_attract and
            "game_state = tor_attract_backup_game_state;" in end_attract,
            "attract mode does not restore the backed-up local state")

    rsvp = region("static u8 TorHandleUzenetRsvpBreakIn(void)",
                  "#endif\n\n\nvoid TitleScreenUpdate")
    require("TorShowUzenetRsvpJoinedBox();" in rsvp and
            "TorUzenetRoomSetup()" in rsvp,
            "RSVP break-in does not show the modal before entering room setup")
    require("tor_text_joined_uzenet_rsvp" in SOURCE and
            "J','O','I','N','E','D',' ','U','Z','E','N','E','T',' ','R','S','V','P" in SOURCE,
            "JOINED UZENET RSVP text is missing from PROGMEM")

    title = region("void TitleScreenUpdate()", "const u8 poutline")
    require("TorHandleUzenetRsvpBreakIn()" in title and
            "TorBeginAttractMode();" in title and
            "TorBeginConfiguredGame();" in title,
            "title does not handle both RSVP break-in and attract start")

    local_setup = region("u8 LocalGameSetup()", "#if TOR_BUILD_EX\nstatic void TorLoadUzenetLobby")
    require("TorHandleUzenetRsvpBreakIn()" in local_setup,
            "local setup menu cannot be interrupted by an RSVP")

    main_loop = region("while(1){\n\t\tif(TorAttractAbortPressed())", "if(p <= round_alive_limit){")
    require("TorHandleUzenetRsvpBreakIn()" in main_loop,
            "gameplay loop cannot be interrupted by an RSVP")
    round_end = region("if(p <= round_alive_limit){", "u8 solo_game")
    require("tor_attract_active" in round_end and "TorEndAttractMode();" in round_end,
            "attract mode does not skip RoundEnd/high-score display")

    require("Pass 59 RSVP break-in and attract mode" in STATUS,
            "Pass 59 changes are not documented in BUILD_STATUS")
    require("JOINED UZENET RSVP" in UZENET_DOC and "attract" in UZENET_DOC,
            "RSVP/attract behavior is not documented in UzenetCompactProtocol.md")

    print("PASS: RSVP break-in and title attract mode are wired and documented")


if __name__ == "__main__":
    main()
