/* C reference/fallback for player effects, ordered traversal and spring clock. */
static void dispatch_player_events(u8 idx,u8 events,void (*spawn)(u8),void (*sound)(u8,u8))
{
    if(events&16u)spawn(idx);
    if(events&1u)sound(SFX_JUMP,idx);
    if(events&2u)sound(SFX_JUMP,idx);
    if(events&4u){jnb_spring_frame=0;spring_tick=SPRING_TICKS;sound(SFX_SPRING,idx);}
    if(events&8u)sound(SFX_SPLASH,idx);
}
static void step_players(u8 enabled,void (*spawn)(u8),void (*sound)(u8,u8))
{
    for(u8 i=0;i<MAX_PLAYERS;i++)
        if(enabled&(1u<<i))dispatch_player_events(i,player_step(player+i),spawn,sound);
}
static void update_spring(void)
{
    if(jnb_spring_frame>=SPRING_REST_FRAME)return;
    if(--spring_tick)return;
    ++jnb_spring_frame;spring_tick=SPRING_TICKS;
}
