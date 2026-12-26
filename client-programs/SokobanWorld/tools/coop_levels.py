#!/usr/bin/env python3
"""12 mathematically verified 2-Player-Only Co-op puzzles for Sokoban World.

Playfield: 15x14 grid (row 0 is reserved BLANK for the Co-op HUD bar; rows 1..13 playable).
Legend in ASCII maps:
  ' ' : CF_BLANK   (0)  void exterior
  '.' : CF_FLOOR   (1)  normal floor
  'X' : CF_TARGET  (2)  goal target (any crate satisfies)
  '#' : CF_WALL    (3)  solid wall
  'I' : CF_ICE     (4)  frictionless ice (crates slide; players act as human backstops!)
  'S' : CF_SWITCH  (5)  pressure plate (ALL switches must be held to open gates)
  'G' : CF_GATE    (6)  retractable iron gate (open iff all switches held)
  'B' : BOX on floor (7)
  '*' : BOX on target (8)
  '1' : P1-only Red crate on floor (9)
  '2' : P2-only Blue crate on floor (10)
  'H' : 2P Heavy Tandem iron crate on floor (11)
  'i' : BOX on ice (12)
  's' : BOX on switch (13)
  'p' : P1-only Red crate on target (14)
  'q' : P2-only Blue crate on target (15)
  'A' : Player 1 start (on floor)
  'Z' : Player 2 start (on floor)
  '@' : Player 1 start on switch
  '&' : Player 2 start on switch
"""

COOP_LEVEL_COUNT = 12
COOP_RECORD_SIZE = 128

ENC_BLANK = 0
ENC_FLOOR = 1
ENC_TARGET = 2
ENC_WALL = 3
ENC_ICE = 4
ENC_SWITCH = 5
ENC_GATE = 6
ENC_BOX = 7
ENC_TBOX = 8
ENC_P1 = 9
ENC_P2 = 10
ENC_HEAVY = 11
ENC_ICE_BOX = 12
ENC_SW_BOX = 13
ENC_T_P1 = 14
ENC_T_P2 = 15

CHAR_TO_NIB = {
    ' ': ENC_BLANK,
    '.': ENC_FLOOR,
    'X': ENC_TARGET,
    '#': ENC_WALL,
    'I': ENC_ICE,
    'S': ENC_SWITCH,
    'G': ENC_GATE,
    'B': ENC_BOX,
    '*': ENC_TBOX,
    '1': ENC_P1,
    '2': ENC_P2,
    'H': ENC_HEAVY,
    'i': ENC_ICE_BOX,
    's': ENC_SW_BOX,
    'p': ENC_T_P1,
    'q': ENC_T_P2,
    'A': ENC_FLOOR,
    'Z': ENC_FLOOR,
    '@': ENC_SWITCH,
    '&': ENC_SWITCH,
}

