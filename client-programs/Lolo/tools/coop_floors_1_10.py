#!/usr/bin/env python3
"""
Floors 1..10 (C1-1 .. C10-5, 50 Rooms) of the 100-Room 2-Player Co-op Campaign.

  Floor 1: Cooperative Foundations (V-river, H-river, H-ferry, Open Passing Bay, Boss Stairs)
  Floor 2: Sniping, Warps & Bridges (H-sniper, H-crumble, Warp Delivery, H-Gols, Boss Stairs)
  Floor 3: Relays, Locks & Lava (H-Medusa Island, River Relay, Seal Warp, Arrow Lock, Boss Stairs)
  Floor 4: Active Enemies (Leeper, True Patrolling Don Medusa, H-Lava Skulls, Rocky, Boss Stairs)
  Floor 5: First Summit (Warp Factory, H-Current Relay, Medusa Labyrinth, H-Lava Leeper, Boss Stairs)
  Floor 6: Frozen Backstops (Ice tiles, human backstops, sliding Framers & Egg launches)
  Floor 7: Castle Portcullis (Pressure plates, iron gates, airlock relays & sniper windows)
  Floor 8: Polarity Switches (Flip all arrows & water currents 180 degrees in-place)
  Floor 9: Partner-Egg Express (Shoot partner to ferry rivers & act as a living beam shield!)
  Floor 10: Moby Meets Mechanics (Whale suction + Iron Gates, Ice, Partner-Egging & Switches)
"""
from __future__ import annotations
from typing import List

from coop_levels import _mk, PWR_ARROW, PWR_BRIDGE, PWR_HAMMER


