/* Existing kernel/raster preparation, preceded by a native source-to-plan
 * call in the former standalone-audio fixture slot. No host plan is supplied.
 * The cold OAM window aliases the 256-byte palette tables, then those tables
 * are rebuilt before video is enabled. Inline audio at $0200 stays disjoint.
 */
#define spy_inline_output spy_mux_native_dispatch
#include "mux_field_fixture.S"
.section .bss
.global mux_native_control,mux_native_mask,mux_native_status
mux_native_control: .skip 1
mux_native_mask: .skip 1
mux_native_status: .skip 1
.section .text.spy_mux_native_dispatch,"ax",@progbits
.global spy_mux_native_dispatch
spy_mux_native_dispatch:
    ldi r24,lo8(mux_fg_cache)
    ldi r25,hi8(mux_fg_cache)
    lds r22,mux_native_control
    lds r20,mux_native_mask
    call spy_mux_native_field
    sts mux_native_status,r24
    sts mux_field_kind,r1
    ret
