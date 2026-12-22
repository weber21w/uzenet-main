/* Sample startup runs before the game owns tile SRAM. The resident FAT
 * loader uses a sector at ram_tiles and AudioFat in the sprite workspace. */
#include <avr/io.h>
#include "defines.h"
#include "joust_audio_runtime_config.h"

#include "joust_audio_pack_avr.inc"
#include "joust_synth_pack_avr.inc"

/* Keep the audio state before chat and the mapped gameplay RAM in BSS. */
.section .joust_audio_state,"aw",@nobits
.global joust_audio_voices
.type joust_audio_voices,@object
joust_audio_voices:
    .zero 16
.size joust_audio_voices,.-joust_audio_voices
#if WITH_UZENET
.global joust_audio_enabled
.type joust_audio_enabled,@object
joust_audio_enabled:
    .zero 1
.size joust_audio_enabled,.-joust_audio_enabled
#endif

.macro SPI_WAIT
.Lspi_wait\@:
    in r20,_SFR_IO_ADDR(SPSR)
    sbrs r20,SPIF
    rjmp .Lspi_wait\@
.endm

.macro FILL_FIXED address,value,count
    ldi r26,lo8(\address)
    ldi r27,hi8(\address)
    ldi r24,lo8(\count)
    ldi r25,hi8(\count)
    ldi r18,\value
.Lfill\@:
    st X+,r18
    sbiw r24,1
    brne .Lfill\@
.endm

.macro WAIT_SYNC
.Lsync_wait\@:
    lds r24,sync_phase
    tst r24
    brne .Lsync_wait\@
.endm

.macro SPI_FAST
    ldi r24,(1<<SPE)|(1<<MSTR)
    out _SFR_IO_ADDR(SPCR),r24
    ldi r24,1<<SPI2X
    out _SFR_IO_ADDR(SPSR),r24
.endm

.section .text.JoustAudio_LoadPack,"ax",@progbits
.global JoustAudio_LoadPack
.type JoustAudio_LoadPack,@function
JoustAudio_LoadPack:
    push r16
    push r17
    push r28
    push r29

    /* Packed AVR AudioFat is 23 bytes, with buffer pointer at offset 1. */
    FILL_FIXED sprites,0,23
    ldi r24,lo8(ram_tiles)
    ldi r25,hi8(ram_tiles)
    sts sprites+1,r24
    sts sprites+2,r25
    call JAB_HasLoader
    tst r24
    breq .Lno_loader
    rcall .Lfat_pointer
    call JAB_Init
    tst r24
    brne .Lcard_failed

    /* Set and read back sequential mode before touching the sample RAM. */
    cbi _SFR_IO_ADDR(PORTA),PA4
    ldi r24,1
    rcall .Ltransfer
    ldi r24,0x40
    rcall .Ltransfer
    sbi _SFR_IO_ADDR(PORTA),PA4
    cbi _SFR_IO_ADDR(PORTA),PA4
    ldi r24,5
    rcall .Ltransfer
    clr r24
    rcall .Ltransfer
    sbi _SFR_IO_ADDR(PORTA),PA4
    andi r24,0xc0
    cpi r24,0x40
    brne .Lno_spi
    rcall .Lprogress_begin
    rcall .Lfat_pointer
    call JAB_OpenPack
    tst r24
    breq .Lpack_missing
    clr r16                      /* unsigned sector index */
    clr r17                      /* progress starts at column zero */
.Lread_sector:
    rcall .Lfat_pointer
    call JAB_Read
    tst r24
    brne .Lread_failed
    ldi r24,2
    rcall .Lbegin_sector
    rcall .Lsector_bytes
    ldi r26,lo8(ram_tiles)
    ldi r27,hi8(ram_tiles)
.Lcopy_byte:
    ld r24,X+
    out _SFR_IO_ADDR(SPDR),r24
    SPI_WAIT
    in r0,_SFR_IO_ADDR(SPDR)
    sbiw r28,1
    brne .Lcopy_byte
    sbi _SFR_IO_ADDR(PORTA),PA4
    rcall .Lprogress
    cpi r16,JOUST_AUDIO_LAST_SECTOR
    breq .Lverify_image
    rcall .Lfat_pointer
    call JAB_Next
    tst r24
    brne .Lread_failed
    inc r16
    rjmp .Lread_sector

.Lno_loader:
    ldi r24,1
    rjmp .Lload_done
.Lcard_failed:
    ldi r24,2
    rjmp .Lload_done
.Lno_spi:
    ldi r24,3
    rjmp .Lload_done
.Lpack_missing:
    ldi r24,4
    rjmp .Lload_done
.Lread_failed:
    ldi r24,5
    rjmp .Lload_done

.Lverify_image:
    /* The resident CRC consumes a 16-bit value and one received byte. */
    push r14
    push r15
    clr r14
    clr r15
    clr r16
    ldi r17,10
    ldi r24,3
    rcall .Lbegin_sector
.Lverify_sector:
    rcall .Lsector_bytes
.Lverify_byte:
    clr r24
    out _SFR_IO_ADDR(SPDR),r24
    SPI_WAIT
    in r22,_SFR_IO_ADDR(SPDR)
    movw r24,r14
    call JAB_Crc16
    movw r14,r24
    sbiw r28,1
    brne .Lverify_byte
    rcall .Lprogress
    cpi r16,JOUST_AUDIO_LAST_SECTOR
    breq .Lfinish_verify
    inc r16
    rjmp .Lverify_sector
