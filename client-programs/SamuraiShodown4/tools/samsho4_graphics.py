"""Decode the stage and fighter sprite strips from an executed Neo Geo match."""
from functools import lru_cache

import numpy as np
from PIL import Image


class NeoGeoGraphics:
    def __init__(self, roms):
        self.zoom_y = (roms / "000-lo.lo").read_bytes()
        program = np.fromfile(roms / "222-p1.p1", dtype="<u2")
        # The arcade mirror-match fixture loads Haohmaru's costumes at
        # 0xc1000 and 0xc1400. Zankuro's corresponding block is 0xce000.
        self.zankuro_palettes = np.concatenate((
            program[0xce000 // 2:0xce040 // 2],
            program[0xce400 // 2:0xce440 // 2],
        ))
        if any(np.unique(self.zankuro_palettes[start + 1:start + 16]).size < 4
               for start in (0, 32)):
            raise ValueError("Missing Zankuro costume palette in the arcade program")
        self.sprite_rom = []
        for chip in range(1, 9, 2):
            even = (roms / f"222-c{chip}.c{chip}").read_bytes()
            odd = (roms / f"222-c{chip+1}.c{chip+1}").read_bytes()
            interleaved = bytearray(len(even) + len(odd))
            interleaved[::2], interleaved[1::2] = even, odd
            self.sprite_rom.append(interleaved)

    @lru_cache(maxsize=8192)
    def tile(self, code):
        bank, offset = divmod(code * 128, 0x800000)
        if bank >= len(self.sprite_rom):
            return np.zeros((16, 16), dtype=np.uint8)
        raw = np.frombuffer(self.sprite_rom[bank], dtype=np.uint8, count=128, offset=offset)
        halves = raw.reshape(2, 16, 4)[::-1][:, :, [0, 2, 1, 3]]
        bits = (halves[:, :, None, :] >> np.arange(8, dtype=np.uint8)[None, None, :, None]) & 1
        return (bits @ np.array([1, 2, 4, 8], dtype=np.uint8)).transpose(1, 0, 2).reshape(16, 16)

    def native_height(self, zoom, rows):
        # SCB height limits output scanlines. At reduced zoom those lines can
        # reference more source rows than the same SCB height at native zoom.
        if rows >= 16:
            return 256
        start = (zoom & 255) * 256
        return max(self.zoom_y[start:start + rows * 16]) + 1

    def render(self, path, fighter=False, alternate=False, side=1, overscan=False,
               extra_palettes=False, native_chains=(), transparent=False, strip_range=None,
               include_palettes=None):
        raw = np.fromfile(path, dtype="<u2") if not isinstance(path, np.ndarray) else path
        palette = raw[:4096]
        sprites = raw[4096:].reshape(382, 67)
        colors = np.stack((
            ((palette >> 7) & 30) | ((palette >> 14) & 1),
            ((palette >> 3) & 30) | ((palette >> 13) & 1),
            ((palette << 1) & 30) | ((palette >> 12) & 1),
        ), axis=-1) * 255 // 31
        left, top, width, height = (-96, -160, 512, 512) if overscan else (0, 0, 320, 224)
        canvas = np.zeros((height, width, 4), dtype=np.uint8)
        source_bank = 0x80 if side == 1 else 0xa0
        palette_count = 8 if extra_palettes else 4
        palette_mask = 5 if extra_palettes else 1
        first_strip = 111 if extra_palettes else 117
        if not fighter and not transparent:
            canvas[:, :, :3] = colors[-1]
            canvas[:, :, 3] = 255
        x = y = rows = zx = zy = 0
        native_roots = {first: (dx, dy, lines) for first, _, dx, dy, lines in native_chains}
        if native_chains:
            indices = (i for first, stop, _, _, _ in native_chains for i in range(first, stop))
        elif strip_range is not None:
            indices = range(*strip_range)
        else:
            indices = range(len(sprites) if fighter or include_palettes is not None else 111)
        for i in indices:
            sprite = sprites[i]
            zoom, vertical, horizontal = map(int, sprite[:3])
            if vertical & 64:
                x = (x + zx + 1) & 511
            else:
                x, y = horizontal >> 7, (512 - (vertical >> 7)) & 511
                rows, zy = vertical & 63, zoom & 255
            zx = (zoom >> 8) & 15
            if native_chains:
                zx, zy = 15, 255
                if i in native_roots:
                    x, y, native_lines = native_roots[i]
                    y += 16
            if not rows or vertical == 0x5555 or (fighter and not native_chains and i < first_strip):
                continue
            if fighter:
                sprite_banks = sprite[4::2] >> 8
                if not np.any((sprite_banks >= source_bank) & (sprite_banks < source_bank + palette_count)):
                    continue
            # Horizontal sampling masks are the Neo Geo LSPC zoom patterns.
            mask = (0x0080, 0x0880, 0x0888, 0x2888, 0x288a, 0x2a8a, 0x2aaa, 0xaaaa,
                    0xaaea, 0xbaea, 0xbaeb, 0xbbeb, 0xbbef, 0xfbef, 0xfbff, 0xffff)[zx]
            samples = [col for col in range(16) if mask & (0x8000 >> col)]
            screen_x = ((x + np.arange(len(samples)) - left) & 511) + left
            output_rows = np.arange(height)
            lines = (output_rows + top + 16 - y) & 511
            if native_chains or rows < 32:
                valid = lines < (native_lines if native_chains else rows * 16)
                output_rows, lines = output_rows[valid], lines[valid]
            invert = lines >= 256
            zoom_lines = (lines & 255) ^ np.where(invert, 255, 0)
            if rows > 32:
                period = 2 * (zy + 1)
                zoom_lines %= period
                reflected = zoom_lines > zy
                zoom_lines = np.where(reflected, period - 1 - zoom_lines, zoom_lines)
                invert ^= reflected
            source = np.frombuffer(self.zoom_y, dtype=np.uint8)[zy * 256 + zoom_lines]
            tile_rows = (source >> 4) ^ np.where(invert, 31, 0)
            pixel_rows = (source & 15) ^ np.where(invert, 15, 0)
            code = sprite[3 + tile_rows * 2].astype(np.int32)
            attr = sprite[4 + tile_rows * 2].astype(np.int32)
            bank = attr >> 8
            if fighter:
                valid = (bank >= source_bank) & (bank < source_bank + palette_count)
                output_rows, pixel_rows = output_rows[valid], pixel_rows[valid]
                code, attr = code[valid], attr[valid]
                bank = (0xa0 if alternate else 0x80) + (bank[valid] & palette_mask)
            elif include_palettes is not None:
                valid = np.isin(bank, tuple(include_palettes))
                output_rows, pixel_rows = output_rows[valid], pixel_rows[valid]
                code, attr, bank = code[valid], attr[valid], bank[valid]
            code |= (attr & 0xf0) << 12
            pixel_rows ^= np.where(attr & 2, 15, 0)
            for tile_code in np.unique(code):
                valid = code == tile_code
                columns = np.where((attr[valid] & 1)[:, None], 15 - np.array(samples), samples)
                pixels = self.tile(int(tile_code))[pixel_rows[valid, None], columns]
                visible = (pixels != 0) & (screen_x < left + width)
                row_index, column_index = np.nonzero(visible)
                target_y = output_rows[valid][row_index]
                target_x = screen_x[column_index] - left
                color = bank[valid][row_index] * 16 + pixels[visible]
                canvas[target_y, target_x, :3] = colors[color]
                canvas[target_y, target_x, 3] = 255
        return Image.fromarray(canvas)
