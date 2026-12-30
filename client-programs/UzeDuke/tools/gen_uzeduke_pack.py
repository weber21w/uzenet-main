#!/usr/bin/env python3
"""Build UZEDUKE.DAT (multi-map + music binary pack for SD Card / UZFILES1 trailer)
converting Duke 3D E1L1 (Hollywood Holocaust, from maps/build_map_e1l1.h) and
6 bonus Doom deathmatch arenas into compact ESP8266 COPROC_CMD_PORTAL_RENDER
256-color textured scenes + deterministic gameplay blobs.

Binary layout (UZDKPAK1):
  [DukePackHeader: 16 B]
  [DukePackEntry[map_count]: 32 B each]
  [DukeMusicEntry[music_count]: 16 B each]
  [MapBlob 0 .. map_count-1]
  [MusicStream 0 .. music_count-1]
"""
from __future__ import annotations

import argparse
import math
import re
import struct
from pathlib import Path

# Duke urban 16x16 4bpp wall texture IDs (0..15) matching gen_uzeduke_assets.py
TEX_CONCRETE  = 0   # L.A. urban grey concrete / alley wall
TEX_BRICK     = 1   # Red/brown Hollywood brick building
TEX_NEON      = 2   # Neon cinema marquee / street sign trim
TEX_THEATER   = 3   # Crimson plush theater wall
TEX_BATH_TILE = 4   # Glazed blue/white restroom tile
TEX_DOOR      = 5   # Heavy ribbed steel Duke door
TEX_DOORTRAK  = 6   # Vertical dark metal door frame
TEX_STEP      = 7   # Concrete curb / stair riser
TEX_MIRROR    = 8   # Reflective cyan/silver mirror glass
TEX_VENT      = 9   # Industrial metal air vent grate
TEX_LIFT      = 10  # Yellow/black hazard elevator wall
TEX_SCREEN    = 11  # Cinema / security monitor trim
TEX_CRATE     = 12  # Stenciled wooden cargo crate
TEX_SUPPORT   = 13  # Dark steel I-beam girder
TEX_ROOFWALL  = 14  # Weathered rooftop parapet concrete
TEX_WINDOW    = 15  # Illuminated city window / upper fascia

# Duke 16x16 4bpp floor/ceiling flat IDs (0..11) matching gen_uzeduke_assets.py
FLAT_ASPHALT  = 0   # Dark city street asphalt
FLAT_SIDEWALK = 1   # Concrete sidewalk / indoor floor tile
FLAT_CARPET   = 2   # Plush crimson movie theater carpet
FLAT_BATH     = 3   # Checkered bathroom floor tile
FLAT_METAL    = 4   # Industrial diamond-plate metal
FLAT_ROOF     = 5   # Weathered rooftop gravel
FLAT_CEIL_LIT = 6   # Bright fluorescent indoor ceiling
FLAT_DOOR_CL  = 7   # Dark ribbed door underside
FLAT_LIFT_TOP = 8   # Yellow/black hazard elevator deck
FLAT_STEP_TOP = 9   # Stair tread / wooden stage
FLAT_WATER    = 10  # Shimmering blue water / sewer
FLAT_DARK_CL  = 11  # Deep shadow night / industrial ceiling

BONUS_DOOM_MAPS = [
    ("doom_map_e1m1.h",  "E1M1",  "HANGAR",        1),
    ("doom_map_map01.h", "MAP01", "ENTRYWAY",      2),
    ("doom_map_map07.h", "MAP07", "DEAD SIMPLE",   3),
    ("doom_map_map32.h", "MAP32", "GROSSE",        4),
    ("doom_map_e1m2.h",  "E1M2",  "NUCLEAR PLANT", 1),
    ("doom_map_e1m3.h",  "E1M3",  "TOXIN REFINE",  2),
]

MAX_SECTORS = 220
MAX_DOORS   = 24
MAX_LIFTS   = 8
MAX_PICKUPS = 48

PICKUP_SHOTGUN  = 0
PICKUP_CHAINGUN = 1
PICKUP_ROCKET   = 2
PICKUP_PLASMA   = 3
PICKUP_RAIL     = 4
PICKUP_SHELLS   = 5
PICKUP_BULLETS  = 6
PICKUP_ROCKETS  = 7
PICKUP_CELLS    = 8
PICKUP_STIM     = 9
PICKUP_MEDI     = 10
PICKUP_ARMOR    = 11
PICKUP_MEGA     = 12
PICKUP_JETPACK  = 13
PICKUP_MEDIPACK = 14


def parse_defines(text: str) -> dict:
    defs = {}
    for m in re.finditer(r"^\s*#define\s+(\w+)\s+([^\r\n/]+)", text, re.M):
        name, val = m.group(1), m.group(2).strip()
        if val.startswith('"') and val.endswith('"'):
            defs[name] = val.strip('"')
        else:
            val_clean = re.sub(r"[uUlL]+$", "", val)
            try:
                defs[name] = int(val_clean, 0)
            except ValueError:
                pass
    return defs


def extract_array_body(text: str, name: str, prefer_last: bool = False) -> str:
    pat = re.compile(
        r"static\s+const\s+[^;]*?\b" + re.escape(name) + r"\s*\[[^\]]*\]\s*(?:PROGMEM\s*)?=\s*\{(.*?)\};",
        re.S,
    )
    matches = list(pat.finditer(text))
    if not matches:
        return ""
    return (matches[-1] if prefer_last else matches[0]).group(1)


def parse_int_list(body: str) -> list[int]:
    return [int(tok, 0) for tok in re.findall(r"-?0x[0-9a-fA-F]+|-?\d+", body)]


def parse_struct_list(body: str) -> list[list[int]]:
    return [parse_int_list(m.group(1)) for m in re.finditer(r"\{([^{}]+)\}", body)]


def sign10(v: int) -> int:
    v &= 0x3FF
    return v - 1024 if (v & 0x200) else v


def sign11(v: int) -> int:
    v &= 0x7FF
    return v - 2048 if (v & 0x400) else v


def unpack_child10(v: int) -> tuple[bool, int]:
    return ((v & 0x200) != 0), (v & 0x1FF)


def clamp_s8(v: int) -> int:
    return max(-128, min(127, int(v)))


def norm_dir8(dx: float, dy: float) -> tuple[int, int]:
    ix = int(round(dx))
    iy = int(round(dy))
    if ix == 0 and iy == 0:
        return 1, 0
    g = math.gcd(abs(ix), abs(iy))
    ix //= g
    iy //= g
    m = max(abs(ix), abs(iy))
    if m <= 127:
        return ix, iy
    scale = 127.0 / float(m)
    nx = max(-127, min(127, int(round(ix * scale))))
    ny = max(-127, min(127, int(round(iy * scale))))
    if nx == 0 and ny == 0:
        nx = 1 if ix >= 0 else -1
    return nx, ny


