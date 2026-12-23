#!/usr/bin/env python3
"""Build UZEDOOM.DAT (multi-map binary pack for SD Card -> 128 KiB SPI RAM + ESP8266 Arena)
and optionally bundle UZEDOOM.DAT into UZEDOOM.uze as a UZFILES1 trailer for web + hardware!

Binary layout of UZEDOOM.DAT:
  [UzPackHeader: 16 B]
      char     magic[8];    // "UZDMPAK1"
      uint16_t map_count;
      uint16_t flags;       // 0
      uint32_t total_bytes;
  [UzPackEntry[map_count]: 32 B each]
      char     code[8];     // e.g. "E1M1\0..."
      char     title[16];   // e.g. "HANGAR\0..."
      uint32_t offset;      // byte offset of UzMapBlob in UZEDOOM.DAT
      uint32_t size;        // byte length of UzMapBlob
  [UzMapBlob 0 .. map_count-1]:
      [UzMapHeader: 80 B]
      verts       (vert_count * 4 B)        -> ESP slot 0
      nodes       (node_count * 9 B)        -> ESP slot 1
      leaf_ofs    ((leaf_count + 1) * 2 B)  -> ESP slot 2
      leaf_sec    (leaf_count * 1 B)
      segs        (seg_count * 6 B)         -> ESP slot 3
      sectors     (sector_count * 4 B)      -> ESP slot 4
      sec_hurt    (sector_count * 1 B)
      col_edges   (col_edge_count * 9 B)    // self-contained {x0,y0,x1,y1,door}
      doors       (door_count * 4 B)
      door_trigs  (door_trig_count * 9 B)   // self-contained {x0,y0,x1,y1,id}
      lifts       (lift_count * 4 B)
      lift_trigs  (lift_trig_count * 9 B)   // self-contained {x0,y0,x1,y1,id}
      pickups     (pickup_count * 6 B)
      dm_starts   (dm_start_count * 5 B)
"""

import argparse
import math
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gen_uzedoom_map as gm

CURATED_MAPS = [
    ("doom_map_e1m1.h",  "E1M1",  "HANGAR"),
    ("doom_map_e1m2.h",  "E1M2",  "NUCLEAR PLANT"),
    ("doom_map_e1m3.h",  "E1M3",  "TOXIN REFINERY"),
    ("doom_map_e1m4.h",  "E1M4",  "COMMAND CTRL"),
    ("doom_map_e1m5.h",  "E1M5",  "PHOBOS LAB"),
    ("doom_map_e1m6.h",  "E1M6",  "CENTRAL PROC"),
    ("doom_map_e1m7.h",  "E1M7",  "COMPUTER STN"),
    ("doom_map_e1m8.h",  "E1M8",  "PHOBOS ANOMALY"),
    ("doom_map_map02.h", "MAP02", "UNDERHALLS"),
    ("doom_map_map07.h", "MAP07", "DEAD SIMPLE"),
    ("doom_map_map08.h", "MAP08", "TRICKS N TRAPS"),
    ("doom_map_dw501.h", "DW501", "DWANGO5 DM01"),
    ("doom_map_dw502.h", "DW502", "DWANGO5 DM02"),
    ("doom_map_gdm01.h", "GDM01", "GOTHIC DM 01"),
    ("doom_map_gdm03.h", "GDM03", "GOTHIC DM 03"),
]

MAX_SECTORS = 200
MAX_DOORS   = 24
MAX_LIFTS   = 8
MAX_PICKUPS = 80


