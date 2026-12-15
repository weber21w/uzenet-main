/* Canonical spawn selection, shared with AVR differential tests. */
static void choose_spawn(u8 which)
{
    /* Original position_player(): a void cell with solid/ice directly below
     * (not a spring), at least 32 px from every other enabled rabbit. */
    player_t *p = &player[which];
    const u8 respawning=p->state & STATE_DEAD;
    u8 tries = 96u;
    u8 col = (u8)(2u + which * 4u);
    u8 row = 3u;

    while(tries--){
        u8 test_col = (u8)(rand8() % MAP_W);
        u8 test_row = (u8)(rand8() % (MAP_H - 1u));
        if(JnbBanAtCell(test_row, test_col) != BAN_VOID)
            continue;
        if(!solid_or_ice(JnbBanAtCell((u8)(test_row + 1u), test_col)))
            continue;

        u8 clear = 1u;
        for(u8 other = 0u; other < MAX_PLAYERS; ++other){
            if(other == which || !(player_enabled & (1u << other)) ||
               (player[other].state & STATE_DEAD))
                continue;
            s16 ox = (s16)(player[other].x >> JNB_FP_SHIFT);
            s16 oy = (s16)(player[other].y >> JNB_FP_SHIFT);
            if(iabs16((s16)((test_col << 4) - ox)) < 32 &&
               iabs16((s16)((test_row << 4) - oy)) < 32){
                clear = 0u;
                break;
            }
        }
        if(clear){
            col = test_col;
            row = test_row;
            break;
        }
    }

    p->x = (s16)((u16)col << (JNB_FP_SHIFT + 4u));
    p->y = (s16)((u16)row << (JNB_FP_SHIFT + 4u));
    p->x_add = 0;
    p->y_add = 0;
    p->state = (u8)(STATE_JUMP_READY | STATE_GROUNDED);
    if(JnbBanAtCell((u8)(row + 1u), col) == BAN_ICE)
        p->state |= STATE_ON_ICE;
    set_anim(p, ANIM_IDLE);
    p->respawn_timer = respawning?INVINCIBLE_FRAMES:0u;
    if(respawning)p->state |= STATE_INVINCIBLE;
}

