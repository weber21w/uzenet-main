#!/usr/bin/env python3
"""
Floors 11..20 (C11-1 .. C20-5, 50 Rooms) of the 100-Room 2-Player Co-op Campaign.

  Floor 11: River Engineering (Egg-on-Egg 2-wide River Damming!)
  Floor 12: Multi-Warp Traffic Control (2..3 Warp Holes, H-smuggling, Moby portal)
  Floor 13: Burning Lava Relays (2-wide lava bridges, crumble-over-lava, caldera ring)
  Floor 14: Grass Stealth & Aggro Decoys (Grass chutes, Sand, Leeper-vs-Moby, Emerald Maze)
  Floor 15: Patrol & Charge (Tree-bounded Don Medusa H & V patrols, Rocky corridors)
  Floor 16: The Shot-Wipe Trap (Chest Sequencing: ferry/dam/warp partner BEFORE Chest!)
  Floor 17: Four-Quadrant Clockworks (True + 4-chamber crosses with currents/arrows/warps)
  Floor 18: Master Mixtures I (Moby + Egg Dam + Warps + Leeper + Open Turnstile)
  Floor 19: Master Mixtures II (Lava + Don Medusa + Active Swarm + Arrow Locks)
  Floor 20: Grand Finale — The Eggerland Summit (C20-5 LOLO & LALA FOREVER!)
"""
from __future__ import annotations
from typing import List

from coop_levels import _mk, PWR_ARROW, PWR_BRIDGE, PWR_HAMMER


