#!/usr/bin/env python3
"""Verify alias-free native BG palette, pixels and opacity; no live-frame claim."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

from check_fat import build, write_memory
from emulator import Emulator
from generate_rgb_background import generate
from nes_colors import NES_REFERENCE_RGB
from rom import ROOT, Rom, chr_pixels, source_rom, write_if_changed
from title_assets import dac


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def colors(nes, mask):
    rgb = lambda c: dac(NES_REFERENCE_RGB[c & (48 if mask & 1 else 63)])
    return tuple((rgb(nes[0]), *(rgb(v) for v in nes[p*4+1:p*4+4])) for p in range(4))


def palette_bytes(nes, mask):
    groups = colors(nes, mask)
    return bytes(c for group in groups for right in range(4) for left in range(4)
                 for c in (group[left], group[right]))


class Background:
    def __init__(self, emu, symbols):
        self.emu, self.sy = emu, symbols

    def stop(self, name):
        self.emu.command(f'RUN_TO {self.sy[name]//2}')
        self.emu.wait()
        state = self.emu.command('READ_REGS')
        assert state['pc'] & 32767 == self.sy[name]//2, (name,state)
        return state

    def memory(self, address, count, value=None):
        out = bytearray()
        while count:
            size = min(count, 4096-(address & 4095))
            if value is None:
                out.extend(self.emu.memory('SRAM',address & 4095,size))
            else:
                write_memory(self.emu,'SRAM',address & 4095,value[:size])
                value = value[size:]
            address += size
            count -= size
        return bytes(out)

    def put(self, name, value):
        self.memory(self.sy[name] & 65535,len(value),value)

    def palette(self, nes, mask):
        self.put('bg_palette_input',nes)
        self.put('bg_operation',b'\0')
        self.put('bg_mask',bytes((mask,)))
        before = self.stop('spy_rgb_make_bg_palette')
        after = self.stop('bg_palette_done')
        assert all(before['regs'][i] == after['regs'][i] for i in (*range(2,18),28,29)), 'palette ABI'
        assert after['regs'][1] == 0
        assert self.memory(0xd80,128) == palette_bytes(nes,mask), 'native BG palette'
        self.stop('bg_done'); self.stop('bg_ready')
        return after['cycle']-before['cycle']+4

    def sprite_palette(self, nes, mask):
        previous = self.memory(0xd80,128)
        self.put('bg_palette_input',nes)
        self.put('bg_operation',b'\7')
        self.put('bg_mask',bytes((mask,)))
        before = self.stop('spy_rgb_make_sprite_palette')
        after = self.stop('bg_sprite_palette_done')
        assert all(before['regs'][i] == after['regs'][i] for i in (*range(2,18),28,29)), 'sprite palette ABI'
        assert after['regs'][1] == 0
        result = self.memory(self.sy['bg_sprite_colors'] & 65535,12)
        assert result == bytes(c for group in colors(nes,mask) for c in group[1:])
        assert self.memory(0xd80,128) == previous, 'sprite palette changed BG pairs'
        self.stop('bg_done'); self.stop('bg_ready')
        return result,after['cycle']-before['cycle']+4

    def batch(self, records, operation, mask=None, sample=False, profile=False):
        assert 0 < len(records) <= (12 if operation in (4,6) else 48)
        raw = b''.join(records)
        initial = bytes((i*37+19) & 255 for i in range(3072))
        opacity = bytes((i*13+3) & 255 for i in range(384))
        self.memory(0x100,len(initial),initial)
        self.put('bg_opacity',opacity)
        self.put('bg_records',raw)
        self.put('bg_operation',bytes((operation,len(records))))
        if mask is not None:
            self.put('bg_mask',bytes((mask,)))
        untouched = self.memory(0xd00,128)
        entry, leave = {1:('spy_rgb_expand_bg_tile','bg_fast_done'),
                        2:('spy_rgb_expand_bg_tile_masked','bg_masked_done'),
                        3:('spy_rgb_expand_bg_row','bg_row_done'),
                        5:('spy_rgb_fetch_sprite_row','bg_fetch_done')}.get(operation,(None,None))
        timing = None
        if profile:
            assert operation in (1,5) and not sample
            self.emu.command('PROFILE CLEAR'); self.emu.command('PROFILE ON')
        if sample:
            assert len(records) == 1
            before = self.stop(entry)
            after = self.stop(leave)
            saved = [i for i in (*range(2,18),28,29) if operation != 5 or i not in (14,16)]
            assert all(before['regs'][i] == after['regs'][i] for i in saved), 'BG ABI'
            assert after['regs'][1] == 0
            timing = after['cycle']-before['cycle']+4
        self.stop('bg_done')
        if profile:
            self.emu.command('PROFILE OFF')
            low = self.sy[entry]//2
            high = self.sy['spy_rgb_expand_bg_row' if operation == 1 else 'spy_rgb_make_sprite_palette']//2
            timing = 4*len(records)
            for pc in range(low,high,64):
                timing += sum(s['cycles'] for s in self.emu.command(f'READ_PROFILE {pc} {min(64,high-pc)}')['samples'])
        result = self.memory(0x100,3072)
        masks = self.memory(self.sy['bg_opacity'] & 65535,384)
        assert self.memory(0xd00,128) == untouched, 'BG output overrun'
        assert self.memory(self.sy['bg_records'] & 65535,len(raw)) == raw, 'BG source overwritten'
        self.stop('bg_ready')
        return result, masks, initial, opacity, timing


def test_batch(bg, records, operation, nes, mask, tiles, sample=False,profile=False):
    actual, opacity, initial, initial_opacity, timing = bg.batch(records,operation,sample=sample,profile=profile)
    expected = bytearray(initial)
    masks = bytearray(initial_opacity)
    rgb = colors(nes,mask)
    for i, record in enumerate(records):
        tile = int.from_bytes(record[:2],'little')
        palette, row = record[2:]
        source = tiles[tile]
        if operation == 5:
            values = source[row*8:row*8+8]
            if palette & 1:
                values = values[::-1]
            expected[i*64:i*64+2] = bytes(sum(((v >> plane) & 1) << (7-x) for x,v in enumerate(values)) for plane in (0,1))
            continue
        pixels = source[row*8:row*8+8] if operation == 3 else source
        expected[i*64:i*64+len(pixels)] = bytes(rgb[palette][p] for p in pixels)
        if operation in (2,3):
            source_rows = (pixels,) if operation == 3 else tuple(source[j:j+8] for j in range(0,64,8))
            for y, values in enumerate(source_rows):
                masks[i*8+y] = sum(128 >> x for x,v in enumerate(values) if v)
    assert actual == expected, ('BG pixels/ownership',operation,records[:2])
    assert opacity == masks, ('BG opacity/ownership',operation,records[:2])
    return actual,opacity,timing


def scene_records(cpu, ppu, tiles):
    from rgb_scene_probe import LINES
    blank = next(i for i,p in enumerate(tiles) if not any(p))
    records = []
    for output_y in range(24):
        source_y = LINES[output_y*8]//8
        for x in range(28):
            source_x = x+2
            base = 0x2000+(cpu[0] & 1)*1024
            attr = ppu[base+960+(source_y//4)*8+source_x//4]
            pal = (attr >> ((source_y//2 % 2)*4+(source_x//2 % 2)*2)) & 3
            tile = ((cpu[0] >> 4) & 1)*256+ppu[base+source_y*32+source_x]
            if not cpu[1] & 8:
                tile,pal = blank,0
            records.append(tile.to_bytes(2,'little')+bytes((pal,0)))
    return records


def sprite_records(cpu, tiles, metadata=False):
    from rgb_scene_probe import LINES
    oam = [cpu[i:i+4] for i in range(0x200,0x300,4)]
    height = 16 if cpu[0] & 32 else 8
    admitted = {y:[i for i,s in enumerate(oam) if s[0] < y <= s[0]+height][:8] for y in LINES}
    records = []
    for index in range(63,-1,-1):
        top,tile,attr,left = oam[index]
        for y in LINES:
            if not cpu[1] & 16 or index not in admitted[y]:
                continue
            sy = y-top-1
            if attr & 128:
                sy = height-1-sy
            source_tile = ((tile & 1)*256+(tile & 254)+sy//8 if height == 16 else
                           ((cpu[0] >> 3) & 1)*256+tile)
            row = tiles[source_tile][sy % 8*8:sy % 8*8+8]
            if attr & 64:
                row = row[::-1]
            if any(v and 16 <= left+x < 240 for x,v in enumerate(row)):
                record = source_tile.to_bytes(2,'little')+bytes((bool(attr & 64),sy % 8))
                records.append(record+bytes((attr,index)) if metadata else record)
    return records


def scene_background(bg, cpu, ppu, tiles):
    from rgb_scene_probe import LINES
    from check_sparse import reference_line
    palette = ppu[0x3f00:0x3f10]
    bg.palette(palette,cpu[1])
    records = scene_records(cpu,ppu,tiles)
    native,opacity = bytearray(43008),bytearray(43008)
    for first in range(0,len(records),48):
        batch = records[first:first+48]
        pixels,masks,_ = test_batch(bg,batch,2,palette,cpu[1],tiles)
        for i in range(len(batch)):
            tile_y,tile_x = divmod(first+i,28)
            for row in range(8):
                at = (tile_y*8+row)*224+tile_x*8
                native[at:at+8] = pixels[i*64+row*8:i*64+row*8+8]
                opacity[at:at+8] = bytes(bool(masks[i*8+row] & (128 >> x)) for x in range(8))
    bg_cpu = bytes((cpu[0],cpu[1] & ~16))+cpu[2:]
    oracle = [reference_line(tiles,bg_cpu,ppu,y) for y in LINES]
    rgb = lambda code: dac(NES_REFERENCE_RGB[code & (48 if cpu[1] & 1 else 63)])
    expected = bytes(rgb(c) for row in oracle for c in row[3][16:240])
    expected_opacity = bytes(bool(v & 64) for row in oracle for v in row[0][16:240])
    assert native == expected, 'native full BG vs source oracle'
    assert opacity == expected_opacity, 'native full BG opacity vs source oracle'
    return native,opacity


def main(a):
    assets = generate()
    rom = Rom.read(source_rom()); tiles = chr_pixels(rom.chr)
    sources = ('src/rgb_background.S','tests/rgb_background_fixture.S',
               'tools/check_rgb_background.py','tools/generate_rgb_background.py',
               'tools/check_fat.py','tools/emulator.py','tools/check_sparse.py',
               'tools/rgb_scene_probe.py','tools/check_rgb_blit.py',
               'tools/audit_rgb_tile_demand.py','tools/nes_colors.py','tools/title_assets.py',
               'data/rgb-background/manifest.json','data/ram13/chr-packed2.bin')
    hashes = {p:digest(ROOT/p) for p in sources}
    elf,sy = build(a,'rgb-background',sources[:2],('-Wl,-Tdata=0x800e00',))
    assert sy['spy_rgb_bg_pairs'] == 0xd80 and sy['_end'] & 65535 < 0x10e0
    peak_dir = ROOT/'data/rgb/peak'
    peak = json.loads((peak_dir/'report.json').read_text())
    assert peak['passed'] and peak['rom_sha256'] == rom.digest
    for p,h in peak['outputs'].items():
        assert digest(peak_dir/p) == h
    nes = (peak_dir/'peak.ppu').read_bytes()[0x3f00:0x3f10]
    tile_cases,row_cases,palette_cases,sprite_palette_cases,fetch_cases = 0,0,0,0,0
    timing = {}
    native_scenes = {}
    with Emulator(a.emulator,elf.with_suffix('.uze'),elf.parent/'emulator') as emu:
        bg = Background(emu,sy); bg.stop('bg_ready')
        guard_start = sy['_end'] & 65535
        guard = bytes((0xa7,))*(0x10e0-guard_start)
        bg.memory(guard_start,len(guard),guard)
        for mask in (0,1):
            cases = []
            for slot in range(16):
                for code in range(64):
                    palette = bytearray(nes);palette[slot] = code
                    cases.append(bytes(palette))
            for first in range(0,len(cases),12):
                batch = cases[first:first+12]
                actual,opacity,initial,initial_opacity,_ = bg.batch(batch,4,mask=mask)
                expected = b''.join(palette_bytes(p,mask) for p in batch)
                assert actual == expected+initial[len(expected):], ('palette batch',mask,first)
                assert opacity == initial_opacity
                palette_cases += len(batch)
                sprite_actual,unused,initial,unused_initial,_ = bg.batch(batch,6,mask=mask)
                expected = bytes(c for p in batch for group in colors(p,mask) for c in group[1:])
                assert sprite_actual == expected+initial[len(expected):], ('sprite palette batch',mask,first)
                assert unused == unused_initial
                sprite_palette_cases += len(batch)
            timing[f'palette_gray_{mask}'] = bg.palette(nes,mask)
            cases = [tile.to_bytes(2,'little')+bytes((pal,0)) for tile in range(512) for pal in range(4)]
            if a.quick:
                cases = cases[:48]
            for first in range(0,len(cases),48):
                test_batch(bg,cases[first:first+48],1,nes,mask,tiles)
                tile_cases += len(cases[first:first+48])
            masked = [tile.to_bytes(2,'little')+bytes((tile % 4,0)) for tile in range(512)]
            if a.quick:
                masked = masked[:48]
            for first in range(0,len(masked),48):
                test_batch(bg,masked[first:first+48],2,nes,mask,tiles)
                tile_cases += len(masked[first:first+48])
            for operation in (1,2,3):
                _,_,clocks = test_batch(bg,[bytes((3,0,2,7))],operation,nes,mask,tiles,sample=True)
                timing[f'operation_{operation}_gray_{mask}'] = clocks
            _,timing[f'sprite_palette_gray_{mask}'] = bg.sprite_palette(nes,mask)
            print('PASS native BG palette/tile set',mask,flush=True)
        bg.palette(nes,0)
        rows = [tile.to_bytes(2,'little')+bytes(((tile+row) % 4,row)) for tile in range(512) for row in range(8)]
        if a.quick:
            rows = rows[:48]
        for first in range(0,len(rows),48):
            test_batch(bg,rows[first:first+48],3,nes,0,tiles)
            row_cases += len(rows[first:first+48])
        fetch = [tile.to_bytes(2,'little')+bytes((flip,row)) for tile in range(512) for row in range(8) for flip in range(2)]
        if a.quick:
            fetch = fetch[:48]
        for first in range(0,len(fetch),48):
            test_batch(bg,fetch[first:first+48],5,nes,0,tiles)
            fetch_cases += len(fetch[first:first+48])
        for flip in range(2):
            _,_,timing[f'fetch_flip_{flip}'] = test_batch(bg,[bytes((3,0,flip,7))],5,nes,0,tiles,sample=True)
        from check_sparse import scenes
        frames,bindings = scenes(rom,ROOT/'data/reference')
        frames.append(('tas-peak',(peak_dir/'peak.cpu').read_bytes(),(peak_dir/'peak.ppu').read_bytes()))
        if a.quick:
            frames = frames[-1:]
        for name,cpu,ppu in frames:
            if cpu[1] & 0xe0:
                continue
            pixels,opacity = scene_background(bg,cpu,ppu,tiles)
            native_scenes[name] = dict(pixels=len(pixels),rgb_sha256=sha256(pixels).hexdigest(),
                                      opacity_sha256=sha256(opacity).hexdigest())
            if name == 'tas-peak':
                write_if_changed(elf.parent/'peak-native-bg.bin',pixels)
                write_if_changed(elf.parent/'peak-native-opacity.bin',opacity)
                from audit_rgb_tile_demand import touched_cells
                cells = sorted(touched_cells(rom.chr,cpu[0],cpu[1],cpu[0x200:0x300]))
                assert len(cells) == 57
                descriptors = scene_records(cpu,ppu,tiles)
                touched = [descriptors[y*28+x] for y,x in cells]
                native_bg_clocks = 0
                for first in range(0,len(touched),48):
                    _,_,clocks = test_batch(bg,touched[first:first+48],1,ppu[0x3f00:0x3f10],cpu[1],tiles,profile=True)
                    native_bg_clocks += clocks
                request_metadata = sprite_records(cpu,tiles,metadata=True)
                requests = [r[:4] for r in request_metadata]
                plane_data = bytearray(); fetch_clocks = 0
                for first in range(0,len(requests),48):
                    group = requests[first:first+48]
                    data,_,clocks = test_batch(bg,group,5,nes,0,tiles,profile=True)
                    plane_data.extend(v for i in range(len(group)) for v in data[i*64:i*64+2])
                    fetch_clocks += clocks
                write_if_changed(elf.parent/'peak-native-sprite-requests.bin',b''.join(request_metadata))
                write_if_changed(elf.parent/'peak-native-sprite-planes.bin',plane_data)
                sprite_colors,sp_clocks = bg.sprite_palette(ppu[0x3f10:0x3f20],cpu[1])
                write_if_changed(elf.parent/'peak-native-sprite-colors.bin',sprite_colors)
                native_scenes[name].update(touched_background_copies=len(touched),
                    native_background_copy_call_clocks=native_bg_clocks,
                    sprite_fetch_calls=len(requests),native_sprite_fetch_call_clocks=fetch_clocks,
                    native_bg_palette_call_clocks=timing[f'palette_gray_{cpu[1] & 1}'],
                    native_sprite_palette_call_clocks=sp_clocks)
            print('PASS native BG scene',name,flush=True)
        assert bg.memory(guard_start,len(guard)) == guard, 'BG fixture stack guard'
    assert hashes == {p:digest(ROOT/p) for p in sources}
    report = dict(passed=True,scope=__doc__,complete_unit_corpus=not a.quick,
        rom_sha256=rom.digest,sources=hashes,assets=assets,
        palette_cases=palette_cases,sprite_palette_cases=sprite_palette_cases,
        tile_cases=tile_cases,row_cases=row_cases,sprite_fetch_cases=fetch_cases,
        native_call_clocks=timing,palette_sram_bytes=128,second_chr_atlas=False,
        scenes=native_scenes,scene_input_sha256=bindings,
        peak_capture_report_sha256=digest(peak_dir/'report.json'),
        fixture_elf_sha256=digest(elf),emulator_sha256=digest(Path(a.emulator)),
        peak_native_bg_sha256=digest(elf.parent/'peak-native-bg.bin'),
        peak_native_opacity_sha256=digest(elf.parent/'peak-native-opacity.bin'),
        peak_native_sprite_requests_sha256=digest(elf.parent/'peak-native-sprite-requests.bin'),
        peak_native_sprite_planes_sha256=digest(elf.parent/'peak-native-sprite-planes.bin'),
        peak_native_sprite_colors_sha256=digest(elf.parent/'peak-native-sprite-colors.bin'),
        sprite_request_format='u16 CHR tile, u8 H-flip, row, original attribute, original OAM index',
        host_supplies_tilemap_geometry=True,production_runtime_changed=False,
        physical_raster_qualified=False,full_frame_qualified=False)
    write_if_changed(elf.parent/'report.json',json.dumps(report,indent=2)+'\n')
    print('PASS alias-free native pixels:',palette_cases,'BG palettes,',sprite_palette_cases,
          'sprite palettes,',tile_cases,'tiles,',row_cases,'BG rows,',fetch_cases,'sprite fetches;',timing,flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--emulator',required=True)
    parser.add_argument('--packrom',required=True)
    parser.add_argument('--avr-prefix',default='avr-')
    parser.add_argument('--quick',action='store_true')
    main(parser.parse_args())
