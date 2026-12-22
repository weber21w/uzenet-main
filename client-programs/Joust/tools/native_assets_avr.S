#include "joust_native_assets.inc"

.section .joust_native_state,"aw",@nobits
.macro reserve name,size
    .global \name
    .type \name,@object
\name:
    .zero \size
    .size \name,.-\name
.endm
reserve joust_native_tile_scratch,(VRAM_TILES_H*SCREEN_TILES_V+7)/8
reserve joust_native_candidate_blits,1
reserve joust_native_candidate_end,1
reserve joust_native_command,4
reserve joust_native_object_plan,8
reserve joust_native_plan_preview,5
reserve joust_native_stream_phase,1
reserve joust_native_tile_limit,1
