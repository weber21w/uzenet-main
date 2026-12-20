"""Source palette/fade/clear oracle inputs; expected effects execute the ROM."""
import random


def cases(rom):
    rng = random.Random(0xfe44)
    result = []

    def add(name, kind, selector=0, patch=None):
        before = bytearray(rng.randbytes(2048))
        before[0], before[1], before[7], before[0x81], before[0x57a] = 0x88, 0x1e, 0, 0, 0
        before[0x0d:0x0f] = bytes([0x51, 0xc3])
        if patch:
            for address, value in patch.items(): before[address] = value
        palette = bytearray(b & 63 for b in rng.randbytes(32))
        for index in (0, 4, 8, 12): palette[index+16] = palette[index]
        video = rng.randbytes(2048)+palette+bytes([0x1e, 0, 0, 0])
        pads = bytes([len(result)*37 & 255, len(result)*73 & 255, len(result)*19 & 255])
        result.append((name, kind, selector, bytes(before), video, pads))

    # Put one case of every entry point first, including both full fades and
    # direct clear, so --limit can cheaply exercise all new public ABIs.
    for kind in range(19, 32):
        add(f"entry-{kind}", kind)
    for selector in (0, 1, 2, 128, 129, 130):
        for gate in (0, 1, 255):
            add(f"select-{selector}-{gate}", 19, selector, {0x57a: gate})
    # CPU return-stack bytes are excluded by the source-state ABI. A pointer
    # into $0160..$01FF would read the oracle's artificial return sentinel,
    # rather than the provided state; use non-stack source RAM and PRG here.
    pointers = (0, 0xf8, 0x100, 0x400, 0x55a, 0x569, 0x570, 0x7f8,
                0x800, 0x1000, 0x1800, 0xc351, 0xc361, 0xfff8)
    for kind in (20, 21):
        for pointer in pointers:
            add(f"copy-{kind}-{pointer:04x}", kind, patch={0x0d: pointer & 255, 0x0e: pointer >> 8})
    for gate in range(256):
        add(f"submit-gate-{gate}", 22, patch={0x57a: gate, 7: gate})
    for value in range(256):
        values = {**{0x56a+i: (value+i*17) & 255 for i in range(16)},
                  **{0x55a+i: (value+i*29) & 255 for i in range(16)}}
        add(f"clamp-{value}", 23, patch=values)
        add(f"darken-{value}", 24, patch=values)
    # All 65,536 candidate/cap pairs, 32 pairs per actual source/native call.
    # $FF19 first adds $10 with byte wrap; choose the prior value accordingly.
    for chunk in range(2048):
        patch = {0x57a: chunk % 2}
        for i in range(32):
            candidate, cap = divmod(chunk*32+i, 256)
            address = (0x56a if i < 16 else 0x55a)+(i & 15)
            saved = (0x7c2 if i < 16 else 0x7d2)+(i & 15)
            patch[address], patch[saved] = (candidate-16) & 255, cap
        add(f"brighten-pairs-{chunk}", 26, patch=patch)
    for kind in (25, 27):
        for value in (0, 1, 15, 16, 63, 127, 128, 255):
            add(f"save-restore-{kind}-{value}", kind,
                patch={0x57a: value & 1, **{0x7c2+i: (value+i*7) & 255 for i in range(32)}})
    for kind in (28, 29, 30, 31):
        for ctrl in (0x88, 0x8c):
            for gate in (0, 1):
                for requests in (0, 0xff):
                    add(f"fade-clear-{kind}-{ctrl}-{gate}-{requests}", kind,
                        patch={0: ctrl, 1: ctrl ^ 0xa5, 7: requests, 0x57a: gate,
                               0x6c: (ctrl+requests) & 255, 0x81: 48 if requests else 0})
    return result
