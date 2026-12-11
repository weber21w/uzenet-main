/* Logical state only. UART, audio, render buffers and local controls stay live. */
typedef struct {uint8_t *data;uint16_t size;} DoomNetSpan;
#define NET_SPAN(v) {(uint8_t *)(void *)&(v),sizeof(v)}
static const DoomNetSpan net_spans[] PROGMEM={
    NET_SPAN(players),NET_SPAN(prev_input),NET_SPAN(prev_aux),NET_SPAN(turn_hold),
    NET_SPAN(spawn_serial),NET_SPAN(link_seed),NET_SPAN(sim_frame),NET_SPAN(link_frame),
    NET_SPAN(match_over),NET_SPAN(match_winner),NET_SPAN(pickup_cooldown),NET_SPAN(pickup_second_ticks),
    NET_SPAN(bot_input),NET_SPAN(bot_aux),NET_SPAN(bot_pitch_q4),NET_SPAN(bot_waypoint),
    NET_SPAN(bot_stuck),NET_SPAN(bot_decision_ticks),NET_SPAN(bot_has_los),NET_SPAN(bot_los_ticks),
    NET_SPAN(bot_rng),NET_SPAN(bot_strafe_state),NET_SPAN(bot_goal_x),NET_SPAN(bot_goal_y),
    NET_SPAN(bot_goal_sector),NET_SPAN(bot_goal_ttl),NET_SPAN(bot_aim_yaw_q8),NET_SPAN(bot_aim_pitch_q4),
    NET_SPAN(bot_last_x),NET_SPAN(bot_last_y),NET_SPAN(bot_decision_cursor),
    NET_SPAN(door_ceil88),NET_SPAN(lift_floor88),
#if DOOM_SPI_PROJECTILES
    NET_SPAN(projectile_active_mask),NET_SPAN(projectile_ss),
#else
    NET_SPAN(projectiles),
#endif
#if !DOOM_EXTERNAL_SUPPORT && !DOOM_CHAINLOAD
    NET_SPAN(puffs),
#endif
#if DOOM_MULTI_LEVEL || DOOM_DOOR_COUNT > 0
    NET_SPAN(door_state),NET_SPAN(door_timer),
#endif
#if DOOM_MULTI_LEVEL || DOOM_LIFT_COUNT > 0
    NET_SPAN(lift_state),NET_SPAN(lift_timer),
#endif
#if DOOM_ENABLE_TELEPORTS && (DOOM_MULTI_LEVEL || DOOM_TELEPORT_COUNT > 0)
#if DOOM_MULTI_LEVEL
    NET_SPAN(teleport_used_bits),
#else
    NET_SPAN(teleport_used_mask),
#endif
#endif
};
#undef NET_SPAN
uint16_t DoomNetStateSize(void){
    uint16_t size=0;
    for(uint8_t i=0;i<sizeof(net_spans)/sizeof(net_spans[0]);i++)
        size+=pgm_read_word(&net_spans[i].size);
#if DOOM_EXTERNAL_SUPPORT || DOOM_CHAINLOAD
    size+=DOOM_SPI_RUNTIME_END-DOOM_SPI_RUNTIME_BASE;
#endif
    return (size+15u)&~15u;
}
uint8_t DoomNetStateByte(uint16_t offset,uint8_t write,uint8_t value){
    for(uint8_t i=0;i<sizeof(net_spans)/sizeof(net_spans[0]);i++){
        uint16_t size=pgm_read_word(&net_spans[i].size);
        if(offset<size){
            uint8_t *p=(uint8_t *)(uintptr_t)pgm_read_word(&net_spans[i].data)+offset;
            if(write)*p=value;
            return *p;
        }
        offset-=size;
    }
#if DOOM_EXTERNAL_SUPPORT || DOOM_CHAINLOAD
    if(offset<DOOM_SPI_RUNTIME_END-DOOM_SPI_RUNTIME_BASE){
        uint16_t address=DOOM_SPI_RUNTIME_BASE+offset;
        if(write)SpiRamWriteU8(0,address,value);
        return write?value:SpiRamReadU8(0,address);
    }
#endif
    return 0;
}
void DoomNetStateDone(void){
    doom_online_roster();
    link_sample_target=link_mouse_turn_target=0xffffu;
    link_mouse_turn_pending=0;link_pending_input_actions=link_pending_aux_actions=0;
    desired_weapon=players[local_slot].weapon;
    damage_tint_vsyncs=hitmarker_ticks=pickup_notice_ticks=0;
    bot_ai_budget=0;
    doom_video_ddr_write(0xffu);
}
