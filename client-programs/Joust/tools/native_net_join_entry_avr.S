#include "native_net_queries_avr.h"
#if WITH_UZENET
/* Caller gates WAIT / JOINING. Arguments: n r24, reply r22:r23,
 * saved pump time r20:r21. Return 0 for ordinary dispatch, 1 to continue RX,
 * 2 to break RX after frontend rejection. Commit transfer metadata before
 * JoinPlayer2, and only freeze presentation after a successful callback. */
.section .text.JoustNet_JoinEntry,"ax",@progbits
.global JoustNet_JoinEntry
.type JoustNet_JoinEntry,@function
JoustNet_JoinEntry:
    cpi r24,4
    brne .Ljoin_entry_unhandled
    movw r30,r22
    ldd r24,Z+3
    ldi r18,JN_UPLOAD
    cpi r24,1
    breq .Ljoin_entry_store
    cpi r24,2
    brne .Ljoin_entry_unhandled
    ldi r18,JN_DOWNLOAD
.Ljoin_entry_store:
    sts joust_network_phase,r18
    sts net+JN_CURSOR+1,r1
    sts net+JN_CURSOR,r1
    sts net+JN_STARTED+1,r21
    sts net+JN_STARTED,r20
    /* Re-read after the stores, even if reply storage aliases a cursor or
     * timestamp byte. There is no reply inspection after the callback. */
    ldd r24,Z+3
    cpi r24,1
    brne .Ljoin_entry_freeze
    call JoustFrontend_JoinPlayer2
    tst r24
    breq .Ljoin_entry_failed
.Ljoin_entry_freeze:
    ldi r24,1
    sts joust_frontend_mode,r24
    ret
.Ljoin_entry_unhandled:
    clr r24
    ret
.Ljoin_entry_failed:
    call JoustNet_Fail
    ldi r24,2
    ret
.size JoustNet_JoinEntry,.-JoustNet_JoinEntry
#endif
