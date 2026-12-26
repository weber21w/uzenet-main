#!/usr/bin/env python3
"""Static and geometry regressions for Pass 21 title demo and edge ledges."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
HEADER = (ROOT / "TowerOfRubble.h").read_text()
SCREEN_W = 30
TILE = 8


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def bits_from_bytes(values: list[int]) -> list[int]:
    bits: list[int] = []
    for value in values:
        bits.extend((value >> shift) & 1 for shift in range(7, -1, -1))
    return bits[:SCREEN_W]


def main() -> None:
    # The movement clamp must allow the player to occupy the complete visible
    # playfield, including standing on top of columns 0 and 29.
    require(SOURCE.count("u8 max_x = (SCREEN_TILES_H-1)*8;") >= 2,
            "player clamp/mover must include both edge columns")
    require("if(px[p] < 8)" not in SOURCE,
            "obsolete left-edge clamp still rejects column 0")
    require("if(px[p] > 8)" not in SOURCE,
            "movement still refuses to move through column 0")

    # Airborne grabs must permit wall 0 from its right side and wall 29 from
    # its left side. TorEnterHangAtLedge performs the actual side validation.
    require("if(wall_x >= SCREEN_TILES_H-1)" not in SOURCE,
            "rightmost wall remains excluded from airborne grabs")
    require("if(wall_x < 1 || wall_x+1 >= SCREEN_TILES_H)" not in SOURCE,
            "leftmost wall remains excluded from airborne grabs")

    def enter_hang(wall_x: int, facing_right: bool) -> int | None:
        if facing_right:
            if wall_x == 0:
                return None
            player_x = wall_x - 1
        else:
            if wall_x + 1 >= SCREEN_W:
                return None
            player_x = wall_x + 1
        return player_x

    require(enter_hang(0, False) == 1,
            "leftmost wall must support a player hanging on its right side")
    require(enter_hang(SCREEN_W - 1, True) == SCREEN_W - 2,
            "rightmost wall must support a player hanging on its left side")
    require(enter_hang(0, True) is None and enter_hang(SCREEN_W - 1, False) is None,
            "off-screen hanging cells must remain rejected")

    # Title-screen deaths must bypass the normal DYING/HISCORE path.
    require("static void TorRespawnTitlePlayer(u8 p)" in SOURCE,
            "title demo respawn helper is missing")
    require(re.search(r"static void TorKillPlayerNow\(u8 p\)\{\s*if\(game_state & GS_TITLE_SCREEN\)\{\s*TorRespawnTitlePlayer\(p\);\s*return;",
                      SOURCE) is not None,
            "title deaths do not immediately respawn before normal death state")
    require("const u8 *spawn = practice_map + 1 + ((u16)p * 2U);" in SOURCE,
            "title respawn must use the practice-map spawn table")

    # Decode the four rows of the practice map. The two central walls at x=13
    # and x=16 are one tile lower, while the row below still contains them.
    match = re.search(
        r"const u8 practice_map\[\] PROGMEM = \{\s*"
        r"4,5,3,24,3,7,4,23,2,.*?"
        r"(0b[01]+),(0b[01]+),(0b[01]+),(0b[01]+),\s*"
        r"(0b[01]+),(0b[01]+),(0b[01]+),(0b[01]+),",
        HEADER,
        re.S,
    )
    require(match is not None, "could not decode practice-map top rows")
    require("4,5,3,24,3,7,4,23,2," in HEADER,
            "practice player 1 spawn must be moved from column 4 to column 5")
    values = [int(token, 2) for token in match.groups()]
    top = bits_from_bytes(values[:4])
    below = bits_from_bytes(values[4:])
    require(top[13] == 0 and top[16] == 0,
            "central title-demo walls were not lowered by one tile")
    require(below[13] == 1 and below[16] == 1,
            "central title-demo ledges were removed rather than shortened")
    require(top[0] == 1 and top[29] == 1,
            "decorative outer title towers should remain unchanged")

    # Outward movement at an edge should stop rather than start a zero-distance
    # hop whose collision state could immediately collapse.
    require("if(cx && (IsSolidT(cx-1,cy) == 0))" in SOURCE,
            "left edge does not explicitly reject outward movement")
    require("if((cx+1 < SCREEN_TILES_H) && (IsSolidT(cx+1,cy) == 0))" in SOURCE,
            "right edge does not explicitly reject outward movement")

    print("PASS: Pass 21 title demo respawn and edge ledges")


if __name__ == "__main__":
    main()