def pack_map_blob(
    *,
    code: str,
    title: str,
    verts: list[tuple[int, int]],
    nodes9: list[tuple[int, int, int, int, int, int, int]],
    leaf_ofs: list[int],
    leaf_sec: list[int],
    segs6: list[tuple[int, int, int, int, int, int]],
    sectors4: list[tuple[int, int, int, int]],
    sec_hurt: list[int],
    col_edges: list[tuple[int, int, int, int, int]],
    doors: list[tuple[int, int, int, int]],
    door_trigs: list[tuple[int, int, int, int, int]],
    lifts: list[tuple[int, int, int, int]],
    lift_trigs: list[tuple[int, int, int, int, int]],
    pickups: list[tuple[int, int, int, int]],
    dm_starts: list[tuple[int, int, int]],
    transports: list[tuple[int, int, int, int, int]],
    mirrors: list[tuple[int, int, int, int, int]],
    cameras: list[tuple[int, int, int, int]],
    viewscreens: list[tuple[int, int]],
    bsp_root: int,
    spawn_x: int,
    spawn_y: int,
    spawn_yaw: int,
    music_track: int,
    z_shift: int,
    flags: int,
) -> tuple[bytes, dict]:
    b_verts      = b"".join(struct.pack("<hh", x, y) for x, y in verts)
    b_nodes      = b"".join(struct.pack("<hhbbBBB", *n) for n in nodes9)
    b_leaf_ofs   = b"".join(struct.pack("<H", o) for o in leaf_ofs)
    b_leaf_sec   = bytes(leaf_sec)
    b_segs       = b"".join(struct.pack("<BBBBBB", *s) for s in segs6)
    b_sectors    = b"".join(struct.pack("<bbBB", *s) for s in sectors4)
    b_sec_hurt   = bytes(sec_hurt)
    # Subdivide any collision edge with |x1-x0| > 256, normalize x0 <= x1, and sort by x0
    # so ATmega644 can binary-search [xlo-256, xhi] in O(log N) instead of scanning all edges!
    split_edges = []
    for x0, y0, x1, y1, tag in col_edges:
        stack = [(x0, y0, x1, y1)]
        while stack:
            ax, ay, bx, by = stack.pop()
            if abs(bx - ax) > 256:
                mx, my = (ax + bx) >> 1, (ay + by) >> 1
                stack.append((mx, my, bx, by))
                stack.append((ax, ay, mx, my))
            else:
                if ax <= bx:
                    split_edges.append((ax, ay, bx, by, tag))
                else:
                    split_edges.append((bx, by, ax, ay, tag))
    split_edges.sort(key=lambda e: e[0])
    col_edges = split_edges

    b_col_edges  = b"".join(struct.pack("<hhhhB", *e) for e in col_edges)
    b_doors      = b"".join(struct.pack("<Bbbb", *d) for d in doors)
    b_door_trigs = b"".join(struct.pack("<hhhhB", *t) for t in door_trigs)
    b_lifts      = b"".join(struct.pack("<BbbB", *l) for l in lifts)
    b_lift_trigs = b"".join(struct.pack("<hhhhB", *t) for t in lift_trigs)
    b_pickups    = b"".join(struct.pack("<hhBB", *p) for p in pickups)
    b_dm_starts  = b"".join(struct.pack("<hhB", *d) for d in dm_starts)
    b_transports = b"".join(struct.pack("<hhhBB", *tr) for tr in transports)
    b_mirrors    = b"".join(struct.pack("<hhhhBB", x1, y1, x2, y2, ax, 0) for x1, y1, x2, y2, ax in mirrors)
    b_cameras    = b"".join(struct.pack("<hhhH", x, y, z, yaw) for x, y, z, yaw in cameras)
    b_views      = b"".join(struct.pack("<hh", x, y) for x, y in viewscreens)

    HDR_SIZE = 100
    sections = [
        b_verts, b_nodes, b_leaf_ofs, b_leaf_sec, b_segs, b_sectors, b_sec_hurt,
        b_col_edges, b_doors, b_door_trigs, b_lifts, b_lift_trigs, b_pickups,
        b_dm_starts, b_transports, b_mirrors, b_cameras, b_views,
    ]
    offsets = []
    cur = HDR_SIZE
    for sec in sections:
        offsets.append(cur)
        cur += len(sec)

    geom_arena = len(b_verts) + len(b_nodes) + len(b_leaf_ofs) + len(b_segs) + len(b_sectors)
    code_b = code.encode("ascii")[:7].ljust(8, b"\0")
    title_b = title.encode("ascii")[:15].ljust(16, b"\0")

    hdr = struct.pack(
        "<8s16sHHHHHHHHBBBBBBBBBBBBhhHH20H",
        code_b,
        title_b,
        len(verts),
        len(nodes9),
        len(leaf_sec),
        len(segs6),
        bsp_root,
        len(col_edges),
        len(door_trigs),
        len(lift_trigs),
        len(sectors4),
        len(doors),
        len(lifts),
        len(pickups),
        len(dm_starts),
        len(transports),
        len(mirrors),
        len(cameras),
        len(viewscreens),
        music_track,
        z_shift,
        flags,
        spawn_x,
        spawn_y,
        spawn_yaw,
        0,
        *offsets,
        cur,
        geom_arena,
    )
    assert len(hdr) == HDR_SIZE, f"hdr size {len(hdr)} != {HDR_SIZE}"
    blob = hdr + b"".join(sections)
    stats = {
        "code": code,
        "title": title,
        "verts": len(verts),
        "nodes": len(nodes9),
        "leaves": len(leaf_sec),
        "segs": len(segs6),
        "sectors": len(sectors4),
        "col_edges": len(col_edges),
        "doors": len(doors),
        "lifts": len(lifts),
        "pickups": len(pickups),
        "geom_arena": geom_arena,
        "blob_bytes": len(blob),
    }
    return blob, stats


# =========================================================================
# Build Engine (E1L1: Hollywood Holocaust) -> Compact Portal-3D BSP Compiler
# =========================================================================
class SegRec:
    __slots__ = ("x0", "y0", "x1", "y1", "fsec", "bsec", "mat", "pflags", "orig_fsec")

    def __init__(self, x0: int, y0: int, x1: int, y1: int, fsec: int, bsec: int, mat: int, pflags: int, orig_fsec: int):
        self.x0 = x0
        self.y0 = y0
        self.x1 = x1
        self.y1 = y1
        self.fsec = fsec
        self.bsec = bsec
        self.mat = mat
        self.pflags = pflags
        self.orig_fsec = orig_fsec


def _pt_in_poly(x: float, y: float, edges: list[tuple[int, int, int, int]]) -> bool:
    inside = False
    for x0, y0, x1, y1 in edges:
        if (y0 > y) != (y1 > y):
            xi = x0 + (y - y0) * (x1 - x0) / float(y1 - y0)
            if x < xi:
                inside = not inside
    return inside


def _leaf_is_convex_single_sector(
    segs: list[SegRec],
    ror_pairs: set[tuple[int, int]],
    convex_tol: float,
) -> bool:
    if len(segs) <= 1:
        return True
    fsecs = sorted({s.orig_fsec for s in segs})
    if len(fsecs) > 1:
        # Stop splitting multi-sector leaf ONLY if every pair is a genuine 2D ROR vertical stack!
        for i in range(len(fsecs)):
            for j in range(i + 1, len(fsecs)):
                if (fsecs[i], fsecs[j]) not in ror_pairs:
                    return False
        return True
    if convex_tol < 0.0:
        return True
    for c in segs:
        dx, dy = norm_dir8(c.x1 - c.x0, c.y1 - c.y0)
        thresh = -convex_tol * math.hypot(dx, dy)
        px, py = c.x0, c.y0
        for s in segs:
            if s is c:
                continue
            if (dy * (s.x0 - px) - dx * (s.y0 - py) < thresh) or (
                dy * (s.x1 - px) - dx * (s.y1 - py) < thresh
            ):
                return False
    return True


