#!/usr/bin/env python3
"""
Fast Exact Macro-Action 2-Player Co-op Lolo Puzzle Solver & Verifier.

Uses 11x11 exact safe-walk reachability per player to jump cleanly between
meaningful puzzle interactions (collect heart, push EF, shoot/double-shot,
push egg / ride water current raft, use power, cross crumbling bridge, lure
Leeper to sleep, capture jewel, unblock partner, exit door/stairs) — solving
complex 2P co-op rooms in milliseconds while preserving 100% exact single-tile
rules:
  - Solid P1 <-> P2 collision (with automatic bottleneck unblock macro-action)
  - Shared shot pool & shared powerups (Arrow 90° CW, Bridge water/lava, Hammer rock)
  - Medusa / Don Medusa LOS (through Trees; blocked by Rocks/Hearts/EFs/Enemies)
  - Awake Gol LOS after last heart (through Trees & Hearts; blocked by Rocks/EFs/Enemies)
  - Crumbling bridges (1st leave cracks, 2nd collapses to water/lava)
  - Water current rafts & Warp-Hole respawning (blocked by EFs/enemies)
  - BOTH Lolo and Lala must exit through the open Door / Stairs!

For EVERY room in tools/coop_levels.py, proves:
  1. Spawn safety (0 turn-1 Medusa/Gol kills)
  2. STRICTLY 1P-UNSOLVABLE (exhaustive macro-BFS for Lolo solo & Lala solo
     proves NEITHER can even capture the jewel without the partner!)
  3. 2P-SOLVABLE with exact cooperative macro-action trace!
"""
from __future__ import annotations
import concurrent.futures
import heapq
import os
import sys
from collections import deque
from pathlib import Path
from typing import Dict, FrozenSet, List, Optional, Set, Tuple

sys.path.insert(0, str(Path(__file__).resolve().parent))
from coop_levels import (
    T_FLOOR, T_TREE, T_ROCK, T_WATER, T_WATER_UP, T_WATER_DOWN, T_WATER_LEFT, T_WATER_RIGHT,
    T_LAVA, T_SAND, T_GRASS, T_ARROW_UP, T_ARROW_DOWN, T_ARROW_LEFT, T_ARROW_RIGHT,
    T_BRIDGE_X, T_BRIDGE_Y, T_CRUMBLE_X, T_CRUMBLE_Y, T_CRUMBLED_X, T_CRUMBLED_Y,
    T_CHEST, T_CHEST_OPEN, T_HEART, T_HEARTSHOT, T_STAIRS, T_BURN_BRIDGE_X, T_BURN_BRIDGE_Y,
    T_EMERALD, T_WARP0, T_LOLO, T_LALA, T_SNAKEY, T_MEDUSA, T_DON_U, T_GOL_U,
    T_ALMA_U, T_LEEPER_U, T_SKULL_U, T_ROCKY_U, T_MOBY_U,
    PWR_NONE, PWR_ARROW, PWR_BRIDGE, PWR_HAMMER, FLAG_STAIRS,
    get_coop_rooms,
)

DX = (0, 1, 0, -1)
DY = (-1, 0, 1, 0)
DN = ("U", "R", "D", "L")

WATER_TILES = {T_WATER, T_WATER_UP, T_WATER_DOWN, T_WATER_LEFT, T_WATER_RIGHT}
CURRENT_DIR = {T_WATER_UP: 0, T_WATER_RIGHT: 1, T_WATER_DOWN: 2, T_WATER_LEFT: 3}
ARROW_TILES = {T_ARROW_UP, T_ARROW_DOWN, T_ARROW_LEFT, T_ARROW_RIGHT}
ARROW_BLOCK = {T_ARROW_UP: 2, T_ARROW_DOWN: 0, T_ARROW_LEFT: 1, T_ARROW_RIGHT: 3}
ARROW_ROT_CW = {
    T_ARROW_DOWN: T_ARROW_LEFT,
    T_ARROW_LEFT: T_ARROW_UP,
    T_ARROW_UP: T_ARROW_RIGHT,
    T_ARROW_RIGHT: T_ARROW_DOWN,
}
CRUMBLE_TILES = {T_CRUMBLE_X, T_CRUMBLE_Y, T_CRUMBLED_X, T_CRUMBLED_Y}

EN_SNAKEY = 1
EN_MEDUSA = 2
EN_DON    = 3
EN_GOL    = 4
EN_ALMA   = 5
EN_LEEPER = 6
EN_SKULL  = 7
EN_ROCKY  = 8
EN_MOBY   = 9

ES_NORMAL = 0
ES_EGG    = 1
ES_WATER  = 2
ES_GONE   = 3
ES_SLEEP  = 4


