#!/usr/bin/env python3
"""Generate 8-direction BoneShakers racer view bitmaps.

View 0 (rear) keeps using the original animated BoneShakers artwork at runtime.
This generator emits views 1..7 (rear-quarter, side, front-quarter, front and
mirrors) with the original-style black unicycle silhouette and pedal-height legs.
To save flash, generated non-rear views use one neutral animation phase; the local
rear view retains the original four-frame animation from BoneShakers.inc.
"""
from pathlib import Path
import math

BASE_W = 17
BASE_H = 26
SIZES = ((17, 26), (13, 20), (9, 13), (5, 8))


def new_image(w=BASE_W, h=BASE_H):
    return [[0 for _ in range(w)] for _ in range(h)]


def put(im, x, y, value=1):
    if 0 <= x < len(im[0]) and 0 <= y < len(im):
        im[y][x] = value


def line(im, x0, y0, x1, y1, value=1):
    x0, y0, x1, y1 = map(round, (x0, y0, x1, y1))
    dx = abs(x1 - x0)
    sx = 1 if x0 < x1 else -1
    dy = -abs(y1 - y0)
    sy = 1 if y0 < y1 else -1
    err = dx + dy
    while True:
        put(im, x0, y0, value)
        if x0 == x1 and y0 == y1:
            break
        e2 = err * 2
        if e2 >= dy:
            err += dy
            x0 += sx
        if e2 <= dx:
            err += dx
            y0 += sy


def rect(im, x0, y0, x1, y1, fill=False, value=1):
    if fill:
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                put(im, x, y, value)
    else:
        line(im, x0, y0, x1, y0, value)
        line(im, x1, y0, x1, y1, value)
        line(im, x1, y1, x0, y1, value)
        line(im, x0, y1, x0, y0, value)


def mirror(im):
    return [list(reversed(row)) for row in im]


