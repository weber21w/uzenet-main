/* Expand one chunky 2bpp SPI tile into a 4bpp scratch tile. The upper
 * table half tags nonzero BG pixels for priority; no per-pixel branches. */
#include <avr/io.h>
#include "cache.h"
.global scratch_capacity
.set scratch_capacity,CAPACITY
.section .progmem.data,"a",@progbits
.balign 32
.global expand_pair
expand_pair:
 .byte 0,1,2,3,16,17,18,19,32,33,34,35,48,49,50,51
 .byte 0,9,10,11,144,153,154,155,160,169,170,171,176,185,186,187
.section .text.ExpandTile,"ax",@progbits
.global ExpandTile
ExpandTile:
 push r28
 push r29
 movw r26,r24
 movw r28,r22
 movw r30,r20
 .rept 16
  ld r18,X+
  mov r19,r18
  swap r18
  andi r18,15
  add r30,r18
  lpm r0,Z
  st Y+,r0
  sub r30,r18
  andi r19,15
  add r30,r19
  lpm r0,Z
  st Y+,r0
  sub r30,r19
 .endr
 pop r29
 pop r28
 ret

/* Packed transparent/priority-aware span, one destination byte per merge.
 * src r25:24, dst r23:22, src pixel r20, dst pixel r18, count r16. */
#if COMBAT
.section .text.BlitRows,"ax",@progbits
.global BlitRows
BlitRows:
 /* Full aligned spans with no priority/peer palette need only four byte
    merges per row. Valid destination spans of width eight start at X=0. */
 tst r14
 brne .Lgeneral_rows
 cpi r16,8
 brne .Lgeneral_rows
 sbrc r20,0
 rjmp .Lgeneral_rows
 push r28
 push r29
 push r12
 movw r26,r22
 movw r28,r24
 lsr r20
 add r28,r20
 adc r29,r1
 mov r18,r10
 subi r18,4
 ldi r31,hi8(sprite_masks)
.Lfull_rows:
 .rept 4
  ld r24,Y+
  mov r30,r24
  lpm r25,Z
  ld r19,X
  and r19,r25
  or r19,r24
  st X+,r19
 .endr
 dec r12
 breq .Lfull_rows_done
 add r28,r18
 adc r29,r1
 rjmp .Lfull_rows
.Lfull_rows_done:
 pop r12
 pop r29
 pop r28
 ret
.Lgeneral_rows:
#else
.section .text.BlitRow,"ax",@progbits
.global BlitRow
BlitRow:
#endif
 push r28
 push r29
#if COMBAT
 /* Rows r12, source stride r10. r22:r23 keeps the source row base;
    X advances by four destination bytes per row. Only r12/Y need saving.
    r0 holds destination parity and is preserved by every sync interrupt. */
 push r12
 movw r26,r22
 mov r19,r18
 lsr r19
 add r26,r19
 adc r27,r1
 movw r22,r24
 andi r18,1
 mov r0,r18
 ldi r31,hi8(sprite_masks)
.Lrow_start:
 mov r21,r16
 movw r28,r22
#else
 mov r21,r16
 movw r28,r24
 movw r26,r22
#endif
 mov r24,r20
 lsr r24
 add r28,r24
 adc r29,r1
#if !COMBAT
 mov r24,r18
 lsr r24
 add r26,r24
 adc r27,r1
 sbrs r18,0
#else
 sbrs r0,0
#endif
 rjmp .Lpair
 ld r19,Y
 sbrs r20,0
 swap r19
 andi r19,15
 sbrc r20,0
 adiw r28,1
 inc r20
 dec r21
 rjmp .Lmerge
.Lpair:
 ld r19,Y+
 sbrs r20,0
 rjmp .Laligned
 swap r19
 andi r19,240
 cpi r21,1
 breq .Lsingle
 ld r24,Y
 swap r24
 andi r24,15
 or r19,r24
.Laligned:
 cpi r21,1
 breq .Lsingle
 subi r21,2
 rjmp .Lmerge
.Lsingle:
 andi r19,240
 clr r21
.Lmerge:
#if COMBAT
 tst r19
 breq .Ltransparent
#endif
 mov r30,r19
#if COMBAT
 mov r24,r19
 lpm r25,Z
#else
 ldi r31,hi8(sprite_colors)
 lpm r24,Z
 inc r31
 lpm r25,Z
