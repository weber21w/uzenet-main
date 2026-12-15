#!/usr/bin/env python3
"""Generate BoneShakers track tables and 16x16 road assets.

Track corner segments may be horizontal, vertical, or exact 45-degree diagonals.
The generator derives road tile IDs, eight-direction AI headings, lap progress,
all 23 16x16 ground/road/wall textures, diagonal pavement masks, diagonal
side-fill wedges, minimap shapes, deterministic zip-strip overlays, and fixed weapon-pickup locations.
"""
from dataclasses import dataclass
from pathlib import Path
import math

W = H = 16
TEX = 16
TEX_CENTER = TEX / 2.0
ROAD_HALF_WIDTH = 5.40
ROAD_CENTER_HALF_WIDTH = 3.90
MAX_PROGRESS = 61

N = (0, -1)
NE = (1, -1)
E = (1, 0)
SE = (1, 1)
S = (0, 1)
SW = (-1, 1)
WDIR = (-1, 0)
NW = (-1, -1)

# Preserve the original cardinal AI codes.  8 is already used as the blocked
# sentinel in the original Bone Yard AI map, so NW deliberately uses code 9.
HEADING = {N: 1, E: 2, S: 3, WDIR: 4, NE: 5, SE: 6, SW: 7, NW: 9}

# Original cardinal road tiles 1..6 plus generated diagonal/45-degree pieces.
ROAD_TILE = {
    frozenset((N, S)): 1,
    frozenset((E, WDIR)): 2,
    frozenset((E, S)): 3,
    frozenset((WDIR, S)): 4,
    frozenset((N, WDIR)): 5,
    frozenset((N, E)): 6,
    frozenset((NW, SE)): 9,   # \\
    frozenset((NE, SW)): 10,  # /
    frozenset((S, NE)): 11,
    frozenset((S, NW)): 12,
    frozenset((N, SW)): 13,
    frozenset((N, SE)): 14,
    frozenset((WDIR, NE)): 15,
    frozenset((E, SW)): 16,
    frozenset((WDIR, SE)): 17,
    frozenset((E, NW)): 18,
}

TILE_CONNECTIONS = {tile: conn for conn, tile in ROAD_TILE.items()}
TILE_CONNECTIONS[7] = frozenset((N, S))
EXTRA_TILE_CONNECTIONS = {tile: conn for tile, conn in TILE_CONNECTIONS.items() if tile >= 9}

# A constant-width 45-degree road extends into the two cardinal side cells
# between consecutive diagonal center-line cells.  These four tiles are the
# triangular/wedge portions of that strip.  Without them diagonal roads look
# like a pair of triangles have been cut out along every step.
FILLER_TILE_BY_STEP = {
    SE: (((1, 0), 19), ((0, 1), 20)),
    NW: (((-1, 0), 20), ((0, -1), 19)),
    NE: (((1, 0), 21), ((0, -1), 22)),
    SW: (((-1, 0), 22), ((0, 1), 21)),
}


# Zip-strip overlay orientations.  These are deliberately separate from road
# tile IDs so a boost strip can sit on top of normal track geometry.
ZIP_NONE = 0
ZIP_VERTICAL = 1
ZIP_HORIZONTAL = 2
ZIP_DIAG_BACK = 3   # \
ZIP_DIAG_FORWARD = 4 # /

ZIP_ORIENTATION_BY_ROAD_TILE = {
    1: ZIP_VERTICAL,
    2: ZIP_HORIZONTAL,
    7: ZIP_VERTICAL,
    9: ZIP_DIAG_BACK,
    10: ZIP_DIAG_FORWARD,
}

# Bone Yard remains hand-authored in BoneShakers.inc, but its zip overlay is
# generated here so all courses use the same runtime format.
BONE_YARD_ZIPS = (
    (5, 1, ZIP_HORIZONTAL),
    (14, 5, ZIP_VERTICAL),
    (7, 14, ZIP_HORIZONTAL),
)