def make_base_view(view, phase):
    """Create largest-size view.  Views 1..4 are authored; 5..7 are mirrors."""
    if view >= 5:
        return mirror(make_base_view(8 - view, phase))

    im = new_image()

    if view == 1:  # rear-right three-quarter
        rect(im, 7, 1, 11, 3, fill=True)
        line(im, 9, 4, 9, 5)
        line(im, 6, 6, 12, 6)
        line(im, 6, 6, 4, 9 + phase)
        line(im, 12, 6, 14, 8)
        line(im, 4, 9 + phase, 3, 10 + phase)
        line(im, 14, 8, 15, 9)
        line(im, 9, 7, 9, 14)
        line(im, 7, 8, 11, 8)
        line(im, 7, 10, 11, 10)
        line(im, 8, 12, 11, 12)
        line(im, 7, 8, 8, 12)
        line(im, 11, 8, 11, 12)
        line(im, 7, 14, 11, 14)
        left_pedal = (6 + phase, 17 + phase)
        right_pedal = (12, 18 - phase)
        line(im, 8, 15, *left_pedal)
        line(im, 10, 15, *right_pedal)
        line(im, left_pedal[0] - 1, left_pedal[1], left_pedal[0] + 1, left_pedal[1])
        line(im, right_pedal[0] - 1, right_pedal[1], right_pedal[0] + 1, right_pedal[1])

    elif view == 2:  # right side; racer is facing screen-right
        rect(im, 7, 1, 10, 4, fill=True)
        line(im, 8, 5, 8, 6)
        line(im, 7, 7, 9, 7)
        line(im, 9, 7, 12, 9 + phase)
        line(im, 12, 9 + phase, 14, 9 + phase)
        line(im, 7, 7, 6, 10)
        line(im, 6, 10, 8, 11)
        line(im, 8, 8, 8, 14)
        line(im, 7, 9, 9, 9)
        line(im, 7, 11, 9, 11)
        line(im, 7, 13, 9, 13)
        line(im, 7, 14, 10, 14)
        near_pedal = (6 + phase, 17 + phase)
        far_pedal = (11 + phase, 18 - phase)
        line(im, 8, 15, *near_pedal)
        line(im, 9, 15, *far_pedal)
        line(im, near_pedal[0] - 1, near_pedal[1], near_pedal[0] + 1, near_pedal[1])
        line(im, far_pedal[0] - 1, far_pedal[1], far_pedal[0] + 1, far_pedal[1])

    elif view == 3:  # front-right three-quarter
        rect(im, 6, 1, 10, 4, fill=False)
        line(im, 7, 1, 9, 1)
        line(im, 6, 2, 10, 2)
        line(im, 7, 4, 9, 4)
        # One strong eye socket makes the three-quarter face read at 1bpp.
        put(im, 8, 2, 0)
        put(im, 9, 2, 0)
        put(im, 8, 3, 1)
        line(im, 8, 5, 8, 6)
        line(im, 5, 7, 11, 7)
        line(im, 5, 7, 3, 9 + phase)
        line(im, 11, 7, 14, 9)
        line(im, 3, 9 + phase, 2, 10 + phase)
        line(im, 14, 9, 15, 10)
        line(im, 8, 8, 8, 14)
        line(im, 6, 9, 10, 9)
        line(im, 6, 11, 10, 11)
        line(im, 7, 13, 10, 13)
        line(im, 6, 9, 7, 13)
        line(im, 10, 9, 10, 13)
        line(im, 6, 14, 10, 14)
        left_pedal = (5 + phase, 18 - phase)
        right_pedal = (12 - phase, 17 + phase)
        line(im, 7, 15, *left_pedal)
        line(im, 9, 15, *right_pedal)
        line(im, left_pedal[0] - 1, left_pedal[1], left_pedal[0] + 1, left_pedal[1])
        line(im, right_pedal[0] - 1, right_pedal[1], right_pedal[0] + 1, right_pedal[1])

    elif view == 4:  # front
        rect(im, 6, 1, 10, 4, fill=False)
        line(im, 7, 1, 9, 1)
        line(im, 6, 2, 10, 2)
        line(im, 7, 4, 9, 4)
        # Two black eye sockets inside the mask make front/back unmistakable.
        put(im, 7, 2, 0)
        put(im, 9, 2, 0)
        put(im, 8, 3, 1)
        line(im, 8, 5, 8, 6)
        line(im, 4, 7, 12, 7)
        line(im, 4, 7, 2, 9 + (1 - phase))
        line(im, 12, 7, 14, 9 + phase)
        line(im, 2, 9 + (1 - phase), 1, 10 + (1 - phase))
        line(im, 14, 9 + phase, 15, 10 + phase)
        line(im, 8, 8, 8, 14)
        line(im, 6, 9, 10, 9)
        line(im, 6, 11, 10, 11)
        line(im, 6, 13, 10, 13)
        line(im, 6, 9, 6, 13)
        line(im, 10, 9, 10, 13)
        line(im, 6, 14, 10, 14)
        left_pedal = (5 + phase, 17 + phase)
        right_pedal = (11 - phase, 18 - phase)
        line(im, 7, 15, *left_pedal)
        line(im, 9, 15, *right_pedal)
        line(im, left_pedal[0] - 1, left_pedal[1], left_pedal[0] + 1, left_pedal[1])
        line(im, right_pedal[0] - 1, right_pedal[1], right_pedal[0] + 1, right_pedal[1])

    else:
        raise ValueError(f"view {view} is generated elsewhere or invalid")

    return im


def ellipse_fill(im, cx, cy, rx, ry, value=1):
    for y in range(int(cy - ry), int(cy + ry) + 1):
        for x in range(int(cx - rx), int(cx + rx) + 1):
            dx = (x - cx) / max(0.5, rx)
            dy = (y - cy) / max(0.5, ry)
            if dx * dx + dy * dy <= 1.0:
                put(im, x, y, value)


def make_unicycle_occluder(view, phase):
    """Mask-only black unicycle/frame behind the white skeleton artwork."""
    if view >= 5:
        return mirror(make_unicycle_occluder(8 - view, phase))

    im = new_image()
    # A wheel is broadest from the side and narrowest from front/rear.
    wheel_rx = {1: 2.5, 2: 3.5, 3: 3.0, 4: 2.5}[view]
    wheel_cx = 8
    axle_y = 18
    ellipse_fill(im, wheel_cx, 22, wheel_rx, 3.5)

    # Short unicycle frame from saddle/body to axle.  It remains mask-only,
    # matching the original rear sprite where the wheel is a black silhouette.
    line(im, 7, 15, wheel_cx - 1, axle_y)
    line(im, 9, 15, wheel_cx + 1, axle_y)
    line(im, wheel_cx - 1, axle_y, wheel_cx + 1, axle_y)

    # Crank/pedals sit above the wheel instead of letting the rider's legs run
    # all the way to the ground.
    if phase:
        line(im, wheel_cx - 2, axle_y + 1, wheel_cx + 2, axle_y - 1)
    else:
        line(im, wheel_cx - 2, axle_y - 1, wheel_cx + 2, axle_y + 1)
    return im


