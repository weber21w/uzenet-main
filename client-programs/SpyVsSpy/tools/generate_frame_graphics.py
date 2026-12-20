#!/usr/bin/env python3
"""Batch source $916A ROM metasprites into native SPI bursts.

Retain canonical source OAM and source scratch effects. Unusual source counts
and RAM/self-aliasing pointers use the established general implementation.
No source-cycle/intermediate-write ordering is required by the frame contract.
"""
from hashlib import sha256
import json
from pathlib import Path
from rom import ROOT, write_if_changed


BATCH = '''
#include "../data/storage.inc"
#if defined(SPY_RAM13) || defined(SPY_GFX_R13_SCRATCH)
#include "ram13_config.h"
/* Source game work and renderer preparation never execute concurrently.
 * Scanout cannot index these 28 LUT slots with valid encoded pixels. */
.set spy_frame_oam_batch,SPY_R13_SCRATCH
#define SPY_FRAME_BATCH_RECORDS 7
#else
.section .bss
spy_frame_oam_batch: .skip 16
#define SPY_FRAME_BATCH_RECORDS 4
#endif
.section .text.spy_gfx_helpers,"ax",@progbits
.Lmetasprite:
    GET r18,0x7b
    cpi r18,64
    brlo .Lbatch_pointer
    rjmp .Lmetasprite_slow
.Lbatch_pointer:
    GET r18,0x6f
    cpi r18,0x80
    brsh .Lbatch_rom
    rjmp .Lmetasprite_slow
.Lbatch_rom:
    cpi r18,0xff
    brlo .Lbatch_setup
    rjmp .Lmetasprite_slow
.Lbatch_setup:
    GET r18,0x6c
    SET 0x7c,r18
    GET r18,0x6d
    SET 0x7d,r18
    GET r18,0x6e
    SET 0x7f,r18
    GET r18,0x6f
    SET 0x80,r18
    clr r12
    ldi r28,lo8(spy_frame_oam_batch)
    ldi r29,hi8(spy_frame_oam_batch)
.Lbatch_next:
    GET r18,0x7b
    cpi r18,64
    JEQ .Lbatch_end
    tst r12
    brne .Lbatch_loaded
    mov r19,r18
    lsl r18
    lsl r18
    mov r11,r18
    /* Prefetch original records into the output batch, then
     * convert them in place. Limit speculation to remaining OAM capacity.
     * Initial pointer < $FF00 and at most 64-count records bound every read
     * to PRG, including an early terminator and a final partial batch.
     */
    ldi r18,64
    sub r18,r19
    cpi r18,SPY_FRAME_BATCH_RECORDS
    brlo .Lbatch_read_count
    ldi r18,SPY_FRAME_BATCH_RECORDS
.Lbatch_read_count:
    lsl r18
    lsl r18
    GET r22,0x7f
    GET r23,0x80
    subi r22,lo8(0x8000-SPY_SOURCE_PRG_OFFSET)
    sbci r23,hi8(0x8000-SPY_SOURCE_PRG_OFFSET)
    clr r24
    movw r20,r28
    clr r19
    call SpiRamReadInto
.Lbatch_loaded:
    ld r24,Y
    cpi r24,0x80
    JEQ .Lbatch_end
    ldd r16,Y+3
    GET r18,0x7c
    add r24,r18
    std Y+3,r24
    ldd r24,Y+1
    GET r18,0x7d
    add r24,r18
    dec r24
    st Y,r24
    std Y+1,r16
    adiw r28,4
    ldi r18,4
    add r12,r18
    GET r18,0x7f
    GET r19,0x80
    subi r18,lo8(-4)
    sbci r19,hi8(-4)
    SET 0x7f,r18
    SET 0x80,r19
    GET r18,0x7b
    inc r18
    SET 0x7b,r18
    mov r18,r12
    cpi r18,SPY_FRAME_BATCH_RECORDS*4
    JNE .Lbatch_next
    call .Lbatch_flush
    rjmp .Lbatch_next
.Lbatch_end:
    call .Lbatch_flush
    clr r24
    ret
.Lbatch_flush:
    tst r12
    breq .Lbatch_return
    mov r18,r12
    clr r19
    ldi r20,lo8(spy_frame_oam_batch)
    ldi r21,hi8(spy_frame_oam_batch)
    mov r22,r11
    ldi r23,3
    ldi r24,1
#ifdef SPY_OAM_PINGPONG
    call spy_oam_stage_write
#else
    call SpiRamWriteFrom
#endif
    clr r12
    ldi r28,lo8(spy_frame_oam_batch)
    ldi r29,hi8(spy_frame_oam_batch)
.Lbatch_return:
    ret
.Lmetasprite_slow:
'''


SINGLE = """
.Lsingle_sprite:
#ifdef SPY_OAM_PINGPONG
    GET r18,0x7b
    cpi r18,64
    brsh .Lsingle_general
    ldi r26,lo8(spy_frame_oam_batch)
    ldi r27,hi8(spy_frame_oam_batch)
    GET r20,0x6d
    dec r20
    st X+,r20
    GET r20,0x6e
    st X+,r20
    GET r20,0x6f
    st X+,r20
    GET r20,0x6c
    st X,r20
    mov r22,r18
    lsl r22
    lsl r22
    ldi r23,3
    ldi r24,1
    ldi r20,lo8(spy_frame_oam_batch)
    ldi r21,hi8(spy_frame_oam_batch)
    ldi r18,4
    clr r19
    call spy_oam_stage_write
    GET r18,0x7b
    inc r18
    SET 0x7b,r18
    clr r24
    ret
.Lsingle_general:
#endif
"""


def generate():
    source = ROOT / 'src/graphics.S'
    text = source.read_text()
    assert text.count('.Lmetasprite:\n') == 1
    text = text.replace('.Lmetasprite:\n', BATCH)
    start=text.index('.Lpublish_oam:\n')
    end=text.index('/* $90A8',start)
    text=text[:start]+"#ifdef SPY_OAM_PINGPONG\n.Lpublish_oam:\n    jmp spy_oam_swap_publish\n#else\n"+text[start:end]+"#endif\n\n"+text[end:]
    start=text.index('.Lsingle_sprite:\n')
    text=text[:start]+text[start:].replace('.Lsingle_sprite:\n', SINGLE, 1)
    output = ROOT / 'data/frame-game/graphics.S' 
    write_if_changed(output, text)
    write_if_changed(output.with_suffix('.json'), json.dumps(dict(
        generator_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),
        source='src/graphics.S', source_sha256=sha256(source.read_bytes()).hexdigest(),
        output_sha256=sha256(output.read_bytes()).hexdigest(), source_pc=0x916a,
        batch_bytes=16, input_record_read_bytes=4, maximum_input_burst_bytes=16,
        ram13_batch=dict(bytes=28,records=7,address=0x9e2,extra_bss=0),
        input_burst_clamped_to_remaining_oam=True, canonical_oam_retained=True), indent=2)+'\n')
    return {source.resolve(): output}


if __name__ == '__main__':
    generate()