# Fixed weapon-pickup kinds. Each course has one of each so there is no hidden
# random state to synchronize in LINK GAME.
WEAPON_BONE_SHOT = 1
WEAPON_SKULL_MINE = 2
WEAPON_HEX = 3
WEAPON_SHIELD = 4
BONE_YARD_WEAPONS = (
    (2, 1, WEAPON_BONE_SHOT),
    (14, 3, WEAPON_SKULL_MINE),
    (9, 14, WEAPON_HEX),
    (3, 11, WEAPON_SHIELD),
)


@dataclass(frozen=True)
class TrackDef:
    symbol: str
    title: str
    corners: tuple
    blocks: tuple = ()
    zips: tuple = ()
    weapons: tuple = ()


def expand_loop(corners):
    out = []
    for i, (x0, z0) in enumerate(corners):
        x1, z1 = corners[(i + 1) % len(corners)]
        ddx = x1 - x0
        ddz = z1 - z0
        if ddx == 0 and ddz == 0:
            raise ValueError(f"zero-length segment at {(x0,z0)}")
        if ddx != 0 and ddz != 0 and abs(ddx) != abs(ddz):
            raise ValueError(f"segment {(x0,z0)} -> {(x1,z1)} must be cardinal or 45-degree")
        dx = (ddx > 0) - (ddx < 0)
        dz = (ddz > 0) - (ddz < 0)
        x, z = x0, z0
        if not out:
            out.append((x, z))
        while (x, z) != (x1, z1):
            x += dx
            z += dz
            if (x, z) == corners[0] and i == len(corners) - 1:
                break
            out.append((x, z))
    if len(set(out)) != len(out):
        raise ValueError("track center-line crosses or reuses a cell")
    return out


def delta(a, b):
    dx = b[0] - a[0]
    dz = b[1] - a[1]
    if (dx, dz) == (0, 0) or max(abs(dx), abs(dz)) != 1:
        raise ValueError(f"non-adjacent path cells {a}, {b}")
    return dx, dz