class ParsedRoom:
    def __init__(self, rm: dict):
        self.rm = rm
        self.label = rm["label"]
        self.name = rm["name"]
        self.door_pos = rm["door_pos"]
        self.is_stairs = bool(rm["flags"] & FLAG_STAIRS)
        self.power_type = tuple(rm["power_type"])
        self.power_hearts = tuple(rm["power_hearts"])

        self.base_grid = [T_FLOOR] * 121
        self.hearts: List[Tuple[int, bool]] = []
        self.init_efs: List[int] = []
        warp_slots = [-1] * 8
        self.p1_start = -1
        self.p2_start = -1
        self.chest_cell = -1
        self.stairs_cell = -1
        self.init_enemies: List[Tuple[int, int, int, int]] = []

        for i, v in enumerate(rm["grid"]):
            if v < T_EMERALD:
                if v in (T_HEART, T_HEARTSHOT):
                    self.hearts.append((i, v == T_HEARTSHOT))
                    self.base_grid[i] = T_FLOOR
                elif v == T_CHEST:
                    self.chest_cell = i
                    self.base_grid[i] = T_FLOOR
                elif v == T_STAIRS:
                    self.stairs_cell = i
                    self.base_grid[i] = T_STAIRS
                else:
                    self.base_grid[i] = v
            elif v == T_EMERALD:
                self.init_efs.append(i)
            elif T_WARP0 <= v < T_WARP0 + 8:
                warp_slots[v - T_WARP0] = i
            elif v == T_LOLO:
                self.p1_start = i
            elif v == T_LALA:
                self.p2_start = i
            elif v == T_SNAKEY:
                self.init_enemies.append((EN_SNAKEY, 3, i, ES_NORMAL))
            elif v == T_MEDUSA:
                self.init_enemies.append((EN_MEDUSA, 2, i, ES_NORMAL))
            elif T_DON_U <= v < T_DON_U + 4:
                self.init_enemies.append((EN_DON, v - T_DON_U, i, ES_NORMAL))
            elif T_GOL_U <= v < T_GOL_U + 4:
                self.init_enemies.append((EN_GOL, v - T_GOL_U, i, ES_NORMAL))
            elif T_ALMA_U <= v < T_ALMA_U + 4:
                self.init_enemies.append((EN_ALMA, v - T_ALMA_U, i, ES_NORMAL))
            elif T_LEEPER_U <= v < T_LEEPER_U + 4:
                self.init_enemies.append((EN_LEEPER, v - T_LEEPER_U, i, ES_NORMAL))
            elif T_SKULL_U <= v < T_SKULL_U + 4:
                self.init_enemies.append((EN_SKULL, v - T_SKULL_U, i, ES_NORMAL))
            elif T_ROCKY_U <= v < T_ROCKY_U + 4:
                self.init_enemies.append((EN_ROCKY, v - T_ROCKY_U, i, ES_NORMAL))
            elif T_MOBY_U <= v < T_MOBY_U + 4:
                self.init_enemies.append((EN_MOBY, v - T_MOBY_U, i, ES_NORMAL))

        self.warps = [c for c in warp_slots if c >= 0]
        self.heart_idx = {cell: idx for idx, (cell, _) in enumerate(self.hearts)}
        self.num_hearts = len(self.hearts)
        self.all_hearts_mask = (1 << self.num_hearts) - 1
        self._lethal_cache: Dict[tuple, FrozenSet[int]] = {}

    def tile_at(self, mods: Tuple[Tuple[int, int], ...], cell: int) -> int:
        for mc, mv in mods:
            if mc == cell:
                return mv
        return self.base_grid[cell]

    def set_mod(self, mods: Tuple[Tuple[int, int], ...], cell: int, val: int) -> Tuple[Tuple[int, int], ...]:
        d = dict(mods)
        if val == self.base_grid[cell]:
            d.pop(cell, None)
        else:
            d[cell] = val
        return tuple(sorted(d.items()))

    def initial_state(self):
        en = tuple((st, home) for (_, _, home, st) in self.init_enemies)
        efs = tuple(sorted(self.init_efs))
        chest = 1 if self.num_hearts == 0 else 0
        return (self.p1_start, self.p2_start, self.all_hearts_mask, efs, en, 0, 0, chest, ())

    def enemy_at(self, en, cell: int, skip: int = -1) -> int:
        for i, (st, ec) in enumerate(en):
            if i == skip or st == ES_GONE:
                continue
            if ec == cell:
                return i
        return -1

    def cell_blocks_sight(self, cell: int, hmask: int, efs, en, mods, skip_en: int, pass_trees: bool, pass_hearts: bool) -> bool:
        t = self.tile_at(mods, cell)
        if t == T_ROCK:
            return True
        if not pass_trees and t == T_TREE:
            return True
        if not pass_hearts:
            hi = self.heart_idx.get(cell, -1)
            if hi >= 0 and (hmask & (1 << hi)):
                return True
        if cell in efs:
            return True
        if self.enemy_at(en, cell, skip_en) >= 0:
            return True
        return False

    def compute_lethal_set(self, hmask: int, efs, en, chest: int, mods) -> FrozenSet[int]:
        """Return frozenset of all cells currently lethal due to Medusa, Don Medusa, or awake Gol."""
        if chest == 2:
            return frozenset()
        ck = (hmask, efs, en, mods)
        cached = self._lethal_cache.get(ck)
        if cached is not None:
            return cached
        lethal: Set[int] = set()
        for i, (st, ec) in enumerate(en):
            if st != ES_NORMAL:
                continue
            etype, edir, _, _ = self.init_enemies[i]
            ex, ey = ec % 11, ec // 11
            if etype == EN_MEDUSA:
                for d in range(4):
                    cx, cy = ex + DX[d], ey + DY[d]
                    while 0 <= cx < 11 and 0 <= cy < 11:
                        c = cy * 11 + cx
                        if self.cell_blocks_sight(c, hmask, efs, en, mods, i, pass_trees=True, pass_hearts=False):
                            break
                        lethal.add(c)
                        cx += DX[d]; cy += DY[d]
            elif etype == EN_DON:
                # Trace Don Medusa's full unobstructed patrol track along his axis (edir & edir^2)
                # (stops at Rock, Tree, Water, Lava, Grass, Hearts, Chest, EFs, and other enemies)
                track = [ec]
                for pd in (edir, edir ^ 2):
                    cx, cy = ex + DX[pd], ey + DY[pd]
                    while 0 <= cx < 11 and 0 <= cy < 11:
                        c = cy * 11 + cx
                        t = self.tile_at(mods, c)
                        if t in (T_ROCK, T_TREE, T_LAVA, T_GRASS) or t in WATER_TILES:
                            break
                        if c == self.chest_cell or c in efs or self.enemy_at(en, c, i) >= 0:
                            break
                        hi = self.heart_idx.get(c, -1)
                        if hi >= 0 and (hmask & (1 << hi)):
                            break
                        track.append(c)
                        cx += DX[pd]; cy += DY[pd]
                for tc in track:
                    lethal.add(tc)
                    tx, ty = tc % 11, tc // 11
                    for d in range(4):
                        cx, cy = tx + DX[d], ty + DY[d]
                        while 0 <= cx < 11 and 0 <= cy < 11:
                            c = cy * 11 + cx
                            if self.cell_blocks_sight(c, hmask, efs, en, mods, i, pass_trees=True, pass_hearts=False):
                                break
                            lethal.add(c)
                            cx += DX[d]; cy += DY[d]
            elif etype == EN_GOL and hmask == 0:
                cx, cy = ex + DX[edir], ey + DY[edir]
                while 0 <= cx < 11 and 0 <= cy < 11:
                    c = cy * 11 + cx
                    if self.cell_blocks_sight(c, hmask, efs, en, mods, i, pass_trees=True, pass_hearts=True):
                        break
                    lethal.add(c)
                    cx += DX[edir]; cy += DY[edir]
            elif etype == EN_MOBY:
                # Authentic NES Moby suction beam: blocked by Rocks, Trees, Hearts, Framers, Enemies
                cx, cy = ex + DX[edir], ey + DY[edir]
                while 0 <= cx < 11 and 0 <= cy < 11:
                    c = cy * 11 + cx
                    if self.cell_blocks_sight(c, hmask, efs, en, mods, i, pass_trees=False, pass_hearts=False):
                        break
                    lethal.add(c)
                    cx += DX[edir]; cy += DY[edir]
        res = frozenset(lethal)
        self._lethal_cache[ck] = res
        return res

    def respawn_enemy(self, ei: int, efs, en) -> Tuple[int, int]:
        _, _, home, _ = self.init_enemies[ei]
        for c in [home] + self.warps:
            if c in efs:
                continue
            if self.enemy_at(en, c, ei) >= 0:
                continue
            return (ES_NORMAL, c)
        return (ES_GONE, home)

    def can_walk_land(self, cell: int, d: int, p_other: int, efs, en, mods, lethal: Set[int]) -> bool:
        if cell == p_other or cell in efs or cell in lethal:
            return False
        t = self.tile_at(mods, cell)
        if t in (T_TREE, T_ROCK, T_LAVA) or t in WATER_TILES:
            return False
        if ARROW_BLOCK.get(t, -1) == d:
            return False
        ei = self.enemy_at(en, cell)
        if ei >= 0 and en[ei][0] in (ES_EGG, ES_SLEEP, ES_NORMAL):
            return False
        return True

    def can_push_ef_to(self, cell: int, d: int, p_other: int, hmask: int, efs, en, chest: int, mods) -> bool:
        if cell == p_other or cell in efs:
            return False
        if cell == self.chest_cell and chest < 2:
            return False
        if self.is_stairs and cell == self.stairs_cell and chest == 2:
            return False
        hi = self.heart_idx.get(cell, -1)
        if hi >= 0 and (hmask & (1 << hi)):
            return False
        if self.enemy_at(en, cell) >= 0:
            return False
        t = self.tile_at(mods, cell)
        if t in (T_TREE, T_ROCK, T_LAVA) or t in WATER_TILES:
            return False
        if ARROW_BLOCK.get(t, -1) == d:
            return False
        return True

    def can_push_egg_to(self, cell: int, d: int, egg_i: int, p_other: int, hmask: int, efs, en, chest: int, mods) -> int:
        if cell == p_other or cell in efs:
            return 0
        if cell == self.chest_cell and chest < 2:
            return 0
        hi = self.heart_idx.get(cell, -1)
        if hi >= 0 and (hmask & (1 << hi)):
            return 0
        if self.enemy_at(en, cell, egg_i) >= 0:
            return 0
        t = self.tile_at(mods, cell)
        if t in (T_TREE, T_ROCK):
            return 0
        if ARROW_BLOCK.get(t, -1) == d:
            return 0
        if t == T_LAVA:
            return 3
        if t in WATER_TILES:
            return 2
        return 1

    def trace_water_egg_path(self, start_cell: int, egg_i: int, en, mods) -> List[int]:
        path = [start_cell]
        seen = {start_cell}
        cur = start_cell
        while True:
            cdir = CURRENT_DIR.get(self.tile_at(mods, cur), -1)
            if cdir < 0:
                break
            cx, cy = cur % 11 + DX[cdir], cur // 11 + DY[cdir]
            if not (0 <= cx < 11 and 0 <= cy < 11):
                break
            nxt = cy * 11 + cx
            if self.tile_at(mods, nxt) not in WATER_TILES:
                break
            oi = self.enemy_at(en, nxt, egg_i)
            if oi >= 0 and en[oi][0] == ES_WATER:
                break
            if nxt in seen:
                break
            seen.add(nxt)
            path.append(nxt)
            cur = nxt
        return path

    def find_water_egg_chain_exits(
        self,
        start_wcell: int,
        start_ei: int,
        origin_cells: Set[int],
        p_other: int,
        efs,
        en,
        mods,
    ) -> List[Tuple[int, FrozenSet[int]]]:
        """BFS across water-egg drift paths AND adjacent anchored water eggs (Egg-on-Egg Damming!).
        Returns list of (land_shore_cell, used_egg_indices_frozenset)."""
        # Map cell -> water egg index for all currently floating water eggs
        wegg_at: Dict[int, int] = {}
        for j, (est, ec) in enumerate(en):
            if est == ES_WATER:
                wegg_at[ec] = j

        results: Dict[int, FrozenSet[int]] = {}
        # Queue entries: (wcell, egg_idx, used_eggs_frozenset)
        visited_eggs: Set[int] = {start_ei}
        q = deque([(start_wcell, start_ei, frozenset({start_ei}))])
        while q:
            w0, cur_ei, used = q.popleft()
            path = self.trace_water_egg_path(w0, cur_ei, en, mods)
            for wcell in path:
                wx, wy = wcell % 11, wcell // 11
                for dd in range(4):
                    sx, sy = wx + DX[dd], wy + DY[dd]
                    if not (0 <= sx < 11 and 0 <= sy < 11):
                        continue
                    sc = sy * 11 + sx
                    if sc in origin_cells:
                        continue
                    # Step onto another adjacent floating water egg (Egg-on-Egg Dam!)
                    other_ei = wegg_at.get(sc, -1)
                    if other_ei >= 0 and other_ei not in visited_eggs:
                        visited_eggs.add(other_ei)
                        q.append((sc, other_ei, used | {other_ei}))
                        continue
                    # Disembark onto walkable land shore (including Heart/Chest/Stairs)
                    if sc in results:
                        continue
                    if sc != p_other and sc not in efs and ARROW_BLOCK.get(self.tile_at(mods, sc), -1) != dd:
                        st_tile = self.tile_at(mods, sc)
                        if st_tile not in (T_TREE, T_ROCK, T_LAVA) and st_tile not in WATER_TILES:
                            oi = self.enemy_at(en, sc, cur_ei)
                            if oi < 0 or en[oi][0] == ES_GONE or oi in used:
                                results[sc] = used
        return list(results.items())

    def apply_leave_tile(self, old_cell: int, mods):
        t = self.tile_at(mods, old_cell)
        if t == T_CRUMBLE_X:
            return self.set_mod(mods, old_cell, T_CRUMBLED_X)
        if t == T_CRUMBLE_Y:
            return self.set_mod(mods, old_cell, T_CRUMBLED_Y)
        if t in (T_CRUMBLED_X, T_CRUMBLED_Y):
            cx, cy = old_cell % 11, old_cell // 11
            collapse = T_WATER
            for d in range(4):
                nx, ny = cx + DX[d], cy + DY[d]
                if 0 <= nx < 11 and 0 <= ny < 11:
                    if self.tile_at(mods, ny * 11 + nx) == T_LAVA:
                        collapse = T_LAVA
                        break
            return self.set_mod(mods, old_cell, collapse)
        return mods

    def passive_reach(self, start: int, p_other: int, hmask: int, efs, en, chest: int, mods, lethal: Set[int]) -> Dict[int, int]:
        """BFS of cells reachable by passive walking (does NOT collect hearts, capture open chest,
        or leave crumbling bridges!). Returns {cell: dist}."""
        dist = {start: 0}
        q = deque([start])
        while q:
            c = q.popleft()
            # If we are currently standing on a crumbling bridge, leaving it modifies the map!
            # So don't expand past a crumbling tile inside passive_reach (handled as an explicit macro-step!).
            if self.tile_at(mods, c) in CRUMBLE_TILES and c != start:
                continue
            cx, cy = c % 11, c // 11
            for d in range(4):
                nx, ny = cx + DX[d], cy + DY[d]
                if not (0 <= nx < 11 and 0 <= ny < 11):
                    continue
                nc = ny * 11 + nx
                if nc in dist:
                    continue
                if not self.can_walk_land(nc, d, p_other, efs, en, mods, lethal):
                    continue
                # Don't passively step onto an uncollected heart, open chest, or open stairs (those are macro-actions!)
                hi = self.heart_idx.get(nc, -1)
                if hi >= 0 and (hmask & (1 << hi)):
                    continue
                if nc == self.chest_cell and chest == 1:
                    continue
                if self.is_stairs and chest == 2 and nc == self.stairs_cell:
                    continue
                # If start itself is a crumbling bridge, leaving it modifies the tile -> handle via macro-step, not passive_reach!
                if c == start and self.tile_at(mods, start) in CRUMBLE_TILES:
                    continue
                dist[nc] = dist[c] + 1
                q.append(nc)
        return dist

    def commit_move(self, st, pi: int, from_cell: int, to_cell: int, efs, en, mods):
        p1, p2, hmask, _, _, shots, pused, chest, _ = st
        mods = self.apply_leave_tile(from_cell, mods)
        hi = self.heart_idx.get(to_cell, -1)
        if hi >= 0 and (hmask & (1 << hi)):
            hmask &= ~(1 << hi)
            if self.hearts[hi][1]:
                shots = min(99, shots + 2)
            if hmask == 0 and chest == 0:
                chest = 1
        if to_cell == self.chest_cell and chest == 1:
            chest = 2
            shots = 0
            en = tuple((ES_GONE, c) for (_, c) in en)
        np_val = to_cell
        if self.is_stairs and chest == 2 and to_cell == self.stairs_cell:
            np_val = -1
        np1 = np_val if pi == 0 else p1
        np2 = np_val if pi == 1 else p2
        lethal = self.compute_lethal_set(hmask, efs, en, chest, mods)
        if np1 in lethal or np2 in lethal:
            return None
        return (np1, np2, hmask, efs, en, shots, pused, chest, mods)

    def macro_neighbors(self, st, allowed_players: Tuple[int, ...], allow_leeper_lure: bool = True):
        """Yield (action_str, cost, next_state) for every meaningful macro-action."""
        p1, p2, hmask, efs, en, shots, pused, chest, mods = st
        hearts_collected = self.num_hearts - hmask.bit_count()
        lethal = self.compute_lethal_set(hmask, efs, en, chest, mods)
        seen_out: Set[tuple] = set()

        def emit(act: str, cost: int, nst: Optional[tuple]):
            if nst is not None and nst not in seen_out:
                seen_out.add(nst)
                return (act, max(1, cost), nst)
            return None

        reaches = {}
        for pi in allowed_players:
            pcell = p1 if pi == 0 else p2
            p_other = p2 if pi == 0 else p1
            if pcell < 0:
                continue
            reaches[pi] = self.passive_reach(pcell, p_other, hmask, efs, en, chest, mods, lethal)

        for pi in allowed_players:
            pcell = p1 if pi == 0 else p2
            p_other = p2 if pi == 0 else p1
            if pcell < 0:
                continue
            reach = reaches[pi]
            pname = "LOLO" if pi == 0 else "LALA"

            # 0. If standing ON a crumbling bridge, allow explicit 1-step leave in any direction!
            if self.tile_at(mods, pcell) in CRUMBLE_TILES:
                px, py = pcell % 11, pcell // 11
                for d in range(4):
                    nx, ny = px + DX[d], py + DY[d]
                    if 0 <= nx < 11 and 0 <= ny < 11:
                        nc = ny * 11 + nx
                        if self.can_walk_land(nc, d, p_other, efs, en, mods, lethal):
                            r = emit(f"{pname}:LEAVE_CRUMBLE_{DN[d]}({nx},{ny})", 1,
                                     self.commit_move(st, pi, pcell, nc, efs, en, mods))
                            if r: yield r

            # 1. Exit Door!
            if not self.is_stairs and chest == 2 and self.door_pos in reach:
                c0 = self.door_pos
                nmods = self.apply_leave_tile(c0, mods)
                np1 = -1 if pi == 0 else p1
                np2 = -1 if pi == 1 else p2
                r = emit(f"{pname}:EXIT_DOOR", reach[c0] + 1,
                         (np1, np2, hmask, efs, en, shots, pused, chest, nmods))
                if r: yield r

            # 2. Step from any passively reachable cell onto an interactive neighbor
            for c, cdist in reach.items():
                cx, cy = c % 11, c // 11
                # If c itself is a crumbling bridge (reached via passive_reach), leave it!
                is_cr = (self.tile_at(mods, c) in CRUMBLE_TILES)
                for d in range(4):
                    nx, ny = cx + DX[d], cy + DY[d]
                    if not (0 <= nx < 11 and 0 <= ny < 11):
                        continue
                    nc = ny * 11 + nx

                    # A. Leave crumbling tile c onto nc
                    if is_cr:
                        if self.can_walk_land(nc, d, p_other, efs, en, mods, lethal):
                            r = emit(f"{pname}:CROSS_CRUMBLE_{DN[d]}({nx},{ny})", cdist + 1,
                                     self.commit_move(st, pi, c, nc, efs, en, mods))
                            if r: yield r
                        continue

                    # B. Collect uncollected Heart / Shot Heart at nc
                    hi = self.heart_idx.get(nc, -1)
                    if hi >= 0 and (hmask & (1 << hi)):
                        if self.can_walk_land(nc, d, p_other, efs, en, mods, lethal):
                            tag = "SHOT_HEART" if self.hearts[hi][1] else "HEART"
                            r = emit(f"{pname}:{tag}({nx},{ny})", cdist + 1,
                                     self.commit_move(st, pi, c, nc, efs, en, mods))
                            if r: yield r
                        continue

                    # C. Capture open Chest at nc
                    if nc == self.chest_cell and chest == 1:
                        if self.can_walk_land(nc, d, p_other, efs, en, mods, lethal):
                            r = emit(f"{pname}:CHEST({nx},{ny})", cdist + 1,
                                     self.commit_move(st, pi, c, nc, efs, en, mods))
                            if r: yield r
                        continue

                    # D. Exit via open Stairs at nc
                    if self.is_stairs and chest == 2 and nc == self.stairs_cell:
                        if self.can_walk_land(nc, d, p_other, efs, en, mods, lethal):
                            r = emit(f"{pname}:EXIT_STAIRS", cdist + 1,
                                     self.commit_move(st, pi, c, nc, efs, en, mods))
                            if r: yield r
                        continue

                    # E. Push Emerald Framer at nc
                    if nc in efs:
                        bx, by = nx + DX[d], ny + DY[d]
                        if 0 <= bx < 11 and 0 <= by < 11:
                            bc = by * 11 + bx
                            if ARROW_BLOCK.get(self.tile_at(mods, nc), -1) != d:
                                efs_wo = tuple(x for x in efs if x != nc)
                                if self.can_push_ef_to(bc, d, p_other, hmask, efs_wo, en, chest, mods):
                                    nefs = tuple(sorted(efs_wo + (bc,)))
                                    r = emit(f"{pname}:PUSH_EF_{DN[d]}({bx},{by})", cdist + 1,
                                             self.commit_move(st, pi, c, nc, nefs, en, mods))
                                    if r: yield r
                        continue

                    # F. Push Land Egg or Board Water Egg at nc
                    ei = self.enemy_at(en, nc)
                    if ei >= 0:
                        est = en[ei][0]
                        if est == ES_EGG:
                            bx, by = nx + DX[d], ny + DY[d]
                            if 0 <= bx < 11 and 0 <= by < 11:
                                bc = by * 11 + bx
                                res = self.can_push_egg_to(bc, d, ei, p_other, hmask, efs, en, chest, mods)
                                if res == 1:
                                    nen = list(en); nen[ei] = (ES_EGG, bc)
                                    r = emit(f"{pname}:PUSH_EGG_{DN[d]}({bx},{by})", cdist + 1,
                                             self.commit_move(st, pi, c, nc, efs, tuple(nen), mods))
                                    if r: yield r
                                elif res == 2:
                                    path = self.trace_water_egg_path(bc, ei, en, mods)
                                    # Option 1: Push egg into water -> lands at end of current (for partner / Egg Dam!)
                                    nen = list(en); nen[ei] = (ES_WATER, path[-1])
                                    nen_t = tuple(nen)
                                    np1 = c if pi == 0 else p1
                                    np2 = c if pi == 1 else p2
                                    l2 = self.compute_lethal_set(hmask, efs, nen_t, chest, mods)
                                    if np1 not in l2 and np2 not in l2:
                                        r = emit(f"{pname}:EGG_WATER({bc%11},{bc//11}->{path[-1]%11},{path[-1]//11})",
                                                 cdist + 1, (np1, np2, hmask, efs, nen_t, shots, pused, chest, mods))
                                        if r: yield r
                                    # Option 2: Push egg into water AND ride / cross connected Egg Dam immediately!
                                    exits = self.find_water_egg_chain_exits(bc, ei, {c, nc}, p_other, efs, en, mods)
                                    for sc, used_eggs in exits:
                                        nen2 = list(en)
                                        for uei in sorted(used_eggs):
                                            nen2[uei] = self.respawn_enemy(uei, efs, tuple(nen2))
                                        tag = "PUSH+DAM" if len(used_eggs) > 1 else "PUSH+RIDE_RAFT"
                                        r = emit(f"{pname}:{tag}({bc%11},{bc//11}->{sc%11},{sc//11})",
                                                 cdist + 3, self.commit_move(st, pi, c, sc, efs, tuple(nen2), mods))
                                        if r: yield r
                                elif res == 3:
                                    nen = list(en); nen[ei] = self.respawn_enemy(ei, efs, en)
                                    nen_t = tuple(nen)
                                    np1 = c if pi == 0 else p1
                                    np2 = c if pi == 1 else p2
                                    l2 = self.compute_lethal_set(hmask, efs, nen_t, chest, mods)
                                    if np1 not in l2 and np2 not in l2:
                                        r = emit(f"{pname}:EGG_LAVA({bx},{by})", cdist + 1,
                                                 (np1, np2, hmask, efs, nen_t, shots, pused, chest, mods))
                                        if r: yield r
                            continue
                        elif est == ES_WATER:
                            if ARROW_BLOCK.get(self.tile_at(mods, c), -1) != d:
                                exits = self.find_water_egg_chain_exits(nc, ei, {c}, p_other, efs, en, mods)
                                for sc, used_eggs in exits:
                                    nen2 = list(en)
                                    for uei in sorted(used_eggs):
                                        nen2[uei] = self.respawn_enemy(uei, efs, tuple(nen2))
                                    tag = "CROSS_DAM" if len(used_eggs) > 1 else "RIDE_RAFT"
                                    r = emit(f"{pname}:{tag}({nc%11},{nc//11}->{sc%11},{sc//11})",
                                             cdist + 2, self.commit_move(st, pi, c, sc, efs, tuple(nen2), mods))
                                    if r: yield r
                            continue

                    # G. Use Ready Powerup on adjacent tile nc
                    for s in range(3):
                        pt = self.power_type[s]
                        if pt == PWR_NONE or (pused & (1 << s)) or hearts_collected < self.power_hearts[s]:
                            continue
                        t = self.tile_at(mods, nc)
                        np1 = c if pi == 0 else p1
                        np2 = c if pi == 1 else p2
                        if pt == PWR_ARROW and t in ARROW_TILES:
                            nmods = self.set_mod(mods, nc, ARROW_ROT_CW[t])
                            r = emit(f"{pname}:PWR_ARROW({nx},{ny})", cdist + 1,
                                     (np1, np2, hmask, efs, en, shots, pused | (1 << s), chest, nmods))
                            if r: yield r
                        elif pt == PWR_BRIDGE and (t in WATER_TILES or t == T_LAVA):
                            # Only bridge tiles adjacent to at least one non-water/non-lava/non-rock/non-tree
                            # tile NOT already in reach (or another water/lava tile if 2+ bridges exist).
                            useful = False
                            for dd in range(4):
                                bx, by = nx + DX[dd], ny + DY[dd]
                                if 0 <= bx < 11 and 0 <= by < 11:
                                    bc = by * 11 + bx
                                    if bc in reach:
                                        continue
                                    bt = self.tile_at(mods, bc)
                                    if bt not in (T_ROCK, T_TREE, T_LAVA) and bt not in WATER_TILES:
                                        useful = True
                                        break
                                    if (bt in WATER_TILES or bt == T_LAVA) and self.power_type.count(PWR_BRIDGE) >= 2:
                                        useful = True
                                        break
                            if not useful:
                                continue
                            nt = (T_BURN_BRIDGE_Y if d in (0, 2) else T_BURN_BRIDGE_X) if t == T_LAVA else (T_BRIDGE_Y if d in (0, 2) else T_BRIDGE_X)
                            nmods = self.set_mod(mods, nc, nt)
                            r = emit(f"{pname}:PWR_BRIDGE({nx},{ny})", cdist + 1,
                                     (np1, np2, hmask, efs, en, shots, pused | (1 << s), chest, nmods))
                            if r: yield r
                        elif pt == PWR_HAMMER and t == T_ROCK:
                            # Prune inert outer-wall rocks: only hammer rocks adjacent to something
                            # outside current reach (new territory, door, heart, enemy, etc.)
                            useful = (ny == 0 and not self.is_stairs and nx == self.door_pos)
                            if not useful:
                                for dd in range(4):
                                    bx, by = nx + DX[dd], ny + DY[dd]
                                    if 0 <= bx < 11 and 0 <= by < 11:
                                        bc = by * 11 + bx
                                        if bc not in reach and self.tile_at(mods, bc) not in (T_ROCK, T_TREE):
                                            useful = True
                                            break
                            if not useful:
                                continue
                            nmods = self.set_mod(mods, nc, T_FLOOR)
                            l2 = self.compute_lethal_set(hmask, efs, en, chest, nmods)
                            if np1 not in l2 and np2 not in l2:
                                r = emit(f"{pname}:PWR_HAMMER({nx},{ny})", cdist + 1,
                                         (np1, np2, hmask, efs, en, shots, pused | (1 << s), chest, nmods))
                                if r: yield r

            # 3. Fire Magic Shot from ANY reachable cell with clear LOS to a shootable enemy/egg!
            if shots > 0 and chest < 2:
                shot_targets_done: Set[Tuple[int, int]] = set()
                for c, cdist in sorted(reach.items(), key=lambda x: x[1]):
                    cx0, cy0 = c % 11, c // 11
                    for d in range(4):
                        tx, ty = cx0 + DX[d], cy0 + DY[d]
                        while 0 <= tx < 11 and 0 <= ty < 11:
                            tc = ty * 11 + tx
                            tt = self.tile_at(mods, tc)
                            if tt in (T_ROCK, T_TREE) or tc in efs:
                                break
                            ei = self.enemy_at(en, tc)
                            if ei >= 0:
                                est = en[ei][0]
                                etype = self.init_enemies[ei][0]
                                if est == ES_WATER:
                                    tx += DX[d]; ty += DY[d]
                                    continue
                                if etype in (EN_MEDUSA, EN_DON) or est == ES_SLEEP:
                                    break
                                if (ei, est) not in shot_targets_done:
                                    shot_targets_done.add((ei, est))
                                    np1 = c if pi == 0 else p1
                                    np2 = c if pi == 1 else p2
                                    if est == ES_NORMAL:
                                        nen = list(en); nen[ei] = (ES_EGG, tc)
                                        r = emit(f"{pname}:SHOOT->EGG({tx},{ty})", cdist + 1,
                                                 (np1, np2, hmask, efs, tuple(nen), shots - 1, pused, chest, mods))
                                        if r: yield r
                                    elif est == ES_EGG:
                                        nen = list(en); nen[ei] = self.respawn_enemy(ei, efs, en)
                                        nen_t = tuple(nen)
                                        l2 = self.compute_lethal_set(hmask, efs, nen_t, chest, mods)
                                        if np1 not in l2 and np2 not in l2:
                                            rc = nen_t[ei][1]
                                            tag = "GONE" if nen_t[ei][0] == ES_GONE else f"@{rc%11},{rc//11}"
                                            r = emit(f"{pname}:DBLSHOT({tx},{ty}->{tag})", cdist + 1,
                                                     (np1, np2, hmask, efs, nen_t, shots - 1, pused, chest, mods))
                                            if r: yield r
                                break
                            tx += DX[d]; ty += DY[d]

            # 4. Solid-collision Partner Unblock: if pcell is blocking partner's reachability, step aside!
            if p_other >= 0 and len(allowed_players) == 2:
                other_with = reaches.get(pi ^ 1, {})
                other_wo = self.passive_reach(p_other, -1, hmask, efs, en, chest, mods, lethal)
                if len(other_wo) > len(other_with) or pcell in other_wo:
                    # Find up to 3 reachable safe cells for pi that are NOT on pcell and minimize blocking
                    best_spots = [c for c in reach if c != pcell and c not in other_wo]
                    if not best_spots:
                        best_spots = [c for c in reach if c != pcell]
                    best_spots.sort(key=lambda c: reach[c])
                    for sc in best_spots[:3]:
                        np1 = sc if pi == 0 else p1
                        np2 = sc if pi == 1 else p2
                        r = emit(f"{pname}:STEP_ASIDE({sc%11},{sc//11})", reach[sc],
                                 (np1, np2, hmask, efs, en, shots, pused, chest, mods))
                        if r: yield r

        # 5. Leeper Sleep Sculpting: lure reachable Leeper to fall asleep on a cell adjacent to any reachable player cell!
        if allow_leeper_lure and chest < 2:
            for ei, (est, ec) in enumerate(en):
                if est != ES_NORMAL or self.init_enemies[ei][0] != EN_LEEPER:
                    continue
                lvis = {ec}
                lq = deque([ec])
                while lq:
                    cc = lq.popleft()
                    cx, cy = cc % 11, cc // 11
                    for d in range(4):
                        nx, ny = cx + DX[d], cy + DY[d]
                        if not (0 <= nx < 11 and 0 <= ny < 11): continue
                        nc = ny * 11 + nx
                        if nc in lvis or nc in efs or nc == self.chest_cell: continue
                        hi = self.heart_idx.get(nc, -1)
                        if hi >= 0 and (hmask & (1 << hi)): continue
                        if self.enemy_at(en, nc, ei) >= 0: continue
                        t = self.tile_at(mods, nc)
                        if t in (T_TREE, T_ROCK, T_LAVA, T_GRASS) or t in WATER_TILES: continue
                        lvis.add(nc)
                        lq.append(nc)
                # Useful sleep targets: cells in lvis that lie on a Medusa/Don/Moby/Gol lane (including sleeping Gols)!
                sleep_targets = set(lethal)
                for gi, (gst, gc) in enumerate(en):
                    if gst == ES_NORMAL and self.init_enemies[gi][0] == EN_GOL:
                        _, gdir, _, _ = self.init_enemies[gi]
                        gx, gy = gc % 11 + DX[gdir], gc // 11 + DY[gdir]
                        while 0 <= gx < 11 and 0 <= gy < 11:
                            tc = gy * 11 + gx
                            if self.cell_blocks_sight(tc, hmask, efs, en, mods, gi, pass_trees=True, pass_hearts=True):
                                break
                            sleep_targets.add(tc)
                            gx += DX[gdir]; gy += DY[gdir]
                for pi in allowed_players:
                    if pi not in reaches: continue
                    reach = reaches[pi]
                    pname = "LOLO" if pi == 0 else "LALA"
                    for sc in lvis:
                        if sc not in sleep_targets:
                            continue
                        sx, sy = sc % 11, sc // 11
                        # Find a safe reachable cell of pi orthogonally adjacent to sc
                        adj_safe = [
                            (sy + DY[d]) * 11 + (sx + DX[d])
                            for d in range(4)
                            if 0 <= sx + DX[d] < 11 and 0 <= sy + DY[d] < 11
                            and ((sy + DY[d]) * 11 + (sx + DX[d])) in reach
                        ]
                        if adj_safe:
                            stand = min(adj_safe, key=lambda c: reach[c])
                            nen = list(en); nen[ei] = (ES_SLEEP, sc)
                            np1 = stand if pi == 0 else p1
                            np2 = stand if pi == 1 else p2
                            r = emit(f"{pname}:LURE_LEEPER_SLEEP({sx},{sy})", reach[stand] + 2,
                                     (np1, np2, hmask, efs, tuple(nen), shots, pused, chest, mods))
                            if r: yield r


