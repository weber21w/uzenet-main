/* Snapshot canonical source OAM from SPI, then use the verified direct-field
 * producer with the relocated compositor. ABI is spy_direct_frame's ABI.
 * Caller provides spy_sparse_oam[256] and owns SPI/stable source state.
 * There is no full 2 KiB internal source-RAM image in this path. The game's
 * separate hot working set and render/cache allocations are not modified.
 */
#include "storage_config.h"
.section .text.spy_direct_oam_frame,"ax",@progbits
.global spy_direct_oam_frame
spy_direct_oam_frame:
    push r20
    push r22
    push r24
    push r25
    ldi r24,hh8(SPY_SPI_STATE+0x200)
    ldi r22,lo8(SPY_SPI_STATE+0x200)
    ldi r23,hi8(SPY_SPI_STATE+0x200)
    ldi r20,lo8(spy_sparse_oam)
    ldi r21,hi8(spy_sparse_oam)
    clr r18
    ldi r19,1
    call SpiRamReadInto
    pop r25
    pop r24
    pop r22
    pop r20
    jmp spy_direct_oam_compose
#define spy_sparse_line spy_sparse_oam_line
#define spy_direct_frame spy_direct_oam_compose
#define spy_direct_frame_publish spy_direct_oam_publish
#include "direct_frame.S"
