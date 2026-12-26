#include <avr/io.h>
#ifndef MB_RESIDENT_SLOT
#define MB_RESIDENT_SLOT 0x2000
#endif
.equ SLOT,MB_RESIDENT_SLOT
#ifdef MB_RESIDENT_DATA_BASE
.equ MB_DATA_BASE,MB_RESIDENT_DATA_BASE
#elif MB_NET_TEST
.equ MB_DATA_BASE,0x0e24
#else
.equ MB_DATA_BASE,0x0e10
#endif
.set DATA,ram_tiles
.set META,ram_tiles+512
.set FS,ram_tiles+1024
.set ORIGINAL,ram_tiles+1056
.set HEADER,ram_tiles+1088
.macro fail inverse,target
 \inverse .Lpass\@
 jmp \target
.Lpass\@:
.endm
.section .mbresident.text,"ax",@progbits
.global MbResidentHandoff,MbResidentHandoffStarted,MbResidentPreflightDone
.global MbResidentProgrammingStarted,MbResidentProgramComplete,MbResidentAreaEnter
MbResidentHandoff:
 cli
 clr r1
 sts mb_resident_target,r22
 movw r30,r24
 ldi r26,lo8(ORIGINAL)
 ldi r27,hi8(ORIGINAL)
 ldi r18,23
1: ld r0,Z+
 st X+,r0
 dec r18
 brne 1b
 /* Discard every return address into the old map before replacing a page. */
 ldi r24,hi8(RAMEND)
 out _SFR_IO_ADDR(SPH),r24
 ldi r24,lo8(RAMEND)
 out _SFR_IO_ADDR(SPL),r24
MbResidentHandoffStarted:
 call MbResidentQuiesce
.global MbResidentRetry
MbResidentRetry:
 clr r1
 sts mb_resident_error,r1
 sts mb_resident_writes,r1
 sts mb_resident_skips,r1
 lds r18,mb_resident_target
#ifdef MB_RESIDENT_MIDI
 cpi r18,30
#else
 cpi r18,29
#endif
 fail brlo,.Lbad_metadata
#if MB_NET_TEST
 /* Two known BL5 helper implementations: bundled hardware and public browser.
    CRC32 covers each complete routine, including its SPM/check subroutines. */
 ldi r30,lo8(0xff8c)
 ldi r31,hi8(0xff8c)
 ldi r20,88
 call MbResidentBootCrc
 cpi r24,0xbe
 brne 2f
 cpi r25,0x21
 brne 2f
 cpi r26,0x29
 brne 2f
 cpi r27,0x0b
 breq 3f
2: ldi r30,lo8(0xffaa)
 ldi r31,hi8(0xffaa)
 ldi r20,84
 call MbResidentBootCrc
 cpi r24,0xba
 brne 4f
 cpi r25,0x01
 brne 4f
 cpi r26,0xd7
 brne 4f
 cpi r27,0x2c
 breq 3f
4:
#ifdef MB_RESIDENT_COPROC
 /* Bootloader 6 (hardware and browser): Prog_Page at FFAA..FFFF (86 B). */
 ldi r30,lo8(0xffaa)
 ldi r31,hi8(0xffaa)
 ldi r20,86
 call MbResidentBootCrc
 cpi r24,0xfd
 fail breq,.Lbad_boot
 cpi r25,0xa2
 fail breq,.Lbad_boot
 cpi r26,0x0a
 fail breq,.Lbad_boot
 cpi r27,0x6c
 fail breq,.Lbad_boot
#else
 jmp .Lbad_boot
#endif
3:
#else
 /* This address is private to the exact bundled BL5 binary, not its version. */
 ldi r28,lo8(0xff8c)
 ldi r29,hi8(0xff8c)
 ldi r26,lo8(MbResidentBootContract)
 ldi r27,hi8(MbResidentBootContract)
 ldi r20,88
1: movw r30,r28
 lpm r18,Z+
 movw r28,r30
 movw r30,r26
 lpm r19,Z+
 movw r26,r30
 cp r18,r19
 fail breq,.Lbad_boot
 dec r20
 brne 1b
