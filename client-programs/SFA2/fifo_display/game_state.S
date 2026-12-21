/* GPL-3.0-or-later. Canonical game/presentation state and rollback ranges.
 * All simulation ranges retain the established byte order and size. */
#include "voice_event_ids.h"
.macro ZERO name,bytes
.section .bss.\name,"aw",@nobits
.global \name
.type \name,@object
.size \name,\bytes
\name: .space \bytes
.endm
ZERO game,145
ZERO spark_x,4
ZERO spark_height,2
ZERO game_cpu_defer,1
ZERO game_opponent,1
ZERO game_player,1
ZERO game_menu,1
ZERO game_campaign,1
ZERO game_gui_sound,1
ZERO game_mode,1
.section .data.game_difficulty,"aw",@progbits
.global game_difficulty
.type game_difficulty,@object
.size game_difficulty,1
game_difficulty: .byte 1
ZERO game_title_choice,1
ZERO game_pause,1
ZERO game_select_slot,1
ZERO select_first,1
ZERO pause_owner,1
ZERO game_prefight,2
ZERO game_seconds,1
ZERO game_display_wins,2
ZERO round_subsecond,1
ZERO game_fight_voice,1
ZERO round_trackers,56
ZERO taunt_used,1
ZERO custom_combos,11
.global custom_timer,custom_flags,custom_pause,custom_fraction,custom_invulnerable
.set custom_timer,custom_combos
.set custom_flags,custom_combos+2
.set custom_pause,custom_combos+3
.set custom_fraction,custom_combos+5
.set custom_invulnerable,custom_combos+9
.size custom_timer,2
.size custom_flags,1
.size custom_pause,2
.size custom_fraction,4
.size custom_invulnerable,2
.macro ALIAS name,offset,bytes
.global \name
.type \name,@object
.set \name,round_trackers+\offset
.size \name,\bytes
.endm
ALIAS command_motion,0,12
ALIAS sequence_age_high,12,2
ALIAS sequence_air_bias,14,2
ALIAS roll_motion,16,4
ALIAS roll_buffer,20,2
ALIAS super_motion,22,8
ALIAS sequence_move,30,2
ALIAS sequence_action,32,6
ALIAS super_frame,38,10
ALIAS shot_wait,48,2
ALIAS shot_super,50,1
ALIAS ko_slow,51,1
ALIAS ko_divider,52,1
ALIAS cpu_due,53,1
ALIAS shot_released,54,1
ALIAS round_timeout,55,1
ZERO command_throw_profile,2
ZERO command_victim_pose,2
.section .data.game_voice,"aw",@progbits
.global game_voice
.type game_voice,@object
.size game_voice,2
game_voice: .byte VOICE_NONE,VOICE_NONE
ZERO game_sfx,2
ZERO game_meter_flash,2
ZERO game_super_ko,1
ZERO hurt_voice_next,2
ZERO super_combat,62
ZERO shot_y,4
ZERO teleport_step,4
ZERO game_meter_event,1
ZERO presentation_mode,1
ZERO presentation_mask,1
ZERO presentation_cursor,4
ZERO presentation_wait,2
ZERO presentation_pose,4

.section .progmem.net_state,"a",@progbits
.global net_state,net_state_count
.type net_state,@object
net_state:
.set NetStateBytes,0
.macro RANGE name,bytes
    .word \name
    .byte \bytes
    .set NetStateBytes,NetStateBytes+\bytes
.endm
RANGE game,145
RANGE game_player,1
RANGE game_opponent,1
RANGE game_menu,1
RANGE game_mode,1
RANGE game_difficulty,1
RANGE game_campaign,1
RANGE game_pause,1
RANGE game_select_slot,1
RANGE select_first,1
RANGE pause_owner,1
RANGE game_prefight,2
RANGE game_seconds,1
RANGE round_subsecond,1
RANGE round_timeout,1
RANGE sequence_action,6
RANGE sequence_move,2
RANGE sequence_age_high,2
RANGE sequence_air_bias,2
RANGE command_throw_profile,2
RANGE command_victim_pose,2
RANGE shot_super,1
RANGE ko_slow,1
RANGE ko_divider,1
RANGE super_motion,8
RANGE command_motion,12
RANGE super_frame,10
RANGE super_combat,62
RANGE shot_wait,2
RANGE shot_released,1
RANGE shot_y,4
RANGE teleport_step,4
RANGE roll_motion,4
RANGE roll_buffer,2
RANGE taunt_used,1
RANGE custom_combos,11
RANGE presentation_mode,1
RANGE presentation_mask,1
RANGE presentation_cursor,4
RANGE presentation_wait,2
RANGE presentation_pose,4
RANGE game_title_choice,1
RANGE game_display_wins,2
RANGE game_meter_flash,2
RANGE game_super_ko,1
RANGE hurt_voice_next,2
RANGE game_voice,2
RANGE game_sfx,2
RANGE game_meter_event,1
RANGE game_gui_sound,1
.size net_state,.-net_state
.type net_state_count,@object
.size net_state_count,1
net_state_count: .byte (.-net_state)/3
.if NetStateBytes != 326
.error "SFA2 canonical snapshot must be326 bytes including extra mechanics"
.endif
