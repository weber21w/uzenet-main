/* NES $95b4-$96a2: sprite slime movement and finite contact drain.
 * hp stores the original $0580 state, not ordinary monster hit points. */
static void __attribute__((noinline,optimize("tree-ter"))) Slime(u8 slot,Monster *m){
#if !GAUNTLET_C_REFERENCE
    u16 target=Pursuit(slot,m,1);
    u8 direction=target,distance=target>>8,state=m->hp;
#else
    s8 rx=(player_px>>1)-m->x*4;
    s16 ry=(s16)(player_py>>1)-m->y*4;
    if(ry>=120)ry-=240;else if(ry<=-120)ry+=240;
    u8 ax=rx<0?-rx:rx,ay=ry<0?-ry:ry;
    s8 sx=ax<4?0:rx<0?-1:1,sy=ay<4?0:ry<0?-1:1;
    u8 direction=EffectDirection(slot,m->kind,Facing(sx,sy));
    if(player_repellent)direction=(direction+4)&7; /* NES $9702 before slime state dispatch. */
    u8 distance=ax+ay,state=m->hp;
#endif
    if((state&128)||distance<9){
        static const u8 drain[4] PROGMEM={48,42,60,54};
        if(!(state&128))state=pgm_read_byte(drain+player_class);
        state&=127;
        if(!state){Remove(slot,m);GameSound(SFX_HIT);return;}
        m->hp=128|(state-1);
        if(distance>=9)goto rest;
        if(player_health&&!player_invulnerable&&!(player_effects[0]&32)){--player_health;GAME_METRIC(player_dirty=1);GAME_METRIC(++player_hits);}
        m->due=8;m->direction=direction^(game_frame&4);GameSound(SFX_HIT);
    }else if(!(state&24)){
        u16 pad=previous^player2_buttons;
        u8 input=((pad&BTN_RIGHT)?1:0)|((pad&BTN_LEFT)?2:0)|((pad&BTN_DOWN)?4:0);
        direction=((game_frame>>8)^NesRead(0x65)^slot^input^direction)&7;
        direction=ClearDirection(MoveMask(m->x,m->y,slot),direction);
        if(direction==8)goto rest;
        m->hp=8+direction;m->direction=direction&3;m->due=4;
    }else if((state&24)==24){
rest:   m->hp=0;m->direction=8;m->due=12;
    }else{
        m->hp=state+8;m->due=4;m->direction=state&3;
        if((state&24)==8){
            direction=state&7;m->direction|=4;
            ObjectUnlink(slot,m->x);Occupy(m->x,m->y,0);LevelRestore(m->x,m->y);
            m->x=(m->x+(s8)pgm_read_byte(dx+direction))&63;
            m->y+=(s8)pgm_read_byte(dy+direction);
            ObjectInsert(slot,m->x);Occupy(m->x,m->y,slot+1);GAME_METRIC(++monster_moves);
        }
    }
    PutMotion(slot,m); /* OAM-style green composition follows world updates. */
}
