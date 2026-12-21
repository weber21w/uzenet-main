"""Compare a live course's composites and raster to independent native artwork."""
import json
from pathlib import Path
from PIL import Image
import marble_online_picture_v1 as picture
from marble_effects_hud_v1 import overlay
import raster_compare_mode3_160_v1 as raster160
import raster_compare_mode3_140_v1 as raster140

ROOT = Path(__file__).resolve().parents[1]


class Picture:
    def __init__(self, console, project, game, course, height, players, lib):
        self.c, self.height, self.players, self.lib = console, height, players, lib
        self.raster = {140: raster140, 160: raster160}[height]
        self.slots = game['courses'][course]['ram_tile_slots']
        blob = (ROOT / game['rom']).read_bytes()
        base = 561152 + course * 61952
        self.flash = blob[base + 512:base + 61952]
        assets = project / f'assets/course-{course}'
        self.lookup = (assets / 'direct_pair_colors.bin').read_bytes()
        self.cut = json.loads((assets / 'manifest.json').read_text())['bank_cut']
        self.palette = picture.embedded_palette(course)

    def pixels(self, state, mem):
        c, height = self.c, self.height
        rgb = bytearray(224 * height)
        top = state.camera + min(state.camera, (192 - height) // 2)
        fine = top & 7
        for y in range(height):
            row, line = (y + fine) // 8, (y + fine) & 7
            bank = c.sym['direct_background_upper' if top // 8 + row < self.cut else 'direct_background_lower']
            for x in range(28):
                tile = mem[c.sym['vram'] + row * 28 + x]
                if tile < self.slots:
                    at = c.sym['ram_tiles'] + tile * 32 + line * 4
                    raw = bytes(v for code in mem[at:at + 4]
                                for v in mem[c.sym['direct_pair_lut'] + code:c.sym['direct_pair_lut'] + code + 2])
                else:
                    at = bank + (tile - self.slots) * 32 + line * 4
                    raw = bytes(self.lookup[code + k] for code in self.flash[at:at + 4] for k in (0, 1))
                rgb[y * 224 + x * 8:y * 224 + x * 8 + 8] = raw
        image = picture.background(state).crop((0, top, 224, top + height))
        expected = bytearray(round(r * 7 / 255) | (round(g * 7 / 255) << 3) |
                             (round(b * 3 / 255) << 6) for r, g, b in image.getdata())
        for (x, y), index in picture.practice_pixels(state, top, 0, True, self.lib).items():
            if y < height:
                expected[y * 224 + x] = self.palette[index]
        assert rgb == expected, ('composite pixels', state.course, state.frame,
                                 sum(a != b for a, b in zip(rgb, expected)))
        display = bytearray(overlay(bytes(rgb), state))
        if self.players == 1:
            for y in range(7):
                display[y * 224 + 200:y * 224 + 216] = bytes(16)
        return bytes(display)

    def screenshot(self, path, display):
        self.c.cmd('SCREENSHOT ' + str(path))
        ref = Image.frombytes('RGB', (224, self.height), bytes(z for v in display
            for z in ((v & 7) * 255 // 7, ((v >> 3) & 7) * 255 // 7, ((v >> 6) & 3) * 255 // 3)))
        actual = Image.open(path).convert('RGB')
        errors, fit = self.raster.compare(actual, ref)
        if errors:
            ref.save(path.with_name(path.stem + '-expected.png'))
        assert not errors, ('actual raster', str(path), errors)
        self.raster.crop(actual, fit).save(path.with_suffix('.png'))