#endif
 /* Load the original outer-file FAT cursor, retained by the title in SPI RAM. */
 ldi r24,1
 ldi r22,0
 ldi r23,0xd0
 ldi r20,lo8(FS)
 ldi r21,hi8(FS)
 ldi r18,23
 clr r19
 call SpiRamReadInto
 call MbResidentSetBuffer
 ldi r24,lo8(FS)
 ldi r25,hi8(FS)
 ldi r22,lo8(MB_METADATA_SECTOR)
 ldi r23,hi8(MB_METADATA_SECTOR)
 lds r18,mb_resident_target
 add r22,r18
 adc r23,r1
 call MbResidentSeek
 tst r24
 fail breq,.Lbad_read
 call MbResidentRead
 ldi r26,lo8(DATA)
 ldi r27,hi8(DATA)
 ldi r30,lo8(META)
 ldi r31,hi8(META)
 clr r20
 ldi r21,2
1: ld r0,X+
 st Z+,r0
 subi r20,1
 sbci r21,0
 brne 1b
 ldi r26,lo8(META)
 ldi r27,hi8(META)
 ldi r20,254
 ldi r21,1
 call MbResidentCrc
 lds r18,META+510
 lds r19,META+511
 cp r24,r18
 cpc r25,r19
 fail breq,.Lbad_crc
 ldi r30,lo8(META)
 ldi r31,hi8(META)
 ldi r26,lo8(MbResidentMetadataMagic)
 ldi r27,hi8(MbResidentMetadataMagic)
 ldi r20,4
1: ld r18,Z+
 movw r28,r30
 movw r30,r26
 lpm r19,Z+
 movw r26,r30
 movw r30,r28
 cp r18,r19
 fail breq,.Lbad_metadata
 dec r20
 brne 1b
 ld r18,Z+
 lds r19,mb_resident_target
 cp r18,r19
 fail breq,.Lbad_metadata
 ld r18,Z+
 cpi r18,240
 fail breq,.Lbad_metadata
 ld r18,Z+
 cpi r18,hi8(SLOT)
 fail breq,.Lbad_metadata
 ld r18,Z+
 cpi r18,1
 fail breq,.Lbad_metadata
 clr r12
 call MbResidentReadImage
MbResidentPreflightDone:
#ifdef MB_RESIDENT_MIDI
 call MbResidentLoadSprites
#endif
 ldi r24,1
 mov r12,r24
MbResidentProgrammingStarted:
 call MbResidentReadImage
MbResidentProgramComplete:
 call MbResidentInitializeArea
 /* Remove old raster continuations and incomplete compositor state. The
  * resident raster SRAM and all cached SPI payloads otherwise stay in place. */
 sts pre_vsync_user_callback,r1
 sts pre_vsync_user_callback+1,r1
 sts post_vsync_user_callback,r1
 sts post_vsync_user_callback+1,r1
 sts free_tile_index,r1
 ldi r26,lo8(ram_tiles_restore)
 ldi r27,hi8(ram_tiles_restore)
 ldi r18,108
1: st X+,r1
 dec r18
 brne 1b
 ldi r24,lo8(MbResidentBlank)
 ldi r25,hi8(MbResidentBlank)
 call SetTileTable
 call ClearVram
 call MbResidentResume
MbResidentAreaEnter:
 jmp SLOT

#ifdef MB_RESIDENT_MIDI
/* Descriptor bytes 8..15: source sector, padded sector count, format 1,
 * padded-bank CRC16, exact byte length. Cache art before the first flash write.
 * All scratch is borrowed tile RAM; no persistent SRAM allocation is needed.
 */
MbResidentLoadSprites:
 lds r18,META+10
 cpi r18,1
 fail brsh,.Lbad_metadata
 cpi r18,16
 fail brlo,.Lbad_metadata
 mov r13,r18
 lds r18,META+11
 cpi r18,1
 fail breq,.Lbad_metadata
 ldi r30,lo8(ORIGINAL)
 ldi r31,hi8(ORIGINAL)
 ldi r26,lo8(FS)
 ldi r27,hi8(FS)
 ldi r18,23
