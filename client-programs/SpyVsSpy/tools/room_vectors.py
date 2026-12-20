"""Room oracle inputs, with all expected effects obtained from original code."""
import random


def cases(rom):
    rng = random.Random(0xca96)
    result = []
    def add(name, kind, patch=None):
        before = bytearray(rng.randbytes(2048))
        before[0], before[1], before[7], before[0x81], before[0x57a] = 0x88, 0x1e, 0, 0, 0
        before[0x0d:0x13] = bytes([2, 1, 0, 1, 1, 0])
        before[0x22:0x26] = bytes([2, 1, 0, 1])
        before[0x42:0x46] = bytes([5, 3, 1, 2])
        before[0x1d] = before[0x3d] = 0x80
        before[0x2a] = before[0x4a] = before[0x5d] = before[0xbb] = 0
        before[0xbc:0xbe] = rom.prg[0x4105:0x4107]
        before[0x57b:0x57f] = bytes([1, 2, 3, 9])
        if patch:
            for address, value in patch.items(): before[address] = value
        palette = bytearray(b & 63 for b in rng.randbytes(32))
        for index in (0, 4, 8, 12): palette[index+16] = palette[index]
        video = rng.randbytes(2048)+palette+bytes([0x1e, 0, 0, 0])
        pads = bytes([len(result)*37 & 255, len(result)*73 & 255, len(result)*19 & 255])
        result.append((name, kind, bytes(before), video, pads))
    for kind in range(23): add(f"entry-{kind}", kind)
    for value in range(256):
        for floor in (0, 1, 255):
            add(f"index-{value}-{floor}", 0, {0x0d: value, 0x0e: value*73 & 255, 0x0f: floor})
        for mask in (1, 2, 4, 8):
            add(f"edge-wrap-{value}-{mask}", 1, {0x0d: value, 0x0e: value*37 & 255, 0x0f: value,
                                                        0x11: mask | (value & 0xf0)})
        ordinal = value*73 & 255
        add(f"layout-{value}", 2, {0xbc: 0, 0xbd: 6, 0x57e: ordinal, 0x600+ordinal: value})
        add(f"bit-{value}", 3, {0x10: value, 0x11: value*19 & 255, 0x12: value*29 & 255})
        for kind in (11, 12): add(f"door-{kind}-{value}", kind, {0x59f: value})
        add(f"object-position-{value}", 16, {0x57b: value})
        add(f"object-args-{value}", 17, {0x57b: value, 0xbb: value})
        add(f"stair-command-{value}", 19, {0x57b: value})
        add(f"player-flags-{value}", 10, {0x1d: value, 0x3d: value*2 & 255,
            0x2a: 13 if value & 1 else 0, 0x4a: 13 if value & 2 else 0, 0x57a: value % 3})
    for y in range(5):
        for x in range(7):
            for floor in (0, 1):
                for mask in (1, 2, 4, 5, 6, 8, 9, 10):
                    add(f"edge-grid-{x}-{y}-{floor}-{mask}", 1, {0x0d:x, 0x0e:y, 0x0f:floor, 0x11:mask})
    # The $FF direction path aliases $CB16 through real operand bytes at
    # $CAF1/$CAF2. Verify all eight nibbles that select it and upper pad bits.
    for mask in (0, 3, 7, 11, 12, 13, 14, 15):
        for upper in range(16):
            add(f"edge-alias-{mask}-{upper}", 1,
                {0x11:mask | upper*16, 0x5a5:mask*17 & 255, 0x5a6:upper*19 & 255,
                 0x5a7:upper, 0x5a8:mask*7 & 255, 0x5a9:(mask+upper)*37 & 255})
    for command in range(34):
        for viewport in (0, 255):
            for queue in (0, 48):
                add(f"object-{command}-{viewport}-{queue}", 15,
                    {0x57b: command, 0xbb: viewport, 0x81: queue, 7: 0xff if queue else 0})
    for command in range(32):
        for floor in (0, 1):
            add(f"door-command-{command}-{floor}", 18, {0x57b: command, 0x0f: floor})
    for kind in (7, 13, 14):
        for viewport in (0, 1, 255):
            add(f"clear-wait-outline-{kind}-{viewport}", kind, {0xbb:viewport, 7:0xff, 0x81:48})
    for level in range(8):
        pointer = rom.prg[0x4105+level*2:0x4107+level*2]
        for index in range(70):
            floor, cell = divmod(index, 35)
            y, x = divmod(cell, 7)
            patch = {0x5d:level, 0x0d:x, 0x0e:y, 0x0f:floor,
                     0x22:x, 0x23:y, 0x24:floor, 0x42:6-x, 0x43:4-y, 0x44:floor^1,
                     0xbc:pointer[0], 0xbd:pointer[1]}
            add(f"room-color-{level}-{index}", 8, patch)
            add(f"player-palettes-{level}-{index}", 10, patch)
            # All 560 level/room cells, alternating full viewports and testing
            # the published-attribute tail on a separate independent entry.
            patch[0xbb] = 0x20 if index & 1 else 0
            if patch[0xbb]:
                patch.update({0x42:x, 0x43:y, 0x44:floor})
            add(f"room-draw-{level}-{index}", 21, patch)
        exit_index = rom.prg[0x4ba7+level]
        floor, cell = divmod(exit_index, 35)
        y, x = divmod(cell, 7)
        for viewport in (0, 255):
            patch = {0x5d:level, 0xbc:pointer[0], 0xbd:pointer[1], 0xbb:viewport,
                     0x22:x, 0x23:y, 0x24:floor, 0x42:x, 0x43:y, 0x44:floor}
            add(f"room-publish-exit-{level}-{viewport}", 22, patch)
    for first, second in ((255,255),(0,255),(255,1)):
        add(f"no-floor-{first}-{second}", 9, {0x24:first,0x44:second})
    return result
