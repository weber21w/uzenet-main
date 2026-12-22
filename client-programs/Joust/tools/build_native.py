"""Build the native AVR presenter, with hard flash/SRAM/stack-budget checks.

Requires avr-gcc/avr-size/avr-objcopy on PATH. All generated kernel files and
objects stay in this demo; kernel/ is an independent Joust-specific fork.
"""
import argparse
import os
import re
from pathlib import Path
import shutil
import subprocess
import hashlib
import sys
from mode13_palette import rgb332_to_uzebox,EXTENDED_TO_STANDARD_TABLE,pack_extended_pair,map_ntsc_color

ROOT = Path(__file__).resolve().parents[1]

def run(args):
    result = subprocess.run([str(arg) for arg in args], cwd=ROOT, capture_output=True, text=True)
    if result.returncode:
        raise SystemExit(result.stdout + result.stderr)
    return result.stdout

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--ram-tiles', default='auto', help='Tile count (8..88), or auto to fill SRAM after the stack reserve')
    parser.add_argument('--stack-reserve', default='auto')
    parser.add_argument('--with-uzenet', type=int, choices=(0,1), default=1)
    parser.add_argument('--sample-audio',type=int,choices=(0,1),default=1,help='Two-voice SD/SPI RAM ADPCM backend; 0 omits sample support')
    parser.add_argument('--audio-pack',type=Path,default=ROOT/'default/audio-complete/JOUST.SFX')
    parser.add_argument('--uzenet-firmware',type=Path,default=ROOT/'firmware-client')
    parser.add_argument('--screen-lines', type=int, default=184)
    parser.add_argument('--max-sprites', type=int, default=38)
    parser.add_argument('--kernel', type=Path, default=ROOT / 'kernel')
    parser.add_argument('--build-dir', type=Path, default=ROOT / 'default/native')
    parser.add_argument('--toolchain', type=Path)
    parser.add_argument('--network-build',type=int,default=172,help='UzeNet development compatibility revision (v1 starts at 1; increment for published incompatible ROMs)')
    args = parser.parse_args()
    if not 1 <= args.network_build <= 0xffffffff:parser.error('network build must fit a nonzero 32-bit ID')
    args.stack_reserve=176 if args.stack_reserve=='auto' else int(args.stack_reserve)
    args.kernel = args.kernel.resolve()
    args.uzenet_firmware=args.uzenet_firmware.resolve()
    auto_tiles = args.ram_tiles == 'auto'
    try:
        args.ram_tiles = 8 if auto_tiles else int(args.ram_tiles)
    except ValueError:
        parser.error('RAM tile count must be auto or an integer between 8 and 88')
    if not 8 <= args.ram_tiles <= 88:
        parser.error('RAM tile count must be between 8 and 88')
    if not 176 <= args.stack_reserve <= 2048:
        parser.error('Stack reserve must be 176..2048 bytes; reduced reserves require full-path stack-canary verification')
    if not 184 <= args.screen_lines <= 192:
        parser.error('Screen height must be 184..192 lines (supported native profiles)')
    # A separate byte counts up to four destination blends per source cell.
    if not 1 <= args.max_sprites <= 63:
        parser.error('Source-cell command count must be 1..63')
    if args.with_uzenet and args.max_sprites < 7:
        parser.error('UzeNet needs at least seven command slots to borrow its 25-byte START buffer')
    if args.toolchain:
        os.environ['PATH'] = str(args.toolchain) + os.pathsep + os.environ['PATH']
    cc = shutil.which('avr-gcc')
    if not cc: parser.error('avr-gcc was not found; use --toolchain or add it to PATH')
    build = args.build_dir.resolve()
    shadow = build / 'kernel'
    (shadow / 'videoMode13').mkdir(parents=True, exist_ok=True)
    run([sys.executable,ROOT/'tools/emit_joust_title.py'])
    modes=re.search(r'enum \{(.*?)\}',(ROOT/'joust_frontend.h').read_text(),re.S)[1].replace(' ','').split(',')
    assert modes.index('JHIGH')==6 and modes.index('JENTRY')==9, 'Update native high-score mode IDs'
    title=(ROOT/'generated/joust_title.h').read_text()
    (shadow/'joust_title_decoder_defs.h').write_text('\n'.join(line for line in title.splitlines() if line.startswith('#define TITLE_HUFFMAN'))+'\n')

    # Reuse the validated generated pixels, omitting unused bank prefixes
    # and the HUD's placeholder tail. Frame numbering is biased by $20 in
    # the native presenter; backgrounds keep their original tile indices.
    generated = (ROOT / 'generated/joust_uzebox_asset_banks.h').read_text()
    # Scenery can gain distinct tiles when an ink previously merged with
    # black is restored. Include the complete ROM bank, including its tail.
    from joust_rom_graphics import build_scenery,_build_scenery
    _,_,scene_maps,scene_bottom,_=build_scenery()
    patch_start=96+max(*scene_maps,*scene_bottom)-23+1
    # The black HUD band covers these old score-frame pictures completely.
    used_scene=set(scene_maps+scene_bottom[:20]+scene_bottom[40:]+scene_bottom[20:22]+scene_bottom[38:40])
    _,_,_,_,_,bridge_variants,spawn_variants=_build_scenery()
    used_scene.update(v for side in bridge_variants for phase in side for v in phase)
    used_scene.update(v for _,_,variants in spawn_variants for cells in variants for v in cells)
    unused_scene=set(range(23,patch_start-96+23))-used_scene
    background_tiles = 96 + len(build_scenery()[0])
    bank_names = [('JoustUzeboxMode13Palette', 0, 15),
                  ('JoustUzeboxTileBankBg', 0, background_tiles * 32),
                  ('JoustUzeboxTileBankActors', 32 * 32, 128 * 32),
                  ('JoustUzeboxTileBankRidersEggs', 32 * 32, 91 * 32),
                  ('JoustUzeboxTileBankLargeEffects', 32 * 32, 104 * 32),
                  ('JoustUzeboxTileBankHud', 0, 50 * 32)]
    packed = ['/* Generated native subset of the validated Mode 13 banks. */',
              '#define JOUST_NATIVE_BG_REMAP_GAP 9u',
              '#define JOUST_UZEBOX_GENERATED_MODE13_COLOR_COUNT 15u',
              f'#define JOUST_BG_GREY {map_ntsc_color(9)}u',f'#define JOUST_BG_GOLD {map_ntsc_color(0x14)}u']
    score_tiles={}
    spawn_feet_tiles=[]
    empty_tiles=[]
    coverage_names=[]
    work_names=[]
    row_names=[]
    partition_names=[]
    vertical_names=[]
    for name, start, end in bank_names:
        match = re.search(r'\b' + name + r'\[\][^{]*\{(.*?)\};', generated, re.S)
        if not match: raise SystemExit(f'Missing generated bank: {name}')
        body = re.sub(r'/\*.*?\*/', '', match[1], flags=re.S)
        values = [int(v, 16) for v in re.findall(r'0x([0-9A-Fa-f]+)', body)]
        if len(values) < end: raise SystemExit(f'Generated bank is shorter than expected: {name}')
        data = values[start:end]
        if name == 'JoustUzeboxTileBankBg':
            from joust_ascii_font import glyph_rows
            from emit_uzebox_assets_from_png import FONT_5X7
            font=glyph_rows(FONT_5X7)
            white={ink for pair in data[(32+23)*32:(32+24)*32] for ink in (EXTENDED_TO_STANDARD_TABLE[pair]&15,EXTENDED_TO_STANDARD_TABLE[pair]>>4)}-{0}
            assert len(white)==1
            white=white.pop()
            for code,char in enumerate('?,.',52):
                pixels=[[0]*8 for _ in range(8)]
                for y,row in enumerate(font[char]):
                    for x,bit in enumerate(row):pixels[y][x+1]=white if bit=='1' else 0
                data[(32+code)*32:(33+code)*32]=[pack_extended_pair(row[x],row[x+1]) for row in pixels for x in range(0,8,2)]
            # Native views use ROM scenery, lava heights and live glyphs.
            # Legacy generic platforms/shakes are never emitted by this view.
            for tile in (*range(1,4),*range(5,9),*range(17,32),0x20+0x0B,0x20+0x16):
                data[tile*32:(tile+1)*32]=[0]*32
            for tile in unused_scene:
                start=(96+tile-23)*32
                data[start:start+32]=[0]*32
            # The original score plaque has flat olive ink and a gold rim.
            # Preserve the SNES-derived detail elsewhere, but restore its two
            # exposed endcaps from the unmodified 7800 scenery.
            original_score_scene=_build_scenery(False)[4]
            for col in (3,16):
                tile=96+scene_bottom[20+col]-23
                data[tile*32:(tile+1)*32]=[
                    pack_extended_pair(original_score_scene[y][col*8+x] or 0,
                                       original_score_scene[y][col*8+x+1] or 0)
                    for y in range(168,176) for x in range(0,8,2)]
            # The lava leaf treats colour-zero pairs specially. These mixed
            # base edge cells use only the established scenery inks, never
            # colour 1 (whose zero pair has a separate extended alias).
            for row in (1,2):
                for col in (3,16):
                    tile=96+scene_bottom[row*20+col]-23
                    assert all(ink in (0,2,7,9,14)
                        for pair in data[tile*32:(tile+1)*32]
                        for ink in (EXTENDED_TO_STANDARD_TABLE[pair]&15,
                                    EXTENDED_TO_STANDARD_TABLE[pair]>>4))
            # The generic platform tile is unused by native scenery. Reuse it
            # for a small ROM bird menu marker, without consuming a RAM tile.
            actor=re.search(r'\bJoustUzeboxTileBankActors\[\][^{]*\{(.*?)\};',generated,re.S)[1]
            actor=[int(v,16) for v in re.findall(r'0x([0-9A-Fa-f]+)',re.sub(r'/\*.*?\*/','',actor,flags=re.S))]
            icon=[]
            for y in range(8):
                row=[]
                for x in range(8):
                    xx,yy=x*2,y*2
                    tile=32+(yy//8)*2+xx//8
                    v=actor[tile*32+(yy&7)*4+(xx&7)//2]
                    ink=(v>>(4*(xx&1)))&15
                    row.append(0 if ink==15 else ink)
                icon.extend(pack_extended_pair(row[x],row[x+1]) for x in range(0,8,2))
            data[32:64]=icon
        if name == 'JoustUzeboxMode13Palette':
            data = [rgb332_to_uzebox(value) for value in data]
        if name != 'JoustUzeboxMode13Palette':
            unique,indices,remap=[],{},[]
            patches=[]
            def pixels(tile):
                return [n for b in tile for n in (EXTENDED_TO_STANDARD_TABLE[b]&15,EXTENDED_TO_STANDARD_TABLE[b]>>4)]
            for tile_start in range(0,len(data),32):
                tile=tuple(data[tile_start:tile_start+32])
                if name=='JoustUzeboxTileBankBg' and tile_start//32>=patch_start and tile not in indices:
                    target=pixels(tile);recipe=None
                    for base,original in enumerate(unique):
                        source=pixels(original)
                        for color in (map_ntsc_color(0x1E),map_ntsc_color(0xBC),map_ntsc_color(0x0D)):
                            if source[24:]==target[24:] and [color if v==map_ntsc_color(9) else v for v in source[:24]]==target[:24]:
                                recipe=(base|128,color,0,0);break
                        if recipe:break
                    if recipe is None:
                        gold=map_ntsc_color(0x14)
                        for base,original in enumerate(unique):
                            source=pixels(original)
                            if source[24:]==target[24:] and all(a==b or a in (0,gold) and b in (0,gold) for a,b in zip(source[:24],target[:24])):
                                recipe=(base,*[sum((target[y*8+x]==gold)<<x for x in range(8)) for y in range(3)]);break
                    if recipe is None:raise SystemExit(f'No compact background recipe for tile {tile_start//32}')
                    if recipe not in patches:patches.append(recipe)
                    remap.append(128+patches.index(recipe));continue
                if name!='JoustUzeboxTileBankBg' and tile==(255,)*32:
                    remap.append(255);continue
                if tile not in indices:
                    indices[tile]=len(unique);unique.append(tile)
                remap.append(indices[tile])
            if name=='JoustUzeboxTileBankBg':
                # Original plaque: one flat tile and two centre-divider tiles.
                # Insert at a page boundary and relocate affected tile IDs.
                base=len(unique)//8*8
                backdrop=[tuple(pack_extended_pair(
                    original_score_scene[y][col*8+x] or 0,
                    original_score_scene[y][col*8+x+1] or 0)
                    for y in range(168,176) for x in range(0,8,2))
                    for col in (4,9,10)]
                unique[base:base]=backdrop
                remap=[v+3 if base<=v<128 else v for v in remap]
                patches=[(((p[0]&128)|((p[0]&127)+3)) if (p[0]&127)>=base else p[0],*p[1:]) for p in patches]
                score_tiles['ROCK_BASE']=0x200+base*32
            if name=='JoustUzeboxTileBankRidersEggs':
                spawn_feet_tiles=remap[0x58-0x20:0x5b-0x20]
                assert len(spawn_feet_tiles)==3 and spawn_feet_tiles==list(range(spawn_feet_tiles[0],spawn_feet_tiles[0]+3))
                assert {i for i,v in enumerate(remap) if v in spawn_feet_tiles}==set(range(56,59))
            print(f'{name}: {len(remap)} source tiles, {len(unique)} unique tiles')
            if name=='JoustUzeboxTileBankBg':
                packed.append('const unsigned char JoustNativeBgPatches[][4] PROGMEM __attribute__((used,externally_visible)) = {'+','.join('{'+','.join(map(str,p))+'}' for p in patches)+'};')
            if name=='JoustUzeboxTileBankBg' and len(unique)>128:raise SystemExit('Native background bank exceeds 128 flash tiles')
            if name!='JoustUzeboxTileBankBg' and len(unique)>64:raise SystemExit('Native sprite bank exceeds 64 tiles; high index bits encode spawn tint')
            if name != 'JoustUzeboxTileBankBg':empty_tiles.append(255)
            if name != 'JoustUzeboxTileBankBg':
                coverage_names.append(name+'Coverage')
                work_names.append(name+'Work')
                coverage=[]
                work=[]
                partitions=[]
                vertical=[]
                for tile in unique:
                    masks=[]
                    for row in range(8):
                        mask=0
                        for x in range(8):
                            if (tile[row*4+x//2] >> (4*(x&1))) & 15 != 15: mask |= 1<<x
                        masks.append(mask)
                    coverage.extend(masks)
                    occupied=[y for y,mask in enumerate(masks) if mask]
                    vertical.append(min(occupied)|(max(occupied)<<3) if occupied else 128)
                    for dy in range(8):
                        top=bottom=0
                        for y,mask in enumerate(masks):
                            if y+dy<8:top|=mask
                            else:bottom|=mask
                        partitions.extend((top,bottom))
                    costs=[]
                    for odd in (0,1):
                        partial=sum(((mask<<odd)>>(2*j)&3) in (1,2) for mask in masks for j in range(4+odd))
                        costs.append(1+sum(mask!=0 for mask in masks)+(partial+3)//4)
                    assert 0<=costs[1]-costs[0]+2<8 and costs[0]<32
                    work.append(costs[0]|((costs[1]-costs[0]+2)<<5))
                partition_names.append(name+'Partitions');vertical_names.append(name+'Vertical')
                packed.append(f'static const unsigned char {name}Partitions[] PROGMEM = {{'+','.join(map(str,partitions))+'};')
                packed.append(f'static const unsigned char {name}Vertical[] PROGMEM = {{'+','.join(map(str,vertical))+'};')
                packed.append(f'static const unsigned char {name}Work[] PROGMEM = {{'+','.join(map(str,work))+'};')
            data=[pixel for tile in unique for pixel in tile]
            if name!='JoustUzeboxTileBankBg':
                # Keep ordinary 4bpp rows for the fast AVR span mixer, but
                # share identical rows instead of storing each 8x8 tile whole.
                rows=[];row_index={};row_map=[]
                for pos in range(0,len(data),4):
                    row=tuple(data[pos:pos+4])
                    if row not in row_index:row_index[row]=len(rows);rows.append(row)
                    row_map.append(row_index[row])
                assert len(rows)<=256
                assert [v for index in row_map for v in rows[index]]==data
                row_names.append(name+'Rows')
                packed.append(f'const unsigned char {name}Rows[] PROGMEM __attribute__((used,externally_visible)) = {{'+','.join(map(str,row_map))+'};')
                opacity=[sum((((row[x//2]>>(4*(x&1)))&15)!=15)<<x for x in range(8)) for row in rows]
                assert [opacity[i] for i in row_map]==coverage
                packed.append(f'const unsigned char {name}Coverage[] PROGMEM __attribute__((used,externally_visible)) = {{'+','.join(map(str,opacity))+'};')
                print(f'{name}: row sharing saves {len(data)-len(row_map)-len(rows)*4} flash bytes')
                data=[v for row in rows for v in row]
            if name=='JoustUzeboxTileBankBg':
                score_tiles['MARKER']=128+remap[0x46]
                # Keep dash and both arrows after Z; omit the blank tail.
                assert len(set(remap[87:96]))==1 and remap[87]==remap[0]
                remap=remap[:87]+remap[96:]
            packed.append(f'{"const" if name=="JoustUzeboxTileBankBg" else "static const"} unsigned char {name}Remap[] PROGMEM '+('__attribute__((used,externally_visible)) ' if name=='JoustUzeboxTileBankBg' else '')+'= {')
            packed.append(', '.join(str(index) for index in remap)+'};')
        storage = '__attribute__((section(".joust_bg_tiles"), aligned(1)))' if name == 'JoustUzeboxTileBankBg' else 'JOUST_UZEBOX_ASSET_PROGMEM'
        if name == 'JoustUzeboxTileBankBg':background_bytes=len(data)
        linkage='const' if name in ('JoustUzeboxTileBankBg','JoustUzeboxMode13Palette') else 'static const'
        if name=='JoustUzeboxTileBankBg':storage+=' __attribute__((used,externally_visible))'
        packed.append(f'{linkage} unsigned char {name}[] {storage} '+('__attribute__((used,externally_visible)) ' if name=='JoustUzeboxMode13Palette' else '')+'= {')
        packed += [', '.join(f'0x{v:02X}' for v in data[i:i+16]) + ',' for i in range(0, len(data), 16)]
        packed.append('};')
    packed.append('const unsigned char *const JoustNativeSpriteRemaps[] __attribute__((section(".joust_title_tail"),used,externally_visible)) = {JoustUzeboxTileBankActorsRemap, JoustUzeboxTileBankRidersEggsRemap, JoustUzeboxTileBankLargeEffectsRemap, JoustUzeboxTileBankHudRemap};')
    packed.append('static const unsigned char JoustNativeEmptyTiles[] PROGMEM = {'+', '.join(map(str,empty_tiles))+'};')
    packed.append('const unsigned char *const JoustNativeCoverage[] __attribute__((section(".joust_title_tail"),used,externally_visible)) = {'+','.join(coverage_names)+'};')
    packed.append('const unsigned char *const JoustNativeWork[] __attribute__((section(".joust_title_tail"),used,externally_visible)) = {'+','.join(work_names)+'};')
    packed.append('const unsigned char *const JoustNativeRowMaps[] PROGMEM __attribute__((used,externally_visible)) = {'+','.join(row_names)+'};')
    packed.append('const unsigned char *const JoustNativePartitions[] PROGMEM __attribute__((used,externally_visible)) = {'+','.join(partition_names)+'};')
    packed.append('const unsigned char *const JoustNativeVerticalBounds[] PROGMEM __attribute__((used,externally_visible)) = {'+','.join(vertical_names)+'};')
    packed_header='\n'.join(packed)+'\n'
    if args.sample_audio:
        from share_native_rows import share
        packed_header=share(packed_header)
    from share_native_rows import share_partition_pairs
    packed_header=share_partition_pairs(packed_header)
    if args.with_uzenet:
        packed_header=packed_header.replace('JoustUzeboxTileBankBgRemap[] PROGMEM __attribute__((used,externally_visible))','JoustUzeboxTileBankBgRemap[] __attribute__((section(".joust_chat_remap"),used,externally_visible,aligned(1)))')
    (shadow / 'joust_native_asset_banks.h').write_text(packed_header)
    from native_asset_assembly import emit_assets
    (shadow/'joust_native_assets.inc').write_text(emit_assets(packed_header+'\n'+title))
    palette_header=(args.kernel/'videoMode13/paletteTable.h').read_text()
    for table in ('PaletteStandardToExtendedTable','PaletteExtendedToStandardTable'):
        palette_header=palette_header.replace(f'{table}[] PROGMEM',f'{table}[] __attribute__((section(".joust_palette_tables"),aligned(256),used,externally_visible))')
    # Extended pixel indices 225..255 are unused by the 15-colour encoder.
    # Reuse that table tail for the lava edge's zero-to-red substitution,
    # preserving the decoder for every valid encoded pair (0..224).
    edge_palette=re.search(r'(PaletteExtendedToStandardTable\[\][^{]*\{)(.*?)(\};)',palette_header,re.S)
    values=[int(v,16) for v in re.findall(r'0x([0-9a-fA-F]+)',edge_palette[2])]
    assert len(values)==225
    values.extend([0]*31)
    values[225:254]=[pack_extended_pair((v&15) or 11,(v>>4) or 11)
                        for v in EXTENDED_TO_STANDARD_TABLE[196:225]]
    palette_header=palette_header[:edge_palette.start(2)]+','.join(hex(v) for v in values)+palette_header[edge_palette.end(2):]
    (shadow/'videoMode13/paletteTable.h').write_text(palette_header)
    # The generated C header remains an input for the independent blitter
    # fixtures. The kernel links these same bytes as assembler data.
    palette_asm=[]
    tables=(('PaletteStandardToExtendedTable',256),('PaletteExtendedToStandardTable',256),
            ('PaletteEncodingTable',226))
    for name,count in tables:
        body=re.search(r'\b'+name+r'\[\][^{]*\{(.*?)\};',palette_header,re.S)[1]
        data=[int(value,16) for value in re.findall(r'0x([0-9a-fA-F]+)',body)]
        assert len(data)==count,name
        section='.joust_palette_tables' if count==256 else '.progmem.data.'+name
        palette_asm.append(f'.section {section},"a",@progbits')
        if count==256:palette_asm.append('.balign 256')
        palette_asm.extend((f'.global {name}',f'.type {name},@object',name+':'))
        for start in range(0,count,16):
            palette_asm.append('    .byte '+','.join(f'{v:#04x}' for v in data[start:start+16]))
        palette_asm.append(f'.size {name},.-{name}')
    (shadow/'joust_palette_data.inc').write_text('\n'.join(palette_asm)+'\n')
    shutil.copyfile(ROOT/'tools/native_mode13_span_avr.h',shadow/'videoMode13/native_mode13_span_avr.h')
    engine_core = (args.kernel / 'uzeboxVideoEngineCore.s').read_text()
    # Joust owns foreground composition and never registers VSYNC callbacks.
    # Remove their four SRAM bytes, preserving each ISR LDS's two cycles.
    for callback in ('pre_vsync_user_callback', 'post_vsync_user_callback'):
        engine_core = re.sub(r'(?m)^\s*' + callback + r':[^\n]*\n', '', engine_core)
        for register, offset in (('ZL', 0), ('ZH', 1)):
            engine_core = engine_core.replace(f'lds {register},{callback}+{offset}',
                                              f'ldi {register},0\n\tnop')
        for register, offset in (('r24', 0), ('r25', 1)):
            engine_core = engine_core.replace(f'sts {callback}+{offset},{register}', 'nop\n\tnop')
    (shadow / 'uzeboxVideoEngineCore.s').write_text(engine_core)
    core = (args.kernel / 'videoMode13/videoMode13core.s').read_text()
    # The linker places this section at SRAM 0x100 explicitly. Section alignment
    # otherwise also rounds its end up to 256, wasting SRAM after VRAM.
    core = core.replace('.section .uze_data_origin\n\n\t.align 8', '.section .uze_data_origin\n\n\t.balign 1', 1)
    # Palette page first, then contiguous RAM pixels and linear VRAM. Only
    # the palette and tile BASE need page alignment; the tile COUNT does not.
    core = re.sub(r'\t#if RAM_TILES_COUNT & 0x07.*?\t#endif', '', core, count=1, flags=re.S)
    storage_begin = core.index('\tram_tiles:')
    storage_end = core.index('\tvram:', storage_begin)
    core = core[:storage_begin] + '\tpalette: .space 256\n\tram_tiles: .space RAM_TILES_COUNT * 32\n' + core[storage_end:]
    core = core.replace('ori r18,1\t\t;set base adress of both ram and rom tiles at 0x100',
                        'nop ; tile_table_hi already equals the shared RAM/ROM base page')
    core = core.replace('; Ramtiles must be located at 0x100 and RAM_TILES_COUNT must be a multiple of 8',
                        '; Native layout: page-aligned palette at 0x100, RAM tiles at 0x200')
    core = core.replace('; vram must be aligne to 256 bytes', '; Non-scrolling VRAM uses a linear pointer; no page alignment is needed')
    # The non-scrolling scanline path was two cycles short per line, plus
    # two at frame exit. Preserve the 1820-cycle line / 476840-cycle field.
    # Keep the final pixel on the DAC for its full six cycles; the old
    # overflow deadline blanked it immediately. Move those cycles from
    # the trailing wait so the complete line still takes 1820 cycles.
    core = core.replace('0xffff-(6*8*SCREEN_TILES_H)+9-30', '0xffff-(6*8*SCREEN_TILES_H)+3-30')
    core = core.replace('WAIT r19,35 + FILL_DELAY', 'WAIT r19,31 + FILL_DELAY')
    non_scrolling = core.index('; Mode 13 with NO scrolling')
    # 160 pixels occupy the same 1440-cycle active window as 240 stock
    # pixels: nine cycles each, with no horizontal filler on either side.
    front,scan=core[:non_scrolling],core[non_scrolling:]
    scan=scan.replace('6*8*SCREEN_TILES_H','9*8*SCREEN_TILES_H').replace('FILL_DELAY','0')
    first=scan.index('render_tile_line:');last=scan.index('TIMER1_OVF_vect:',first)
    pixels=scan[first:last]
    pixels,n=re.subn(r'(?m)^(\s*out\s+VIDEO,[^\n]*\n)',r'\1\tlpm r19,Z ; three-cycle pixel hold, Z and flags unchanged\n',pixels)
    assert n==15,('Unexpected Mode 13 pixel loops',n)
    core=front+scan[:first]+pixels+scan[last:]
    core = core[:non_scrolling] + core[non_scrolling:].replace('WAIT  r16,     12', 'WAIT  r16,     14', 1)
    core = core[:non_scrolling] + core[non_scrolling:].replace('ldi r16,SCREEN_TILES_V*TILE_HEIGHT;', 'lds r16,render_lines_count;', 1)
    # Hold VRAM/RAM tiles across the logic field. Replace the stock restore-
    # index prolog by its nonzero-tile timing, preserving scanline alignment.
    prolog = core.index('\t;Refresh ramtiles indexes', non_scrolling)
    prolog_end = core.index('\t; Non-scrolling mode uses', prolog)
    # The custom hook's entry/exit path needs twelve fewer cycles in this
    # one-time raster-entry wait. Verified by complete 476840-cycle fields;
    # per-line audio cost is compensated separately in next_tile_line.
    # Loading can now request one line. LDS of render_lines_count replaces
    # the immediate count above; remove its extra cycle from this entry wait.
    entry_audio_adjust='-13' if args.sample_audio else '-1'
    core = core[:prolog] + '\tWAIT r16,7*MAX_RAMTILES+5\n\tWAIT r16,7*MAX_RAMTILES+4'+entry_audio_adjust+'\n\n' + core[prolog_end:]
    core = core.replace('call RestoreBackground', '/* RAM composition persists; no automatic restoration. */')
    core=core.replace('sprites:               .space SPRITE_STRUCT_SIZE * MAX_SPRITES', '.set sprites,ram_tiles+RAM_TILES_COUNT*32-152')
    core = re.sub(r'^.*ram_tiles_restore:.*\n', '', core, flags=re.M)
    core = core.replace('.global ram_tiles_restore', '')
    core=core.replace('vram_guard:','.global vram_guard\n\tvram_guard:',1)
    # Video storage starts at fixed SRAM addresses, but its reset value is
    # zero. Clear it at startup instead of carrying 2 KB of zeros in flash.
    from native_score_raster import install as install_score_raster
    core=install_score_raster(core,shadow,score_tiles,bool(args.with_uzenet))
    core+='''
.section .init3,"ax",@progbits
    ldi r30,lo8(palette)
    ldi r31,hi8(palette)
    ldi r24,lo8(__joust_video_end)
    ldi r25,hi8(__joust_video_end)
    clr r1
1:  st Z+,r1
    cp r30,r24
    cpc r31,r25
    brne 1b
.text
'''
    (shadow / 'videoMode13/videoMode13core.s').write_text(core)
    # The null mixer delegates both sync-high edges to this hook. Its first
    # wait must be 56 cycles: the stock 62 stretches EQ and HSYNC by six.
    (shadow / 'uzeboxSoundEngineCore.s').write_text((args.kernel / 'uzeboxSoundEngineCore.s').read_text())
    null_mixer=(args.kernel/'soundMixerNull.s').read_text().replace('#define NULL_MIXER_SYNC0_WAIT 62','#define NULL_MIXER_SYNC0_WAIT 56')
    if args.with_uzenet:
        # Place UART2 inside the first 56-cycle delay: service even the half
        # lines of equalization, preserving every sync edge and caller register.
        mixer=(args.kernel/'soundMixerVsync.s').read_text()
        uart=mixer[mixer.index('\tlds   r0,',mixer.index('#elif (UART == 2)')):mixer.index('\n#endif',mixer.index('uart2_end:'))]
        uart=uart.replace('\trjmp  .\t\t\t\t\t;26 ...','\tcbi _SFR_IO_ADDR(DDRA),7 ; release PA7 on every received byte')
        if 'cbi _SFR_IO_ADDR(DDRA),7' not in uart:raise SystemExit('UART2 RX pause hook changed; review cycle timing')
        wrapper='''push r0
    in r0,_SFR_IO_ADDR(SREG)
    push r0
    push r1
    push ZL
    push ZH
    push r18
'''+uart+'''
    pop r18
    pop ZH
    pop ZL
    pop r1
    pop r0
    out _SFR_IO_ADDR(SREG),r0
    pop r0
    SMB_NULL_WAIT_CYCLES NULL_MIXER_SYNC0_WAIT-54'''
        null_mixer=null_mixer.replace('SMB_NULL_WAIT_CYCLES NULL_MIXER_SYNC0_WAIT',wrapper)
        # Source provenance is separate from the sequential Room build ID.
        digest=hashlib.sha256(b'Joust v1 development source provenance\0')
        inputs=[ROOT/'joust_native.c',ROOT/'joust_local_scores.c',ROOT/'joust_local_scores.h',ROOT/'joust_sd.h',ROOT/'joust_frontend.c',ROOT/'joust_frontend.h',ROOT/'joust_net.c',ROOT/'joust_net.h',ROOT/'joust_uzebox_input.c',ROOT/'joust_audio.c',ROOT/'joust_prediction.c',ROOT/'joust_prediction.h',ROOT/'joust_prediction_fields.h']
        inputs+=sorted((ROOT/'src').glob('*.c'))+sorted((ROOT/'include').glob('*.h'))
        inputs += [ROOT/'uzebox/joust_uzebox_assets.c', ROOT/'uzebox/joust_uzebox_assets.h',
                   ROOT/'tools/native_sprite_descriptor_avr.S']
        inputs += [args.kernel/n for n in ('videoMode13/joustProcessSprites.s','videoMode13/joustNormalCell.s','videoMode13/joustSpriteSlots.s','videoMode13/joustTintCell.s','joustControllers8.s','joustStartup.S','joustVideoMode.S','videoMode13/paletteTable.h','uzeboxVideoEngineCore.s','defines.h')]
        inputs+=[ROOT/'tools'/name for name in ('native_packed_flags_avr.inc','native_wave_flags_avr.inc','native_background_visitors_avr.S','native_background_shift_avr.S','native_append_cells_avr.S','native_admit_sprite_avr.S','native_put_sprite_avr.S','native_object_plan.h','native_draw_plan_avr.S','native_background_patch_avr.S','native_compositor_budget_avr.S','native_background_count_avr.S','native_sprite_coverage_avr.S','joust_audio_boot.S','append_audio.py','prepare_dependency.py','native_sd_scores_avr.S','native_mark_cells_avr.S','native_partition_coverage_avr.S','native_mode13_span_avr.h','share_native_rows.py','native_flap_avr.S','native_egg_avr.S','native_egg_physics_avr.S','native_airborne_avr.S','native_ground_avr.S','native_lava_avr.S','native_title_avr.S','native_local_scores_avr.S','native_input_avr.S','native_uzebox_input_avr.S','native_landing_avr.S','native_collision_avr.S','native_joust_avr.S','native_score_avr.S','native_pickup_avr.S','native_random_avr.S','native_enemy_helpers_avr.S','native_enemy_action_avr.S','native_hunter_avr.S','native_autopilot_avr.S','native_pterry_ai_avr.S','native_pterry_spawn_avr.S','native_pterry_process_avr.S','native_troll_avr.S','native_wave_transition_avr.S','native_wave_setup_avr.S','native_egg_wave_avr.S','native_es_scheduler_avr.S','native_es_actions_avr.S','native_spawn_safety_avr.S','native_bird_birth_avr.S','native_bird_init_avr.S','native_object_dispatch_avr.S','native_game_init_avr.S','native_messages_avr.S','native_prediction_avr.S','native_prediction_probe_avr.S','native_platform_avr.S','native_target_avr.S','native_math_avr.S','joust_audio_mixer.S','native_audio_runtime_avr.S','native_audio_load_avr.S','native_assets_avr.S','native_entry_avr.S','native_asset_assembly.py','joust_audio_codegen.py','native_synth_codegen.py','build_native.py')]
        inputs+=[ROOT/'assets/joust_background_details.json',ROOT/'tools/joust_background_details.py',ROOT/'tools/joust_rom_graphics.py',ROOT/'tools/native_score_raster.py',ROOT/'tools/native_score_raster_avr.inc',ROOT/'assets/disassembly.txt',ROOT/'assets/snes_font_adapted.json',ROOT/'assets_png/joust_title_textured.png',ROOT/'generated/joust_uzebox_asset_banks.h',ROOT/'generated/joust_ascii_font.h',ROOT/'tools/emit_joust_title.py',ROOT/'tools/emit_uzebox_assets_from_png.py',ROOT/'tools/joust_sprite_details.py']
        inputs+=[args.uzenet_firmware/'client/un_minimal_avr.S',args.uzenet_firmware/'client/un_minimal.h',args.uzenet_firmware/'include/un_wire.h',args.uzenet_firmware/'include/un_scores.h']
        inputs.append(ROOT/'tools/native_plan_sprite_avr.S')
        inputs.append(ROOT/'tools/native_object_control_avr.S')
        inputs.append(ROOT/'tools/native_view_birds_avr.S')
        inputs.append(ROOT/'tools/native_view_actors_avr.S')
        inputs.append(ROOT/'tools/native_view_effects_avr.S')
        inputs.append(ROOT/'tools/native_view_scene_avr.S')
        inputs.append(ROOT/'tools/native_view_shake_avr.S')
        inputs.append(ROOT/'tools/native_view_bridge_avr.S')
        inputs.append(ROOT/'tools/native_view_background_avr.S')
        inputs.extend((ROOT/'tools/native_data_avr.S', ROOT/'tools/native_game_tables_avr.S',
                       ROOT/'generated/joust_rom_platforms.h'))
        inputs.append(ROOT/'tools/native_view_messages_avr.S')
        inputs.append(ROOT/'tools/native_view_static_avr.S')
        inputs.append(ROOT/'tools/native_view_background_frame_avr.S')
        inputs.append(ROOT/'tools/native_prepare_view_avr.S')
        inputs.append(ROOT/'tools/native_timing_avr.S')
        inputs.append(ROOT/'tools/native_compositor_window_avr.S')
        inputs.append(ROOT/'tools/native_tick_avr.S')
        inputs.append(ROOT/'tools/native_frame_avr.S')
        inputs.append(ROOT/'tools/native_main_avr.S')
        inputs.append(ROOT/'tools/native_frontend_mode_avr.S')
        inputs.append(ROOT/'tools/native_frontend_gate_avr.S')
        inputs.append(ROOT/'tools/native_frontend_lifecycle_avr.S')
        inputs.append(ROOT/'tools/native_frontend_draw_avr.S')
        inputs.append(ROOT/'tools/native_prediction_control_avr.S')
        inputs.append(ROOT/'tools/native_net_preview_avr.S')
        inputs.append(ROOT/'tools/native_net_hash_avr.S')
        inputs.append(ROOT/'tools/native_net_setup_reply_avr.S')
        inputs.append(ROOT/'tools/native_net_transport_avr.S')
        inputs.append(ROOT/'tools/native_net_poll_requests_avr.S')
        inputs.append(ROOT/'tools/native_net_next_request_avr.S')
        inputs.append(ROOT/'tools/native_net_setup_request_avr.S')
        inputs.append(ROOT/'tools/native_net_join_request_avr.S')
        inputs.append(ROOT/'tools/native_net_join_reply_avr.S')
        inputs.append(ROOT/'tools/native_net_join_entry_avr.S')
        inputs.append(ROOT/'tools/native_net_room_reply_avr.S')
        inputs.append(ROOT/'tools/native_net_early_reply_avr.S')
        inputs.append(ROOT/'tools/native_net_score_value_avr.S')
        inputs.append(ROOT/'tools/native_net_score_observe_avr.S')
        inputs.append(ROOT/'tools/native_net_score_head_avr.S')
        inputs.append(ROOT/'tools/native_net_score_fetch_avr.S')
        inputs.extend(ROOT/'tools'/name for name in ('native_net_start_avr.S','native_net_lifecycle_avr.S','native_net_pump_avr.S','native_net_score_row_avr.S'))
        inputs.append(ROOT/'tools/native_wait_vsync_avr.S')
        inputs.append(ROOT/'tools/native_palette_avr.S')
        inputs.append(ROOT/'tools/native_uart_rx_avr.S')
        inputs.append(ROOT/'tools/native_packed_ram_writer_avr.S')
        inputs += [ROOT/'tools/native_background_init_avr.S',ROOT/'tools/native_background_init_codegen.py']
        inputs.append(ROOT/'tools/native_net_accessors_avr.S')
        inputs.append(ROOT/'tools/native_net_barrier_avr.S')
        inputs.append(ROOT/'tools/native_score_lifecycle_avr.S')
        inputs.append(ROOT/'tools/native_uart_tx_avr.S')
        inputs.append(ROOT/'tools/native_net_score_requests_avr.S')
        inputs.append(ROOT/'tools/native_compact_hud_avr.S')
        inputs.append(ROOT/'tools/native_hud_lives_avr.S')
        inputs.append(ROOT/'tools/native_hud_score_digits_avr.S')
        inputs.append(ROOT/'tools/native_score_popup_avr.S')
        inputs += [ROOT/'tools/native_net_queries_avr.S',ROOT/'tools/native_net_queries_avr.h']
        inputs.append(ROOT/'tools/native_net_inputs_avr.S')
        inputs.append(ROOT/'tools/native_net_step_avr.S')
        inputs.append(ROOT/'tools/native_net_complete_avr.S')
        inputs.append(ROOT/'tools/native_packed_code_avr.S')
        inputs.extend((ROOT/'tools/native_nmi_sfx_avr.S', ROOT/'tools/native_schedule_sfx_avr.S'))
        inputs += [ROOT/'joust_chat.c',ROOT/'joust_chat.h',ROOT/'tools/native_chat_raster_avr.inc']
        inputs.append(ROOT/'tools/native_chat_avr.S')
        for source in inputs:digest.update(source.read_bytes().replace(b'\r\n',b'\n'))
        if args.sample_audio:digest.update(args.audio_pack.read_bytes())
        digest.update(str((args.screen_lines,args.max_sprites)).encode())
        (shadow/'joust_network_compat.h').write_text('#define JOUST_NET_COMPAT_BYTES '+','.join(map(str,args.network_build.to_bytes(4,'little')))+'\n')
        (build/'network-source-sha256.txt').write_text(digest.hexdigest()+'\n')
    (shadow/'soundMixerNull.s').write_text(null_mixer)
    if args.sample_audio:
        from native_synth_codegen import generate as generate_synth
        generate_synth(shadow)
        from joust_audio_codegen import generate,generate_pack_header
        generate(shadow,args.kernel,bool(args.with_uzenet))
        generate_pack_header(shadow,args.audio_pack)
        (shadow/'soundMixerNull.s').write_text((ROOT/'tools/joust_audio_mixer.S').read_text())
    # The shared script deliberately supports larger MCUs. Restrict this
    # project's copy to the 644 and reserve its 4 KB bootloader region.
    script = (args.kernel / 'uzebox_linkscript.x').read_text()
    script = script.replace('ORIGIN = 0, LENGTH = 128K', 'ORIGIN = 0, LENGTH = 60K')
    script = script.replace('ORIGIN = 0x800060, LENGTH = 0xffa0', 'ORIGIN = 0x800100, LENGTH = 4K')
    script=script.replace('    *(.uze_data_origin)','')
    # Extended mode scans entries 0..225. Its page-aligned palette reserves
    # 30 additional bytes which never reach the DAC; reuse them for native state.
    # The kernel init3 clear covers this range, while SetPalette/Color stop at 226.
    workspace=[('joust_native_cell_count',1),('joust_native_admitted_birds',2),
      ('joust_native_compositor_busy',1),('joust_native_prepare_stage',1),
      ('joust_native_rejected',3),('joust_native_blit_count',1),('planned_blits',1),
      ('planned_work',2),('joust_native_sprite_overflow',1),('joust_frontend_mode',1),
      ('joust_title_option',1),('joust_buttons',2),('joust_pressed',2)]
    if args.with_uzenet:workspace += [('joust_network_phase',1),('joust_network_frame',2)]
    workspace += [('joust_native_input',4),('joust_native_rotation',1),('free_tile_index',1)]
    if args.sample_audio:workspace += [('joust_audio_pending',2)]
    if args.sample_audio and not args.with_uzenet:
        workspace += [('joust_audio_enabled',1),('sound_enabled',1)]
    offset=226
    for name,size in workspace:
        script+=f'\n{name} = palette + {offset};\n'
        offset+=size
    assert offset<=256
    script+='\njoust_native_planned_tiles = joust_native_sprite_overflow;\n'
    if args.sample_audio:script+='\njoust_audio_status = joust_native_rotation;\n'
    # Admission's bitmap is dead before the compositor's loop index is used.
    # Controller detection writes only 0..3: valid harmless prefetch tiles.
    script+='\nASSERT(((joust_native_tile_scratch + 58) & 255) >= 6, \"HUD zero-mask bytes must share their endpoint page\");\n'
    script+='\ni = joust_native_tile_scratch;\njoypadsConnectionStatus = vram_guard;\n'
    # VRAM plus its single-byte prefetch guard ends at an odd address. The
    # existing even data alignment leaves one byte for the emulated CPU carry.
    script+='\nCpuCarryFlag = ABSOLUTE(__joust_video_end);\n'
    # Keep the video pool as the standard .noinit section for avr-size.
    # A distinct empty end marker prevents ld merging two .noinit outputs.
    script=script.replace('  .noinit  :','  .joust_end (NOLOAD) :')
    marker='  .data\t  : AT (ADDR (.text) + SIZEOF (.text))'
    assert marker in script
    script=script.replace(marker,'''  .noinit (NOLOAD) : {
    *(.uze_data_origin)
    __joust_video_end = .;
  } > data
'''+marker)
    # With all initial values moved into native scratch, .data can be empty.
    # Old AVR ld otherwise restarts .bss at the data-region origin (0x100).
    assert '  .bss   : AT (ADDR (.bss))' in script
    script=script.replace('  .bss   : AT (ADDR (.bss))',
                          '  .bss ADDR(.data) + SIZEOF(.data) : AT (ADDR (.bss))')
    # The packed game RAM used to be the last C common allocation.
    # Preserve that placement when its storage comes from assembly.
    script=script.replace('    *(.bss)', '    *(.joust_uart_rx_tail)\n    *(.joust_net_session)\n    *(.bss)')
    assert '    *(COMMON)' in script
    script=script.replace('    *(COMMON)', '    *(COMMON)\n    *(.joust_net_state)\n    *(.joust_native_state)\n    *(.joust_audio_state)\n    *(.joust_chat_state)\n    KEEP(*(.joust_game_ram))')
    # Non-scrolling Mode 13 shares the base page of flash and SRAM tiles.
    # Both start at byte address 0x200 (LPM and LD address separate spaces).
    script = script.replace('KEEP(*(.vectors))', 'KEEP(*(.vectors))\n    KEEP(*(.joust_title_rom))\n    KEEP(*(.joust_title_tail))\n    . = 0x200;\n    KEEP(*(.joust_bg_tiles))\n    __joust_bg_end = .;\n    KEEP(*(.joust_score_font))\n    KEEP(*(.joust_bg_tail))\n    __joust_bg_tail_end = .;\n    . = ALIGN(256);\n    KEEP(*(.joust_palette_tables))')
    # Extra menu glyphs can fill the background page completely. Keep the
    # 63-byte scenery/title metadata in ordinary flash when no gap remains,
    # rather than spilling it into a new 256-byte palette alignment page.
    if ((-background_bytes)&255) < 64:
        script=script.replace('    KEEP(*(.joust_bg_tail))\n','')
        script=script.replace('    *(.progmem*)','    KEEP(*(.joust_bg_tail))\n    *(.progmem*)')
    if ((-background_bytes)&255) < 80:
        script=script.replace('    KEEP(*(.joust_score_font))\n','')
        script=script.replace('    *(.progmem*)','    KEEP(*(.joust_score_font))\n    *(.progmem*)')
    script=script.replace('*(.text.*)','KEEP(*(.joust_name_text))\n    *(.text.*)')
    if args.with_uzenet:
        script=script.replace('    *(.progmem*)','    . = ALIGN(128);\n    KEEP(*(.joust_chat_remap))\n    *(.progmem*)')
    if args.sample_audio:
        script=script.replace('KEEP(*(.joust_palette_tables))','KEEP(*(.joust_palette_tables))\n    KEEP(*(.joust_audio_lut))')
    script += '\nASSERT(TitleBits == 112, "Title Huffman tree must follow vectors at 0x70");\n'
    script += '\nASSERT(ADDR(.text) == 0, "Joust vectors must start at zero");\n'
    script += '\nASSERT(__data_load_end <= 60K, "Joust flash overlaps bootloader");\n'
    script += 'ASSERT(__joust_bg_tail_end <= ((__joust_bg_end + 255) / 256) * 256, "Background alignment gap exhausted");\n'
    script += '\nASSERT(ram_tiles == 0x800200, "Mode 13 RAM tiles must start at SRAM 0x200");\n'
    script += 'ASSERT((palette & 255) == 0, "Mode 13 palette must align to 256 bytes");\n'
    script += 'ASSERT(__data_start >= __joust_video_end, "Video SRAM overlaps initialized data");\n'
    script += 'ASSERT(__data_start - __joust_video_end >= 1, "CPU carry exceeds video alignment gap");\n'
    script += 'ASSERT(__bss_start >= __data_start + SIZEOF(.data), "Video/data SRAM overlaps BSS");\n'
    script += 'ASSERT(i >= __bss_start && i < __bss_end, "Compositor scratch alias must be in BSS");\n'
    script += 'ASSERT(_end >= __bss_end, "SRAM end marker precedes BSS");\n'
    script += 'ASSERT(SIZEOF(.joust_end) == 0, "Unexpected extra noinit variables");\n'
    script += f'ASSERT(__noinit_end <= 0x801100 - {args.stack_reserve}, "Joust SRAM leaves insufficient stack reserve");\n'
    linkscript = build / 'joust644.ld'
    linkscript.write_text(script)
    definitions = {'F_CPU': '28636360UL', 'VIDEO_MODE': 13, 'INTRO_LOGO': 0,
                   'SCROLLING': 0, 'VRAM_TILES_H': 20, 'SCREEN_TILES_V': (args.screen_lines + 7) // 8,
                   'FRAME_LINES': args.screen_lines,
                   'EXTENDED_PALETTE': 1, 'MAX_SPRITES': args.max_sprites, 'RAM_TILES_COUNT': args.ram_tiles,
                   'SOUND_MIXER': 2, 'NO_CHANNELS': 1, 'NO_FADER': 1, 'NO_EEPROM_FORMAT': 1,
                   'JOUST_NATIVE_VIDEO': 1, 'JOUST_USE_7800_HSC': 0, 'JOUST_UZEBOX_USE_KERNEL_INPUT': 1}
    definitions['JOUST_PACKED_BIRD_FLAGS']=1
    definitions['JOUST_DIRECT_OBJECTS']=1
    definitions['WITH_UZENET']=args.with_uzenet
    definitions['JOUST_SAMPLE_AUDIO']=args.sample_audio
    definitions['JOUST_SCORE_FIRST_SECTOR']=(61952+args.audio_pack.stat().st_size+511)//512
    definitions['JOUST_CARRY_IN_VIDEO_GAP']=1
    definitions['JOUST_ASM_CORE_GLUE']=1
    definitions['JOUST_ASM_LOCAL_SCORE_WORKSPACE']=1
    definitions['JOUST_ASM_SPAWN_SHADOW']=1
    definitions['JOUST_SPAWN_FEET_FIRST']=spawn_feet_tiles[0]
    if args.sample_audio:definitions.update(AUDIO_OUT_HSYNC_CYCLES=242,AUDIO_OUT_VSYNC_CYCLES=68)
    if args.with_uzenet:definitions.update(UART=2,UART_RX_BUFFER_SIZE=32,UART_TX_BUFFER_SIZE=4)
    common = ['-mmcu=atmega644', '-Wall', '-Wextra',
              *[f'-D{k}={v}' for k, v in definitions.items()],
              *['-I' + str(p) for p in (ROOT, ROOT / 'include', ROOT / 'uzebox', ROOT / 'generated', shadow, args.kernel)]]
    common += ['-I'+str(args.uzenet_firmware/folder) for folder in ('client','include')]
    sources = [ROOT/'tools/native_game_tables_avr.S']
    if args.sample_audio:sources += [ROOT/'tools/native_audio_load_avr.S',ROOT/'tools/native_audio_runtime_avr.S']
    sources += [ROOT/'tools/joust_audio_boot.S']
    # The native translator is a leaf routine: region offsets are cumulative,
    # so three flash bytes replace each six-byte C region descriptor.
    regions=[tuple(int(v,0) for v in row) for row in re.findall(r'X\((0x[\dA-F]+)u, (0x[\dA-F]+)u, (\d+)u\)',(ROOT/'include/joust7800_native_ram_layout.h').read_text())]
    offset=0
    for base,length,packed_offset in regions:
        assert packed_offset==offset and 0<length<256
        offset+=length
    asm_names=('BirdObjectPaletteAndWidth','RiderObjectPaletteAndWidth','GameObjectState','ObjectBirdLevelAndType','GameObjectYVelocityLo','GameObjectYVelocityHi',
               'GameObjectInAir','GameObjectYCoordHi','GameObjectXCoordHi','GameObjectPreyIndex',
               'GameObjectAnimationFrame','GameObjectPlatformSkipState',
               'GameObjectCountdownLo','GameObjectCountdownHi','ObjectWiggleAnimation',
               'GameObjectXCoordLo','GameObjectYCoordLo')
    ram_header=(ROOT/'include/joust7800_ram.h').read_text()
    packed_fields=['GameObjectAlive', 'GameObjectInAir', 'GameObjectPlatformSkipState', 'GameObjectDirection', 'GameObjectSkidDirection','GameObjectFootstepAnimIndex']
    wave_fields=['LevelWasSurvived','PlayersWereATeam','PlayerWasGladiator','PterryWave','IsEggWave','SurvivalWaveFlag','TeamWaveFlag','GladiatorWaveFlag']
    asm_offsets=[]
    packed_flags_offset=int(re.search(r'#define JOUST_PACKED_FLAGS_OFFSET (\d+)u',(ROOT/'include/joust7800_native_ram_layout.h').read_text())[1])
    asm_offsets.append(f'#define JO_ObjectPackedFlags {packed_flags_offset}')
    asm_offsets.append(f'#define JO_FootstepPackedFlags {packed_flags_offset+15}')
    for name in ('RenderListDirty','TitleColorIndex','TitleColorChangeCountdown','TimerLo','DemoTimer','GamePacingTimer','INPT4','INPT5','P1LastFire','SFXVoiceTimerBase','Temp6ASFXIndex'):
        address=int(re.search(r'^#define '+name+r' (0x[0-9A-Fa-f]+)u',ram_header,re.M)[1],16)
        packed_offset=next(offset+address-base for base,length,offset in regions if base<=address<base+length)
        asm_offsets.append(f'#define JO_{name} {packed_offset}')
    for name in asm_names:
        address=int(re.search(r'^#define '+name+r' (0x[0-9A-Fa-f]+)u',ram_header,re.M)[1],16)
        # Object fields require 25 slots; bird/rider palettes require ten.
        span=10 if name in ('BirdObjectPaletteAndWidth','RiderObjectPaletteAndWidth') else 25
        packed_offset=(0x4000+packed_fields.index(name)) if name in packed_fields else (0x4100+wave_fields.index(name)) if name in wave_fields else next(offset+address-base for base,length,offset in regions if base<=address and address+span<=base+length)
        asm_offsets.append(f'#define JO_{name} {packed_offset}')
    for name in ('P5C2_Ram','MenuJoyDebounceTimer','TimerHi','PrevPausedState','PrevResetState','PrevSelectState','MenuSelectDebounceTimer','MenuResetTimer','EnemyIsSpawning','BirdInvulnerable','SpawnPlatformDissolved0','GameObjectSpawnPlatformIndex','ESTemp6E','ESTemp6ELavaRiseCounter','LeftFlameAnimationIndex','RightFlameAnimationIndex','SpawnPoint4XCoordinate','Platform6XCoordinate','SpawnPlatformDissolved1','PlatformDissolveAnimationFlag0','PlatformDissolveAnimationXCoord0','PlatformDissolveAnimationYCoord0','LeftLavaLevelWave1','RightLavaLevelWave1','LeftLavaLevelWave2','RightLavaLevelWave2','LeftLavaLevelWave3','RightLavaLevelWave3','BridgeLeftGfxByte1','BridgeLeftGfxByte2','BridgeLeftGfxByte3','BridgeRightGfxByte1','BridgeRightGfxByte2','BridgeRightGfxByte3','LeftTopFlameGfxLo','LeftBottomFlameGfxLo','RightTopFlameGfxLo','RightBottomFlameGfxLo','PterryState1','PterryState2','PterryState3','ESRoutineTimer','EggX','EggY','EggLevelAndType','EggStateBase','PlatformsInLevel','OldPlatformPresentBitmask','SpawnPlatformDissolved3','EggWaveEnemyType','Platform0XCoordinate','Platform0PaletteWidth','Platform0GfxLo','Platform4XCoordinate','Platform4PaletteWidth','Platform4GfxLo','Platform5XCoordinate','Platform56PaletteWidth','Platform56GfxLo','P1EggPointLevel','TempSpawnUnsafeCounter','IsEggWave','MaxActiveEnemyIndex','EnemyBirdTypesForLevel','TrollState','TrollXCoord','TrollYCoord','TrollGfxOffset','TrollTargetIndex','TempPterryCoordY','TempPterryCoordX','TempPterryScoreValue','PlayerCount','PterryAgressionFlag','GameObjectAnimationDelay','GameObjectAnimationCounter','TrollMinimumGrabYCoord','TrollMinimumTargetYCoord','TrollPullingVelocity','SurvivalWaveFlag','TeamWaveFlag','GladiatorWaveFlag','PterryWave','GameObjectAITimerLo','GameObjectAITimerHi','EnemyAITargetDelayBase','GameObjectTurnTimerIndex','GameObjectTurnCheckTimerLo','GameObjectTurnCheckTimerHi','GameObjectHunterIndex','GameObjectDirection','GameObjectXVelocity','GameObjectAIMode',
                 'GameObjectChargingTimer','GameObjectFootstepAnimTimer','GameObjectFootstepAnimIndex',
                 'GameObjectSkidDirection','GameObjectAlive','GameObjectAITargetDelayTimer',
                 'GameObjectTimerResetValue','GameObjectEventTimer1',
                 'IncrementingRandSeed','Temp68','Level','Temp5E','Temp5F','Temp60','Temp61','Temp62','Temp63','Temp64','Temp65','Temp66',
                 'TempCollisionOverlap','PlatformPresentBitmask','BridgeBurningWidth',
                 'BirdPhysicsIndexMinByType','BirdPhysicsIndexMaxByType','EggsPresentCount',
                 'P0Lives','PterryAliveCount','PterryCountdownLo','PterryCountdownHi',
                 'P0LastFire','P0CurrentFire','P0FireDebounce','P0JoyDelay','SWCHA','PlayersWereATeam','PlayerWasGladiator',
                 'LevelBCD','Difficulty','EnemyBirdCount','MaxEnemyBirdCount',
                 'P0ExtraLifeScore','P1ExtraLifeScore','GameEndDelayTimer','SFXChannel0Index','SFXPitchCursorBase','SFXChannel1Index','P1CurrentFire','SWCHB','SpawnPlatformDissolved2','P0Score','P1Score','DemoMode','LevelWasSurvived','P0EggPointLevel','GameActiveFlag',
                 'PlayerExplosionYCoord','PlayerExplosionXCoord','ESRoutineIndex','P0DeathState','PterryDefeatedFlag'):
        address=int(re.search(r'^#define '+name+r' (0x[0-9A-Fa-f]+)u',ram_header,re.M)[1],16)
        packed_offset=(0x4000+packed_fields.index(name)) if name in packed_fields else (0x4100+wave_fields.index(name)) if name in wave_fields else next(offset+address-base for base,length,offset in regions if base<=address<base+length)
        if name=='GameObjectSpawnPlatformIndex':
            assert any(base<=address and address+10<=base+length for base,length,_ in regions)
        if name in ('ESRoutineTimer','ESRoutineIndex'):
            assert any(base<=address and address+18<=base+length for base,length,_ in regions)
        if name in ('EggX','EggY','EggLevelAndType','EggStateBase'):
            assert any(base<=address and address+12<=base+length for base,length,_ in regions)
        asm_offsets.append(f'#define JO_{name} {packed_offset}')
    for name,count in [('HudDisplayStringBuffer',12),('MessageLine0Enable',4),('MessageLine0Timer',4),('ScorePopup_ActiveTimerBase',12),('ScorePopup_CharDataLoBase',12),('ScorePopup_XCoordBase',12),('ScorePopup_ZoneIndexBase',12)]:
        address=int(re.search(r'^#define '+name+r' (0x[0-9A-Fa-f]+)u',ram_header,re.M)[1],16)
        packed_offset=next(offset+address-base for base,length,offset in regions if base<=address and address+count<=base+length)
        asm_offsets.append(f'#define JO_{name} {packed_offset}')
    message_source=(ROOT/'src/hud_messages.c').read_text()
    asm_offsets.extend([f'#define JO_MessageIds {next(o for b,n,o in regions if b==0x27f0)}'])
    message_data=['.section .progmem.joust_messages,"a",@progbits', '.global JoustMessageText']
    for name,label,count in [('MessageLineNumber','.Mlines',19),('MessageDisplayTime','.Mtimes',19),('GameMessages','.Mtext',304)]:
        body=re.search(r'static const u8 '+name+r'\[[^=]+?= \{(.*?)\};',message_source,re.S)[1]
        values=[int(value,0) for value in re.findall(r'0x[0-9A-Fa-f]+|\b[0-9]+',body)]
        assert len(values)==count and all(0<=value<=255 for value in values)
        message_data += (["JoustMessageText:"] if label=='.Mtext' else [])+[label+':','.byte '+','.join(map(str,values))]
    (shadow/'joust_message_data.inc').write_text('\n'.join(message_data)+'\n')
    asm_offsets.extend([f'#define JO_BG_GREY {map_ntsc_color(9)}',f'#define JO_BG_GOLD {map_ntsc_color(0x14)}'])
    asm_offsets.append(f'#define JO_WavePackedFlags {next(o for b,n,o in regions if b==0x27f6)}')
    asm_offsets.append(f'#define JO_ROOM_STATE_BYTES {(sum(length for _,length,_ in regions)+18)&~15}')
    asm_offsets.append(f'#define JO_RAM_BYTES {sum(length for _,length,_ in regions)}')
    # Every indirect action span must preserve original address aliases.
    for name,count in [('P0ExtraLifeScore',2),('P1ExtraLifeScore',2),('GameObjectState',35),('ESRoutineIndex',71),('P0Lives',2),('SpawnPlatformDissolved1',18),('PlatformDissolveAnimationFlag0',18),('SpawnPlatformDissolved0',4),('TempSpawnUnsafeCounter',4),('GameObjectSpawnPlatformIndex',10),('BirdInvulnerable',10),('P0CurrentFire',10),('P0FireDebounce',10)]:
        address=int(re.search(r'^#define '+name+r' (0x[0-9A-Fa-f]+)u',ram_header,re.M)[1],16)
        assert any(base<=address and address+count<=base+length for base,length,_ in regions),(name,hex(address),count)
    for name in ('GameObjectDirection', 'GameObjectChargingTimer', 'GameObjectFootstepAnimTimer', 'GameObjectFootstepAnimIndex', 'GameObjectYVelocityLo', 'GameObjectYVelocityHi', 'GameObjectYCoordLo', 'GameObjectXCoordLo', 'GameObjectXVelocity', 'GameObjectInAir', 'GameObjectPlatformSkipState', 'GameObjectSkidDirection', 'GameObjectXCoordHi', 'GameObjectYCoordHi', 'GameObjectAITargetDelayTimer', 'GameObjectAnimationFrame', 'ObjectBirdLevelAndType', 'GameObjectAIMode', 'GameObjectAlive', 'GameObjectTimerResetValue', 'GameObjectEventTimer1', 'GameObjectState', 'GameObjectCountdownLo', 'GameObjectTurnTimerIndex', 'GameObjectTurnCheckTimerLo', 'GameObjectTurnCheckTimerHi', 'GameObjectAITimerLo', 'GameObjectAITimerHi'):
        if name in packed_fields:continue
        address=int(re.search(r'^#define '+name+r' (0x[0-9A-Fa-f]+)u',ram_header,re.M)[1],16)
        assert any(base<=address and address+10<=base+length for base,length,_ in regions)
    assert int(re.search(r'^#define ESRoutineIndex (0x[0-9A-Fa-f]+)u',ram_header,re.M)[1],16)+36==int(re.search(r'^#define GameObjectState (0x[0-9A-Fa-f]+)u',ram_header,re.M)[1],16)
    assert int(re.search(r'^#define P0Lives (0x[0-9A-Fa-f]+)u',ram_header,re.M)[1],16)+1==int(re.search(r'^#define P1Lives (0x[0-9A-Fa-f]+)u',ram_header,re.M)[1],16)
    # Native object dispatch treats zero as dead and the first two skid slots
    # as the original P0/P1 aliases. Fail rather than silently misaddress them.
    assert re.search(r'^#define State_Dead 0x00u$',(ROOT/'include/joust7800_consts.h').read_text(),re.M)
    skid=int(re.search(r'^#define GameObjectSkidDirection (0x[0-9A-Fa-f]+)u',ram_header,re.M)[1],16)
    for alias,delta in [('P0SkidDirection',0),('P1SkidDirection',1)]:
        assert int(re.search(r'^#define '+alias+r' (0x[0-9A-Fa-f]+)u',ram_header,re.M)[1],16)==skid+delta
    from native_background_init_codegen import generate as generate_background_init, game_table
    for n,(lo,hi) in enumerate(zip(game_table('ES_LavaSparkleAnimationPtrLoLUT',5),
                                   game_table('ES_LavaSparkleAnimationPtrHiLUT',5))):
        address=(hi<<8)|lo
        packed=next(offset+address-base for base,length,offset in regions if base<=address and address+4<=base+length)
        asm_offsets.append(f'#define JO_ESLavaSparkle{n} {packed}')
    for n,(lo,hi) in enumerate(zip(game_table('SpawnPlatformDLObjectLoLUT',4),
                                   game_table('SpawnPlatformDLObjectHiLUT',4))):
        address=(hi<<8)|lo
        packed=next(offset+address-base for base,length,offset in regions if base<=address and address+2<=base+length)
        asm_offsets.append(f'#define JO_SpawnPatch{n} {packed}')
        asm_offsets.append(f'#define JO_SpawnPatchAddress{n} {address}')
    constants=(ROOT/'include/joust7800_consts.h').read_text()+(ROOT/'src/enemy_ai.c').read_text()+(ROOT/'src/pterry.c').read_text()
    for name in ('BIRD_SPAWN_PROGRESS_LEVEL_CAP','BIRD_SPAWN_TIMER_BUCKET_SHIFT','BIRD_SPAWN_TURN_TIMER_VALID_TYPE_COUNT','BIRD_SPAWN_TURN_TIMER_BUCKET_MAX','BIRD_SPAWN_AI_TIMER_BUCKET_MAX','BIRD_SPAWN_TIMER_INVALID_INDEX','BIRD_SPAWN_AI_MODE_SENTINEL','SFX_PterryArrival','SFX_COUNT','Difficulty_Expert','SFX_PlatformDissolve','TrollState_Hiding','TrollState_Holding','TrollState_Retreating','TrollState_Jumping','SFX_TrollJumping','PterryState_Charging','PTERRY_SPAWN_Y_COORD_MASK','PTERRY_SPAWN_XDIRVEL_MASK','PTERRY_MIN_SPAWN_DIST_X','PTERRY_MIN_SPAWN_DIST_Y','SFX_PterryCharging','BIRD_LOWER_ARENA_EVENT_TIMER_CLEAR_Y','BIRD_LOWER_ARENA_SOFT_DIVE_MIN_YVEL_HI','BIRD_LOWER_ARENA_SOFT_DIVE_GUARD_Y','BIRD_LOWER_ARENA_HARD_DIVE_GUARD_Y','BIRD_LOWER_ARENA_HARD_DIVE_MIN_YVEL_HI','TROLL_MINIMUM_GRAB_BASE_Y','TROLL_MINIMUM_TARGET_Y_OFFSET','TROLL_PULL_BASE_VELOCITY','BIRD_PHYSICS_MAX_EARLY_BEGINNER_FAST','BIRD_PHYSICS_MIN_EARLY_BEGINNER_FAST','BIRD_PHYSICS_EARLY_FAST_TYPE_COUNT','BIRD_PHYSICS_EARLY_LEVEL_CUTOFF','BIRD_PHYSICS_MAX_LATER_BEGINNER_FAST','BIRD_PHYSICS_MIN_LATER_BEGINNER_FAST','BIRD_PHYSICS_LATER_FAST_TYPE_COUNT','BIRD_PHYSICS_VALID_TYPE_COUNT','HUNTER_RIDER_Y_OFFSET','HUNTER_SLIDE_EVENT_TIMER_RELOAD','HUNTER_SLIDE_CHARGE_TIMER_RELOAD','HUNTER_SLIDE_CLOSE_X_THRESHOLD','HUNTER_SEEKING_UPWARD_YVEL_HI','HUNTER_SEEKING_UPWARD_YVEL_LO_MIN','HUNTER_SEEKING_DOWNWARD_YVEL_HI','State_BirdPrepareSlideForRider','State_BirdSlidingToRider','State_BirdFinalApproachToRider','AI_ACTION_VALID_BIRD_TYPE_COUNT','AI_ACTION_INVALID_TIMER','AIActionCat_CloseDefensive','AIActionCat_OptimalAttack','AIActionCat_ModerateEngage','AIActionCat_FarApproach','BIRD_TURN_RANDOM_LOW_MASK','BIRD_ALTITUDE_LOW_BAND_Y','BIRD_ALTITUDE_MID_BAND_Y','BIRD_ALTITUDE_HIGH_BAND_Y','BIRD_ALTITUDE_BAND_SNAP_THRESHOLD','AI_PROXIMITY_OBJECT_TOP_PROBE_SUBTRAHEND','AI_PROXIMITY_OBJECT_BAND_HEIGHT','AI_PROXIMITY_EGG_OR_RIDER_FIRST_SLOT','AI_PROXIMITY_EGG_RIDER_TOP_PROBE_SUBTRAHEND','AI_PROXIMITY_EGG_RIDER_BAND_HEIGHT','AI_PROXIMITY_BASE_TARGET_BELOW','AI_PROXIMITY_BASE_TARGET_ABOVE','AI_PROXIMITY_BASE_TARGET_LEVEL','InitialTimerHiByteValue','DifficultyLoopCounterBase','TimerLevelCalcBaseValue','RandomTimerLoopAddend','SFX_PickupEgg','SFX_PterryDefeated','SFX_FreeBird','PterryState_DefeatedVisual','SFX_BirdBirdBounce','SFX_BirdExplosion','EggState_Egg','PLAYER1_OBJECT_INDEX','PLAYER1_COLLISION_HEIGHT_SPECIAL','State_Born1','State_Invincible','State_Born2',
                 'TOP_SCREEN_Y_BOUNDARY','SFX_BirdPlatformBounce','Direction_Right','Direction_Left','SKID_VELOCITY_THRESHOLD_LEFT','SKID_VELOCITY_THRESHOLD_RIGHT','SKID_ANIMATION_FRAME',
                 'SFX_Skid','SFX_PlayerFootstep','State_TrollHasBird','SFX_PlayerBirdFlap','State_Normal','State_Hit','PterryState_Leaving','PterryState_Normal','State_BirdSeekingRider',
                 'EggState_None','EggState_StandingRider','EggState_Hatching','EggState_RiderOnShell',
                 'Difficulty_Intermediate','SFX_ChannelAvailable','Difficulty_Beginner','SFX_EggWigglingHatching','EGG_WEIGHT_FACTOR','EGG_MAX_RISE_SPEED_NEG',
                 'EGG_MAX_FALL_SPEED','EGG_X_SPEED_LUT_MAX_CLAMP_INDEX','EGG_X_SPEED_LUT_MIN_CLAMP_INDEX'):
        value=int(re.search(r'^#define '+name+r' (0x[0-9A-Fa-f]+|[0-9]+)u',constants,re.M)[1],0)
        asm_offsets.append(f'#define JO_{name} {value}')
    # The native level setup derives slower/advanced profiles by unit steps.
    def ai_constant(name):
        return int(re.search(r'^#define '+name+r' (0x[0-9A-Fa-f]+)u',constants,re.M)[1],16)
    for era in ('EARLY','LATER'):
        for speed in ('FAST','SLOW'):
            assert ai_constant(f'BIRD_PHYSICS_MAX_{era}_ADVANCED_{speed}') == ai_constant(f'BIRD_PHYSICS_MAX_{era}_BEGINNER_{speed}')-1
            assert ai_constant(f'BIRD_PHYSICS_MIN_{era}_ADVANCED_{speed}') == ai_constant(f'BIRD_PHYSICS_MIN_{era}_BEGINNER_{speed}')+1
        for difficulty in ('BEGINNER','ADVANCED'):
            assert ai_constant(f'BIRD_PHYSICS_MAX_{era}_{difficulty}_SLOW') == ai_constant(f'BIRD_PHYSICS_MAX_{era}_{difficulty}_FAST')-1
            assert ai_constant(f'BIRD_PHYSICS_MIN_{era}_{difficulty}_SLOW') == ai_constant(f'BIRD_PHYSICS_MIN_{era}_{difficulty}_FAST')+1
    # Data-only native interfaces. Read the same static tables as the
    # portable implementation, but emit bytes instead of compiling C TUs.
    scenery_header=(ROOT/'generated/joust_rom_platforms.h').read_text()
    pterry_source=(ROOT/'src/pterry.c').read_text()
    sfx_source=(ROOT/'src/platform_stub.c').read_text()
    native_tables=[]
    for name,count,source in (
        ('JoustRomPlatforms',35,scenery_header),('JoustRomPlatformCells',37,scenery_header),
        ('JoustRomBottomCells',60,scenery_header),('JoustRomBridgePatterns',28,scenery_header),
        ('JoustRomSpawnPositions',8,scenery_header),('JoustRomSpawnCells',36,scenery_header),
        ('PterrySpawnYCoordLUT',4,pterry_source),('PterrySpawnXCoordLUT',2,pterry_source),
        ('PterrySpawnDirectionLUT',2,pterry_source),('PterrySpawnXVelocityLUT',2,pterry_source),
        ('PterryFrameIndexAdjustmentLUT',4,pterry_source),
        *((name,19,sfx_source) for name in ('SFXSampleDurationLUT','SFXStepCountLUT','SFXInterruptGroups')),
    ):
        match=re.search(r'\b'+name+r'\[[^=]+?=\s*\{(.*?)\};',source,re.S)
        assert match,name
        tokens=re.findall(r'0x[\da-fA-F]+|\d+|Direction_(?:Right|Left)',match[1])
        assert len(tokens)==count,(name,tokens)
        section='.joust_bg_tail' if name in ('JoustRomSpawnPositions','JoustRomSpawnCells') else '.progmem.data.'+name
        native_tables.extend((f'.section {section},"a",@progbits',f'.global {name}',
                              f'.type {name},@object',name+':',
                              '.byte '+','.join('JO_'+v if v.startswith('Direction_') else v for v in tokens),
                              f'.size {name},.-{name}'))
    (shadow/'joust_native_data.inc').write_text('\n'.join(native_tables)+'\n')
    # Native wave decoding scans backward from slot seven. The original banks
    # must contain an active enemy at every index reachable after clamping.
    bank_a=game_table('EnemyWaveDataLUT_A',52)
    bank_b=game_table('EnemyWaveDataLUT_B',52)
    assert all(a!=255 or b!=255 for a,b in zip(bank_a,bank_b)), 'Wave banks must contain an active slot'
    generate_background_init(shadow)
    # Keep the older full-byte AVR oracle fixtures usable. They compile without
    # the packed-profile define and still compare canonical 1213-byte images.
    old_regions=[tuple(int(v,0) for v in row) for row in re.findall(r'X\((0x[\dA-F]+)u, (0x[\dA-F]+)u, (\d+)u\)',(ROOT/'include/joust7800_ram_layout.h').read_text())]
    legacy=[]
    for line in asm_offsets:
        _,key,value=line.split();name=key[3:]
        if name in ('WavePackedFlags','FootstepPackedFlags'):continue
        label=re.search(r'^#define '+name+r' (0x[0-9A-Fa-f]+)u',ram_header,re.M)
        if label:
            original=int(label[1],16)
            value=str(next(o+original-a for a,n,o in old_regions if a<=original<a+n))
        elif name=='RAM_BYTES':value='1213'
        elif name=='ROOM_STATE_BYTES':value='1216'
        elif name=='ObjectPackedFlags':value='0'
        elif name.startswith('ESLavaSparkle'):
            original=next(a+int(value)-o for a,n,o in regions if o<=int(value)<o+n)
            value=str(next(o+original-a for a,n,o in old_regions if a<=original<a+n))
        legacy.append(f'#define {key} {value}')
    legacy.append('#define JO_UnusedPlayerStateArray '+str(next(o+0x210c-b for b,n,o in old_regions if b<=0x210c and 0x2110<=b+n)))
    (shadow/'joust_asm_offsets_unpacked.h').write_text('\n'.join(legacy)+'\n')
    (shadow/'joust_asm_offsets.h').write_text('#if !JOUST_PACKED_BIRD_FLAGS\n#include "joust_asm_offsets_unpacked.h"\n#else\n'+'\n'.join(asm_offsets)+'\n#endif\n')
    translator=shadow/'joust_ram_translate.S'
    translator.write_text('''/* Generated from the compact RAM layout; AVR ABI leaf, no stack locals. */
.section .text.JoustRam_Translate,"ax",@progbits
.global JoustRam_Translate
.type JoustRam_Translate,@function
JoustRam_Translate:
    ldi r30,lo8(.Ljoust_regions)
    ldi r31,hi8(.Ljoust_regions)
    clr r26
    clr r27
    ldi r21,'''+str(len(regions))+'''
1:  lpm r18,Z+
    lpm r19,Z+
    lpm r20,Z+
    movw r22,r24
    sub r22,r18
    sbc r23,r19
    tst r23
    brne 2f
    cp r22,r20
    brlo 3f
2:  add r26,r20
    adc r27,r1
    dec r21
    brne 1b
    jmp abort
3:  add r26,r22
    adc r27,r1
    movw r24,r26
    ret
.size JoustRam_Translate,.-JoustRam_Translate
.section .progmem.joust_regions,"a",@progbits
.Ljoust_regions:
'''+''.join(f'    .word {base}\n    .byte {length}\n' for base,length,_ in regions))
    # These dynamic reads are only MARIA scenery addresses. Start in their
    # region group and return the byte directly, avoiding generic flag probing.
    first=next(i for i,(a,_,_) in enumerate(regions) if a==0x1A13)
    lava=next(i for i,(a,_,_) in enumerate(regions) if a==0x1F4C)
    end=next(i for i,(a,_,_) in enumerate(regions) if a==0x2010)
    scenery='''
.section .text.JoustReadScenery,"ax",@progbits
.global JoustReadScenery
.type JoustReadScenery,@function
JoustReadScenery:
    cpi r25,0x1f
    brlo 4f
    ldi r30,lo8(.Ljoust_regions+LAVA_ENTRY)
    ldi r31,hi8(.Ljoust_regions+LAVA_ENTRY)
    ldi r26,lo8(ram+LAVA_OFFSET)
    ldi r27,hi8(ram+LAVA_OFFSET)
    ldi r21,LAVA_COUNT
    rjmp 1f
4:  ldi r30,lo8(.Ljoust_regions+FIRST_ENTRY)
    ldi r31,hi8(.Ljoust_regions+FIRST_ENTRY)
    ldi r26,lo8(ram+FIRST_OFFSET)
    ldi r27,hi8(ram+FIRST_OFFSET)
    ldi r21,FIRST_COUNT
1:  lpm r18,Z+
    lpm r19,Z+
    lpm r20,Z+
    movw r22,r24
    sub r22,r18
    sbc r23,r19
    tst r23
    brne 2f
    cp r22,r20
    brlo 3f
2:  add r26,r20
    adc r27,r1
    dec r21
    brne 1b
    jmp abort
3:  add r26,r22
    adc r27,r1
    ld r24,X
    ret
.size JoustReadScenery,.-JoustReadScenery
'''
    for key,value in dict(LAVA_ENTRY=lava*3,LAVA_OFFSET=regions[lava][2],LAVA_COUNT=end-lava,FIRST_ENTRY=first*3,FIRST_OFFSET=regions[first][2],FIRST_COUNT=lava-first).items():
        scenery=scenery.replace(key,str(value))
    translator.write_text(translator.read_text()+scenery)
    packed_code=translator.read_text()
    legacy_prefix=packed_code.split('.Ljoust_regions:\n',1)[0].replace(f'ldi r21,{len(regions)}',f'ldi r21,{len(old_regions)}')
    legacy_code=legacy_prefix+'.Ljoust_regions:\n'+''.join(f'    .word {a}\n    .byte {n}\n' for a,n,_ in old_regions)
    layout_symbol=f'.global JoustNativePackedRamBytes\n.set JoustNativePackedRamBytes,{offset}\n'
    translator.write_text('#if JOUST_PACKED_BIRD_FLAGS\n'+layout_symbol+packed_code+'\n#else\n'+legacy_code+'\n#endif\n')
    sources.append(translator)
    sources.append(ROOT/'tools/native_mode13_coverage_avr.S')
    sources.append(ROOT/'tools/native_partition_coverage_avr.S')
    sources.append(ROOT/'tools/native_shift_tile_avr.S')
    sources.append(ROOT/'tools/native_mark_cells_avr.S')
    sources.append(ROOT/'tools/native_flap_avr.S')
    sources.append(ROOT/'tools/native_egg_avr.S')
    sources.append(ROOT/'tools/native_platform_avr.S')
    sources.append(ROOT/'tools/native_egg_physics_avr.S')
    sources.append(ROOT/'tools/native_airborne_avr.S')
    sources.append(ROOT/'tools/native_ground_avr.S')
    sources.append(ROOT/'tools/native_lava_avr.S')
    sources.append(ROOT/'tools/native_title_avr.S')
    sources.append(ROOT/'tools/native_local_scores_avr.S')
    sources.append(ROOT/'tools/native_sd_scores_avr.S')
    sources.append(ROOT/'tools/native_background_patch_avr.S')
    sources.append(ROOT/'tools/native_sprite_coverage_avr.S')
    sources.append(ROOT/'tools/native_input_avr.S')
    sources.append(ROOT/'tools/native_landing_avr.S')
    sources.append(ROOT/'tools/native_collision_avr.S')
    sources.append(ROOT/'tools/native_joust_avr.S')
    sources.append(ROOT/'tools/native_score_avr.S')
    sources.append(ROOT/'tools/native_pickup_avr.S')
    sources.append(ROOT/'tools/native_random_avr.S')
    sources.append(ROOT/'tools/native_enemy_helpers_avr.S')
    sources.append(ROOT/'tools/native_enemy_action_avr.S')
    sources.append(ROOT/'tools/native_hunter_avr.S')
    sources.append(ROOT/'tools/native_autopilot_avr.S')
    sources.append(ROOT/'tools/native_pterry_ai_avr.S')
    sources.append(ROOT/'tools/native_bird_init_avr.S')
    sources.append(ROOT/'tools/native_object_dispatch_avr.S')
    sources.append(ROOT/'tools/native_game_init_avr.S')
    sources.append(ROOT/'tools/native_messages_avr.S')
    sources.append(ROOT/'tools/native_prediction_avr.S')
    sources.append(ROOT/'tools/native_prediction_probe_avr.S')
    sources.append(ROOT/'tools/native_bird_birth_avr.S')
    sources.append(ROOT/'tools/native_spawn_safety_avr.S')
    sources.append(ROOT/'tools/native_pterry_spawn_avr.S')
    sources.append(ROOT/'tools/native_pterry_process_avr.S')
    sources.append(ROOT/'tools/native_troll_avr.S')
    sources.append(ROOT/'tools/native_wave_transition_avr.S')
    sources.append(ROOT/'tools/native_wave_setup_avr.S')
    sources.append(ROOT/'tools/native_egg_wave_avr.S')
    sources.append(ROOT/'tools/native_es_scheduler_avr.S')
    sources.append(ROOT/'tools/native_es_actions_avr.S')
    sources.append(ROOT/'tools/native_target_avr.S')
    sources.append(ROOT/'tools/native_math_avr.S')
    if args.with_uzenet:sources += [args.uzenet_firmware/'client/un_minimal_avr.S']
    sources += [ROOT/'tools'/name for name in ('native_assets_avr.S','native_entry_avr.S','native_sprite_descriptor_avr.S')]
    sources.append(ROOT/'tools/native_uzebox_input_avr.S')
    sources.append(ROOT/'tools/native_compositor_budget_avr.S')
    sources.append(ROOT/'tools/native_background_count_avr.S')
    sources.append(ROOT/'tools/native_background_visitors_avr.S')
    sources.append(ROOT/'tools/native_background_shift_avr.S')
    sources.append(ROOT/'tools/native_append_cells_avr.S')
    sources.append(ROOT/'tools/native_admit_sprite_avr.S')
    sources.append(ROOT/'tools/native_put_sprite_avr.S')
    sources.append(ROOT/'tools/native_draw_plan_avr.S')
    sources.append(ROOT/'tools/native_plan_sprite_avr.S')
    sources.append(ROOT/'tools/native_object_control_avr.S')
    sources.append(ROOT/'tools/native_view_birds_avr.S')
    sources.append(ROOT/'tools/native_view_actors_avr.S')
    sources.append(ROOT/'tools/native_view_effects_avr.S')
    sources.append(ROOT/'tools/native_view_scene_avr.S')
    sources.append(ROOT/'tools/native_view_shake_avr.S')
    sources.append(ROOT/'tools/native_view_bridge_avr.S')
    sources.append(ROOT/'tools/native_view_background_avr.S')
    sources.append(ROOT/'tools/native_data_avr.S')
    sources.append(ROOT/'tools/native_view_messages_avr.S')
    sources.append(ROOT/'tools/native_view_static_avr.S')
    sources.append(ROOT/'tools/native_view_background_frame_avr.S')
    sources.append(ROOT/'tools/native_prepare_view_avr.S')
    sources.append(ROOT/'tools/native_timing_avr.S')
    sources.append(ROOT/'tools/native_compositor_window_avr.S')
    sources.append(ROOT/'tools/native_tick_avr.S')
    sources.append(ROOT/'tools/native_frame_avr.S')
    sources.append(ROOT/'tools/native_main_avr.S')
    sources.append(ROOT/'tools/native_frontend_mode_avr.S')
    sources.append(ROOT/'tools/native_frontend_gate_avr.S')
    sources.append(ROOT/'tools/native_frontend_lifecycle_avr.S')
    sources.append(ROOT/'tools/native_frontend_draw_avr.S')
    sources.append(ROOT/'tools/native_prediction_control_avr.S')
    sources.append(ROOT/'tools/native_net_preview_avr.S')
    sources.append(ROOT/'tools/native_net_hash_avr.S')
    sources.append(ROOT/'tools/native_net_setup_reply_avr.S')
    sources.append(ROOT/'tools/native_net_transport_avr.S')
    sources.append(ROOT/'tools/native_net_poll_requests_avr.S')
    sources.append(ROOT/'tools/native_net_next_request_avr.S')
    sources.append(ROOT/'tools/native_net_setup_request_avr.S')
    sources.append(ROOT/'tools/native_net_join_request_avr.S')
    sources.append(ROOT/'tools/native_net_join_reply_avr.S')
    sources.append(ROOT/'tools/native_net_join_entry_avr.S')
    sources.append(ROOT/'tools/native_net_room_reply_avr.S')
    sources.append(ROOT/'tools/native_net_early_reply_avr.S')
    sources.append(ROOT/'tools/native_net_score_value_avr.S')
    sources.append(ROOT/'tools/native_net_score_observe_avr.S')
    sources.append(ROOT/'tools/native_net_score_head_avr.S')
    sources.append(ROOT/'tools/native_net_score_fetch_avr.S')
    sources.extend(ROOT/'tools'/name for name in ('native_net_start_avr.S','native_net_lifecycle_avr.S','native_net_pump_avr.S','native_net_score_row_avr.S'))
    sources.append(ROOT/'tools/native_background_init_avr.S')
    sources.append(ROOT/'tools/native_palette_avr.S')
    sources.append(ROOT/'tools/native_net_accessors_avr.S')
    # Keep flag polling within RCALL range as packed accessors grow.
    sources.append(ROOT/'tools/native_wait_vsync_avr.S')
    sources.append(ROOT/'tools/native_net_barrier_avr.S')
    sources.append(ROOT/'tools/native_score_lifecycle_avr.S')
    sources.append(ROOT/'tools/native_uart_tx_avr.S')
    sources.append(ROOT/'tools/native_net_score_requests_avr.S')
    sources.append(ROOT/'tools/native_compact_hud_avr.S')
    sources.append(ROOT/'tools/native_hud_lives_avr.S')
    sources.append(ROOT/'tools/native_hud_score_digits_avr.S')
    sources.append(ROOT/'tools/native_score_popup_avr.S')
    sources.append(ROOT/'tools/native_net_queries_avr.S')
    sources.append(ROOT/'tools/native_net_inputs_avr.S')
    sources.append(ROOT/'tools/native_net_step_avr.S')
    sources.append(ROOT/'tools/native_net_complete_avr.S')
    sources.append(ROOT/'tools/native_packed_code_avr.S')
    sources.append(ROOT/'tools/native_nmi_sfx_avr.S')
    sources.append(ROOT/'tools/native_schedule_sfx_avr.S')
    sources.append(ROOT/'tools/native_chat_avr.S')
    sources += [args.kernel/'joustStartup.S',args.kernel/'joustControllers8.s',args.kernel/'videoMode13/joustTintCell.s',args.kernel/'videoMode13/joustSpriteSlots.s',args.kernel/'videoMode13/joustNormalCell.s',args.kernel/'videoMode13/joustProcessSprites.s']
    sources += [shadow / name for name in ('uzeboxVideoEngineCore.s', 'uzeboxSoundEngineCore.s')]
    sources.append(args.kernel/'joustVideoMode.S')
    # Keep the foreground RX reader near the beginning of the text segment.
    sources.insert(0,ROOT/'tools/native_packed_ram_writer_avr.S')
    sources.insert(0,ROOT/'tools/native_uart_rx_avr.S')
    if any(source.suffix not in ('.S','.s') for source in sources):
        raise SystemExit('The native ROM accepts only assembly translation units')
    elf = build / 'JOUST78.elf'
    def link_profile(count):
        profile = [flag if not flag.startswith('-DRAM_TILES_COUNT=') else f'-DRAM_TILES_COUNT={count}' for flag in common]
        objects = []
        for source in sources:
            obj = build / (source.stem + '.o')
            run([cc, *profile, '-x', 'assembler-with-cpp', '-c', source, '-o', obj])
            objects.append(obj)
        data_start=(0x800100+256+count*32+((args.screen_lines+7)//8)*20+1+1)&~1
        run([cc, '-mmcu=atmega644', '-Wl,--gc-sections,--relax,-Map=' + str(build / 'JOUST78.map'),
             f'-Wl,--section-start=.data={data_start:#x}',
             '-T', linkscript, *objects, '-o', elf])
        symbols = run([shutil.which('avr-nm'), '-n', elf])
        bg = next(int(line.split()[0],16) for line in symbols.splitlines() if line.split()[-1:] == ['JoustUzeboxTileBankBg'])
        if bg != 0x200:
            raise SystemExit('Mode 13 flash and RAM tile bases must both be 0x200')
        for table in ('PaletteStandardToExtendedTable','PaletteExtendedToStandardTable'):
            address=next(int(line.split()[0],16) for line in symbols.splitlines() if line.split()[-1:]==[table])
            if address & 255:raise SystemExit(f'{table} must be page aligned for AVR span assembly')
        if args.with_uzenet:
            remap=next(int(line.split()[0],16) for line in symbols.splitlines() if line.split()[-1:] == ['JoustUzeboxTileBankBgRemap'])
            if ((remap+32)&255)>192:raise SystemExit('Chat font lookup crosses a flash page')
        end = next(int(line.split()[0],16) & 0xffff for line in symbols.splitlines() if line.split()[-1:] == ['_end'])
        return 0x1100 - end

    stack_available = link_profile(args.ram_tiles)
    if auto_tiles:
        args.ram_tiles = min(88, args.ram_tiles + (stack_available - args.stack_reserve) // 32)
        stack_available = link_profile(args.ram_tiles)
        if args.ram_tiles < 88 and not 0 <= stack_available - args.stack_reserve < 32:
            raise SystemExit('Automatic tile sizing left an unexpected SRAM remainder')
    run([shutil.which('avr-objcopy'), '-O', 'ihex', '-R', '.eeprom', elf, build / 'JOUST78.hex'])
    report = run([shutil.which('avr-size'), '-A', elf])
    (build / 'size.txt').write_text(report)
    (build / 'video_config.h').write_text(f'#define NATIVE_SCREEN_LINES {args.screen_lines}u\n#define NATIVE_RAM_TILES {args.ram_tiles}u\n#define NATIVE_PRESENT_INTERVAL 2u\n#define NATIVE_STACK_RESERVE {args.stack_reserve}u\n#define NATIVE_PIXEL_START 328u\n#define NATIVE_PIXEL_CYCLES 9u\n#define JOUST_PACKED_BIRD_FLAGS 1\n#define JOUST_TRIM_TITLE_RAM 1\n#define NATIVE_DIRECT_OBJECTS 1\n')
    fixed_bytes = 4096 - stack_available - args.ram_tiles * 32
    (build / 'sram_budget.txt').write_text(f'Fixed SRAM: {fixed_bytes} bytes\nRAM tiles: {args.ram_tiles} x 32 = {args.ram_tiles * 32} bytes\nStack space: {stack_available} bytes\nRequired stack reserve: {args.stack_reserve} bytes\nUnused after reserve: {stack_available - args.stack_reserve} bytes\n')
    print(f'SRAM budget: {args.ram_tiles} RAM tiles ({args.ram_tiles * 32} bytes), {stack_available} bytes left for stack (minimum {args.stack_reserve})')
    print(f'Native build: {build / "JOUST78.hex"}; 160x{args.screen_lines}, {args.ram_tiles} RAM tiles, {args.stack_reserve}-byte minimum stack reserve')

if __name__ == '__main__': main()