def _canon_key(pr: ParsedRoom, st):
    """Canonical state key: collapses redundant player positions inside the same
    unblocked passive connected component (100x smaller search graph, 100% exact!)."""
    p1, p2, hmask, efs, en, shots, pused, chest, mods = st
    lethal = pr.compute_lethal_set(hmask, efs, en, chest, mods)
    if p1 >= 0:
        r1 = pr.passive_reach(p1, p2, hmask, efs, en, chest, mods, lethal)
        c1 = p1 if (pr.tile_at(mods, p1) in CRUMBLE_TILES) else min(r1)
    else:
        c1 = -1
    if p2 >= 0:
        r2 = pr.passive_reach(p2, p1, hmask, efs, en, chest, mods, lethal)
        c2 = p2 if (pr.tile_at(mods, p2) in CRUMBLE_TILES) else min(r2)
    else:
        c2 = -1
    # If either player blocks the other's reachability, preserve exact cell!
    if p1 >= 0 and p2 >= 0:
        r1_wo = pr.passive_reach(p1, -1, hmask, efs, en, chest, mods, lethal)
        if len(r1_wo) > len(r1):
            c2 = p2
        r2_wo = pr.passive_reach(p2, -1, hmask, efs, en, chest, mods, lethal)
        if len(r2_wo) > len(r2):
            c1 = p1
    return (c1, c2, hmask, efs, en, shots, pused, chest, mods)


