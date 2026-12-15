/* Pure player-step reference; spawn and sound effects are dispatched by caller. */
static u8 player_step(player_t *p)
{
    if(p->state & STATE_DEAD){
        tick_anim(p);
        if(p->respawn_timer)
            --p->respawn_timer;
        return p->respawn_timer ? 0u : 16u;
    }

    if(p->state & STATE_INVINCIBLE){
        if(p->respawn_timer)--p->respawn_timer;
        if(!p->respawn_timer)p->state &= (u8)~STATE_INVINCIBLE;
    }

    s16 s1 = (s16)(p->x >> JNB_FP_SHIFT);
    s16 s2 = (s16)(p->y >> JNB_FP_SHIFT);

    /* --- horizontal input ------------------------------------------------ */
    horizontal_input(p,s1,s2);

    const u8 jump_events = jump_input(p,s1,s2);

    move_x_collide(p);
    const u8 vertical_events = move_y_collide(p);

    contact_flags(p);
    tick_anim(p);
    return jump_events | (vertical_events << 2);
}
