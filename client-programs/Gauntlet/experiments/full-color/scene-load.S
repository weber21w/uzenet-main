#include <avr/io.h>
#include "cache-layout.h"
#include "asset-catalog.h"
/* Cold, blocked display only. File headers match trusted flash descriptors;
 * SD bytes never choose destinations/counts. CRC16/IBM covers all segments.
 * Result: 0 OK, 1 mount, 2 open, 3 header, 4 payload read, 5 payload CRC,
 * 6 insufficient SPI RAM. Caller has initialized gauntlet_spi_banks.
 * Both success and failure leave busy set; SceneInit publishes on success.
 */
#if FC_RAM_PATTERN_COUNT < 1 || FC_RAM_PATTERN_COUNT > 64
#error Scene loader requires 1..64 background patterns
#endif
#if FC_JOB_STREAM_USED_BYTES < 1 || FC_JOB_STREAM_USED_BYTES > FC_JOB_STREAM_BYTES
#error Scene overlay stream exceeds its SPI reservation
#endif
#define FC_BASE_LEVEL_PAYLOAD_BYTES (FC_WORLD_SCENE_BYTES+FC_RAM_PATTERN_COUNT*32+FC_JOB_STREAM_USED_BYTES+FC_TERRAIN_LOOKUP_BYTES)
#if FC_PREBAKED_MONSTERS
#define FC_LEVEL_PAYLOAD_BYTES (FC_BASE_LEVEL_PAYLOAD_BYTES+FC_MONSTER_COMMAND_BYTES)
#else
#define FC_LEVEL_PAYLOAD_BYTES FC_BASE_LEVEL_PAYLOAD_BYTES
#endif
.section .text.FullColorSceneLoad,"ax",@progbits
.global FullColorSceneLoad,FullColorArtLoad,FullColorAssetLoad
.type FullColorSceneLoad,@function
FullColorSceneLoad:
    ldi r24,lo8(.Lscene_descriptor)
    ldi r25,hi8(.Lscene_descriptor)
    rjmp FullColorAssetLoad
.size FullColorSceneLoad,.-FullColorSceneLoad
.type FullColorArtLoad,@function
FullColorArtLoad:
    ldi r24,lo8(.Lart_descriptor)
    ldi r25,hi8(.Lart_descriptor)
    rjmp FullColorAssetLoad
.size FullColorArtLoad,.-FullColorArtLoad
.type FullColorAssetLoad,@function
FullColorAssetLoad:
    ldi r18,1
    sts fc_busy,r18
    lds r18,gauntlet_spi_banks
    cpi r18,FC_REQUIRED_SPI_BANKS
    brsh 1f
    ldi r24,6
    ret
1:
    .irp n,12,13,14,15,16,17,28,29
    push r\n
    .endr
    push r1
    push r1
    movw r28,r24
    ldi r24,lo8(s240_workspace)
    ldi r25,hi8(s240_workspace)
    call pf_mount
    tst r24
    breq 1f
    ldi r24,1
    rjmp .Lasset_return
1:  movw r30,r28
    lpm r24,Z+
    lpm r13,Z+
    lpm r12,Z+
    movw r28,r30
    call BootFsOpen
    tst r24
    breq 1f
    ldi r24,2
    rjmp .Lasset_return
1:  ldi r24,lo8(s240_workspace+41)
    ldi r25,hi8(s240_workspace+41)
    mov r22,r13
    subi r22,-2
    clr r23
    call ReadExact
    tst r24
    breq .Lasset_header_error
    ldi r26,lo8(s240_workspace+41)
    ldi r27,hi8(s240_workspace+41)
    movw r30,r28
    mov r18,r13
2:  ld r24,X+
    lpm r19,Z+
    cp r24,r19
    brne .Lasset_header_error
    dec r18
    brne 2b
    movw r28,r30
    ld r14,X+
    ld r15,X
    in r16,_SFR_IO_ADDR(SPL)
    in r17,_SFR_IO_ADDR(SPH)
    subi r16,lo8(-1)
    sbci r17,hi8(-1)
    movw r30,r16
    ldi r24,255
    st Z+,r24
    st Z,r24
.Lasset_segment:
    movw r30,r28
    .irp n,22,23,24
    lpm r\n,Z+
    .endr
    clr r25
    .irp n,18,19,20
    lpm r\n,Z+
    .endr
    clr r21
    movw r28,r30
    call StreamAsset
    tst r24
    breq 1f
    ldi r24,4
    rjmp .Lasset_return
1:  dec r12
    brne .Lasset_segment
    movw r30,r16
    ld r18,Z+
    ld r19,Z
    cp r18,r14
    cpc r19,r15
    breq .Lasset_return
    ldi r24,5
    rjmp .Lasset_return
.Lasset_header_error:
    ldi r24,3
.Lasset_return:
    pop r0
    pop r0
    .irp n,29,28,17,16,15,14,13,12
    pop r\n
    .endr
    ret
.size FullColorAssetLoad,.-FullColorAssetLoad
/* All supported destinations and lengths fit 24 bits. StreamAsset keeps its
 * existing 32-bit C ABI; the omitted top bytes are explicitly zeroed above. */
.macro fc_asset_segment address,count
    .if (\address) > 0xffffff
    .error "Asset destination exceeds compact descriptor"
    .endif
    .if (\count) > 0xffffff
    .error "Asset length exceeds compact descriptor"
    .endif
    .byte lo8(\address),hi8(\address),hh8(\address)
    .byte lo8(\count),hi8(\count),hh8(\count)
.endm
.Lscene_descriptor:
#if FC_PREBAKED_MONSTERS
    .byte ASSET_FCLEVEL,6,5
#if FC_TEXTURE_TERRAIN
    .ascii "FCT6"
#elif FC_RECOLOR_TERRAIN
    .ascii "FCR6"
#else
    .ascii "FCM6"
#endif
#else
    .byte ASSET_FCLEVEL,6,4
    .ascii "FCM4"
#endif
    .word FC_LEVEL_PAYLOAD_BYTES
    fc_asset_segment FC_WORLD_GRID_BASE,FC_WORLD_SCENE_BYTES
    fc_asset_segment FC_BACKGROUNDS_BASE,FC_RAM_PATTERN_COUNT*32
    fc_asset_segment FC_JOB_STREAM_BASE,FC_JOB_STREAM_USED_BYTES
    fc_asset_segment FC_TERRAIN_LOOKUP_BASE,FC_TERRAIN_LOOKUP_BYTES
#if FC_PREBAKED_MONSTERS
    fc_asset_segment FC_MONSTER_COMMAND_BASE,FC_MONSTER_COMMAND_BYTES
#endif
.Lart_descriptor:
    .byte ASSET_FCART,8,1
    .ascii "FCA1"
    .long FC_ATLAS_BYTES
    fc_asset_segment FC_ATLAS_BASE,FC_ATLAS_BYTES
