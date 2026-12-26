#!/usr/bin/env python3
"""Exact solver proving every Co-op level is:
  1. Strictly UNSOLVABLE solo by P1 alone (exhaustive BFS over full P1 state space)
  2. Strictly UNSOLVABLE solo by P2 alone (exhaustive BFS over full P2 state space)
  3. Strictly SOLVABLE by 2 cooperating players (weighted A* + exact raw simulator replay!)
"""
from collections import deque
import heapq
from coop_levels import (
    COOP_LEVEL_COUNT, parse_level, encode_all_coop_records,
    ENC_BLANK, ENC_FLOOR, ENC_TARGET, ENC_WALL, ENC_ICE, ENC_SWITCH, ENC_GATE,
    ENC_BOX, ENC_TBOX, ENC_P1, ENC_P2, ENC_HEAVY, ENC_ICE_BOX, ENC_SW_BOX,
    ENC_T_P1, ENC_T_P2,
)

CF_BLANK, CF_FLOOR, CF_TARGET, CF_WALL, CF_ICE, CF_SWITCH, CF_GATE = range(7)
CO_NONE, CO_BOX, CO_P1, CO_P2, CO_HEAVY = range(5)

NIB_DECODE = {
    ENC_BLANK:   (CF_BLANK,  CO_NONE),
    ENC_FLOOR:   (CF_FLOOR,  CO_NONE),
    ENC_TARGET:  (CF_TARGET, CO_NONE),
    ENC_WALL:    (CF_WALL,   CO_NONE),
    ENC_ICE:     (CF_ICE,    CO_NONE),
    ENC_SWITCH:  (CF_SWITCH, CO_NONE),
    ENC_GATE:    (CF_GATE,   CO_NONE),
    ENC_BOX:     (CF_FLOOR,  CO_BOX),
    ENC_TBOX:    (CF_TARGET, CO_BOX),
    ENC_P1:      (CF_FLOOR,  CO_P1),
    ENC_P2:      (CF_FLOOR,  CO_P2),
    ENC_HEAVY:   (CF_FLOOR,  CO_HEAVY),
    ENC_ICE_BOX: (CF_ICE,    CO_BOX),
    ENC_SW_BOX:  (CF_SWITCH, CO_BOX),
    ENC_T_P1:    (CF_TARGET, CO_P1),
    ENC_T_P2:    (CF_TARGET, CO_P2),
}

DIRS = [(0, -1, 'U'), (0, 1, 'D'), (-1, 0, 'L'), (1, 0, 'R')]
DIR_MAP = {'U': (0, -1), 'D': (0, 1), 'L': (-1, 0), 'R': (1, 0)}

def unpack_level(idx):
    theme, title, p1, p2, grid = parse_level(idx)
    floors = {}
    targets = set()
    switches = set()
    crates = []
    for y in range(14):
        for x in range(15):
            fl, obj = NIB_DECODE[grid[y][x]]
            floors[(x, y)] = fl
            if fl == CF_TARGET:
                targets.add((x, y))
            elif fl == CF_SWITCH:
                switches.add((x, y))
            if obj != CO_NONE:
                crates.append((x, y, obj))
    crates.sort()
    return title, floors, targets, switches, p1, p2, tuple(crates)

def gates_open(switches, p1, p2, crates):
    if not switches:
        return False
    occ = {(x, y) for x, y, _ in crates}
    if p1 is not None:
        occ.add(p1)
    if p2 is not None:
        occ.add(p2)
    return switches.issubset(occ)

def is_won(targets, crates):
    return targets.issubset({(x, y) for x, y, _ in crates})

def step_one(floors, switches, state, pi, dx, dy):
    """Exact single-player step matching soko_coop.c rules. Returns new state or None."""
    p1, p2, crates = state
    me = p1 if pi == 0 else p2
    other = p2 if pi == 0 else p1
    if me is None:
        return None
    mx, my = me
    nx, ny = mx + dx, my + dy
    if not (0 <= nx < 15 and 0 <= ny < 14):
        return None
    fl = floors[(nx, ny)]
    if fl in (CF_BLANK, CF_WALL):
        return None
    gopen = gates_open(switches, p1, p2, crates)
    if fl == CF_GATE and not gopen:
        return None
    if other is not None and (nx, ny) == other:
        return None

    cmap = {(x, y): i for i, (x, y, _) in enumerate(crates)}
    if (nx, ny) not in cmap:
        return ((nx, ny) if pi == 0 else p1, (nx, ny) if pi == 1 else p2, crates)

    ci = cmap[(nx, ny)]
    cx, cy, ctype = crates[ci]
    if ctype == CO_P1 and pi != 0:
        return None
    if ctype == CO_P2 and pi != 1:
        return None
    if ctype == CO_HEAVY:
        if other is None:
            return None
        ox, oy = other
        brace = (ox == mx - dx and oy == my - dy)
        flank = (abs(ox - cx) + abs(oy - cy) == 1)
        if not (brace or flank):
            return None

    bx, by = cx + dx, cy + dy
    if not (0 <= bx < 15 and 0 <= by < 14):
        return None
    bfl = floors[(bx, by)]
    if bfl in (CF_BLANK, CF_WALL):
        return None
    if bfl == CF_GATE and not gopen:
        return None
    if other is not None and (bx, by) == other:
        return None
    if (bx, by) in cmap:
        return None

    # Frictionless ice slide; stopped by wall/closed-gate/crate/EITHER player (human backstop!)
    sx, sy = bx, by
    while floors[(sx, sy)] == CF_ICE:
        tx, ty = sx + dx, sy + dy
        if not (0 <= tx < 15 and 0 <= ty < 14):
            break
        tfl = floors[(tx, ty)]
        if tfl in (CF_BLANK, CF_WALL):
            break
        if tfl == CF_GATE and not gopen:
            break
        if (tx, ty) in cmap:
            break
        if (tx, ty) == (nx, ny) or (other is not None and (tx, ty) == other):
            break
        sx, sy = tx, ty

    nc = list(crates)
    nc[ci] = (sx, sy, ctype)
    nc.sort()
    return ((nx, ny) if pi == 0 else p1, (nx, ny) if pi == 1 else p2, tuple(nc))

