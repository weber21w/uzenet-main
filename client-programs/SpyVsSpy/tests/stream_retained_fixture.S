#define spy_stream_background spy_test_retained_render
#include "stream_fixture.S"
#undef spy_stream_background
.section .text.spy_test_retained_render,"ax",@progbits
.global spy_test_retained_render
spy_test_retained_render:
    call spy_stream_front_restore
    jmp spy_runtime_render
