#!/usr/bin/env python3
"""Build the Mode 13 sprite-first variant from original-ROM atlas conversions.

Only the established BG and palette converters are retained. The old sprite,
cell-damage, deferred-pixel and staged-composite pipeline is not linked.
"""
import json
from hashlib import sha256
from pathlib import Path
from rom import ROOT, chr_pixels, write_if_changed
from generate_native_tiles import generate as directory
from tile_encoding import pair_tables


def generate():
    directory()
    d=ROOT/'data/ram13'
    vertices=(ROOT/'data/mode13/vertices.bin').read_bytes()
    # Palette entries 226..253 can be borrowed only while no encoded pixel
    # indexes them. Valid pairs use 0..224 (+1); the black guard uses 254/255.
    assert all(v<=224 or v==254 for v in (ROOT/'data/mode13/rom-tiles.bin').read_bytes())
    masks={height:[sum(1<<i for i in range(height) if 16<=y+1+i<112 or 120<=y+1+i<216) if y<239 else 0 for y in range(256)] for height in (8,16)}
    assert all(masks[16][y]==masks[8][y]|(masks[8][(y+8)&255]<<8) for y in range(256))
    write_if_changed(d/'admit8.bin',bytes(masks[8]))
    packed_pairs=bytes(vertices[i] | (vertices[i+1]<<4) if i<225 else 0 for i in range(256))
    assert bytes(v&15 for v in packed_pairs)==vertices
    write_if_changed(d/'packed.bin',packed_pairs)
    write_if_changed(d/'pairmask.bin',bytes((15 if i&3==0 else 0) | (240 if i>>2==0 else 0) for i in range(16)))
    write_if_changed(d/'reverse.bin',bytes(((i&3)<<6)|((i&12)<<2)|((i&48)>>2)|((i&192)>>6) for i in range(256)))
    # $EF23's overlays use these original $916A records at x=24, y=16/120.
    # Retention fingerprints are extracted data, never replacement artwork.
    prg=(ROOT/'data/source/prg.bin').read_bytes();hud=bytearray()
    for address in (0xef01,0xef12):
        record=prg[address-0x8000:address-0x8000+17]
        assert record[16]==0x80
        for slot in range(4):
            dx,dy,attr,tile=record[slot*4:slot*4+4]
            assert (dx,dy)==(slot*8,0)
            hud.extend((tile,attr))
    write_if_changed(d/'hud-match.bin',bytes(hud))
    # Original 2bpp tile size is retained. Interleave the two planes at build
    # time so four consecutive source pixels fit one byte, least pixel first.
    planar=(ROOT/'data/source/chr.bin').read_bytes();packed=bytearray()
    for tile in range(512):
        for y in range(8):
            lo,hi=planar[tile*16+y],planar[tile*16+y+8]
            pixels=[((lo>>(7-x))&1)|(((hi>>(7-x))&1)<<1) for x in range(8)]
            row=bytes(sum(pixels[g*4+i]<<(2*i) for i in range(4)) for g in range(2))
            assert [((row[x//4]>>(2*(x%4)))&3) for x in range(8)]==pixels
            packed.extend(row)
    assert len(packed)==len(planar)==8192
    write_if_changed(d/'chr-packed2.bin',bytes(packed))
    # Bank zero stays direct for normal gameplay sprites. Bank one uses exact
    # two-byte row patterns and nine-bit indices, keeping all source pixels
    # resident while recovering executable flash for native renderer work.
    bank1=packed[4096:];rows=[];indices=[];lookup={}
    for p in range(0,len(bank1),2):
        row=bytes(bank1[p:p+2])
        if row not in lookup:lookup[row]=len(rows);rows.append(row)
        indices.append(lookup[row])
    assert len(rows)<=512 and len(indices)==2048
    bank1_low=bytes(i&255 for i in indices)
    bank1_high=bytes(sum((indices[t*8+y]>>8)<<y for y in range(8)) for t in range(256))
    bank1_rows=b''.join(rows)
    assert b''.join(rows[bank1_low[i]|(((bank1_high[i//8]>>(i&7))&1)<<8)]
                    for i in range(2048))==bank1
    write_if_changed(d/'chr-bank1-low.bin',bank1_low)
    write_if_changed(d/'chr-bank1-high.bin',bank1_high)
    write_if_changed(d/'chr-bank1-rows.bin',bank1_rows)
    # Stock Mode13 extended sprite input: two color nibbles per byte, with
    # $F transparent. This complete local-color atlas is a verified build
    # intermediate. The resident representation retains its compact indices.
    native4=bytearray()
    for tile in range(512):
        for row in range(8):
            pixels=[(packed[tile*16+row*2+x//4]>>(2*(x%4)))&3 for x in range(8)]
            native4.extend((a or 15)|((b or 15)<<4) for a,b in zip(pixels[::2],pixels[1::2]))
    assert len(native4)==16384
    write_if_changed(d/'chr-native4.bin',bytes(native4))
    # Guarded codebooks for common native identity triples. The identity
    # values are format-policy choices, not replacement artwork. All other
    # runtime palette mappings use the complete native conversion fallback.
    encode,_=pair_tables();native_maps=bytearray()
    native_keys=((2,0,5),(0,0,5))
    for key in native_keys:
        native_maps.extend(key);colors=(0,*key)
        for behind in (False,True):
            for code in range(16):
                left,right=code&3,code>>2
                value=colors[left]|(colors[right]<<4)
                native_maps.append(encode[value] if left and right and not behind else value)
    write_if_changed(d/'native-pair-maps.bin',bytes(native_maps))
    # Reserve eight existing ROM tile slots for the original fixed overlays.
    # They use backdrop/colour14/white; runtime checks the exact source records,
    # palette availability, admission, overlap and uniform original backdrop.
    atlas=bytearray((ROOT/'data/mode13/rom-tiles.bin').read_bytes())
    # Reserve contiguous background IDs for all ten original clock digits.
    # Existing digit slots take the most frequent displaced patterns; only
    # the seven least frequent tail patterns fall back to exact RAM conversion.
    ids=(ROOT/'data/mode13/bg-identities.bin').read_bytes()
    pixels=chr_pixels(planar)
    clock_patterns=[]
    for tile in range(256+0x30,256+0x3a):
        assert set(pixels[tile])=={0,2}
        values=pixels[tile] # All four native BG palettes map 0/2 to 0/2.
        clock_patterns.append(bytes(encode[a|(b<<4)] for a,b in zip(values[::2],values[1::2])))
    old_catalog=[bytes(atlas[i*32:(i+1)*32]) for i in range(183)]
    first=173
    digit_slots=[i for i,p in enumerate(old_catalog[:first]) if p in clock_patterns]
    frequencies=json.loads((ROOT/'data/mode13/manifest.json').read_text())['keys']
    displaced=sorted(range(first,183),key=lambda i:(-frequencies[i]['frequency'],i))
    for slot,replacement in zip(digit_slots,displaced):
        atlas[slot*32:(slot+1)*32]=old_catalog[replacement]
    atlas[first*32:183*32]=b''.join(clock_patterns)
    assert len(set(clock_patterns))==10 and len(digit_slots)==3
    for slot,tile in enumerate(hud[::2]):
        values=[]
        for y in range(8):
            values.extend((0,14,2,0)[(packed[tile*16+y*2+x//4]>>(2*(x%4)))&3] for x in range(8))
        assert all(((packed[tile*16+y*2+x//4]>>(2*(x%4)))&3)!=3 for y in range(8) for x in range(8))
        atlas[(183+slot)*32:(184+slot)*32]=bytes(encode[a|(b<<4)] for a,b in zip(values[::2],values[1::2]))
    write_if_changed(d/'rom-tiles.bin',atlas)
    catalog={bytes(atlas[i*32:(i+1)*32]):64+i for i in range(183)}
    keys=bytearray()
    for k in range(2048):
        values=[ids[(k&3)*4+p] for p in pixels[k>>2]]
        pattern=bytes(encode[a|(b<<4)] for a,b in zip(values[::2],values[1::2]))
        keys.append(catalog.get(pattern,255))
    masks=b''.join(sum(1<<v for v in {
        vertices[c+j] for c in atlas[i*32:(i+1)*32] for j in (0,1)
    }).to_bytes(2,'little') for i in range(191))
    write_if_changed(d/'rom-masks.bin',masks)
    unique_masks=list(dict.fromkeys(masks[i:i+2] for i in range(0,len(masks),2)))
    mask_index=bytes(unique_masks.index(masks[i:i+2]) for i in range(0,len(masks),2))
    assert b''.join(unique_masks[i] for i in mask_index)==masks
    write_if_changed(d/'mask-index.bin',mask_index)
    write_if_changed(d/'mask-values.bin',b''.join(unique_masks))
    keys=bytes(keys)
    groups=list(dict.fromkeys(keys[i:i+4] for i in range(0,len(keys),4)))
    assert len(groups)<=256
    write_if_changed(d/'key-groups.bin',bytes(groups.index(keys[i:i+4]) for i in range(0,len(keys),4)))
    write_if_changed(d/'key-values.bin',b''.join(groups))
    has3=bytearray(64)
    for tile in range(512):
        if any(planar[tile*16+y]&planar[tile*16+y+8] for y in range(8)):
            has3[tile//8]|=1<<(tile%8)
    write_if_changed(d/'source-color3.bin',has3)
    write_if_changed(d/'hud-cells.bin',b''.join(bytes(((0xa00+(slot//4)*12*29+1+slot%4)&255,
        ((0xa00+(slot//4)*12*29+1+slot%4)>>8),247+slot)) for slot in range(8)))
    write_if_changed(d/'band-color3.inc',''.join(f'    sts palette+{i},r18\n' for i,v in enumerate(vertices[:226]) if v==3))
    source=(ROOT/'data/native-tiles/render.S').read_text()
    header=source[:source.index('.section .text.spy_m13_render')]
    header=header.replace('#define WORK SPY_M13_ZP','#include "ram13_config.h"\n#define WORK SPY_M13_ZP')
    header=header.replace('.Lencode: .incbin "../data/mode13/encode.bin"','.set .Lencode,spy_m13_encode')
    header=header.replace('.Lvertices: .incbin "../data/mode13/vertices.bin"','.set .Lvertices,spy_r13_packed')
    header=header.replace('../data/mode13/rom-tiles.bin','../data/ram13/rom-tiles.bin')
    header=header.replace('.Lmasks: .incbin "../data/mode13/rom-masks.bin"',
        '.Lmasks: .incbin "../data/ram13/mask-index.bin"\n.Lmask_values: .incbin "../data/ram13/mask-values.bin"')
    header=header.replace('../data/native-tiles/key-groups.bin','../data/ram13/key-groups.bin')
    header=header.replace('../data/native-tiles/key-values.bin','../data/ram13/key-values.bin')
    # Only logical source OAM alternates physical backing; snapshots/maps do not.
    read_marker='    ldi r23,hi8(\\address)\n'
    header=header.replace(read_marker,read_marker+"#ifdef SPY_OAM_PINGPONG\n    .if \\address == 0x10200\n    lds r25,spy_oam_swap\n    eor r23,r25\n    .endif\n#endif\n",1)
    header += '''.section .bss
spy_r13_bg_pending: .skip 1
.global spy_r13_bg_update,spy_r13_palette_update
.set spy_r13_bg_update,.Lbg_changed
.set spy_r13_palette_update,.Lpal_dirty
#ifdef SPY_R13_JOBS
.global spy_r13_job_phase,spy_r13_job_control,spy_r13_job_mask,spy_r13_job_count
.set spy_r13_job_phase,spy_m13_map_dirty
.set spy_r13_job_control,spy_m13_map_dirty+1
.set spy_r13_job_mask,spy_m13_map_dirty+2
.set spy_r13_job_count,spy_m13_map_dirty+3
#endif
'''

    helpers=source[source.index('/* Direct original CHR/palette key lookup'):source.index('/* Publish only live tile bytes')]
    helpers=helpers.replace('''    lsl r30
    rol r31
    ldi r20,lo8(.Lmasks)
    ldi r21,hi8(.Lmasks)
    add r30,r20
    adc r31,r21
''','''    ldi r20,lo8(.Lmasks)
    ldi r21,hi8(.Lmasks)
    add r30,r20
    adc r31,r21
    lpm r30,Z
    clr r31
    lsl r30
    rol r31
    ldi r20,lo8(.Lmask_values)
    ldi r21,hi8(.Lmask_values)
    add r30,r20
    adc r31,r21
''')
    helpers=helpers.replace('    ldi r30,lo8(.Lvertices)\n    ldi r31,hi8(.Lvertices)\n    add r30,r16\n    adc r31,r1\n    lpm r18,Z',
        '    mov r30,r16\n    ldi r31,hi8(.Lvertices)\n    lpm r18,Z\n    andi r18,15')
    helpers=helpers.replace('    ldi r18,1\n    mov r2,r18\n.Lbg_row:', '    ldi r18,2\n    mov r2,r18\n.Lbg_row:')
    helpers=helpers.replace('.Lbackground:\n', '.Lbackground:\n#ifdef SPY_R13_JOBS\n    sts spy_m13_bg_dirty,r1\n    ldi r18,SPY_R13_BG_ROWS_PER_SERVICE\n    sts WORK+232,r18\n#endif\n    sts spy_r13_bg_alias_conflict,r1\n')
    helpers=helpers.replace('.Lbg_key:\n', '.Lbg_key:\n    call spy_r13_check_bg_key\n')
    # Only original columns 2..29 reach the approved cropped display. Do not
    # allocate RAM patterns or account palette identities for invisible cells.
    helpers=helpers.replace('    clr r3\n.Lbg_cell:', '    ldi r18,2\n    mov r3,r18\n.Lbg_cell:')
    # Background construction owns WORK until the later palette/OAM reload.
    # Row/attributes use 64..103, tile buffers use 256..319, map output 320..
    # Keep all 64 source keys in the otherwise idle 104..231 bytes. This avoids
    # an SPI transaction for every candidate in every cell's key search.
    key_pointer='''    mov r26,r17
    clr r27
    lsl r26
    rol r27
    subi r26,lo8(-(WORK+104))
    sbci r27,hi8(-(WORK+104))
'''
    begin=helpers.index('    mov r22,r17',helpers.index('.Lram_key_search:'))
    end=helpers.index('    cp r18,r8',begin)
    helpers=helpers[:begin]+key_pointer+'    ld r18,X+\n    ld r19,X\n'+helpers[end:]
    begin=helpers.index('    sts WORK+288,r8',helpers.index('.Ldedup_new:'))
    end=helpers.index('    inc r6',begin)
    helpers=helpers[:begin]+key_pointer+'    st X+,r8\n    st X,r9\n'+helpers[end:]
    helpers=helpers.replace('    breq .Lpalette_compatible\n.Lpalette_incompatible:',
        '    breq .Lpalette_compatible\n    lds r18,spy_r13_bg_alias_conflict\n    tst r18\n    breq .Lpalette_compatible\n.Lpalette_incompatible:')
    # Colour 3 varies between the room bands. Sprite colours must not borrow
    # that identity when the two source values differ, even if BG does not use it.
    helpers=helpers.replace('    cp r18,r12\n    M13_breq .Lcolor_found',
        '''    cp r18,r12
    brne .Lnot_matching_color
    cpi r16,3
    brne .Lmatched_stable_color
    lds r18,WORK+3
    lds r19,WORK+7
    cp r18,r19
    brne .Lnot_matching_color
.Lmatched_stable_color:
    rjmp .Lcolor_found
.Lnot_matching_color:''')
    helpers=helpers.replace('    ldi r17,16\n.Lsprite_color:',
        '''    lds r18,WORK+3
    lds r19,WORK+7
    cp r18,r19
    breq .Lband_color_reserved
    ori r10,8
.Lband_color_reserved:
    ldi r17,16
.Lsprite_color:'''.replace('    ori r10,8','    ldi r18,8\n    or r10,r18'))
    helpers=helpers.replace('    WRITE SPY_M13_SPRITE_MAP,48,16\n',
        '''    sts spy_r13_hud_color_ready,r1
    lds r18,WORK+26
    lds r19,WORK+2
    cp r18,r19
    brne .Lhud_color_done
    lds r18,WORK+25
    sbrs r11,6
    rjmp .Lhud_color_available
    lds r19,WORK+46
    cp r18,r19
    brne .Lhud_color_done
.Lhud_color_available:
    sts WORK+46,r18
    ldi r18,1
    sts spy_r13_hud_color_ready,r18
.Lhud_color_done:
    WRITE SPY_M13_SPRITE_MAP,48,16
    lds r20,.Lused
    lds r21,.Lused+1
    ldi r24,1
    ldi r22,lo8(SPY_R13_PALETTE_USED)
    ldi r23,hi8(SPY_R13_PALETTE_USED)
    call SpiRamWriteU16
    lds r18,WORK+35
    rcall .Lband_dac
    sts spy_r13_band_stage,r18
    lds r18,WORK+3
    lds r19,WORK+7
    cp r18,r19
    breq .Lband_same_color
    mov r18,r19
    rjmp .Lband_lower_dac
.Lband_same_color:
    lds r18,WORK+35
.Lband_lower_dac:
    rcall .Lband_dac
    sts spy_r13_band_stage+1,r18
''')
    helpers+='''
.Lband_dac:
    andi r18,63
    sbrc r5,0
    andi r18,48
    ldi r30,lo8(.Ldac)
    ldi r31,hi8(.Ldac)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    ret
#ifdef SPY_R13_JOBS
.Lclock_prepare:
    ldi r18,lo8(.Lclock_cells)
    mov r12,r18
    ldi r18,hi8(.Lclock_cells)
    mov r13,r18
    WP r28,r29,0
    ldi r16,6
.Lclock_prepare_cell:
    movw r30,r12
    lpm r22,Z+
    lpm r23,Z+
    lpm r26,Z+
    lpm r27,Z+
    movw r12,r30
    ld r18,X
    subi r18,SPY_R13_CLOCK_FIRST
    cpi r18,10
    brsh .Lclock_fallback
    ldi r24,1
    call SpiRamReadU8
    subi r24,0x30
    cpi r24,10
    brsh .Lclock_fallback
    subi r24,lo8(-SPY_R13_CLOCK_FIRST)
    st Y+,r24
    dec r16
    brne .Lclock_prepare_cell
    WRITE SPY_R13_JOB_REGS,0,6
    sts spy_m13_bg_dirty,r1
    ldi r18,2
    sts .Lbg_changed,r18
    clr r24
    ret
.Lclock_fallback:
    ldi r24,1
    ret
.Lclock_cells:
    /* Original NT row/column -> cropped native background map address. */
    .word 0x5079,vram+52, 0x507b,vram+54, 0x507c,vram+55
    .word 0x5219,vram+400,0x521b,vram+402,0x521c,vram+403
#endif
'''
    begin=helpers.index('.Lbg_mapped:');end=helpers.index('/* Source tile row',begin)
    helpers=helpers[:begin]+'''.Lbg_mapped:
    WP r26,r27,320
    add r26,r3
    adc r27,r1
    st X,r24
    inc r3
    ldi r18,30
    cp r3,r18
    M13_brlo .Lbg_cell
    ldi r18,2
    mov r3,r18
    rcall .Lmap_address
    ldi r24,1
    ldi r18,255
    sts WORK+350,r18
    WP r20,r21,322
    ldi r18,29
    clr r19
    call SpiRamWriteFrom
    inc r2
    ldi r18,14
    cp r2,r18
    brne .Lbg_not_separator
    inc r2
.Lbg_not_separator:
    ldi r18,27
    cp r2,r18
    M13_brsh .Lbg_done
#ifdef SPY_R13_JOBS
    lds r18,render_lines_count
    tst r18
    breq .Lcontinue_background
    lds r18,WORK+232
    dec r18
    sts WORK+232,r18
    brne .Lcontinue_background
    call spy_r13_job_save
    ldi r24,1
    ldi r22,lo8(SPY_R13_JOB_REGS)
    ldi r23,hi8(SPY_R13_JOB_REGS)
    ldi r20,2
    clr r21
    ldi r18,16
    clr r19
    call SpiRamWriteFrom
    ldi r18,1
    sts spy_r13_job_phase,r18
    /* Discard only .Lbackground/.Lbg_resume's private return. The public
     * SPARSE frame remains intact and restores the native game caller. */
    pop r0
    pop r0
    clr r24
    rjmp .Lreturn
.Lcontinue_background:
#endif
    rjmp .Lbg_row
.Lbg_done:
    sts spy_r13_bg_pending,r6
    clr r24
    ret
'''+helpers[end:]
    begin=helpers.index('    mov r22,r2',helpers.index('spy_m13_map_address:'))
    end=helpers.index('.Lblank_tile:',begin)
    helpers=helpers[:begin]+"""    mov r22,r2
    subi r22,2
    cpi r22,12
    brlo .Lcompact_row
    dec r22
.Lcompact_row:
    ldi r18,29
    mul r22,r18
    movw r22,r0
    clr r1
    add r22,r3
    adc r23,r1
    subi r22,lo8(-(SPY_M13_BG_MAP-2))
    sbci r23,hi8(-(SPY_M13_BG_MAP-2))
    ret
"""+helpers[end:]
    front='''.section .text.spy_m13_render,"ax",@progbits
.global spy_m13_render
spy_m13_render:
    /* Standalone calls always validate their own inputs. Only the scheduler's
     * immediate post-preflight entry may consume a successful warm check. */
    sts spy_r13_preflight_ready,r1
.global spy_r13_render_preflight
spy_r13_render_preflight:
    SPARSE_ENTER
#ifdef SPY_R13_JOBS
    lds r18,spy_r13_job_phase
    cpi r18,1
    brne .Ljob_start
    lds r18,spy_m13_bg_dirty
    tst r18
    brne .Ljob_restart
    lds r18,spy_r13_job_control
    cp r18,r24
    brne .Ljob_restart
    lds r18,spy_r13_job_mask
    cp r18,r22
    brne .Ljob_restart
    call spy_r13_job_load
    ldi r24,1
    ldi r22,lo8(SPY_R13_JOB_REGS)
    ldi r23,hi8(SPY_R13_JOB_REGS)
    ldi r20,2
    clr r21
    ldi r18,16
    clr r19
    call SpiRamReadInto
    ldi r18,SPY_R13_BG_ROWS_PER_SERVICE
    sts WORK+232,r18
    rcall .Lbg_resume
    rjmp .Lbg_ready
.Lbg_resume:
    rjmp .Lbg_row
.Ljob_restart:
    ldi r18,1
    sts spy_m13_bg_dirty,r18
.Ljob_start:
    sts spy_r13_job_control,r24
    sts spy_r13_job_mask,r22
#endif
    mov r4,r24
    mov r5,r22
    sts .Lbg_changed,r1
    sts .Lpal_dirty,r1
    lds r18,spy_r13_preflight_ready
    sts spy_r13_preflight_ready,r1
    tst r18
    breq .Lnormal_validation
#ifdef SPY_R13_JOBS
    call spy_r13_job_snapshot
#endif
    READ 0x10200,0,256
    rjmp .Loam_changed
.Lnormal_validation:
    mov r18,r5
    andi r18,224
    M13_breq .Lsupported
    ldi r24,1
    rjmp .Lreturn
.Lsupported:
    lds r18,spy_m13_valid
    tst r18
    M13_breq .Lcold
    lds r18,.Lcontrol
    cp r18,r4
    lds r18,.Lmask
    cpc r18,r5
    M13_brne .Lcold
    lds r18,spy_m13_bg_dirty
    tst r18
    M13_breq .Lbg_ready
#ifdef SPY_R13_JOBS
    cpi r18,2
    brne .Lcold
    mov r18,r4
    andi r18,17
    cpi r18,16                /* bank1, first nametable */
    brne .Lcold
    sbrs r5,3
    rjmp .Lcold
    rcall .Lclock_prepare
    tst r24
    breq .Lbg_ready
#endif
.Lcold:
    ldi r18,1
    sts .Lbg_changed,r18
    rcall .Lbackground
    tst r24
    M13_brne .Lreturn
.Lbg_ready:
#ifdef SPY_R13_JOBS
    call spy_r13_job_snapshot
#endif
    lds r18,spy_m13_valid
    tst r18
    M13_breq .Lnew_palette
    lds r18,.Lmask
    eor r18,r5
    sbrc r18,0
    rjmp .Lnew_palette
    READ SPY_PPU_PALETTE,0,32
    READ SPY_M13_PALETTE,32,50
    WP r26,r27,0
    WP r30,r31,32
    ldi r18,32
.Lcompare_palette:
    ld r19,X+
    ld r20,Z+
    cp r19,r20
    brne .Lnew_palette
    dec r18
    brne .Lcompare_palette
    lds r18,.Lused
    lds r19,WORK+80
    cp r18,r19
    brne .Lnew_palette
    lds r18,.Lused+1
    lds r19,WORK+81
    cp r18,r19
    brne .Lnew_palette
    lds r18,spy_r13_bg_alias_conflict
    tst r18
    breq .Lpalette_ready
    lds r18,WORK+3
    lds r19,WORK+7
    cp r18,r19
    breq .Lpalette_ready
.Lnew_palette:
    ldi r18,1
    sts .Lpal_dirty,r18
    rcall .Lpalette
    tst r24
    M13_brne .Lreturn
.Lpalette_ready:
    READ SPY_PPU_PALETTE,0,32
    WRITE SPY_M13_PALETTE,0,32
    ldi r24,1
    ldi r22,lo8(SPY_M13_SPRITE_MAP)
    ldi r23,hi8(SPY_M13_SPRITE_MAP)
    ldi r20,lo8(spy_r13_colors)
    ldi r21,hi8(spy_r13_colors)
    ldi r18,16
    clr r19
    call SpiRamReadInto
    READ 0x10200,0,256
    lds r18,.Lbg_changed
    lds r19,.Lpal_dirty
    or r18,r19
    brne .Loam_changed
    clr r16
.Lcompare_oam:
    ldi r24,1
    mov r22,r16
    ldi r23,hi8(SPY_M13_PREV_OAM)
    WP r20,r21,256
    ldi r18,32
    clr r19
    call SpiRamReadInto
    WP r26,r27,0
    add r26,r16
    adc r27,r1
    WP r30,r31,256
    ldi r18,32
.Lcompare_oam_byte:
    ld r19,X+
    ld r20,Z+
    cp r19,r20
    brne .Loam_changed
    dec r18
    brne .Lcompare_oam_byte
    subi r16,lo8(-32)
    brne .Lcompare_oam
    /* Unchanged OAM/background/palette: retain the complete RAM picture. */
#ifdef SPY_R13_JOBS
    ldi r18,3
    sts spy_r13_job_phase,r18
#else
    rcall .Lfresh_blank
#endif
    clr r24
    rjmp .Lreturn
.Loam_changed:
    WRITE SPY_M13_PREV_OAM,0,256
#ifndef SPY_R13_JOBS
    mov r24,r4
    call spy_r13_prepare
#endif
    mov r24,r4
    lds r22,.Lbg_changed
    lds r18,.Lpal_dirty
    or r22,r18
    call spy_r13_hud_prepare
#ifdef SPY_R13_JOBS
    mov r24,r4
    call spy_r13_prepare
    /* Freeze only masks. OAM is already in PREV; publication streams both. */
    ldi r24,1
    ldi r22,lo8(SPY_R13_JOB_WORK+256)
    ldi r23,hi8(SPY_R13_JOB_WORK+256)
    ldi r20,lo8(WORK+256)
    ldi r21,hi8(WORK+256)
    ldi r18,64
    sbrc r4,5
    ldi r18,128
    clr r19
    call SpiRamWriteFrom
#endif
    /* All SPI preparation runs while the previous complete field repeats.
     * Start destructive RAM blits only after a fresh end-of-visible-field.
     */
#ifdef SPY_R13_JOBS
    lds r18,render_lines_count
    tst r18
    brne .Lqueue_picture
    rcall .Lpublish
    rjmp .Lreturn
.Lqueue_picture:
    ldi r18,2
    sts spy_r13_job_phase,r18
    clr r24
    rjmp .Lreturn
.global spy_r13_publish_job
spy_r13_publish_job:
    call spy_compact_source_enter
    push r4
    push r5
    lds r4,spy_r13_job_control
    lds r5,spy_r13_job_mask
    rcall .Lpublish
    pop r5
    pop r4
    jmp spy_compact_source_leave
#else
    rcall .Lfresh_blank
#endif
.Lpublish:
.global spy_r13_publish_begin,spy_r13_publish_done
spy_r13_publish_begin:
    ldi r18,1
    sts spy_m13_commit_active,r18
    lds r18,.Lbg_changed
#ifdef SPY_R13_JOBS
    cpi r18,2
    breq .Lpublish_clock
#endif
    tst r18
    breq .Lpublish_palette
    sts spy_r13_restore_count,r1
    lds r18,spy_r13_bg_pending
    sts spy_m13_bg_count,r18
    tst r18
    breq .Lpublish_map
    ldi r19,32
    mul r18,r19
    movw r18,r0
    clr r1
    ldi r24,1
    ldi r22,lo8(SPY_M13_STAGE)
    ldi r23,hi8(SPY_M13_STAGE)
    ldi r20,lo8(ram_tiles)
    ldi r21,hi8(ram_tiles)
    call SpiRamReadInto
.Lpublish_map:
    ldi r24,1
    ldi r22,lo8(SPY_M13_BG_MAP)
    ldi r23,hi8(SPY_M13_BG_MAP)
    ldi r20,lo8(vram)
    ldi r21,hi8(vram)
    ldi r18,lo8(29*24)
    ldi r19,hi8(29*24)
    call SpiRamReadInto
    ldi r28,lo8(vram+29*24)
    ldi r29,hi8(vram+29*24)
    ldi r18,29
    ldi r19,255
.Lpad_bottom:
    st Y+,r19
    dec r18
    brne .Lpad_bottom
#ifdef SPY_R13_JOBS
    rjmp .Lpublish_palette
.Lpublish_clock:
    /* The native map is restored to background IDs after every field.
     * Update just these cells before the next sprite pass records restores.
     * The SPI full map remains the last full-build snapshot and is replaced
     * completely on the next full build; no incremental job reads it. */
    READ SPY_R13_JOB_REGS,(SPY_R13_SCRATCH-WORK),6
    ldi r30,lo8(.Lclock_cells+2)
    ldi r31,hi8(.Lclock_cells+2)
    ldi r28,lo8(SPY_R13_SCRATCH)
    ldi r29,hi8(SPY_R13_SCRATCH)
    ldi r16,6
.Lclock_publish_cell:
    lpm r26,Z+
    lpm r27,Z+
    ld r18,Y+
    st X,r18
    adiw r30,2
    dec r16
    brne .Lclock_publish_cell
#endif
.Lpublish_palette:
    lds r18,.Lpal_dirty
    tst r18
    breq .Ldraw
    ldi r24,1
    ldi r22,lo8(SPY_M13_STAGE+2048)
    ldi r23,hi8(SPY_M13_STAGE+2048)
    ldi r20,lo8(palette)
    ldi r21,hi8(palette)
    clr r18
    ldi r19,1
    call SpiRamReadInto
.Ldraw:
    mov r24,r4
    mov r22,r5
    call spy_r13_sprites
    sts spy_m13_commit_active,r1
    tst r24
#ifdef SPY_R13_JOBS
    breq .Lpublication_ok
    ret
.Lpublication_ok:
#else
    M13_brne .Lreturn
#endif
    lds r18,spy_r13_free
    sts spy_m13_count,r18
    ldi r18,1
    sts spy_m13_valid,r18
    sts .Lcontrol,r4
    sts .Lmask,r5
#ifdef SPY_R13_JOBS
    sts spy_r13_job_phase,r1
#else
    sts spy_m13_bg_dirty,r1
#endif
spy_r13_publish_done:
    clr r24
#ifdef SPY_R13_JOBS
    ret
#endif
.Lreturn:
    sts spy_m13_status,r24
    SPARSE_LEAVE
#ifndef SPY_R13_JOBS
.Lfresh_blank:
    lds r18,render_lines_count
    tst r18
    breq .Lblank_ready
    lds r18,sync_flags
    andi r18,0xfe
    sts sync_flags,r18
    ldi r24,1
    clr r25
    call WaitVsync
.Lblank_ready:
    ret
#endif
'''
    front=front.replace('.Ldraw:\n', '''    lds r18,spy_r13_band_stage
    sts spy_r13_band_live,r18
    lds r18,spy_r13_band_stage+1
    sts spy_r13_band_live+1,r18
.Ldraw:
''')
    tables='''.global spy_r13_last_control,spy_r13_last_mask
.set spy_r13_last_control,.Lcontrol
.set spy_r13_last_mask,.Lmask
'''
    write_if_changed(d/'render.S',header+front+helpers+tables)
    inputs=[ROOT/p for p in ('src/mode13_render.S','data/native-tiles/render.S',
        'tools/generate_ram13.py','tools/tile_encoding.py','data/mode13/vertices.bin',
        'data/mode13/encode.bin','data/mode13/rom-tiles.bin','data/mode13/rom-keys.bin',
        'data/mode13/bg-identities.bin','data/mode13/manifest.json',
        'data/source/chr.bin','data/source/prg.bin')]
    rom_tiles=(d/'rom-tiles.bin').read_bytes()
    solid_end=64
    while solid_end<256 and len(set(rom_tiles[(solid_end-64)*32:(solid_end-63)*32]))==1:
        solid_end+=1
    write_if_changed(d/'solid-prefix.inc',f'/* Exact uniform native tiles, derived from original CHR. */\n.equ SPY_R13_SOLID_END,{solid_end}\n')
    outputs=('admit8.bin','packed.bin','pairmask.bin','reverse.bin','chr-packed2.bin','solid-prefix.inc',
        'chr-bank1-low.bin','chr-bank1-high.bin','chr-bank1-rows.bin',
        'chr-native4.bin','native-pair-maps.bin','hud-match.bin','rom-tiles.bin',
        'key-groups.bin','key-values.bin','rom-masks.bin','mask-index.bin','mask-values.bin','source-color3.bin','hud-cells.bin',
        'band-color3.inc','render.S')
    metadata=dict(width=224,height=196,source_x=[16,240],source_y_bands=[[16,112],[120,216]],
        bottom_padding=4,pixel_scale=[1,1],native_sprite_first=True,spi_pixel_staging=False,
        source_art_changed=False,uniform_native_tile_prefix=[64,solid_end],background_key_scratch=dict(work_offset=104,bytes=128,keys=64,
            lifetime='cold background construction only; overwritten by later palette/OAM reload',
            spi_key_search=False),
        rom_clock=dict(chr_tiles=list(range(304,314)),resident_tile_ids=list(range(237,247)),
            source_chr_file_offsets=[16+32768+tile*16 for tile in range(304,314)],
            guards=['numeric-to-numeric writes only at six original clock cells',
                'no other NT/attribute writes pending','background enabled, bank1, first NT',
                'previous native cells are exact clock patterns','source palette is validated normally'],
            lifetime='six immutable native IDs at SPI 0x19180 until publication',
            ram_tile_allocation=False),
        rom_hud=dict(source_records=[dict(cpu_address=a,rom_file_offset=16+a-0x8000,source_bytes=17)
            for a in (0xef01,0xef12)],fingerprint_layout='tile,attribute for each of four records per viewport',
            fingerprint_bytes=16,source_x=24,source_y=[16,120],resident_tile_ids=list(range(247,255)),
            source_chr_file_offsets=[16+32768+tile*16 for tile in hud[::2]],
            guards=['four unique exact short-sprite records per band and bank zero',
                    'at most four other records intersect either HUD row band',
                    'other records do not intersect HUD pixels; nonfixed records at exact HUD Y reject',
                    'available exact font colour and source white','per-cell original backdrop is source colour zero'],
            fallback='normal RAM blit per rejected cell; replaced background catalog entries expand to RAM'),
        band_palette=dict(identity=3,switch_after_visible_row=95,source_palette_entries=[3,7],
            guard='visible colour-three pixels from palettes 0 and 1 stay in their respective room bands',
            sprite_identity_reserved_when_bands_differ=True,palette_reduction=False),
        sprite_chr=dict(source='data/source/chr.bin',source_layout='NES planar 2bpp',
            resident_layout='bank0 direct packed 2bpp; bank1 exact row dictionary with nine-bit indices',
            original_bytes=8192,resident_bytes=4096+len(bank1_low)+len(bank1_high)+len(bank1_rows),
            bank1_row_patterns=len(rows),bank1_index_bits=9,banks=2,palette_reduction=False),
        native4_intermediate=dict(source_chr_offset=16+32768,bytes=len(native4),transparent_nibble=15,resident=False),
        prebuilt_native_pairs=dict(keys=native_keys,bytes=len(native_maps),resident=False),
        sources={str(p.relative_to(ROOT)):sha256(p.read_bytes()).hexdigest() for p in inputs},
        outputs={name:sha256((d/name).read_bytes()).hexdigest() for name in outputs})
    write_if_changed(d/'manifest.json',json.dumps(metadata,indent=2)+'\n')

if __name__=='__main__':generate()