def combine_images(a, b):
    h = len(a)
    w = len(a[0])
    return [[1 if a[y][x] or b[y][x] else 0 for x in range(w)] for y in range(h)]


def resize_preserve(im, nw, nh):
    """Area-max reduction preserves thin 1bpp bones at small distances."""
    sh = len(im)
    sw = len(im[0])
    if (nw, nh) == (sw, sh):
        return [row[:] for row in im]
    out = new_image(nw, nh)
    for y in range(nh):
        y0 = math.floor(y * sh / nh)
        y1 = max(y0 + 1, math.ceil((y + 1) * sh / nh))
        for x in range(nw):
            x0 = math.floor(x * sw / nw)
            x1 = max(x0 + 1, math.ceil((x + 1) * sw / nw))
            out[y][x] = 1 if any(im[sy][sx] for sy in range(y0, min(y1, sh)) for sx in range(x0, min(x1, sw))) else 0
    return out


def make_mask(im):
    h = len(im)
    w = len(im[0])
    out = new_image(w, h)
    # One-pixel dilation creates the same black separation halo used by the
    # original BoneShakers masks. At tiny sizes use the same dilation; it is
    # important for visibility against the road texture.
    for y in range(h):
        for x in range(w):
            if im[y][x]:
                for yy in range(max(0, y - 1), min(h, y + 2)):
                    for xx in range(max(0, x - 1), min(w, x + 2)):
                        out[yy][xx] = 1
    return out


def pack_rows(im):
    h = len(im)
    w = len(im[0])
    stride = (w + 7) // 8
    vals = []
    for y in range(h):
        row = [0] * stride
        for x in range(w):
            if im[y][x]:
                row[x >> 3] |= 0x80 >> (x & 7)
        vals.extend(row)
    return vals


def emit_array(name, vals):
    lines = [f"const uint8_t {name}[] PROGMEM =", "{"]
    for i in range(0, len(vals), 16):
        lines.append("\t" + ", ".join(f"0x{v:02x}" for v in vals[i:i + 16]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    parts = [
        "/* AUTO-GENERATED by tools/generate_racer_views.py. Do not hand-edit. */",
        "/* View 0 uses the original animated rear artwork in BoneShakers.inc. */",
        "",
    ]
    data_names = []
    mask_names = []
    # Generated views use one neutral pedal/limb phase.  This halves the large
    # angle-specific art block while retaining all eight readable headings.
    phase = 0
    for view in range(1, 8):
        largest = make_base_view(view, phase)
        largest_unicycle = make_unicycle_occluder(view, phase)
        for dist, (w, h) in enumerate(SIZES):
            image = resize_preserve(largest, w, h)
            unicycle = resize_preserve(largest_unicycle, w, h)
            mask = combine_images(make_mask(image), unicycle)
            dname = f"racer_v{view}_d{dist}_data"
            mname = f"racer_v{view}_d{dist}_mask"
            parts.append(emit_array(dname, pack_rows(image)))
            parts.append("")
            parts.append(emit_array(mname, pack_rows(mask)))
            parts.append("")
            data_names.append((view, dist, dname))
            mask_names.append((view, dist, mname))

    parts.extend([
        "const uint8_t * const racerViewDataTable[7 * 4] PROGMEM =",
        "{",
    ])
    for view in range(1, 8):
        names = [n for v, d, n in data_names if v == view]
        parts.append("\t" + ", ".join(names) + ",")
    parts.extend(["};", "", "const uint8_t * const racerViewMaskTable[7 * 4] PROGMEM =", "{"])
    for view in range(1, 8):
        names = [n for v, d, n in mask_names if v == view]
        parts.append("\t" + ", ".join(names) + ",")
    parts.extend([
        "};",
        "",
        "const uint8_t racerViewWidths[4] PROGMEM = {17,13,9,5};",
        "const uint8_t racerViewHeights[4] PROGMEM = {26,20,13,8};",
        "",
    ])

    dest = Path(__file__).resolve().parent.parent / "RacerViews.inc"
    dest.write_text("\n".join(parts), encoding="utf-8")
    print(f"wrote {dest}")


if __name__ == "__main__":
    main()
