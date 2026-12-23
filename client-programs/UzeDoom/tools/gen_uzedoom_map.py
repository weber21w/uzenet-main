#!/usr/bin/env python3
"""Convert a MegaDoom compact map header (DoomNew/maps/doom_map_*.h) into a
clean, native UzeDoom coprocessor portal map header (src/doom_map_<name>.h).

Output uses half-Doom world units (1 unit = 2 Doom units, z_shift = 2 -> *4):
  - 64x64 classic Doom tile = 32x32 world units = exact 1x 16x16 texture @ scale_2x=1
  - 128-unit Doom wall height = 64 world units = exact 2x vertical tiles
  - Native coproc_portal_vert_t (4B), coproc_portal_node9_t (9B),
    uint16_t leaf_ofs (2B), coproc_portal_seg6_t (6B), coproc_portal_sec4_t (4B)
  - Shared directly between ESP8266 arena upload and lightweight ATmega644 gameplay!
"""

import argparse
import math
import re
from pathlib import Path


def parse_defines(text: str) -> dict:
    defs = {}
    for m in re.finditer(r"^\s*#define\s+(\w+)\s+([^\r\n/]+)", text, re.M):
        name = m.group(1)
        val = m.group(2).strip()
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
    m = matches[-1] if prefer_last else matches[0]
    return m.group(1)


def parse_int_list(body: str) -> list[int]:
    vals = []
    for tok in re.findall(r"-?0x[0-9a-fA-F]+|-?\d+", body):
        vals.append(int(tok, 0))
    return vals


def parse_struct_list(body: str) -> list[list[int]]:
    rows = []
    for m in re.finditer(r"\{([^{}]+)\}", body):
        rows.append(parse_int_list(m.group(1)))
    return rows


def sign10(v: int) -> int:
    v &= 0x3FF
    return v - 1024 if (v & 0x200) else v


def unpack_child10(v: int) -> tuple[bool, int]:
    is_leaf = (v & 0x200) != 0
    return is_leaf, (v & 0x1FF)


# Texture IDs (0..15) matching doom_assets.c
TEX_STARTAN   = 0   # Classic E1M1 tan paneled techbase wall
TEX_STONE     = 1   # Grey concrete stone blocks
TEX_METAL     = 2   # Dark ribbed industrial steel
TEX_COMP      = 3   # Glowing blue/cyan computer panel
TEX_BROWN     = 4   # Brown brick / rock canyon wall
TEX_DOOR      = 5   # Ribbed metallic Doom door
TEX_DOORTRAK  = 6   # Vertical door jamb track
TEX_STEP      = 7   # Bronze/steel stair riser trim
TEX_NUKAGE_W  = 8   # Slime-stained green concrete wall
TEX_PIPE      = 9   # Industrial pipe/vent panel
TEX_LIFT      = 10  # Hazard striped lift wall
TEX_RED_TECH  = 11  # Crimson warning / exit room trim
TEX_CRATE     = 12  # Wood/metal crate panel
TEX_SUPPORT   = 13  # Vertical dark support girder
TEX_BRICK_GRY = 14  # Weathered grey brick
TEX_WINDOW    = 15  # Upper trim / sky-frame molding

# Flat IDs (0..11) matching doom_assets.c
FLAT_TILE_GRY = 0   # Grey concrete floor tiles
FLAT_CARPET_B = 1   # E1M1 iconic blue floor carpet
FLAT_CEIL_TEC = 2   # Grey paneled tech ceiling
FLAT_NUKAGE   = 3   # Glowing bright green acid slime
FLAT_HEX_MTL  = 4   # Dark steel hex grate
FLAT_BROWN_FL = 5   # Brown rock/earth outdoor floor
FLAT_CEIL_LIT = 6   # Bright fluorescent tech ceiling
FLAT_DOOR_CL  = 7   # Dark ribbed door underside
FLAT_LIFT_TOP = 8   # Hazard steel lift platform
FLAT_STEP_TOP = 9   # Concrete stair tread
FLAT_WATER    = 10  # Shimmering blue outdoor courtyard water
FLAT_DARK_CL  = 11  # Deep shadow industrial ceiling


