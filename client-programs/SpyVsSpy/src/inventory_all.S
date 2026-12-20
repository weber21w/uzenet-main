/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original $856F..$857D: discard both held items, including case1, in order.
 * Original TXA/PHA ... PLA/TAX restores incoming X and returns the same A.
 * r25:r24 = loaded source ZP; r22 = original X (any byte). Return r24=status,
 * r22=original X/returned A. Preserve r2-r17/Y and r1=0. Stop on backend error.
 * No reachable caller is currently known; direct original execution verifies
 * effects/returned A, not source instruction time, flags or full gameplay.
 */
#include "source_abi.h"
.section .text.spy_inventory_discard_both_856f,"ax",@progbits
.global spy_inventory_discard_both_856f
spy_inventory_discard_both_856f:
    SENTER
    mov r17,r22
    clr r22
    SCALL spy_item_discard_85ae
    tst r24
    brne .Linventory_all_done
    ldi r22,32
    SCALL spy_item_discard_85ae
.Linventory_all_done:
    mov r22,r17
    SLEAVE
