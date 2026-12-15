/* Pure collision state changes; effects remain in the caller. */
static u8 stomp_state(player_t *k,player_t *v,u8 victim_idx)
{
    (void)victim_idx;
    k->y_add = (s16)-k->y_add;
    if(k->y_add > STOMP_BOUNCE)
        k->y_add = STOMP_BOUNCE;
    k->state |= STATE_JUMP_ABORT;
    /* A protected rabbit still bounces the stomper, without a kill or score. */
    if(v->state & STATE_INVINCIBLE)return 0;
    v->state |= STATE_DEAD;
    v->respawn_timer = RESPAWN_FRAMES;
    v->x_add = 0;
    v->y_add = 0;
    set_anim(v, ANIM_DEAD);
    if(k->bumps != 0xffu)
        ++k->bumps;
#if !JNB_AUDIO
    if(k->bumped[victim_idx] != 0xffu)
        ++k->bumped[victim_idx];
#endif
    return 1;
}

static u8 pair_response(player_t *pa,player_t *pb)
{
    const s16 dy = (s16)(pa->y - pb->y);
    if((iabs16(dy) >> JNB_FP_SHIFT) > STOMP_DY_PX){
        player_t *top = dy < 0 ? pa : pb;
        player_t *low = dy < 0 ? pb : pa;
        if(top->y_add >= 0)
            return dy < 0 ? 1u : 2u;
        else if(low->y_add < 0)
            low->y_add = 0; /* rising into a rising rabbit: head bonk */
        return 0;
    }
    {
        player_t *l = pa->x < pb->x ? pa : pb; /* left rabbit */
        player_t *r = pa->x < pb->x ? pb : pa;
        /* The original resolves with c1/c2 order; mirror it per side. */
        if(pa->x < pb->x){
            if(pa->x_add > 0) pa->x = (s16)(pb->x - COLLIDE_DIST);
            else if(pb->x_add < 0) pb->x = (s16)(pa->x + COLLIDE_DIST);
            else { pa->x = (s16)(pa->x - pa->x_add); pb->x = (s16)(pb->x - pb->x_add); }
        }else{
            if(pa->x_add > 0) pb->x = (s16)(pa->x - COLLIDE_DIST);
            else if(pb->x_add < 0) pa->x = (s16)(pb->x + COLLIDE_DIST);
            else { pa->x = (s16)(pa->x - pa->x_add); pb->x = (s16)(pb->x - pb->x_add); }
        }
        {
            const s16 t = pa->x_add;
            pa->x_add = pb->x_add;
            pb->x_add = t;
        }
        if(l->x_add > 0) l->x_add = (s16)-l->x_add;
        if(r->x_add < 0) r->x_add = (s16)-r->x_add;
    }
    return 0;
}