def generate(t):
    path = expand_loop(t.corners)
    for x, z in path:
        if not (0 <= x < W and 0 <= z < H):
            raise ValueError(f"{t.title}: path cell {(x,z)} outside map")

    blocked = set(t.blocks)
    if blocked & set(path):
        raise ValueError(f"{t.title}: a block overlaps the road")

    road = [0] * (W * H)
    for x, z in blocked:
        if not (0 <= x < W and 0 <= z < H):
            raise ValueError(f"{t.title}: block {(x,z)} outside map")
        road[z * W + x] = 8

    headings = []
    for i, cell in enumerate(path):
        prev = path[i - 1]
        nxt = path[(i + 1) % len(path)]
        to_prev = delta(cell, prev)
        to_next = delta(cell, nxt)
        connections = frozenset((to_prev, to_next))
        if i == 0:
            if connections != frozenset((N, S)):
                raise ValueError(f"{t.title}: start must be on a vertical straight")
            tile = 7
        else:
            tile = ROAD_TILE.get(connections)
            if tile is None:
                raise ValueError(f"{t.title}: unsupported road connections {connections} at {cell}")
        road[cell[1] * W + cell[0]] = tile
        headings.append(HEADING[delta(cell, nxt)])

    # Fill the side cells touched by a true constant-width diagonal strip.
    # A diagonal center line crosses cell corners; road width therefore spills
    # into the two cardinal cells beside each diagonal step.
    path_set = set(path)
    for i, (x, z) in enumerate(path):
        step = delta((x, z), path[(i + 1) % len(path)])
        for (ox, oz), tile in FILLER_TILE_BY_STEP.get(step, ()):
            fx, fz = x + ox, z + oz
            if not (0 <= fx < W and 0 <= fz < H):
                continue
            if (fx, fz) in path_set:
                continue
            idx = fz * W + fx
            if road[idx] == 8:
                raise ValueError(f"{t.title}: diagonal shoulder overlaps block at {(fx,fz)}")
            if road[idx] not in (0, tile):
                raise ValueError(f"{t.title}: conflicting diagonal shoulder at {(fx,fz)}")
            road[idx] = tile

    zipmap = [ZIP_NONE] * (W * H)
    for x, z in t.zips:
        if not (0 <= x < W and 0 <= z < H):
            raise ValueError(f"{t.title}: zip strip {(x,z)} outside map")
        idx = z * W + x
        tile = road[idx]
        orientation = ZIP_ORIENTATION_BY_ROAD_TILE.get(tile)
        if orientation is None:
            raise ValueError(
                f"{t.title}: zip strip {(x,z)} must be on a straight cardinal/diagonal road, got tile {tile}"
            )
        zipmap[idx] = orientation

    # Weapon pickups live on authored center-line road cells. They are emitted
    # as compact x,z,type triples and mirrored by the runtime when required.
    for x, z, weapon in t.weapons:
        if not (0 <= x < W and 0 <= z < H):
            raise ValueError(f"{t.title}: weapon pickup {(x,z)} outside map")
        if weapon not in (WEAPON_BONE_SHOT, WEAPON_SKULL_MINE, WEAPON_HEX, WEAPON_SHIELD):
            raise ValueError(f"{t.title}: invalid weapon kind {weapon}")
        if (x, z) not in path_set:
            raise ValueError(f"{t.title}: weapon pickup {(x,z)} must be on the center-line path")

    blocked_indices = {z * W + x for x, z in blocked}
    ai = [8 if i in blocked_indices else 0 for i in range(W * H)]
    progress = [99] * (W * H)
    denom = max(1, len(path) - 1)
    for z in range(H):
        for x in range(W):
            idx = z * W + x
            if road[idx] == 8:
                continue
            best_i = min(range(len(path)), key=lambda i: (path[i][0] - x) ** 2 + (path[i][1] - z) ** 2)
            ai[idx] = headings[best_i]
            progress[idx] = (best_i * MAX_PROGRESS + denom // 2) // denom

    for i, (x, z) in enumerate(path):
        idx = z * W + x
        ai[idx] = headings[i]
        progress[idx] = (i * MAX_PROGRESS + denom // 2) // denom
    progress[path[0][1] * W + path[0][0]] = 0
    progress[path[-1][1] * W + path[-1][0]] = MAX_PROGRESS

    return path, road, ai, progress, zipmap


def emit_array(name, values):
    lines = [f"const uint8_t {name}[MAP_WIDTH * MAP_HEIGHT] PROGMEM =", "{"]
    for z in range(H):
        row = values[z * W:(z + 1) * W]
        lines.append("\t" + ",".join(f"{v:2d}" for v in row) + ",")
    lines.append("};")
    return "\n".join(lines)


def emit_weapon_pickups(name, entries):
    if len(entries) != 4:
        raise ValueError(f"{name}: expected exactly four weapon pickups")
    flat = []
    for x, z, weapon in entries:
        flat.extend((x, z, weapon))
    return (f"const uint8_t {name}[12] PROGMEM =\n{{\n\t" +
            ",".join(str(v) for v in flat) + ",\n};")


def endpoint(direction):
    dx, dz = direction
    return (TEX_CENTER + dx * TEX_CENTER, TEX_CENTER + dz * TEX_CENTER)


def point_segment_distance(px, py, ax, ay, bx, by):
    vx, vy = bx - ax, by - ay
    wx, wy = px - ax, py - ay
    denom = vx * vx + vy * vy
    if denom <= 0.0001:
        return math.hypot(px - ax, py - ay)
    t = max(0.0, min(1.0, (wx * vx + wy * vy) / denom))
    qx, qy = ax + t * vx, ay + t * vy
    return math.hypot(px - qx, py - qy)


def distance_to_centerline(px, py, connections):
    a, b = tuple(connections)
    ax, ay = endpoint(a)
    bx, by = endpoint(b)
    cx = cy = TEX_CENTER
    return min(
        point_segment_distance(px, py, ax, ay, cx, cy),
        point_segment_distance(px, py, cx, cy, bx, by),
    )


def ground_texel(x, y):
    """Fine 16x16 version of the original light-brick ground texture."""
    # Four-pixel-high brick courses; every other course is half-brick shifted.
    if (y & 3) == 0:
        return 2
    offset = 4 if (y & 4) else 0
    if ((x + offset) & 7) == 0:
        return 2
    return 3


def wall_texel(x, y):
    """Fine 16x16 dark-brick obstacle texture."""
    if (y & 3) == 0:
        return 0
    offset = 4 if (y & 4) else 0
    return 0 if ((x + offset) & 7) == 0 else 1


def shaped_road_distance(tile, px, py):
    if tile <= 18:
        return distance_to_centerline(px, py, TILE_CONNECTIONS[tile])

    # Infinite diagonal center lines passing only through one corner of this
    # side-fill cell.  Their road-width intersection is the required wedge.
    root2 = math.sqrt(2.0)
    if tile == 19:   # SW corner, \\ road
        return abs(px - py + TEX) / root2
    if tile == 20:   # NE corner, \\ road
        return abs(px - py - TEX) / root2
    if tile == 21:   # NW corner, / road
        return abs(px + py) / root2
    if tile == 22:   # SE corner, / road
        return abs(px + py - (TEX * 2)) / root2
    raise ValueError(f"unknown shaped road tile {tile}")


def make_track_texture(tile):
    if tile == 0:
        return [ground_texel(x, y) for y in range(TEX) for x in range(TEX)]
    if tile == 8:
        return [wall_texel(x, y) for y in range(TEX) for x in range(TEX)]

    out = []
    for y in range(TEX):
        for x in range(TEX):
            d = shaped_road_distance(tile, x + 0.5, y + 0.5)
            on_road = d <= ROAD_HALF_WIDTH
            if not on_road:
                value = ground_texel(x, y)
            elif d <= ROAD_CENTER_HALF_WIDTH:
                value = 2
            else:
                value = 1

            # Start/finish stripe crosses the vertical road at cell center.
            if tile == 7 and on_road and 7 <= y <= 9:
                value = 4 if (((x >> 1) ^ y) & 1) == 0 else 2
            out.append(value)
    return out


def generate_texture_assets():
    textures = []
    for tile in range(23):
        textures.extend(make_track_texture(tile))

    masks = []
    for tile in range(9, 23):
        rows = []
        for y in range(TEX):
            mask = 0
            for x in range(TEX):
                d = shaped_road_distance(tile, x + 0.5, y + 0.5)
                if d <= ROAD_HALF_WIDTH:
                    mask |= 0x8000 >> x
            rows.append(mask)
        masks.extend(rows)
    return textures, masks


def make_manual_zip_map(entries):
    values = [ZIP_NONE] * (W * H)
    for x, z, orientation in entries:
        if not (0 <= x < W and 0 <= z < H):
            raise ValueError(f"manual zip strip {(x,z)} outside map")
        values[z * W + x] = orientation
    return values


def emit_nibble_array(name, values):
    """Emit two 0..15 values per byte, high nibble first."""
    if len(values) & 1:
        values = list(values) + [0]
    packed = [((values[i] & 0x0f) << 4) | (values[i + 1] & 0x0f) for i in range(0, len(values), 2)]
    lines = [f"const uint8_t {name}[MAP_WIDTH * MAP_HEIGHT / 2] PROGMEM =", "{"]
    for i in range(0, len(packed), 16):
        lines.append("\t" + ",".join(f"0x{v:02x}" for v in packed[i:i + 16]) + ",")
    lines.append("};")
    return "\n".join(lines)


def emit_texture_assets():
    textures, masks = generate_texture_assets()
    lines = [
        "/* 16x16 source textures for map tiles 0..22. Two 4-bit 2x2 pattern IDs per byte. */",
        "const uint8_t trackTextures16Packed[23 * 128] PROGMEM =",
        "{",
    ]
    for tile in range(23):
        lines.append(f"\t/* tile {tile} */")
        base = tile * 256
        for y in range(TEX):
            row = textures[base + y * TEX:base + (y + 1) * TEX]
            packed = [((row[x] & 0x0f) << 4) | (row[x + 1] & 0x0f) for x in range(0, TEX, 2)]
            lines.append("\t" + ",".join(f"0x{v:02x}" for v in packed) + ",")
    lines.extend([
        "};",
        "",
        "/* 16-bit pavement rows for diagonal/45-degree and side-fill tiles 9..22. */",
        "const uint16_t diagonalRoadMasks16[14 * 16] PROGMEM =",
        "{",
    ])
    for tile in range(14):
        row = masks[tile * 16:(tile + 1) * 16]
        lines.append(f"\t/* tile {tile + 9} */ " + ",".join(f"0x{v:04x}" for v in row) + ",")
    lines.extend(["};", "", "const uint8_t diagonalMiniMasks[14] PROGMEM =", "{"])
    for tile in range(9, 23):
        mini = 0
        for my in range(2):
            for mx in range(2):
                d = shaped_road_distance(tile, 4.0 + mx * 8.0, 4.0 + my * 8.0)
                if d <= 3.70:
                    mini |= 1 << (3 - (my * 2 + mx))
        lines.append(f"\t0x{mini:x}, /* tile {tile} */")
    lines.append("};")
    return "\n".join(lines)


TRACKS = (
    TrackDef(
        symbol="graveCircuit",
        title="GRAVE CIRCUIT",
        corners=(
            (3, 7), (3, 2), (8, 2), (8, 5), (13, 5), (13, 11),
            (10, 11), (10, 14), (4, 14), (4, 11), (1, 11), (1, 8), (3, 8),
        ),
        blocks=tuple(
            [(5, z) for z in range(5, 11)] +
            [(6, z) for z in range(5, 11)] +
            [(9, z) for z in range(7, 10)] +
            [(10, z) for z in range(7, 10)] +
            [(11, z) for z in range(7, 10)]
        ),
        zips=((6, 2), (13, 8), (7, 14)),
        weapons=((5, 2, WEAPON_BONE_SHOT), (13, 6, WEAPON_SKULL_MINE), (5, 14, WEAPON_HEX), (10, 12, WEAPON_SHIELD)),
    ),
    TrackDef(
        symbol="deadmanCurve",
        title="DEADMAN CURVE",
        corners=(
            (3, 7), (3, 3), (5, 1), (10, 1), (13, 4), (13, 9),
            (10, 12), (7, 12), (5, 14), (2, 14), (2, 10), (1, 9),
            (1, 8), (3, 8),
        ),
        blocks=tuple(
            [(6, z) for z in range(4, 9)] +
            [(7, z) for z in range(4, 9)] +
            [(8, z) for z in range(5, 10)] +
            [(9, z) for z in range(5, 10)]
        ),
        zips=((4, 2), (8, 1), (12, 10)),
        weapons=((7, 1, WEAPON_BONE_SHOT), (13, 7, WEAPON_SKULL_MINE), (4, 14, WEAPON_HEX), (2, 10, WEAPON_SHIELD)),
    ),
    TrackDef(
        symbol="cryptRun",
        title="CRYPT RUN",
        corners=(
            (3, 7), (3, 3), (5, 1), (10, 1), (12, 3), (12, 6),
            (14, 8), (14, 13), (10, 13), (8, 11), (5, 11), (3, 13),
            (1, 13), (1, 10), (3, 8),
        ),
        blocks=tuple((x, z) for z in range(5, 9) for x in range(6, 10)),
        zips=((7, 1), (14, 11), (1, 11)),
        weapons=((3, 4, WEAPON_BONE_SHOT), (12, 5, WEAPON_SKULL_MINE), (11, 13, WEAPON_HEX), (1, 12, WEAPON_SHIELD)),
    ),
    TrackDef(
        symbol="tombstoneGp",
        title="TOMBSTONE GP",
        corners=(
            (3, 7), (3, 2), (14, 2), (14, 6), (10, 6), (10, 9),
            (14, 9), (14, 14), (5, 14), (5, 11), (1, 11), (1, 8),
            (3, 8),
        ),
        blocks=tuple((x, z) for z in range(4, 11) for x in range(6, 10)),
        zips=((9, 2), (14, 11), (9, 14)),
        weapons=((5, 2, WEAPON_BONE_SHOT), (10, 7, WEAPON_SKULL_MINE), (13, 14, WEAPON_HEX), (2, 11, WEAPON_SHIELD)),
    ),
    TrackDef(
        symbol="boneCanyon",
        title="BONE CANYON",
        corners=(
            (3, 7), (3, 2), (8, 2), (11, 5), (14, 5), (14, 11),
            (11, 14), (8, 14), (8, 10), (5, 10), (5, 13), (1, 13),
            (1, 8), (3, 8),
        ),
        blocks=tuple((x, z) for z in range(7, 10) for x in range(10, 13)),
        zips=((6, 2), (14, 8), (10, 14)),
        weapons=((9, 3, WEAPON_BONE_SHOT), (14, 9, WEAPON_SKULL_MINE), (8, 12, WEAPON_HEX), (3, 13, WEAPON_SHIELD)),
    ),
    TrackDef(
        symbol="skullValley",
        title="SKULL VALLEY",
        corners=(
            (3, 7), (3, 2), (10, 2), (13, 5), (13, 12), (10, 15),
            (4, 15), (1, 12), (1, 8), (3, 8),
        ),
        blocks=tuple((x, z) for z in range(5, 11) for x in range(5, 10)),
        zips=((7, 2), (13, 8), (7, 15)),
        weapons=((5, 2, WEAPON_BONE_SHOT), (13, 10, WEAPON_SKULL_MINE), (5, 15, WEAPON_HEX), (1, 10, WEAPON_SHIELD)),
    ),
    TrackDef(
        symbol="grimSwitchback",
        title="GRIM SWITCHBACK",
        corners=(
            (3, 7), (3, 2), (8, 2), (10, 4), (10, 7), (13, 7),
            (13, 12), (10, 12), (8, 10), (6, 10), (6, 13), (2, 13),
            (2, 10), (4, 10), (4, 8), (3, 8),
        ),
        blocks=tuple((x, z) for z in range(4, 7) for x in range(6, 9)),
        zips=((5, 2), (11, 7), (4, 13)),
        weapons=((7, 2, WEAPON_BONE_SHOT), (13, 9, WEAPON_SKULL_MINE), (9, 11, WEAPON_HEX), (2, 12, WEAPON_SHIELD)),
    ),
)


def main():
    out = [
        "/* AUTO-GENERATED by tools/generate_tracks.py.  Do not hand-edit. */",
        "/* Bone Yard remains the original map/AI/progress tables in BoneShakers.inc. */",
        "",
        emit_texture_assets(),
        "",
        "/* Deterministic zip overlays; two 4-bit ZIP_* orientation codes per byte. */",
        emit_nibble_array("boneYardZipMap", make_manual_zip_map(BONE_YARD_ZIPS)),
        "",
        "/* Fixed x,z,type weapon pickup triples. */",
        emit_weapon_pickups("boneYardWeaponPickups", BONE_YARD_WEAPONS),
        "",
    ]
    generated = []
    for t in TRACKS:
        path, road, ai, progress, zipmap = generate(t)
        generated.append((t, path, road, ai, progress, zipmap))

    for t, path, road, ai, progress, zipmap in generated:
        out.append(f"/* {t.title}: {len(path)} center-line cells */")
        out.append(emit_array(f"{t.symbol}Map", road))
        out.append("")
        out.append(emit_nibble_array(f"{t.symbol}AiMap", ai))
        out.append("")
        out.append(emit_array(f"{t.symbol}ProgressMap", progress))
        out.append("")
        out.append(emit_nibble_array(f"{t.symbol}ZipMap", zipmap))
        out.append("")
        out.append(emit_weapon_pickups(f"{t.symbol}WeaponPickups", t.weapons))
        out.append("")

        print(f"{t.title} ({len(path)} cells, {sum(1 for v in zipmap if v)} zip strips, {len(t.weapons)} weapon pickups)")
        for z in range(H):
            chars = []
            for x in range(W):
                v = road[z * W + x]
                if v == 8: ch = '#'
                elif v == 7: ch = 'S'
                elif v == 9: ch = '\\'
                elif v == 10: ch = '/'
                elif v >= 19: ch = ':'
                elif v >= 11: ch = 'd'
                elif v: ch = '+'
                else: ch = '.'
                chars.append(ch)
            print(''.join(chars))
        print()

    dest = Path(__file__).resolve().parent.parent / "TrackData.inc"
    dest.write_text("\n".join(out), encoding="utf-8")
    print(f"wrote {dest}")


if __name__ == "__main__":
    main()