#endif
#if COMBAT
 /* Peer Link uses the second existing OBJ palette. Transparent nibbles are
    masked below, so OR is sufficient and never colors the empty pixels. */
 sbrc r14,6
 ori r24,136
 /* Opaque pairs without BG priority can replace the destination byte.
    Avoid its read and mask/merge; partial pairs keep the general path. */
 tst r25
 brne .Lpartial_pair
 sbrc r14,7
 rjmp .Lpartial_pair
 st X+,r24
 rjmp .Lspan_next
.Lpartial_pair:
#endif
 ld r19,X
#if COMBAT
 /* 8..11 tag priority BG; 12..15 are the second OBJ palette. */
 sbrs r14,7
 rjmp .Lpriority_done
 mov r18,r19
 andi r18,192
 cpi r18,128
 brne 1f
 ori r25,240
1:
 mov r18,r19
 andi r18,12
 cpi r18,8
 brne 2f
 ori r25,15
2:
.Lpriority_done:
#else
 sbrc r19,7
 ori r25,240
 sbrc r19,3
 ori r25,15
#endif
 and r19,r25
 com r25
 and r24,r25
 or r19,r24
 st X+,r19
#if COMBAT
 rjmp .Lspan_next
.Ltransparent:
 adiw r26,1
.Lspan_next:
#endif
 tst r21
 brne .Lpair
#if COMBAT
 sub r20,r0
 mov r19,r16
 add r19,r0
 inc r19
 lsr r19
 ldi r24,4
 sub r24,r19
 add r26,r24
 adc r27,r1
 add r22,r10
 adc r23,r1
 dec r12
 breq .Lrows_done
 rjmp .Lrow_start
.Lrows_done:
 pop r12
#endif
 pop r29
 pop r28
 ret

#if COMBAT
/* FlushRun(address, cell_map, tile_count, row_byte_offset).
 * Stream cache rows directly to SPI. Pointer work fits between SPI bytes,
 * eliminating the C gather buffer and its extra copy of every dirty pixel. */
.section .text.FlushRun,"ax",@progbits
.global FlushRun
.macro FLUSH_DELAY clocks
 ldi r21,4
991: dec r21
 brne 991b
 .rept \clocks-12
 nop
 .endr
.endm
FlushRun:
 push r16
 push r17
 push r28
 push r29
 movw r16,r24
 movw r28,r22
 cbi _SFR_IO_ADDR(PORTA),4
 ldi r21,2
 out _SFR_IO_ADDR(SPDR),r21
 FLUSH_DELAY 16
 ldi r21,1
 out _SFR_IO_ADDR(SPDR),r21
 FLUSH_DELAY 16
 out _SFR_IO_ADDR(SPDR),r17
 FLUSH_DELAY 16
 out _SFR_IO_ADDR(SPDR),r16
 nop
 nop
.Lflush_tile:
 ld r21,Y+
 andi r21,127
 ldi r19,32
 mul r21,r19
 movw r30,r0
 clr r1
 subi r30,lo8(-(pixels))
 sbci r31,hi8(-(pixels))
 add r30,r18
 adc r31,r1
 ld r21,Z+
 out _SFR_IO_ADDR(SPDR),r21
 FLUSH_DELAY 14
 ld r21,Z+
 out _SFR_IO_ADDR(SPDR),r21
 FLUSH_DELAY 14
 ld r21,Z+
 out _SFR_IO_ADDR(SPDR),r21
 FLUSH_DELAY 14
 ld r21,Z+
 out _SFR_IO_ADDR(SPDR),r21
 dec r20
 breq .Lflush_done
 rjmp .Lflush_tile
.Lflush_done:
 FLUSH_DELAY 14
 sbi _SFR_IO_ADDR(PORTA),4
 pop r29
 pop r28
 pop r17
 pop r16
 ret
#endif

#if COMBAT
/* Flush eight rows per call, retaining map/count/address across SPI writes. */
.section .text.FlushRows,"ax",@progbits
.global FlushRows
FlushRows:
 push r14
 push r15
 push r16
 push r17
 push r28
 push r29
 movw r16,r24
 mov r14,r20
 clr r15
