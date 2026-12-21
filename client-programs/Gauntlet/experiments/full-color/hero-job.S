/* Four-piece hero, one frame read. Map descriptors share cells between
 * pieces. Keep one clean background slot beyond the nine possible outputs.
 * HUD holds frame 0x520..59f, source 5a0..5c7, slots 5c8..5cb and counters.
 */
#include "spi-layout.h"
#ifndef FC_HERO_BACKGROUND_INDEX
#define FC_HERO_BACKGROUND_INDEX 0
#endif
.global FullColorHeroJob
FullColorHeroJob:
    lds r18,fc_actor_class
    cpi r18,3
    brne 2f
    lds r18,fc_actor_pose
    cpi r18,24
    brsh 2f
#ifndef FC_PREPARED_HERO_BACKGROUND
    ldi r24,(FC_BACKGROUND_TILES_BASE >> 16)
    ldi r22,lo8(FC_BACKGROUND_TILES_BASE+FC_HERO_BACKGROUND_INDEX*32)
    ldi r23,hi8(FC_BACKGROUND_TILES_BASE+FC_HERO_BACKGROUND_INDEX*32)
    ldi r20,FC_PIECE_FIRST_SLOT+9
    call FullColorTileLoad
#endif
    call FullColorHeroBackgrounds
    sts 0x5e1,r1
    ldi r18,FC_PIECE_FIRST_SLOT
    sts 0x5e2,r18
1:  call FullColorPieceJob
    lds r18,0x5e1
    inc r18
    sts 0x5e1,r18
    cpi r18,4
    brne 1b
    ret
2:  clr r24
    ret

/* Fan out each clean row to nine reserved cells while it is in registers. */
FullColorHeroBackgrounds:
#if FC_COMPACT_HERO
    push r16
    ldi r16,FC_PIECE_FIRST_SLOT
1:  ldi r18,FC_PIECE_FIRST_SLOT+9
    mov r20,r16
    call FullColorCacheCopy
    inc r16
    cpi r16,FC_PIECE_FIRST_SLOT+9
    brlo 1b
    pop r16
    ret
#else
    ldi r30,lo8(0x600+(FC_PIECE_FIRST_SLOT+9)*4)
    ldi r31,hi8(0x600+(FC_PIECE_FIRST_SLOT+9)*4)
    ldi r26,lo8(0x600+FC_PIECE_FIRST_SLOT*4)
    ldi r27,hi8(0x600+FC_PIECE_FIRST_SLOT*4)
    ldi r25,8
3:  ld r18,Z+
    ld r19,Z+
    ld r20,Z+
    ld r21,Z+
    ldi r24,9
4:  st X+,r18
    st X+,r19
    st X+,r20
    st X+,r21
    dec r24
    brne 4b
    sbiw r30,4
    sbiw r26,36
    inc r31
    inc r27
    dec r25
    brne 3b
    ret
#endif
