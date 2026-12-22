"""Build the native AVR presenter, with hard flash/SRAM/stack-budget checks.

Requires avr-gcc/avr-size/avr-objcopy on PATH. All generated kernel files and
objects stay in this demo; the shared Uzebox kernel is read, never modified.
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
    parser.add_argument('--uzenet-firmware',type=Path,default=ROOT.parents[2]/'uzenet-master/custom-firmware')
    parser.add_argument('--screen-lines', type=int, default=184)
    parser.add_argument('--max-sprites', type=int, default=38)
    parser.add_argument('--kernel', type=Path, default=ROOT.parents[1] / 'kernel')
    parser.add_argument('--build-dir', type=Path, default=ROOT / 'default/native')
    parser.add_argument('--toolchain', type=Path)
    parser.add_argument('--network-build',type=int,default=2,help='UzeNet development compatibility revision (v1 starts at 1; increment for published incompatible ROMs)')
    args = parser.parse_args()
    if not 1 <= args.network_build <= 0xffffffff:parser.error('network build must fit a nonzero 32-bit ID')
    args.stack_reserve=256 if args.stack_reserve=='auto' else int(args.stack_reserve)
    args.kernel = args.kernel.resolve()
    args.uzenet_firmware=args.uzenet_firmware.resolve()
    auto_tiles = args.ram_tiles == 'auto'
    try:
        args.ram_tiles = 8 if auto_tiles else int(args.ram_tiles)
    except ValueError:
        parser.error('RAM tile count must be auto or an integer between 8 and 88')
    if not 8 <= args.ram_tiles <= 88:
        parser.error('RAM tile count must be between 8 and 88')
    if not 256 <= args.stack_reserve <= 2048:
        parser.error('Stack reserve must be 256..2048 bytes')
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
              '#define JOUST_UZEBOX_GENERATED_MODE13_COLOR_COUNT 15u',
              f'#define JOUST_BG_GREY {map_ntsc_color(9)}u',f'#define JOUST_BG_GOLD {map_ntsc_color(0x14)}u']
    empty_tiles=[]
    coverage_names=[]
    work_names=[]
    for name, start, end in bank_names:
        match = re.search(r'\b' + name + r'\[\][^{]*\{(.*?)\};', generated, re.S)
        if not match: raise SystemExit(f'Missing generated bank: {name}')
        body = re.sub(r'/\*.*?\*/', '', match[1], flags=re.S)
        values = [int(v, 16) for v in re.findall(r'0x([0-9A-Fa-f]+)', body)]
        if len(values) < end: raise SystemExit(f'Generated bank is shorter than expected: {name}')
        data = values[start:end]
        if name == 'JoustUzeboxTileBankBg':
            # Native views use ROM scenery, lava heights and live glyphs.
            # Legacy generic platforms/shakes are never emitted by this view.
            for tile in (*range(1,4),*range(5,9),*range(17,32)):
                data[tile*32:(tile+1)*32]=[0]*32
            for tile in unused_scene:
                start=(96+tile-23)*32
                data[start:start+32]=[0]*32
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
            print(f'{name}: {len(remap)} source tiles, {len(unique)} unique tiles')
            if name=='JoustUzeboxTileBankBg':
                packed.append('static const unsigned char JoustNativeBgPatches[][4] PROGMEM = {'+','.join('{'+','.join(map(str,p))+'}' for p in patches)+'};')
            if name=='JoustUzeboxTileBankBg' and len(unique)>128:raise SystemExit('Native background bank exceeds 128 flash tiles')
            if name!='JoustUzeboxTileBankBg' and len(unique)>64:raise SystemExit('Native sprite bank exceeds 64 tiles; high index bits encode spawn tint')
            if name != 'JoustUzeboxTileBankBg':empty_tiles.append(255)
            if name != 'JoustUzeboxTileBankBg':
                coverage_names.append(name+'Coverage')
                work_names.append(name+'Work')
                coverage=[]
                work=[]
                for tile in unique:
                    masks=[]
                    for row in range(8):
                        mask=0
                        for x in range(8):
                            if (tile[row*4+x//2] >> (4*(x&1))) & 15 != 15: mask |= 1<<x
                        masks.append(mask)
                    coverage.extend(masks)
                    costs=[]
                    for odd in (0,1):
                        partial=sum(((mask<<odd)>>(2*j)&3) in (1,2) for mask in masks for j in range(4+odd))
                        costs.append(2+sum(mask!=0 for mask in masks)+(partial+3)//4)
                    assert 0<=costs[1]-costs[0]+2<8 and costs[0]<32
                    work.append(costs[0]|((costs[1]-costs[0]+2)<<5))
                packed.append(f'static const unsigned char {name}Coverage[] PROGMEM = {{'+','.join(map(str,coverage))+'};')
                packed.append(f'static const unsigned char {name}Work[] PROGMEM = {{'+','.join(map(str,work))+'};')
            data=[pixel for tile in unique for pixel in tile]
            if name=='JoustUzeboxTileBankBg':
                # Glyph codes after Z are unused; keep UI glyph indices stable.
                assert len(set(remap[81:96]))==1 and remap[81]==remap[0]
                remap=remap[:81]+remap[96:]
            packed.append(f'static const unsigned char {name}Remap[] PROGMEM = {{')
            packed.append(', '.join(str(index) for index in remap)+'};')
        storage = '__attribute__((section(".joust_bg_tiles"), aligned(1)))' if name == 'JoustUzeboxTileBankBg' else 'JOUST_UZEBOX_ASSET_PROGMEM'
        packed.append(f'static const unsigned char {name}[] {storage} = {{')
        packed += [', '.join(f'0x{v:02X}' for v in data[i:i+16]) + ',' for i in range(0, len(data), 16)]
        packed.append('};')
    packed.append('static const unsigned char *const JoustNativeSpriteRemaps[] __attribute__((section(".joust_title_tail"))) = {JoustUzeboxTileBankActorsRemap, JoustUzeboxTileBankRidersEggsRemap, JoustUzeboxTileBankLargeEffectsRemap, JoustUzeboxTileBankHudRemap};')
    packed.append('static const unsigned char JoustNativeEmptyTiles[] PROGMEM = {'+', '.join(map(str,empty_tiles))+'};')
    packed.append('const unsigned char *const JoustNativeCoverage[] __attribute__((section(".joust_title_tail"),used,externally_visible)) = {'+','.join(coverage_names)+'};')
    packed.append('static const unsigned char *const JoustNativeWork[] __attribute__((section(".joust_title_tail"))) = {'+','.join(work_names)+'};')
    (shadow / 'joust_native_asset_banks.h').write_text('\n'.join(packed) + '\n')
    palette_header=(args.kernel/'videoMode13/paletteTable.h').read_text()
    for table in ('PaletteStandardToExtendedTable','PaletteExtendedToStandardTable'):
        palette_header=palette_header.replace(f'{table}[] PROGMEM',f'{table}[] __attribute__((section(".joust_palette_tables"),aligned(256),used,externally_visible))')
    # PaletteEncodingTable[0..224] equals PaletteExtendedToStandardTable[0..224] & 0xF,
    # and entry 225 is 0x0. Append that final 0x00 so SetPalette/SetPaletteColor reuse
    # PaletteExtendedToStandardTable without duplicating 226 bytes in flash.
    palette_header=palette_header.replace('\t0x0E\n};', '\t0x0E,0x00\n};', 1)
    (shadow/'videoMode13/paletteTable.h').write_text(palette_header)
    shutil.copyfile(ROOT/'tools/native_mode13_span_avr.h',shadow/'videoMode13/native_mode13_span_avr.h')
    # Stock extended-palette blitting ignores sprite flip flags. Add that
    # support to a local copy, including partial cells at unaligned positions.
    video = (args.kernel / 'videoMode13/videoMode13.c').read_text()
    begin = video.index('\tvoid BlitSpriteExtended(')
    end = video.index('\n\t/*', begin)
    video = video[:begin] + (ROOT / 'tools/native_mode13_blit.c').read_text() + video[end:]
    # VRAM itself maps destinations to RAM slots. The completed composition
    # persists for the following logic field, so no restore list is needed.
    restore_begin = video.index('\tvoid RestoreBackground(){')
    restore_end = video.index('\n\tvoid SetSpriteVisibility', restore_begin)
    video = video[:restore_begin] + video[restore_end:]
    video = video.replace('ProcessSprites();', '/* Native main owns foreground composition. */', 1)
    process_begin=video.index('\tvoid ProcessSprites(){')
    process_end=video.index('\n\t#if SCROLLING == 1',process_begin)
    video=video[:process_begin]+(ROOT/'tools/native_mode13_compositor.c').read_text()+video[process_end:]
    video = video.replace('PaletteEncodingTable[i]', 'PaletteExtendedToStandardTable[i]')
    (shadow / 'videoMode13/videoMode13.c').write_text(video)
    (shadow / 'uzeboxVideoEngine.c').write_text((args.kernel / 'uzeboxVideoEngine.c').read_text())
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
    core = core[:non_scrolling] + core[non_scrolling:].replace('ldi r16,SCREEN_TILES_V*TILE_HEIGHT;', 'ldi r16,FRAME_LINES;', 1)
    # Hold VRAM/RAM tiles across the logic field. Replace the stock restore-
    # index prolog by its nonzero-tile timing, preserving scanline alignment.
    prolog = core.index('\t;Refresh ramtiles indexes', non_scrolling)
    prolog_end = core.index('\t; Non-scrolling mode uses', prolog)
    core = core[:prolog] + '\tWAIT r16,7*MAX_RAMTILES+5\n\tWAIT r16,7*MAX_RAMTILES+4\n\n' + core[prolog_end:]
    core = core.replace('call RestoreBackground', '/* RAM composition persists; no automatic restoration. */')
    core = core.replace('\nBlitSprite:\n', '\n.section .text.BlitSprite\nBlitSprite:\n')
    core = re.sub(r'^.*ram_tiles_restore:.*\n', '', core, flags=re.M)
    core = core.replace('.global ram_tiles_restore', '')
    video = re.sub(r'^.*extern struct BgRestoreStruct ram_tiles_restore\[\];.*\n', '', video, flags=re.M)
    (shadow / 'videoMode13/videoMode13.c').write_text(video)
    # Video storage starts at fixed SRAM addresses, but its reset value is
    # zero. Clear it at startup instead of carrying 2 KB of zeros in flash.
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
        inputs=[ROOT/'joust_native.c',ROOT/'joust_frontend.c',ROOT/'joust_frontend.h',ROOT/'joust_net.c',ROOT/'joust_net.h',ROOT/'joust_uzebox_input.c']
        inputs+=sorted((ROOT/'src').glob('*.c'))+sorted((ROOT/'include').glob('*.h'))
        inputs+=[args.uzenet_firmware/'client/un_minimal_avr.S',args.uzenet_firmware/'client/un_minimal.h',args.uzenet_firmware/'include/un_wire.h']
        for source in inputs:digest.update(source.read_bytes().replace(b'\r\n',b'\n'))
        digest.update(str((args.screen_lines,args.max_sprites)).encode())
        (shadow/'joust_network_compat.h').write_text('#define JOUST_NET_COMPAT_BYTES '+','.join(map(str,args.network_build.to_bytes(4,'little')))+'\n')
        (build/'network-source-sha256.txt').write_text(digest.hexdigest()+'\n')
    (shadow/'soundMixerNull.s').write_text(null_mixer)
    # The shared script deliberately supports larger MCUs. Restrict this
    # project's copy to the 644 and reserve its 4 KB bootloader region.
    script = (args.kernel / 'uzebox_linkscript.x').read_text()
    script = script.replace('ORIGIN = 0, LENGTH = 128K', 'ORIGIN = 0, LENGTH = 60K')
    script = script.replace('ORIGIN = 0x800060, LENGTH = 0xffa0', 'ORIGIN = 0x800100, LENGTH = 4K')
    script=script.replace('    *(.uze_data_origin)','')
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
    # Non-scrolling Mode 13 shares the base page of flash and SRAM tiles.
    # Both start at byte address 0x200 (LPM and LD address separate spaces).
    script = script.replace('KEEP(*(.vectors))', 'KEEP(*(.vectors))\n    KEEP(*(.joust_title_rom))\n    KEEP(*(.joust_title_tail))\n    . = 0x200;\n    KEEP(*(.joust_bg_tiles))\n    __joust_bg_end = .;\n    KEEP(*(.joust_bg_tail))\n    __joust_bg_tail_end = .;\n    . = ALIGN(256);\n    KEEP(*(.joust_palette_tables))')
    script=script.replace('*(.text.*)','KEEP(*(.joust_name_text))\n    *(.text.*)')
    script += '\nASSERT(ADDR(.text) == 0, "Joust vectors must start at zero");\n'
    script += '\nASSERT(__data_load_end <= 60K, "Joust flash overlaps bootloader");\n'
    script += 'ASSERT(__joust_bg_tail_end <= ((__joust_bg_end + 255) / 256) * 256, "Background alignment gap exhausted");\n'
    script += '\nASSERT(ram_tiles == 0x800200, "Mode 13 RAM tiles must start at SRAM 0x200");\n'
    script += 'ASSERT((palette & 255) == 0, "Mode 13 palette must align to 256 bytes");\n'
    script += 'ASSERT(__data_start >= __joust_video_end, "Video SRAM overlaps initialized data");\n'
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
    definitions['WITH_UZENET']=args.with_uzenet
    if args.with_uzenet:definitions.update(UART=2,UART_RX_BUFFER_SIZE=32,UART_TX_BUFFER_SIZE=8)
    # Let LTO discard unused file-scope kernel scratch variables. GCC 7.3
    # retains them with -fno-toplevel-reorder, overflowing the SRAM budget.
    # Required video addresses are fixed by assembly/linker assertions above.
    # Avoid compiler-generated switch-value arrays in SRAM, and keep enums
    # byte-sized throughout the whole program, including the kernel.
    common = ['-mmcu=atmega644', '-Os', '-flto', '-std=gnu99', '-fsigned-char',
              '-fno-tree-switch-conversion', '-fshort-enums', '-fmerge-all-constants','-fno-inline-small-functions','-fno-split-wide-types',
              '-ffunction-sections', '-fdata-sections',
              '-Wall', '-Wextra', '-mcall-prologues', '-fstack-usage', *[f'-D{k}={v}' for k, v in definitions.items()],
              *['-I' + str(p) for p in (ROOT, ROOT / 'include', ROOT / 'uzebox', ROOT / 'generated', shadow, args.kernel)]]
    common+=['-I'+str(args.uzenet_firmware/folder) for folder in ('client','include')]
    sources = [p for p in sorted((ROOT / 'src').glob('*.c')) if p.name not in ('main.c', 'hsc.c','frontend.c')]
    sources += [ROOT/'joust_frontend.c',ROOT/'joust_net.c']
    if args.with_uzenet:sources += [args.uzenet_firmware/'client/un_minimal_avr.S']
    sources += [ROOT / 'joust_native.c', ROOT / 'joust_uzebox_input.c', ROOT / 'uzebox/joust_uzebox_assets.c']
    sources += [args.kernel / 'uzeboxCore.c']
    sources += [shadow / name for name in ('uzeboxVideoEngineCore.s', 'uzeboxSoundEngineCore.s')]
    sources += [shadow / 'uzeboxVideoEngine.c']
    elf = build / 'JOUST78.elf'
    def link_profile(count):
        profile = [flag if not flag.startswith('-DRAM_TILES_COUNT=') else f'-DRAM_TILES_COUNT={count}' for flag in common]
        objects = []
        for source in sources:
            obj = build / (source.stem + '.o')
            flags = ['-x', 'assembler-with-cpp'] if source.suffix == '.s' else []
            run([cc, *profile, *flags, '-c', source, '-o', obj])
            objects.append(obj)
        data_start=(0x800100+256+count*32+((args.screen_lines+7)//8)*20+1+1)&~1
        run([cc, '-mmcu=atmega644', '-Os', '-flto', '-fno-inline-small-functions', '-fmerge-all-constants', '-mcall-prologues', '-Wl,--gc-sections,--relax,-Map=' + str(build / 'JOUST78.map'),
             f'-Wl,--section-start=.data={data_start:#x}',
             '-T', linkscript, *objects, '-o', elf])
        symbols = run([shutil.which('avr-nm'), '-n', elf])
        bg = next(int(line.split()[0],16) for line in symbols.splitlines() if line.split()[-1:] == ['JoustUzeboxTileBankBg'])
        if bg != 0x200:
            raise SystemExit('Mode 13 flash and RAM tile bases must both be 0x200')
        for table in ('PaletteStandardToExtendedTable','PaletteExtendedToStandardTable'):
            address=next(int(line.split()[0],16) for line in symbols.splitlines() if line.split()[-1:]==[table])
            if address & 255:raise SystemExit(f'{table} must be page aligned for AVR span assembly')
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
    (build / 'video_config.h').write_text(f'#define NATIVE_SCREEN_LINES {args.screen_lines}u\n#define NATIVE_RAM_TILES {args.ram_tiles}u\n#define NATIVE_PRESENT_INTERVAL 2u\n#define NATIVE_STACK_RESERVE {args.stack_reserve}u\n#define NATIVE_PIXEL_START 299u\n#define NATIVE_PIXEL_CYCLES 9u\n')
    fixed_bytes = 4096 - stack_available - args.ram_tiles * 32
    (build / 'sram_budget.txt').write_text(f'Fixed SRAM: {fixed_bytes} bytes\nRAM tiles: {args.ram_tiles} x 32 = {args.ram_tiles * 32} bytes\nStack space: {stack_available} bytes\nRequired stack reserve: {args.stack_reserve} bytes\nUnused after reserve: {stack_available - args.stack_reserve} bytes\n')
    print(f'SRAM budget: {args.ram_tiles} RAM tiles ({args.ram_tiles * 32} bytes), {stack_available} bytes left for stack (minimum {args.stack_reserve})')
    print(f'Native build: {build / "JOUST78.hex"}; 160x{args.screen_lines}, {args.ram_tiles} RAM tiles, {args.stack_reserve}-byte minimum stack reserve')

if __name__ == '__main__': main()
