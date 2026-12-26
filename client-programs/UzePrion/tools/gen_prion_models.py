#!/usr/bin/env python3
"""Convert PRION's PICO-8 models.txt into compact RGB332 vertex/face tables
for the UzePrion ESP8266 Coprocessor VM (vmcc)."""
import os
import sys

# Standard PICO-8 palette (0..15) with PRION's game.lua pal() remaps applied:
#   pal(1, 140, 1)  -> #065AB5 (rich water blue)
#   pal(2, 131, 1)  -> #125359 (dark teal)
#   pal(13, 134, 1) -> #754665 (plum/purple-gray)
#   pal(15, 138, 1) -> #008751 -> wait: 138 in PICO-8 extended palette is #00B543 / #008751 dark green
PICO8_RGB = {
    0:  (0,   0,   0),     # black
    1:  (6,   90,  181),   # remapped 140: vibrant ocean blue
    2:  (18,  83,  89),    # remapped 131: deep teal
    3:  (0,   135, 81),    # dark green
    4:  (171, 82,  54),    # brown
    5:  (95,  87,  79),    # dark gray
    6:  (194, 195, 199),   # light gray
    7:  (255, 241, 232),   # white
    8:  (255, 0,   77),    # red
    9:  (255, 163, 0),     # orange
    10: (255, 236, 39),    # yellow
    11: (0,   228, 54),    # bright green
    12: (41,  173, 255),   # sky blue / cyan
    13: (117, 70,  101),   # remapped 134: muted plum
    14: (255, 119, 168),   # pink / magenta
    15: (0,   168, 68),    # remapped 138: forest green
}


