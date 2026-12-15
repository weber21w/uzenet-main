static void bot_input(u8 idx)
{
    player_t *p=&player[idx];
    if(bot_hold_step(p,bot_enabled & (1u<<idx),bot_hold+idx,bot_roam+idx)){
        p->pad=bot_decide(idx);
        bot_hold[idx]=4u+(bot_rand()&7u);
    }
}