1: ld r0,Z+
 st X+,r0
 dec r18
 brne 1b
 call MbResidentSetBuffer
 lds r22,META+8
 lds r23,META+9
 call MbResidentSeek
 ldi r16,255
 ldi r17,255
 clr r14
.Lsprite_bank_sector:
 call MbResidentRead
 ldi r26,lo8(DATA)
 ldi r27,hi8(DATA)
 clr r20
 ldi r21,2
 movw r24,r16
 call MbResidentCrcSeeded
 movw r16,r24
 ldi r24,1
 ldi r22,lo8(0xd100)
 ldi r23,hi8(0xd100)
 add r23,r14
 ldi r20,lo8(DATA)
 ldi r21,hi8(DATA)
 clr r18
 ldi r19,2
 call SpiRamWriteFrom
 dec r13
 breq .Lsprite_bank_done
 inc r14
 inc r14
 call MbResidentNext
 rjmp .Lsprite_bank_sector
.Lsprite_bank_done:
 lds r18,META+12
 lds r19,META+13
 cp r16,r18
 cpc r17,r19
 fail breq,.Lbad_crc
 ret
#endif

MbResidentReadImage:
 ldi r30,lo8(ORIGINAL)
 ldi r31,hi8(ORIGINAL)
 ldi r26,lo8(FS)
 ldi r27,hi8(FS)
 ldi r18,23
1: ld r0,Z+
 st X+,r0
 dec r18
 brne 1b
 call MbResidentSetBuffer
#ifdef MB_RESIDENT_MIDI
 /* MIDI arena and menu records share this resident FAT traversal. Never seek
    through FAT while the outgoing overlay's VSync/music callbacks can run. */
 lds r18,mb_resident_target
 tst r18
 breq 1f
 cpi r18,29
 breq 2f
 inc r18
 ldi r22,121
 mul r18,r22
 movw r22,r0
 clr r1
 rjmp 3f
1: ldi r22,lo8(MB_METADATA_SECTOR-121)
 ldi r23,hi8(MB_METADATA_SECTOR-121)
 rjmp 3f
2: ldi r22,121
 clr r23
3: call MbResidentSeek
#endif
 call MbResidentNext       /* skip the UZE header */
 clr r14
.Lsector:
 call MbResidentRead
 clr r15
.Lpage:
 ldi r26,lo8(DATA)
 ldi r27,hi8(DATA)
 add r27,r15
 clr r20
 ldi r21,1
 call MbResidentCrc
 ldi r30,lo8(META+16)
 ldi r31,hi8(META+16)
 mov r18,r14
 clr r19
 lsl r18
 rol r19
 add r30,r18
 adc r31,r19
 ld r18,Z+
 ld r19,Z
 cp r24,r18
 cpc r25,r19
 fail breq,.Lbad_crc
 ldi r24,hi8(SLOT)
 cp r14,r24
 brsh .Lslot_page
 call MbResidentCompare
 tst r24
 fail brne,.Lbad_resident
 rjmp .Lnext_page
.Lslot_page:
 ldi r24,hi8(SLOT)
 cp r14,r24
 brne .Lheader_done
 /* Keep the checked slot header independently of subsequent SD reads. */
 ldi r26,lo8(DATA+8)
 ldi r27,hi8(DATA+8)
 add r27,r15
 ldi r30,lo8(HEADER)
 ldi r31,hi8(HEADER)
 ldi r20,16
1: ld r0,X+
 st Z+,r0
 dec r20
 brne 1b
 call MbResidentValidateHeader
.Lheader_done:
 tst r12
 breq .Lnext_page
 call MbResidentCompare
 tst r24
 breq .Lchanged
 lds r24,mb_resident_skips
 inc r24
 sts mb_resident_skips,r24
 rjmp .Lnext_page
.Lchanged:
 ldi r24,lo8(DATA)
 ldi r25,hi8(DATA)
 add r25,r15
 mov r22,r14
 call MbResidentProgramPage
 cpi r24,1
 fail breq,.Lbad_program
 lds r24,mb_resident_writes
 inc r24
 sts mb_resident_writes,r24
 call MbResidentCompare
 tst r24
 fail brne,.Lbad_program
