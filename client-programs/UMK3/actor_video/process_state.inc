/* Foreground-owned state reset together at the beginning of a round.
 * IRQ-owned video/input/audio state stays outside this block. */
#pragma once
typedef struct __attribute__((packed)){
    u8 mk_launch_height[2];
    u8 mk_action[2];
    u8 mk_action_tick[2];
    u8 mk_hit_latched[2];
    u16 mk_hits[2];
    u16 mk_damage[2];
    u16 mk_blocks[2];
    u16 mk_motion_remainder[2];
    u16 mk_jump_fraction[2];
    u8 mk_stance[2];
    u8 mk_movement_step[2];
    u8 mk_movement_tick[2];
    u8 mk_movement_done[2];
    u8 mk_jump_height[2];
    u8 mk_guard_stun[2];
    u8 mk_native_jump[2];
    u8 mk_walk_tick[2];
    s8 mk_native_y[2];
    u8 mk_running[2];
    u8 mk_run_delay[2];
    u8 mk_run_tick[2];
    u8 native_power[2];
    u8 mk_punch_variant[2];
    u8 mk_punch_pending[2];
    u8 punch_low[2];
    u8 mk_skill_step[2];
    u8 mk_skill_tick[2];
    u8 mk_stun[2];
    u8 mk_projectile[2];
    u8 mk_projectile_age[2];
    u8 position_fraction[2];
    u8 sky_break[2];
    u8 motion_age[2];
    u8 motion_total[2];
    u8 motion_last_age[2];
    u16 motion_history[2];
    u8 mk_combo_phase[2];
    u8 mk_combo_outcome[2];
    u8 mk_combo_buttons[2];
    u8 mk_combo_hits[2];
    u8 mk_damage_scale[2];
    u8 mk_no_block[2];
    u8 mk_air_chain[2];
    u8 mk_reaction[2];
    u8 mk_react_age[2];
    u8 mk_react_elapsed[2];
    u8 mk_react_blocks[2];
    u8 react_edge[2];
    u8 mk_no_repell;
} MkProcessState;
MkProcessState process_state __asm__("mk_process_state") __attribute__((used,externally_visible));
_Static_assert(__builtin_offsetof(MkProcessState,mk_launch_height)==0,"Round state/debugger ABI");
__asm__(".global mk_launch_height\n.set mk_launch_height,mk_process_state+0");
#define mk_launch_height (process_state.mk_launch_height)
_Static_assert(__builtin_offsetof(MkProcessState,mk_action)==2,"Round state/debugger ABI");
__asm__(".global mk_action\n.set mk_action,mk_process_state+2");
#define mk_action (process_state.mk_action)
_Static_assert(__builtin_offsetof(MkProcessState,mk_action_tick)==4,"Round state/debugger ABI");
__asm__(".global mk_action_tick\n.set mk_action_tick,mk_process_state+4");
#define mk_action_tick (process_state.mk_action_tick)
_Static_assert(__builtin_offsetof(MkProcessState,mk_hit_latched)==6,"Round state/debugger ABI");
__asm__(".global mk_hit_latched\n.set mk_hit_latched,mk_process_state+6");
#define mk_hit_latched (process_state.mk_hit_latched)
_Static_assert(__builtin_offsetof(MkProcessState,mk_hits)==8,"Round state/debugger ABI");
__asm__(".global mk_hits\n.set mk_hits,mk_process_state+8");
#define mk_hits (process_state.mk_hits)
_Static_assert(__builtin_offsetof(MkProcessState,mk_damage)==12,"Round state/debugger ABI");
__asm__(".global mk_damage\n.set mk_damage,mk_process_state+12");
#define mk_damage (process_state.mk_damage)
_Static_assert(__builtin_offsetof(MkProcessState,mk_blocks)==16,"Round state/debugger ABI");
__asm__(".global mk_blocks\n.set mk_blocks,mk_process_state+16");
#define mk_blocks (process_state.mk_blocks)
_Static_assert(__builtin_offsetof(MkProcessState,mk_motion_remainder)==20,"Round state/debugger ABI");
__asm__(".global mk_motion_remainder\n.set mk_motion_remainder,mk_process_state+20");
#define mk_motion_remainder (process_state.mk_motion_remainder)
_Static_assert(__builtin_offsetof(MkProcessState,mk_jump_fraction)==24,"Round state/debugger ABI");
__asm__(".global mk_jump_fraction\n.set mk_jump_fraction,mk_process_state+24");
#define mk_jump_fraction (process_state.mk_jump_fraction)
_Static_assert(__builtin_offsetof(MkProcessState,mk_stance)==28,"Round state/debugger ABI");
__asm__(".global mk_stance\n.set mk_stance,mk_process_state+28");
#define mk_stance (process_state.mk_stance)
_Static_assert(__builtin_offsetof(MkProcessState,mk_movement_step)==30,"Round state/debugger ABI");
__asm__(".global mk_movement_step\n.set mk_movement_step,mk_process_state+30");
#define mk_movement_step (process_state.mk_movement_step)
_Static_assert(__builtin_offsetof(MkProcessState,mk_movement_tick)==32,"Round state/debugger ABI");
__asm__(".global mk_movement_tick\n.set mk_movement_tick,mk_process_state+32");
#define mk_movement_tick (process_state.mk_movement_tick)
_Static_assert(__builtin_offsetof(MkProcessState,mk_movement_done)==34,"Round state/debugger ABI");
__asm__(".global mk_movement_done\n.set mk_movement_done,mk_process_state+34");
#define mk_movement_done (process_state.mk_movement_done)
_Static_assert(__builtin_offsetof(MkProcessState,mk_jump_height)==36,"Round state/debugger ABI");
__asm__(".global mk_jump_height\n.set mk_jump_height,mk_process_state+36");
#define mk_jump_height (process_state.mk_jump_height)
_Static_assert(__builtin_offsetof(MkProcessState,mk_guard_stun)==38,"Round state/debugger ABI");
__asm__(".global mk_guard_stun\n.set mk_guard_stun,mk_process_state+38");
#define mk_guard_stun (process_state.mk_guard_stun)
_Static_assert(__builtin_offsetof(MkProcessState,mk_native_jump)==40,"Round state/debugger ABI");
__asm__(".global mk_native_jump\n.set mk_native_jump,mk_process_state+40");
#define mk_native_jump (process_state.mk_native_jump)
_Static_assert(__builtin_offsetof(MkProcessState,mk_walk_tick)==42,"Round state/debugger ABI");
__asm__(".global mk_walk_tick\n.set mk_walk_tick,mk_process_state+42");
#define mk_walk_tick (process_state.mk_walk_tick)
_Static_assert(__builtin_offsetof(MkProcessState,mk_native_y)==44,"Round state/debugger ABI");
__asm__(".global mk_native_y\n.set mk_native_y,mk_process_state+44");
#define mk_native_y (process_state.mk_native_y)
_Static_assert(__builtin_offsetof(MkProcessState,mk_running)==46,"Round state/debugger ABI");
__asm__(".global mk_running\n.set mk_running,mk_process_state+46");
#define mk_running (process_state.mk_running)
_Static_assert(__builtin_offsetof(MkProcessState,mk_run_delay)==48,"Round state/debugger ABI");
__asm__(".global mk_run_delay\n.set mk_run_delay,mk_process_state+48");
#define mk_run_delay (process_state.mk_run_delay)
_Static_assert(__builtin_offsetof(MkProcessState,mk_run_tick)==50,"Round state/debugger ABI");
__asm__(".global mk_run_tick\n.set mk_run_tick,mk_process_state+50");
#define mk_run_tick (process_state.mk_run_tick)
_Static_assert(__builtin_offsetof(MkProcessState,native_power)==52,"Round state/debugger ABI");
__asm__(".global native_power\n.set native_power,mk_process_state+52");
#define native_power (process_state.native_power)
_Static_assert(__builtin_offsetof(MkProcessState,mk_punch_variant)==54,"Round state/debugger ABI");
__asm__(".global mk_punch_variant\n.set mk_punch_variant,mk_process_state+54");
#define mk_punch_variant (process_state.mk_punch_variant)
_Static_assert(__builtin_offsetof(MkProcessState,mk_punch_pending)==56,"Round state/debugger ABI");
__asm__(".global mk_punch_pending\n.set mk_punch_pending,mk_process_state+56");
#define mk_punch_pending (process_state.mk_punch_pending)
_Static_assert(__builtin_offsetof(MkProcessState,punch_low)==58,"Round state/debugger ABI");
__asm__(".global punch_low\n.set punch_low,mk_process_state+58");
#define punch_low (process_state.punch_low)
_Static_assert(__builtin_offsetof(MkProcessState,mk_skill_step)==60,"Round state/debugger ABI");
__asm__(".global mk_skill_step\n.set mk_skill_step,mk_process_state+60");
#define mk_skill_step (process_state.mk_skill_step)
_Static_assert(__builtin_offsetof(MkProcessState,mk_skill_tick)==62,"Round state/debugger ABI");
__asm__(".global mk_skill_tick\n.set mk_skill_tick,mk_process_state+62");
#define mk_skill_tick (process_state.mk_skill_tick)
_Static_assert(__builtin_offsetof(MkProcessState,mk_stun)==64,"Round state/debugger ABI");
__asm__(".global mk_stun\n.set mk_stun,mk_process_state+64");
#define mk_stun (process_state.mk_stun)
_Static_assert(__builtin_offsetof(MkProcessState,mk_projectile)==66,"Round state/debugger ABI");
__asm__(".global mk_projectile\n.set mk_projectile,mk_process_state+66");
#define mk_projectile (process_state.mk_projectile)
_Static_assert(__builtin_offsetof(MkProcessState,mk_projectile_age)==68,"Round state/debugger ABI");
__asm__(".global mk_projectile_age\n.set mk_projectile_age,mk_process_state+68");
#define mk_projectile_age (process_state.mk_projectile_age)
_Static_assert(__builtin_offsetof(MkProcessState,position_fraction)==70,"Round state/debugger ABI");
__asm__(".global position_fraction\n.set position_fraction,mk_process_state+70");
#define position_fraction (process_state.position_fraction)
_Static_assert(__builtin_offsetof(MkProcessState,sky_break)==72,"Round state/debugger ABI");
__asm__(".global sky_break\n.set sky_break,mk_process_state+72");
#define sky_break (process_state.sky_break)
_Static_assert(__builtin_offsetof(MkProcessState,motion_age)==74,"Round state/debugger ABI");
__asm__(".global motion_age\n.set motion_age,mk_process_state+74");
#define motion_age (process_state.motion_age)
_Static_assert(__builtin_offsetof(MkProcessState,motion_total)==76,"Round state/debugger ABI");
__asm__(".global motion_total\n.set motion_total,mk_process_state+76");
#define motion_total (process_state.motion_total)
_Static_assert(__builtin_offsetof(MkProcessState,motion_last_age)==78,"Round state/debugger ABI");
__asm__(".global motion_last_age\n.set motion_last_age,mk_process_state+78");
#define motion_last_age (process_state.motion_last_age)
_Static_assert(__builtin_offsetof(MkProcessState,motion_history)==80,"Round state/debugger ABI");
__asm__(".global motion_history\n.set motion_history,mk_process_state+80");
#define motion_history (process_state.motion_history)
_Static_assert(__builtin_offsetof(MkProcessState,mk_combo_phase)==84,"Round state/debugger ABI");
__asm__(".global mk_combo_phase\n.set mk_combo_phase,mk_process_state+84");
#define mk_combo_phase (process_state.mk_combo_phase)
_Static_assert(__builtin_offsetof(MkProcessState,mk_combo_outcome)==86,"Round state/debugger ABI");
__asm__(".global mk_combo_outcome\n.set mk_combo_outcome,mk_process_state+86");
#define mk_combo_outcome (process_state.mk_combo_outcome)
_Static_assert(__builtin_offsetof(MkProcessState,mk_combo_buttons)==88,"Round state/debugger ABI");
__asm__(".global mk_combo_buttons\n.set mk_combo_buttons,mk_process_state+88");
#define mk_combo_buttons (process_state.mk_combo_buttons)
_Static_assert(__builtin_offsetof(MkProcessState,mk_combo_hits)==90,"Round state/debugger ABI");
__asm__(".global mk_combo_hits\n.set mk_combo_hits,mk_process_state+90");
#define mk_combo_hits (process_state.mk_combo_hits)
_Static_assert(__builtin_offsetof(MkProcessState,mk_damage_scale)==92,"Round state/debugger ABI");
__asm__(".global mk_damage_scale\n.set mk_damage_scale,mk_process_state+92");
#define mk_damage_scale (process_state.mk_damage_scale)
_Static_assert(__builtin_offsetof(MkProcessState,mk_no_block)==94,"Round state/debugger ABI");
__asm__(".global mk_no_block\n.set mk_no_block,mk_process_state+94");
#define mk_no_block (process_state.mk_no_block)
_Static_assert(__builtin_offsetof(MkProcessState,mk_air_chain)==96,"Round state/debugger ABI");
__asm__(".global mk_air_chain\n.set mk_air_chain,mk_process_state+96");
#define mk_air_chain (process_state.mk_air_chain)
_Static_assert(__builtin_offsetof(MkProcessState,mk_reaction)==98,"Round state/debugger ABI");
__asm__(".global mk_reaction\n.set mk_reaction,mk_process_state+98");
#define mk_reaction (process_state.mk_reaction)
_Static_assert(__builtin_offsetof(MkProcessState,mk_react_age)==100,"Round state/debugger ABI");
__asm__(".global mk_react_age\n.set mk_react_age,mk_process_state+100");
#define mk_react_age (process_state.mk_react_age)
_Static_assert(__builtin_offsetof(MkProcessState,mk_react_elapsed)==102,"Round state/debugger ABI");
__asm__(".global mk_react_elapsed\n.set mk_react_elapsed,mk_process_state+102");
#define mk_react_elapsed (process_state.mk_react_elapsed)
_Static_assert(__builtin_offsetof(MkProcessState,mk_react_blocks)==104,"Round state/debugger ABI");
__asm__(".global mk_react_blocks\n.set mk_react_blocks,mk_process_state+104");
#define mk_react_blocks (process_state.mk_react_blocks)
_Static_assert(__builtin_offsetof(MkProcessState,react_edge)==106,"Round state/debugger ABI");
__asm__(".global react_edge\n.set react_edge,mk_process_state+106");
#define react_edge (process_state.react_edge)
_Static_assert(__builtin_offsetof(MkProcessState,mk_no_repell)==108,"Round state/debugger ABI");
__asm__(".global mk_no_repell\n.set mk_no_repell,mk_process_state+108");
#define mk_no_repell (process_state.mk_no_repell)
_Static_assert(sizeof(MkProcessState)==109,"Packed round state");
