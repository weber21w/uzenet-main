"""Progressive absolute 8x8 2bpp tiles, one cached reply in flight."""
import struct

WIDTH, HEIGHT, TILE_COUNT = 248, 160, 620
TILES, IDLE = 0x85, 0x83
# Client palette order: black, white, grey, blue.
PALETTE = ((0, 0, 0), (255, 255, 255), (184, 184, 184), (0, 36, 85))


class Desktop:
    def __init__(self, backend):
        self.backend = backend
        self.sent = [None] * TILE_COUNT
        self.scan = 0
        self.pan = (0, 0)

    def resync(self):
        self.sent = [None] * TILE_COUNT

    def poll(self, body):
        key, x, y, buttons, px, py = struct.unpack('<BHHBBB', body)
        if x >= WIDTH or y >= HEIGHT or buttons > 3 or px > 9 or py > 5:
            raise ValueError('invalid desktop input')
        if key not in (0, 8, 9, 10, 13, 27, 127) and not 32 <= key <= 126:
            raise ValueError('invalid desktop key')
        pan = px * 8, py * 8
        if pan != self.pan:
            self.pan = pan
            self.resync()
        self.backend.input(x + pan[0], y + pan[1], buttons, key)
        return self.update()

    def update(self):
        frame = self.backend.frame()
        if frame is None:
            return IDLE, b''
        if len(frame) != 320 * 200:
            raise ValueError('invalid backend frame')
        out = bytearray(b'\0')
        count = checked = 0
        while checked < TILE_COUNT:
            tile = self.scan
            tx = (tile % 31) * 8 + self.pan[0]
            ty = (tile // 31) * 8 + self.pan[1]
            data = bytearray()
            for row in range(8):
                base = (ty + row) * 320 + tx
                for col in (0, 4):
                    p = frame[base + col:base + col + 4]
                    data.append((p[0] << 6) | (p[1] << 4) | (p[2] << 2) | p[3])
            data = bytes(data)
            if self.sent[tile] != data:
                color = data[0] & 3
                fill = data == bytes((color * 85,)) * 16
                record = struct.pack('<H', tile | (0x8000 if fill else 0)) + (bytes((color,)) if fill else data)
                if len(out) + len(record) > 72:  # 8-byte header + body <= 80
                    break
                out.extend(record)
                self.sent[tile] = data
                count += 1
            self.scan = (tile + 1) % TILE_COUNT
            checked += 1
        if not count:
            return IDLE, b''
        out[0] = count
        return TILES, bytes(out)

    def close(self):
        self.backend.close()
