"""Pack source SNES hit and guard OBJ frames for the shared combat palette."""
from pathlib import Path
import numpy as np
from PIL import Image

# Native RGBA crops from the USA SNES ROM, Ryu standing light punch vs Ken.
# Hit fields 2416, 2420, 2426 (OBJ palette 4); guard fields 5296, 5300,
# 5306 (OBJ palette 2). Each crop is centered on the original effect origin.
SOURCE = Path(__file__).resolve().parents[1] / 'assets/effects'
SPARK_SLOT = 0x3cf800

def generate(palette):
    colors = np.asarray(palette[1:15], dtype=np.int32)
    rgb = np.stack(((colors & 7) * 255 // 7,
                    ((colors >> 3) & 7) * 255 // 7,
                    (colors >> 6) * 85), axis=-1)
    packed = bytearray()
    for kind in ('hit', 'block'):
        for frame in range(3):
            image = Image.open(SOURCE / f'{kind}-spark-{frame}.png')
            rgba = np.asarray(image.resize((24, 16), Image.Resampling.NEAREST), dtype=np.int32)
            pixels = (((rgba[..., :3, None] - rgb.T) ** 2).sum(axis=2).argmin(axis=2) + 1)
            pixels[rgba[..., 3] == 0] = 0
            packed.extend(((pixels[:, ::2] << 4) | pixels[:, 1::2]).astype(np.uint8).tobytes())
    assert len(packed) == 6 * 192
    return packed

def combo_pixels():
    digits=(0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf)
    result=bytearray()
    for hits in range(32):
        pixels=np.zeros((5,8),dtype=np.uint8)
        for x,digit in ((0,hits//10),(4,hits%10)):
            if not x and hits<10:continue
            for y in range(5):
                for bit in range(3):
                    if digits[digit]&(1<<(14-y*3-bit)):pixels[y,x+bit]=14
        result.extend(((pixels[:,::2]<<4)|pixels[:,1::2]).tobytes())
    return result

def append(out, archive, palette, directory_bytes):
    assert 0x3cf000 + directory_bytes <= SPARK_SLOT
    pixels = generate(palette)+combo_pixels()
    assert SPARK_SLOT + len(pixels) <= 0x3d0000
    (out / 'spark_assets.h').write_text(
        f'#define SPARK_DISK {len(archive)}UL\n'
        f'#define SPARK_SLOT 0x{SPARK_SLOT:x}\n'
        f'#define COMBO_SLOT 0x{SPARK_SLOT+1152:x}\n'
        f'#define SPARK_BYTES {len(pixels)}\n')
    archive.extend(pixels)

def extract(captures, output):
    """Extract RGBA sprites from capture.cpp's --impact-art fixture (Ryu vs Ken)."""
    from graphics import sprites

    samples = (
        ('hit', 4, 107, 137, ((2416, 1), (2420, 4), (2426, 3))),
        ('block', 2, 107, 133, ((5296, 4), (5300, 4), (5306, 4))),
    )
    for kind, palette_id, cx, cy, frames in samples:
        for index, (frame, count) in enumerate(frames):
            objects, palette = sprites(captures / f'{frame:06}')
            objects = [obj for obj in objects if obj['palette'] == palette_id
                       and 85 < obj['x'] < 124 and 110 < obj['y'] < 156]
            assert len(objects) == count, (kind, frame, len(objects))
            rgba = np.zeros((256, 256, 4), dtype=np.uint8)
            for obj in reversed(objects):
                x, y, size = obj['x'], obj['y'], obj['size']
                pixels = obj['pixels']
                mask = pixels != 0
                dest = rgba[y:y+size, x:x+size]
                dest[mask, :3] = palette[128 + 16 * palette_id + pixels[mask]]
                dest[mask, 3] = 255
            Image.fromarray(rgba[cy-16:cy+16, cx-16:cx+16]).save(
                output / f'{kind}-spark-{index}.png')

if __name__ == '__main__':
    import argparse

    parser = argparse.ArgumentParser(description=extract.__doc__)
    parser.add_argument('captures', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    extract(args.captures, args.output)