def convert_map(src_path: Path, out_path: Path) -> None:
    text = src_path.read_text()
    defs = parse_defines(text)

    map_name = defs.get("DOOM_MAP_NAME", src_path.stem.upper())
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

    # 1. Decode vertices -> half-Doom world units (full_coord >> 1)
    v_rows = parse_struct_list(extract_array_body(text, "doom_vertices"))
    assert len(v_rows) == n_verts, f"vertex count mismatch {len(v_rows)} != {n_verts}"
    verts = []
    for b0, b1, b2 in v_rows:
        p = b0 | (b1 << 8) | (b2 << 16)
        vx_ps = sign10(p)
        vy_ps = sign10(p >> 10)
        fx = cx + vx_ps * prescale
        fy = cy + vy_ps * prescale
        verts.append((fx >> 1, fy >> 1))

    # 2. Decode subsectors & sector mapping
    ss_raw = parse_int_list(extract_array_body(text, "doom_ssectors"))
    assert len(ss_raw) == n_ss
    ss_first = [v & 0x7FF for v in ss_raw]
    ss_count = [v >> 11 for v in ss_raw]

    ss_sector = parse_int_list(extract_array_body(text, "doom_ss_sector"))
    assert len(ss_sector) == n_ss
    sec_prof_id = parse_int_list(extract_array_body(text, "doom_sector_profile_id"))
    assert len(sec_prof_id) == n_sectors
    ss_profiles = parse_struct_list(extract_array_body(text, "doom_ss_profiles"))
    dyn_movers = parse_int_list(extract_array_body(text, "doom_ss_profile_mover"))
    dyn_count = defs.get("DOOM_SS_DYNAMIC_PROFILE_COUNT", len(dyn_movers))

    def mover_for_profile(pi: int) -> int:
        return dyn_movers[pi] if pi < dyn_count else 0

    # 3. Decode segs & seg states
    seg_rows = parse_struct_list(extract_array_body(text, "doom_segs"))
    assert len(seg_rows) == n_segs
    seg_states = parse_struct_list(extract_array_body(text, "doom_seg_states"))

    # Map each seg to its owning subsector (and front sector)
    seg_to_ss = [0] * n_segs
    for ss_idx in range(n_ss):
        f = ss_first[ss_idx]
        c = ss_count[ss_idx]
        for k in range(f, f + c):
            if k < n_segs:
                seg_to_ss[k] = ss_idx

    # Verify leaves are contiguous (required for compact leaf_ofs[n_ss + 1])
    # Reorder segs in subsector order so leaf_ofs[i]..leaf_ofs[i+1] is exact!
    new_segs_orig_idx = []
    leaf_ofs = []
    orig_to_new_seg = {}
    for ss_idx in range(n_ss):
        leaf_ofs.append(len(new_segs_orig_idx))
        f = ss_first[ss_idx]
        c = ss_count[ss_idx]
        for k in range(f, f + c):
            orig_to_new_seg[k] = len(new_segs_orig_idx)
            new_segs_orig_idx.append(k)
    leaf_ofs.append(len(new_segs_orig_idx))

    # Detect sky sectors & build profile -> representative sector lookup for back sectors
    prof_to_sec = {}
    for sec_id in range(n_sectors):
        pi = sec_prof_id[sec_id]
        prof_to_sec.setdefault(pi, sec_id)

    # Also build edge (v1, v0) -> front_sec lookup so two-sided portals find exact back_sec!
    edge_front_sec = {}
    raw_seg_info = []
    sec_is_sky = [False] * n_sectors
    for i, (vb0, vb1, vb2, sti) in enumerate(seg_rows):
        p = vb0 | (vb1 << 8) | (vb2 << 16)
        v0 = p & 0x3FF
        v1 = (p >> 10) & 0x3FF
        pi_back = seg_states[sti][0]
        sf = seg_states[sti][1]
        flags4 = sf & 0x0F
        rflags = (sf >> 4) | (0x10 if (p & 0x100000) else 0)
        ss_idx = seg_to_ss[i]
        fsec = ss_sector[ss_idx]
        if rflags & 0x01:
            sec_is_sky[fsec] = True
        edge_front_sec[(v0, v1)] = fsec
        raw_seg_info.append((v0, v1, fsec, pi_back, flags4, rflags))

    # Compute sector bounding boxes & centroids for rich architectural styling
    sec_xs = [[] for _ in range(n_sectors)]
    sec_ys = [[] for _ in range(n_sectors)]
    for v0, v1, fsec, _, _, _ in raw_seg_info:
        sec_xs[fsec].extend([verts[v0][0], verts[v1][0]])
        sec_ys[fsec].extend([verts[v0][1], verts[v1][1]])

    # Build sectors4: floor_z, ceil_z (int8, *4 = half-Doom units), fc_mat, light_flags
    # Track which sectors belong to doors/lifts/hurt
    sec_door = [0] * n_sectors  # 0 = none, else 1-based door id
    sec_lift = [0] * n_sectors  # 0 = none, else 1-based lift id
    sec_hurt = [0] * n_sectors
    sectors4 = []

    for sec_id in range(n_sectors):
        pi = sec_prof_id[sec_id]
        fl_ps, cl_ps = ss_profiles[pi]
        # Convert signed 8-bit
        fl_ps = fl_ps if fl_ps < 128 else fl_ps - 256
        cl_ps = cl_ps if cl_ps < 128 else cl_ps - 256
        mv = mover_for_profile(pi)
        door_id = mv & 0x0F
        lift_id = (mv >> 4) & 0x07
        hurt = (mv >> 7) & 1
        sec_door[sec_id] = door_id
        sec_lift[sec_id] = lift_id
        sec_hurt[sec_id] = hurt

        # Determine authentic Doom flat pair + sector light (0..15)
        height_ps = cl_ps - fl_ps
        sx_avg = sum(sec_xs[sec_id]) / len(sec_xs[sec_id]) if sec_xs[sec_id] else 0
        sy_avg = sum(sec_ys[sec_id]) / len(sec_ys[sec_id]) if sec_ys[sec_id] else 0

        if sec_is_sky[sec_id]:
            if fl_ps <= -10:
                # Center courtyard lower sector is water!
                f_mat = FLAT_WATER
                sec_hurt[sec_id] = 0
            else:
                f_mat = FLAT_BROWN_FL if fl_ps < 0 else FLAT_TILE_GRY
            c_mat = FLAT_CEIL_TEC
            light4 = 15
            sflags = 0x01  # COPROC_PSEC_SKY_CEIL
        elif hurt:
            f_mat = FLAT_NUKAGE
            c_mat = FLAT_DARK_CL
            light4 = 13
            sflags = 0
        elif door_id:
            f_mat = FLAT_HEX_MTL
            c_mat = FLAT_DOOR_CL
            light4 = 12
            sflags = 0
        elif lift_id:
            f_mat = FLAT_LIFT_TOP
            c_mat = FLAT_DARK_CL
            light4 = 13
            sflags = 0
        elif fl_ps == 0 and cl_ps >= 8 and sx_avg > 380 and sx_avg < 700 and sy_avg < -1500:
            # E1M1 iconic blue carpet start hall!
            f_mat = FLAT_CARPET_B
            c_mat = FLAT_CEIL_LIT
            light4 = 15
            sflags = 0
        elif height_ps <= 10:
            f_mat = FLAT_STEP_TOP
            c_mat = FLAT_DARK_CL
            light4 = 11
            sflags = 0
        else:
            # Architectural variety across rooms (hangar, computer room, zig-zag, exit)
            zone = (sec_id * 7 + (fl_ps & 3)) % 5
            if zone == 0:
                f_mat, c_mat, light4 = FLAT_TILE_GRY, FLAT_CEIL_TEC, 13
            elif zone == 1:
                f_mat, c_mat, light4 = FLAT_HEX_MTL, FLAT_CEIL_LIT, 14
            elif zone == 2:
                f_mat, c_mat, light4 = FLAT_CARPET_B, FLAT_CEIL_TEC, 13
            elif zone == 3:
                f_mat, c_mat, light4 = FLAT_TILE_GRY, FLAT_DARK_CL, 11
            else:
                f_mat, c_mat, light4 = FLAT_BROWN_FL, FLAT_CEIL_TEC, 12
            sflags = 0

        fc_mat = (f_mat & 0x0F) | ((c_mat & 0x0F) << 4)
        light_flags = (light4 & 0x0F) | ((sflags & 0x0F) << 4)
        sectors4.append((fl_ps, cl_ps, fc_mat, light_flags))

    # Build compact seg6 list in leaf order
    segs6 = []
    for orig_i in new_segs_orig_idx:
        v0, v1, fsec, pi_back, flags4, rflags = raw_seg_info[orig_i]
        is_twosided = (flags4 & 0x08) != 0
        if not is_twosided:
            bsec = 0xFF
        else:
            # Exact opposite-seg lookup first, then profile match
            bsec = edge_front_sec.get((v1, v0), prof_to_sec.get(pi_back, 0xFF))
            if bsec == fsec and (v1, v0) not in edge_front_sec:
                # Try finding another sector with matching profile
                for cand in range(n_sectors):
                    if cand != fsec and sec_prof_id[cand] == pi_back:
                        bsec = cand
                        break
            if bsec != 0xFF and (rflags & 0x02):
                sec_is_sky[bsec] = True
                fl_ps, cl_ps, fc_mat, lf = sectors4[bsec]
                sectors4[bsec] = (fl_ps, cl_ps, fc_mat, (lf & 0x0F) | 0x10)

        # Assign expressive Doom wall texture ID based on seg geometry & sector role
        x0, y0 = verts[v0]
        x1, y1 = verts[v1]
        seg_len = int(math.hypot(x1 - x0, y1 - y0))
        if (bsec != 0xFF and sec_door[bsec]) or sec_door[fsec]:
            mat = TEX_DOOR if (bsec != 0xFF and sec_door[bsec]) else TEX_DOORTRAK
        elif (bsec != 0xFF and sec_lift[bsec]) or sec_lift[fsec]:
            mat = TEX_LIFT
        elif sec_hurt[fsec] or (bsec != 0xFF and sec_hurt[bsec]):
            mat = TEX_NUKAGE_W
        elif bsec != 0xFF:
            f_fl, f_cl = sectors4[fsec][0], sectors4[fsec][1]
            b_fl, b_cl = sectors4[bsec][0], sectors4[bsec][1]
            if b_fl > f_fl and (b_fl - f_fl) <= 3:
                mat = TEX_STEP
            elif sec_is_sky[fsec] or sec_is_sky[bsec]:
                mat = TEX_WINDOW
            elif b_cl < f_cl:
                mat = TEX_METAL
            else:
                mat = TEX_STARTAN
        else:
            # Solid 1-sided wall: pick rich material by room & wall length
            if seg_len <= 16:
                mat = TEX_SUPPORT
            elif sec_is_sky[fsec]:
                mat = TEX_BROWN
            elif (fsec % 7) == 0:
                mat = TEX_COMP
            elif (fsec % 7) == 1:
                mat = TEX_STARTAN
            elif (fsec % 7) == 2:
                mat = TEX_STONE
            elif (fsec % 7) == 3:
                mat = TEX_PIPE
            elif (fsec % 7) == 4:
                mat = TEX_BRICK_GRY
            elif (fsec % 7) == 5:
                mat = TEX_METAL
            else:
                mat = TEX_RED_TECH if (orig_i % 5 == 0) else TEX_STARTAN

        # Flags for coproc_portal_seg6_t: bit0=SKY_CEIL, bit1=NO_VERT0, bit2=NO_VERT1, bit3=TWO_SIDE
        pflags = 0
        if rflags & 0x04:
            pflags |= 0x01  # COPROC_PSEG_SKY_CEIL
        if v0 >= line_vcount or (flags4 & 0x02):
            pflags |= 0x02  # NO_VERT0
        if v1 >= line_vcount or (flags4 & 0x04):
            pflags |= 0x04  # NO_VERT1
        if bsec != 0xFF:
            pflags |= 0x08  # TWO_SIDE

        v0_lo = v0 & 0xFF
        v1_lo = v1 & 0xFF
        v_hi_flags = ((v0 >> 8) & 3) | (((v1 >> 8) & 3) << 2) | ((pflags & 0x0F) << 4)
        segs6.append((v0_lo, v1_lo, v_hi_flags, fsec, bsec, mat))

    # 4. Decode BSP nodes (prefer_last=True gets the clean unpacked DOOM_FAST_HOTPATH table!)
    node_rows = parse_struct_list(extract_array_body(text, "doom_nodes", prefer_last=True))
    assert len(node_rows) == n_nodes and len(node_rows[0]) == 7, (
        f"Expected unpacked doom_nodes with 7 fields, got {len(node_rows)} x {len(node_rows[0]) if node_rows else 0}"
    )
    nodes9 = []
    for nx, ny, ndx, ndy, cb0, cb1, cb2 in node_rows:
        p = cb0 | (cb1 << 8) | (cb2 << 16)
        l0, id0 = unpack_child10(p & 0x3FF)
        l1, id1 = unpack_child10((p >> 10) & 0x3FF)
        c0 = (0x800 if l0 else 0) | (id0 & 0x7FF)
        c1 = (0x800 if l1 else 0) | (id1 & 0x7FF)
        c0_lo = c0 & 0xFF
        c1_lo = c1 & 0xFF
        c_hi = ((c0 >> 8) & 0x0F) | (((c1 >> 8) & 0x0F) << 4)
        nodes9.append((nx >> 1, ny >> 1, ndx, ndy, c0_lo, c1_lo, c_hi))

    # 5. Decode collision edges (v0, v1, door_id)
    col_raw = parse_int_list(extract_array_body(text, "doom_collision_edges"))
    col_edges = []
    for ep in col_raw:
        orig_seg = ep & 0x7FF
        dc = ep >> 11
        door = (dc - 1) if dc else 0xFF
        v0, v1, _, _, _, _ = raw_seg_info[orig_seg]
        col_edges.append((v0, v1, door))

    # 6. Decode doors & door triggers
    door_rows = parse_struct_list(extract_array_body(text, "doom_doors"))
    door_trig_rows = parse_struct_list(extract_array_body(text, "doom_door_triggers"))
    doors = []
    for d_idx, (fl, closed, opened) in enumerate(door_rows):
        # Find sector IDs belonging to this door (1-based d_idx+1)
        d_secs = [s for s in range(n_sectors) if sec_door[s] == d_idx + 1]
        d_sec = d_secs[0] if d_secs else 0xFF
        doors.append((fl, closed, opened, d_sec))

    door_trigs = []
    trig_exc_rows = parse_struct_list(extract_array_body(text, "doom_trigger_line_exceptions"))
    def decode_trig_ref(ref: int) -> tuple[int, int]:
        if ref & 0x0800:
            ei = ref & 0x07FF
            b0, b1, b2 = trig_exc_rows[ei]
            p = b0 | (b1 << 8) | (b2 << 16)
            return p & 0x3FF, (p >> 10) & 0x3FF
        si = ref & 0x07FF
        v0, v1 = raw_seg_info[si][0], raw_seg_info[si][1]
        return (v1, v0) if (ref & 0x1000) else (v0, v1)

    for ref, d_id in door_trig_rows:
        v0, v1 = decode_trig_ref(ref)
        door_trigs.append((v0, v1, d_id))

    # 7. Decode lifts & lift triggers (preserve STAY_BOTTOM/FAST & USE/WALK flags!)
    lift_rows = parse_struct_list(extract_array_body(text, "doom_lifts"))
    lift_trig_rows = parse_struct_list(extract_array_body(text, "doom_lift_triggers"))
    lifts = []
    for l_idx, (top, bot, flags) in enumerate(lift_rows):
        l_secs = [s for s in range(n_sectors) if sec_lift[s] == l_idx + 1]
        l_sec = l_secs[0] if l_secs else 0xFF
        lifts.append((top, bot, l_sec, flags & 0xFF))

    lift_trigs = []
    for ref, flags in lift_trig_rows:
        v0, v1 = decode_trig_ref(ref)
        lift_trigs.append((v0, v1, flags & 0xFF))

    # 8. Decode pickups
    pickup_rows = parse_struct_list(extract_array_body(text, "doom_pickups"))
    pickup_ss_hi = parse_int_list(extract_array_body(text, "doom_pickup_ss_hi"))
    pickups = []
    for pid, (b0, b1, b2, sslo) in enumerate(pickup_rows):
        p = b0 | (b1 << 8) | (b2 << 16)
        px_ps = sign10(p)
        py_ps = sign10(p >> 10)
        fx = (cx + px_ps * prescale) >> 1
        fy = (cy + py_ps * prescale) >> 1
        kind = (b2 >> 4) & 0x0F
        ss_hi = (pickup_ss_hi[pid >> 3] >> (pid & 7)) & 1 if pickup_ss_hi else 0
        ss_id = sslo | (ss_hi << 8)
        sec_id = ss_sector[ss_id] if ss_id < n_ss else 0
        pickups.append((fx, fy, kind, sec_id))

    # 9. Decode DM starts (half-Doom coords)
    dm_rows = parse_struct_list(extract_array_body(text, "doom_dm_starts"))
    dm_starts = [(x >> 1, y >> 1, ang) for x, y, ang in dm_rows]

    # Emit clean C header
    lines = []
    lines.append(f"/* AUTO-GENERATED by tools/gen_uzedoom_map.py from {src_path.name} */")
    lines.append("#ifndef UZEDOOM_MAP_DATA_H")
    lines.append("#define UZEDOOM_MAP_DATA_H")
    lines.append("#include <stdint.h>")
    lines.append("#include <avr/pgmspace.h>")
    lines.append("")
    lines.append(f'#define UZ_MAP_NAME         "{map_name}"')
    lines.append(f"#define UZ_VERT_COUNT       {len(verts)}u")
    lines.append(f"#define UZ_NODE_COUNT       {len(nodes9)}u")
    lines.append(f"#define UZ_LEAF_COUNT       {n_ss}u")
    lines.append(f"#define UZ_SEG_COUNT        {len(segs6)}u")
    lines.append(f"#define UZ_SECTOR_COUNT     {len(sectors4)}u")
    lines.append(f"#define UZ_BSP_ROOT         {bsp_root}u")
    lines.append(f"#define UZ_Z_SHIFT          2u   /* int8_t * 4 = half-Doom units */")
    lines.append(f"#define UZ_SPAWN_X          ({spawn_x >> 1})")
    lines.append(f"#define UZ_SPAWN_Y          ({spawn_y >> 1})")
    lines.append(f"#define UZ_SPAWN_YAW        ({(spawn_ang << 8) & 0xFFFF}u)")
    lines.append(f"#define UZ_COL_EDGE_COUNT   {len(col_edges)}u")
    lines.append(f"#define UZ_DOOR_COUNT       {len(doors)}u")
    lines.append(f"#define UZ_DOOR_TRIG_COUNT  {len(door_trigs)}u")
    lines.append(f"#define UZ_LIFT_COUNT       {len(lifts)}u")
    lines.append(f"#define UZ_LIFT_TRIG_COUNT  {len(lift_trigs)}u")
    lines.append(f"#define UZ_PICKUP_COUNT     {len(pickups)}u")
    lines.append(f"#define UZ_DM_START_COUNT   {len(dm_starts)}u")
    lines.append("")
    lines.append("typedef struct __attribute__((packed)) { int16_t x, y; } UzVert;")
    lines.append("typedef struct __attribute__((packed)) { int16_t x, y; int8_t dx, dy; uint8_t c0_lo, c1_lo, c_hi; } UzNode9;")
    lines.append("typedef struct __attribute__((packed)) { uint8_t v0_lo, v1_lo, v_hi_flags, front_sec, back_sec, material; } UzSeg6;")
    lines.append("typedef struct __attribute__((packed)) { int8_t floor_z, ceil_z; uint8_t fc_mat, light_flags; } UzSec4;")
    lines.append("typedef struct __attribute__((packed)) { uint16_t v0, v1; uint8_t door; } UzColEdge;")
    lines.append("typedef struct __attribute__((packed)) { int8_t floor_z, closed_z, opened_z; uint8_t sector; } UzDoorDef;")
    lines.append("typedef struct __attribute__((packed)) { uint16_t v0, v1; uint8_t id; } UzMoverTrig;")
    lines.append("typedef struct __attribute__((packed)) { int8_t top_z, bot_z; uint8_t sector, flags; } UzLiftDef;")
    lines.append("typedef struct __attribute__((packed)) { int16_t x, y; uint8_t kind, sector; } UzPickupDef;")
    lines.append("typedef struct __attribute__((packed)) { int16_t x, y; uint8_t angle8; } UzDmStart;")
    lines.append("")

    def emit_array(decl: str, items: list[str], per_line: int = 4) -> None:
        lines.append(f"static const {decl} PROGMEM = {{")
        for i in range(0, len(items), per_line):
            lines.append("    " + ", ".join(items[i:i + per_line]) + ",")
        lines.append("};")
        lines.append("")

    emit_array("UzVert uz_verts[UZ_VERT_COUNT]", [f"{{{x},{y}}}" for x, y in verts], 6)
    emit_array("UzNode9 uz_nodes[UZ_NODE_COUNT]",
               [f"{{{x},{y},{dx},{dy},{c0}u,{c1}u,{ch}u}}" for x, y, dx, dy, c0, c1, ch in nodes9], 3)
    emit_array("uint16_t uz_leaf_ofs[UZ_LEAF_COUNT + 1u]", [f"{v}u" for v in leaf_ofs], 12)
    emit_array("uint8_t uz_leaf_sec[UZ_LEAF_COUNT]", [f"{s}u" for s in ss_sector], 16)
    emit_array("UzSeg6 uz_segs[UZ_SEG_COUNT]",
               [f"{{{a}u,{b}u,{c}u,{d}u,{e}u,{f}u}}" for a, b, c, d, e, f in segs6], 4)
    emit_array("UzSec4 uz_sectors[UZ_SECTOR_COUNT]",
               [f"{{{fl},{cl},{fc}u,{lf}u}}" for fl, cl, fc, lf in sectors4], 5)
    emit_array("uint8_t uz_sec_hurt[UZ_SECTOR_COUNT]", [f"{h}u" for h in sec_hurt], 16)
    emit_array("UzColEdge uz_col_edges[UZ_COL_EDGE_COUNT]",
               [f"{{{v0}u,{v1}u,{d}u}}" for v0, v1, d in col_edges], 6)
    emit_array("UzDoorDef uz_doors[UZ_DOOR_COUNT]",
               [f"{{{fl},{cl},{op},{sc}u}}" for fl, cl, op, sc in doors], 4)
    emit_array("UzMoverTrig uz_door_trigs[UZ_DOOR_TRIG_COUNT]",
               [f"{{{v0}u,{v1}u,{i}u}}" for v0, v1, i in door_trigs], 5)
    emit_array("UzLiftDef uz_lifts[UZ_LIFT_COUNT]",
               [f"{{{tp},{bt},{sc}u,{fl}u}}" for tp, bt, sc, fl in lifts], 4)
    emit_array("UzMoverTrig uz_lift_trigs[UZ_LIFT_TRIG_COUNT]",
               [f"{{{v0}u,{v1}u,{i}u}}" for v0, v1, i in lift_trigs], 5)
    emit_array("UzPickupDef uz_pickups[UZ_PICKUP_COUNT]",
               [f"{{{x},{y},{k}u,{sc}u}}" for x, y, k, sc in pickups], 4)
    emit_array("UzDmStart uz_dm_starts[UZ_DM_START_COUNT]",
               [f"{{{x},{y},{a}u}}" for x, y, a in dm_starts], 4)

    lines.append("#endif /* UZEDOOM_MAP_DATA_H */")
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text("\n".join(lines) + "\n")

    scene_bytes = len(verts) * 4 + len(nodes9) * 9 + len(leaf_ofs) * 2 + len(segs6) * 6 + len(sectors4) * 4
    print(f"Generated {out_path} ({map_name}): {len(verts)} verts, {len(nodes9)} nodes, "
          f"{n_ss} leaves, {len(segs6)} segs, {len(sectors4)} sectors | "
          f"coproc scene = {scene_bytes} B | doors={len(doors)} lifts={len(lifts)} pickups={len(pickups)}")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("src", type=Path)
    ap.add_argument("out", type=Path)
    args = ap.parse_args()
    convert_map(args.src, args.out)


if __name__ == "__main__":
    main()