.Lflush_rows_row:
 movw r28,r22
 mov r20,r14
 cbi _SFR_IO_ADDR(PORTA),4
 ldi r21,2
 out _SFR_IO_ADDR(SPDR),r21
 FLUSH_DELAY 16
 ldi r21,1
 out _SFR_IO_ADDR(SPDR),r21
 FLUSH_DELAY 16
 out _SFR_IO_ADDR(SPDR),r17
 FLUSH_DELAY 16
 out _SFR_IO_ADDR(SPDR),r16
 /* Load once per row while the address is clocked out. This retains the
    original 17-clock first-data gap without a reload for later tiles. */
 ldi r19,32
 nop
 nop
.Lflush_rows_tile:
 ld r21,Y+
 andi r21,63
 mul r21,r19
 movw r30,r0
 clr r1
 subi r30,lo8(-(pixels))
 sbci r31,hi8(-(pixels))
 add r30,r15
 adc r31,r1
 ld r21,Z+
 out _SFR_IO_ADDR(SPDR),r21
 FLUSH_DELAY 14
 ld r21,Z+
 out _SFR_IO_ADDR(SPDR),r21
 FLUSH_DELAY 14
 ld r21,Z+
 out _SFR_IO_ADDR(SPDR),r21
 FLUSH_DELAY 14
 ld r21,Z+
 out _SFR_IO_ADDR(SPDR),r21
 dec r20
 breq .Lflush_rows_end
 rjmp .Lflush_rows_tile
.Lflush_rows_end:
 FLUSH_DELAY 14
 sbi _SFR_IO_ADDR(PORTA),4
 subi r16,lo8(-80)
 sbci r17,hi8(-80)
 ldi r21,4
 add r15,r21
 ldi r21,32
 cp r15,r21
 breq .Lflush_rows_done
 rjmp .Lflush_rows_row
.Lflush_rows_done:
 pop r29
 pop r28
 pop r17
 pop r16
 pop r15
 pop r14
 ret

.size FlushRows,.-FlushRows

/* No BG-priority or remote-palette work: a zero nibble already contains
 * exactly the OR value required after ANDing with the transparency mask.
 * Select aligned/shifted pair loops once per row, not once per byte. */
.section .text.BlitBossRows,"ax",@progbits
.global BlitBossRows
.macro BOSS_MERGE
 mov r30,r19
 lpm r25,Z
 ld r24,X
 and r24,r25
 or r24,r19
 st X+,r24
.endm
/* Dispatch once by source parity, destination parity and span width.
 * Each row body has fixed edges and unrolled pairs; no per-row alignment
 * branches or pair-loop counters. All source art is still SPI-sourced. */
BlitBossRows:
 push r12
 push r28
 push r29
 movw r28,r24
 movw r26,r22
 mov r19,r20
 lsr r19
 add r28,r19
 adc r29,r1
 mov r19,r18
 lsr r19
 add r26,r19
 adc r27,r1
 andi r20,1
 swap r20
 andi r18,1
 lsl r18
 lsl r18
 lsl r18
 or r20,r18
 mov r21,r16
 dec r21
 or r21,r20
 ldi r30,lo8(pm(.Lboss_dispatch))
 ldi r31,hi8(pm(.Lboss_dispatch))
 add r30,r21
 adc r31,r1
 ijmp
.Lboss_dispatch:
 rjmp .Lboss_case_0
 rjmp .Lboss_case_1
 rjmp .Lboss_case_2
 rjmp .Lboss_case_3
 rjmp .Lboss_case_4
 rjmp .Lboss_case_5
 rjmp .Lboss_case_6
 rjmp .Lboss_case_7
 rjmp .Lboss_case_8
 rjmp .Lboss_case_9
 rjmp .Lboss_case_10
 rjmp .Lboss_case_11
 rjmp .Lboss_case_12
 rjmp .Lboss_case_13
 rjmp .Lboss_case_14
 rjmp .Lboss_case_15
 rjmp .Lboss_case_16
 rjmp .Lboss_case_17
 rjmp .Lboss_case_18
 rjmp .Lboss_case_19
 rjmp .Lboss_case_20
 rjmp .Lboss_case_21
 rjmp .Lboss_case_22
 rjmp .Lboss_case_23
 rjmp .Lboss_case_24
 rjmp .Lboss_case_25
 rjmp .Lboss_case_26
 rjmp .Lboss_case_27
 rjmp .Lboss_case_28
 rjmp .Lboss_case_29
 rjmp .Lboss_case_30
 rjmp .Lboss_case_31

