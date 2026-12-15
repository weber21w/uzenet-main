/* Canonical C physics kernels. Included by the C fallback and by the AVR
 * differential/production-baseline harness; BAN and integrate_x select the
 * independently checked terrain/integration implementations. */
static u8 jump_input(player_t *p,s16 s1,s16 s2)
{
    const u8 up = (u8)(p->pad & (BTN_UP|BTN_B));
    u8 events = 0;
    if((p->state & STATE_JUMP_READY) && up){
        const s16 j2 = s2 < -16 ? -16 : s2;
        if(solid_or_ice(BAN(s1, j2 + 16)) || solid_or_ice(BAN(s1 + 15, j2 + 16))){
            p->y_add = JUMP_GROUND;
            set_anim(p, ANIM_JUMP);
            p->state = (u8)((p->state & (u8)~STATE_JUMP_READY) | STATE_JUMP_ABORT);
            events |= 1u;
        }
        /* Jump out of water only from the surface (head clear, body wet). */
        if((BAN(s1, j2 + 7) == BAN_VOID || BAN(s1 + 15, j2 + 7) == BAN_VOID) &&
           (BAN(s1, j2 + 8) == BAN_WATER || BAN(s1 + 15, j2 + 8) == BAN_WATER)){
            p->y_add = JUMP_WATER;
            p->state = (u8)((p->state & (u8)~(STATE_JUMP_READY | STATE_IN_WATER)) | STATE_JUMP_ABORT);
            set_anim(p, ANIM_JUMP);
            events |= 2u;
        }
    }
    if(!up){
        /* Releasing Up re-arms the jump and cuts an ascending jump short. */
        p->state |= STATE_JUMP_READY;
        if(!(p->state & STATE_IN_WATER) && p->y_add < 0 && (p->state & STATE_JUMP_ABORT)){
            p->y_add = (s16)(p->y_add + JUMP_ABORT_GRAV);
            if(p->y_add > 0) p->y_add = 0;
        }
    }

    return events;
}
static void move_x_collide(player_t *p)
{
    integrate_x(p);
    s16 s2 = p->y > 0 ? (s16)(p->y >> JNB_FP_SHIFT) : 0;
    s16 s1 = (s16)(p->x >> JNB_FP_SHIFT);
    if(blocking(BAN(s1, s2)) || blocking(BAN(s1, s2 + 15))){
        p->x = (s16)(((s1 + 16) & 0xfff0) << JNB_FP_SHIFT);
        p->x_add = 0;
    }
    s1 = (s16)(p->x >> JNB_FP_SHIFT);
    if(blocking(BAN(s1 + 15, s2)) || blocking(BAN(s1 + 15, s2 + 15))){
        p->x = (s16)((((s1 + 16) & 0xfff0) - 16) << JNB_FP_SHIFT);
        p->x_add = 0;
    }

}
static void contact_flags(player_t *p)
{
    s16 s1 = (s16)(p->x >> JNB_FP_SHIFT);
    s16 s2 = (s16)(p->y >> JNB_FP_SHIFT);
    {
        const u8 fl = BAN(s1, s2 + 16);
        const u8 fr = BAN(s1 + 15, s2 + 16);
        p->state &= (u8)~(STATE_GROUNDED | STATE_ON_ICE);
        if(blocking(fl) || blocking(fr)) p->state |= STATE_GROUNDED;
        if(fl == BAN_ICE || fr == BAN_ICE) p->state |= STATE_ON_ICE;
    }
}

static u8 move_y_collide(player_t *p)
{
    u8 events = 0;
    p->y = (s16)(p->y + p->y_add);
    const s16 s1 = (s16)(p->x >> JNB_FP_SHIFT);
    s16 s2 = (s16)(p->y >> JNB_FP_SHIFT);
    if(s2 < 0) s2 = 0;
    {
        const u8 tc = BAN(s1 + 8, s2 + 15);
        const u8 tl = BAN(s1, s2 + 15);
        const u8 tr = BAN(s1 + 15, s2 + 15);
        if(tc == BAN_SPRING || (tl == BAN_SPRING && tr != BAN_SOLID) ||
           (tl != BAN_SOLID && tr == BAN_SPRING)){
            p->y = (s16)(((p->y >> JNB_FP_SHIFT) & ~15) << JNB_FP_SHIFT);
            p->y_add = JUMP_SPRING;
            set_anim(p, ANIM_JUMP);
            p->state &= (u8)~(STATE_JUMP_READY | STATE_JUMP_ABORT);
            events |= 1u;
        }
    }
    s2 = (s16)(p->y >> JNB_FP_SHIFT);
    if(s2 < 0) s2 = 0;
    if(blocking(BAN(s1, s2)) || blocking(BAN(s1 + 15, s2))){
        /* Head bump. */
        p->y = (s16)(((s2 + 16) & 0xfff0) << JNB_FP_SHIFT);
        p->y_add = 0;
        set_anim(p, ANIM_IDLE);
    }
    s2 = (s16)(p->y >> JNB_FP_SHIFT);
    if(s2 < 0) s2 = 0;
    if(BAN(s1 + 8, s2 + 8) == BAN_WATER){
        if(!(p->state & STATE_IN_WATER)){
            p->state |= STATE_IN_WATER;
            set_anim(p, ANIM_SINK);
            if(p->y_add >= SPLASH_SPEED)
                events |= 2u;
        }
        /* Buoyancy 1536/65536 px: 1.5 Q10.6 units, dithered 1/2. */
        p->y_add = (s16)(p->y_add - ((jnb_frame_counter & 1u) ? 2 : 1));
        if(p->y_add < 0 && (p->anim & 7u) != ANIM_SWIM)
            set_anim(p, ANIM_SWIM);
        if(p->y_add < -WATER_SPEED_MAX) p->y_add = -WATER_SPEED_MAX;
        if(p->y_add > WATER_SPEED_MAX - 1) p->y_add = WATER_SPEED_MAX - 1;
        if(solid_or_ice(BAN(s1, s2 + 15)) || solid_or_ice(BAN(s1 + 15, s2 + 15))){
            p->y = (s16)((((s2 + 16) & 0xfff0) - 16) << JNB_FP_SHIFT);
            p->y_add = 0;
        }
    }else if(blocking(BAN(s1, s2 + 15)) || blocking(BAN(s1 + 15, s2 + 15))){
        p->state &= (u8)~STATE_IN_WATER;
        p->y = (s16)((((s2 + 16) & 0xfff0) - 16) << JNB_FP_SHIFT);
        p->y_add = 0;
        if((p->anim & 7u) != ANIM_IDLE && (p->anim & 7u) != ANIM_RUN)
            set_anim(p, ANIM_IDLE);
    }else{
        if(!(p->state & STATE_IN_WATER)){
            p->y_add = (s16)(p->y_add + GRAVITY_NORMAL);
            if(p->y_add > Y_SPEED_MAX) p->y_add = Y_SPEED_MAX;
        }else{
            /* Just left the water surface: settle on it. */
            p->y = (s16)((p->y & ~(JNB_FP_ONE - 1)) + JNB_FP_ONE);
            p->y_add = 0;
        }
        p->state &= (u8)~STATE_IN_WATER;
    }
    if(p->y_add > FALL_ANIM_SPEED && (p->anim & 7u) != ANIM_FALL &&
       !(p->state & STATE_IN_WATER))
        set_anim(p, ANIM_FALL);

    return events;
}
