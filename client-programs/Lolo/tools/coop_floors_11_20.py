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

        # C11-4: WARP DAM (REMIXED: Polarity Switch Reversible Current + Warp Delivery!)
        # River starts pointing DOWN (kk)! South flips *(7,8) to reverse kk->ii so South rides K(5,6) North!
        _mk(11, 4, "WARP DAM", door_pos=5, powers=[], rows=[
            "###.....###",
            "#1..#C...$#",
            "#.B.#....$#",
            "#.K.#.....#",
            "~~~~~k~~~~~",
            "~~~~~k~~~~~",
            "####.K.####",
            "#....0....#",
            "#H...2.*H.#",
            "###########",
            "###########",
        ]),

        # C11-5: HYDRO WORKS (Floor 11 Boss - Stairs! 2-Egg Dam + Pressure Plate & Iron Gate Vault!)
        # Meet-in-the-middle 2-Egg Dam at (4..5,5)! Push B(8,4) onto Plate O(7,7) (after shielding/exploding M)
        # to permanently hold Gate +(6,1) open so BOTH walk into Stairs Z(5,1)!
        _mk(11, 5, "HYDRO WORKS", door_pos=0xFF, powers=[], rows=[
            "#####.#####",
            "#1..#Z+..2#",
            "#H..###.C.#",
            "###.~~~.$.#",
            "##..~~~.B.#",
            "#..K~~K...#",
            "##..~~~...M",
            "#...~~~OH.#",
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

        # C12-4: HORIZONTAL SMUGGLE (REMIXED: Warp Delivery + Ice-Egg Slide into Pond!)
        # South warps Snakey K onto 0(5,2); North eggs & slides it across Ice II(6..7,2) into ~(8,2) -> H(9,2)!
        _mk(12, 4, "HORIZONTAL SMUGGLE", door_pos=3, powers=[(PWR_HAMMER, 3)], rows=[
            "##..#######",
            "#1..C..###.",
            "#....0II~H#",
            "#.......<.#",
            "#####.#####",
            "###########",
            "#####.#####",
            "#.$......2#",
            "#.B.K.....#",
            "#.$.......#",
            "###########",
        ]),

        # C12-5: PORTAL FOUNDRY (Floor 12 Boss - Stairs! Warp Delivery + Plate/Gate Hold + Bridge & Hammer!)
        # Lolo holds Plate O(3,7) opening East Gate +(8,6) so Lala reaches B(8,7) & H(7,8), AND warps K to 0(7,4)!
        _mk(12, 5, "PORTAL FOUNDRY", door_pos=0xFF, powers=[(PWR_BRIDGE, 3), (PWR_HAMMER, 4)], rows=[
            "#####.#####",
            "#1...#...2#",
            "#.$..#..C.#",
            "#.B..#..###",
            "#..K.#.0~H#",
            "#...~Z#.<.#",
            "#.$..#..+##",
            "###O.#..B.#",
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

        # C13-4: SCORCHED SNIPE (REMIXED: Lava Snipe + Pressure Plate & Iron Gate Vault!)
        # Lolo holds Plate O(2,7) (shielded from M by B!) opening Gate +(8,6) so Lala grabs H(8,7)!
        _mk(13, 4, "SCORCHED SNIPE", door_pos=7, powers=[(PWR_BRIDGE, 3)], rows=[
            "###.LLL...#",
            "#1...L...2#",
            "#.$..LL#H##",
            "#...LLL.K.#",
            "#.B.LLL..C#",
            "#...LLL...#",
            "M...LLL#+#.",
            "#.HOLLL#H.#",
            "###.LLL.###",
            "###########",
            "###########",
        ]),

        # C13-5: MAGMA CITADEL (Floor 13 Boss - Stairs! Lava + Polarity Switch Rescue + Twin Bridges!)
        # Lala drops down v(8,4) into SE lava vault for H(8,5) & H(8,8); Lolo flips *(1,6) -> ^(8,4) rescues Lala!
        _mk(13, 5, "MAGMA CITADEL", door_pos=0xFF, powers=[(PWR_BRIDGE, 3), (PWR_BRIDGE, 4)], rows=[
            "#G##LLL####",
            "#.B1LLL..2#",
            "#H..LLL.C.#",
            "#.$..LL...#",
            "#...LLL#v##",
            "#...LZL.H.#",
            "#*..LLL...#",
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

        # C14-4: SLEEPING WHALE (REMIXED: Leeper Sleeps on Plate O(2,2) INSIDE Moby's Suction Beam!)
        # Plate O(2,2) is LETHAL from W(2,0)! Lolo lures Leeper F asleep onto O(2,2), simultaneously
        # shielding Moby W(2,0) AND holding Iron Gate +(5,6) permanently open!
        _mk(14, 4, "SLEEPING WHALE", door_pos=5, powers=[(PWR_BRIDGE, 3)], rows=[
            "##W#...####",
            "#...1C...H#",
            "#,O,F.....#",
            "#####.#####",
            "~~~~~.~~~~~",
            "~~~~~~~~~~~",
            "#####+#####",
            "#H........#",
            "#....2.,H.#",
            "###########",
            "###########",
        ]),

        # C14-5: EMERALD MAZE (Floor 14 Boss - Stairs! Leeper Sleeps on Medusa-Beam Plate -> Gate +(6,5)!)
        _mk(14, 5, "EMERALD MAZE", door_pos=0xFF, powers=[(PWR_BRIDGE, 3)], rows=[
            "##M#.~~~###",
            "#,.1.~~~.2#",
            "#,O,F~~~CH#",
            "#,H,.~~~A.#",
            "#::::~~~::#",
            "#:::~Z+:::#",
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

        # C15-4: DON & WHALE (REMIXED: Don Patrol + Moby + Polarity Switch Rescue!)
        # Lala pushes B(8,3) to (8,5) shielding Don, drops down v(9,6) for H(8,7); Lolo flips *(1,7) -> ^(9,6) rescues Lala!
        _mk(15, 4, "DON & WHALE", door_pos=7, powers=[(PWR_BRIDGE, 3)], rows=[
            "#W##~~~...#",
            "#.B1.~...2#",
            "#H..~~~.C.#",
            "#.B.~~~.B.#",
            "#...~~~...#",
            "#..T.D.T..#",
            "#...~~~##v#",
            "#*H.~~~.H.#",
            "###########",
            "###########",
            "###########",
        ]),

        # C15-5: IRON BASTION (Floor 15 Boss - Stairs! Don Patrol + Rocky + Plate/Gate Vault + Bridge!)
        # Gate +(4,1) replaces Hammer! Push B(8,3) onto Plate O(7,2) after C explodes Don/Rocky -> +(4,1) opens!
        _mk(15, 5, "IRON BASTION", door_pos=0xFF, powers=[(PWR_BRIDGE, 4)], rows=[
            "#####.#####",
            "#1..+Z~..2#",
            "#.$..#.OC.#",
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

        # C16-2: SOUTHBOUND WAIT (REMIXED: Polarity Switch Reverses kkk->iii BEFORE Chest Shot-Wipe!)
        # River starts pointing DOWN (kkk)! North must flip *(9,2) AND wait to touch C(5,1) until South rafts UP iii!
        _mk(16, 2, "SOUTHBOUND WAIT", door_pos=5, powers=[], rows=[
            "##M#...####",
            "#..B2C...$#",
            "#H.......*#",
            "#####.#####",
            "~~~~~k~~~~~",
            "~~~~~k~~~~~",
            "~~~~~k~~~~~",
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

        # C16-5: PATIENT CROWN (Floor 16 Boss - Stairs, ZERO Powers! Polarity Switch Rescue + Shot-Wipe Trap!)
        # Lala grabs $, drops down v(8,6) for H(8,7) (trapped!). Lolo flips *(2,6) -> BOTH rescues Lala (v->^)
        # AND flips jjj->lll! Lala MUST NOT touch open C(8,5) until Lolo rafts East across lll!
        _mk(16, 5, "PATIENT CROWN", door_pos=0xFF, powers=[], rows=[
            "###.~~~####",
            "#1..~~~#Z##",
            "#.B.~~~.2.#",
            "M...~~~.$.#",
            "##..~~~#..#",
            "##.Kjjj.C.#",
            "##*.~~~#v##",
            "##H.~~~#H##",
            "###########",
            "###########",
            "###########",
        ]),

        # =====================================================================
        # FLOOR 17: Four-Quadrant Clockworks (True + 4-Chamber Crosses!)
        # =====================================================================

        # C17-1: FOUR CORNERS (REMIXED: 4-Quadrant Partner-Egg Clockwork!)
        # ZERO Snakeys in NW! Lolo shoots Lala -> ferries Lala-Egg across lll(5..7,3) -> NE -> SE ->
        # Lala rides K(7,7) across jjj(4..6,7) -> SW -> climbs ^(2,4) -> Bridge @ 4 spans ~(6,1) -> NE!
        _mk(17, 1, "FOUR CORNERS", door_pos=8, powers=[(PWR_BRIDGE, 4)], rows=[
            "#####~~~..#",
            "#1.H..~.C.#",
            "#2$..~~~..#",
            "#....lll..#",
            "##^##~~~..#",
            "##.##~~~#.#",
            "#....~~~..#",
            "#...jjjK..#",
            "#H...#...H#",
            "###########",
            "###########",
        ]),

        # C17-2: CROSSROADS (REMIXED: Zero Powers — 4-Quadrant Plate/Gate + Polarity Switch Clockwork!)
        # Lala shields M(10,6), flips *(8,8) (v(7,4)->^(7,4), v(5,0)->^(5,0)), climbs to NE and holds Plate O(8,2)
        # opening Gate +(3,5) so Lolo enters SW for H(3,7) -> BOTH meet at C(7,2) & Door (5,0)!
        _mk(17, 2, "CROSSROADS", door_pos=5, powers=[], rows=[
            "####.v.####",
            "#1..#...H.#",
            "#H..>..CO.#",
            "##B.#.....#",
            "M...###v###",
            "###+###.###",
            "#.....#...M",
            "#..H..+..B#",
            "#.....#.*2#",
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

        # C17-4: FOUR WINDS (REMIXED: Polarity Four Winds — Switch Flips All 4 Currents & Arrows!)
        _mk(17, 4, "FOUR WINDS", door_pos=8, powers=[(PWR_BRIDGE, 4)], rows=[
            "##W#.~~~..#",
            "#..B1~~~C2#",
            "#H..Klll$.#",
            "###..~~~..#",
            "~~~k~~~~v~~",
            "~~~k~~~~.~~",
            "#....~~~..#",
            "#...jjjK..#",
            "#H...~..*H#",
            "###########",
            "###########",
        ]),

        # C17-5: CLOCKWORK KEEP (Floor 17 Boss - Stairs! Dual Plates & Central Portcullis Gate!)
        _mk(17, 5, "CLOCKWORK KEEP", door_pos=0xFF, powers=[(PWR_BRIDGE, 3)], rows=[
            "#####.#####",
            "#1.H.#.C2H#",
            "#....#....#",
            "#.B.#...B.#",
            "M...#~#...M",
            "###.#Z#.#.#",
            "#...#+#...#",
            "#.H...#.H.#",
            "#..O.#.O..#",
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

        # C18-2: PORTAL LEEPER (REMIXED: Leeper Sleeps on Medusa-Beam Plate O(2,2) -> South Gate +(3,7) + Warp!)
        # Leeper F sleeps on O(2,2) shielding M(2,0) AND opening South Gate +(3,7) for H(1,7); North warps K -> South 0(6,7)!
        _mk(18, 2, "PORTAL LEEPER", door_pos=5, powers=[(PWR_HAMMER, 4)], rows=[
            "##M#...####",
            "#,F,1C..#.#",
            "#.O$.B..#.#",
            "#.$..K..#.#",
            "#####.#####",
            "###########",
            "#####.#####",
            "#H.+..0~H.#",
            "###.#2.<..#",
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

        # C18-4: TURNSTILE DRAGON (REMIXED: Polarity Switch Replaces Arrow Power!)
        _mk(18, 4, "TURNSTILE DRAGON", door_pos=8, powers=[], rows=[
            "#######.v##",
            "#Hx1#....2#",
            "#...#...*H#",
            "#..B>.#...#",
            "#####v#.#.#",
            "#...#.....#",
            "p........C#",
            "#.#.##.##.#",
            "#.#...H...#",
            "###########",
            "###########",
        ]),

        # C18-5: TEMPEST VAULT (Floor 18 Boss - Stairs! Moby + River Ferry + Framer Plate/Gate Vault!)
        # Gate +(5,6) replaces Hammer! Push B(8,8)->(8,9) shielding H(7,9) from M(10,9); after C explodes M,
        # push B(8,9) LEFT onto Plate O(6,9) -> opens +(5,6) permanently into Stairs Z(5,5)!
        _mk(18, 5, "TEMPEST VAULT", door_pos=0xFF, powers=[(PWR_BRIDGE, 3)], rows=[
            "##W#...####",
            "#..B1C...$#",
            "#H........#",
            "#####.#####",
            "~~i~~~~~~~~",
            "~~i~~Z~~~~~",
            "~~i~~+~~~~~",
            "#..K.....2#",
            "#H......B.#",
            "#.....OH..M",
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

        # C19-2: OPEN GAUNTLET (REMIXED: Zero Powers — Polarity Switch + Plate/Gate!)
        _mk(19, 2, "OPEN GAUNTLET", door_pos=8, powers=[], rows=[
            "#######.v##",
            "#1..#...*2#",
            "#H.B>.#..H#",
            "#####v#v###",
            "#...#..A..#",
            "M........C#",
            "###+#.##.##",
            "#...#..OH.#",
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

        # C19-4: CRIMSON GUARD (REMIXED: Don Patrol + Rocky + Polarity Switch + Plate/Gate Vault!)
        _mk(19, 4, "CRIMSON GUARD", door_pos=8, powers=[], rows=[
            "#####.##v##",
            "#1...+..*2#",
            "#.$..#..C.#",
            "#.B.~~~.B.#",
            "#...~~~R..#",
            "#..T.D.T..#",
            "#.O.~~~...#",
            "#H..~~~..H#",
            "####~~~..Hq",
            "###########",
            "###########",
        ]),

        # C19-5: OBSIDIAN CROWN (Floor 19 Boss - Stairs! Caldera + Inner Framer Plate/Gate + Bridge!)
        _mk(19, 5, "OBSIDIAN CROWN", door_pos=0xFF, powers=[(PWR_BRIDGE, 4)], rows=[
            "###########",
            "#2...C...H#",
            "#.LLL.LLL.#",
            "#.L#1#+#L.#",
            "#.L#B.O#L.#",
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

        # C20-1: SKY BRIDGE (REMIXED: Moby + Patrolling Don + Polarity Switch!)
        _mk(20, 1, "SKY BRIDGE", door_pos=5, powers=[(PWR_BRIDGE, 2), (PWR_BRIDGE, 3)], rows=[
            "##W#.v.####",
            "#..B1..,.C#",
            "#H...H....#",
            "#####.#####",
            "~~~~~~~~~~~",
            "~~~~~.T.D.T",
            "~~~~~~~~~~~",
            "#####.#####",
            "#H...B....#",
            "#....2..*H#",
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

        # C20-4: TWIN CITADEL (REMIXED: Leeper Sleeps on Moby-Beam Plate + Lava + Polarity Switch!)
        # Leeper F sleeps on O(2,2) inside W(2,0)'s beam -> shields W AND opens Gate +(5,5)!
        # Switch *(7,8) flips v(8,0)->^(8,0); Bridge @ 3 spans Lava/Water!
        _mk(20, 4, "TWIN CITADEL", door_pos=8, powers=[(PWR_BRIDGE, 3)], rows=[
            "##W#.L.#v##",
            "#,F,1L..C2#",
            "#HO..L...H#",
            "####.L.####",
            "LLLL.L.~~~~",
            "####.+.####",
            "#....~.B..#",
            "#....~....M",
            "#.H..~.*H.#",
            "###########",
            "###########",
        ]),

        # C20-5: LOLO & LALA FOREVER (100th Room GRAND FINALE — Ice + Plate/Gate + Switch + Bridge + Moby + Medusa + Gol!)
        # Mandatory 3-Layer Royal Gate to Z(5,5):
        #   1) Lolo glides Ice I(3..7,8), flips *(8,8) turning ^(5,3)->v(5,3), pushes B(7,9) onto O(5,9) opening Gate +(6,4)!
        #   2) Lala passes open +(6,4) to grab inner 5th heart H(4,6) -> unlocks PWR_BRIDGE @ 5 & opens C(7,1)!
        #   3) Lolo grabs C(7,1), bridges ~(5,2), enters v(5,3)->open +(6,4)->Z(5,5) to meet Lala!
        _mk(20, 5, "LOLO & LALA FOREVER", door_pos=0xFF, powers=[(PWR_BRIDGE, 5)], rows=[
            "##W#...####",
            "#..B1..C.H#",
            "#H..#~###.#",
            "#.~#2^.#~.#",
            "#.~#B#+#~.#",
            "M.T..Z.#T.#",
            "#.~#H..#~.#",
            "#.~#####~.#",
            "#H.IIIII*H#",
            "#####O.B..#",
            "########u##",
        ]),
    ]
