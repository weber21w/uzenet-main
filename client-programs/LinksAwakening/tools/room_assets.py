"""Offline DX loader adapter. Not a Game Boy emulator or a timing model.

Adds banked asset memory and immediate DMA to the bounded routine executor.
Only CopyData is accelerated; its final registers/flags match the ROM loop.
"""
from gb_offline import GB


class AssetGB(GB):
    def __init__(self, rom):
        super().__init__(rom)
        self.vram = [bytearray(8192), bytearray(8192)]
        self.wram = [bytearray(4096) for _ in range(8)]
        self.written = [bytearray(8192), bytearray(8192)]
        self.sp = 0xCFFF
        self.dirty_tiles = set()

    def read(self, a):
        a &= 65535
        if 0xE000 <= a < 0xFE00:
            a -= 0x2000
        if 0x8000 <= a < 0xA000:
            return self.vram[self.mem[0xFF4F] & 1][a - 0x8000]
        bank = self.mem[0xFF70] & 7 or 1
        if 0xD000 <= a < 0xE000 and bank != 1:
            return self.wram[bank][a - 0xD000]
        return super().read(a)

    def write(self, a, v):
        a &= 65535
        v &= 255
        if 0xE000 <= a < 0xFE00:
            a -= 0x2000
        if 0x8000 <= a < 0xA000:
            bank = self.mem[0xFF4F] & 1
            self.vram[bank][a - 0x8000] = v
            self.written[bank][a - 0x8000] = 1
            if a < 0x9800:
                self.dirty_tiles.add((bank, (a-0x8000)//16))
            return
        bank = self.mem[0xFF70] & 7 or 1
        if 0xD000 <= a < 0xE000 and bank != 1:
            self.wram[bank][a - 0xD000] = v
            return
        if a == 0xFF55:
            src = self.mem[0xFF51] * 256 + (self.mem[0xFF52] & 0xF0)
            dst = 0x8000 + (self.mem[0xFF53] & 31) * 256 + (self.mem[0xFF54] & 0xF0)
            for i in range(((v & 127) + 1) * 16):
                self.write(dst + i, self.read(src + i))
            self.mem[a] = 255
            return
        super().write(a, v)

    def step(self):
        if self.pc == 0x2914:
            n = self.pair(0) or 65536
            src, dst = self.pair(2), self.pair(1)
            for i in range(n):
                self.write(dst + i, self.read(src + i))
            self.setpair(0, 0)
            self.setpair(1, dst + n)
            self.setpair(2, src + n)
            self.r[7], self.f = 0, 128
            self.pc = self.pop()
            self.steps += 1
        else:
            super().step()

    def call(self, address, bank=None):
        if bank is not None:
            self.bank = bank
        self.push(0xFFFF)
        self.run(address)
        if self.sp != 0xCFFF:
            raise ValueError(f'Unbalanced asset routine stack: {self.sp:04X}')


def pixels(raw):
    """GB planar bytes to color indices (0 is the hardware color-zero)."""
    return bytes(((raw[y*2] >> (7-x)) & 1) |
                 (((raw[y*2+1] >> (7-x)) & 1) << 1)
                 for y in range(8) for x in range(8))


def orient(tile, attr):
    return bytes(tile[(7-y if attr & 64 else y)*8 +
                      (7-x if attr & 32 else x)] for y in range(8) for x in range(8))


def pack2(tile):
    return bytes(sum(tile[i+j] << (6-j*2) for j in range(4)) for i in range(0, 64, 4))


def rgb555(raw):
    return [tuple(((value >> shift) & 31)*255//31 for shift in (0, 5, 10))
            for value in (raw[i] | raw[i+1] << 8 for i in range(0, len(raw), 2))]
