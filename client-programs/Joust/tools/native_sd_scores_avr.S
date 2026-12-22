/* Transient SD table buffer, backed by a preallocated ROM-file sector. */
#include <avr/io.h>
#include <defines.h>
#include "joust_asm_offsets.h"
/* Load/save front ends share the borrowed workspace and display/SPI
 * handoff. r16 is the write flag; Y retains the workspace across SD I/O. */
.section .text.JoustLocalScores_IO,"ax",@progbits
.global JoustLocalScores_Save,JoustLocalScores_Load
.type JoustLocalScores_Save,@function
.type JoustLocalScores_Load,@function
JoustLocalScores_Save:
 ldi r24,1
 rjmp .Lscore_io
.size JoustLocalScores_Save,.-JoustLocalScores_Save
JoustLocalScores_Load:
 clr r24
.Lscore_io:
 push r16
#if JOUST_SAMPLE_AUDIO
 push r17
#endif
 push r28
 push r29
 mov r16,r24
 call JoustLocalScores_Workspace
 movw r28,r24
#if JOUST_SAMPLE_AUDIO
 lds r17,joust_audio_enabled
#endif
1: lds r18,sync_phase
 cpse r18,r1
 rjmp 1b
 sts render_lines_count,r1
#if JOUST_SAMPLE_AUDIO
 sts joust_audio_enabled,r1
#endif
 mov r24,r16
 call JAB_ScoresOnTileStack
 sbi _SFR_IO_ADDR(PORTD),PD6
 sbi _SFR_IO_ADDR(PORTA),PA4
#if JOUST_SAMPLE_AUDIO
 sts joust_audio_enabled,r17
#endif
 /* Keep status publication after the display is restored. */
 ldi r26,lo8(vram)
 ldi r27,hi8(vram)
 ldi r18,128
 ldi r30,lo8(vram+VRAM_SIZE)
 ldi r31,hi8(vram+VRAM_SIZE)
1: st X+,r18
 cp r26,r30
 cpc r27,r31
 brne 1b
1: lds r18,sync_phase
 cpse r18,r1
 rjmp 1b
 ldi r18,FRAME_LINES
 sts render_lines_count,r18
 st Y,r24
 adiw r28,2
 or r24,r16
 brne 2f
 movw r30,r28
 ldi r18,30
1: st Z+,r1
 dec r18
 brne 1b
2: movw r24,r28
 pop r29
 pop r28
#if JOUST_SAMPLE_AUDIO
 pop r17
#endif
 pop r16
 ret
.size JoustLocalScores_Load,.-JoustLocalScores_Load

.section .text.JoustScores_Transfer,"ax",@progbits
.global JoustScores_Transfer
JoustScores_Transfer:
 push r14
 push r15
 push r16
 push r28
 push r29
 mov r14,r24
 lds r15,ram+JO_Difficulty
 ldi r18,3
 and r15,r18
 ldi r30,lo8(ram_tiles+512)
 ldi r31,hi8(ram_tiles+512)
 ldi r18,23
1: st Z+,r1
 dec r18
 brne 1b
 ldi r18,lo8(ram_tiles)
 sts ram_tiles+513,r18
 ldi r18,hi8(ram_tiles)
 sts ram_tiles+514,r18
 call JAB_HasLoader
 tst r24
 breq .Lsd_fail_early
 rcall .Lsd_fs
 call JAB_Init
 tst r24
 brne .Lsd_fail_early
 mov r22,r15
 clr r23
 subi r22,lo8(-JOUST_SCORE_FIRST_SECTOR)
 sbci r23,hi8(-JOUST_SCORE_FIRST_SECTOR)
 rcall .Lsd_fs
 call JAB_OpenAt
 tst r24
 breq .Lsd_fail_early
.Lsd_read:
 rcall .Lsd_fs
 call JAB_Read
 tst r24
 breq .Lsd_validate
.Lsd_fail_early:
 rjmp .Lsd_fail
.Lsd_validate:
 ldi r30,lo8(.Lsd_magic)
 ldi r31,hi8(.Lsd_magic)
 ldi r26,lo8(ram_tiles)
 ldi r27,hi8(ram_tiles)
 ldi r18,7
1: lpm r19,Z+
 ld r20,X+
 cp r19,r20
 brne .Lsd_fail_early
 dec r18
 brne 1b
 ld r18,X
 cp r18,r15
 brne .Lsd_fail_early
 rcall .Lsd_crc
 ld r18,Y+
 ld r19,Y
 cp r18,r24
 cpc r19,r25
 brne .Lsd_fail_early
 tst r14
 breq .Lsd_copy_out
 ldi r26,lo8(sprites+2)
 ldi r27,hi8(sprites+2)
 ldi r30,lo8(ram_tiles+8)
 ldi r31,hi8(ram_tiles+8)
 ldi r18,30
