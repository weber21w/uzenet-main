"""Read the supplied raw PS1 disc and the formats documented in UMK3's source.

All offsets in character heaps are relative; palettes point into MK3.EXE.
See MKSONY.C (decompression), MKANI.C (pieces), and MKGUYS.C (animations).
"""
from pathlib import Path
import struct


class Disc:
    def __init__(self, path):
        self.path = Path(path)
        self.file = self.path.open('rb')
        pvd = self.read(16, 2048)
        if pvd[:7] != b'\x01CD001\x01':
            raise ValueError('Expected a MODE2/2352 ISO9660 PS1 data track')
        self.volume = pvd[40:72].decode('ascii').strip()
        self.files = {}
        self._directory(*self._extent(pvd[156:190]), '')

    @staticmethod
    def _extent(record):
        return struct.unpack_from('<I', record, 2)[0], struct.unpack_from('<I', record, 10)[0]

    def read(self, extent, size):
        if extent < 0 or size < 0 or (extent + (size + 2047)//2048)*2352 > self.path.stat().st_size:
            raise ValueError('File lies outside data track (possibly a CD audio extent)')
        result = bytearray()
        for sector in range((size + 2047)//2048):
            self.file.seek((extent + sector)*2352 + 24)
            result.extend(self.file.read(2048))
        return bytes(result[:size])

    def _directory(self, extent, size, prefix):
        data = self.read(extent, size)
        pos = 0
        while pos < len(data):
            length = data[pos]
            if not length:
                pos = (pos//2048 + 1)*2048
                continue
            record = data[pos:pos+length]
            pos += length
            name = record[33:33+record[32]].decode('ascii').split(';')[0]
            if name in ('\0', '\1'):
                continue
            address = self._extent(record)
            if record[25] & 2:
                self._directory(*address, prefix+name+'/')
            else:
                self.files[prefix+name] = address

    def get(self, name):
        return self.read(*self.files[name])


def decompress(data, offset, limit=65536):
    header, = struct.unpack_from('<I', data, offset)
    size, kind = header & 0xffffff, (header >> 24) & 63
    if size < 4 or offset+size > len(data):
        raise ValueError('Invalid image extent')
    src = data[offset+4:offset+size]
    out = bytearray()
    if kind == 0:
        out.extend(src)
    elif kind == 1:
        if len(src) % 2:
            raise ValueError('Unaligned Sony RLE stream')
        for value, in struct.iter_unpack('<H', src):
            if value & 0x8000:
                count = value & 511
                if not count or count & 1:
                    raise ValueError('Invalid Sony RLE run')
                out.extend(bytes([(value >> 9) & 63])*count)
            else:
                out.extend(struct.pack('<H', value))
            if len(out) > limit:
                raise ValueError('Image expansion overflow')
    elif kind in (2, 3):
        if kind == 3:
            if len(src) % 3:
                raise ValueError('Unaligned six-bit stream')
            values = []
            for a, b, c in zip(src[::3], src[1::3], src[2::3]):
                values.extend((a >> 2, ((a << 4) | (b >> 4)) & 63,
                               ((b << 2) | (c >> 6)) & 63, c & 63))
            padding = header >> 30
            src = values[:len(values)-padding] if padding else values
        pos = 0
        while pos < len(src):
            code = src[pos]
            pos += 1
            repeat = code < 32 if kind == 3 else code >= 128
            count = code+1 if kind == 3 and repeat else code-31 if kind == 3 else 257-code if repeat else code+1
            needed = 1 if repeat else count
            if pos+needed > len(src):
                raise ValueError('Truncated RLE packet')
            out.extend(bytes([src[pos]])*count if repeat else bytes(src[pos:pos+count]))
            pos += needed
            if len(out) > limit:
                raise ValueError('Image expansion overflow')
    else:
        raise ValueError(f'Unknown compression {kind}')
    if len(out) > limit:
        raise ValueError('Image expansion overflow')
    return bytes(out)


class Fighter:
    def __init__(self, data, executable, palette=None):
        """palette: the executable address of the fighter's own palette, for
        a fighter whose pictures name another's (Smoke's name Sektor's)."""
        self.data = data
        self.executable = executable
        self.load_address, = struct.unpack_from('<I', executable, 0x18)
        first = self.animation(0)[0]
        image = self.u32(first)
        self.picture_palette = self.u32(image+12)
        palette = (palette or self.picture_palette)-self.load_address+2048
        count = struct.unpack_from('<I', executable, palette)[0]
        if not 16 <= count <= 256:  # Stryker's palette lists 63 colors
            raise ValueError('Invalid fighter palette')
        self.palette = struct.unpack_from(f'<{count}H', executable, palette+4)
        first_piece = self.pieces(first)[0]
        self.ground = first_piece[1]-first_piece[3]

    def u32(self, offset):
        return struct.unpack_from('<I', self.data, offset)[0]

    def animation(self, number, part=0, channel='actor'):
        """Read one script part; slave animation never becomes a fighter pose."""
        pos = self.u32(number*4)
        frames = []
        visited = set()
        current_part = 0
        actor = None
        slave_pending = False
        for _ in range(512):
            if pos in visited:
                break
            visited.add(pos)
            value = self.u32(pos)
            pos += 4
            if value == 0:
                if current_part == part:
                    break
                current_part += 1
                continue
            if value == 1:
                pos = self.u32(pos)
            elif value in (2, 9, 5, 13):
                continue
            elif value in (3, 6, 7, 15):
                pos += 4
            elif value in (4, 10):
                pos += 4
            elif value == 11:
                slave = self.u32(pos)
                pos += 4
                if channel == 'slave' and current_part == part:
                    frames.append(slave)
            elif value in (12, 14):
                # do_next_a9_frame(slave) consumes the next image from this
                # same script. ANI_SLANI_SLEEP also sleeps with the actor held.
                slave_pending = value
            elif value <= 15:
                raise ValueError(f'Unsupported animation command {value} in {number}')
            else:
                if slave_pending:
                    if current_part == part:
                        if channel == 'slave':
                            frames.append(value)
                        elif slave_pending == 14 and actor is not None:
                            frames.append(actor)
                    slave_pending = False
                else:
                    actor = value
                    if channel == 'actor' and current_part == part:
                        frames.append(value)
        if not frames:
            raise ValueError(f'Empty animation {number}')
        return frames

    def pieces(self, frame):
        if isinstance(frame, tuple):
            # A body picture with a slave object matched to the same root.
            return [p for part in frame for p in self.pieces(part)]
        result = []
        for n in range(16):
            descriptor = self.u32(frame+n*4)
            if not descriptor:
                return result
            image, width, height, x, y = struct.unpack_from('<IHHhh', self.data, descriptor)
            if not 0 < width <= 256 or not 0 < height <= 256:
                raise ValueError('Invalid image dimensions')
            pixels = decompress(self.data, image)
            stride = (width+3) & ~3
            if len(pixels) != stride*height:
                raise ValueError(f'Image size mismatch: {len(pixels)} != {stride}*{height}')
            result.append((width, height, x, y, pixels, stride))
        raise ValueError('Unterminated multipart frame')

    def frame_palette(self, frame, fallback=None):
        if self.u32(self.u32(frame)+12) == getattr(self, "picture_palette", None):
            return self.palette
        address = self.u32(self.u32(frame)+12)-self.load_address+2048
        if 0 <= address <= len(self.executable)-516:
            count = struct.unpack_from('<I', self.executable, address)[0]
            if 1 <= count <= 256:
                return struct.unpack_from(f'<{count}H', self.executable, address+4)
        return self.palette if fallback is None else fallback

    def image(self, frame, palette=None):
        from PIL import Image
        if isinstance(frame, tuple):
            canvas = self.image(frame[0], palette)
            for part in frame[1:]:
                canvas.alpha_composite(self.image(part, self.frame_palette(part)))
            return canvas
        canvas = Image.new('RGBA', (512, 512))
        for width, height, x, y, pixels, stride in self.pieces(frame):
            indexed = Image.frombytes('P', (stride, height), pixels).crop((0, 0, width, height))
            colors = []
            for c in self.palette if palette is None else palette:
                colors.extend(((c & 31)*255//31, ((c >> 5) & 31)*255//31, ((c >> 10) & 31)*255//31))
            indexed.putpalette(colors+[0]*(768-len(colors)))
            indexed.info['transparency'] = 0
            canvas.alpha_composite(indexed.convert('RGBA'), (256-x, 256-y))
        return canvas
