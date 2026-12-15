/* Pure bot helpers. They do not consume the random generator. */
static u8 bot_target(const player_t *players,u8 idx,u8 enabled,u8 team_bits,u16 *distance)
{
    u8 target=MAX_PLAYERS;u16 best=0xffffu;
    const s16 px=players[idx].x >> JNB_FP_SHIFT,py=players[idx].y >> JNB_FP_SHIFT;
    for(u8 i = 0u; i < MAX_PLAYERS; ++i){
        if(i == idx || !(enabled & (1u << i)) ||
           (players[i].state & STATE_DEAD) || ((team_bits>>(i*2u))&3u) == ((team_bits>>(idx*2u))&3u))
            continue;
        const u16 taxi = (u16)(iabs16((s16)((players[i].x >> JNB_FP_SHIFT) - px)) +
                               iabs16((s16)((players[i].y >> JNB_FP_SHIFT) - py)));
        if(taxi < best){
            best = taxi;
            target = i;
        }
    }

    *distance=best;return target;
}
static u8 bot_hold_step(player_t *p,u8 enabled,u8 *hold,u8 *roam)
{
    if(!enabled || (p->state & STATE_DEAD)){p->pad=0;*hold=0;return 0;}
    if(*roam & 127u)--*roam;
    if(*hold){
        --*hold;
        if((p->pad & BTN_UP) && !(p->state & STATE_JUMP_READY) &&
           (p->state & (STATE_GROUNDED
#if JNB_BOT_NAV
           | STATE_IN_WATER
#endif
           )))p->pad &= (u8)~BTN_UP;
        return 0;
    }
    return 1;
}
