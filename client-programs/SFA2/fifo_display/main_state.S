/* GPL-3.0-or-later. Game-owned compositor/control storage, AVR byte layout.
 * One-byte producer/consumer publications retain their separate ownership. */
.macro ZERO name,bytes
.section .bss.\name,"aw",@nobits
.global \name
.type \name,@object
.size \name,\bytes
\name: .space \bytes
.endm
.macro BYTE name,value
.section .data.\name,"aw",@progbits
.global \name
.type \name,@object
.size \name,1
\name: .byte \value
.endm
.macro WORD name,value
.section .data.\name,"aw",@progbits
.global \name
.type \name,@object
.size \name,2
\name: .word \value
.endm
ZERO load_step,2
ZERO load_fraction,2
WORD loaded_fighters,65535
BYTE loaded_stage,255
BYTE loaded_music,255
ZERO loaded_alternate,1
WORD loaded_versus,65535
ZERO loaded_menu,1
ZERO dialogue_pages,1
ZERO menu_idle_dirty,1
ZERO boot_loaded,4
ZERO load_pixel,1
ZERO walk_ready,1
ZERO walk_error,1
ZERO walk_busy,1
ZERO walk_missed,1
ZERO walk_spi_banks,1
ZERO walk_load_bytes,4
ZERO walk_load_count,2
WORD walk_front,61
ZERO walk_presentations,2
ZERO walk_shown,6
BYTE back,62
ZERO history,20
ZERO current,10
ZERO history_graphics,8
ZERO dirty_actor,2
ZERO history_camera,2
ZERO base_scroll,1
ZERO old_base_scroll,1
ZERO row_shift,2
ZERO scene_background,4
ZERO super_bg,1
ZERO repaint_part,1
ZERO history_banner,2
ZERO banner,1
ZERO banner_slide,1
BYTE banner_y,52
ZERO history_slide,2
ZERO banner_dirty,1
ZERO bounds,1536
ZERO walk_scanrows,387
WORD walk_scanstart,walk_scanrows
ZERO actors,16
.global walk_actors
.set walk_actors,actors
ZERO walk_vertical_flip,2
ZERO walk_first_actor,1
ZERO walk_actions,2
ZERO actions,2
ZERO line,1
ZERO frame_cache,28
.section .data.frame_ids,"aw",@progbits
.global frame_ids
.type frame_ids,@object
.size frame_ids,4
frame_ids: .word 0,48
ZERO walk_scene_tick,2
WORD x,0x7008
WORD left,0x0100
ZERO frame,1
BYTE camera,120
ZERO input_queue,36
ZERO work_skips,1
ZERO hud_defer,1
ZERO capture_input_enabled,1
ZERO hud_pending,2
ZERO hud_combo,2
ZERO hud_phase,1
ZERO hud_sides,1
BYTE hud_seconds,255
ZERO hud_hp,2
ZERO hud_wins,2
ZERO hud_super,2
ZERO hud_flash,2
ZERO effects,24
.global walk_effects
.set walk_effects,effects
ZERO hit_spark,2
ZERO effect_history,48
ZERO dirty_effect,2
ZERO dirty_top,1
ZERO dirty_bottom,1

/* One contiguous invalidation group: all reset to255 at asset transitions. */
.section .data.main_invalidations,"aw",@progbits
.global main_invalidations,cached_ids,bounds_ids,history_bg,hud_opponent
.type main_invalidations,@object
.size main_invalidations,11
main_invalidations:
.type cached_ids,@object
.size cached_ids,4
cached_ids: .word 65535,65535
.type bounds_ids,@object
.size bounds_ids,4
bounds_ids: .word 65535,65535
.type history_bg,@object
.size history_bg,2
history_bg: .byte 255,255
.type hud_opponent,@object
.size hud_opponent,1
hud_opponent: .byte 255
