/* Preserve independently allocated game/cache state while producing a field
 * with only its OAM window. This is a memory/semantic fixture, not gameplay.
 */
.section .bss
.global oam_hot_guard,spy_sparse_oam,oam_cache_guard,oam_meta_guard,oam_palette_guard,oam_audio_guard
oam_hot_guard: .skip 416
spy_sparse_oam: .skip 256
oam_cache_guard: .skip 1024
oam_meta_guard: .skip 96
oam_palette_guard: .skip 256
oam_audio_guard: .skip 24
.balign 256
#define spy_sparse_line spy_direct_oam_frame
#include "sparse_fixture.S"
