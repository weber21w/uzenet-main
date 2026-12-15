/* Canonical focus policy for all transports. */
static u8 jnb_camera_focus_reference(void)
{
#if JNB_LINK_CABLE
    /* Rendering is deliberately local-only state. P2 should not have its
     * camera glued to canonical P0 merely to keep the physics deterministic. */
    u8 focus = JNB_LINK_ROLE;
    if((player[focus].state & STATE_DEAD) || !(player_enabled & (1u << focus)))
        focus ^= 1u;
#elif JNB_UZENET
    u8 focus = 0u;
    if(jnb_un_active && jnb_un_local_mask){
        while(focus < MAX_PLAYERS && !(jnb_un_local_mask & (u8)(1u << focus)))
            ++focus;
        if(focus == MAX_PLAYERS) focus = 0u;
    }
    if(player[focus].state & STATE_DEAD){
        u8 alt = 0u;
        while(alt < MAX_PLAYERS && ((player[alt].state & STATE_DEAD) ||
              !(player_enabled & (u8)(1u << alt))))
            ++alt;
        if(alt < MAX_PLAYERS) focus = alt;
    }
#else
    u8 focus = 0u;
    while(focus < MAX_PLAYERS && (!(player_enabled & (1u << focus)) ||
          (player[focus].state & STATE_DEAD)))
        ++focus;
    if(focus == MAX_PLAYERS) focus = 0u;
#endif
    return focus;
}

