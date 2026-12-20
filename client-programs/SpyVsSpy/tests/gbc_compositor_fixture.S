/* Source-executed OAM/VRAM trace, native AVR compositor. No native gameplay. */
#include <avr/io.h>
#include <defines.h>
#include "../data/gbc/compositor/config.inc"
.section .bss
.global live_enabled,live_busy,live_missed,live_frames,gbc_pause,gbc_updates,gbc_trace_loop
live_enabled: .skip 1
live_busy: .skip 1
live_missed: .skip 1
live_frames: .skip 2
gbc_pause: .skip 1
gbc_updates: .skip 2
gbc_trace_loop: .skip 1
.section .progmem.gbc_scene,"a",@progbits
gbc_scene_assets: .incbin "../data/gbc/compositor/assets.bin"
gbc_scene_attributes: .incbin "../data/gbc/compositor/attributes.bin"
.section .text.InitializeVideoMode,"ax",@progbits
.global InitializeVideoMode,VideoModeVsync
InitializeVideoMode:
    sts render_lines_count,r1
VideoModeVsync:
    ret
.section .text.main,"ax",@progbits
.global main,gbc_compositor_ready,gbc_compositor_done
main:
    cli
    sbi _SFR_IO_ADDR(PORTA),PA4
    sbi _SFR_IO_ADDR(DDRA),PA4
    ldi r24,(1<<SPE)|(1<<MSTR)
    out _SFR_IO_ADDR(SPCR),r24
    ldi r24,(1<<SPI2X)
    out _SFR_IO_ADDR(SPSR),r24
    cbi _SFR_IO_ADDR(PORTA),PA4
    ldi r24,1
    out _SFR_IO_ADDR(SPDR),r24
    .rept 16
    nop
    .endr
    ldi r24,0x40
    out _SFR_IO_ADDR(SPDR),r24
    .rept 16
    nop
    .endr
    sbi _SFR_IO_ADDR(PORTA),PA4
    ldi r30,lo8(gbc_scene_assets)
    ldi r31,hi8(gbc_scene_assets)
    ldi r18,lo8(GBC_ASSET_BYTES/32)
    mov r12,r18
    ldi r18,hi8(GBC_ASSET_BYTES/32)
    mov r13,r18
    clr r14
    clr r15
.Lupload:
    ldi r26,lo8(gbc_sprite)
    ldi r27,hi8(gbc_sprite)
    ldi r18,32
.Lupload_byte:
    lpm r19,Z+
    st X+,r19
    dec r18
    brne .Lupload_byte
    ldi r24,0
    movw r22,r14
    ldi r20,lo8(gbc_sprite)
    ldi r21,hi8(gbc_sprite)
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
    ldi r18,32
    add r14,r18
    adc r15,r1
    ldi r18,1
    sub r12,r18
    sbc r13,r1
    mov r18,r12
    or r18,r13
    brne .Lupload
    ldi r26,lo8(attributes)
    ldi r27,hi8(attributes)
    ldi r24,lo8(360)
    ldi r25,hi8(360)
.Lattributes:
    lpm r19,Z+
    st X+,r19
    sbiw r24,1
    brne .Lattributes
    ldi r26,lo8(vram)
    ldi r27,hi8(vram)
    ldi r24,lo8(360)
    ldi r25,hi8(360)
    ldi r19,255
.Lmap:
    st X+,r19
    sbiw r24,1
    brne .Lmap
    call gbc_compositor_init
    sts gbc_evictions,r1
    sts gbc_evictions+1,r1
    sts gbc_peak,r1
    call gbc_compose_frame
gbc_compositor_ready:
    ldi r18,1
    sts live_enabled,r18
    ldi r18,144
    sts render_lines_count,r18
    sts sync_flags,r1
    sei
.Lwait:
    lds r18,sync_flags
    sbrs r18,0
    rjmp .Lwait
    andi r18,~SYNC_FLAG_VSYNC
    sts sync_flags,r18
    lds r18,gbc_pause
    tst r18
    brne .Lwait
    lds r18,gbc_frame_index
    inc r18
    cpi r18,GBC_TRACE_FRAMES
    brlo .Lindex
    lds r19,gbc_trace_loop
    tst r19
    brne .Lrewind
    /* Hold the last complete picture after the bounded consecutive trace.
     * An artificial teleport back to frame zero is only a correctness stress. */
    ldi r19,1
    sts gbc_pause,r19
    rjmp .Lwait
.Lrewind:
    clr r18
.Lindex:
    sts gbc_frame_index,r18
    ldi r18,1
    sts live_busy,r18
    call gbc_compose_frame
    sts live_busy,r1
    lds r24,gbc_updates
    lds r25,gbc_updates+1
    adiw r24,1
    sts gbc_updates,r24
    sts gbc_updates+1,r25
gbc_compositor_done:
    rjmp .Lwait
