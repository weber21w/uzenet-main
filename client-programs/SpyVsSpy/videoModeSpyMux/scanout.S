/* Sequential MUXR records drive mixed original BG/FG rows and cache refills.
 * Test inputs are preplanned by the host. Native planning/source scheduling
 * and the known dense-OAM capacity failure remain open. All code is resident.
 */
#define VIDEO _SFR_IO_ADDR(DATA_PORT)
#include "src/apu_inline.h"
.section .noinit,"aw",@nobits
.global mux_fg_cache,mux_lut,palette
mux_fg_cache: .skip 1536+35
.balign 256
mux_lut:
palette: .skip 1025
.section .bss
.global mux_palette_bands,spy_packed_palrow,spy_packed_audio
.global mux_stream_pointer,mux_reload_required,mux_reload_due,mux_reset_calls,mux_reload_late
mux_palette_bands: .skip 240
spy_packed_palrow: .skip 16
spy_packed_audio: .skip 24
mux_stream_pointer: .skip 2
mux_reload_required: .skip 1
mux_reload_due: .skip 1
mux_reset_calls: .skip 1
mux_reload_late: .skip 1
.section .text
.global InitializeVideoMode,DisplayLogo,VideoModeVsync,spy_video_mux,mux_field_finished
InitializeVideoMode:
    sts render_lines_count,r1
    jmp InitSound
DisplayLogo:
    ret
VideoModeVsync:
    lds r24,render_lines_count
    tst r24
    brne .Lmux_vsync_done
    lds r24,sync_flags
    ori r24,SYNC_FLAG_VSYNC
    sts sync_flags,r24
.Lmux_vsync_done:
    ret
spy_video_mux:
    WAIT r16,1246
    ldi r24,1
    lds r22,mux_stream_pointer
    lds r23,mux_stream_pointer+1
    call spy_sparse_prefetch_begin
    ldi r22,lo8(mux_palette_bands)
    ldi r23,hi8(mux_palette_bands)
    ldi r17,16
    ldi r16,240
    mov r3,r16
    clr r2
.Lmux_field_line:
    call spy_mux_hsync
    call spy_mux_prefix
    call spy_mux_draw_line
    dec r3
    breq .Lmux_field_end
    dec r17
    brne .Lmux_same_palette
    subi r22,lo8(-16)
    sbci r23,hi8(-16)
    ldi r17,16
    rjmp .Lmux_palette_ready
.Lmux_same_palette:
    WAIT r16,4
.Lmux_palette_ready:
    WAIT r16,17
    out _SFR_IO_ADDR(SPDR),r1
    in r24,_SFR_IO_ADDR(SPDR)
    st Z+,r24
    WAIT r16,4
    rjmp .Lmux_field_line
.Lmux_field_end:
    WAIT r16,6
    out _SFR_IO_ADDR(SPDR),r1
    in r24,_SFR_IO_ADDR(SPDR)
    st Z+,r24
    sbi _SFR_IO_ADDR(PORTA),PA4
.global mux_field_cache_complete
mux_field_cache_complete:
    WAIT r16,22
    rcall hsync_pulse
mux_field_finished:
    lds r24,mux_reload_required
    sts mux_reload_due,r24
    clr r1
    lds r30,sync_flags
    ldi r20,SYNC_FLAG_FIELD
    ori r30,SYNC_FLAG_VSYNC
    eor r30,r20
    sts sync_flags,r30
    ldi r30,(1<<OCF1B)|(1<<OCF1A)|(1<<TOV1)
    sts _SFR_MEM_ADDR(TIFR1),r30
    ret
#include "data/sparse/mux-field-scanline.inc"