def rgb_to_rgb332(r: int, g: int, b: int) -> int:
    r3 = min(7, (r * 7 + 127) // 255)
    g3 = min(7, (g * 7 + 127) // 255)
    b2 = min(3, (b * 3 + 127) // 255)
    return (b2 << 6) | (g3 << 3) | r3


# Exact RGB values of PRION_PAL16 in src/main.c so blended PICO-8 dither pairs
# map to perceptually distinct shaded 16-color faces (preserves 3D facets!).
PAL16_RGB = [
    (0,   0,   0),    #  0 BLACK
    (0,   36,  170),  #  1 NAVY
    (0,   108, 255),  #  2 BLUE
    (0,   108, 0),    #  3 DGREEN
    (180, 72,  0),    #  4 BROWN
    (72,  72,  85),   #  5 DGRAY
    (180, 180, 170),  #  6 LGRAY
    (255, 255, 255),  #  7 WHITE
    (255, 0,   0),    #  8 RED
    (255, 144, 0),    #  9 ORANGE
    (255, 255, 0),    # 10 YELLOW
    (36,  255, 0),    # 11 LIME
    (36,  216, 255),  # 12 CYAN
    (144, 36,  170),  # 13 PURPLE
    (255, 72,  170),  # 14 PINK
    (0,   180, 85),   # 15 GREEN
]


def pico_color_to_pal4(col: int) -> int:
    lo = col & 0x0F
    hi = (col >> 4) & 0x0F
    if hi == 0 or hi == lo:
        return lo
    r1, g1, b1 = PICO8_RGB[lo]
    r2, g2, b2 = PICO8_RGB[hi]
    rm, gm, bm = (r1 + r2) // 2, (g1 + g2) // 2, (b1 + b2) // 2
    best_i, best_d = lo, 10**9
    for idx, (pr, pg, pb) in enumerate(PAL16_RGB):
        d = (rm - pr) ** 2 + (gm - pg) ** 2 + (bm - pb) ** 2
        if d < best_d:
            best_d = d
            best_i = idx
    return best_i


# PRION 1-based model indices (0-based in models.txt):
# We keep all non-shadow playable/world models and map them cleanly to compact IDs.
MODEL_SELECT = [
    (0,  "MDL_TREE",          "Tree"),
    (1,  "MDL_PLAYER",        "Player Hoverplane"),
    (3,  "MDL_SEEDER",        "Seeder Saucer"),
    (5,  "MDL_DRONE",         "Drone"),
    (7,  "MDL_TREE_DEAD",     "Destroyed Tree"),
    (8,  "MDL_RADAR",         "Radar Dish"),
    (12, "MDL_BUSH",          "Bush"),
    (13, "MDL_BUSH_DEAD",     "Destroyed Bush"),
    (18, "MDL_BOMBER",        "Bomber"),
    (20, "MDL_FIGHTER",       "Fighter"),
    (25, "MDL_PEST",          "Pest Octahedron"),
    (27, "MDL_ATTRACTOR",     "Attractor"),
    (29, "MDL_MYSTERY",       "Mystery Craft"),
    (31, "MDL_MINIPEST",      "Mini Pest"),
    (33, "MDL_HOUSE",         "House"),
]


def parse_models(path: str):
    with open(path, "r", encoding="utf-8") as f:
        blocks = [b.strip() for b in f.read().strip().split("\n\n") if b.strip()]
    models = []
    for blk in blocks:
        rows = [[int(x) for x in line.strip().split(",") if x.strip() != ""]
                for line in blk.strip().splitlines() if line.strip()]
        vraw, fraw, xtra = rows[0], rows[1], rows[2]
        ox, oy, oz, scale = xtra[0], xtra[1], xtra[2], xtra[3]
        verts = []
        for i in range(0, len(vraw) - 2, 3):
            vx = (vraw[i]     - ox) * scale
            vy = (vraw[i + 1] - oy) * scale
            vz = (vraw[i + 2] - oz) * scale
            # Clamp to signed int8 (-127..127)
            verts.append((max(-127, min(127, vx)),
                          max(-127, min(127, vy)),
                          max(-127, min(127, vz))))
        faces = []
        for i in range(0, len(fraw) - 3, 4):
            a = fraw[i] - 1
            b = fraw[i + 1] - 1
            c = fraw[i + 2] - 1
            col = pico_color_to_pal4(fraw[i + 3])
            faces.append((a, b, c, col))
        models.append((verts, faces))
    return models


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    src_txt = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "models.txt")
    out_h   = sys.argv[2] if len(sys.argv) > 2 else os.path.join(here, "..", "vm", "prion_models.h")

    all_models = parse_models(src_txt)

    # Deduplicate identical vertex lists across recolored variants (e.g. Tree/TreeInf,
    # Drone/Mutant, Fighter/FighterWeak, Bush/BushInf) to save VM_DATA bytes!
    vert_pool = []   # flat list of int8 (x, y, z)
    vert_map = {}    # tuple(verts) -> (v_off_index, v_count)
    face_pool = []   # flat list of uint8 (a, b, c, rgb332)
    meta = []        # (v_off_verts, v_cnt, f_off_faces, f_cnt, enum_name, label)

    for raw_idx, enum_name, label in MODEL_SELECT:
        verts, faces = all_models[raw_idx]
        vkey = tuple(verts)
        if vkey in vert_map:
            v_off, v_cnt = vert_map[vkey]
        else:
            v_off = len(vert_pool) // 3
            v_cnt = len(verts)
            for vx, vy, vz in verts:
                vert_pool.extend([vx, vy, vz])
            vert_map[vkey] = (v_off, v_cnt)

        f_off = len(face_pool) // 2
        f_cnt = len(faces)
        for a, b, c, col in faces:
            assert 0 <= a < 16 and 0 <= b < 16 and 0 <= c < 16 and 0 <= col < 16
            face_pool.extend([(a << 4) | b, (c << 4) | col])
        meta.append((v_off, v_cnt, f_off, f_cnt, enum_name, label))

    total_bytes = len(vert_pool) + len(face_pool) + len(meta) * 4
    print(f"Packed {len(meta)} PRION models: {len(vert_pool)//3} unique verts ({len(vert_pool)} B), "
          f"{len(face_pool)//2} faces ({len(face_pool)} B, nibble-packed), total = {total_bytes} B")

    lines = []
    lines.append("/* Auto-generated by tools/gen_prion_models.py from PRION models.txt. */")
    lines.append("#ifndef UZEPRION_MODELS_H")
    lines.append("#define UZEPRION_MODELS_H")
    lines.append("")
    for idx, (_, _, _, _, enum_name, label) in enumerate(meta):
        lines.append(f"#define {enum_name:<18s} {idx}")
    lines.append(f"#define MDL_COUNT          {len(meta)}")
    lines.append("")

    # Parallel arrays (super vmcc-friendly, zero struct-alignment overhead; all offsets < 256!)
    assert all(m[0] < 256 and m[2] < 256 for m in meta), "voff/foff exceeds u8!"
    lines.append("static const unsigned char mdl_voff[MDL_COUNT] = {")
    lines.append("    " + ", ".join(str(m[0]) for m in meta))
    lines.append("};")
    lines.append("static const unsigned char mdl_vcnt[MDL_COUNT] = {")
    lines.append("    " + ", ".join(str(m[1]) for m in meta))
    lines.append("};")
    lines.append("static const unsigned char mdl_foff[MDL_COUNT] = {")
    lines.append("    " + ", ".join(str(m[2]) for m in meta))
    lines.append("};")
    lines.append("static const unsigned char mdl_fcnt[MDL_COUNT] = {")
    lines.append("    " + ", ".join(str(m[3]) for m in meta))
    lines.append("};")
    lines.append("")

    lines.append(f"/* {len(vert_pool)//3} unique 3D vertices: x, y, z (signed int8) */")
    lines.append(f"static const signed char mdl_verts[{len(vert_pool)}] = {{")
    for i in range(0, len(vert_pool), 18):
        lines.append("    " + ", ".join(str(v) for v in vert_pool[i:i+18]) + ",")
    lines.append("};")
    lines.append("")

    lines.append(f"/* {len(face_pool)//2} nibble-packed triangles: (v0<<4)|v1, (v2<<4)|pal4 */")
    lines.append(f"static const unsigned char mdl_faces[{len(face_pool)}] = {{")
    for i in range(0, len(face_pool), 16):
        lines.append("    " + ", ".join(f"0x{v:02X}" for v in face_pool[i:i+16]) + ",")
    lines.append("};")
    lines.append("")
    lines.append("#endif /* UZEPRION_MODELS_H */")

    with open(out_h, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print(f"Wrote {out_h}")


if __name__ == "__main__":
    main()