1: ld r19,X+
 ld r20,Z+
 cp r19,r20
 brne .Lsd_changed
 dec r18
 brne 1b
 rjmp .Lsd_ok
.Lsd_changed:
 ldi r18,2
 cp r14,r18
 breq .Lsd_fail
 ldi r30,lo8(sprites+2)
 ldi r31,hi8(sprites+2)
 ldi r26,lo8(ram_tiles+8)
 ldi r27,hi8(ram_tiles+8)
 rcall .Lsd_copy
 rcall .Lsd_crc
 st Y+,r24
 st Y,r25
 rcall .Lsd_fs
 call JAB_Write
 tst r24
 brne .Lsd_fail
 ldi r18,2
 mov r14,r18
 rjmp .Lsd_read
.Lsd_copy_out:
 ldi r30,lo8(ram_tiles+8)
 ldi r31,hi8(ram_tiles+8)
 ldi r26,lo8(sprites+2)
 ldi r27,hi8(sprites+2)
 rcall .Lsd_copy
.Lsd_ok:
 ldi r24,1
 rjmp .Lsd_return
.Lsd_fail:
 clr r24
.Lsd_return:
 pop r29
 pop r28
 pop r16
 pop r15
 pop r14
 ret
.Lsd_fs:
 ldi r24,lo8(ram_tiles+512)
 ldi r25,hi8(ram_tiles+512)
 ret
.Lsd_copy:
 ldi r18,30
1: ld r19,Z+
 st X+,r19
 dec r18
 brne 1b
 ret
.Lsd_crc:
 ldi r28,lo8(ram_tiles+8)
 ldi r29,hi8(ram_tiles+8)
 ldi r16,30
 clr r24
 clr r25
1: ld r22,Y+
 call JAB_Crc16
 dec r16
 brne 1b
 ret
.section .text.JAB_Write,"ax",@progbits
.global JAB_Write
/* Fixed tile buffer/FAT workspace. CRC and busy polling retain sync interrupts. */
JAB_Write:
 push r16
 push r28
 push r29
 call JAB_GetSector
 movw r20,r22
 movw r22,r24
 lds r18,ram_tiles+512
 sbrc r18,1
 rjmp 2f
 ldi r18,9
1: lsl r20
 rol r21
 rol r22
 rol r23
 dec r18
 brne 1b
2: ldi r18,(1<<SPE)|(1<<MSTR)|(1<<SPR0)
 out _SFR_IO_ADDR(SPCR),r18
 ldi r24,24
 call JAB_Command
 ldi r16,1
 tst r24
 brne .Lwrite_done
 ldi r22,255
 rcall .Lscore_spi
 ldi r22,254
 rcall .Lscore_spi
 ldi r28,lo8(ram_tiles)
 ldi r29,hi8(ram_tiles)
 clr r24
 clr r25
1: ld r22,Y+
 rcall .Lscore_spi
 call JAB_Crc16
 cpi r29,hi8(ram_tiles+512)
 brne 1b
 mov r22,r25
 rcall .Lscore_spi
 mov r22,r24
 rcall .Lscore_spi
 ldi r22,255
 rcall .Lscore_spi
 mov r22,r0
 andi r22,31
 cpi r22,5
 brne .Lwrite_done
 clr r18
 clr r19
 ldi r20,16
1: ldi r22,255
 rcall .Lscore_spi
 inc r0
 breq .Lwrite_ok
 subi r18,1
 sbci r19,0
 sbci r20,0
 brne 1b
 rjmp .Lwrite_done
.Lwrite_ok:
 clr r16
.Lwrite_done:
 call JAB_Release
 ldi r18,(1<<SPE)|(1<<MSTR)
 out _SFR_IO_ADDR(SPCR),r18
 mov r24,r16
 pop r29
 pop r28
 pop r16
 ret
.Lscore_spi:
 out _SFR_IO_ADDR(SPDR),r22
1: in r0,_SFR_IO_ADDR(SPSR)
 sbrs r0,SPIF
 rjmp 1b
 in r0,_SFR_IO_ADDR(SPDR)
 ret
.section .progmem.sd_score_magic,"a",@progbits
.Lsd_magic: .ascii "JOUSTHS"
