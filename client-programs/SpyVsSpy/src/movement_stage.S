/* Original $A564/$A5D4/$A5FC and complete $9B0C..$9B18, native AVR.
 * r25:r24=loaded source ZP; r24=status. Preserve r2-r17/Y/r1=0.
 * The $9D/$9E values 3,4,$19 clear the corresponding $1D/$3D bit $10.
 * Source work/NMI timing and complete main-loop integration remain separate.
 */
#include "source_abi.h"
SPUBLIC spy_room_flag_upper_a564,.Lupper
SPUBLIC spy_room_flag_lower_a5d4,.Llower
SPUBLIC spy_room_flags_a5fc,.Lboth
SPUBLIC spy_movement_stage_9b0c,.Lstage

.section .text.spy_movement_stage,"ax",@progbits
.Lupper:
    ZGET r18,0x9d
    cpi r18,25
    breq .Lupper_clear
    cpi r18,3
    breq .Lupper_clear
    cpi r18,4
    brne .Lok
.Lupper_clear:
    ZGET r18,0x1d
    andi r18,0xef
    ZSET 0x1d,r18
    rjmp .Lok
.Llower:
    ZGET r18,0x9e
    cpi r18,25
    breq .Llower_clear
    cpi r18,3
    breq .Llower_clear
    cpi r18,4
    brne .Lok
.Llower_clear:
    ZGET r18,0x3d
    andi r18,0xef
    ZSET 0x3d,r18
    rjmp .Lok
.Lboth:
    call .Lupper
    rjmp .Llower
.Lstage:
    SCALL spy_boundary_da55
    tst r24
    brne .Lreturn
    SCALL spy_probe_players_96b3
    tst r24
    brne .Lreturn
    call .Lboth
    SCALL spy_players_overlap_f13c
.Lreturn:
    ret
.Lok:
    clr r24
    ret
