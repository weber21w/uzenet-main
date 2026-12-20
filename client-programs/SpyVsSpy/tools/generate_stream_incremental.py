#!/usr/bin/env python3
"""Derive a retained 4bpp cache compositor from the verified native producer.

224 visible rows leave sixteen admission-scratch bytes for two55-slot maps.
Unchanged foreground tiles remain encoded; changed rows redraw from original
BG/CHR/OAM. Palette/control/NT changes retain the complete cold producer path.
"""
from hashlib import sha256
import json
from pathlib import Path
from rom import ROOT,write_if_changed


def generate():
    original=(ROOT/'src/stream_sprites.S').read_text();s=original
    def replace(old,new):
        nonlocal s
        assert s.count(old)==1,old[:100]
        s=s.replace(old,new)
    replace('#define ADMISSION 0x930','#define ADMISSION 0x930\n#define INC_FREE 0xa10\n#define INC_DIRTY 0xa17\n#define INC_CODES 0x1b540')
    replace('spy_stream_guard_code: .skip 1','.global spy_stream_guard_code\nspy_stream_guard_code: .skip 1\n.global spy_stream_incremental_mode\nspy_stream_incremental_mode: .skip 1')
    replace('spy_stream_sprites:\n    .irp','spy_stream_sprites:\n    sts spy_stream_incremental_mode,r1\n    rjmp .Linc_composite_enter\n.global spy_stream_incremental\nspy_stream_incremental:\n    ldi r18,1\n    sts spy_stream_incremental_mode,r18\n    rjmp .Linc_composite_enter\n.global spy_stream_incremental_idle\nspy_stream_incremental_idle:\n    ldi r18,2\n    sts spy_stream_incremental_mode,r18\n.Linc_composite_enter:\n    .irp')
    replace('    clr r13\n    sts spy_stream_cache_used,r13','    lds r13,spy_stream_cache_used\n    lds r18,spy_stream_incremental_mode\n    tst r18\n    brne .Linc_count_ready\n    clr r13\n    sts spy_stream_cache_used,r13\n.Linc_count_ready:')
    replace('    /* Every four packed cells', '    lds r18,spy_stream_incremental_mode\n    tst r18\n    breq .Linc_preflight\n    jmp .Linc_preflight_done\n.Linc_preflight:\n    /* Every four packed cells')
    replace('    FAR_NE .Lpreflight\n    ldi r24,hh8(SPY_PPU_PALETTE)','    FAR_NE .Lpreflight\n.Linc_preflight_done:\n    ldi r24,hh8(SPY_PPU_PALETTE)')
    replace('    ldi r24,lo8(680)\n    ldi r25,hi8(680)','    ldi r24,224\n    clr r25')
    replace('    FAR_NE .Lclear_owners\n    ldi r26,lo8(FG_CODES)', '''    FAR_NE .Lclear_owners
    ldi r26,lo8(OWNERS)
    ldi r27,hi8(OWNERS)
    ldi r24,lo8(440)
    ldi r25,hi8(440)
.Linc_clear_owners:
    st X+,r1
    sbiw r24,1
    brne .Linc_clear_owners
    lds r18,spy_stream_incremental_mode
    tst r18
    breq .Linc_cold_codes
    ldi r24,hh8(INC_CODES)
    ldi r22,lo8(INC_CODES)
    ldi r23,hi8(INC_CODES)
    ldi r20,lo8(FG_CODES)
    ldi r21,hi8(FG_CODES)
    ldi r18,16
    clr r19
    call SpiRamReadInto
    rjmp .Linc_codes_ready
.Linc_cold_codes:
    ldi r26,lo8(FG_CODES)''')
    replace('    sbrs r15,4\n    rjmp .Lencode_tiles', '    lds r18,spy_stream_incremental_mode\n    cpi r18,2\n    FAR_EQ .Lencode_tiles\n    sbrs r15,4\n    rjmp .Lencode_tiles')
    replace('    /* The title has a nonblack', '.Linc_codes_ready:\n    /* The title has a nonblack')
    replace('    ldi r18,240\n    cp r9,r18','    ldi r18,8\n    cp r9,r18\n    FAR_LO .Lnext_sprite_row\n    ldi r18,232\n    cp r9,r18')
    replace('    ldi r26,lo8(ADMISSION)\n    ldi r27,hi8(ADMISSION)\n    add r26,r9','    ldi r26,lo8(ADMISSION-8)\n    ldi r27,hi8(ADMISSION-8)\n    add r26,r9')
    replace('    rcall .Lensure_cell\n    FAIL_IF_ERROR','    rcall .Lensure_cell\n    cpi r24,255\n    FAR_EQ .Lnext_sprite_pixel\n    FAIL_IF_ERROR')
    replace('.Lencode_tile:\n    ldi r17,32', '''.Lencode_tile:
    lds r18,spy_stream_incremental_mode
    tst r18
    breq .Linc_encode_this
    push r26
    push r27
    mov r24,r13
    sub r24,r16
    rcall .Linc_dirty_test
    pop r27
    pop r26
    tst r24
    brne .Linc_encode_this
    adiw r26,32
    rjmp .Linc_encoded
.Linc_encode_this:
    ldi r17,32''')
    replace('    dec r16\n    FAR_NE .Lencode_tile', '.Linc_encoded:\n    dec r16\n    FAR_NE .Lencode_tile')
    replace('.Lbind:\n    rcall .Lbind_palettes', '''.Lbind:
    lds r18,spy_stream_incremental_mode
    tst r18
    brne .Linc_free_ready
    rcall .Linc_initialize_free
.Linc_free_ready:
    call spy_stream_clear_dirty_symbols
    ldi r24,hh8(INC_CODES)
    ldi r22,lo8(INC_CODES)
    ldi r23,hi8(INC_CODES)
    ldi r20,lo8(FG_CODES)
    ldi r21,hi8(FG_CODES)
    ldi r18,16
    clr r19
    call SpiRamWriteFrom
    ldi r24,1
    ldi r22,0x22
    ldi r23,0xb0
    ldi r20,lo8(INC_FREE)
    ldi r21,hi8(INC_FREE)
    ldi r18,7
    clr r19
    call SpiRamWriteFrom
    rcall .Lbind_palettes''')
    replace('    cpi r24,60\n    FAR_HS .Lensure_stale', '''    lds r18,spy_stream_incremental_mode
    tst r18
    breq .Linc_regular_allocation
    cpi r24,60
    brsh .Linc_regular_allocation
    ldi r24,255
    ret
.Linc_regular_allocation:''')
    replace('.Lallocate:\n    mov r12,r13\n    inc r13\n    andi r24,3', '''.Lallocate:
    lds r18,spy_stream_incremental_mode
    tst r18
    breq .Linc_cold_allocate
    push r24
    rcall .Linc_take_free
    cpi r24,255
    brne .Linc_slot_found
    pop r24
    ldi r24,1
    ret
.Linc_slot_found:
    mov r12,r24
    rcall .Linc_dirty_set
    cp r12,r13
    brlo .Linc_high_water
    mov r13,r12
    inc r13
.Linc_high_water:
    pop r24
    rjmp .Linc_allocate_bg
.Linc_cold_allocate:
    mov r12,r13
    inc r13
.Linc_allocate_bg:
    andi r24,3''')
    # Incremental allocation can reuse a hole even when high-water is55.
    replace('    ldi r18,55\n    cp r13,r18\n    FAR_LO .Lallocate', '    lds r18,spy_stream_incremental_mode\n    tst r18\n    FAR_NE .Lallocate\n    ldi r18,55\n    cp r13,r18\n    FAR_LO .Lallocate')
    replace('.Lexisting:\n    mov r12,r24','''.Lexisting:
    mov r12,r24
    lds r18,spy_stream_incremental_mode
    tst r18
    breq .Linc_existing_ready
    rcall .Linc_dirty_test
    tst r24
    brne .Linc_existing_ready
    ldi r24,255
    ret
.Linc_existing_ready:''')
    s+='\n#include "../../../src/stream_incremental_stage.S"\n'
    directory=ROOT/'data/native/stream-incremental';out=directory/'sprites.S'
    write_if_changed(out,s)
    write_if_changed(directory/'manifest.json',json.dumps(dict(generator_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),
        original_sha256=sha256(original.encode()).hexdigest(),output_sha256=sha256(s.encode()).hexdigest(),
        source_visible_rows=[8,232],cache_tiles=55,cold_path_retained=True),indent=2)+'\n')
    return out


if __name__=='__main__':print(generate())
