/* C fallback/reference policy; helper selection is controlled by the includer. */
static u8 bot_decide(u8 idx)
{
    const player_t *p = &player[idx];
    u8 target = MAX_PLAYERS;
    u16 best = 0xffffu;
    const s16 px = (s16)(p->x >> JNB_FP_SHIFT);
    const s16 py = (s16)(p->y >> JNB_FP_SHIFT);
    u8 pad = 0u;
    u8 lm, rm, jm, away = 0u;

    target=bot_target(player,idx,player_enabled,teams,&best);

    /* Progress watchdog: chasing that does not close distance for ~1.5 s,
     * or nobody within ~10 tiles, turns into a roam leg. */
    {
        const u8 d = (u8)(best > 1020u ? 255u : best >> 2);
        if(!(bot_roam[idx] & 0x7fu)){
            if(target == MAX_PLAYERS || best > 160u){
                bot_roam[idx] = (u8)((bot_rand() & 0x80u) | (u8)(30u + (bot_rand() & 31u)));
            }else if(d + 2u >= bot_dist[idx]){
                /* no progress this decision */
                if((bot_rand() & 15u) == 0u)
                    bot_roam[idx] = (u8)((bot_rand() & 0x80u) | (u8)(24u + (bot_rand() & 31u)));
            }
        }
        bot_dist[idx] = d;
    }

    if(bot_roam[idx] & 0x7fu){
        lm = (u8)((bot_roam[idx] & 0x80u) != 0u);
        rm = (u8)!lm;
        jm = (u8)((bot_rand() & 7u) == 0u);
    }else{
        const player_t *t = &player[target];
        /* Lead by the velocity sampled now (~4 frames), plus a little aim
         * error so bots do not land perfect stomps every time. */
        const s16 tx = (s16)((t->x >> JNB_FP_SHIFT) + (t->x_add >> 4) +
                             (s16)((s8)(bot_rand() & 15u) - 8));
        const s16 ty = (s16)(t->y >> JNB_FP_SHIFT);
        const s16 dx = (s16)(tx - px);
        const s16 dy = (s16)(py - ty); /* >0: target above */

        rm = (u8)(dx > 0);
        lm = (u8)!rm;
        /* Original: target just above and near -> run away from under it. */
        if(dy > 0 && dy < 32 && dx < 40 && dx > -32){
            lm = (u8)!lm;
            rm = (u8)!rm;
            away = 1u;
        }else if(dx < 12 && dx > -4){
            lm = rm = 0u; /* "makes the bunnies less nervous" */
        }
        jm = (u8)(!away && ty <= py);
    }

    /* Original obstacle rules, evaluated against the current map. */
    {
        const s16 ahead = (s16)(px - (lm ? 8 : 0) + (rm ? 16 : 0));
        if(blocking(BAN(px, py - 8)))
            jm = 0u; /* something over the head */
        else if(blocking(BAN(ahead, py)) && px > 16 && px < JNB_WORLD_W - 16 - 8)
            jm = 1u; /* wall ahead: jump it */
        else if((p->pad & BTN_UP) && blocking(BAN(ahead, py + 8)))
            jm = 1u; /* keep holding to clear a two-tile step */
    }

    if(lm) pad |= BTN_LEFT;
    if(rm) pad |= BTN_RIGHT;
    if(jm) pad |= BTN_UP;
    return pad;
}

