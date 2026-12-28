#!/usr/bin/env python3
"""Generate Mode 13 integration from Dig Dug's private kernel copy."""
from pathlib import Path
import re
import argparse

parser=argparse.ArgumentParser()
parser.add_argument('--arcade', action='store_true')
parser.add_argument('--output')
parser.add_argument('--compact-restores',action='store_true')
args=parser.parse_args()

root = Path(__file__).resolve().parents[1]
kernel = root / 'kernel'
out = root / ('arcade/default/generated_kernel' if args.arcade else 'default/generated_kernel')
if args.output:out=root/args.output
out.mkdir(parents=True,exist_ok=True)

def replace_function(text, name, replacement):
    start = text.index('void ' + name + '(')
    opening = text.index('{', start)
    depth, end = 1, opening + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[:start] + replacement + text[end:]

mode = (kernel / 'videoMode13/videoMode13.c').read_text()
mode = replace_function(mode, 'BlitSpriteExtended',
    'void BlitSpriteExtended(u8 sprNo,u8 ramTileIndex,u16 tytx,u16 dydx);')
mode = replace_function(mode, 'ProcessSprites', '#ifdef DD_GAME_DIRECT_ACTORS\n'+(root/'kernel_local/actor_compositor.c').read_text()+'\n#else\n'+(root/'kernel_local/compositor.c').read_text()+'\n#endif')
mode = replace_function(mode, 'RestoreBackground', 'void RestoreBackground(void);')
palette = (kernel/'videoMode13/paletteTable.h').read_text()
palette, count = re.subn(r'(const u8 Palette(?:StandardToExtended|ExtendedToStandard)Table\[\] PROGMEM)',
                        r'\1 __attribute__((aligned(256)))', palette)
if count != 2:
    raise RuntimeError('expected both conversion tables for page alignment')
(out/'dd_palette.h').write_text(palette)
mode = mode.replace('"videoMode13/paletteTable.h"', '"dd_palette.h"')
(out / 'dd_mode.c').write_text(mode)
core = (kernel / 'videoMode13/videoMode13core.s').read_text()
if args.compact_restores:
    core=core.replace('.space RAM_TILES_COUNT * 3','.space SPRITE_RAM_TILES_COUNT * 3',1)
# Keep palette and map page-aligned before a variable-size packed tile pool.
a=core.index('	; Ramtiles must be located')
b=core.index('\n.section .bss',a)
legacy=core[a:b]
core=core[:a]+"""
#ifdef DD_GAME_PACKED_RAM
palette: .space 256
vram: .space VRAM_SIZE
overlay_vram:
vram_guard: .space 1
    .balign 256
    .section .uze_tiles,"aw",@nobits
    .balign 32
ram_tiles: .space RAM_TILES_COUNT * 32
#else
"""+legacy+"\n#endif\n"+core[b:]
# Only this game's lean build omits unreferenced font/overlay and banks2/3.
core=core.replace('sprites_tile_banks:    .space 8', 'sprites_tile_banks:\n#ifndef DD_GAME_STATIC_BANKS\n    .space 4\n#endif\n#ifndef DD_GAME_LEAN_KERNEL\n    .space 4\n#endif',1)
core=core.replace('font_tile_index:       .space 1', '#ifndef DD_GAME_LEAN_KERNEL\nfont_tile_index:       .space 1',1)
core=core.replace('overlay_tile_bank:     .space 1', 'overlay_tile_bank:     .space 1\n#endif',1)
non_scrolling = core.index('; Mode 13 with NO scrolling')
start = core.index('render_tile_line:', non_scrolling)
end = core.index('TIMER1_OVF_vect:', start)
core = core[:start] + (root / 'kernel_local/renderer.s').read_text() + '\n' + core[end:]
if args.arcade:
    # The entire 224x288 world stays in linear VRAM. Change only the initial
    # row pointer and fine Y; the packed six-cycle pixel loop stays identical.
    start=core.index('; Mode 13 with NO scrolling')
    end=core.index('render_tile_line:',start)
    block=core[start:end]
    block=block.replace('WAIT r16,38+15','WAIT r16,38+15-13',1)
    marker='\tmovw r8,YL'
    at=block.index(marker)
    at=block.index('\tclr r0',at)+len('\tclr r0')
    block=block[:at]+'''
    ; DD_ARCADE_CAMERA: 13 cycles, balanced by the entry wait above.
    lds r16,arcade_camera_y
    mov r22,r16
    andi r22,7
    lsr r16
    lsr r16
    lsr r16
    ldi r17,VRAM_TILES_H
    mul r16,r17
    add YL,r0
    adc YH,r1
    clr r1
'''+block[at:]
    block=block.replace('\tclr r22','\tnop ; fine Y was loaded from arcade_camera_y',1)
    fixed_hud='''
#ifdef DD_GAME_FIXED_HUD
    lds r16,arcade_render_scene
    sbrs r16,0
    rjmp dd_no_hud_scene
    lds r16,arcade_camera_y
    cpi r16,16
    brsh dd_no_hud_camera
dd_scrolling_hud:
    ; HUD occupies world Y8..15. Preserve only the visible suffix.
    ldi YL,lo8(vram+56)
    ldi YH,hi8(vram+56)
    movw r8,YL
    clr r6
    ldi r17,16
    sub r17,r16
    mov r14,r17
    rjmp dd_hud_scanline
dd_no_hud_scene:
    WAIT r19,10
    rjmp next_tile_line
dd_no_hud_camera:
    WAIT r19,6
    rjmp next_tile_line
dd_hud_scanline:
    rcall hsync_pulse
    WAIT r19,72
    ldi YL,lo8(arcade_hud_pointers)
    ldi YH,hi8(arcade_hud_pointers)
    rcall render_hud_line
    WAIT r19,65
    dec r10
    inc r22
    dec r14
    breq dd_hud_done
    nop
    rjmp dd_hud_scanline
dd_hud_done:
    movw YL,r8
    mov r22,r6
#endif
'''
    block=block.replace('WAIT r16,38+15-13','#ifdef DD_GAME_FIXED_HUD\n    WAIT r16,38+15-13-17\n#else\n    WAIT r16,38+15-13\n#endif',1)
    block=block.replace('next_tile_line:',fixed_hud+'\nnext_tile_line:',1)
    core=core[:start]+block+core[end:]
    core+='\n#ifdef DD_GAME_FIXED_HUD\n'+(root/'kernel_local/hud_renderer.s').read_text()+'\n#endif\n'