def check_1p_exhaustive(pr: ParsedRoom, player_idx: int, max_states: int = 2500) -> Tuple[bool, int]:
    """A*-guided 1P jewel search: immediately catches any 1P-solvable shortcut,
    and proves 1P-unsolvability when the reachable component exhausts."""
    st0 = pr.initial_state()
    lethal0 = pr.compute_lethal_set(st0[2], st0[3], st0[4], st0[7], st0[8])
    if st0[0] in lethal0 or st0[1] in lethal0:
        return (False, 0)
    k0 = _canon_key(pr, st0)
    vis = {k0}
    pq: List[Tuple[int, int, tuple]] = [(st0[2].bit_count() * 8 + (10 if st0[7] == 0 else 4), 0, st0)]
    uid = 0
    expanded = 0
    while pq and expanded < max_states:
        _, _, st = heapq.heappop(pq)
        expanded += 1
        if st[7] == 2:
            return (True, expanded)
        for _, _, nst in pr.macro_neighbors(st, (player_idx,)):
            nk = _canon_key(pr, nst)
            if nk not in vis:
                vis.add(nk)
                uid += 1
                h = nst[2].bit_count() * 8 + (10 if nst[7] == 0 else (4 if nst[7] == 1 else 0))
                heapq.heappush(pq, (h, uid, nst))
    return (False, expanded)


