#!/usr/bin/env python3
from pathlib import Path
import random
import re

ROOT = Path(__file__).resolve().parents[1]
DISPLAY_WIDTH = 128
DISPLAY_HEIGHT = 64


def load_scale_lut():
    text = (ROOT / "LUT.h").read_text()
    body = re.search(r"scaleLUT\[\].*?\{(.*?)\};", text, re.S).group(1)
    return [int(v) for v in re.findall(r"\d+", body)]


SCALE_LUT = load_scale_lut()


def draw_no_outline(screen, wbuf, data, x, y, half_size, inv_dist, shift, invert, optimized):
    size = (2 * half_size) & 0xFF
    reduced = (half_size - 1) >> shift
    base = reduced * reduced
    i0 = -x if x < 0 else 0
    i1 = DISPLAY_WIDTH - x if x + size > DISPLAY_WIDTH else size
    j0 = -y if y < 0 else 0
    j1 = DISPLAY_HEIGHT - y if y + size > DISPLAY_HEIGHT else size
    out_x = x if x >= 0 else 0
    invert_mask = 0xFFFF if invert else 0

    for i in range(i0, i1):
        visible = wbuf[out_x] < inv_dist
        if visible:
            u = SCALE_LUT[base + (i >> shift)]
            out_y = y if y >= 0 else 0
            buffer_pos = out_y & 7
            ptr = out_x + ((out_y & 0x38) << 4)
            local = screen[ptr]
            write_mask = 1 << buffer_pos
            transparency = data[u * 2]
            colour = data[u * 2 + 1] ^ invert_mask

            if not (optimized and transparency == 0):
                for j in range(j0, j1):
                    v = SCALE_LUT[base + (j >> shift)]
                    mask = 1 << v
                    if transparency & mask:
                        if colour & mask:
                            local |= write_mask
                        else:
                            local &= (~write_mask) & 0xFF
                    out_y += 1
                    buffer_pos += 1
                    write_mask = (write_mask << 1) & 0xFF
                    if buffer_pos == 8:
                        buffer_pos = 0
                        write_mask = 1
                        screen[ptr] = local
                        if out_y < DISPLAY_HEIGHT:
                            ptr += DISPLAY_WIDTH
                        local = screen[ptr]
                screen[ptr] = local
        out_x += 1


def draw_outline(screen, wbuf, data, x, y, half_size, inv_dist, shift, invert, optimized):
    size = (2 * half_size) & 0xFF
    reduced = (half_size - 1) >> shift
    base = reduced * reduced
    i0 = -x if x < 0 else 0
    i1 = DISPLAY_WIDTH - x if x + size > DISPLAY_WIDTH else size
    j0 = -y if y < 0 else 0
    j1 = DISPLAY_HEIGHT - y if y + size > DISPLAY_HEIGHT else size
    out_x = x if x >= 0 else 0
    invert_mask = 0xFFFF if invert else 0
    left_tc = middle_t = right_t = middle_c = right_c = 0
    was_visible = False

    for i in range(i0, i1):
        visible = wbuf[out_x] < inv_dist
        if visible:
            left_right = 0
            if i >= i1 - 2:
                if was_visible:
                    left_tc = middle_c & middle_t
                    middle_c = right_c
                    middle_t = right_t
                    right_t = 0
                    right_c = 0
                    left_right = left_tc
                else:
                    break
            else:
                u = SCALE_LUT[base + (i >> shift)]
                if was_visible:
                    left_tc = middle_c & middle_t
                    middle_c = right_c
                    middle_t = right_t
                    right_t = data[u * 2]
                    right_c = data[u * 2 + 1] ^ invert_mask
                    left_right = left_tc | (right_c & right_t)
                else:
                    left_tc = 0
                    right_t = data[u * 2]
                    right_c = data[u * 2 + 1] ^ invert_mask
                    middle_c = right_c
                    middle_t = right_t
                    left_right = right_c & right_t

            if not (optimized and middle_t == 0 and left_right == 0):
                out_y = y if y >= 0 else 0
                buffer_pos = out_y & 7
                ptr = out_x + ((out_y & 0x38) << 4)
                local = screen[ptr]
                write_mask = 1 << buffer_pos
                up_white = middle_opaque = down_opaque = False
                middle_white = down_white = False
                left_outline = down_left_outline = False

                for j in range(j0, j1):
                    up_white = middle_opaque and middle_white
                    middle_opaque = down_opaque
                    middle_white = down_white
                    left_outline = down_left_outline
                    if j >= j1 - 2:
                        down_opaque = down_white = down_left_outline = False
                    else:
                        v = SCALE_LUT[base + (j >> shift)]
                        mask = 1 << v
                        down_left_outline = bool(left_right & mask)
                        down_opaque = bool(middle_t & mask)
                        down_white = bool(middle_c & mask)
                    if middle_opaque:
                        if middle_white:
                            local |= write_mask
                        else:
                            local &= (~write_mask) & 0xFF
                    elif left_outline or up_white or (down_opaque and down_white):
                        local &= (~write_mask) & 0xFF
                    out_y += 1
                    buffer_pos += 1
                    write_mask = (write_mask << 1) & 0xFF
                    if buffer_pos == 8:
                        buffer_pos = 0
                        write_mask = 1
                        screen[ptr] = local
                        if out_y < DISPLAY_HEIGHT:
                            ptr += DISPLAY_WIDTH
                        local = screen[ptr]
                screen[ptr] = local
        out_x += 1
        was_visible = visible


def main():
    source = (ROOT / "Draw.c").read_text()
    assert "middleTransparencyColumn == 0 && leftRightOutlineColumn == 0" in source
    assert "if(transparencyColumn == 0)" in source

    rng = random.Random(0x5CA1ED)
    for outline in (False, True):
        for _ in range(2500):
            half_size = rng.randint(3, 64)
            shift = 2 if half_size > 32 else 1 if half_size > 16 else 0
            size = 2 * half_size
            x = rng.randint(-min(size - 1, 100), 127)
            y = rng.randint(-min(size - 1, 63), 63)
            if x <= -size or y <= -size or x >= DISPLAY_WIDTH or y >= DISPLAY_HEIGHT:
                continue
            inv_dist = rng.randint(1, 255)
            wbuf = [rng.randint(0, 255) for _ in range(DISPLAY_WIDTH)]
            # Bias toward sparse real-world sprite columns while retaining
            # fully random cases.
            data = []
            for _col in range(16):
                transparency = 0 if rng.random() < 0.45 else rng.getrandbits(16)
                colour = rng.getrandbits(16)
                data.extend((transparency, colour))
            initial = [rng.getrandbits(8) for _ in range(1024)]
            old = initial.copy()
            new = initial.copy()
            args = (wbuf, data, x, y, half_size, inv_dist, shift, bool(rng.getrandbits(1)))
            if outline:
                draw_outline(old, *args, optimized=False)
                draw_outline(new, *args, optimized=True)
            else:
                draw_no_outline(old, *args, optimized=False)
                draw_no_outline(new, *args, optimized=True)
            assert old == new, (outline, x, y, half_size, inv_dist)

    print("sparse scaled-sprite column skipping is raster-exact")


if __name__ == "__main__":
    main()