# VRAM uses bit 7 for ROM tiles. The legacy GetTile incorrectly subtracts
# the RAM allocation (56), shifting every gameplay terrain query by 72.
start = core.index('GetTile:')
end = core.index('SetPaletteColorAsm:', start)
block = core[start:end]
block, count = re.subn(r'subi r24,RAM_TILES_COUNT', 'subi r24,128', block)
if count != 2:
    raise RuntimeError('GetTile ROM-index decode no longer matches expected kernel')
core = core[:start] + block + core[end:]
# The application uses the packed blitters. Keep the stock 8-bit routine in
# its own section so --gc-sections can omit it instead of retaining it with
# the scanline engine and CopyTileToRam.
core = core.replace('\nBlitSprite:\n', '\n.section .text.dd_legacy_blit\nBlitSprite:\n', 1)
core=core.replace('\t.align 1', '#ifndef DD_GAME_LEAN_KERNEL\n    .align 1\n#endif')
core = '.global sprites, sprites_tile_banks, ram_tiles, tile_table_hi, ram_tiles_restore\n' + core
(out / 'dd_core.s').write_text(core)
for source, include, target in (
    ('uzeboxVideoEngine.c', 'VMODE_C_SOURCE', 'dd_mode.c'),
    ('uzeboxVideoEngineCore.s', 'VMODE_ASM_SOURCE', 'dd_core.s')):
    wrapper = (kernel / source).read_text()
    if source=='uzeboxVideoEngineCore.s':
        wrapper=wrapper.replace('\t.align 1', '#ifndef DD_GAME_LEAN_KERNEL\n    .align 1\n#endif')
        # No mouse/extended-controller path is linked. Initialization also
        # omits these unused words; the final2 map-padding bytes hold frame time.
        for name in ('joypad1_status_hi','joypad2_status_hi'):
            pattern=rf'{name}:\s*\.space 1\s*\.space 1'
            wrapper,n=re.subn(pattern, '#ifndef DD_GAME_LEAN_KERNEL\n\g<0>\n#endif',wrapper,count=1)
            if n!=1:raise RuntimeError('missing high controller word '+name)
        wrapper=wrapper.replace('post_vsync_user_callback: .space 2 ;pointer to function', '#ifndef DD_GAME_LEAN_KERNEL\npost_vsync_user_callback: .space 2 ;pointer to function\n#endif',1)
        start=wrapper.index('\t;process user post callback')
        end=wrapper.index('\t#if SNES_MOUSE',start)
        wrapper=wrapper[:start]+'#ifndef DD_GAME_LEAN_KERNEL\n'+wrapper[start:end]+'#else\n    WAIT r19,8 ; same empty callback cycles\n#endif\n'+wrapper[end:]

    wrapper, count = re.subn(r'#include\s+' + include, '#include "' + target + '"', wrapper)
    if count != 1:
        raise RuntimeError('cannot replace wrapper include: ' + source)
    (out / source).write_text(wrapper)
print('Generated Dig Dug local packed-pair Mode 13 kernel')