def convert_to_blob(src_path: Path, code: str, title: str) -> tuple[bytes, dict]:
    text = src_path.read_text()
    defs = gm.parse_defines(text)

    cx = defs["DOOM_MAP_CENTER_X"]
    cy = defs["DOOM_MAP_CENTER_Y"]
    prescale = defs.get("DOOM_RUNTIME_PRESCALE", 8)
    n_verts = defs["DOOM_VERTEX_COUNT"]
    n_segs = defs["DOOM_SEG_COUNT"]
    n_ss = defs["DOOM_SSECTOR_COUNT"]
    n_nodes = defs["DOOM_NODE_COUNT"]
    n_sectors = defs["DOOM_SECTOR_COUNT"]
    bsp_root = defs["DOOM_BSP_ROOT"]
    line_vcount = defs.get("DOOM_LINE_VERTEX_COUNT", n_verts)
    spawn_x = defs["DOOM_SPAWN_X"]
    spawn_y = defs["DOOM_SPAWN_Y"]
    spawn_ang = defs["DOOM_SPAWN_ANGLE"]

    v_rows = gm.parse_struct_list(gm.extract_array_body(text, "doom_vertices"))
    assert len(v_rows) == n_verts
    verts = []
    for b0, b1, b2 in v_rows:
        p = b0 | (b1 << 8) | (b2 << 16)
        vx_ps = gm.sign10(p)
        vy_ps = gm.sign10(p >> 10)
        verts.append(((cx + vx_ps * prescale) >> 1, (cy + vy_ps * prescale) >> 1))

    ss_raw = gm.parse_int_list(gm.extract_array_body(text, "doom_ssectors"))
    assert len(ss_raw) == n_ss
    ss_first = [v & 0x7FF for v in ss_raw]
    ss_count = [v >> 11 for v in ss_raw]

    ss_sector = gm.parse_int_list(gm.extract_array_body(text, "doom_ss_sector"))
    assert len(ss_sector) == n_ss
    sec_prof_id = gm.parse_int_list(gm.extract_array_body(text, "doom_sector_profile_id"))
    assert len(sec_prof_id) == n_sectors and n_sectors <= MAX_SECTORS
    ss_profiles = gm.parse_struct_list(gm.extract_array_body(text, "doom_ss_profiles"))
    dyn_movers = gm.parse_int_list(gm.extract_array_body(text, "doom_ss_profile_mover"))
    dyn_count = defs.get("DOOM_SS_DYNAMIC_PROFILE_COUNT", len(dyn_movers))

    def mover_for_profile(pi: int) -> int:
        return dyn_movers[pi] if pi < dyn_count else 0

    seg_rows = gm.parse_struct_list(gm.extract_array_body(text, "doom_segs"))
    assert len(seg_rows) == n_segs
    seg_states = gm.parse_struct_list(gm.extract_array_body(text, "doom_seg_states"))

    seg_to_ss = [0] * n_segs
    for ss_idx in range(n_ss):
        f, c = ss_first[ss_idx], ss_count[ss_idx]
        for k in range(f, f + c):
            if k < n_segs:
                seg_to_ss[k] = ss_idx

    new_segs_orig_idx = []
    leaf_ofs = []
    for ss_idx in range(n_ss):
        leaf_ofs.append(len(new_segs_orig_idx))
        f, c = ss_first[ss_idx], ss_count[ss_idx]
        for k in range(f, f + c):
            new_segs_orig_idx.append(k)
    leaf_ofs.append(len(new_segs_orig_idx))

    prof_to_sec = {}
    for sec_id in range(n_sectors):
        prof_to_sec.setdefault(sec_prof_id[sec_id], sec_id)

    edge_front_sec = {}
    raw_seg_info = []
    sec_is_sky = [False] * n_sectors
    for i, (vb0, vb1, vb2, sti) in enumerate(seg_rows):
        p = vb0 | (vb1 << 8) | (vb2 << 16)
        v0 = p & 0x3FF
        v1 = (p >> 10) & 0x3FF
        pi_back, sf = seg_states[sti][0], seg_states[sti][1]
        flags4 = sf & 0x0F
        rflags = (sf >> 4) | (0x10 if (p & 0x100000) else 0)
        fsec = ss_sector[seg_to_ss[i]]
        if rflags & 0x01:
            sec_is_sky[fsec] = True
        edge_front_sec[(v0, v1)] = fsec
        raw_seg_info.append((v0, v1, fsec, pi_back, flags4, rflags))

    sec_xs = [[] for _ in range(n_sectors)]
    sec_ys = [[] for _ in range(n_sectors)]
    for v0, v1, fsec, _, _, _ in raw_seg_info:
        sec_xs[fsec].extend([verts[v0][0], verts[v1][0]])
        sec_ys[fsec].extend([verts[v0][1], verts[v1][1]])

    sec_door = [0] * n_sectors
    sec_lift = [0] * n_sectors
    sec_hurt = [0] * n_sectors
    sectors4 = []

    for sec_id in range(n_sectors):
        pi = sec_prof_id[sec_id]
        fl_ps, cl_ps = ss_profiles[pi]
        fl_ps = fl_ps if fl_ps < 128 else fl_ps - 256
        cl_ps = cl_ps if cl_ps < 128 else cl_ps - 256
        mv = mover_for_profile(pi)
        door_id = mv & 0x0F
        lift_id = (mv >> 4) & 0x07
        hurt = (mv >> 7) & 1
        sec_door[sec_id] = door_id
        sec_lift[sec_id] = lift_id
        sec_hurt[sec_id] = hurt

        height_ps = cl_ps - fl_ps
        sx_avg = sum(sec_xs[sec_id]) / len(sec_xs[sec_id]) if sec_xs[sec_id] else 0
        sy_avg = sum(sec_ys[sec_id]) / len(sec_ys[sec_id]) if sec_ys[sec_id] else 0

        if sec_is_sky[sec_id]:
            if code == "E1M1" and fl_ps <= -10:
                f_mat = gm.FLAT_WATER
                sec_hurt[sec_id] = 0
            else:
                f_mat = gm.FLAT_BROWN_FL if fl_ps < 0 else gm.FLAT_TILE_GRY
            c_mat = gm.FLAT_CEIL_TEC
            light4 = 15
            sflags = 0x01
        elif hurt:
            f_mat, c_mat, light4, sflags = gm.FLAT_NUKAGE, gm.FLAT_DARK_CL, 13, 0
        elif door_id:
            f_mat, c_mat, light4, sflags = gm.FLAT_HEX_MTL, gm.FLAT_DOOR_CL, 12, 0
        elif lift_id:
            f_mat, c_mat, light4, sflags = gm.FLAT_LIFT_TOP, gm.FLAT_DARK_CL, 13, 0
        elif code == "E1M1" and fl_ps == 0 and cl_ps >= 8 and 380 < sx_avg < 700 and sy_avg < -1500:
            f_mat, c_mat, light4, sflags = gm.FLAT_CARPET_B, gm.FLAT_CEIL_LIT, 15, 0
        elif height_ps <= 10:
            f_mat, c_mat, light4, sflags = gm.FLAT_STEP_TOP, gm.FLAT_DARK_CL, 11, 0
        else:
            zone = (sec_id * 7 + (fl_ps & 3)) % 5
            if zone == 0:
                f_mat, c_mat, light4 = gm.FLAT_TILE_GRY, gm.FLAT_CEIL_TEC, 13
            elif zone == 1:
                f_mat, c_mat, light4 = gm.FLAT_HEX_MTL, gm.FLAT_CEIL_LIT, 14
            elif zone == 2:
                f_mat, c_mat, light4 = gm.FLAT_CARPET_B, gm.FLAT_CEIL_TEC, 13
            elif zone == 3:
                f_mat, c_mat, light4 = gm.FLAT_TILE_GRY, gm.FLAT_DARK_CL, 11
            else:
                f_mat, c_mat, light4 = gm.FLAT_BROWN_FL, gm.FLAT_CEIL_TEC, 12
            sflags = 0

        fc_mat = (f_mat & 0x0F) | ((c_mat & 0x0F) << 4)
        light_flags = (light4 & 0x0F) | ((sflags & 0x0F) << 4)
        sectors4.append((fl_ps, cl_ps, fc_mat, light_flags))

    segs6 = []
    for orig_i in new_segs_orig_idx:
        v0, v1, fsec, pi_back, flags4, rflags = raw_seg_info[orig_i]
        if (flags4 & 0x08) == 0:
            bsec = 0xFF
        else:
            bsec = edge_front_sec.get((v1, v0), prof_to_sec.get(pi_back, 0xFF))
            if bsec == fsec and (v1, v0) not in edge_front_sec:
                for cand in range(n_sectors):
                    if cand != fsec and sec_prof_id[cand] == pi_back:
                        bsec = cand
                        break
            if bsec != 0xFF and (rflags & 0x02):
                sec_is_sky[bsec] = True
                fl_ps, cl_ps, fc_mat, lf = sectors4[bsec]
                sectors4[bsec] = (fl_ps, cl_ps, fc_mat, (lf & 0x0F) | 0x10)

        x0, y0 = verts[v0]
        x1, y1 = verts[v1]
        seg_len = int(math.hypot(x1 - x0, y1 - y0))
        if (bsec != 0xFF and sec_door[bsec]) or sec_door[fsec]:
            mat = gm.TEX_DOOR if (bsec != 0xFF and sec_door[bsec]) else gm.TEX_DOORTRAK
        elif (bsec != 0xFF and sec_lift[bsec]) or sec_lift[fsec]:
            mat = gm.TEX_LIFT
        elif sec_hurt[fsec] or (bsec != 0xFF and sec_hurt[bsec]):
            mat = gm.TEX_NUKAGE_W
        elif bsec != 0xFF:
            f_fl, f_cl = sectors4[fsec][0], sectors4[fsec][1]
            b_fl, b_cl = sectors4[bsec][0], sectors4[bsec][1]
            if b_fl > f_fl and (b_fl - f_fl) <= 3:
                mat = gm.TEX_STEP
            elif sec_is_sky[fsec] or sec_is_sky[bsec]:
                mat = gm.TEX_WINDOW
            elif b_cl < f_cl:
                mat = gm.TEX_METAL
            else:
                mat = gm.TEX_STARTAN
        else:
            if seg_len <= 16:
                mat = gm.TEX_SUPPORT
            elif sec_is_sky[fsec]:
                mat = gm.TEX_BROWN
            else:
                mat = [gm.TEX_COMP, gm.TEX_STARTAN, gm.TEX_STONE, gm.TEX_PIPE,
                       gm.TEX_BRICK_GRY, gm.TEX_METAL,
                       gm.TEX_RED_TECH if (orig_i % 5 == 0) else gm.TEX_STARTAN][fsec % 7]

        pflags = 0
        if rflags & 0x04: pflags |= 0x01
        if v0 >= line_vcount or (flags4 & 0x02): pflags |= 0x02
        if v1 >= line_vcount or (flags4 & 0x04): pflags |= 0x04
        if bsec != 0xFF: pflags |= 0x08

        v_hi_flags = ((v0 >> 8) & 3) | (((v1 >> 8) & 3) << 2) | ((pflags & 0x0F) << 4)
        segs6.append((v0 & 0xFF, v1 & 0xFF, v_hi_flags, fsec, bsec, mat))

    node_rows = gm.parse_struct_list(gm.extract_array_body(text, "doom_nodes", prefer_last=True))
    assert len(node_rows) == n_nodes and len(node_rows[0]) == 7
    nodes9 = []
    for nx, ny, ndx, ndy, cb0, cb1, cb2 in node_rows:
        p = cb0 | (cb1 << 8) | (cb2 << 16)
        l0, id0 = gm.unpack_child10(p & 0x3FF)
        l1, id1 = gm.unpack_child10((p >> 10) & 0x3FF)
        c0 = (0x800 if l0 else 0) | (id0 & 0x7FF)
        c1 = (0x800 if l1 else 0) | (id1 & 0x7FF)
        c_hi = ((c0 >> 8) & 0x0F) | (((c1 >> 8) & 0x0F) << 4)
        nodes9.append((nx >> 1, ny >> 1, ndx, ndy, c0 & 0xFF, c1 & 0xFF, c_hi))

    col_raw = gm.parse_int_list(gm.extract_array_body(text, "doom_collision_edges"))
    col_edges = []
    for ep in col_raw:
        orig_seg = ep & 0x7FF
        dc = ep >> 11
        door = (dc - 1) if dc else 0xFF
        v0, v1, fsec, pi_back, flags4, _ = raw_seg_info[orig_seg]
        # Tag 2-sided portal edges touching a lift sector with (0x80 | lift_idx) so
        # lowering walls/lifts (e.g. E1M8 start, E1M1 zigzag, MAP07) become walkable & shootable!
        if door == 0xFF and (flags4 & 0x08):
            bsec = edge_front_sec.get((v1, v0), prof_to_sec.get(pi_back, 0xFF))
            if bsec == fsec and (v1, v0) not in edge_front_sec:
                for cand in range(n_sectors):
                    if cand != fsec and sec_prof_id[cand] == pi_back:
                        bsec = cand
                        break
            lid = sec_lift[fsec] if sec_lift[fsec] else (sec_lift[bsec] if bsec != 0xFF else 0)
            if 1 <= lid <= MAX_LIFTS:
                door = 0x80 | (lid - 1)
        x0, y0 = verts[v0]
        x1, y1 = verts[v1]
        col_edges.append((x0, y0, x1, y1, door))

    door_rows = gm.parse_struct_list(gm.extract_array_body(text, "doom_doors"))
    door_trig_rows = gm.parse_struct_list(gm.extract_array_body(text, "doom_door_triggers"))
    doors = []
    for d_idx, (fl, closed, opened) in enumerate(door_rows[:MAX_DOORS]):
        d_secs = [s for s in range(n_sectors) if sec_door[s] == d_idx + 1]
        doors.append((fl, closed, opened, d_secs[0] if d_secs else 0xFF))

    trig_exc_rows = gm.parse_struct_list(gm.extract_array_body(text, "doom_trigger_line_exceptions"))
    def decode_trig_xy(ref: int):
        if ref & 0x0800:
            ei = ref & 0x07FF
            b0, b1, b2 = trig_exc_rows[ei]
            p = b0 | (b1 << 8) | (b2 << 16)
            v0, v1 = p & 0x3FF, (p >> 10) & 0x3FF
        else:
            si = ref & 0x07FF
            v0, v1 = raw_seg_info[si][0], raw_seg_info[si][1]
            if ref & 0x1000:
                v0, v1 = v1, v0
        return verts[v0][0], verts[v0][1], verts[v1][0], verts[v1][1]

    door_trigs = []
    for ref, d_id in door_trig_rows:
        if d_id < len(doors):
            x0, y0, x1, y1 = decode_trig_xy(ref)
            door_trigs.append((x0, y0, x1, y1, d_id & 0xFF))

    lift_rows = gm.parse_struct_list(gm.extract_array_body(text, "doom_lifts"))
    lift_trig_rows = gm.parse_struct_list(gm.extract_array_body(text, "doom_lift_triggers"))
    lifts = []
    for l_idx, (top, bot, flags) in enumerate(lift_rows[:MAX_LIFTS]):
        l_secs = [s for s in range(n_sectors) if sec_lift[s] == l_idx + 1]
        lifts.append((top, bot, l_secs[0] if l_secs else 0xFF, flags & 0xFF))

    lift_trigs = []
    for ref, flags in lift_trig_rows:
        x0, y0, x1, y1 = decode_trig_xy(ref)
        lift_trigs.append((x0, y0, x1, y1, flags & 0xFF))

    pickup_rows = gm.parse_struct_list(gm.extract_array_body(text, "doom_pickups"))
    pickup_ss_hi = gm.parse_int_list(gm.extract_array_body(text, "doom_pickup_ss_hi"))
    pickups = []
    for pid, (b0, b1, b2, sslo) in enumerate(pickup_rows[:MAX_PICKUPS]):
        p = b0 | (b1 << 8) | (b2 << 16)
        px_ps = gm.sign10(p)
        py_ps = gm.sign10(p >> 10)
        fx = (cx + px_ps * prescale) >> 1
        fy = (cy + py_ps * prescale) >> 1
        kind = (b2 >> 4) & 0x0F
        ss_hi = (pickup_ss_hi[pid >> 3] >> (pid & 7)) & 1 if pickup_ss_hi else 0
        ss_id = sslo | (ss_hi << 8)
        sec_id = ss_sector[ss_id] if ss_id < n_ss else 0
        pickups.append((fx, fy, kind, sec_id))

    dm_rows = gm.parse_struct_list(gm.extract_array_body(text, "doom_dm_starts"))
    dm_starts = [(x >> 1, y >> 1, ang & 0xFF) for x, y, ang in dm_rows[:16]]
    if not dm_starts:
        dm_starts = [(spawn_x >> 1, spawn_y >> 1, spawn_ang & 0xFF)]

    # Pack binary payload sections
    def to_i8(v: int) -> int:
        v = v & 0xFF
        return v - 256 if v >= 128 else v

    def norm_dir8(dx: int, dy: int) -> tuple[int, int]:
        while abs(dx) > 127 or abs(dy) > 127:
            dx = int(dx / 2)
            dy = int(dy / 2)
        return max(-127, min(127, dx)), max(-127, min(127, dy))

    b_verts      = b"".join(struct.pack("<hh", x, y) for x, y in verts)
    b_nodes      = b"".join(struct.pack("<hhbbBBB", x, y, *norm_dir8(dx, dy), c0, c1, ch) for x, y, dx, dy, c0, c1, ch in nodes9)
    b_leaf_ofs   = b"".join(struct.pack("<H", v) for v in leaf_ofs)
    b_leaf_sec   = bytes(ss_sector)
    b_segs       = b"".join(struct.pack("<BBBBBB", a, b, c, d, e, f) for a, b, c, d, e, f in segs6)
    b_sectors    = b"".join(struct.pack("<bbBB", to_i8(fl), to_i8(cl), fc, lf) for fl, cl, fc, lf in sectors4)
    b_sec_hurt   = bytes(sec_hurt)
    b_col_edges  = b"".join(struct.pack("<hhhhB", x0, y0, x1, y1, d) for x0, y0, x1, y1, d in col_edges)
    b_doors      = b"".join(struct.pack("<bbbB", to_i8(fl), to_i8(cl), to_i8(op), sc) for fl, cl, op, sc in doors)
    b_door_trigs = b"".join(struct.pack("<hhhhB", x0, y0, x1, y1, i) for x0, y0, x1, y1, i in door_trigs)
    b_lifts      = b"".join(struct.pack("<bbBB", to_i8(tp), to_i8(bt), sc, fl) for tp, bt, sc, fl in lifts)
    b_lift_trigs = b"".join(struct.pack("<hhhhB", x0, y0, x1, y1, i) for x0, y0, x1, y1, i in lift_trigs)
    b_pickups    = b"".join(struct.pack("<hhBB", x, y, k, sc) for x, y, k, sc in pickups)
    b_dm_starts  = b"".join(struct.pack("<hhB", x, y, a) for x, y, a in dm_starts)

    HDR_SIZE = 80
    sections = [
        b_verts, b_nodes, b_leaf_ofs, b_leaf_sec, b_segs, b_sectors, b_sec_hurt,
        b_col_edges, b_doors, b_door_trigs, b_lifts, b_lift_trigs, b_pickups, b_dm_starts,
    ]
    offs = []
    cur = HDR_SIZE
    for sec in sections:
        offs.append(cur)
        cur += len(sec)
    assert cur <= 32768, f"Map {code} blob {cur} B exceeds 32 KiB SPI RAM map window!"

    code_b  = code.encode("ascii")[:7].ljust(8, b"\x00")
    title_b = title.encode("ascii")[:15].ljust(16, b"\x00")
    MAP_MUSIC = {
        "E1M1": 1, "E1M2": 2, "E1M3": 3, "E1M4": 4,
        "E1M5": 2, "E1M6": 3, "E1M7": 4, "E1M8": 5,
        "MAP02": 6, "MAP07": 7, "MAP08": 6,
        "DW501": 7, "DW502": 7, "GDM01": 5, "GDM03": 5,
    }
    mus_track = MAP_MUSIC.get(code, 1)
    hdr = struct.pack(
        "<8s16shhHHHHHHBBHBBBBBB2s14H",
        code_b, title_b,
        spawn_x >> 1, spawn_y >> 1, (spawn_ang << 8) & 0xFFFF, bsp_root,
        len(verts), len(nodes9), n_ss, len(segs6),
        len(sectors4), 2,
        len(col_edges),
        len(doors), len(door_trigs), len(lifts), len(lift_trigs),
        len(pickups), len(dm_starts), bytes([mus_track, 0]),
        *offs,
    )
    assert len(hdr) == HDR_SIZE, f"Header size {len(hdr)} != {HDR_SIZE}"
    blob = hdr + b"".join(sections)
    scene_bytes = len(b_verts) + len(b_nodes) + len(b_leaf_ofs) + len(b_segs) + len(b_sectors)
    meta = dict(code=code, title=title, blob=len(blob), scene=scene_bytes,
                verts=len(verts), nodes=len(nodes9), segs=len(segs6),
                sectors=len(sectors4), col=len(col_edges), doors=len(doors),
                lifts=len(lifts), pickups=len(pickups))
    return blob, meta