.Lnext_page:
 inc r14
 ldi r24,240
 cp r14,r24
 breq .Limage_done
 inc r15
 ldi r24,2
 cp r15,r24
 breq .Lnext_sector
 jmp .Lpage
.Lnext_sector:
 call MbResidentNext
 rjmp .Lsector
.Limage_done:
 ret

MbResidentValidateHeader:
 /* The loader itself owns the fixed initialized-data base and SRAM limit. */
 lds r18,HEADER
 lds r19,HEADER+1
 cpi r18,lo8(MB_DATA_BASE)
 fail breq,.Lbad_metadata
 cpi r19,hi8(MB_DATA_BASE)
 fail breq,.Lbad_metadata
 lds r20,HEADER+2
 lds r21,HEADER+3
 cp r20,r18
 cpc r21,r19
 fail brsh,.Lbad_metadata
 ldi r24,0x40
 ldi r25,0x10
 cp r24,r20
 cpc r25,r21
 fail brsh,.Lbad_metadata
 lds r18,HEADER+6
 lds r19,HEADER+7
 cp r18,r20
 cpc r19,r21
 fail breq,.Lbad_metadata
 lds r18,HEADER+8
 lds r19,HEADER+9
 cp r18,r20
 cpc r19,r21
 fail brsh,.Lbad_metadata
 cp r24,r18
 cpc r25,r19
 fail brsh,.Lbad_metadata
 lds r26,HEADER+4
 lds r27,HEADER+5
 cpi r27,hi8(SLOT)
 fail brsh,.Lbad_metadata
 subi r20,lo8(MB_DATA_BASE)
 sbci r21,hi8(MB_DATA_BASE)
 add r26,r20
 adc r27,r21
 fail brcc,.Lbad_metadata
 ldi r24,0
 ldi r25,0xf0
 cp r24,r26
 cpc r25,r27
 fail brsh,.Lbad_metadata
 /* Both C service pointers must refer to the fully checked slot. */
 ldi r30,lo8(HEADER+10)
 ldi r31,hi8(HEADER+10)
 ldi r20,2
1: ld r18,Z+
 ld r19,Z+
 cpi r19,hi8(SLOT/2)
 fail brsh,.Lbad_metadata
 cpi r19,0x78
 fail brlo,.Lbad_metadata
 dec r20
 brne 1b
 ld r18,Z+
 lds r19,mb_resident_target
 cp r18,r19
 fail breq,.Lbad_metadata
 ld r18,Z
 cpi r18,1
 fail breq,.Lbad_metadata
 ret

/* Equal = 1. All 256 bytes are compared, including flash padding. */
MbResidentCompare:
 ldi r26,lo8(DATA)
 ldi r27,hi8(DATA)
 add r27,r15
 clr r30
 mov r31,r14
 clr r20
1: ld r18,X+
 lpm r19,Z+
 cp r18,r19
 brne 2f
 dec r20
 brne 1b
 ldi r24,1
 ret
2: clr r24
 ret

.global MbResidentProgramPage,MbResidentPageReturned
MbResidentProgramPage:
 cpi r22,hi8(SLOT)
 brlo 2f
 cpi r22,0xf0
 brsh 2f
.irp reg,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
 push r\reg
.endr
#if MB_NET_TEST
 ldi r30,lo8(0xff8c)
 ldi r31,hi8(0xff8c)
 lpm r18,Z
 cpi r18,0xdc
 breq 3f
 call 0xffaa
 rjmp MbResidentPageReturned
3:
#endif
 call 0xff8c
MbResidentPageReturned:
 cli
 clr r1
.irp reg,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
 pop r\reg
.endr
 ret
2: clr r24
 ret

/* CCITT 0x1021, seeded FFFF. X=RAM; r21:r20=nonzero byte count. */
.global MbResidentCrc
MbResidentCrc:
 ldi r24,255
 ldi r25,255
MbResidentCrcSeeded:
1: ld r18,X+
 eor r18,r25
 mov r22,r18
 swap r22
 andi r22,0x0f
 eor r18,r22
 mov r25,r24
 mov r24,r18
 mov r22,r18
 swap r22
 andi r22,0xf0
 eor r25,r22
 mov r22,r18
 swap r22
 lsl r22
 andi r22,0xe0
 eor r24,r22
 lsr r18
 lsr r18
 lsr r18
 eor r25,r18
 subi r20,1
 sbci r21,0
 brne 1b
 ret

