/* Complete original $9B39..$9B54 order, native AVR backends.
 * Loaded ZP r25:r24, status r24; preserve r2-r17/Y/r1=0.
 * Requires the unfinished production device/source-work driver bindings.
 */
#include "source_abi.h"
SPUBLIC spy_gameplay_stage_9b39,.Lstage
.macro STAGE name
    SCALL \name
    tst r24
    breq .Lnext\@
    ret
.Lnext\@:
.endm
.section .text.spy_gameplay_stage,"ax",@progbits
.Lstage:
    STAGE spy_animation_89b9
    STAGE spy_combat_both_a606
    STAGE spy_inhibit_both_f9de
    STAGE spy_poison_both_ed6d
    STAGE spy_actions_both_a333
    STAGE spy_death_both_e119
    STAGE spy_expiry_both_efe6
    STAGE spy_reject_daac
    STAGE spy_source_project_9bb4
    clr r24
    ret