def bundle_uzfiles1(uze_path: Path, dat_path: Path) -> None:
    raw = uze_path.read_bytes()
    size = struct.unpack_from("<I", raw, 8)[0]
    assert raw[:6] == b"UZEBOX" and size <= 61440
    # Strip any prior UZFILES1 trailer if re-running
    base_rom = raw[:512 + size]
    dat = dat_path.read_bytes()
    dep = bytearray(struct.pack("<8sHH", b"UZFILES1", 1, 0))
    dep += struct.pack("<12sI", dat_path.name.encode("ascii"), len(dat)) + dat
    header = bytearray(base_rom[:512])
    struct.pack_into("<I", header, 405, len(dep))
    out = bytes(header) + base_rom[512:] + (b"\xFF" * (61440 - size)) + bytes(dep)
    assert out[61952:61960] == b"UZFILES1"
    uze_path.write_bytes(out)
    print(f"Bundled {dat_path.name} ({len(dat)} B) into {uze_path.name} -> {len(out)} B (UZFILES1)")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--maps-dir", type=Path, required=True)
    ap.add_argument("--out-dat", type=Path, required=True)
    ap.add_argument("--assets-dir", type=Path, required=True)
    ap.add_argument("--music-dir", type=Path, default=None)
    ap.add_argument("--music-div", type=int, default=3)
    ap.add_argument("--bundle-uze", type=Path, default=None)
    args = ap.parse_args()

    blobs = []
    metas = []
    for fname, code, title in CURATED_MAPS:
        src = args.maps_dir / fname
        if not src.exists():
            print(f"WARN missing {src}")
            continue
        blob, meta = convert_to_blob(src, code, title)
        blobs.append(blob)
        metas.append(meta)

    asset_names = ["tex.bin", "flats.bin", "sky.bin", "pal.bin", "weapons.bin", "sfx.bin"]
    asset_blobs = []
    for an in asset_names:
        ab = (args.assets_dir / an).read_bytes()
        asset_blobs.append((an, ab))

    music_blobs = []
    if args.music_dir and args.music_dir.is_dir():
        for mp in sorted(args.music_dir.glob("track_*.adpcm")):
            mb = mp.read_bytes()
            assert len(mb) <= 55296, f"Music track {mp.name} ({len(mb)} B) exceeds 54 KiB SPI RAM music window!"
            music_blobs.append((mp.name, mb))

    # UZDMPAK2 layout:
    #   16 B UzPackHeader ("UZDMPAK2")
    #   48 B UzAssetDir (6 x {offset, size}: tex, flats, sky, pal, weapons, sfx)
    #   map_count * 32 B UzPackEntry
    #   music_count * 12 B UzMusicEntry
    #   asset blobs + map blobs + music blobs
    dir_size = 16 + len(asset_blobs) * 8 + len(blobs) * 32 + len(music_blobs) * 12
    cur_off = dir_size

    asset_dir_bytes = bytearray()
    for an, ab in asset_blobs:
        asset_dir_bytes += struct.pack("<II", cur_off, len(ab))
        cur_off += len(ab)

    dir_bytes = bytearray()
    for blob, meta in zip(blobs, metas):
        code_b = meta["code"].encode("ascii")[:7].ljust(8, b"\x00")
        title_b = meta["title"].encode("ascii")[:15].ljust(16, b"\x00")
        dir_bytes += struct.pack("<8s16sII", code_b, title_b, cur_off, len(blob))
        cur_off += len(blob)

    mus_dir_bytes = bytearray()
    for mname, mb in music_blobs:
        mus_dir_bytes += struct.pack("<IIBBBB", cur_off, len(mb), args.music_div, 0, 0, 0)
        cur_off += len(mb)

    pack_hdr = struct.pack("<8sHHI", b"UZDMPAK2", len(blobs), len(music_blobs), cur_off)
    pack = (pack_hdr + bytes(asset_dir_bytes) + bytes(dir_bytes) + bytes(mus_dir_bytes)
            + b"".join(ab for _, ab in asset_blobs)
            + b"".join(blobs)
            + b"".join(mb for _, mb in music_blobs))
    args.out_dat.parent.mkdir(parents=True, exist_ok=True)
    args.out_dat.write_bytes(pack)

    print(f"Generated {args.out_dat} (UZDMPAK2): {len(asset_blobs)} assets + {len(blobs)} maps + {len(music_blobs)} tracks = {len(pack)} B ({len(pack)/1024:.1f} KiB)")
    for an, ab in asset_blobs:
        print(f"  [ASSET] {an:12s}: {len(ab):6d} B")
    for i, m in enumerate(metas):
        print(f"  [{i+1:02d}] {m['code']:5s} {m['title']:15s}: blob={m['blob']:5d} B, "
              f"coproc_scene={m['scene']:5d} B (total_arena={m['scene']+9728:5d} B)")

    if args.bundle_uze:
        bundle_uzfiles1(args.bundle_uze, args.out_dat)


if __name__ == "__main__":
    main()
