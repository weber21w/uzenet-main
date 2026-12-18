"""Compile native background banks while retaining original BG opacity.

Equal output colors with different source opacity must remain distinct:
behind-background sprites depend on source 2bpp value zero, not final RGB.
"""
from collections import Counter


def compile_background(pixels, opacity, pair_encode):
    assert len(pixels) == len(opacity) == 256*240
    if any(value >= 15 for value in pixels):
        raise ValueError("Background needs more scene colors; preserve it and revise the renderer")
    keys = []
    for ty in range(30):
        for tx in range(32):
            colors = bytes(pixels[(ty*8+y)*256+tx*8+x] for y in range(8) for x in range(8))
            masks = bytes(sum(bool(opacity[(ty*8+y)*256+tx*8+x]) << (7-x) for x in range(8)) for y in range(8))
            keys.append((colors, masks))
    ordered = [key for key, _ in Counter(keys).most_common()]
    pinned = max(0, len(ordered)-128)
    if pinned > 55:
        raise ValueError("Background exceeds mixed tile capacity; preserve it and revise the renderer")
    ids = {key: 128+i if i < 128 else 8+i-128 for i, key in enumerate(ordered)}
    def encode(tile):
        return bytes(pair_encode[tile[i] | (tile[i+1] << 4)] for i in range(0, 64, 2))
    rom = b"".join(encode(key[0]) for key in ordered[:128])
    rom += bytes([pair_encode[0]])*(4096-len(rom))
    ram = b"".join(encode(key[0]) for key in ordered[128:])
    ram += bytes([pair_encode[0]])*(55*32-len(ram))+bytes([254])*32
    masks = bytearray(2048)
    for key, tile_id in ids.items():
        masks[tile_id*8:tile_id*8+8] = key[1]
    vram = b"".join(bytes(ids[key] for key in keys[y*32:(y+1)*32])+b"\x3f" for y in range(30))
    files = {"rom-tiles.bin": rom, "ram-tiles.bin": ram, "opacity.bin": bytes(masks), "vram.bin": vram}
    metadata = {"background_patterns": len(ordered), "rom_tiles": min(128, len(ordered)), "ram_tiles": pinned,
                "background_opacity_preserved": True}
    return files, metadata