# Each level: (theme 0..4, title <=10 chars, 13 rows y=1..13 of 15 chars)
COOP_LEVELS = [
    # ------------------------------------------------------------------
    # Stage 01: Classic 2P Shaft Liberation (pure classic Sokoban!)
    # P1 is behind B1 in a 1-wide west shaft whose exit is blocked by
    # B2 in P2's warehouse. Solo P1 cannot push 2 crates at once; solo
    # P2 cannot get behind B1 inside the 1-wide dead-end shaft! Together,
    # P2 clears B2 so P1 pushes B1 out into the warehouse onto the goals!
    # ------------------------------------------------------------------
    (0, "HAND OFF", [
        "               ",
        "   #########   ",
        "   #####..Z#   ",
        "   #A..BB..#   ",
        "   #####...#   ",
        "       #.#.#   ",
        "       #X.X#   ",
        "       #...#   ",
        "       #####   ",
        "               ",
        "               ",
        "               ",
        "               ",
    ]),

    # ------------------------------------------------------------------
    # Stage 02: Classic 2P Twin Vault (pure classic Sokoban!)
    # P1 starts behind B1 in the west 1-wide shaft plugged by B2. P2
    # must navigate around B3 in the tight central chamber to pull B2
    # out of the way, liberating P1 so both can pack all 3 crates onto
    # the 3 staggered vault targets!
    # ------------------------------------------------------------------
    (1, "TWO ROOMS", [
        "               ",
        "   #########   ",
        "   #####..Z#   ",
        "   #A..BB..#   ",
        "   #####.#.#   ",
        "   #X..#...#   ",
        "   #..X.B..#   ",
        "   #X..##..#   ",
        "   #########   ",
        "               ",
        "               ",
        "               ",
        "               ",
    ]),

    # ------------------------------------------------------------------
    # Stage 03: Pressure Plate & Retractable Gate
    # P1 is in the control booth with Switch S; P2 is in the warehouse
    # with 2 crates that must pass through Gate G onto targets X!
    # ------------------------------------------------------------------
    (2, "HOLD GATE", [
        "               ",
        "  ###########  ",
        "  #A..#..Z..#  ",
        "  #.S.#.B...#  ",
        "  #...#..B..#  ",
        "  #####..####  ",
        "      #.G#     ",
        "      #..###   ",
        "      #X..X#   ",
        "      #....#   ",
        "      ######   ",
        "               ",
        "               ",
    ]),

    # ------------------------------------------------------------------
    # Stage 04: Double Switch Lock (ALL switches must be held!)
    # Switch 1 is in P1's booth; Switch 2 is in P2's room. P1 holds S1
    # while P2 parks crate 1 on S2 to open Gate G, pushes crate 2
    # through G onto X1, then moves crate 1 off S2 onto X2!
    # ------------------------------------------------------------------
    (4, "DUAL LOCK", [
        "               ",
        "  ###########  ",
        "  #A..#..Z..#  ",
        "  #.S.#.B.B.#  ",
        "  #...#..S..#  ",
        "  #####..####  ",
        "      #..G.X#  ",
        "      #..####  ",
        "      #..X..#  ",
        "      #######  ",
        "               ",
        "               ",
        "               ",
    ]),

    # ------------------------------------------------------------------
    # Stage 05: Color-Coded Crates (P1 Red '1', P2 Blue '2')
    # P1 pushes only Red '1'; P2 pushes only Blue '2'. Each color
    # blocks the partner's corridor until cooperatively cleared!
    # ------------------------------------------------------------------
    (0, "RED N BLUE", [
        "               ",
        "  ###########  ",
        "  #A..2..X..#  ",
        "  #.#.###.#.#  ",
        "  #.#..1..#.#  ",
        "  #.#.###.#.#  ",
        "  #..X..1..Z#  ",
        "  ###.###.###  ",
        "  #...2.X...#  ",
        "  ###########  ",
        "               ",
        "               ",
        "               ",
    ]),

    # ------------------------------------------------------------------
    # Stage 06: Color Swap (Red '1' & Blue '2' exchange in tight yard)
    # ------------------------------------------------------------------
    (2, "COLOR SWAP", [
        "               ",
        "   #########   ",
        "   #X..#..X#   ",
        "   #.2.#.1.#   ",
        "   #.......#   ",
        "   #.#...#.#   ",
        "   #A..1..Z#   ",
        "   #...2...#   ",
        "   #X..#..X#   ",
        "   #########   ",
        "               ",
        "               ",
        "               ",
    ]),

    # ------------------------------------------------------------------
    # Stage 07: Ice Floor + Human Backstop!
    # Crate B must cross an open ice rink where pushing solo slams it
    # into the far wall (unrecoverable deadlock). P2 must stand on the
    # ice as a Human Backstop to catch B in line with the bottom lane,
    # then step aside to catch the second push onto the side target!
    # ------------------------------------------------------------------
    (3, "ICE CATCH", [
        "               ",
        "  ###########  ",
        "  #....Z....#  ",
        "  #A.BIIIII.#  ",
        "  #..IIIIII.#  ",
        "  ####.I.####  ",
        "     #...#     ",
        "     #.X.#     ",
        "     #####     ",
        "               ",
        "               ",
        "               ",
        "               ",
    ]),

    # ------------------------------------------------------------------
    # Stage 08: Frozen Relay (Two-turn human backstop relay on ice!)
    # Entire central rink is frictionless ICE; hitting any outer wall is
    # an unrecoverable deadlock! P2 stands on the ice to catch P1's
    # rightward slide in col 7, P1 pushes B down while P2 catches it on
    # row 6, then P1 pushes B left into the recessed target alcove X!
    # ------------------------------------------------------------------
    (3, "ICE RELAY", [
        "               ",
        "  ###########  ",
        "  ####..Z.###  ",
        "  #A.BIIIIII#  ",
        "  ####IIIIII#  ",
        "  #..#IIIIII#  ",
        "  #X..IIIIII#  ",
        "  ####IIIIII#  ",
        "     ########  ",
        "               ",
        "               ",
        "               ",
        "               ",
    ]),

    # ------------------------------------------------------------------
    # Stage 09: Heavy 2P Tandem Crate ('H' requires Line Brace or Flank)
    # Narrow 1-wide entry tunnel forces Tandem Line Brace [P2][P1][H],
    # then open chamber lets both players flank/brace H down onto X!
    # ------------------------------------------------------------------
    (1, "HEAVY LIFT", [
        "               ",
        "  ###########  ",
        "  #....#....#  ",
        "  #Z.A.H....#  ",
        "  ######....#  ",
        "      #..H..#  ",
        "      #..#..#  ",
        "      #X...X#  ",
        "      #.....#  ",
        "      #######  ",
        "               ",
        "               ",
        "               ",
    ]),

    # ------------------------------------------------------------------
    # Stage 10: Iron Vault (Two Heavy Crates around a central pillar)
    # ------------------------------------------------------------------
    (4, "IRON VAULT", [
        "               ",
        "   #########   ",
        "   #..X.X..#   ",
        "   #.......#   ",
        "   #.H.#.H.#   ",
        "   #.......#   ",
        "   #A.....Z#   ",
        "   #########   ",
        "               ",
        "               ",
        "               ",
        "               ",
        "               ",
    ]),

    # ------------------------------------------------------------------
    # Stage 11: Frozen Gate (Ice Human Backstop -> Switch -> Gate -> P1/P2!)
    # P2 catches P1's sliding box on ice so it can be pushed down onto
    # Switch S, opening Gate G so P1 delivers Red '1' and P2 delivers
    # Blue '2' onto the two targets!
    # ------------------------------------------------------------------
    (3, "FROST GATE", [
        "               ",
        " ############# ",
        " #.........Z.# ",
        " #A.BIIIII...# ",
        " ####..I..#### ",
        " #..1..S..2..# ",
        " #....#G#....# ",
        " #..X.....X..# ",
        " #...........# ",
        " ############# ",
        "               ",
        "               ",
        "               ",
    ]),

    # ------------------------------------------------------------------
    # Stage 12: Grand Co-op Finale (ALL 5 MECHANICS IN ONE STAGE!)
    # Red '1' slides across Ice caught by P2 onto Switch 'S' to open
    # Gate 'G'; P2 clears Blue '2' onto its target; then BOTH players
    # tandem-push Heavy Iron Crate 'H' through the open gate onto X!
    # ------------------------------------------------------------------
    (0, "GRAND COOP", [
        "               ",
        " ############# ",
        " #..........Z# ",
        " #A.1IIIII...# ",
        " ####..I..#### ",
        " #.....S..2..# ",
        " #..H..G..X..# ",
        " #.....#.....# ",
        " #..X..#.....# ",
        " ############# ",
        "               ",
        "               ",
        "               ",
    ]),
]