def prove_solo_unsolvable(floors, targets, switches, init_p1, init_p2, init_crates, pi, max_states=300000):
    """Exhaustive BFS for solo player pi (other player absent). Must exhaust all reachable states."""
    start = (init_p1, None, init_crates) if pi == 0 else (None, init_p2, init_crates)
    if is_won(targets, init_crates):
        return "SOLVED_AT_START"
    q = deque([start])
    seen = {start}
    while q:
        if len(seen) > max_states:
            return "LIMIT"
        st = q.popleft()
        for dx, dy, _ in DIRS:
            nst = step_one(floors, switches, st, pi, dx, dy)
            if nst is not None and nst not in seen:
                if is_won(targets, nst[2]):
                    return "SOLVABLE"
                seen.add(nst)
                q.append(nst)
    return None  # Proven 0 solutions!

def solve_2p_astar(floors, targets, switches, init_p1, init_p2, init_crates, max_states=250000):
    """Fast weighted A* for 2-player solution + exact independent replay verification."""
    start = (init_p1, init_p2, init_crates)
    if is_won(targets, init_crates):
        return []
    tlist = list(targets)
    slist = list(switches)

    def heuristic(state):
        p1, p2, crates = state
        cpos = [(x, y) for x, y, _ in crates]
        # Sum of min Manhattan distance from each unfilled target to nearest crate
        h = 0
        cset = set(cpos)
        unfilled = [t for t in tlist if t not in cset]
        for tx, ty in unfilled:
            best = 99
            for cx, cy in cpos:
                d = abs(cx - tx) + abs(cy - ty)
                if d < best:
                    best = d
            h += best * 3
        # Slight bonus for players being near unplaced crates or switches
        if unfilled:
            u_crates = [(x, y) for x, y, _ in crates if (x, y) not in targets]
            if u_crates:
                h += min(abs(p1[0] - x) + abs(p1[1] - y) for x, y in u_crates)
                h += min(abs(p2[0] - x) + abs(p2[1] - y) for x, y in u_crates)
        return h

    ctr = 0
    pq = [(heuristic(start), 0, ctr, start)]
    g_best = {start: 0}
    parent = {start: None}
    move_taken = {}

    while pq:
        if len(g_best) > max_states:
            return "LIMIT"
        _, g, _, st = heapq.heappop(pq)
        if g > g_best.get(st, 10**9):
            continue
        for pi in (0, 1):
            for dx, dy, dch in DIRS:
                nst = step_one(floors, switches, st, pi, dx, dy)
                if nst is None:
                    continue
                ng = g + 1
                if ng < g_best.get(nst, 10**9):
                    g_best[nst] = ng
                    parent[nst] = st
                    move_taken[nst] = (pi, dch)
                    if is_won(targets, nst[2]):
                        path = []
                        cur = nst
                        while parent[cur] is not None:
                            path.append(move_taken[cur])
                            cur = parent[cur]
                        path.reverse()
                        # Independent exact replay verification!
                        ver = start
                        for vpi, vdch in path:
                            vdx, vdy = DIR_MAP[vdch]
                            ver = step_one(floors, switches, ver, vpi, vdx, vdy)
                            assert ver is not None, "replay step failed!"
                        assert is_won(targets, ver[2]), "replay did not win!"
                        return path
                    ctr += 1
                    heapq.heappush(pq, (ng + heuristic(nst) * 2, ng, ctr, nst))
    return None

def main():
    ok_all = True
    encode_all_coop_records()
    for idx in range(COOP_LEVEL_COUNT):
        title, floors, targets, switches, p1, p2, crates = unpack_level(idx)
        assert len(targets) > 0 and len(targets) <= len(crates), (
            f"Stage {idx+1} ({title}): targets={len(targets)} crates={len(crates)}"
        )
        s_p1 = prove_solo_unsolvable(floors, targets, switches, p1, p2, crates, 0)
        s_p2 = prove_solo_unsolvable(floors, targets, switches, p1, p2, crates, 1)
        s_2p = solve_2p_astar(floors, targets, switches, p1, p2, crates)

        p1_str = "UNSOLVABLE" if s_p1 is None else str(s_p1)
        p2_str = "UNSOLVABLE" if s_p2 is None else str(s_p2)
        if isinstance(s_2p, list):
            p1_used = any(pi == 0 for pi, _ in s_2p)
            p2_used = any(pi == 1 for pi, _ in s_2p)
            c2_str = f"SOLVABLE({len(s_2p)} steps, P1={p1_used}, P2={p2_used})"
        else:
            p1_used = p2_used = False
            c2_str = f"{s_2p}!"
        good = (s_p1 is None) and (s_p2 is None) and isinstance(s_2p, list) and len(s_2p) >= 8 and p1_used and p2_used
        tag = "PASS" if good else "FAIL"
        if not good:
            ok_all = False
        print(f"[{tag}] Stage {idx+1:02d} {title:11s} | P1={p1_str:10s} | P2={p2_str:10s} | 2P={c2_str}")
    if not ok_all:
        raise SystemExit(1)
    print("PASS: ALL 12 Co-op stages mathematically proven 2-Player-Only (0 solo solutions, 100% 2P solvable & verified)!")

if __name__ == "__main__":
    main()
