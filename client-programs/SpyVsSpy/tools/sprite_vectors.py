"""Original map/submission-order boundary cases for the native AVR oracle."""
import random


def map_cases():
    rng = random.Random(0xdbeb)
    result = []
    planes = (0x6cd, 0x63d, 0x685, 0x5f5, 0x5ad, 0x715)

    def add(name, kind=17, patch=None, cells=None):
        before = bytearray(rng.randbytes(2048))
        for address in planes:
            before[address:address+72] = bytes(72)
        before[0x1d] = before[0x3d] = 0x80
        before[0x2a] = before[0x4a] = 13
        before[0x22:0x25] = bytes([0, 0, 0])
        before[0x42:0x45] = bytes([6, 4, 1])
        before[0x25] = before[0x45] = 1
        before[0x31] = 0x3d
        before[0x51] = 0xd7
        before[0x7b] = before[0x8b] = 0
        if cells:
            for (plane, index), value in cells.items(): before[planes[plane]+index] = value
        if patch:
            for address, value in patch.items(): before[address] = value
        palette = bytearray(b & 63 for b in rng.randbytes(32))
        for index in (0, 4, 8, 12): palette[index+16] = palette[index]
        video = rng.randbytes(2048)+palette+bytes([0x1e, 0, 0, 0])
        pads = bytes([len(result)*37 & 255, len(result)*73 & 255, len(result)*19 & 255])
        result.append((name, kind, 0, bytes(before), video, pads))

    for value in range(256):
        # Walk all source bits, both halves, counts and marker active flags.
        add(f"map-value-{value}", cells={(value % 6, value % 70): value},
            patch={0x7b: value, 0x1d: value, 0x3d: value ^ 0x80})
    for plane in range(6):
        for bit in range(8):
            add(f"map-plane-{plane}-bit-{bit}", cells={(plane, 0): 1 << bit, (plane, 69): 1 << bit})
    for i in range(64):
        cells = {(plane, index): rng.randrange(256) for plane in range(6) for index in range(70)}
        add(f"map-or-{i}", cells=cells,
            patch={0x24: (0, 1, 255)[i % 3], 0x44: (0, 1, 255)[i//3 % 3],
                   0x2a: (0, 13)[i & 1], 0x4a: (0, 13)[i >> 1 & 1],
                   0x22: i*17 & 255, 0x23: i*29 & 255, 0x42: i*37 & 255, 0x43: i*19 & 255})
    for mode in range(256):
        add(f"submission-mode-{mode}", 18,
            patch={0x8b: mode, 0x36: mode, 0x56: 255-mode,
                   0x2a: mode % 14, 0x4a: (mode*7) % 14, 0x7b: mode})
    for y1, y2 in ((0, 0), (0, 255), (255, 0), (255, 255), (127, 128), (128, 127)):
        for mode in (0, 1, 2, 255):
            for first, second in ((0, 0), (0, 13), (13, 0), (13, 13)):
                add(f"submission-order-{mode}-{y1}-{y2}-{first}-{second}", 18,
                    patch={0x8b: mode, 0x36: y1, 0x56: y2, 0x2a: first, 0x4a: second,
                           0x24: 0, 0x44: 0}, cells={(0, 0): 1, (1, 69): 0x80})
    return result
