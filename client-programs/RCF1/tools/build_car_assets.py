#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import argparse

TRANSPARENT = (255, 0, 255)
# The supplied source has three red body shades plus neutral black/gray detail.
# Preserve those semantic roles as palette indices so one packed sprite set can
# be recolored exactly like MegaBomber's 4bpp palette blitter.
SOURCE_INDEX = {
    (0, 0, 0):       1,
    (145, 0, 0):     2,
    (182, 0, 0):     3,
    (255, 0, 0):     4,
    (72, 72, 72):    5,
    (145, 145, 145): 6,
    (218, 218, 218): 7,
}


def rgb332(rgb):
    """Uzebox byte order used by the existing Mode-18 track assets."""
    r, g, b = rgb
    r3 = (r * 7 + 127) // 255
    g3 = (g * 7 + 127) // 255
    b2 = (b * 3 + 127) // 255
    return (b2 << 6) | (g3 << 3) | r3


def make_palette(body_rgb, shade_levels=(145, 182, 255)):
    # index 0 is transparent and is never written by the blitter.
    p = [0] * 16
    p[1] = rgb332((0, 0, 0))
    # Match the source body's three intensity levels (145, 182, 255).
    for idx, level in zip((2, 3, 4), shade_levels):
        r = body_rgb[0] * level // 255
        g = body_rgb[1] * level // 255
        b = body_rgb[2] * level // 255
        p[idx] = rgb332((r, g, b))
    # Neutral detail remains common to every car color.
    p[5] = rgb332((72, 72, 72))
    p[6] = rgb332((145, 145, 145))
    p[7] = rgb332((218, 218, 218))
    return p


def fmt_bytes(data, per=16):
    lines = []
    for i in range(0, len(data), per):
        lines.append("    " + ",".join(f"0x{v:02x}" for v in data[i:i+per]) + ",")
    return "\n".join(lines)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--input", required=True)
    ap.add_argument("--c", required=True)
    ap.add_argument("--h", required=True)
    args = ap.parse_args()

    im = Image.open(args.input).convert("RGB")
    if im.size != (16, 272):
        raise SystemExit(f"expected 16x272 sprite strip, got {im.size[0]}x{im.size[1]}")

    frames = []
    masks = []
    for f in range(17):
        packed = []
        m = []
        for y in range(16):
            rowmask = [0, 0]
            indices = []
            for x in range(16):
                rgb = im.getpixel((x, f * 16 + y))
                if rgb == TRANSPARENT:
                    idx = 0
                else:
                    try:
                        idx = SOURCE_INDEX[rgb]
                    except KeyError:
                        raise SystemExit(f"unexpected car source color {rgb} at frame {f}, {x},{y}")
                    rowmask[x >> 3] |= 0x80 >> (x & 7)
                indices.append(idx)
            for x in range(0, 16, 2):
                packed.append((indices[x] << 4) | indices[x + 1])
            m.extend(rowmask)
        frames.append(packed)
        masks.append(m)

    palettes = [
        make_palette((255, 0, 0)),       # red
        make_palette((0, 255, 0)),       # green
        # Blue has only two DAC bits, so choose 1/3, 2/3 and full-scale
        # explicitly to retain three visibly distinct body shades.
        make_palette((0, 0, 255), (85, 170, 255)),
        make_palette((255, 255, 255)),   # white
    ]

    hp = Path(args.h)
    cp = Path(args.c)
    hp.write_text('''#pragma once
#include <stdint.h>
#include <avr/pgmspace.h>

#define RCPROAM_CAR_FRAME_COUNT 17u
#define RCPROAM_CAR_W 16u
#define RCPROAM_CAR_H 16u
#define RCPROAM_CAR_PACKED_STRIDE 8u
#define RCPROAM_CAR_FRAME_BYTES 128u
#define RCPROAM_CAR_MASK_BYTES 32u
#define RCPROAM_CAR_PALETTE_COUNT 4u
#define RCPROAM_CAR_PALETTE_COLORS 16u

#define RCPROAM_CAR_PALETTE_RED   0u
#define RCPROAM_CAR_PALETTE_GREEN 1u
#define RCPROAM_CAR_PALETTE_BLUE  2u
#define RCPROAM_CAR_PALETTE_WHITE 3u

extern const uint8_t rcproam_car_frame_pixels[RCPROAM_CAR_FRAME_COUNT][RCPROAM_CAR_FRAME_BYTES] PROGMEM;
extern const uint8_t rcproam_car_frame_masks[RCPROAM_CAR_FRAME_COUNT][RCPROAM_CAR_MASK_BYTES] PROGMEM;
extern const uint8_t rcproam_car_palettes[RCPROAM_CAR_PALETTE_COUNT][RCPROAM_CAR_PALETTE_COLORS] PROGMEM;
''')

    chunks = ['#include "car_sprites.h"\n']
    chunks.append('const uint8_t rcproam_car_frame_pixels[RCPROAM_CAR_FRAME_COUNT][RCPROAM_CAR_FRAME_BYTES] PROGMEM={\n')
    for i, data in enumerate(frames):
        chunks.append(f'  /* frame {i}: packed 4bpp, {i * 5.625:.3f} degrees */\n  {{\n{fmt_bytes(data)}\n  }},\n')
    chunks.append('};\n\n')
    chunks.append('const uint8_t rcproam_car_frame_masks[RCPROAM_CAR_FRAME_COUNT][RCPROAM_CAR_MASK_BYTES] PROGMEM={\n')
    for i, data in enumerate(masks):
        chunks.append(f'  /* frame {i} */\n  {{\n{fmt_bytes(data, 16)}\n  }},\n')
    chunks.append('};\n\n')
    chunks.append('const uint8_t rcproam_car_palettes[RCPROAM_CAR_PALETTE_COUNT][RCPROAM_CAR_PALETTE_COLORS] PROGMEM={\n')
    names = ['red', 'green', 'blue', 'white']
    for name, data in zip(names, palettes):
        chunks.append(f'  /* {name} */\n  {{\n{fmt_bytes(data, 16)}\n  }},\n')
    chunks.append('};\n')
    cp.write_text(''.join(chunks))


if __name__ == '__main__':
    main()