#if MB_NET_TEST
/* Reflected IEEE CRC32, no final complement. Flash Z, nonzero r20 bytes. */
MbResidentBootCrc:
 ldi r24,255
 ldi r25,255
 movw r26,r24
1: lpm r18,Z+
 eor r24,r18
 ldi r19,8
2: lsr r27
 ror r26
 ror r25
 ror r24
 brcc 3f
 ldi r18,0x20
 eor r24,r18
 ldi r18,0x83
 eor r25,r18
 ldi r18,0xb8
 eor r26,r18
 ldi r18,0xed
 eor r27,r18
3: dec r19
 brne 2b
 dec r20
 brne 1b
 ret
#endif

MbResidentSetBuffer:
 ldi r18,lo8(DATA)
 sts FS+1,r18
 ldi r18,hi8(DATA)
 sts FS+2,r18
 ret
MbResidentRead:
 ldi r24,lo8(FS)
 ldi r25,hi8(FS)
 call MBFS_Read_Sector
 tst r24
 fail breq,.Lbad_read
 ret
MbResidentNext:
 ldi r24,lo8(FS)
 ldi r25,hi8(FS)
 call MBFS_Next_Sector
 tst r24
 fail breq,.Lbad_read
 ret
MbResidentSeek:
 push r14
 push r15
 movw r14,r22
1: mov r18,r14
 or r18,r15
 breq 2f
 call MbResidentNext
 ldi r18,1
 sub r14,r18
 sbc r15,r1
 rjmp 1b
2: pop r15
 pop r14
 clr r24
 ret

MbResidentQuiesce:
 cli
 sts TIMSK0,r1
 sts TIMSK1,r1
 sts TIMSK2,r1
 sts PCICR,r1
 out _SFR_IO_ADDR(EIMSK),r1
 sts UCSR0B,r1
 sts TCCR1B,r1
 out _SFR_IO_ADDR(DDRC),r1
 ldi r24,0x80
 sts OCR2A,r24
 sbi _SFR_IO_ADDR(PORTA),4
 sbi _SFR_IO_ADDR(PORTD),6
 ret
MbResidentResume:
 sts sync_phase,r1
 sts vsync_phase,r1
 ldi r24,18
 sts sync_pulse,r24
 ldi r24,176
 sts render_lines_count,r24
 sts TCNT1H,r1
 sts TCNT1L,r1
 ldi r24,3
 sts OCR1AH,r24
 ldi r24,0x8d
 sts OCR1AL,r24
 ldi r24,0x2f
 out _SFR_IO_ADDR(TIFR1),r24
 ldi r24,9
 sts TCCR1B,r24
 ldi r24,2
 sts TIMSK1,r24
 sei
 ret

.Lbad_boot: ldi r24,1
 rjmp MbResidentError
.Lbad_metadata: ldi r24,2
 rjmp MbResidentError
.Lbad_read: ldi r24,3
 rjmp MbResidentError
.Lbad_crc: ldi r24,4
 rjmp MbResidentError
.Lbad_resident: ldi r24,5
 rjmp MbResidentError
.Lbad_program: ldi r24,6
.global MbResidentError
MbResidentError:
 cli
 sts mb_resident_error,r24
 ldi r24,hi8(RAMEND)
 out _SFR_IO_ADDR(SPH),r24
 ldi r24,lo8(RAMEND)
 out _SFR_IO_ADDR(SPL),r24
 call MbResidentQuiesce
 /* Every callback used by the error raster is resident, including the
  * background restorer. No partially replaced map instruction can run. */
 ldi r24,lo8(pm(MbResidentIdle))
 ldi r25,hi8(pm(MbResidentIdle))
 sts mb_resident_video,r24
 sts mb_resident_video+1,r25
 sts mb_resident_audio,r24
 sts mb_resident_audio+1,r25
 sts pre_vsync_user_callback,r1
 sts pre_vsync_user_callback+1,r1
 sts post_vsync_user_callback,r1
 sts post_vsync_user_callback+1,r1
 sts free_tile_index,r1
