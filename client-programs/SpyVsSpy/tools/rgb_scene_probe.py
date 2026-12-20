"""Prepare isolated AVR row replays from ROM scenes, with explicit host geometry.

This is a compositor cost floor, not an on-device scene generator or renderer.
The oracle selects pixels in forward OAM order; probes paint reverse OAM order.
"""
from check_fat import write_memory
from check_rgb_blit import expected_row
from check_sparse import scenes, reference_line
from nes_colors import NES_REFERENCE_RGB
from rom import chr_pixels
from title_assets import dac


LINES = tuple(range(16, 112)) + tuple(range(120, 216))


def prepare(rom, reference):
    frames, bindings = scenes(rom, reference)
    tiles = chr_pixels(rom.chr)
    output = []
    for name, cpu, ppu in frames:
        if cpu[1] & 0xe0:
            continue  # Same emphasis boundary as the current production path.
        rgb = lambda code: dac(NES_REFERENCE_RGB[code & (48 if cpu[1] & 1 else 63)])
        background_cpu = bytes((cpu[0], cpu[1] & ~16)) + cpu[2:]
        bg_lines = [reference_line(tiles, background_cpu, ppu, y) for y in LINES]
        background = bytearray(c for line in bg_lines for c in map(rgb, line[3][16:240]))
        expected = bytes(c for y in LINES for c in map(rgb, reference_line(tiles, cpu, ppu, y)[3][16:240]))
        canvas = bytearray(background)
        commands = []
        touched = set()
        height = 16 if cpu[0] & 32 else 8
        oam = [cpu[0x200+i:0x204+i] for i in range(0, 256, 4)]
        admitted = {y: [i for i, s in enumerate(oam) if s[0] < y <= s[0]+height][:8] for y in LINES}
        if cpu[1] & 16:
            for index in range(63, -1, -1):
                top, tile, attr, left = oam[index]
                for screen_y, y in enumerate(LINES):
                    if index not in admitted[y]:
                        continue
                    sy = y-top-1
                    if attr & 128:
                        sy = height-1-sy
                    source_tile = ((tile & 1)*256+(tile & 254)+sy//8 if height == 16
                                   else ((cpu[0] >> 3) & 1)*256+tile)
                    offset = source_tile*16+sy % 8
                    p0, p1 = rom.chr[offset], rom.chr[offset+8]
                    mask = sum(128 >> i for i in range(8) if 16 <= left+i < 240)
                    opaque = sum(128 >> i for i in range(8)
                                 if tiles[source_tile][sy % 8*8+(7-i if attr & 64 else i)])
                    if not mask & opaque:
                        continue
                    n = 8-((left-16) & 7)
                    original_bg = bytes(rgb(bg_lines[screen_y][3][left+i]) if 16 <= left+i < 240 else 0
                                        for i in range(8))
                    opacity = sum(128 >> i for i in range(8)
                                  if 16 <= left+i < 240 and bg_lines[screen_y][0][left+i] & 64)
                    colors = bytes(rgb(ppu[0x3f11+(attr & 3)*4+i]) for i in range(3))
                    record = bytes((p0, p1, mask, opacity, (1 if attr & 64 else 0) |
                                    (2 if attr & 32 else 0), n, 0, 8-n)) + colors + b'\0' + original_bg
                    initial = bytearray((i*13+index*7+y) & 255 for i in range(128))
                    patches = []
                    for i in range(8):
                        if not mask & (128 >> i):
                            continue
                        pixel = screen_y*224+left+i-16
                        dest = 8-n+i if i < n else 64+i-n
                        initial[dest] = canvas[pixel]
                        patches.append((pixel, dest))
                        if opaque & (128 >> i):
                            touched.add((screen_y//8, (left+i-16)//8))
                    rendered = expected_row(record, initial)
                    for pixel, dest in patches:
                        canvas[pixel] = rendered[dest]
                    commands.append((record, bytes(initial), patches))
        assert canvas == expected, (name, 'host reverse composition disagrees with forward source oracle')
        output.append(dict(name=name, background=background, expected=expected,
                           commands=commands, touched_tiles=len(touched)))
    return output, bindings


def replay(emu, sy, stop, probes, background_call_clocks):
    results = []
    low = sy['spy_rgb_blit_behind_row']//2
    high = sy['spy_rgb_expand_tile']//2
    for probe in probes:
        native = bytearray(probe['background'])
        clocks = 0
        commands = probe['commands']
        for start in range(0, len(commands), 24):
            batch = commands[start:start+24]
            initial = b''.join(c[1] for c in batch)
            write_memory(emu, 'SRAM', 0x100, initial)
            write_memory(emu, 'SRAM', sy['rgb_records'] & 65535, b''.join(c[0] for c in batch))
            write_memory(emu, 'SRAM', sy['rgb_count'] & 65535, bytes((len(batch), 0)))
            emu.command('PROFILE CLEAR')
            emu.command('PROFILE ON')
            stop('rgb_done')
            emu.command('PROFILE OFF')
            actual = emu.memory('SRAM', 0x100, len(initial))
            for i, (record, before, patches) in enumerate(batch):
                got = actual[i*128:(i+1)*128]
                assert got == expected_row(record, before), (probe['name'], start+i, 'native row')
                for pixel, dest in patches:
                    # Each row's input must equal the previously replayed native
                    # result, including overlapping sprites from earlier batches.
                    assert native[pixel] == before[dest], 'replay dependency'
                    native[pixel] = got[dest]
            for pc in range(low, high, 64):
                clocks += sum(s['cycles'] for s in emu.command(f'READ_PROFILE {pc} {min(64, high-pc)}')['samples'])
            clocks += 4*len(batch)  # CALL opcodes live in the fixture, outside primitive ranges.
            stop('rgb_ready')
        assert native == probe['expected'], (probe['name'], 'full original-ROM pixels')
        background = background_call_clocks * probe['touched_tiles']
        results.append(dict(name=probe['name'], pixels=len(native), row_calls=len(commands),
            sprite_tiles=probe['touched_tiles'], native_row_call_clocks=clocks,
            packed_bg_expansion_call_clocks=background,
            isolated_compositor_cost_floor=clocks+background,
            host_geometry=True, host_original_bg_row_preparation=True,
            excludes_state_spi_geometry_allocation_map_raster=True))
        print('PASS RGB scene', probe['name'], 'rows', len(commands), 'tiles', probe['touched_tiles'],
              'isolated cost floor', clocks+background, flush=True)
    return results