.macro BOSS_CASE src,dst,width,index
.Lboss_case_\index:
 ldi r31,hi8(sprite_masks)
.Lboss_row_\index:
 .if \dst
  .if \src
   ld r19,Y+
  .else
   ld r19,Y
   swap r19
  .endif
  andi r19,15
  BOSS_MERGE
 .endif
 .rept (\width-\dst)/2
  ld r19,Y+
  .if (\src ^ \dst)
   swap r19
   andi r19,240
   ld r24,Y
   swap r24
   andi r24,15
   or r19,r24
  .endif
  BOSS_MERGE
 .endr
 .if (\width-\dst)&1
  ld r19,Y
  .if (\src ^ \dst)
   swap r19
  .endif
  andi r19,240
  BOSS_MERGE
 .endif
 .if 4-((\width-\dst)/2+\dst+((\width-\dst)&1))
  adiw r26,4-((\width-\dst)/2+\dst+((\width-\dst)&1))
 .endif
 add r28,r10
 adc r29,r1
 .if (\width-\dst)/2+(\src*\dst)
  sbiw r28,(\width-\dst)/2+(\src*\dst)
 .endif
 dec r12
 brne .Lboss_row_\index
 rjmp .Lboss_done
.endm
 BOSS_CASE 0,0,1,0
 BOSS_CASE 0,0,2,1
 BOSS_CASE 0,0,3,2
 BOSS_CASE 0,0,4,3
 BOSS_CASE 0,0,5,4
 BOSS_CASE 0,0,6,5
 BOSS_CASE 0,0,7,6
 BOSS_CASE 0,0,8,7
 BOSS_CASE 0,1,1,8
 BOSS_CASE 0,1,2,9
 BOSS_CASE 0,1,3,10
 BOSS_CASE 0,1,4,11
 BOSS_CASE 0,1,5,12
 BOSS_CASE 0,1,6,13
 BOSS_CASE 0,1,7,14
.Lboss_case_15:
 rjmp .Lboss_done
 BOSS_CASE 1,0,1,16
 BOSS_CASE 1,0,2,17
 BOSS_CASE 1,0,3,18
 BOSS_CASE 1,0,4,19
 BOSS_CASE 1,0,5,20
 BOSS_CASE 1,0,6,21
 BOSS_CASE 1,0,7,22
 BOSS_CASE 1,0,8,23
 BOSS_CASE 1,1,1,24
 BOSS_CASE 1,1,2,25
 BOSS_CASE 1,1,3,26
 BOSS_CASE 1,1,4,27
 BOSS_CASE 1,1,5,28
 BOSS_CASE 1,1,6,29
 BOSS_CASE 1,1,7,30
.Lboss_case_31:
 rjmp .Lboss_done
.Lboss_done:
 pop r29
 pop r28
 pop r12
 ret
.size BlitBossRows,.-BlitBossRows


/* Fetch a clean background tile. Build the packed source, scratch pointer
 * and expansion palette without C integer promotion or a stack frame. */
.section .text.Fetch,"ax",@progbits
.global Fetch
Fetch:
 ldi r18,32
 mul r24,r18
 movw r20,r0
 clr r1
 subi r20,lo8(-(pixels))
 sbci r21,hi8(-(pixels))
 movw r30,r22
 subi r30,lo8(-(arena_bg_index))
 sbci r31,hi8(-(arena_bg_index))
 mov r24,r23
 mul r22,r18
 mov r22,r0
 mov r25,r1
 mul r24,r18
 mov r23,r0
 add r23,r25
 clr r1
 /* arena_bg_index contains 320 entries, followed by 40 raw HUD tiles. */
 cpi r24,1
 brcs .Lfetch_packed
 brne .Lfetch_raw
 /* Low source byte has already been scaled; compare the lookup pointer. */
 ldi r25,hi8(arena_bg_index+320)
 cpi r30,lo8(arena_bg_index+320)
 cpc r31,r25
 brcc .Lfetch_raw
.Lfetch_packed:
#if CHAIN_IMAGE == 3
 lds r25,boss_scene
 tst r25
 breq 1f
 subi r30,lo8(-320)
 sbci r31,hi8(-320)