def get_floors_1_10() -> List[dict]:
    return [
        # =====================================================================
        # FLOOR 1: Cooperative Foundations (Remixed for early H/V/Open variety!)
        # =====================================================================

        # C1-1: SHARED SPARK (Vertical River)
        _mk(1, 1, "SHARED SPARK", door_pos=7, powers=[(PWR_BRIDGE, 2)], rows=[
            "TT..~~~...T",
            "T...~~~.C#T",
            "..,.~~~.#H#",
            "..$T~~~..K.",
            "....~~~....",
            "..1..~.....",
            "....~~~..2.",
            ".,..~~~....",
            "T...~~~..T.",
            "TT..~~~..TT",
            "TTTT~~~TTTT",
        ]),

        # C1-2: HORIZON CROSSFIRE (REMIXED: Horizontal River + Vertical Medusa Crossfire!)
        _mk(1, 2, "HORIZON CROSSFIRE", door_pos=5, powers=[(PWR_BRIDGE, 3)], rows=[
            "T#M#...###T",
            "#..B1..,.CT",
            "#H........#",
            "#####.#####",
            "~~~~~.~~~~~",
            "~~~~~~~~~~~",
            "~~~~~.~~~~~",
            "#####.#####",
            "#H.......H#",
            "#....2.B..#",
            "T###...#M#T",
        ]),

        # C1-3: NORTHBOUND FERRY (REMIXED: Horizontal River + Northbound Current iii!)
        # South (Lolo) has Snakey K(5,7) beside UP current iii(5,6..5,4) and Heart, NO shots!
        # North (Lala) has Shot Heart ($), Chest, and Door 7.
        # Lala grabs $ -> Lolo grabs South H, eggs K, pushes UP into iii & rides North!
        _mk(1, 3, "NORTHBOUND FERRY", door_pos=7, powers=[], rows=[
            "TT.......TT",
            "T.2..,.C..T",
            "..$....H...",
            "...........",
            "~~~~~i~~~~~",
            "~~~~~i~~~~~",
            "~~~~~i~~~~~",
            ".....K.....",
            "..H..1..,..",
            "T.........T",
            "TTTTTTTTTTT",
        ]),

        # C1-4: PASSING BAY (Open Room — Solid Collision + Framer Handoff + Arrow Rotate!)
        _mk(1, 4, "PASSING BAY", door_pos=5, powers=[(PWR_ARROW, 2)], rows=[
            "####.v.####",
            "#H..#.#..H#",
            "#.#.#.#.#.#",
            "#1#.B.#.#2#",
            "#.#.....#.#",
            "###..T..###",
            "#M.......C#",
            "#.#..#..#.#",
            "#....#....#",
            "##..,.,..##",
            "###########",
        ]),

        # C1-5: TWIN SANCTUM (Floor 1 Boss - Stairs!)
        _mk(1, 5, "TWIN SANCTUM", door_pos=0xFF, powers=[(PWR_BRIDGE, 3), (PWR_HAMMER, 4)], rows=[
            "TT..~~~####",
            "T.1.~~~#H##",
            "#.B.~~~~K.#",
            "M...~~~...#",
            "#.$..~~#.2#",
            "#...~Z#...#",
            "#...~~~.B.#",
            "#.H.~~~...M",
            "#...~~~.H.#",
            "TT..~~~.CTT",
            "TTTT~~~TTTT",
        ]),

        # =====================================================================
        # FLOOR 2: Sniping, Crumbling Bridges, Warps & Vertical Gols
        # =====================================================================

        # C2-1: VERTICAL SNIPER (REMIXED: Horizontal River + Cross-River Vertical Snipe!)
        _mk(2, 1, "VERTICAL SNIPER", door_pos=5, powers=[(PWR_HAMMER, 3)], rows=[
            "TT.......TT",
            "T.1..C....T",
            "..H$.......",
            "...........",
            "#.~~~~~~~~~",
            "##~~~~~~~~~",
            "#.~~~~~~~~~",
            "#..Klll...#",
            "#.2.###..H#",
            "#.....<...#",
            "###########",
        ]),

        # C2-2: FRAGILE CANAL (REMIXED: Horizontal River + Horizontal Crumbling Pockets x!)
        _mk(2, 2, "FRAGILE CANAL", door_pos=5, powers=[(PWR_BRIDGE, 3)], rows=[
            "###.....###",
            "#Hx1...C..#",
            "###.....###",
            "#####.#####",
            "~~~~~.~~~~~",
            "~~~~~~~~~~~",
            "#####.#####",
            "###.....###",
            "#Hx2...HxH#",
            "###.....###",
            "###########",
        ]),

        # C2-3: WARP DELIVERY (Rock Wall + Warp 0)
        _mk(2, 3, "WARP DELIVERY", door_pos=7, powers=[(PWR_HAMMER, 3)], rows=[
            "#####.#...#",
            "#1...#...2#",
            "#.$..#..C.#",
            "#.B..#..###",
            "#..K.#.0~H#",
            "#.$..#..<.#",
            "#....#.####",
            "#....#....#",
            "##...#...##",
            "###########",
            "###########",
        ]),

        # C2-4: TWIN DRAGONS (REMIXED: Horizontal River + Opposing Vertical Waking Gols!)
        # G(2,0) faces DOWN into South; u(8,10) faces UP into North!
        # Lolo shields col 2 on North, Lala shields col 8 on South before taking last Heart!
        # Bridge (@2) spans horizontal river pinch (5,5)!
        _mk(2, 4, "TWIN DRAGONS", door_pos=5, powers=[(PWR_BRIDGE, 2)], rows=[
            "##G#...####",
            "#1...C...H#",
            "#..B......#",
            "#####.#####",
            "~~~~~~~~~~~",
            "~~~~~.~~~~~",
            "#####.#####",
            "#......B..#",
            "#H.......2#",
            "####...#u##",
            "###########",
        ]),

        # C2-5: CURRENT CITADEL (Floor 2 Boss - Stairs!)
        _mk(2, 5, "CURRENT CITADEL", door_pos=0xFF, powers=[(PWR_BRIDGE, 3)], rows=[
            "#####.#####",
            "#1..#Z~..2#",
            "#...###.C.#",
            "#...~~~.$.#",
            "#..Klll...#",
            "#...~~~.B.#",
            "#...~~~...q",
            "#.H.~~~...#",
            "#...~~~.H.#",
            "###.~~~.###",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 3: Stepping Islands, Relays, Warps, Locks & Lava
        # =====================================================================

        # C3-1: STEPPING STONE (REMIXED: Horizontal Dual-Band River + Central Island + Arrow!)
        _mk(3, 1, "STEPPING STONE", door_pos=5, powers=[(PWR_BRIDGE, 2), (PWR_BRIDGE, 3), (PWR_ARROW, 3)], rows=[
            "##M#.v.####",
            "#..B1..,.C#",
            "#H.......H#",
            "#####.#####",
            "~~~~~~~~~~~",
            "~~~~~.~~~~~",
            "~~~~~~~~~~~",
            "#####.#####",
            "#H........#",
            "#....2.B..#",
            "####...#M##",
        ]),

        # C3-2: RIVER RELAY (4-Quadrant Opposing Horizontal Currents)
        _mk(3, 2, "RIVER RELAY", door_pos=8, powers=[(PWR_BRIDGE, 4)], rows=[
            "###.~~~...#",
            "#.1.~~~..2#",
            "#.H.~~~.$.#",
            "#..Klll...#",
            "#...~~~.C.#",
            "####~~~...#",
            "#...~~~..H#",
            "#...jjjK..#",
            "#.H..~....#",
            "###.~~~.###",
            "###########",
        ]),

        # C3-3: SEAL THE WARP (2 Warps + Dual Sealing)
        _mk(3, 3, "SEAL THE WARP", door_pos=7, powers=[(PWR_HAMMER, 3)], rows=[
            "#####.#...#",
            "#1...#...2#",
            "#.$..#..C.#",
            "#.B..#..###",
            "#..K.#.3~H#",
            "#.$..#..<.#",
            "#....#.####",
            "#....#....#",
            "##...#.B0##",
            "###########",
            "###########",
        ]),

        # C3-4: ARROW LOCK (Open Dual-Stage One-Way Arrow Lock)
        _mk(3, 4, "ARROW LOCK", door_pos=5, powers=[(PWR_ARROW, 2), (PWR_ARROW, 3), (PWR_ARROW, 4)], rows=[
            "####.v.####",
            "#....C....#",
            "##^#####^##",
            "#...#.#...#",
            "#.H.#.#.H.#",
            "#...#.#...#",
            "##v#####v##",
            "#...#.#...#",
            "#.1.#.#.2.#",
            "#.H.#.#.H.#",
            "###########",
        ]),

        # C3-5: VOLCANO WALK (Floor 3 Boss - Stairs!)
        _mk(3, 5, "VOLCANO WALK", door_pos=0xFF, powers=[(PWR_BRIDGE, 3), (PWR_BRIDGE, 4)], rows=[
            "TT..LLL####",
            "T.1.LLL#H##",
            "#.$..LL#.##",
            "#.B.LLL.K.#",
            "#...LLL..2#",
            "M...LZL...#",
            "#...LLL...#",
            "#.H.LLL...#",
            "#...LLL.H.#",
            "TT..LLL.CTT",
            "TTTTLLLTTTT",
        ]),

        # =====================================================================
        # FLOOR 4: Active Enemies (True Don Patrol, Horizontal Lava Skulls!)
        # =====================================================================

        # C4-1: SLEEPING SHIELD (Leeper Co-op!)
        _mk(4, 1, "SLEEPING SHIELD", door_pos=8, powers=[(PWR_BRIDGE, 3)], rows=[
            "###.~~~...#",
            "#.1..~..2.#",
            "#.F.~~~.C.#",
            "#...~~~...#",
            "#.H.~~~.H.#",
            "M...~~~...#",
            "#...~~~...#",
            "#.,.~~~.H.#",
            "###.~~~.###",
            "###########",
            "###########",
        ]),

        # C4-2: DON'S PATROL (FIXED! True 3-tile Tree-bounded Don Medusa horizontal patrol!)
        # Don Medusa D paces horizontally across (4,5) <-> (5,5) <-> (6,5) between Trees T(3,5) & T(7,5)!
        # Water ~ above & below cols 4..6 keeps the river divider sealed while Don sweeps West & East row 5!
        _mk(4, 2, "DON'S PATROL", door_pos=8, powers=[(PWR_HAMMER, 3)], rows=[
            "#####.#...#",
            "#1...#...2#",
            "#.$..#..C.#",
            "#.B.~~~.B.#",
            "#...~~~...#",
            "#..T.D.T..#",
            "#...~~~...#",
            "#.H.~~~.K.#",
            "#...~~~#H##",
            "###.~~~####",
            "###########",
        ]),

        # C4-3: MAGMA SKULLS (REMIXED: Horizontal Lava Moat + Twin Waking Skulls!)
        # Horizontal lava moat (rows 4..6) with 1-tile pinch at (5,5)!
        # Twin sleeping Skulls wake when all 3 hearts are collected; Burning Bridge (@3) spans (5,5)!
        _mk(4, 3, "MAGMA SKULLS", door_pos=5, powers=[(PWR_BRIDGE, 3)], rows=[
            "###.....###",
            "#1...C...H#",
            "#.$..X..B.#",
            "#####.#####",
            "LLLLL.LLLLL",
            "LLLLL LLLLL".replace(" ", "L"),
            "#####.#####",
            "#..B.X..H.#",
            "#2........#",
            "###########",
            "###########",
        ]),

        # C4-4: ROCKY EXPRESS (Rocky + Medusa + Gol)
        _mk(4, 4, "ROCKY EXPRESS", door_pos=8, powers=[(PWR_HAMMER, 4)], rows=[
            "#####.#...#",
            "#1...#...2#",
            "#.$..#..C.#",
            "##B..#....#",
            "M....#..R.#",
            "#....#....#",
            "#.H..#..B.#",
            "#....#..H.#",
            "#.,..#...q#",
            "##...#..H##",
            "###########",
        ]),

        # C4-5: ALMA ARENA (Floor 4 Boss - Stairs!)
        _mk(4, 5, "ALMA ARENA", door_pos=0xFF, powers=[(PWR_BRIDGE, 2), (PWR_HAMMER, 4)], rows=[
            "###..#..###",
            "#.1.#Z#.2.#",
            "#...~C~...#",
            "#.$A~~~A.H#",
            "#.B.~~~.B.#",
            "M...~~~...M",
            "#...~~~...#",
            "#.H..~..H.#",
            "###.~~~.###",
            "###########",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 5: First Summit (Remixed H-Current Relay & H-Lava Leeper!)
        # =====================================================================

        # C5-1: WARP FACTORY
        _mk(5, 1, "WARP FACTORY", door_pos=8, powers=[(PWR_HAMMER, 4)], rows=[
            "#####.#...#",
            "#1...#...2#",
            "#.$..#..C.#",
            "#.B..#..###",
            "#.BK.#.0~H#",
            "M....#..<.#",
            "#.$..#..###",
            "#....#.B..#",
            "#....#....M",
            "##...#..H##",
            "###########",
        ]),

        # C5-2: MERIDIAN RELAY (REMIXED: Horizontal River with Opposing DOWN kkk & UP iii Currents!)
        _mk(5, 2, "MERIDIAN RELAY", door_pos=8, powers=[(PWR_BRIDGE, 5)], rows=[
            "####.#....#",
            "#1.H.#.C..#",
            "#.#..#..H.#",
            "#.#K##....#",
            "~~~k~~~i~.~",
            "~~~k~~~i~~~",
            "~~~k~~~i~.~",
            "###....K..#",
            "#H..2.$...#",
            "###.....xH#",
            "###########",
        ]),

        # C5-3: MEDUSA LABYRINTH
        _mk(5, 3, "MEDUSA LABYRINTH", door_pos=8, powers=[(PWR_ARROW, 2), (PWR_HAMMER, 4)], rows=[
            "#####.##v##",
            "#1...#...2#",
            "##B..#..C.#",
            "M...~~~...#",
            "#...~~~.H.#",
            "#.H.~~~.B.#",
            "#...~~~...M",
            "#...~~~B..#",
            "#.H.~~~...q",
            "###.~~~.H.#",
            "###########",
        ]),

        # C5-4: EMBER SHIELD (REMIXED: Horizontal Lava + Leeper Sleeping Shield + Snakey!)
        # M(2,0) shoots DOWN across South col 2! Lolo (North) has NO Framer — lures Leeper F
        # onto col 2 to fall asleep as a shield -> Lala (South) crosses col 2, uses North's $
        # to egg K(3,7) blocking H(2,8) -> Burning Bridge (@4) spans lava (5,5)!
        _mk(5, 4, "EMBER SHIELD", door_pos=7, powers=[(PWR_BRIDGE, 4)], rows=[
            "##M#....###",
            "#1.F...C..#",
            "#.$..,.H..#",
            "#####.#####",
            "LLLLL.LLLLL",
            "LLLLLLLLLLL",
            "#####.#####",
            "#..K....2.#",
            "#.#H#...H.#",
            "#..#......#",
            "###########",
        ]),

        # C5-5: EGGERLAND DUO (Floor 5 Boss - Stairs!)
        _mk(5, 5, "EGGERLAND DUO", door_pos=0xFF, powers=[(PWR_BRIDGE, 3), (PWR_ARROW, 4), (PWR_HAMMER, 5)], rows=[
            "#####.#####",
            "#1..#Z~..2#",
            "#.$..#..C.#",
            "##B..#..B##",
            "M...~~~...M",
            "#...~~~#v##",
            "#.$..~~#H.#",
            "#.H.~~~...#",
            "#...~~~.H.#",
            "###.~~~.###",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 6: Frozen Backstops (Pure Ice Tiles 'I' — Human Backstops!)
        # =====================================================================

        # C6-1: HUMAN BACKSTOP (Pure 2P Ice Backstop Intro!)
        # North H(5,2) reachable ONLY by stopping at (5,3) against partner parked at (6,3) on y=3 Ice!
        # South H(3,8) reachable ONLY by stopping at (3,7) against partner parked at (2,7) on y=7 Ice!
        _mk(6, 1, "HUMAN BACKSTOP", door_pos=1, powers=[], rows=[
            "#.#########",
            "#.#.......#",
            "#.#..H#####",
            "#.IIIIIII.#",
            "#.####.##.#",
            "#1...C...2#",
            "#..######.#",
            "#.IIIIIII.#",
            "###H#######",
            "###########",
            "###########",
        ]),

        # C6-2: GLACIAL FRAMER (Human Backstop for a Sliding Emerald Framer to Shield Medusa!)
        # M(5,1) shoots straight DOWN col 5! Lala steps UP from (6,6) onto Ice (6,5) stopping against #(6,4);
        # Lolo pushes B(3,5) RIGHT across Ice -> B slams dead at (5,5) against Lala, shielding (5,7) -> H(1,7)!
        _mk(6, 2, "GLACIAL FRAMER", door_pos=2, powers=[], rows=[
            "##.########",
            "#1..#M#..C#",
            "#H..#.#...#",
            "#...#.#.#.#",
            "#...#.#.#.#",
            "#..BIIIII.#",
            "#####..##.#",
            "#H.......2#",
            "###########",
            "###########",
            "###########",
        ]),

        # C6-3: ICEBERG EXPRESS (Slide Enemy Egg across Ice into Horizontal Water Current!)
        # West Lolo grabs $, eggs K(3,5) and slides it across Ice (4..5,5) -> splashes into lll(6..8,5)->~(9,5)!
        # East Lala boards floating egg at (9,5) to cross North onto (9,4) -> H(9,2) unlocks Bridge @ 4!
        _mk(6, 3, "ICEBERG EXPRESS", door_pos=9, powers=[(PWR_BRIDGE, 4)], rows=[
            "#########.T",
            "#1..$.~~~CT",
            "#H....~~~H#",
            "#....~~~~.#",
            "#....~~~..#",
            "#..KIIlll~#",
            "#....~~~~.#",
            "#.....~~~.#",
            "#.....~2.H#",
            "###########",
            "###########",
        ]),

        # C6-4: FROZEN TURNSTILE (Dual Human-Backstop Rink + Sliding Medusa Shield!)
        _mk(6, 4, "FROZEN TURNSTILE", door_pos=5, powers=[(PWR_HAMMER, 3)], rows=[
            "#####.#####",
            "###M#.#C###",
            "#1....#..H#",
            "#.IIIIIII.#",
            "#.##.#.##.#",
            "#..B...2..#",
            "#.###.###.#",
            "#.IIIIIII.#",
            "####H#H####",
            "###########",
            "###########",
        ]),

        # C6-5: GLACIER SUMMIT (Floor 6 Boss - Stairs! Ice-Egg Launch + Human Backstop + Sliding Framer + Bridge!)
        # Lolo Ice-launches K(3,5) across I(4..5,5)->lll(6..8,5)->~(9,5) -> Lala rides egg North to NE -> H(9,2)!
        # Lala steps DOWN from (7,2) onto I(7,3) stopping against #(7,4) -> Lolo slides B(3,3) dead at (6,3) shielding M(6,1)!
        # Lolo grabs H(6,8) -> C(8,1) opens -> Bridge @ 3 spans ~(9,5) -> BOTH exit Stairs Z(6,7)!
        _mk(6, 5, "GLACIER SUMMIT", door_pos=0xFF, powers=[(PWR_BRIDGE, 3)], rows=[
            "###########",
            "#1.$.#M#CT#",
            "#H...#...H#",
            "#..BIIIII.#",
            "#.####.##.#",
            "#..KIIlll~#",
            "#.####.##.#",
            "#....#Z#..#",
            "#.....H..2#",
            "###########",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 7: Castle Portcullis (Pressure Plates 'O' & Iron Gates '+')
        # =====================================================================

        # C7-1: HOLD THE GATE (Pure 2-Plate Airlock Relay + Vault Hold!)
        _mk(7, 1, "HOLD THE GATE", door_pos=8, powers=[], rows=[
            "########.##",
            "#H...#..C.#",
            "#....#....#",
            "#1...#....#",
            "###.##.####",
            "#.O..+..O.#",
            "###.##.##+#",
            "#2...#..#H#",
            "#....#..###",
            "###########",
            "###########",
        ]),

        # C7-2: SNIPER PORTCULLIS (Closed Gate shields Medusa; Open Gate lets Lolo snipe Snakey!)
        _mk(7, 2, "SNIPER PORTCULLIS", door_pos=8, powers=[], rows=[
            "########.##",
            "#H..#....M#",
            "#...+.###.#",
            "#1..#...C.#",
            "#.$##.##.##",
            "#.O..+..O.#",
            "####.#.##.#",
            "#....+..KH#",
            "#....#..2.#",
            "###########",
            "###########",
        ]),

        # C7-3: WEIGHT RELIEF (Hold Plate -> Partner Pushes Framer onto Plate -> Both Escape!)
        _mk(7, 3, "WEIGHT RELIEF", door_pos=8, powers=[], rows=[
            "########.##",
            "#H..#..O.C#",
            "#...#.....#",
            "#1..#..2..#",
            "###.#.##+##",
            "#.O.+.#...#",
            "###.#.#.B.#",
            "#####.#H..#",
            "###########",
            "###########",
            "###########",
        ]),

        # C7-4: LEEPER PAPERWEIGHT (Hold Plate -> Lure Leeper Asleep on Plate!)
        _mk(7, 4, "LEEPER PAPERWEIGHT", door_pos=8, powers=[], rows=[
            "########.##",
            "#H..#....C#",
            "#1..+.....#",
            "#..F#..2..#",
            "###.#..####",
            "#.O.#..O..#",
            "###.#..####",
            "#...#.....#",
            "#...###+###",
            "#......H..#",
            "###########",
        ]),

        # C7-5: IRON CITADEL (Floor 7 Boss - Stairs! Airlock + Gate Shield + Sniper + Weight!)
        _mk(7, 5, "IRON CITADEL", door_pos=0xFF, powers=[], rows=[
            "#####M#####",
            "#H..#+#..C#",
            "#1..#.#..O#",
            "#.$##+###.#",
            "#.O..+..2.#",
            "###.#Z#.#+#",
            "#...#.#.#B#",
            "#....+..KH#",
            "#....#....#",
            "###########",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 8: Polarity Switches ('*' — Flip All Arrows & Water Currents!)
        # =====================================================================

        # C8-1: ONE-WAY RETURN (Pure Vertical Arrow-Flip Rescue!)
        _mk(8, 1, "ONE-WAY RETURN", door_pos=2, powers=[], rows=[
            "##.########",
            "#1...C...2#",
            "#.*..#..*.#",
            "##v##.##^##",
            "##.##.##.##",
            "##H##.##H##",
            "###########",
            "###########",
            "###########",
            "###########",
            "###########",
        ]),

        # C8-2: TWO-WAY TIDE (Reversible Water Current River Ferry!)
        _mk(8, 2, "TWO-WAY TIDE", door_pos=2, powers=[], rows=[
            "##.########",
            "#1..C#...2#",
            "#.$..#...H#",
            "#...~~~...#",
            "#...~~~...#",
            "#..KlllK..#",
            "#...~~~...#",
            "#...~~~...#",
            "#H..~~~..*#",
            "###########",
            "###########",
        ]),

        # C8-3: CROSS-CURRENT LOCK (Flip Reversible N/S River + One-Way Return Arrow!)
        # Lala drops down v(9,3) -> H(9,6) (trapped); Lolo rides K(3,3) down kkk -> (3,7) -> H(1,7) -> flips *(4,8)!
        # Switch turns v(9,3)->^(9,3) (Lala escapes!) AND kkk->iii (Lolo rides K(2,7) UP iii back to North)!
        _mk(8, 3, "CROSS-CURRENT LOCK", door_pos=5, powers=[], rows=[
            "#####.#####",
            "#1...C...2#",
            "#.$..#....#",
            "#..K.#.##v#",
            "~~~k~~~~~.#",
            "~~~k~~~~~.#",
            "~~~k~~~~~H#",
            "#HK..######",
            "#...*######",
            "###########",
            "###########",
        ]),

        # C8-4: CHAMELEON LABYRINTH (Alternating Polarity Arrow Relay + Medusa Framer Shield!)
        # Lolo drops down v(2,3) -> H(1,4) -> pushes B(3,5) through >(4,6) onto (5,6) shielding M(5,8)!
        # Lala flips *(9,2) -> Lolo climbs ^(2,3), Lala drops v(8,3) -> H(9,4); Lolo flips *(1,2) -> Lala climbs ^(8,3) & >C< opens!
        _mk(8, 4, "CHAMELEON LABYRINTH", door_pos=5, powers=[], rows=[
            "#####.#####",
            "#1..>C<..2#",
            "#*..#.#..*#",
            "##v##.##^##",
            "#H..#.#..H#",
            "#..B#.#...#",
            "#...>.#...#",
            "####.#.####",
            "####.M.####",
            "###########",
            "###########",
        ]),

        # C8-5: POLARITY KEEP (Floor 8 Boss - Stairs! Arrow Rescue + Reversible Ferry + Bridge!)
        # Lolo drops down v(2,5) -> H(1,6) (trapped!); Lala flips *(8,2) so Lolo escapes UP ^(2,5), then flips back!
        # Lolo rides K(3,4) across lll to East BEFORE Chest C(9,2) wipes shots -> Bridge @ 3 spans ~(6,8) -> BOTH exit Z(5,8)!
        _mk(8, 5, "POLARITY KEEP", door_pos=0xFF, powers=[(PWR_BRIDGE, 3)], rows=[
            "###########",
            "#1.$###..2#",
            "#...###.*C#",
            "#...~~~...#",
            "#..Klll...#",
            "##v#~~~..H#",
            "#H.#~~~...#",
            "#..#~~~...#",
            "#..##Z~...#",
            "###########",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 9: Partner-Egg Express (Shoot Partner -> River Ferry & Shield!)
        # =====================================================================

        # C9-1: FERRY ME OVER (ZERO ENEMIES! Shoot Partner & Push Across Current!)
        _mk(9, 1, "FERRY ME OVER", door_pos=8, powers=[(PWR_BRIDGE, 2)], rows=[
            "########.##",
            "#....~~~C.#",
            "#1..$~~~..#",
            "#....~~~..#",
            "#....~~~..#",
            "#..2.lllH.#",
            "#....~~~..#",
            "#....~~~..#",
            "#.....~...#",
            "###########",
            "###########",
        ]),

        # C9-2: LIVING SHIELD (ZERO FRAMERS! Push Egged Partner Into Medusa Lane!)
        # M(5,1) fires straight DOWN col 5! Lolo shoots Lala@(4,5) and pushes Lala-Egg onto (5,5)
        # inside Medusa's gaze -> Lala-Egg shields (5,6..7) so Lolo walks under to H(8,2) & C(9,1)!
        _mk(9, 2, "LIVING SHIELD", door_pos=2, powers=[], rows=[
            "##.########",
            "#1..#M#..C#",
            "#.$##.#.H.#",
            "#.##...##.#",
            "#..2...#..#",
            "#.........#",
            "####...####",
            "#.........#",
            "###########",
            "###########",
            "###########",
        ]),

        # C9-3: DOUBLE FERRY (Northbound iii Partner-Egg Ferry -> Bridge Rescue!)
        _mk(9, 3, "DOUBLE FERRY", door_pos=5, powers=[(PWR_BRIDGE, 3)], rows=[
            "#####.#####",
            "#H...C...H#",
            "#.........#",
            "~~~~~i~~~.#",
            "~~~~~i~~~~#",
            "~~~~~i~~~.#",
            "#..1.2....#",
            "#.$..H....#",
            "###########",
            "###########",
            "###########",
        ]),

        # C9-4: ISLAND HOPPER (Ferry Partner-Egg East -> Bridge Mid-Stream Island -> Dual Bridge Rescue!)
        _mk(9, 4, "ISLAND HOPPER", door_pos=9, powers=[(PWR_BRIDGE, 2), (PWR_BRIDGE, 3)], rows=[
            "#########.T",
            "#1..~~~~C.T",
            "#.$..~~~..#",
            "#...#H#~~.#",
            "#...#.~...#",
            "#..2lllll.#",
            "#...###~~.#",
            "#.....~~~.#",
            "#....~...H#",
            "###########",
            "###########",
        ]),

        # C9-5: HEART-EGG SANCTUM (Floor 9 Boss - Stairs! Partner-Egg Ferry + M-Shield Crossing!)
        _mk(9, 5, "HEART-EGG SANCTUM", door_pos=0xFF, powers=[(PWR_BRIDGE, 3)], rows=[
            "###########",
            "#1..#M#..C#",
            "#.$##.#..H#",
            "#.##...#Z##",
            "#..2.lll..#",
            "#....~~~..#",
            "#....~~~..#",
            "#H....~...#",
            "#.........#",
            "###########",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 10: Moby Meets the New Mechanics!
        # =====================================================================

        # C10-1: WHALE PORTCULLIS (Closed Iron Gate Blocks Moby Suction!)
        _mk(10, 1, "WHALE PORTCULLIS", door_pos=8, powers=[], rows=[
            "########.##",
            "#1..#....C#",
            "#...#.....#",
            "#W..+..H..#",
            "###.#..####",
            "#.O.+..O..#",
            "###.#..####",
            "#2..#..H..#",
            "###########",
            "###########",
            "###########",
        ]),

        # C10-2: FROZEN UNDERTOW (Horizontal Moby '[' + Vertical Ice Human-Backstop Framer!)
        # Lala grabs H(8,7), walks from (5,6) onto Ice I(4,6) stopping at (4,6) against #(3,6)!
        # Lolo pushes B(4,2) DOWN Ice chute -> B slams dead against Lala at (4,5) plugging Moby [(9,5)!
        # Lolo crosses safe (1..3,5) to grab H(1,7) + H(3,1) -> C(9,1) opens & explodes Moby -> BOTH exit!
        _mk(10, 2, "FROZEN UNDERTOW", door_pos=2, powers=[], rows=[
            "##.########",
            "#1.H.....C#",
            "#..#B######",
            "#..#I######",
            "#..#I######",
            "#...I....[#",
            "#..#I.....#",
            "#H.#I..#H.#",
            "#..####2..#",
            "###########",
            "###########",
        ]),

        # C10-3: EGG ANCHOR (Push Partner-Egg into Horizontal Moby's Suction Beam to Plug It!)
        # Moby [(9,5) is walled above/below so it CANNOT be shot! Lolo shoots Lala@(5,4) and pushes
        # Lala-Egg DOWN onto (5,5) -> plugs Moby's suction to the left -> Lolo crosses to H(1,7) & C(9,7)!
        _mk(10, 3, "EGG ANCHOR", door_pos=2, powers=[], rows=[
            "##.########",
            "#1.$......#",
            "#....2....#",
            "#...###..##",
            "#........##",
            "#........[#",
            "#........##",
            "#H.......C#",
            "###########",
            "###########",
            "###########",
        ]),

        # C10-4: TIDAL WHALE (Moby Suction + Polarity Switch Arrow & Flipped Current Rescue!)
        # Lolo grabs $, drops down v(2,3), pushes B(2,6) LEFT to (1,6) shielding W(1,4), grabs H(1,7)!
        # Lala flips *(8,2) -> v(2,3)->^(2,3) (Lolo escapes!), ^(8,3)->v(8,3) (Lala drops to H(9,7)!), lll->jjj!
        # Lala shoots K(7,5) with shared shot and rides flipped jjj WEST -> climbs ^(2,3) to C(3,1) & Door!
        _mk(10, 4, "TIDAL WHALE", door_pos=2, powers=[], rows=[
            "##.########",
            "#1.C###..2#",
            "#.$##.##*.#",
            "##v##.##^##",
            "#W..~~~...#",
            "#...lllK..#",
            "#.B.~~~...#",
            "#H..~~~..H#",
            "###########",
            "###########",
            "###########",
        ]),

        # C10-5: LEVIATHAN CITADEL (Floor 10 Halfway Boss - Stairs! Moby + Gates + Partner-Egg!)
        # W(5,1) fires straight DOWN col 5! Lolo ferries Lala-Egg across lll(5..7,5) right through W's gaze!
        # Lolo holds Plate O(2,4) opening Gate +(9,3) so Lala grabs H(9,2) & C(9,1) (exploding W!), then exits
        # back through +(9,3); Lolo bridges ~(6,8) -> BOTH meet at Stairs Z(8,4)!
        _mk(10, 5, "LEVIATHAN CITADEL", door_pos=0xFF, powers=[(PWR_BRIDGE, 3)], rows=[
            "###########",
            "#1..#W#..C#",
            "#.$##.#..H#",
            "#.##...##+#",
            "#.O....#Z.#",
            "#..2.lll..#",
            "#....~~~..#",
            "#H...~~~..#",
            "#.....~...#",
            "###########",
            "###########",
        ]),
    ]
