/* Isolated Mode-3 prototype. Addresses are byte addresses unless pm(). */
#include <avr/io.h>
#ifndef MB_RESIDENT_SLOT
#define MB_RESIDENT_SLOT 0x2000
#endif
#define SLOT MB_RESIDENT_SLOT
.section .vectors,"ax",@progbits
.global __vectors
__vectors:
 jmp MbResidentCold
.rept 12
 jmp MbResidentTrap
.endr
 jmp __vector_13
 jmp MbResidentTrap
.rept 13
 jmp MbResidentTrap
.endr

.section .mbresident.bss,"aw",@nobits
.global free_tile_index,mb_mix,uart_rx_buf,uart_rx_head,uart_rx_tail
.global uart_tx_buf,uart_tx_head,uart_tx_tail
free_tile_index: .skip 1
#if !defined(MB_RESIDENT_MIDI) && !defined(MB_RESIDENT_COPROC)
mb_mix: .skip 44
#endif
uart_rx_buf:
#if MB_NET_TEST
 .skip 64
#else
 .skip 32
#endif
uart_rx_head: .skip 1
uart_rx_tail: .skip 1
uart_tx_buf: .skip 8
uart_tx_head: .skip 1
uart_tx_tail: .skip 1
.global mb_resident_video,mb_resident_audio,mb_resident_target
mb_resident_video: .skip 2
mb_resident_audio: .skip 2
mb_resident_target: .skip 1
.global mb_resident_error,mb_resident_writes,mb_resident_skips
mb_resident_error: .skip 1
mb_resident_writes: .skip 1
mb_resident_skips: .skip 1

.section .mbresident.text,"ax",@progbits
.global MbResidentCold,MbResidentTrap,MbResidentInitializeArea
MbResidentCold:
 cli
 clr r1
 out _SFR_IO_ADDR(SREG),r1
 ldi r24,hi8(RAMEND)
 out _SFR_IO_ADDR(SPH),r24
 ldi r24,lo8(RAMEND)
 out _SFR_IO_ADDR(SPL),r24
 ldi r26,lo8(__resident_bss_start)
 ldi r27,hi8(__resident_bss_start)
 ldi r24,lo8(__resident_bss_end)
 ldi r25,hi8(__resident_bss_end)
1: cp r26,r24
 cpc r27,r25
 breq 2f
 st X+,r1
 rjmp 1b
2: call MbResidentInitializeArea
 call SLOT+4                /* cold kernel initialization, exactly once */
 jmp SLOT
MbResidentTrap:
 cli
 rjmp MbResidentTrap

/* C interrupt services are behind stable SRAM dispatch pointers. Neither
 * this code nor its addresses change between the two map links. */
#ifdef MB_RESIDENT_MIDI
#define __wrap_MbAdpcmVsyncService __wrap_ProcessMusic
#define __real_MbAdpcmVsyncService __real_ProcessMusic
#elif defined(MB_RESIDENT_COPROC)
#define __wrap_MbAdpcmVsyncService __wrap_MbCoprocVsyncService
#define __real_MbAdpcmVsyncService __real_MbCoprocVsyncService
#endif
.global __wrap_VideoModeVsync,__wrap_MbAdpcmVsyncService
__wrap_VideoModeVsync:
 lds r30,mb_resident_video
 lds r31,mb_resident_video+1
 ijmp
__wrap_MbAdpcmVsyncService:
 lds r30,mb_resident_audio
 lds r31,mb_resident_audio+1
 ijmp

MbResidentInitializeArea:
 clr r1
#ifdef MB_RESIDENT_MIDI
 /* Silence stale wavetable addresses before enabling the new overlay. */
 ldi r26,lo8(mixer)
 ldi r27,hi8(mixer)
 ldi r18,30
5: st X+,r1
 dec r18
 brne 5b
 ldi r18,1
 sts tr4_barrel_lo,r18
 sts tr4_barrel_hi,r18
 sts tr4_params,r18
#elif defined(MB_RESIDENT_COPROC)
 /* Keep HSync SPI/voice audio muted until the incoming overlay attaches. */
 sts cp_mix_spi_enabled,r1
 sts cp_mix_tx_open,r1
 sts cp_mix_active,r1
 sts uvc_duck,r1
 ldi r18,0x80
 sts cp_mix_accum,r18
#endif
 ldi r30,lo8(SLOT+8)
 ldi r31,hi8(SLOT+8)
 lpm r26,Z+
 lpm r27,Z+
 lpm r24,Z+
 lpm r25,Z+
 lpm r18,Z+
 lpm r19,Z+
 movw r28,r30
 movw r30,r18
1: cp r26,r24
 cpc r27,r25
 breq 2f
 lpm r0,Z+
 st X+,r0
 rjmp 1b
2: movw r30,r28
 lpm r26,Z+
 lpm r27,Z+
 lpm r24,Z+
 lpm r25,Z+
3: cp r26,r24
 cpc r27,r25
 breq 4f
 st X+,r1
 rjmp 3b
4: lpm r24,Z+
 sts mb_resident_video,r24
 lpm r24,Z+
 sts mb_resident_video+1,r24
 lpm r24,Z+
 sts mb_resident_audio,r24
 lpm r24,Z+
 sts mb_resident_audio+1,r24
 ret

.section .mbslot.entry,"ax",@progbits
.global MbResidentSlot
MbResidentSlot:
 jmp main
 jmp Initialize
 .word __data_start,__data_end,__data_load_start,__bss_start,__bss_end
 .word pm(__real_VideoModeVsync),pm(__real_MbAdpcmVsyncService)
#ifdef MB_RESIDENT_FRONTEND
 .byte 29,1
#else
 .byte MAP,1
#endif
