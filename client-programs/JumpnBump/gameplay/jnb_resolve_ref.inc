/* Ordered collision traversal; callback applies a kill immediately. */
static void resolve_players(player_t *players,u8 enabled,u8 team_bits,void (*kill)(u8,u8))
{
    for(u8 a = 0u; a < MAX_PLAYERS; ++a){
        if(!(enabled & (1u << a)) || (players[a].state & STATE_DEAD))
            continue;
        for(u8 b = (u8)(a + 1u); b < MAX_PLAYERS; ++b){
            if(!(enabled & (1u << b)) || (players[b].state & STATE_DEAD) ||
               ((team_bits >> (a*2u)) & 3u) == ((team_bits >> (b*2u)) & 3u))
                continue;
            if(iabs16((s16)(players[a].x - players[b].x)) < COLLIDE_DIST &&
               iabs16((s16)(players[a].y - players[b].y)) < COLLIDE_DIST)
            {
                u8 response=pair_response(&players[a],&players[b]);
                if(response==1)kill(a,b);
                else if(response==2)kill(b,a);
            }
            if(players[a].state & STATE_DEAD)
                break;
        }
    }
    /* Side bumps can push a rabbit past the bounds checked by step_player.
     * Keep the completed authoritative world valid, including subpixels. */
    for(u8 i=0;i<MAX_PLAYERS;i++)if(enabled&(1u<<i)){
        player_t *p=&players[i];
        if(p->x<0){p->x=0;p->x_add=0;}
        else if(p->x>JNB_MAX_X_Q){p->x=JNB_MAX_X_Q;p->x_add=0;}
    }
}