1:
#endif
 lpm r19,Z
 lsl r19
 ldi r25,hi8(arena_bg_expand)
 add r19,r25
 clr r18
 clr r24
 jmp ReadPackedTile
.Lfetch_raw:
 ldi r18,32
 clr r19
 clr r24
 jmp SpiRamReadInto
.size Fetch,.-Fetch

/* Arena cache: the common resident hit never touches the stack.
 * Misses retain the original pre-drain marker across helper calls, including
 * current-epoch cells that must be re-read from the composited framebuffer. */
.section .text.Cache,"ax",@progbits
.global Cache
Cache:
 movw r30,r24
 subi r30,lo8(-(vram))
 sbci r31,hi8(-(vram))
 ld r18,Z
 cpi r18,253
 brcc .Lcache_miss
 andi r18,127
 st Z,r18
 mov r24,r18
 andi r24,63
 ret
.Lcache_miss:
 push r14
 push r15
 push r16
 push r17
 push r28
 push r29
 movw r16,r24
 mov r14,r18
 movw r28,r30
 lds r24,live_count
 cpi r24,CAPACITY
 brne .Lcache_space
 call ArenaDrain
.Lcache_space:
 movw r30,r16
 lsl r30
 rol r31
 subi r30,lo8(-(arena_row_pair))
 sbci r31,hi8(-(arena_row_pair))
 lpm r18,Z+
 lpm r19,Z
 ldi r30,lo8(actors+18)
 ldi r31,hi8(actors+18)
 add r30,r18
 adc r31,r1
 ld r20,Z
 mov r21,r20
 swap r21
 andi r21,15
 cp r19,r21
 brcc .Lcache_left
 mov r21,r19
.Lcache_left:
 andi r20,15
 inc r19
 cp r20,r19
 brcc .Lcache_right
 mov r20,r19
.Lcache_right:
 swap r21
 or r20,r21
 st Z,r20
 lds r15,live_count
 mov r30,r15
 clr r31
 lsl r30
 rol r31
 subi r30,lo8(-(cells))
 sbci r31,hi8(-(cells))
 st Z+,r16
 st Z,r17
 mov r18,r14
 lds r19,arena_current
 cp r18,r19
 brne .Lcache_clean
 mov r24,r15
 ori r24,64
 st Y,r24
 movw r22,r16
 mov r24,r15
 call ArenaRead
 rjmp .Lcache_loaded
.Lcache_clean:
 st Y,r15
 movw r22,r16
 mov r24,r15
 call Fetch
.Lcache_loaded:
 lds r18,arena_restoring
 tst r18
 brne .Lcache_count
 mov r18,r14
 lds r19,arena_current
 cp r18,r19
 breq .Lcache_count
 lds r18,arena_used
 inc r18
 sts arena_used,r18
.Lcache_count:
 mov r24,r15
 inc r24
 sts live_count,r24
 mov r24,r15
 pop r29
 pop r28
 pop r17
 pop r16
 pop r15
 pop r14
 ret
.size Cache,.-Cache

/* Restore uncovered old cells, retaining only the map iterator across Cache.
 * Cache may drain a full batch; its C ABI preserves Y and r16:r17. */
.section .text.ArenaRestore,"ax",@progbits
.global ArenaRestore
ArenaRestore:
 push r14
 push r16
 push r17
 push r28
 push r29
 ldi r28,lo8(vram)
 ldi r29,hi8(vram)
 lds r14,arena_current
 ldi r18,3
 eor r14,r18
 ldi r16,lo8(vram+320)
 ldi r17,hi8(vram+320)
.Larena_restore_loop:
 ld r24,Y+
 cp r24,r14
 breq .Larena_restore_cell
.Larena_restore_next:
 cp r28,r16
 cpc r29,r17
 brne .Larena_restore_loop
 pop r29
 pop r28
 pop r17
 pop r16
 pop r14
 ret
.Larena_restore_cell:
 movw r24,r28
 subi r24,lo8(vram+1)
 sbci r25,hi8(vram+1)
 call Cache
 ori r24,128
 movw r30,r28
 sbiw r30,1
 st Z,r24
 rjmp .Larena_restore_next
.size ArenaRestore,.-ArenaRestore

/* Alternate the two committed-frame tags instead of rewriting all 320
 * directory entries. The old tag is current XOR 3; restoration removes all
 * old entries before this flip. 255 remains clean in both epochs. */