.Lfinish_verify:
    sbi _SFR_IO_ADDR(PORTA),PA4
    ldi r24,lo8(JOUST_AUDIO_IMAGE_CRC16)
    ldi r25,hi8(JOUST_AUDIO_IMAGE_CRC16)
    cp r14,r24
    cpc r15,r25
    ldi r24,0
    breq .Lverified
    ldi r24,7
.Lverified:
    pop r15
    pop r14
.Lload_done:
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.size JoustAudio_LoadPack,.-JoustAudio_LoadPack

.Lfat_pointer:
    ldi r24,lo8(sprites)
    ldi r25,hi8(sprites)
    ret
.Ltransfer:
    out _SFR_IO_ADDR(SPDR),r24
    SPI_WAIT
    in r24,_SFR_IO_ADDR(SPDR)
    ret
.Lbegin_sector:
    cbi _SFR_IO_ADDR(PORTA),PA4
    rcall .Ltransfer
    clr r24
    sbrc r16,7
    inc r24
    rcall .Ltransfer
    mov r24,r16
    lsl r24
    rcall .Ltransfer
    clr r24
    rjmp .Ltransfer

.Lsector_bytes:
    ldi r28,lo8(512)
    ldi r29,hi8(512)
    cpi r16,JOUST_AUDIO_LAST_SECTOR
    brne .Lsector_counted
    ldi r28,lo8(JOUST_AUDIO_FINAL_BYTES)
    ldi r29,hi8(JOUST_AUDIO_FINAL_BYTES)
.Lsector_counted:
    ret

.Lprogress_begin:
    /* Tiles 16 and 17 are above the sector buffer and below the tile stack. */
    FILL_FIXED ram_tiles+512,0,32
    FILL_FIXED ram_tiles+544,2,32
    ldi r24,255
    sts palette,r24
    sts palette+1,r24
    ldi r24,7
    sts palette+2,r24
    sts palette+3,r24
    FILL_FIXED vram,16,21
    WAIT_SYNC
    ldi r24,FIRST_RENDER_LINE+FRAME_LINES/2
    ldi r22,1
    jmp SetRenderingParameters

.Lprogress:
    /* base + floor((sector + 1) * 10 / sectors). At most ten subtractions. */
    ldi r18,10
    mul r16,r18
    movw r20,r0
    clr r1
    subi r20,lo8(-10)
    sbci r21,hi8(-10)
    ldi r18,lo8(JOUST_AUDIO_LAST_SECTOR+1)
    ldi r19,hi8(JOUST_AUDIO_LAST_SECTOR+1)
    mov r24,r17
.Lprogress_divide:
    sub r20,r18
    sbc r21,r19
    brcs JoustAudio_LoadProgress
    inc r24
    rjmp .Lprogress_divide

.global JoustAudio_LoadProgress
.type JoustAudio_LoadProgress,@function
JoustAudio_LoadProgress:
    ldi r26,lo8(vram)
    ldi r27,hi8(vram)
    clr r18
.Ldraw_progress:
    ldi r19,16
    cp r18,r24
    brsh .Lput_progress
    inc r19
.Lput_progress:
    st X+,r19
    inc r18
    cpi r18,20
    brlo .Ldraw_progress
    ret
.size JoustAudio_LoadProgress,.-JoustAudio_LoadProgress

.section .text.JoustAudio_Init,"ax",@progbits
.global JoustAudio_Init
.type JoustAudio_Init,@function
JoustAudio_Init:
    ldi r24,1
    clr r25
    call WaitVsync
    ldi r24,FIRST_RENDER_LINE
    clr r22
    call SetRenderingParameters
    sbi _SFR_IO_ADDR(PORTA),PA4
    sbi _SFR_IO_ADDR(DDRA),PA4
    sbi _SFR_IO_ADDR(PORTD),PD6
    sbi _SFR_IO_ADDR(DDRD),PD6
    sbi _SFR_IO_ADDR(DDRB),PB7
    sbi _SFR_IO_ADDR(DDRB),PB5
    SPI_FAST
    call JAB_LoadOnTileStack
    sts joust_audio_status,r24

    /* Disable the progress scanline before reclaiming its scratch. */
    WAIT_SYNC
    ldi r24,FIRST_RENDER_LINE
    clr r22
    call SetRenderingParameters
    sbi _SFR_IO_ADDR(PORTA),PA4
    sbi _SFR_IO_ADDR(PORTD),PD6
    SPI_FAST
    out _SFR_IO_ADDR(GPIOR2),r1
    out _SFR_IO_ADDR(GPIOR1),r1
    out _SFR_IO_ADDR(GPIOR0),r1
    ldi r24,255
    sts joust_audio_pending,r24
    sts joust_audio_pending+1,r24
    FILL_FIXED ram_tiles,0,512
    FILL_FIXED vram,128,VRAM_SIZE

    /* No VSYNC flag is posted while render_lines_count is zero. */
    WAIT_SYNC
    ldi r24,FIRST_RENDER_LINE
    ldi r22,FRAME_LINES
    call SetRenderingParameters
    FILL_FIXED joust_audio_voices,0,16
    ldi r24,0x5d
    sts joust_audio_voices+2,r24
    ldi r24,0xa7
    sts joust_audio_voices+10,r24
    ldi r24,255
    sts joust_audio_voices+3,r24
    sts joust_audio_voices+4,r24
    sts joust_audio_voices+11,r24
    sts joust_audio_voices+12,r24
    lds r24,joust_audio_status
    tst r24
    ldi r24,1
    breq .Lbackend_ready
    inc r24
.Lbackend_ready:
    sts joust_audio_enabled,r24
    ret
.size JoustAudio_Init,.-JoustAudio_Init