def get_floors_11_20() -> List[dict]:
    return [
        # =====================================================================
        # FLOOR 11: River Engineering (Egg-on-Egg 2-Wide River Damming!)
        # =====================================================================

        # C11-1: DOUBLE DAM (Meet-in-the-Middle 2-Tile Still-Water Egg Bridge!)
        _mk(11, 1, "DOUBLE DAM", door_pos=8, powers=[], rows=[
            "TT..~~~...T",
            "T.1.~~~C.2T",
            "..H.~~~.$.#",
            "....~~~...#",
            "##..~~~...#",
            "#..K~~K...#",
            "##..~~~.H.#",
            "....~~~...#",
            "T.,.~~~..TT",
            "TT..~~~..TT",
            "TTTT~~~TTTT",
        ]),

        # C11-2: NORTH DAM (Horizontal Meet-in-the-Middle 2-Tile Still-Water Egg Bridge!)
        # 2-wide horizontal STILL WATER (5,4) & (5,5)!
        # North pushes K1 DOWN into ~(5,4) AND South pushes K2 UP into ~(5,5) -> South crosses North!
        _mk(11, 2, "NORTH DAM", door_pos=5, powers=[], rows=[
            "###.....###",
            "#2...C...$#",
            "#....H....#",
            "####.K.####",
            "~~~~~~~~~~~",
            "~~~~~~~~~~~",
            "####.K.####",
            "#.........#",
            "#H..1.....#",
            "###########",
            "###########",
        ]),

        # C11-3: BEAVER LOCK (Meet-in-the-Middle Egg Bridge + Medusa Cover + Hammer!)
        _mk(11, 3, "BEAVER LOCK", door_pos=7, powers=[(PWR_HAMMER, 3)], rows=[
            "###.###...#",
            "#1...#...2#",
            "#.B.~~~.C.#",
            "M...~~~...#",
            "#.$..~~...#",
            "##..~~~#..#",
            "#..K~~K...#",
            "#.H.~~~#..#",
            "#...~~~.H.#",
            "###.~~~.###",
            "###########",
        ]),

        # C11-4: WARP DAM (Warp Delivery + Northbound Current Rescue!)
        _mk(11, 4, "WARP DAM", door_pos=5, powers=[], rows=[
            "###.....###",
            "#1..#C...$#",
            "#.B.#....$#",
            "#.K.#.....#",
            "~~~~~i~~~~~",
            "~~~~~i~~~~~",
            "####.K.####",
            "#....0....#",
            "#H...2...H#",
            "###########",
            "###########",
        ]),

        # C11-5: HYDRO WORKS (Floor 11 Boss - Stairs! Meet-in-the-Middle Egg Bridge + Hammer!)
        _mk(11, 5, "HYDRO WORKS", door_pos=0xFF, powers=[(PWR_HAMMER, 3)], rows=[
            "#####.#####",
            "#1..#Z#..2#",
            "#H..#.#.C.#",
            "###.~~~.$.#",
            "##..~~~.B.#",
            "#..K~~K...#",
            "##..~~~...M",
            "#...~~~.H.#",
            "###.~~~.###",
            "###########",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 12: Multi-Warp Traffic Control (2..3 Warp Holes!)
        # =====================================================================

        # C12-1: DUAL PORTAL
        # Horizontal rock divider! South (Lala) seals dead-end Warp 0(8,8) with B so North's
        # double-shot Snakey warps onto Warp 1('3' at 3,7) beside South's pond ~(2,7) guarding H(1,7)!
        _mk(12, 1, "DUAL PORTAL", door_pos=5, powers=[(PWR_HAMMER, 3)], rows=[
            "###.....###",
            "#1..#C...$#",
            "#.B.#....$#",
            "#.K.#.....#",
            "#####.#####",
            "###########",
            "#####.#####",
            "#H~3.....2#",
            "#..>..#B0##",
            "###########",
            "###########",
        ]),

        # C12-2: THREE-WAY SWITCH
        # THREE Warp Holes (0, 3, 4) on East!
        # Lala MUST seal BOTH decoy Warps 0(8,7) and 3(8,9) with her TWO Framers while Lolo
        # seals K's home (3,4) -> forces K onto Warp 2('4' at 7,4) right next to pond ~(8,4) -> H(9,4)!
        _mk(12, 2, "THREE-WAY SWITCH", door_pos=7, powers=[(PWR_HAMMER, 3)], rows=[
            "#####.#...#",
            "#1...#...2#",
            "#.$..#..C.#",
            "#.B..#..###",
            "#..K.#.4~H#",
            "#.$..#..<.#",
            "#....#.####",
            "#....#.B0.#",
            "#....#....#",
            "##...#.B3##",
            "###########",
        ]),

        # C12-3: MOBY PORTAL
        # Moby [(10,5) blocks East row 5 (NO Framer on East, and Moby is behind rock walls)!
        # Lolo (West) warps Snakey K onto 0(8,5) right in Moby's beam (permanently shielding East!)
        # -> Lala crosses row 5 to grab H(8,7) -> 4 hearts unlock Hammer (@4) breaking (5,1)!
        _mk(12, 3, "MOBY PORTAL", door_pos=7, powers=[(PWR_HAMMER, 4)], rows=[
            "#####.#...#",
            "#1...#...2#",
            "#.$..#..C.#",
            "#.B..#....#",
            "#..K.#...##",
            "#....#..0.[",
            "#.$..#...##",
            "#.H..#..H.#",
            "###########",
            "###########",
            "###########",
        ]),

        # C12-4: HORIZONTAL SMUGGLE
        _mk(12, 4, "HORIZONTAL SMUGGLE", door_pos=3, powers=[(PWR_HAMMER, 3)], rows=[
            "##..#######",
            "#1..C..###.",
            "#......0~H#",
            "#.......<.#",
            "#####.#####",
            "###########",
            "#####.#####",
            "#.$......2#",
            "#.B.K.....#",
            "#.$.......#",
            "###########",
        ]),

        # C12-5: PORTAL FOUNDRY (Floor 12 Boss - Stairs!)
        _mk(12, 5, "PORTAL FOUNDRY", door_pos=0xFF, powers=[(PWR_BRIDGE, 3), (PWR_HAMMER, 4)], rows=[
            "#####.#####",
            "#1...#...2#",
            "#.$..#..C.#",
            "#.B..#..###",
            "#..K.#.0~H#",
            "#...~Z#.<.#",
            "#.$..#...##",
            "###..#..B.#",
            "###H.#.H..M",
            "###########",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 13: Burning Lava Relays (2-Wide Lava, Crumble-Over-Lava, Caldera!)
        # =====================================================================

        # C13-1: TWIN EMBER
        _mk(13, 1, "TWIN EMBER", door_pos=5, powers=[(PWR_BRIDGE, 2), (PWR_BRIDGE, 3)], rows=[
            "##M#...####",
            "#..B1..,.C#",
            "#H.......H#",
            "#####.#####",
            "LLLLLLLLLLL",
            "LLLLLLLLLLL",
            "#####.#####",
            "#H........#",
            "#....2.B..#",
            "####...#M##",
            "###########",
        ]),

        # C13-2: CRUMBLE MAGMA
        _mk(13, 2, "CRUMBLE MAGMA", door_pos=5, powers=[(PWR_BRIDGE, 3)], rows=[
            "###.....###",
            "#Hx1...C..#",
            "###L....###",
            "#####.#####",
            "LLLLL.LLLLL",
            "LLLLLLLLLLL",
            "#####.#####",
            "###L....###",
            "#Hx2...HxH#",
            "###L....###",
            "###########",
        ]),

        # C13-3: CALDERA RING
        _mk(13, 3, "CALDERA RING", door_pos=5, powers=[(PWR_BRIDGE, 3)], rows=[
            "###.....###",
            "#2...C...H#",
            "#.LLLLLLL.#",
            "#.L#1#.#L.#",
            "#.L#B..#L.#",
            "M.T..$.#T.#",
            "#.L#...#L.#",
            "#.LLLLLLL.#",
            "#H.......H#",
            "###########",
            "###########",
        ]),

        # C13-4: SCORCHED SNIPE
        _mk(13, 4, "SCORCHED SNIPE", door_pos=7, powers=[(PWR_BRIDGE, 3)], rows=[
            "###.LLL...#",
            "#1...L...2#",
            "#.$..LL#H##",
            "#...LLL.K.#",
            "#.B.LLL..C#",
            "#...LLL...#",
            "M...LLL...#",
            "#.H.LLL.H.#",
            "###.LLL.###",
            "###########",
            "###########",
        ]),

        # C13-5: MAGMA CITADEL (Floor 13 Boss - Stairs!)
        _mk(13, 5, "MAGMA CITADEL", door_pos=0xFF, powers=[(PWR_BRIDGE, 3), (PWR_BRIDGE, 4)], rows=[
            "#G##LLL####",
            "#.B1LLL..2#",
            "#H..LLL.C.#",
            "#.$..LL...#",
            "#...LLL...#",
            "#...LZL.H.#",
            "#...LLL...#",
            "#...LLL.K.#",
            "#...LLL#H##",
            "####LLLB#u#",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 14: Grass Stealth, Sand & Aggro Decoys!
        # =====================================================================

        # C14-1: GRASS CHUTE
        _mk(14, 1, "GRASS CHUTE", door_pos=5, powers=[(PWR_BRIDGE, 3)], rows=[
            "##M#...####",
            "#,.,1..,.C#",
            "#,F,.....H#",
            "#####.#####",
            "~~~~~.~~~~~",
            "~~~~~~~~~~~",
            "#####.#####",
            "#H.......H#",
            "#....2.,..#",
            "###########",
            "###########",
        ]),

        # C14-2: SAND & GAZE
        # Sand (:) slowdown corridors + Twin Vertical Medusas + Alma + Hammer (@3)!
        _mk(14, 2, "SAND & GAZE", door_pos=5, powers=[(PWR_HAMMER, 3)], rows=[
            "##M#...####",
            "#..B1::,.C#",
            "#H:::A::::#",
            "#####.#####",
            "~~~~~#~~~~~",
            "#####.#####",
            "#::::A:::.#",
            "#H:::::::H#",
            "#....2.B..#",
            "####...#M##",
            "###########",
        ]),

        # C14-3: MEADOW DECOY
        # Open Grass-fenced room! Enemies (Alma & Skull) cannot step onto Grass (,) while Lolo &
        # Lala walk freely through Grass to perform a one-way > Framer handoff shielding Medusa!
        _mk(14, 3, "MEADOW DECOY", door_pos=8, powers=[(PWR_ARROW, 2)], rows=[
            "#######.v##",
            "#H,,#,,,,,#",
            "#1,,#,,,,2#",
            "#,,B>,#,,,#",
            "#####v#,#,#",
            "#A..#..X..#",
            "M,,,,,,,,C#",
            "#.#.##.##.#",
            "#.#,,,H,,,#",
            "###########",
            "###########",
        ]),

        # C14-4: SLEEPING WHALE
        # Leeper + Moby Mixture! No Framers on North — Lolo lures Leeper F onto col 2 so Leeper
        # falls asleep right in Moby W(2,0)'s suction beam, freeing Lala to grab SW Heart!
        _mk(14, 4, "SLEEPING WHALE", door_pos=5, powers=[(PWR_BRIDGE, 3)], rows=[
            "##W#...####",
            "#...1C...H#",
            "#,F,......#",
            "#####.#####",
            "~~~~~.~~~~~",
            "~~~~~~~~~~~",
            "#####.#####",
            "#H........#",
            "#....2.,H.#",
            "###########",
            "###########",
        ]),

        # C14-5: EMERALD MAZE (Floor 14 Boss - Stairs!)
        _mk(14, 5, "EMERALD MAZE", door_pos=0xFF, powers=[(PWR_BRIDGE, 3), (PWR_HAMMER, 4)], rows=[
            "##M#.~~~###",
            "#,.1.~~~.2#",
            "#,F,.~~~CH#",
            "#,H,.~~~A.#",
            "#::::~~~::#",
            "#:::~Z#:::#",
            "#::::~~~.B#",
            "#,H,.~~~..M",
            "#,,,.~~~H.#",
            "###########",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 15: Patrol & Charge (True Patrolling Don Medusa + Rocky!)
        # =====================================================================

        # C15-1: HORIZONTAL DON
        # True 3-tile VERTICAL Tree-bounded Don Medusa patrol (5,4)..(5,6) between Trees T(5,3) & T(5,7)!
        # Lolo pushes B(4,2)->(5,2) shielding (5,1) ABOVE; Lala pushes B(6,8)->(5,8) shielding (5,9) BELOW!
        _mk(15, 1, "HORIZONTAL DON", door_pos=2, powers=[(PWR_BRIDGE, 3)], rows=[
            "##.########",
            "#1......C.#",
            "#H..B....H#",
            "##.##T#####",
            "~~.~~.~~~~~",
            "~~~~~d~~~~~",
            "~~.~~.~~~~~",
            "##.##T#####",
            "#H....B..2#",
            "#.........#",
            "###########",
        ]),

        # C15-2: TWIN PATROLS
        # TWO 3-tile horizontal Tree-bounded Don Medusa islands (T.D.T) on rows 3 and 7!
        # Mutual shielding across the vertical river -> Hammer (@4) smashes top rock (5,1)!
        _mk(15, 2, "TWIN PATROLS", door_pos=7, powers=[(PWR_HAMMER, 4)], rows=[
            "#####.#...#",
            "#1...#...2#",
            "#.B.~~~.B.#",
            "#..T.D.T..#",
            "#.H.~~~.C.#",
            "#...~~~.H.#",
            "#.B.~~~.B.#",
            "#..T.D.T..#",
            "#.H.~~~.H.#",
            "###########",
            "###########",
        ]),

        # C15-3: ROCKY CORRIDOR
        # Horizontal river + Charging Rocky R on South + Medusa M(2,0) on North + Shared Shot!
        _mk(15, 3, "ROCKY CORRIDOR", door_pos=5, powers=[(PWR_BRIDGE, 3)], rows=[
            "##M#...####",
            "#..B1..,.C#",
            "#H.....$..#",
            "#####.#####",
            "~~~~~.~~~~~",
            "~~~~~~~~~~~",
            "#####.#####",
            "#H...R...2#",
            "#......#H##",
            "#.......K.#",
            "###########",
        ]),

        # C15-4: DON & WHALE
        _mk(15, 4, "DON & WHALE", door_pos=7, powers=[(PWR_BRIDGE, 3)], rows=[
            "#W##~~~...#",
            "#.B1.~...2#",
            "#H..~~~.C.#",
            "#.B.~~~.B.#",
            "#...~~~...#",
            "#..T.D.T..#",
            "#...~~~...#",
            "#.H.~~~.H.#",
            "###########",
            "###########",
            "###########",
        ]),

        # C15-5: IRON BASTION (Floor 15 Boss - Stairs!)
        # Tree-bounded Don Medusa patrol + Rocky + Medusa + Hammer (@3) & Bridge (@4) -> Z(5,5)!
        _mk(15, 5, "IRON BASTION", door_pos=0xFF, powers=[(PWR_HAMMER, 3), (PWR_BRIDGE, 4)], rows=[
            "#####.#####",
            "#1..#Z~..2#",
            "#.$..#..C.#",
            "#.B.~~~.B.#",
            "#...~~~...#",
            "#..T.D.T..#",
            "#...~~~.R.#",
            "#.H.~~~.H.#",
            "#...~~~.H.#",
            "###########",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 16: The Shot-Wipe Trap (Chest Sequencing!)
        #   CaptureJewel() clears room.shots = 0 & explodes all enemies!
        #   Players MUST ferry/dam/warp the partner BEFORE touching open Chest C!
        # =====================================================================

        # C16-1: HOLD THE CHEST
        # Vertical river, ZERO bridge/hammer powers!
        # Lala (East) has $, H, C, Door; Lolo (West) has H & Snakey K beside eastbound lll!
        # Once hearts == 0, C opens on East — Lala MUST NOT touch C until Lolo uses the shared shot
        # to raft across lll to East, otherwise shots become 0 and Lolo is stranded forever!
        _mk(16, 1, "HOLD THE CHEST", door_pos=8, powers=[], rows=[
            "###.~~~...#",
            "#.1.~~~C.2#",
            "#.H.~~~.$.#",
            "#...~~~...#",
            "#...~~~.B.#",
            "#..Klll...#",
            "#...~~~...M",
            "#.,.~~~.H.#",
            "###.~~~.###",
            "###########",
            "###########",
        ]),

        # C16-2: SOUTHBOUND WAIT
        # Horizontal river, ZERO bridge/hammer powers!
        # North (Lala) holds $, C, Door & shields M(2,0); South (Lolo) has H & Snakey K below iii!
        # North MUST wait to grab open Chest C until South spends the shared shot to raft UP iii!
        _mk(16, 2, "SOUTHBOUND WAIT", door_pos=5, powers=[], rows=[
            "##M#...####",
            "#..B2C...$#",
            "#H........#",
            "#####.#####",
            "~~~~~i~~~~~",
            "~~~~~i~~~~~",
            "~~~~~i~~~~~",
            "#....K....#",
            "#H...1....#",
            "###########",
            "###########",
        ]),

        # C16-3: DAM BEFORE JEWEL (Meet-in-the-Middle Egg Bridge BEFORE grabbing open Chest!)
        _mk(16, 3, "DAM BEFORE JEWEL", door_pos=8, powers=[], rows=[
            "###.~~~...#",
            "#1..~~~C.2#",
            "#.B.~~~.$.#",
            "M...~~~...#",
            "##..~~~...#",
            "#..K~~K...#",
            "##..~~~.H.#",
            "#.H.~~~...#",
            "###.~~~.###",
            "###########",
            "###########",
        ]),

        # C16-4: WARP BEFORE JEWEL
        _mk(16, 4, "WARP BEFORE JEWEL", door_pos=5, powers=[], rows=[
            "####...####",
            "#1...C...H#",
            "#.B.#.....#",
            "#.K.#.....#",
            "~~~~~i~~~~~",
            "~~~~~i~~~~~",
            "~~~~~i~~~~~",
            "#....0....#",
            "#.$..2..$.#",
            "###########",
            "###########",
        ]),

        # C16-5: PATIENT CROWN (Floor 16 Boss - Stairs, ZERO Bridge/Hammer!)
        # Stairs Z(8,1) on East! Lolo MUST shield West, wait for shared shot, ferry across lll,
        # and ONLY THEN may either player capture C(8,5) to reveal Stairs Z(8,1)!
        _mk(16, 5, "PATIENT CROWN", door_pos=0xFF, powers=[], rows=[
            "###.~~~####",
            "#1..~~~#Z##",
            "#.B.~~~.2.#",
            "M...~~~.$.#",
            "#...~~~...#",
            "#..Klll.C.#",
            "#...~~~.B.#",
            "#.H.~~~...M",
            "#...~~~.H.#",
            "###########",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 17: Four-Quadrant Clockworks (True + 4-Chamber Crosses!)
        # =====================================================================

        # C17-1: FOUR CORNERS
        # True + Cross! Vertical river (col 5) & Horizontal rock wall (row 5)!
        # NW(Lolo) rides lll -> NE($, C, Door); SE(Lala) breaks rock (8,5) via Hammer (@3) -> NE!
        # Wait: make NW->NE via lll, NE->SE via v(8,5), SE->SW via jjj, SW->NW via Hammer (@4)!
        _mk(17, 1, "FOUR CORNERS", door_pos=8, powers=[(PWR_HAMMER, 4)], rows=[
            "#####~~~..#",
            "#1.H.~~~C2#",
            "#....~~~$.#",
            "#...Klll..#",
            "#####~~~..#",
            "#####~~~#.#",
            "#....~~~..#",
            "#...jjjK..#",
            "#H...#...H#",
            "###########",
            "###########",
        ]),

        # C17-2: CROSSROADS
        # + Cross of 4 Chambers linked by 4 One-Way Arrows (> / v / < / ^) + Twin Medusas!
        # Lolo starts NW, Lala starts SE -> coordinated Arrow Rotates (@2, @4) unlock clockwise cycle!
        _mk(17, 2, "CROSSROADS", door_pos=5, powers=[(PWR_ARROW, 2), (PWR_ARROW, 4)], rows=[
            "####.v.####",
            "#1..#...H.#",
            "#H..>..C..#",
            "##B.#.....#",
            "M...###v###",
            "###^###.###",
            "#.....#...M",
            "#..H..<..B#",
            "#.....#..2#",
            "###########",
            "###########",
        ]),

        # C17-3: QUADRANT WARPS
        _mk(17, 3, "QUADRANT WARPS", door_pos=9, powers=[(PWR_HAMMER, 3), (PWR_HAMMER, 4)], rows=[
            "#####.###.#",
            "#1...#...2#",
            "#.$..#..C.#",
            "#.B..#..###",
            "#..K.#.0~H#",
            "##.###.<.##",
            "#.$..#..###",
            "###..#.B..#",
            "#####.H...M",
            "###########",
            "###########",
        ]),

        # C17-4: FOUR WINDS (True 4-Quadrant Winds: lll -> v -> jjj -> Bridge + Arrow!)
        _mk(17, 4, "FOUR WINDS", door_pos=8, powers=[(PWR_BRIDGE, 4), (PWR_ARROW, 4)], rows=[
            "##W#.~~~..#",
            "#..B1~~~C2#",
            "#H..Klll$.#",
            "###..~~~..#",
            "~~~k~~~~v~~",
            "~~~k~~~~.~~",
            "#....~~~..#",
            "#...jjjK..#",
            "#H...~...H#",
            "###########",
            "###########",
        ]),

        # C17-5: CLOCKWORK KEEP (Floor 17 Boss - Stairs!)
        _mk(17, 5, "CLOCKWORK KEEP", door_pos=0xFF, powers=[(PWR_BRIDGE, 3), (PWR_ARROW, 4)], rows=[
            "#####.#####",
            "#1.H.#.C2H#",
            "#....#....#",
            "#.B.#...B.#",
            "M...#~#...M",
            "###.#Z#.#.#",
            "#...#v#...#",
            "#.H...#.H.#",
            "#....#....#",
            "###########",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 18: Master Mixtures I (Moby + Egg Dam + Warps + Leeper + Turnstile!)
        # =====================================================================

        # C18-1: WHALE DAM (Moby Suction Shielding + Meet-in-the-Middle Egg Bridge!)
        _mk(18, 1, "WHALE DAM", door_pos=8, powers=[], rows=[
            "###.~~~...#",
            "#1..~~~C.2#",
            "#H..~~~.B.#",
            "#...~~~...[",
            "##..~~~.$.#",
            "#..K~~K...#",
            "##..~~~.H.#",
            "#...~~~...#",
            "###########",
            "###########",
            "###########",
        ]),

        # C18-2: PORTAL LEEPER
        # Horizontal Split + Leeper Sleeping Shield + Warp Delivery + Hammer (@4)!
        # North (Lolo) lures Leeper F onto M(2,0)'s col 2 AND warps Snakey K into South's 0(7,7)!
        _mk(18, 2, "PORTAL LEEPER", door_pos=5, powers=[(PWR_HAMMER, 4)], rows=[
            "##M#...####",
            "#,F,1C..#.#",
            "#.$..B..#.#",
            "#.$..K..#.#",
            "#####.#####",
            "###########",
            "#####.#####",
            "#H....0~H.#",
            "#....2.<..#",
            "###########",
            "###########",
        ]),

        # C18-3: CONCENTRIC WHALE
        # Concentric Fortress + Moby W(2,0) guarding outer West + Inner Framer Shield + Bridge & Hammer!
        _mk(18, 3, "CONCENTRIC WHALE", door_pos=5, powers=[(PWR_BRIDGE, 3), (PWR_HAMMER, 4)], rows=[
            "##W#...####",
            "#...2C...H#",
            "#.~~~.~~~.#",
            "#.~#1#.#~.#",
            "#.~#B..#~.#",
            "M.T..$.#T.#",
            "#.~#H..#~.#",
            "#.~#####~.#",
            "#H..B....H#",
            "###########",
            "###########",
        ]),

        # C18-4: TURNSTILE DRAGON
        _mk(18, 4, "TURNSTILE DRAGON", door_pos=8, powers=[(PWR_ARROW, 3)], rows=[
            "#######.v##",
            "#Hx1#....2#",
            "#...#....H#",
            "#..B>.#...#",
            "#####v#.#.#",
            "#...#.....#",
            "p........C#",
            "#.#.##.##.#",
            "#.#...H...#",
            "###########",
            "###########",
        ]),

        # C18-5: TEMPEST VAULT (Floor 18 Boss - Stairs!)
        _mk(18, 5, "TEMPEST VAULT", door_pos=0xFF, powers=[(PWR_BRIDGE, 3), (PWR_HAMMER, 4)], rows=[
            "##W#...####",
            "#..B1C...$#",
            "#H........#",
            "#####.#####",
            "~~i~~~~~~~~",
            "~~i~~Z~~~~~",
            "~~i~~#~~~~~",
            "#..K.....2#",
            "#H.....B..#",
            "#.......H.M",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 19: Master Mixtures II (Lava + Don Patrol + Swarm + Locks!)
        # =====================================================================

        # C19-1: MAGMA PATROL
        _mk(19, 1, "MAGMA PATROL", door_pos=2, powers=[(PWR_BRIDGE, 3)], rows=[
            "##.########",
            "#1.$...C..#",
            "#H..B.X..H#",
            "##.##T#####",
            "LL.LL.LLLLL",
            "LLLLLdLLLLL",
            "LL.LL.LLLLL",
            "##.##T#####",
            "#H....B..2#",
            "#.......X.#",
            "###########",
        ]),

        # C19-2: OPEN GAUNTLET
        # Zero Rivers! Open Framer Handoff + Alma + Arrow Lock + Hammer Escape!
        _mk(19, 2, "OPEN GAUNTLET", door_pos=8, powers=[(PWR_ARROW, 2), (PWR_HAMMER, 3)], rows=[
            "#######.v##",
            "#1..#....2#",
            "#H.B>.#..H#",
            "#####v#v###",
            "#...#..A..#",
            "M........C#",
            "###.#.##.##",
            "#...#...H.#",
            "#####.#####",
            "###########",
            "###########",
        ]),

        # C19-3: LAVA PORTAL
        _mk(19, 3, "LAVA PORTAL", door_pos=7, powers=[(PWR_BRIDGE, 4)], rows=[
            "###.LLL...#",
            "#1...L...2#",
            "#.$..LL.C.#",
            "##B.LL..###",
            "#.K.LL.0~H#",
            "#.$..LL.<.#",
            "###.LLL#..#",
            "###.LLL.B.#",
            "##H.LLLH..[",
            "###########",
            "###########",
        ]),

        # C19-4: CRIMSON GUARD
        _mk(19, 4, "CRIMSON GUARD", door_pos=8, powers=[(PWR_ARROW, 2), (PWR_HAMMER, 4)], rows=[
            "#####.##v##",
            "#1...#...2#",
            "#.$..#..C.#",
            "#.B.~~~.B.#",
            "#...~~~.R.#",
            "#..T.D.T..#",
            "#...~~~.B.#",
            "#.H.~~~..H#",
            "#...~~~..Hq",
            "###########",
            "###########",
        ]),

        # C19-5: OBSIDIAN CROWN (Floor 19 Boss - Stairs!)
        _mk(19, 5, "OBSIDIAN CROWN", door_pos=0xFF, powers=[(PWR_BRIDGE, 4), (PWR_HAMMER, 4)], rows=[
            "###########",
            "#2...C...H#",
            "#.LLL.LLL.#",
            "#.L#1###L.#",
            "#.L#B..#L.#",
            "M.T..Z.#T.#",
            "#.L#H.A#L.#",
            "#.LLLLLLL.#",
            "#.H......H#",
            "###########",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 20: Grand Finale — The Eggerland Summit!
        # =====================================================================

        # C20-1: SKY BRIDGE
        _mk(20, 1, "SKY BRIDGE", door_pos=5, powers=[(PWR_BRIDGE, 2), (PWR_BRIDGE, 3), (PWR_ARROW, 4)], rows=[
            "##W#.v.####",
            "#..B1..,.C#",
            "#H...H....#",
            "#####.#####",
            "~~~~~~~~~~~",
            "~~~~~.T.D.T",
            "~~~~~~~~~~~",
            "#####.#####",
            "#H...B....#",
            "#....2...H#",
            "###########",
        ]),

        # C20-2: ARCHIVE OF WARPS
        _mk(20, 2, "ARCHIVE OF WARPS", door_pos=8, powers=[(PWR_HAMMER, 4)], rows=[
            "#####.#...#",
            "#1...#...2#",
            "#.$..#..C.#",
            "#.B..#..###",
            "#.BK.#.3~H#",
            "M....#..<.#",
            "#.$..#..###",
            "#....#.B..#",
            "#....#.B0.M",
            "##...#..H##",
            "###########",
        ]),

        # C20-3: LEVIATHAN DAM (Twin Opposing Mobys + Horizontal Meet-in-the-Middle Egg Bridge!)
        # W(2,0) pulls DOWN col 2 trapping Lolo's H(1,7); w(8,10) pulls UP col 8 trapping Lala's $(9,1)!
        # Lala shields W(2,0) -> Lolo shields w(8,10) -> Lala grabs $ -> BOTH build 2-Egg Bridge at (5,4..5)!
        _mk(20, 3, "LEVIATHAN DAM", door_pos=5, powers=[], rows=[
            "##W#...####",
            "#..B2C...$#",
            "#H.......H#",
            "####.K.####",
            "~~~~~~~~~~~",
            "~~~~~~~~~~~",
            "####.K.####",
            "#H...1.#..#",
            "#......B..#",
            "########.##",
            "########w##",
        ]),

        # C20-4: TWIN CITADEL
        _mk(20, 4, "TWIN CITADEL", door_pos=8, powers=[(PWR_BRIDGE, 3), (PWR_ARROW, 4), (PWR_HAMMER, 4)], rows=[
            "##W#.L.#v##",
            "#,F,1L..C2#",
            "#H...L...H#",
            "####.L.####",
            "LLLL.L.~~~~",
            "####.#.####",
            "#....~.B..#",
            "#....~....M",
            "#.H..~..H.#",
            "###########",
            "###########",
        ]),

        # C20-5: LOLO & LALA FOREVER (100th Room Grand Finale — Mandatory 3-Layer Royal Gate!)
        _mk(20, 5, "LOLO & LALA FOREVER", door_pos=0xFF, powers=[(PWR_BRIDGE, 3), (PWR_ARROW, 4), (PWR_HAMMER, 5)], rows=[
            "##W#...####",
            "#..B1..C.H#",
            "#H..#~###.#",
            "#.~#2^.#~.#",
            "#.~#B#.#~.#",
            "M.T..Z.#T.#",
            "#.~#H..#~.#",
            "#.~#####~.#",
            "#H.......H#",
            "#####..B..#",
            "########u##",
        ]),
    ]