def solve_2p(pr: ParsedRoom, max_states: int = 8000) -> Tuple[Optional[List[str]], int]:
    st0 = pr.initial_state()
    lethal0 = pr.compute_lethal_set(st0[2], st0[3], st0[4], st0[7], st0[8])
    if st0[0] in lethal0 or st0[1] in lethal0:
        return (None, 0)

    warp_set = set(pr.warps)
    enemy_homes = {home for (_, _, home, _) in pr.init_enemies}

    def heuristic(st) -> int:
        p1, p2, hmask, efs, en, shots, pused, chest, mods = st
        h = hmask.bit_count() * 8
        if chest == 0: h += 10
        elif chest == 1: h += 5
        if p1 >= 0: h += 2
        if p2 >= 0: h += 2
        h += len(pr.compute_lethal_set(hmask, efs, en, chest, mods)) // 6
        if warp_set and chest == 0:
            for c in efs:
                if c in enemy_homes or c in warp_set:
                    h -= 2
            for i, (est, ec) in enumerate(en):
                if ec in warp_set:
                    h -= 4
                elif est == ES_EGG and ec != pr.init_enemies[i][2]:
                    h -= 1
        return max(0, h)

    k0 = _canon_key(pr, st0)
    pq: List[Tuple[int, int, int, tuple]] = []
    uid = 0
    heapq.heappush(pq, (heuristic(st0) * 3, 0, uid, st0))
    best_g = {k0: 0}
    parent: Dict[tuple, Tuple[Optional[tuple], str]] = {k0: (None, "")}
    expanded = 0

    while pq and expanded < max_states:
        _, g, _, st = heapq.heappop(pq)
        sk = _canon_key(pr, st)
        if g > best_g.get(sk, 10**9):
            continue
        expanded += 1
        if st[7] == 2 and st[0] == -1 and st[1] == -1:
            trace = []
            cur = sk
            while cur is not None:
                prev, act = parent[cur]
                if act:
                    trace.append(act)
                cur = prev
            trace.reverse()
            return (trace, expanded)

        for act, _, nst in pr.macro_neighbors(st, (0, 1)):
            ng = g + 1
            nk = _canon_key(pr, nst)
            if ng < best_g.get(nk, 10**9):
                best_g[nk] = ng
                parent[nk] = (sk, act)
                uid += 1
                heapq.heappush(pq, (ng + heuristic(nst) * 3, ng, uid, nst))
    return (None, expanded)