def build_bsp_tree(
    segs: list[SegRec],
    ror_pairs: set[tuple[int, int]],
    convex_tol: float = 2.0,
    depth: int = 0,
) -> tuple[bool, object]:
    """Build a true front-to-back single-sector convex 2D BSP (ROR-aware, min splits)."""
    if depth >= 36 or _leaf_is_convex_single_sector(segs, ror_pairs, convex_tol):
        return (True, segs)

    n = len(segs)
    candidates = segs if n <= 200 else [segs[i] for i in range(0, n, max(1, n // 140))]
    best_score = 10**15
    best_line = None
    seen_lines: set[tuple[int, int, int]] = set()

    for c in candidates:
        dx = c.x1 - c.x0
        dy = c.y1 - c.y0
        if dx == 0 and dy == 0:
            continue
        ndx, ndy = norm_dir8(dx, dy)
        px, py = c.x0, c.y0
        key = (ndx, ndy, ndy * px - ndx * py)
        if key in seen_lines:
            continue
        seen_lines.add(key)

        # Score with the EXACT quantized (ndx, ndy) used at runtime by COPROC_CMD_PORTAL_RENDER!
        n_front = 0
        n_back = 0
        n_split = 0
        fsecs_f: set[int] = set()
        fsecs_b: set[int] = set()
        for s in segs:
            c0 = ndy * (s.x0 - px) - ndx * (s.y0 - py)
            c1 = ndy * (s.x1 - px) - ndx * (s.y1 - py)
            if c0 == 0 and c1 == 0:
                if (s.x1 - s.x0) * ndx + (s.y1 - s.y0) * ndy >= 0:
                    n_front += 1
                    fsecs_f.add(s.orig_fsec)
                else:
                    n_back += 1
                    fsecs_b.add(s.orig_fsec)
            elif c0 >= 0 and c1 >= 0:
                n_front += 1
                fsecs_f.add(s.orig_fsec)
            elif c0 <= 0 and c1 <= 0:
                n_back += 1
                fsecs_b.add(s.orig_fsec)
            else:
                n_split += 1
                fsecs_f.add(s.orig_fsec)
                fsecs_b.add(s.orig_fsec)
        if n_front == 0 or n_back == 0:
            continue
        sec_splits = len(fsecs_f & fsecs_b)
        axis_bonus = -8 if (ndx == 0 or ndy == 0) else 0
        score = n_split * 130 + sec_splits * 130 + abs(n_front - n_back) * 2 + axis_bonus
        if score < best_score:
            best_score = score
            best_line = (px, py, ndx, ndy)

    if best_line is None:
        return (True, segs)

    px, py, ndx, ndy = best_line
    front_list: list[SegRec] = []
    back_list: list[SegRec] = []
    for s in segs:
        c0 = ndy * (s.x0 - px) - ndx * (s.y0 - py)
        c1 = ndy * (s.x1 - px) - ndx * (s.y1 - py)
        if c0 == 0 and c1 == 0:
            dot = (s.x1 - s.x0) * ndx + (s.y1 - s.y0) * ndy
            if dot >= 0:
                front_list.append(s)
            else:
                back_list.append(s)
        elif c0 >= 0 and c1 >= 0:
            front_list.append(s)
        elif c0 <= 0 and c1 <= 0:
            back_list.append(s)
        else:
            denom = c0 - c1
            t = c0 / float(denom)
            mx = int(round(s.x0 + (s.x1 - s.x0) * t))
            my = int(round(s.y0 + (s.y1 - s.y0) * t))
            if (mx == s.x0 and my == s.y0) or (mx == s.x1 and my == s.y1):
                if abs(c0) >= abs(c1):
                    (front_list if c0 > 0 else back_list).append(s)
                else:
                    (front_list if c1 > 0 else back_list).append(s)
                continue
            s_a = SegRec(s.x0, s.y0, mx, my, s.fsec, s.bsec, s.mat, s.pflags | 0x04, s.orig_fsec)
            s_b = SegRec(mx, my, s.x1, s.y1, s.fsec, s.bsec, s.mat, s.pflags | 0x02, s.orig_fsec)
            if c0 > 0:
                front_list.append(s_a)
                back_list.append(s_b)
            else:
                back_list.append(s_a)
                front_list.append(s_b)

    if not front_list or not back_list:
        return (True, segs)

    c0_tree = build_bsp_tree(front_list, ror_pairs, convex_tol=convex_tol, depth=depth + 1)
    c1_tree = build_bsp_tree(back_list, ror_pairs, convex_tol=convex_tol, depth=depth + 1)
    return (False, (px, py, ndx, ndy, c0_tree, c1_tree))


def convert_build_e1l1(src_path: Path) -> tuple[bytes, dict]:
    text = src_path.read_text()
    defs = parse_defines(text)

    cx = defs["DOOM_MAP_CENTER_X"]
    cy = defs["DOOM_MAP_CENTER_Y"]
    geom_prescale = defs.get("BUILD_GEOM_PRESCALE", 4)
    n_sectors = defs["BUILD_SECTOR_COUNT"]

    walls_raw = parse_struct_list(extract_array_body(text, "build_walls"))
    sectors_raw = parse_struct_list(extract_array_body(text, "build_sectors"))
    overflow = parse_int_list(extract_array_body(text, "build_sector_count_overflow"))
    sec_flags_raw = parse_int_list(extract_array_body(text, "build_sector_flags"))
    term_isl_raw = parse_int_list(extract_array_body(text, "build_terminal_island"))
    mover_role_raw = parse_int_list(extract_array_body(text, "build_sector_mover_role"))
    transports_raw = parse_struct_list(extract_array_body(text, "build_transports"))
    door_sectors_raw = parse_int_list(extract_array_body(text, "build_door_sector"))
    door_uses_raw = parse_struct_list(extract_array_body(text, "build_door_uses"))
    lift_uses_raw = parse_struct_list(extract_array_body(text, "build_lift_uses"))
    mirrors_raw = parse_struct_list(extract_array_body(text, "build_mirrors"))
    views_raw = parse_struct_list(extract_array_body(text, "build_viewscreens"))
    cams_raw = parse_struct_list(extract_array_body(text, "build_security_cameras"))
    dm_raw = parse_struct_list(extract_array_body(text, "doom_dm_starts"))
    doors_cfg_raw = parse_struct_list(extract_array_body(text, "doom_doors"))
    lifts_cfg_raw = parse_struct_list(extract_array_body(text, "doom_lifts"))
    transport_entry_mask = defs.get("BUILD_TRANSPORT_ENTRY_MASK", 2)

    ov_map = {(p & 0x1FF): ((p >> 9) & 0x3F) for p in overflow}

    # Unpack Build walls -> half-Doom world coordinates: (cx + rx*4) >> 1
    wx_h, wy_h, wnext, wend = [], [], [], []
    for b0, b1, b2, b3 in walls_raw:
        p = b0 | (b1 << 8) | (b2 << 16) | (b3 << 24)
        rx = sign11(p)
        ry = sign11(p >> 11)
        fx = cx + rx * geom_prescale
        fy = cy + ry * geom_prescale
        wx_h.append(fx >> 1)
        wy_h.append(fy >> 1)
        wnext.append((p >> 22) & 0x1FF)
        wend.append((p >> 31) & 1)

    # Unpack Build sectors (NOTE: in build_sector_flags, bit 0 = floor slope, bit 1 = sky ceiling!)
    sec_first, sec_count, sec_fl, sec_cl, sec_sky, sec_slope, sec_term, sec_mover = [], [], [], [], [], [], [], []
    sec_polys: list[list[tuple[int, int, int, int]]] = []
    sec_bbox: list[tuple[int, int, int, int]] = []
    sec_area: list[int] = []
    wall2 = [0] * len(walls_raw)
    wall_sec = [0] * len(walls_raw)
    for si, (b0, b1, b2, b3) in enumerate(sectors_raw):
        p = b0 | (b1 << 8)
        f = p & 0x7FF
        c = (p >> 11) & 0x1F
        if c == 0:
            c = ov_map[si]
        fl = b2 if b2 < 128 else b2 - 256
        cl = b3 if b3 < 128 else b3 - 256
        fl2 = (sec_flags_raw[si >> 2] >> ((si & 3) * 2)) & 3
        term = (term_isl_raw[si >> 3] >> (si & 7)) & 1
        mv = (mover_role_raw[si >> 1] >> ((si & 1) * 4)) & 15
        sec_first.append(f)
        sec_count.append(c)
        sec_fl.append(fl)
        sec_cl.append(cl)
        sec_slope.append((fl2 & 1) != 0)
        sec_sky.append((fl2 & 2) != 0)
        sec_term.append(term != 0)
        sec_mover.append(mv)
        loop_start = f
        edges: list[tuple[int, int, int, int]] = []
        xs: list[int] = []
        ys: list[int] = []
        for wi in range(f, f + c):
            wall_sec[wi] = si
            if wend[wi]:
                w2 = loop_start
                loop_start = wi + 1
            else:
                w2 = wi + 1
            wall2[wi] = w2
            edges.append((wx_h[wi], wy_h[wi], wx_h[w2], wy_h[w2]))
            xs.append(wx_h[wi])
            ys.append(wy_h[wi])
        sec_polys.append(edges)
        sec_bbox.append((min(xs), max(xs), min(ys), max(ys)))
        sec_area.append(abs(sum(x0 * y1 - x1 * y0 for x0, y0, x1, y1 in edges)) // 2)

    # Identify mirror front/dummy sectors
    mirror_front_secs = {m[4] for m in mirrors_raw}
    mirror_dummy_secs = {m[5] for m in mirrors_raw}

    # Build sector -> door_id (1..9) and lift_id (1..2)
    # In build_sector_mover_role: 1..9 = door (1-based), 14/15 or 10..15 = lift?
    # Let's cross-check directly with door_sectors_raw and lifts_cfg_raw + mover_role!
    sec_door_id = [0] * n_sectors
    sec_lift_id = [0] * n_sectors
    for di, dsec in enumerate(door_sectors_raw):
        if dsec < n_sectors:
            sec_door_id[dsec] = di + 1
    for li, lcfg in enumerate(lifts_cfg_raw):
        lsec = lcfg[0]
        if lsec < n_sectors:
            sec_lift_id[lsec] = li + 1
    # Any sibling SE11 leaf sectors sharing a mover_role 1..9 join the same door ID!
    for si in range(n_sectors):
        mv = sec_mover[si]
        if 1 <= mv <= len(door_sectors_raw) and sec_door_id[si] == 0:
            sec_door_id[si] = mv

    # Step 1: Identify closed solid sectors (cl <= fl, non-mover) and merge ONLY cosmetic
    # lighting/ceiling/micro-trim Build sectors with bounded floor/ceiling span tracking so
    # outdoor crates (sec 261), ledges (sec 163), doors, lifts, and real steps are NEVER merged!
    parent = list(range(n_sectors))
    def uf_find(x: int) -> int:
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    def is_special(si: int) -> bool:
        return (sec_door_id[si] != 0 or sec_lift_id[si] != 0 or
                si in mirror_front_secs or si in mirror_dummy_secs)

    closed_sec = [((not is_special(si)) and (sec_cl[si] <= sec_fl[si])) for si in range(n_sectors)]
    g_min_fl = list(sec_fl)
    g_max_fl = list(sec_fl)
    g_min_cl = list(sec_cl)
    g_max_cl = list(sec_cl)
    g_area = list(sec_area)

    def try_merge(rf: int, rb: int) -> None:
        if rf == rb:
            return
        if g_area[rf] >= g_area[rb]:
            parent[rb] = rf
            keep = rf
        else:
            parent[rf] = rb
            keep = rb
        g_min_fl[keep] = min(g_min_fl[rf], g_min_fl[rb])
        g_max_fl[keep] = max(g_max_fl[rf], g_max_fl[rb])
        g_min_cl[keep] = min(g_min_cl[rf], g_min_cl[rb])
        g_max_cl[keep] = max(g_max_cl[rf], g_max_cl[rb])
        g_area[keep] = g_area[rf] + g_area[rb]

    # Pass 1: Same-floor cosmetic ceiling/light/shadow strips (fl_span == 0, standing headroom >= 10)
    for cl_lim in (0, 2, 12, 48):
        for wi in range(len(walls_raw)):
            fsi, bsi = wall_sec[wi], wnext[wi]
            if bsi >= n_sectors or is_special(fsi) or is_special(bsi) or closed_sec[fsi] or closed_sec[bsi]:
                continue
            rf, rb = uf_find(fsi), uf_find(bsi)
            if rf == rb or sec_sky[rf] != sec_sky[rb]:
                continue
            nfl = max(g_max_fl[rf], g_max_fl[rb]) - min(g_min_fl[rf], g_min_fl[rb])
            ncl = max(g_max_cl[rf], g_max_cl[rb]) - min(g_min_cl[rf], g_min_cl[rb])
            min_hr = min(sec_cl[rf] - sec_fl[rf], sec_cl[rb] - sec_fl[rb])
            if nfl == 0 and ncl <= cl_lim and (cl_lim <= 2 or min_hr >= 10):
                try_merge(rf, rb)

    # Pass 2: Tiny 1-unit outdoor/indoor trim & indoor small decorative stair/seat trims
    for fl_lim, area_lim, indoor_only in ((1, 10**9, False), (2, 800, True), (3, 400, True)):
        for wi in range(len(walls_raw)):
            fsi, bsi = wall_sec[wi], wnext[wi]
            if bsi >= n_sectors or is_special(fsi) or is_special(bsi) or closed_sec[fsi] or closed_sec[bsi]:
                continue
            rf, rb = uf_find(fsi), uf_find(bsi)
            if rf == rb or sec_sky[rf] != sec_sky[rb]:
                continue
            if indoor_only and sec_sky[rf]:
                continue
            nfl = max(g_max_fl[rf], g_max_fl[rb]) - min(g_min_fl[rf], g_min_fl[rb])
            ncl = max(g_max_cl[rf], g_max_cl[rb]) - min(g_min_cl[rf], g_min_cl[rb])
            min_hr = min(sec_cl[rf] - sec_fl[rf], sec_cl[rb] - sec_fl[rb])
            if nfl <= fl_lim and ncl <= 24 and min_hr >= 10 and min(g_area[rf], g_area[rb]) <= area_lim:
                try_merge(rf, rb)

    # Pass 3: Thin indoor decorative strips (<= 4 half-units wide: theater seat backs, wall decals)
    for _ in range(2):
        for si in range(n_sectors):
            if is_special(si) or closed_sec[si] or sec_sky[si]:
                continue
            x0, x1, y0, y1 = sec_bbox[si]
            if min(x1 - x0, y1 - y0) <= 4:
                nbrs = {
                    uf_find(wnext[wi])
                    for wi in range(sec_first[si], sec_first[si] + sec_count[si])
                    if wnext[wi] < n_sectors and not closed_sec[wnext[wi]] and uf_find(wnext[wi]) != uf_find(si)
                }
                if len(nbrs) == 1:
                    nb = next(iter(nbrs))
                    if not is_special(nb):
                        if abs(sec_fl[uf_find(si)] - sec_fl[nb]) <= 4 and (sec_cl[si] - sec_fl[si]) >= 8:
                            try_merge(nb, uf_find(si))
                        else:
                            closed_sec[si] = True
                elif len(nbrs) == 0:
                    closed_sec[si] = True
                elif sec_area[si] <= 200 and (sec_cl[si] - sec_fl[si]) >= 6:
                    nb = min(nbrs, key=lambda r: abs(sec_fl[r] - sec_fl[si]))
                    if not is_special(nb) and abs(sec_fl[nb] - sec_fl[si]) <= 4:
                        try_merge(nb, uf_find(si))

    for si in range(n_sectors):
        r = uf_find(si)
        if r != si:
            sec_fl[si] = sec_fl[r]
            sec_cl[si] = sec_cl[r]

    # Precompute true 2D Build Room-Over-Room (ROR) overlapping merged-sector pairs
    # so the 2D BSP never wastes nodes trying to separate vertically stacked rooms!
    ror_pairs: set[tuple[int, int]] = set()
    for si in range(n_sectors):
        if closed_sec[si]:
            continue
        x0, x1, y0, y1 = sec_bbox[si]
        pts: list[tuple[float, float]] = []
        for tx in (0.25, 0.5, 0.75):
            for ty in (0.25, 0.5, 0.75):
                px = x0 + (x1 - x0) * tx + 0.13
                py = y0 + (y1 - y0) * ty + 0.17
                if _pt_in_poly(px, py, sec_polys[si]):
                    pts.append((px, py))
        ri = uf_find(si)
        for px, py in pts:
            for sj in range(si + 1, n_sectors):
                if closed_sec[sj]:
                    continue
                rj = uf_find(sj)
                if ri == rj:
                    continue
                b0, b1, b2, b3 = sec_bbox[sj]
                if b0 <= px <= b1 and b2 <= py <= b3 and _pt_in_poly(px, py, sec_polys[sj]):
                    ror_pairs.add((min(ri, rj), max(ri, rj)))

    # Compute sector centroids for thematic Hollywood Holocaust material assignment
    sec_cx = [0] * n_sectors
    sec_cy = [0] * n_sectors
    for si in range(n_sectors):
        f, c = sec_first[si], sec_count[si]
        if c > 0:
            sec_cx[si] = sum(wx_h[wi] for wi in range(f, f + c)) // c
            sec_cy[si] = sum(wy_h[wi] for wi in range(f, f + c)) // c

    # Assign material + lighting for each Build sector, then coalesce non-mover identical sectors
    # into <= 160 render sectors (keeping every door/lift group cleanly patchable!).
    sec_props = []
    for si in range(n_sectors):
        rsi = uf_find(si)
        fl, cl = sec_fl[rsi], sec_cl[rsi]
        is_sky = sec_sky[rsi]
        did = sec_door_id[si]
        lid = sec_lift_id[si]
        mx, my = sec_cx[rsi], sec_cy[rsi]
        if did:
            f_mat, c_mat, light4, sflags = FLAT_METAL, FLAT_DOOR_CL, 12, 0
        elif lid:
            f_mat, c_mat, light4, sflags = FLAT_LIFT_TOP, FLAT_DARK_CL, 13, 0
        elif is_sky:
            f_mat = FLAT_SIDEWALK if fl <= 0 else FLAT_ROOF
            c_mat = FLAT_DARK_CL
            light4 = 15
            sflags = 0x01  # COPROC_PSEC_SKY_CEIL -> L.A. Night City skyline!
        elif si in mirror_front_secs or si in mirror_dummy_secs:
            f_mat, c_mat, light4, sflags = FLAT_BATH, FLAT_CEIL_LIT, 14, 0
        elif 450 <= mx <= 900 and -1950 <= my <= -1350:
            f_mat, c_mat, light4, sflags = FLAT_CARPET, FLAT_DARK_CL, 11, 0
        elif cl - fl <= 8:
            f_mat, c_mat, light4, sflags = FLAT_STEP_TOP, FLAT_DARK_CL, 12, 0
        else:
            zone = (rsi * 5 + (fl & 3)) % 4
            if zone == 0:
                f_mat, c_mat, light4 = FLAT_SIDEWALK, FLAT_CEIL_LIT, 13
            elif zone == 1:
                f_mat, c_mat, light4 = FLAT_METAL, FLAT_DARK_CL, 12
            elif zone == 2:
                f_mat, c_mat, light4 = FLAT_CARPET, FLAT_CEIL_LIT, 13
            else:
                f_mat, c_mat, light4 = FLAT_SIDEWALK, FLAT_DARK_CL, 11
            sflags = 0
        sec_props.append((fl, cl, f_mat, c_mat, light4, sflags, did, lid))

    # Deduplicate render sectors: each door group (1..9) and each lift (1..2) gets its own unique ID!
    render_sec_map: dict[tuple, int] = {}
    build_to_rsec = [0] * n_sectors
    sectors4: list[tuple[int, int, int, int]] = []
    sec_hurt: list[int] = []
    door_rsec = [0] * len(door_sectors_raw)
    lift_rsec = [0] * len(lifts_cfg_raw)

    for si in range(n_sectors):
        fl, cl, f_mat, c_mat, light4, sflags, did, lid = sec_props[si]
        if did:
            key = ("DOOR", did)
        elif lid:
            key = ("LIFT", lid)
        else:
            key = ("STATIC", fl, cl, f_mat, c_mat, light4, sflags)
        if key not in render_sec_map:
            rsec = len(sectors4)
            render_sec_map[key] = rsec
            fc_mat = (f_mat & 0x0F) | ((c_mat & 0x0F) << 4)
            lf = (light4 & 0x0F) | ((sflags & 0x0F) << 4)
            sectors4.append((clamp_s8(fl), clamp_s8(cl), fc_mat, lf))
            sec_hurt.append(0)
        rsec = render_sec_map[key]
        build_to_rsec[si] = rsec
        if did:
            door_rsec[did - 1] = rsec
        if lid:
            lift_rsec[lid - 1] = rsec

    assert len(sectors4) <= MAX_SECTORS, f"E1L1 render sectors {len(sectors4)} > {MAX_SECTORS}"

    # Filter walls -> clean SegRec list for BSP + self-contained collision edges!
    # Drop:
    #  - zero-length walls
    #  - coplanar same-height same-sky non-mover portals (visually transparent!)
    #  - walls inside terminal island sectors whose outer shell already draws the obstacle
    #  - mirror dummy room walls are KEPT as open portals so mirrors show the mirrored room!
    raw_segs: list[SegRec] = []
    col_edges: list[tuple[int, int, int, int, int]] = []
    seen_col = set()

    for wi in range(len(walls_raw)):
        w2 = wall2[wi]
        x0, y0 = wx_h[wi], wy_h[wi]
        x1, y1 = wx_h[w2], wy_h[w2]
        if x0 == x1 and y0 == y1:
            continue
        fsi = wall_sec[wi]
        if closed_sec[fsi]:
            continue
        bsi = wnext[wi]
        fr = build_to_rsec[fsi]
        rf = uf_find(fsi)
        is_solid = (bsi == 0x1FF or bsi >= n_sectors or closed_sec[bsi])

        # Collision edge generation (canonical undirected edge for solid/door/lift/high-step walls)
        ekey = (min((x0, y0), (x1, y1)), max((x0, y0), (x1, y1)))
        if is_solid:
            if ekey not in seen_col:
                seen_col.add(ekey)
                col_edges.append((x0, y0, x1, y1, 0xFF))
        else:
            bdid = sec_door_id[bsi]
            fdid = sec_door_id[fsi]
            blid = sec_lift_id[bsi]
            flid = sec_lift_id[fsi]
            is_mir_pair = ((fsi in mirror_front_secs and bsi in mirror_dummy_secs) or
                           (bsi in mirror_front_secs and fsi in mirror_dummy_secs))
            if is_mir_pair:
                if ekey not in seen_col:
                    seen_col.add(ekey)
                    col_edges.append((x0, y0, x1, y1, 0xFE))  # Mirror: visually open, physically solid!
            elif bdid or fdid:
                did = bdid if bdid else fdid
                if ekey not in seen_col:
                    seen_col.add(ekey)
                    col_edges.append((x0, y0, x1, y1, did - 1))
            elif blid or flid:
                lid = blid if blid else flid
                if ekey not in seen_col:
                    seen_col.add(ekey)
                    col_edges.append((x0, y0, x1, y1, 0x80 | (lid - 1)))
            else:
                # Impassable vertical drop/step or too-low ceiling clearance
                ff, fc = sec_fl[fsi], sec_cl[fsi]
                bf, bc = sec_fl[bsi], sec_cl[bsi]
                if (bc - max(ff, bf)) < 4:
                    if ekey not in seen_col:
                        seen_col.add(ekey)
                        col_edges.append((x0, y0, x1, y1, 0xFF))

        if not is_solid:
            br = build_to_rsec[bsi]
            rb = uf_find(bsi)
            f_mv = sec_door_id[fsi] or sec_lift_id[fsi]
            b_mv = sec_door_id[bsi] or sec_lift_id[bsi]
            # Strip invisible portals between merged identical sectors ONLY!
            if not f_mv and not b_mv and rf == rb:
                continue
            bsec_out = br
        else:
            bsec_out = 0xFF

        seg_len = int(math.hypot(x1 - x0, y1 - y0))
        if not is_solid and (sec_door_id[bsi] or sec_door_id[fsi]):
            mat = TEX_DOOR if sec_door_id[bsi] else TEX_DOORTRAK
        elif not is_solid and (sec_lift_id[bsi] or sec_lift_id[fsi]):
            mat = TEX_LIFT
        elif fsi in mirror_front_secs or fsi in mirror_dummy_secs:
            mat = TEX_MIRROR if (not is_solid and bsi in mirror_dummy_secs) else TEX_BATH_TILE
        elif not is_solid:
            ff, fc = sec_fl[fsi], sec_cl[fsi]
            bf, bc = sec_fl[bsi], sec_cl[bsi]
            if bf > ff and (bf - ff) <= 4:
                mat = TEX_STEP
            elif bf > ff and (bf - ff) <= 12:
                mat = TEX_CRATE
            elif bf > ff:
                mat = TEX_BRICK
            elif bc < fc and (sec_sky[fsi] or sec_sky[bsi]):
                mat = TEX_WINDOW
            elif bc < fc:
                mat = TEX_NEON if ((fsi + wi) % 4 == 0) else TEX_CONCRETE
            else:
                mat = TEX_CONCRETE
        else:
            if seg_len <= 10:
                mat = TEX_SUPPORT
            elif sec_sky[fsi]:
                mat = TEX_ROOFWALL if (sec_fl[fsi] > 4) else (TEX_NEON if (wi % 5 == 0) else TEX_BRICK)
            elif 450 <= sec_cx[fsi] <= 900 and -1950 <= sec_cy[fsi] <= -1350:
                mat = TEX_SCREEN if (wi % 6 == 0) else TEX_THEATER
            elif sec_cl[fsi] - sec_fl[fsi] <= 10:
                mat = TEX_VENT
            else:
                mat = [TEX_BRICK, TEX_CONCRETE, TEX_CRATE, TEX_NEON, TEX_ROOFWALL, TEX_THEATER][fsi % 6]

        pflags = 0
        if sec_sky[fsi]:
            pflags |= 0x01
        if bsec_out != 0xFF:
            pflags |= 0x08

        # Store merged spatial sector ID `rf` in orig_fsec so BSP separates distinct rooms accurately!
        raw_segs.append(SegRec(x0, y0, x1, y1, fr, bsec_out, mat, pflags, rf))

    # Merge strictly collinear consecutive segments sharing identical (orig_fsec, fsec, bsec, pflags)
    changed = True
    while changed:
        changed = False
        by_start: dict[tuple[int, int, int, int, int, int], list[int]] = {}
        for idx, s in enumerate(raw_segs):
            by_start.setdefault((s.x0, s.y0, s.orig_fsec, s.fsec, s.bsec, s.pflags), []).append(idx)
        merged_away = set()
        for idx, s in enumerate(raw_segs):
            if idx in merged_away:
                continue
            key = (s.x1, s.y1, s.orig_fsec, s.fsec, s.bsec, s.pflags)
            cands = by_start.get(key)
            if not cands:
                continue
            dx1, dy1 = s.x1 - s.x0, s.y1 - s.y0
            for nxt in cands:
                if nxt == idx or nxt in merged_away:
                    continue
                t = raw_segs[nxt]
                dx2, dy2 = t.x1 - t.x0, t.y1 - t.y0
                if (dx1 * dy2 - dy1 * dx2 == 0) and (dx1 * dx2 + dy1 * dy2) > 0:
                    s.x1, s.y1 = t.x1, t.y1
                    merged_away.add(nxt)
                    changed = True
                    break
        if merged_away:
            raw_segs = [s for i, s in enumerate(raw_segs) if i not in merged_away]

    # Build true single-sector convex BSP (ROR-aware) fitting <= 1024 verts & <= 16,200 B online arena!
    best_tree = None
    best_data = None
    for convex_tol in (2.0, 4.0, 6.0):
        tree = build_bsp_tree(raw_segs, ror_pairs, convex_tol=convex_tol)
        verts_map: dict[tuple[int, int], int] = {}
        verts_list: list[tuple[int, int]] = []
        nodes9: list[tuple[int, int, int, int, int, int, int]] = []
        leaf_ofs: list[int] = []
        leaf_sec: list[int] = []
        segs6: list[tuple[int, int, int, int, int, int]] = []

        def get_v(x: int, y: int) -> int:
            k = (x, y)
            idx = verts_map.get(k)
            if idx is None:
                idx = len(verts_list)
                verts_map[k] = idx
                verts_list.append(k)
            return idx

        def emit(node) -> int:
            is_leaf, payload = node
            if is_leaf:
                lidx = len(leaf_sec)
                leaf_ofs.append(len(segs6))
                # Single-sector leaf (or lower-floor sector in a stacked ROR leaf)
                if payload:
                    best_s = min(payload, key=lambda s: sec_fl[s.orig_fsec])
                    fsec_id = best_s.fsec
                else:
                    fsec_id = 0
                leaf_sec.append(fsec_id)
                for s in payload:
                    v0 = get_v(s.x0, s.y0)
                    v1 = get_v(s.x1, s.y1)
                    v_hi = ((v0 >> 8) & 3) | (((v1 >> 8) & 3) << 2) | ((s.pflags & 0x0F) << 4)
                    segs6.append((v0 & 0xFF, v1 & 0xFF, v_hi, s.fsec, s.bsec, s.mat))
                return 0x800 | (lidx & 0x7FF)
            px, py, ndx, ndy, c0t, c1t = payload
            c0 = emit(c0t)
            c1 = emit(c1t)
            nidx = len(nodes9)
            c_hi = ((c0 >> 8) & 0x0F) | (((c1 >> 8) & 0x0F) << 4)
            nodes9.append((px, py, ndx, ndy, c0 & 0xFF, c1 & 0xFF, c_hi))
            return nidx

        root = emit(tree)
        leaf_ofs.append(len(segs6))
        geom_sz = len(verts_list) * 4 + len(nodes9) * 9 + len(leaf_ofs) * 2 + len(segs6) * 6 + len(sectors4) * 4
        if len(verts_list) <= 1024 and len(nodes9) <= 2047 and len(leaf_sec) <= 2047:
            best_tree = (root, verts_list, nodes9, leaf_ofs, leaf_sec, segs6, geom_sz)
            if geom_sz <= 16150:
                break
        best_data = (root, verts_list, nodes9, leaf_ofs, leaf_sec, segs6, geom_sz)

    if best_tree is None:
        raise RuntimeError(f"E1L1 BSP exceeded 1024 verts: {len(best_data[1])} verts, {best_data[6]} B")
    bsp_root, verts_list, nodes9, leaf_ofs, leaf_sec, segs6, _ = best_tree

    # Doors (all 9 Build doors using true build_door_sector -> render sector ID)
    doors: list[tuple[int, int, int, int]] = []
    for di, dcfg in enumerate(doors_cfg_raw):
        fl_z = clamp_s8(dcfg[1])
        cl_z = clamp_s8(dcfg[2])
        op_z = clamp_s8(dcfg[3])
        rsec = door_rsec[di]
        doors.append((rsec, fl_z, cl_z, op_z))
        # Ensure initial closed height matches closed_z
        s = sectors4[rsec]
        sectors4[rsec] = (s[0], cl_z, s[2], s[3])

    # Door USE triggers from build_door_uses (point -> tiny 16-unit cross-segment trigger)
    door_trigs: list[tuple[int, int, int, int, int]] = []
    for ux, uy, mask in door_uses_raw:
        hx, hy = ux >> 1, uy >> 1
        # Decode bitmask to door index (first set bit)
        did = 0
        for b in range(len(doors)):
            if mask & (1 << b):
                did = b
                break
        door_trigs.append((hx - 8, hy, hx + 8, hy, did))

    # Lifts (both Build lotag-17 floor elevators, toggle mode flags=1)
    lifts: list[tuple[int, int, int, int]] = []
    for li, lcfg in enumerate(lifts_cfg_raw):
        top_z = clamp_s8(lcfg[1])
        bot_z = clamp_s8(lcfg[2])
        rsec = lift_rsec[li]
        lifts.append((rsec, bot_z, top_z, 1))
        s = sectors4[rsec]
        sectors4[rsec] = (bot_z, s[1], s[2], s[3])

    lift_trigs: list[tuple[int, int, int, int, int]] = []
    for lx, ly, lid in lift_uses_raw:
        hx, hy = lx >> 1, ly >> 1
        lift_trigs.append((hx - 10, hy, hx + 10, hy, lid))

    # Build SE7 transports (half-Doom XY, world Z = z << 2)
    transports: list[tuple[int, int, int, int, int]] = []
    for ti, tr in enumerate(transports_raw):
        _, tx, ty, tz, pair = tr
        can_enter = 1 if (transport_entry_mask & (1 << ti)) else 0
        transports.append((tx >> 1, ty >> 1, tz * 4, pair, can_enter))

    # Build Mirrors (half-Doom XY)
    mirrors: list[tuple[int, int, int, int, int]] = []
    for x1, y1, x2, y2, front_s, mir_s, ax in mirrors_raw:
        # Determine which side of mirror plane is source (front sector centroid)
        hx1, hy1, hx2, hy2 = x1 >> 1, y1 >> 1, x2 >> 1, y2 >> 1
        fcx, fcy = sec_cx[front_s], sec_cy[front_s]
        pos_side = (fcy >= hy1) if ax == 0 else (fcx >= hx1)
        ax_byte = (ax & 0x7F) | (0x80 if pos_side else 0)
        mirrors.append((hx1, hy1, hx2, hy2, ax_byte))

    # Build Security Cameras (half-Doom XY, world Z = z << 2, yaw16 = angle8 << 8)
    cameras: list[tuple[int, int, int, int]] = []
    for cam_x, cam_y, cam_sec, cam_z, cam_ang in cams_raw[:8]:
        cameras.append((cam_x >> 1, cam_y >> 1, cam_z * 4, (cam_ang & 0xFF) << 8))

    # Build Viewscreens (half-Doom XY)
    viewscreens: list[tuple[int, int]] = []
    for vx, vy, vsec, vz, vang in views_raw[:8]:
        viewscreens.append((vx >> 1, vy >> 1))

    # Deathmatch Starts (half-Doom XY + angle8)
    dm_starts: list[tuple[int, int, int]] = []
    for dx, dy, dang in dm_raw:
        dm_starts.append((dx >> 1, dy >> 1, dang & 0xFF))
    # Also add main-street/theater DM starts so 4P online deathmatch spans the iconic city block!
    extra_dm = [
        (575 >> 1, -2599 >> 1, 192),   # Alley bottom of shaft
        (1156 >> 1, -3008 >> 1, 64),   # Cinema lobby
        (1640 >> 1, -2900 >> 1, 128),  # Street front
        (986 >> 1, -3710 >> 1, 0),     # Back alley / arcade
    ]
    for ex, ey, ea in extra_dm:
        if len(dm_starts) < 11:
            dm_starts.append((ex, ey, ea))

    # Strategic E1L1 Deathmatch Pickups (placed at known valid E1L1 landmarks!)
    pickups: list[tuple[int, int, int, int]] = [
        ((-1826 >> 1) + 20, (-448 >> 1) - 10, PICKUP_SHOTGUN, 0),   # Start rooftop shotgun
        ((-1916 >> 1),      (-417 >> 1),      PICKUP_JETPACK, 0),   # Rooftop jetpack!
        ((575 >> 1) + 12,   (-2599 >> 1),     PICKUP_CHAINGUN, 0),  # Alley ripper chaingun
        ((1156 >> 1),       (-3008 >> 1),     PICKUP_ROCKET, 0),    # Theater lobby RPG
        ((1640 >> 1),       (-2900 >> 1),     PICKUP_ARMOR, 0),     # Street armor
        ((1216 >> 1),       (-3764 >> 1),     PICKUP_PLASMA, 0),    # Auditorium shrinker/plasma
        ((1588 >> 1),       (-2448 >> 1),     PICKUP_MEDIPACK, 0),  # Bathroom portable medipack
        ((986 >> 1),        (-3710 >> 1),     PICKUP_RAIL, 0),      # Back alley railgun
        ((910 >> 1),        (-3310 >> 1),     PICKUP_SHELLS, 0),    # Cinema shells
        ((1450 >> 1),       (-2970 >> 1),     PICKUP_ROCKETS, 0),   # Street rockets
        ((1736 >> 1),       (-2616 >> 1),     PICKUP_MEDI, 0),      # Restroom medkit
        ((356 >> 1),        (-3064 >> 1),     PICKUP_MEGA, 0),      # Upper terrace mega-armor
        ((1380 >> 1),       (-2828 >> 1),     PICKUP_CELLS, 0),     # Arcade cells
        ((50 >> 1),         (-2976 >> 1),     PICKUP_BULLETS, 0),   # Fire escape bullets
    ]

    spawn_x = defs["DOOM_SPAWN_X"] >> 1
    spawn_y = defs["DOOM_SPAWN_Y"] >> 1
    spawn_yaw = (defs["DOOM_SPAWN_ANGLE"] & 0xFF) << 8

    return pack_map_blob(
        code="E1L1",
        title="HOLLYWOOD",
        verts=verts_list,
        nodes9=nodes9,
        leaf_ofs=leaf_ofs,
        leaf_sec=leaf_sec,
        segs6=segs6,
        sectors4=sectors4,
        sec_hurt=sec_hurt,
        col_edges=col_edges,
        doors=doors,
        door_trigs=door_trigs,
        lifts=lifts,
        lift_trigs=lift_trigs,
        pickups=pickups,
        dm_starts=dm_starts,
        transports=transports,
        mirrors=mirrors,
        cameras=cameras,
        viewscreens=viewscreens,
        bsp_root=bsp_root,
        spawn_x=spawn_x,
        spawn_y=spawn_y,
        spawn_yaw=spawn_yaw,
        music_track=1,
        z_shift=2,
        flags=0x03,  # Build map + L.A. Night theme
    )


# =========================================================================
# Bonus Doom DM Maps (from maps/doom_map_*.h) -> Same UZDKPAK1 Format
# =========================================================================
def convert_doom_map(src_path: Path, code: str, title: str, music_track: int) -> tuple[bytes, dict]:
    text = src_path.read_text()
    defs = parse_defines(text)

    cx = defs["DOOM_MAP_CENTER_X"]
    cy = defs["DOOM_MAP_CENTER_Y"]
    prescale = defs.get("DOOM_RUNTIME_PRESCALE", 8)
    n_verts = defs["DOOM_VERTEX_COUNT"]
    n_segs = defs["DOOM_SEG_COUNT"]
    n_ss = defs["DOOM_SSECTOR_COUNT"]
    n_nodes = defs["DOOM_NODE_COUNT"]
    n_sectors = defs.get("DOOM_SECTOR_COUNT", 0)
    bsp_root_raw = defs["DOOM_BSP_ROOT"]
    line_vcount = defs.get("DOOM_LINE_VERTEX_COUNT", n_verts)

    v_rows = parse_struct_list(extract_array_body(text, "doom_vertices"))
    verts = []
    for b0, b1, b2 in v_rows:
        p = b0 | (b1 << 8) | (b2 << 16)
        verts.append(((cx + sign10(p) * prescale) >> 1, (cy + sign10(p >> 10) * prescale) >> 1))

    ss_raw = parse_int_list(extract_array_body(text, "doom_ssectors"))
    ss_first = [v & 0x7FF for v in ss_raw]
    ss_count = [v >> 11 for v in ss_raw]

    ss_sector_raw = parse_int_list(extract_array_body(text, "doom_ss_sector"))
    seg_rows = parse_struct_list(extract_array_body(text, "doom_segs"))

    # UzeDuke's maps/doom_map_*.h uses the Pass 26 compact DoomSeg format:
    # { vb0, vb1, vb2, ff, fc, bf, bc, flags, door_roles } (9 fields!)
    # Let's handle it directly and coalesce unique (ff, fc, door, lift, sky) into <= 220 render sectors!
    doors_raw = parse_struct_list(extract_array_body(text, "doom_doors")) if defs.get("DOOM_DOOR_COUNT", 0) > 0 else []
    lifts_raw = parse_struct_list(extract_array_body(text, "doom_lifts")) if defs.get("DOOM_LIFT_COUNT", 0) > 0 else []

    seg_to_ss = [0] * n_segs
    for ss_idx in range(n_ss):
        for k in range(ss_first[ss_idx], ss_first[ss_idx] + ss_count[ss_idx]):
            if k < n_segs:
                seg_to_ss[k] = ss_idx

    leaf_ofs = []
    ordered_segs = []
    for ss_idx in range(n_ss):
        leaf_ofs.append(len(ordered_segs))
        for k in range(ss_first[ss_idx], ss_first[ss_idx] + ss_count[ss_idx]):
            ordered_segs.append(k)
    leaf_ofs.append(len(ordered_segs))

    # Build deduplicated render sectors from DoomSeg front/back heights + door/lift roles
    rsec_map: dict[tuple, int] = {}
    sectors4: list[tuple[int, int, int, int]] = []
    sec_hurt: list[int] = []
    door_rsec: dict[int, int] = {}
    lift_rsec: dict[int, int] = {}

    def get_rsec(fl: int, cl: int, did: int = 0, lid: int = 0, sky: bool = False) -> int:
        if did:
            key = ("D", did)
        elif lid:
            key = ("L", lid)
        else:
            key = ("S", fl, cl, sky)
        if key not in rsec_map:
            idx = len(sectors4)
            rsec_map[key] = idx
            if did:
                f_mat, c_mat, l4, sf = FLAT_METAL, FLAT_DOOR_CL, 12, 0
            elif lid:
                f_mat, c_mat, l4, sf = FLAT_LIFT_TOP, FLAT_DARK_CL, 13, 0
            elif sky:
                f_mat, c_mat, l4, sf = FLAT_ASPHALT, FLAT_DARK_CL, 15, 0x01
            else:
                z = (idx * 7 + (fl & 3)) % 4
                f_mat = [FLAT_SIDEWALK, FLAT_METAL, FLAT_CARPET, FLAT_ROOF][z]
                c_mat = [FLAT_CEIL_LIT, FLAT_DARK_CL, FLAT_CEIL_LIT, FLAT_DARK_CL][z]
                l4, sf = 13, 0
            sectors4.append((clamp_s8(fl), clamp_s8(cl), (f_mat & 0x0F) | ((c_mat & 0x0F) << 4), (l4 & 0x0F) | ((sf & 0x0F) << 4)))
            sec_hurt.append(0)
        idx = rsec_map[key]
        if did:
            door_rsec[did] = idx
        if lid:
            lift_rsec[lid] = idx
        return idx

    # Pre-register all doors & lifts
    doors = []
    for di, d in enumerate(doors_raw[:MAX_DOORS]):
        rsec = get_rsec(d[1], d[2], did=di + 1)
        doors.append((rsec, clamp_s8(d[1]), clamp_s8(d[2]), clamp_s8(d[3])))
    lifts = []
    for li, l in enumerate(lifts_raw[:MAX_LIFTS]):
        rsec = get_rsec(l[2], l[1] + 16, lid=li + 1)
        lifts.append((rsec, clamp_s8(l[2]), clamp_s8(l[1]), 0))

    # Decode segs
    segs6 = []
    ss_fsec = [0] * n_ss
    raw_seg_xy = []
    for i, row in enumerate(seg_rows):
        vb0, vb1, vb2 = row[0], row[1], row[2]
        p = vb0 | (vb1 << 8) | (vb2 << 16)
        v0 = p & 0x3FF
        v1 = (p >> 10) & 0x3FF
        raw_seg_xy.append((v0, v1))

    for orig_i in ordered_segs:
        row = seg_rows[orig_i]
        vb0, vb1, vb2, ff, fc, bf, bc, flags, droles = row
        p = vb0 | (vb1 << 8) | (vb2 << 16)
        v0 = p & 0x3FF
        v1 = (p >> 10) & 0x3FF
        two_sided = (flags & 0x08) != 0
        f_door = droles & 0x0F
        b_door = (droles >> 4) & 0x0F
        lift_id = (flags >> 4) & 0x07
        lift_back = (flags & 0x80) != 0
        f_lift = lift_id if (lift_id and not lift_back) else 0
        b_lift = lift_id if (lift_id and lift_back) else 0
        is_sky = (fc >= 30)

        fsec = get_rsec(ff, fc, did=f_door, lid=f_lift, sky=is_sky)
        ss_fsec[seg_to_ss[orig_i]] = fsec
        if not two_sided:
            bsec = 0xFF
        else:
            bsec = get_rsec(bf, bc, did=b_door, lid=b_lift, sky=(bc >= 30))

        if b_door or f_door:
            mat = TEX_DOOR if b_door else TEX_DOORTRAK
        elif b_lift or f_lift:
            mat = TEX_LIFT
        elif two_sided:
            mat = TEX_STEP if (bf > ff and bf - ff <= 4) else TEX_CONCRETE
        else:
            mat = [TEX_BRICK, TEX_CONCRETE, TEX_NEON, TEX_THEATER, TEX_ROOFWALL, TEX_CRATE][fsec % 6]

        pf = (0x01 if is_sky else 0) | (0x02 if (flags & 0x02) else 0) | (0x04 if (flags & 0x04) else 0) | (0x08 if two_sided else 0)
        v_hi = ((v0 >> 8) & 3) | (((v1 >> 8) & 3) << 2) | ((pf & 0x0F) << 4)
        segs6.append((v0 & 0xFF, v1 & 0xFF, v_hi, fsec, bsec, mat))

    # Nodes
    node_rows = parse_struct_list(extract_array_body(text, "doom_nodes", prefer_last=True))
    nodes9 = []
    for nx, ny, ndx, ndy, cb0, cb1, cb2 in node_rows:
        p = cb0 | (cb1 << 8) | (cb2 << 16)
        l0, id0 = unpack_child10(p & 0x3FF)
        l1, id1 = unpack_child10((p >> 10) & 0x3FF)
        c0 = (0x800 if l0 else 0) | (id0 & 0x7FF)
        c1 = (0x800 if l1 else 0) | (id1 & 0x7FF)
        c_hi = ((c0 >> 8) & 0x0F) | (((c1 >> 8) & 0x0F) << 4)
        nx8, ny8 = norm_dir8(ndx, ndy)
        nodes9.append((nx >> 1, ny >> 1, nx8, ny8, c0 & 0xFF, c1 & 0xFF, c_hi))

    # Collision edges
    col_raw = parse_struct_list(extract_array_body(text, "doom_collision_edges"))
    col_edges = []
    for b0, b1, b2 in col_raw:
        p = b0 | (b1 << 8) | (b2 << 16)
        v0 = p & 0x3FF
        v1 = (p >> 10) & 0x3FF
        dc = (p >> 20) & 0x0F
        tag = (dc - 1) if dc else 0xFF
        if v0 < len(verts) and v1 < len(verts):
            col_edges.append((verts[v0][0], verts[v0][1], verts[v1][0], verts[v1][1], tag))

    # Door triggers
    door_trigs = []
    if defs.get("DOOM_DOOR_TRIGGER_COUNT", 0) > 0:
        for v0, v1, did in parse_struct_list(extract_array_body(text, "doom_door_triggers")):
            if v0 < len(verts) and v1 < len(verts) and did < len(doors):
                door_trigs.append((verts[v0][0], verts[v0][1], verts[v1][0], verts[v1][1], did))

    # Lift triggers
    lift_trigs = []
    if defs.get("DOOM_LIFT_TRIGGER_COUNT", 0) > 0:
        for v0, v1, lflags in parse_struct_list(extract_array_body(text, "doom_lift_triggers")):
            lid = lflags & 0x07
            if v0 < len(verts) and v1 < len(verts) and lid < len(lifts):
                lift_trigs.append((verts[v0][0], verts[v0][1], verts[v1][0], verts[v1][1], lid))

    # Pickups
    pickups = []
    if defs.get("DOOM_PICKUP_COUNT", 0) > 0:
        # Map Doom pickup kinds (0..15) to Duke pickup kinds
        kmap = [PICKUP_SHOTGUN, PICKUP_ROCKET, PICKUP_PLASMA, PICKUP_CHAINGUN,
                PICKUP_SHELLS, PICKUP_SHELLS, PICKUP_ROCKETS, PICKUP_ROCKETS,
                PICKUP_CELLS, PICKUP_CELLS, PICKUP_BULLETS, PICKUP_BULLETS,
                PICKUP_STIM, PICKUP_MEDI, PICKUP_ARMOR, PICKUP_MEGA]
        for px, py, pss, pkind in parse_struct_list(extract_array_body(text, "doom_pickups"))[:MAX_PICKUPS]:
            pickups.append((px >> 1, py >> 1, kmap[pkind & 15], 0))

    # DM starts
    dm_starts = []
    for dx, dy, dang in parse_struct_list(extract_array_body(text, "doom_dm_starts")):
        dm_starts.append((dx >> 1, dy >> 1, dang & 0xFF))

    bsp_root = (0x800 | (bsp_root_raw & 0x7FF)) if (bsp_root_raw & 0x8000) else (bsp_root_raw & 0x7FF)
    spawn_x = defs["DOOM_SPAWN_X"] >> 1
    spawn_y = defs["DOOM_SPAWN_Y"] >> 1
    spawn_yaw = (defs["DOOM_SPAWN_ANGLE"] & 0xFF) << 8

    return pack_map_blob(
        code=code,
        title=title,
        verts=verts,
        nodes9=nodes9,
        leaf_ofs=leaf_ofs,
        leaf_sec=ss_fsec,
        segs6=segs6,
        sectors4=sectors4,
        sec_hurt=sec_hurt,
        col_edges=col_edges,
        doors=doors,
        door_trigs=door_trigs,
        lifts=lifts,
        lift_trigs=lift_trigs,
        pickups=pickups,
        dm_starts=dm_starts,
        transports=[],
        mirrors=[],
        cameras=[],
        viewscreens=[],
        bsp_root=bsp_root,
        spawn_x=spawn_x,
        spawn_y=spawn_y,
        spawn_yaw=spawn_yaw,
        music_track=music_track,
        z_shift=2,
        flags=0x00,
    )


def build_pack(maps_dir: Path, music_dir: Path | None, out_dat: Path, bundle_uze: Path | None) -> None:
    entries: list[tuple[str, str, bytes, dict]] = []

    e1l1_path = maps_dir / "build_map_e1l1.h"
    blob, stats = convert_build_e1l1(e1l1_path)
    entries.append((stats["code"], stats["title"], blob, stats))

    for fname, code, title, mtrack in BONUS_DOOM_MAPS:
        p = maps_dir / fname
        if p.exists():
            blob, stats = convert_doom_map(p, code, title, mtrack)
            if stats["verts"] <= 1024 and stats["sectors"] <= MAX_SECTORS and stats["geom_arena"] <= 11800:
                entries.append((code, title, blob, stats))
            else:
                print(f"  [skip {code}: verts={stats['verts']}, secs={stats['sectors']}, geom={stats['geom_arena']}B]")

    music_tracks: list[tuple[str, bytes, int]] = []
    if music_dir and music_dir.exists():
        for p in sorted(music_dir.glob("track_*.adpcm"))[:8]:
            data = p.read_bytes()[:65536]
            if data:
                music_tracks.append((p.name, data, 3))

    hdr_size = 16
    map_dir_size = len(entries) * 32
    mus_dir_size = len(music_tracks) * 16
    cur_ofs = hdr_size + map_dir_size + mus_dir_size

    map_dir = bytearray()
    payload = bytearray()
    for code, title, blob, stats in entries:
        map_dir += struct.pack(
            "<8s16sII",
            code.encode("ascii")[:7].ljust(8, b"\0"),
            title.encode("ascii")[:15].ljust(16, b"\0"),
            cur_ofs,
            len(blob),
        )
        payload += blob
        cur_ofs += len(blob)
        print(f"  {code:5s} ({title:14s}): verts={stats['verts']:4d} nodes={stats['nodes']:3d} "
              f"segs={stats['segs']:4d} secs={stats['sectors']:3d} geom={stats['geom_arena']:5d}B "
              f"blob={stats['blob_bytes']:5d}B col={stats['col_edges']:4d}")

    mus_dir = bytearray()
    for mname, mdata, mdiv in music_tracks:
        mus_dir += struct.pack("<IIB7x", cur_ofs, len(mdata), mdiv)
        payload += mdata
        cur_ofs += len(mdata)
        print(f"  MUSIC {mname:22s}: {len(mdata):5d}B (div={mdiv})")

    pack_hdr = struct.pack("<8sHHI", b"UZDKPAK1", len(entries), len(music_tracks), cur_ofs)
    dat_bytes = pack_hdr + bytes(map_dir) + bytes(mus_dir) + bytes(payload)
    out_dat.write_bytes(dat_bytes)
    print(f"Wrote {out_dat} ({len(dat_bytes):,} bytes, {len(entries)} maps, {len(music_tracks)} music tracks)")

    if bundle_uze is not None:
        rom = bytearray(bundle_uze.read_bytes())
        if len(rom) > 61952:
            rom = rom[:61952]
        elif len(rom) < 61952:
            rom += b"\xFF" * (61952 - len(rom))
        fname_b = b"UZEDUKE.DAT\0"
        uzf_hdr = b"UZFILES1" + struct.pack("<HH", 1, 0) + fname_b + struct.pack("<I", len(dat_bytes))
        assert len(uzf_hdr) == 28
        trailer = uzf_hdr + dat_bytes
        struct.pack_into("<I", rom, 405, len(trailer))
        rom += trailer
        bundle_uze.write_bytes(rom)
        print(f"Bundled UZFILES1 into {bundle_uze} ({len(rom):,} bytes total)")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--maps-dir", type=Path, required=True)
    ap.add_argument("--music-dir", type=Path, default=None)
    ap.add_argument("--out-dat", type=Path, required=True)
    ap.add_argument("--bundle-uze", type=Path, default=None)
    args = ap.parse_args()
    build_pack(args.maps_dir, args.music_dir, args.out_dat, args.bundle_uze)


if __name__ == "__main__":
    main()
