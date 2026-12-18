/* Native local input/locomotion diagnostic. Collision/world services pending. */
#include <avr/io.h>
#include <defines.h>
#include "../data/gbc/live/config.inc"
.section .bss
.global live_enabled,live_busy,live_missed,live_frames,gbc_live_presentations
live_enabled: .skip 1
live_busy: .skip 1
live_missed: .skip 1
live_frames: .skip 2
gbc_live_presentations: .skip 2
#include "../data/gbc/live/assets.inc"
.section .text.InitializeVideoMode,"ax",@progbits
.global InitializeVideoMode,VideoModeVsync
InitializeVideoMode:
    sts render_lines_count,r1
VideoModeVsync:
    ret
.section .text.main,"ax",@progbits
.global main,gbc_live_ready,gbc_live_field_done,gbc_live_present_done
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
    ldi r30,lo8(gbc_live_assets)
    ldi r31,hi8(gbc_live_assets)
    ldi r18,lo8(GBC_LIVE_ASSET_BYTES/32)
    mov r12,r18
    ldi r18,hi8(GBC_LIVE_ASSET_BYTES/32)
    mov r13,r18
    ldi r18,lo8(GBC_LIVE_ASSET_SPI_BASE)
    mov r14,r18
    ldi r18,hi8(GBC_LIVE_ASSET_SPI_BASE)
    mov r15,r18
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
    ldi r30,lo8(gbc_live_palette)
    ldi r31,hi8(gbc_live_palette)
    ldi r26,lo8(live_palette)
    ldi r27,hi8(live_palette)
    ldi r18,128
.Lpalette_copy:
    lpm r19,Z+
    st X+,r19
    dec r18
    brne .Lpalette_copy
    ldi r30,lo8(gbc_actor_seeds)
    ldi r31,hi8(gbc_actor_seeds)
    ldi r26,lo8(gbc_actors)
    ldi r27,hi8(gbc_actors)
    ldi r18,128
.Lactor_copy:
    lpm r19,Z+
    st X+,r19
    dec r18
    brne .Lactor_copy
    call gbc_room_video_init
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
    ldi r18,1
    sts gbc_header+7,r18
    call gbc_live_commands
    call gbc_compose_frame
gbc_live_ready:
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
    call gbc_live_service
gbc_live_field_done:
    lds r18,gbc_logic_fields
    sbrc r18,0
    rjmp .Lwait
    ldi r18,1
    sts live_busy,r18
    call gbc_live_commands
    call gbc_compose_frame
    sts live_busy,r1
    lds r24,gbc_live_presentations
    lds r25,gbc_live_presentations+1
    adiw r24,1
    sts gbc_live_presentations,r24
    sts gbc_live_presentations+1,r25
gbc_live_present_done:
    rjmp .Lwait