#ifdef MB_RESIDENT_MIDI
#define mb_mix mixer
#elif defined(MB_RESIDENT_COPROC)
#define mb_mix cp_mix_rd
#endif
 ldi r26,lo8(mb_mix)
 ldi r27,hi8(mb_mix)
#ifdef MB_RESIDENT_MIDI
 ldi r18,30
#elif defined(MB_RESIDENT_COPROC)
 ldi r18,13
#else
 ldi r18,44
#endif
1: st X+,r1
 dec r18
 brne 1b
 out _SFR_IO_ADDR(GPIOR0),r1
 out _SFR_IO_ADDR(GPIOR1),r1
 out _SFR_IO_ADDR(GPIOR2),r1
 ldi r24,lo8(MbResidentBlank)
 ldi r25,hi8(MbResidentBlank)
 call SetTileTable
 call ClearVram
 /* Expand nine 3x5 glyphs into safe tile scratch; retry reloads the metadata. */
 ldi r30,lo8(MbResidentFont)
 ldi r31,hi8(MbResidentFont)
 ldi r26,lo8(DATA)
 ldi r27,hi8(DATA)
 ldi r20,9
.Lglyph:
 ldi r18,16
1: st X+,r1
 dec r18
 brne 1b
 ldi r21,5
.Lfont_row:
 lpm r19,Z+
 ldi r18,8
1: clr r24
 sbrc r19,7
 ldi r24,255
 st X+,r24
 lsl r19
 dec r18
 brne 1b
 dec r21
 brne .Lfont_row
 ldi r18,8
1: st X+,r1
 dec r18
 brne 1b
 dec r20
 brne .Lglyph
 ldi r26,lo8(vram+9*30+11)
 ldi r27,hi8(vram+9*30+11)
 ldi r30,lo8(MbResidentMessage)
 ldi r31,hi8(MbResidentMessage)
 ldi r18,8
1: lpm r24,Z+
 st X+,r24
 dec r18
 brne 1b
 ldi r26,lo8(vram+12*30+9)
 ldi r27,hi8(vram+12*30+9)
 ldi r18,11
1: lpm r24,Z+
 st X+,r24
 dec r18
 brne 1b
 call MbResidentResume
 ldi r24,255
 out _SFR_IO_ADDR(DDRC),r24
.global MbResidentErrorWaiting
MbResidentErrorWaiting:
 call GetVsyncFlag
 tst r24
 breq MbResidentErrorWaiting
 call ClearVsyncFlag
 sbi _SFR_IO_ADDR(PORTA),2
 lpm
 lpm
 cbi _SFR_IO_ADDR(PORTA),2
 ldi r18,4
1: cbi _SFR_IO_ADDR(PORTA),3
 lpm
 lpm
 in r24,_SFR_IO_ADDR(PINA)
 sbi _SFR_IO_ADDR(PORTA),3
 lpm
 lpm
 dec r18
 brne 1b
 sbrc r24,0
 rjmp MbResidentErrorWaiting
 call MbResidentQuiesce
 jmp MbResidentRetry
MbResidentIdle:
 ret

MbResidentMetadataMagic:
 .ascii "MBR1"
.global MbResidentBlank
MbResidentBlank:
 .zero 64
MbResidentFont:
 .byte 0,0,0,0,0
 .byte 0x70,0x40,0x70,0x10,0x70 /* S */
 .byte 0x60,0x50,0x50,0x50,0x60 /* D */
 .byte 0x70,0x40,0x60,0x40,0x70 /* E */
 .byte 0x60,0x50,0x60,0x50,0x50 /* R */
 .byte 0x70,0x50,0x50,0x50,0x70 /* O */
 .byte 0x70,0x20,0x20,0x20,0x20 /* T */
 .byte 0x20,0x50,0x70,0x50,0x50 /* A */
 .byte 0x50,0x50,0x20,0x20,0x20 /* Y */
MbResidentMessage:
 .byte 1,2,0,3,4,4,5,4,1,6,7,4,6,0,4,3,6,4,8
#if !MB_NET_TEST
MbResidentBootContract:
#include "boot_contract.inc"
#endif