.section .text.ArenaFinish,"ax",@progbits
.global ArenaFinish
ArenaFinish:
 lds r24,arena_current
 ldi r18,3
 eor r24,r18
 sts arena_current,r24
 ret
.size ArenaFinish,.-ArenaFinish

/* Stream 16-byte groups through an interleaved expansion LUT. Unrolling
 * leaves only 18 cycles per normal byte (19 at a group boundary), while
 * retaining a receive-latch guard after the 16-cycle SPI transfer.
 * bank r24, address r23:r22, destination r21:r20, page-aligned LUT r19:r18. */
.section .text.ReadPacked,"ax",@progbits
.global ReadPacked
ReadPacked:
 ldi r18,4
 rjmp .Lpacked_start
.global ReadPackedTile
ReadPackedTile:
 ldi r18,1
.Lpacked_start:
 movw r26,r20
 mov r20,r19
 cbi _SFR_IO_ADDR(PORTA),4
 ldi r25,3
 out _SFR_IO_ADDR(SPDR),r25
 FLUSH_DELAY 16
 andi r24,1
 out _SFR_IO_ADDR(SPDR),r24
 FLUSH_DELAY 16
 out _SFR_IO_ADDR(SPDR),r23
 FLUSH_DELAY 16
 out _SFR_IO_ADDR(SPDR),r22
 FLUSH_DELAY 16
 ldi r22,255
 out _SFR_IO_ADDR(SPDR),r22
 mov r23,r18
 FLUSH_DELAY 16
.Lpacked_read:
 .rept 15
  in r30,_SFR_IO_ADDR(SPDR)
  out _SFR_IO_ADDR(SPDR),r22
  mov r31,r20
  lsl r30
  adc r31,r1
  lpm r25,Z+
  st X+,r25
  lpm r25,Z
  st X+,r25
  nop
  nop
  nop
 .endr
 in r30,_SFR_IO_ADDR(SPDR)
 out _SFR_IO_ADDR(SPDR),r22
 mov r31,r20
 lsl r30
 adc r31,r1
 lpm r25,Z+
 st X+,r25
 lpm r25,Z
 st X+,r25
 dec r23
 breq .Lpacked_done
 rjmp .Lpacked_read
.Lpacked_done:
 sbi _SFR_IO_ADDR(PORTA),4
 ret
.size ReadPacked,.-ReadPacked

/* Flat sprites need only their occupied rows. Keep the same SPI receive
 * latch guard and LUT expansion, with one four-byte group per source row.
 * The fifth ABI argument, row count in r16, is read without modification. */
.section .text.ReadPackedRows,"ax",@progbits
.global ReadPackedRows
ReadPackedRows:
 movw r26,r20
 mov r20,r19
 cbi _SFR_IO_ADDR(PORTA),4
 ldi r25,3
 out _SFR_IO_ADDR(SPDR),r25
 FLUSH_DELAY 16
 andi r24,1
 out _SFR_IO_ADDR(SPDR),r24
 FLUSH_DELAY 16
 out _SFR_IO_ADDR(SPDR),r23
 FLUSH_DELAY 16
 out _SFR_IO_ADDR(SPDR),r22
 FLUSH_DELAY 16
 ldi r22,255
 out _SFR_IO_ADDR(SPDR),r22
 mov r23,r16
 FLUSH_DELAY 16
.Lpacked_rows_read:
 .rept 3
  in r30,_SFR_IO_ADDR(SPDR)
  out _SFR_IO_ADDR(SPDR),r22
  mov r31,r20
  lsl r30
  adc r31,r1
  lpm r25,Z+
  st X+,r25
  lpm r25,Z
  st X+,r25
  nop
  nop
  nop
 .endr
 in r30,_SFR_IO_ADDR(SPDR)
 out _SFR_IO_ADDR(SPDR),r22
 mov r31,r20
 lsl r30
 adc r31,r1
 lpm r25,Z+
 st X+,r25
 lpm r25,Z
 st X+,r25
 dec r23
 breq .Lpacked_rows_done
 rjmp .Lpacked_rows_read
.Lpacked_rows_done:
 sbi _SFR_IO_ADDR(PORTA),4
 ret
.size ReadPackedRows,.-ReadPackedRows
#endif
