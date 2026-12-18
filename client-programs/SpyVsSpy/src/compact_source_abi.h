#pragma once
/* Optional size form of the established source ABI. Parameters, live low
 * registers and entry SREG are retained; r0 is caller-clobbered as usual.
 * Source routines require r1=0. Select only for non-raster objects and link
 * compact_source_abi.S. No persistent scratch state is required.
 */
#include "source_abi.h"
.purgem SENTER
.macro SENTER
    call spy_compact_source_enter
.endm
.purgem SLEAVE
.macro SLEAVE
    jmp spy_compact_source_leave
.endm
#ifdef SPY_IMPLICIT_SOURCE_CONTEXT
/* Production source objects already share the fixed loaded ZP in r15:r14.
 * The shared entry normalizes r25:r24, replacing the per-call MOVW. Other
 * native/device objects retain the explicit source ABI. */
.purgem SCALL
.macro SCALL name
    call \name
.endm
#endif
