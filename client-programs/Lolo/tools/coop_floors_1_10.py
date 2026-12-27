#!/usr/bin/env python3
"""
Floors 1..10 (C1-1 .. C10-5, 50 Rooms) of the 100-Room 2-Player Co-op Campaign.

  Floor 1: Cooperative Foundations (V-river, H-river, H-ferry, Open Passing Bay, Boss Stairs)
  Floor 2: Sniping, Warps & Bridges (H-sniper, H-crumble, Warp Delivery, H-Gols, Boss Stairs)
  Floor 3: Relays, Locks & Lava (H-Medusa Island, River Relay, Seal Warp, Arrow Lock, Boss Stairs)
  Floor 4: Active Enemies (Leeper, True Patrolling Don Medusa, H-Lava Skulls, Rocky, Boss Stairs)
  Floor 5: First Summit (Warp Factory, H-Current Relay, Medusa Labyrinth, H-Lava Leeper, Boss Stairs)
  Floor 6: Horizontal Channels (N/S currents, vertical sniping, lava causeways, Tide Gate)
  Floor 7: Open-Room Choreography (0 dividing rivers! Framer handoffs, turnstiles, passing bays)
  Floor 8: Point of No Return (One-way arrow drop-ins, crumble traps, dual vault rescues)
  Floor 9: Concentric Fortresses (Inner keep / outer ring, ring of fire, moat express)
  Floor 10: Enter Moby (Whale suction shielding, cross-beams, Moby sniping, Leviathan Keep)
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
        # FLOOR 6: Horizontal Channels (Pure N/S Rivers, Sniping & Lava Causeways!)
        # =====================================================================

        # C6-1: CANAL EXCHANGE
        # North (Lolo) has K1 above kkk(2,4..6) + H1; South (Lala) has $ + K2 below iii(8,4..6) + H2!
        # Lala grabs $ -> Lolo rides kkk to South while Lala (or Lolo) rides iii back to North!
        # Wait: make North have C & Door so BOTH ride iii North OR bridge (5,5) at 3 hearts!
        _mk(6, 1, "CANAL EXCHANGE", door_pos=5, powers=[(PWR_BRIDGE, 3)], rows=[
            "###.....###",
            "#1...C...H#",
            "#.,.......#",
            "#.K.......#",
            "~~k~~~~~~~#",
            "~~k~~.~~~~#",
            "~~k~~~~~~~#",
            "#.......K.#",
            "#H..2..$..#",
            "###########",
            "###########",
        ]),

        # C6-2: SOUTHERN SNIPER
        _mk(6, 2, "SOUTHERN SNIPER", door_pos=5, powers=[(PWR_HAMMER, 3)], rows=[
            "##M#...####",
            "#..B1C....#",
            "#H.....#H##",
            "#.......K.#",
            "~~~~~.~~~~~",
            "~~~~~#~~~~~",
            "~~~~~.~~~~~",
            "#.......2.#",
            "#H.....$..#",
            "###########",
            "###########",
        ]),

        # C6-3: LAVA CAUSEWAY
        _mk(6, 3, "LAVA CAUSEWAY", door_pos=2, powers=[(PWR_BRIDGE, 2), (PWR_BRIDGE, 3)], rows=[
            "##.##G#####",
            "#1..B....C#",
            "#H.......H#",
            "##.#####.##",
            "LL.LLLLL.LL",
            "LLLLLLLLLLL",
            "##.#####.##",
            "#.2...B...#",
            "#.........M",
            "##......H##",
            "###########",
        ]),

        # C6-4: TWIN LOCKS
        _mk(6, 4, "TWIN LOCKS", door_pos=5, powers=[(PWR_ARROW, 2), (PWR_HAMMER, 3)], rows=[
            "###.....###",
            "#1...C....#",
            "#.$.......#",
            "#.........#",
            "##.#####.##",
            "##^##~##v##",
            "##.##~##.##",
            "#..K....2.#",
            "#.H#...H..#",
            "###########",
            "###########",
        ]),

        # C6-5: TIDE GATE (Floor 6 Boss - Stairs!)
        _mk(6, 5, "TIDE GATE", door_pos=0xFF, powers=[(PWR_BRIDGE, 3), (PWR_BRIDGE, 4)], rows=[
            "##M#...####",
            "#..B1C....#",
            "#H.......H#",
            "#####.#####",
            "~~~~~~~~~~~",
            "~~~~~Z~~~~~",
            "~~~~~~~~~~~",
            "#####.#####",
            "#.H..K...2#",
            "#$.....B#u#",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 7: Open-Room Choreography (ZERO Dividing Rivers!)
        #   Pure solid P1<->P2 collision, perpendicular Framer handoffs & turnstiles!
        # =====================================================================

        # C7-1: CORNER HANDOFF
        _mk(7, 1, "CORNER HANDOFF", door_pos=8, powers=[(PWR_ARROW, 2)], rows=[
            "#######.v##",
            "#H..#.....#",
            "#1..#....2#",
            "#..B>.#...#",
            "#####v#.#.#",
            "#...#.....#",
            "M........C#",
            "#.#.##.##.#",
            "#.#...H...#",
            "###...,...#",
            "###########",
        ]),

        # C7-2: TURNSTILE HALL
        _mk(7, 2, "TURNSTILE HALL", door_pos=5, powers=[(PWR_ARROW, 2)], rows=[
            "####.v.####",
            "#...#.....#",
            "#1.B>.#..2#",
            "#####v#.#.#",
            "#..H#.....#",
            "###.#.#..##",
            "M......C..#",
            "#..#....H.#",
            "#.........#",
            "##..,.,..##",
            "###########",
        ]),

        # C7-3: DOUBLE HANDOFF (Open-Room Handoff + One-Way Chute + Hammer Escape!)
        _mk(7, 3, "DOUBLE HANDOFF", door_pos=8, powers=[(PWR_HAMMER, 3)], rows=[
            "########.##",
            "#1..#....2#",
            "#H.B>.#..H#",
            "#####v#v###",
            "#...#.....#",
            "M........C#",
            "###.#.##.##",
            "#...#...H.#",
            "#####.#####",
            "###########",
            "###########",
        ]),

        # C7-4: PASSING ALCOVE
        # Single-tile horizontal tunnel with only ONE passing alcove (5,4) and a waking Gol q(10,5)!
        # Lolo starts West of Lala; Lala holds the East side with Snakey K blocking H(9,2);
        # Lolo grabs SW Shot Heart ($) -> Lala uses shared shot -> swap in alcove -> shield Gol!
        _mk(7, 4, "PASSING ALCOVE", door_pos=5, powers=[], rows=[
            "####...####",
            "#H..#.#.CH#",
            "###.#.#.K##",
            "#...#.#...#",
            "#.###.###.#",
            "#1..B....2q",
            "#.$##.###.#",
            "#.........#",
            "###.###.###",
            "###########",
            "###########",
        ]),

        # C7-5: GRAND TURNSTILE (Floor 7 Boss - Stairs, ZERO Rivers!)
        # Open stone fortress with central Stairs Z(5,5) locked behind rocks & arrows!
        # Twin perpendicular handoffs through one-way chutes feed Framers to shield Medusas on
        # rows 3 and 7 -> Arrow Rotate (@2) + Hammer (@4) open central Stairs Z!
        _mk(7, 5, "GRAND TURNSTILE", door_pos=0xFF, powers=[(PWR_ARROW, 2), (PWR_HAMMER, 4)], rows=[
            "###########",
            "#1..#.#..2#",
            "#..B>.#H..#",
            "M.....#...#",
            "###.#.#.###",
            "#H..#Z#..C#",
            "###.#v#.###",
            "#...#.....M",
            "#..H#.<B..#",
            "#...#.#...#",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 8: Point of No Return (One-Way Vault & Crumble Rescues!)
        # =====================================================================

        # C8-1: ONE-WAY DROP
        _mk(8, 1, "ONE-WAY DROP", door_pos=2, powers=[(PWR_HAMMER, 3)], rows=[
            "##.########",
            "#1C.#....2#",
            "#...#.....#",
            "##K##.....#",
            "#H..###v###",
            "#...#.....#",
            "#...#..B..#",
            "#...#.....M",
            "#...#.$H..#",
            "###########",
            "###########",
        ]),

        # C8-2: CRUMBLE RESCUE
        _mk(8, 2, "CRUMBLE RESCUE", door_pos=7, powers=[(PWR_BRIDGE, 3)], rows=[
            "#######.###",
            "#1..#....2#",
            "#...#..C..#",
            "##y##.....#",
            "#H..#~~~.##",
            "#...#~~~.H#",
            "#..H..~...#",
            "#...#~~~..#",
            "#...#~~~..#",
            "###########",
            "###########",
        ]),

        # C8-3: ARROW PRISON
        _mk(8, 3, "ARROW PRISON", door_pos=5, powers=[(PWR_ARROW, 2), (PWR_ARROW, 2)], rows=[
            "####...####",
            "#1...C...2#",
            "#.........#",
            "##v#####v##",
            "#...#.#...#",
            "#.H.#.#.H.#",
            "#...#.#...#",
            "###########",
            "###########",
            "###########",
            "###########",
        ]),

        # C8-4: FERRY RESCUE
        _mk(8, 4, "FERRY RESCUE", door_pos=5, powers=[], rows=[
            "####...####",
            "#1...C...2#",
            "#.B.#.....#",
            "#.K.#..#.##",
            "~~~~~i##v##",
            "~~~~~i~#.##",
            "~~~~~i~#.##",
            "#....0....#",
            "#.$..$..H.#",
            "###########",
            "###########",
        ]),

        # C8-5: DUAL VAULT (Floor 8 Boss - Stairs!)
        _mk(8, 5, "DUAL VAULT", door_pos=0xFF, powers=[(PWR_HAMMER, 3), (PWR_BRIDGE, 4)], rows=[
            "###########",
            "#1.......2#",
            "#..H...H..#",
            "##v#####v##",
            "#...~~~...#",
            "#.B.~~~.B.#",
            "M...~~~...M",
            "#.H.#Z~.H.#",
            "#..C###...#",
            "###########",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 9: Concentric Fortresses (Inner Keep vs Outer Ring!)
        # =====================================================================

        # C9-1: INNER KEEP
        # Lala starts inside the central 3x3 island surrounded by a square water moat!
        # Lolo patrols the outer ring collecting $ and H1, sniping inner Snakey K(6,5) across
        # the moat so Lala pushes egg aside and grabs inner H2 -> Bridge (@2) spans (5,2)!
        _mk(9, 1, "INNER KEEP", door_pos=5, powers=[(PWR_BRIDGE, 2)], rows=[
            "###.....###",
            "#1...C...$#",
            "#.~~~.~~~.#",
            "#.~~~~~~~.#",
            "#.~#H#..~.#",
            "#.~.2K..~.#",
            "#.~.....~.#",
            "#.~~~~~~~.#",
            "#....H....#",
            "###########",
            "###########",
        ]),

        # C9-2: OUTER WATCH
        _mk(9, 2, "OUTER WATCH", door_pos=5, powers=[(PWR_HAMMER, 3)], rows=[
            "###.....###",
            "#....2....#",
            "#.###.###.#",
            "#.#.1#..#.#",
            "#.#.B...#.#",
            "M.T..$..T.#",
            "#.#.....#.#",
            "#.#######.#",
            "#H...C...H#",
            "###########",
            "###########",
        ]),

        # C9-3: RING OF FIRE
        # Central island ringed by LAVA (L) with a 1-tile pinch at (5,2) & waking Gols outside!
        # Lala (inside lava ring) has $ + H1 + Leeper F (or Framer); Lolo (outside) shields waking
        # Gol q(10,8) & grabs H2 -> Burning Bridge (@3) spans lava (5,2)!
        _mk(9, 3, "RING OF FIRE", door_pos=5, powers=[(PWR_BRIDGE, 3)], rows=[
            "###.....###",
            "#1...C....#",
            "#.LLL.LLL.#",
            "#.LLLLLLL.#",
            "#.L..2..L.#",
            "#.L.$H..L.#",
            "#.L.....L.#",
            "#.LLLLLLL.#",
            "#.H..B...q#",
            "###########",
            "###########",
        ]),

        # C9-4: MOAT EXPRESS
        # Concentric river moat with directional currents flowing around the central island!
        # Inner island (Lolo) has Snakey K beside northbound exit current iii(5,3..1)? Even cleaner:
        # Inner island has Snakey K(7,5) beside eastbound current ll(8..9,5) -> outer ring has $!
        # Lala (outer ring) grabs $ & H1 -> Lolo grabs inner H2, eggs K, rides current ll to outer ring!
        _mk(9, 4, "MOAT EXPRESS", door_pos=5, powers=[], rows=[
            "###.....###",
            "#2...C...$#",
            "#.~~~~~~~.#",
            "#.~.....~.#",
            "#.~.1H..~.#",
            "#.~...Kll.#",
            "#.~.....~.#",
            "#.~~~~~~~.#",
            "#....H....#",
            "###########",
            "###########",
        ]),

        # C9-5: CITADEL CORE (Floor 9 Boss - Stairs!)
        _mk(9, 5, "CITADEL CORE", door_pos=0xFF, powers=[(PWR_BRIDGE, 3), (PWR_HAMMER, 4)], rows=[
            "###########",
            "#2...C...H#",
            "#.~~~.~~~.#",
            "#.~#1#.#~.#",
            "#.~#B..#~.#",
            "M.T..Z.#T.#",
            "#.~#H..#~.#",
            "#.~#####~.#",
            "#.H......H#",
            "###########",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 10: Enter Moby! (Whale Suction Interception & Cross-Beams!)
        #   W=Moby DOWN, w=Moby UP, [=Moby LEFT, ]=Moby RIGHT
        # =====================================================================

        # C10-1: WHALE WATCH
        _mk(10, 1, "WHALE WATCH", door_pos=5, powers=[(PWR_BRIDGE, 2)], rows=[
            "##W#...####",
            "#...1C....#",
            "#..B.....H#",
            "#####.#####",
            "~~~~~.~~~~~",
            "~~~~~~~~~~~",
            "#####.#####",
            "#.........#",
            "#H.......2#",
            "###########",
            "###########",
        ]),

        # C10-2: SUCTION CROSS
        _mk(10, 2, "SUCTION CROSS", door_pos=7, powers=[(PWR_HAMMER, 3)], rows=[
            "#####.#...#",
            "#1...#...2#",
            "#.B.~~~.H.#",
            "]...~~~...#",
            "#...~~~...#",
            "#.,.~~~.,.#",
            "#...~~~.B.#",
            "#...~~~...[",
            "#.H.~~~.H.#",
            "###.~~~.C##",
            "###########",
        ]),

        # C10-3: MOBY SNIPE
        _mk(10, 3, "MOBY SNIPE", door_pos=7, powers=[(PWR_BRIDGE, 3)], rows=[
            "###.~~~...#",
            "#1...~...2#",
            "#.$..~~.C.#",
            "#...~~~...#",
            "#...~~~.#.#",
            "#...~~~..[.",
            "#...~~~.#.#",
            "#.H.~~~.H.#",
            "###.~~~.###",
            "###########",
            "###########",
        ]),

        # C10-4: WHALE & GORGON
        _mk(10, 4, "WHALE & GORGON", door_pos=5, powers=[(PWR_BRIDGE, 3)], rows=[
            "###W..#####",
            "#...B1.C.H#",
            "#H........#",
            "#####.#####",
            "~~~~~.~~~~~",
            "~~~~~~~~~~~",
            "#####.#####",
            "#...2.....#",
            "#......B..#",
            "#H........M",
            "###########",
        ]),

        # C10-5: LEVIATHAN KEEP (Floor 10 Halfway Boss - Stairs!)
        _mk(10, 5, "LEVIATHAN KEEP", door_pos=0xFF, powers=[(PWR_BRIDGE, 3), (PWR_HAMMER, 4)], rows=[
            "##W#...####",
            "#..B1C...$#",
            "#H........#",
            "#####.#####",
            "~~~~~~~~~~~",
            "~~~~~Z~~~~~",
            "~~~~~#~~~~~",
            "#..K......#",
            "#H....2..H#",
            "####...B#w#",
            "###########",
        ]),
    ]