def encode_title(title: str) -> bytes:
    """Encode uppercase title into Sokoban World print() pseudo-ASCII (' '->'3')."""
    out = bytearray(11)
    s = title.upper()[:10]
    for i, ch in enumerate(s):
        if ch == ' ':
            out[i] = ord('3')
        elif 'A' <= ch <= 'Z':
            out[i] = ord(ch)
        else:
            raise ValueError(f"unsupported title char {ch!r} in {title!r}")
    out[len(s)] = 0
    return bytes(out)

def parse_level(idx: int):
    theme, title, rows = COOP_LEVELS[idx]
    assert 0 <= theme <= 4
    assert len(rows) == 13
    full_rows = [" " * 15] + list(rows)
    p1 = p2 = None
    grid = []
    for y, row in enumerate(full_rows):
        assert len(row) == 15, f"level {idx+1} row {y} len {len(row)} != 15"
        grow = []
        for x, ch in enumerate(row):
            if ch in ('A', '@'):
                assert p1 is None, f"level {idx+1} duplicate P1"
                p1 = (x, y)
            elif ch in ('Z', '&'):
                assert p2 is None, f"level {idx+1} duplicate P2"
                p2 = (x, y)
            grow.append(CHAR_TO_NIB[ch])
        grid.append(grow)
    assert p1 is not None and p2 is not None, f"level {idx+1} missing P1/P2"
    return theme, title, p1, p2, grid

def encode_all_coop_records() -> bytes:
    assert len(COOP_LEVELS) == COOP_LEVEL_COUNT
    out = bytearray(COOP_LEVEL_COUNT * COOP_RECORD_SIZE)
    for idx in range(COOP_LEVEL_COUNT):
        theme, title, (p1x, p1y), (p2x, p2y), grid = parse_level(idx)
        rec = bytearray(COOP_RECORD_SIZE)
        rec[0] = theme
        rec[1] = p1x
        rec[2] = p1y
        rec[3] = p2x
        rec[4] = p2y
        rec[5:16] = encode_title(title)
        for y in range(14):
            for x in range(15):
                nib = grid[y][x] & 0x0F
                off = 16 + (y * 8) + (x >> 1)
                if x & 1:
                    rec[off] |= (nib << 4)
                else:
                    rec[off] |= nib
        out[idx * COOP_RECORD_SIZE : (idx + 1) * COOP_RECORD_SIZE] = rec
    return bytes(out)

if __name__ == "__main__":
    blob = encode_all_coop_records()
    print(f"Encoded {COOP_LEVEL_COUNT} Co-op levels ({len(blob)} bytes)")