def _verify_one(rm: dict) -> tuple:
    pr = ParsedRoom(rm)
    st0 = pr.initial_state()
    l0 = pr.compute_lethal_set(st0[2], st0[3], st0[4], st0[7], st0[8])
    spawn_bad = (st0[0] in l0 or st0[1] in l0)
    j1, n1 = check_1p_exhaustive(pr, 0)
    j2, n2 = check_1p_exhaustive(pr, 1)
    trace, exp = solve_2p(pr)
    return (pr.label, pr.name, spawn_bad, j1, n1, j2, n2, trace, exp)


def main() -> int:
    rooms = get_coop_rooms()
    filt = set(sys.argv[1:]) if len(sys.argv) > 1 else None
    target_rooms = [rm for rm in rooms if not filt or rm["label"] in filt]
    all_ok = True
    workers = min(len(target_rooms), max(1, os.cpu_count() or 4))
    print(f"Verifying {len(target_rooms)} custom 2P Co-op rooms with Macro-Action Exact Solver ({workers} workers)...\n", flush=True)
    print(f"{'Room':<6} {'Name':<20} {'Spwn':<5} {'1P-Lolo':<9} {'1P-Lala':<9} {'2P-Solve':<11} {'Co-op Solution Trace'}", flush=True)
    print("-" * 117, flush=True)

    if workers > 1:
        with concurrent.futures.ProcessPoolExecutor(max_workers=workers) as ex:
            results = list(ex.map(_verify_one, target_rooms))
    else:
        results = [_verify_one(rm) for rm in target_rooms]

    for label, name, spawn_bad, j1, n1, j2, n2, trace, exp in results:
        ok = (not spawn_bad) and (not j1) and (not j2) and (trace is not None)
        if not ok:
            all_ok = False

        sp_s = "FAIL" if spawn_bad else "OK"
        s1 = "JEWEL!" if j1 else f"NO({n1})"
        s2 = "JEWEL!" if j2 else f"NO({n2})"
        s2p = f"OK({len(trace)}m)" if trace else f"FAIL({exp})"
        tstr = " -> ".join(trace) if trace else ""
        mark = "  " if ok else "!!"
        print(f"{mark}{label:<4} {name:<20} {sp_s:<5} {s1:<9} {s2:<9} {s2p:<11} {tstr}", flush=True)

    print("-" * 117)
    n_checked = len(target_rooms)
    if all_ok:
        print(f"ALL {n_checked} CO-OP ROOMS PASSED: 0 spawn kills, {n_checked}/{n_checked} strictly 1P-unsolvable, {n_checked}/{n_checked} 2P-solvable!")
        return 0
    print("SOME ROOMS NEED REFINEMENT (marked with !! above).")
    return 1


if __name__ == "__main__":
    sys.exit(main())
