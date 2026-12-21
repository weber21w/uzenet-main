static void MonsterDraw(Monster *m){
    LevelMonster(m->x,m->y,m->kind,m->direction);
    m->flags=(m->flags&251)|monster_animation_phase;
}
static void MoveReference(u8 slot,Monster *m){
    if(m->kind==27){Dragon(slot,m);return;}
    if(m->kind==25){Slime(slot,m);return;}
    if(m->kind==26){Teleporter(slot,m);return;}
    u8 direction;
    if(m->kind==3){
        /* NES $8fd3/$94f6: stored direction, then idle state8 and255 ticks.
         * Even initial state8 dispatches direction0 when its timer is zero. */
        direction=m->hp&7;m->hp=8;m->due=255;goto obstruction;
    }
    if(m->kind!=24&&m->kind!=21)QueueDraw(); /* Lobbers enqueue only when drawing. */
    u8 flags;flags=NesRead(0xc6);
    m->due=m->kind==24?6:((flags&(GameBit(m->kind==23?1:m->kind-0x12)))?6:18);
    /* NES $9732 ignores axis differences below four half-pixels. Use the
     * player's position, not a tile-floor comparison with an asymmetric gap. */
#if !GAUNTLET_C_REFERENCE && !GAUNTLET_STRESS_TEST
    direction=Pursuit(slot,m,0);
#else
    s8 rx=(player_px>>1)-m->x*4,ry=(player_py>>1)-m->y*4;
    s8 sx=rx>=4?1:rx<=-4?-1:0,sy=ry>=4?1:ry<=-4?-1:0;
    if(GAUNTLET_STRESS_TEST&&!player_enabled){
        sx=m->x<player_x?1:m->x>player_x?-1:0;
        sy=m->y<player_y?1:m->y>player_y?-1:0;
    }
    /* NES $9814 chooses up when both axes fall inside the four-half-pixel
     * dead zone. That direction still goes through the obstruction test. */
    direction=EffectDirection(slot,m->kind,Facing(sx,sy));
    /* NES $9702: reverse the selected pursuit direction, including the
     * dead-zone default, before demon alignment and obstruction tests. */
    if(player_repellent)direction=(direction+4)&7;
#endif
    if(DemonFire(slot,m,direction))goto stationary;
obstruction:;
    u8 free=MoveMask(m->x,m->y,slot);
    if(m->kind==21){direction=Lobber(slot,m,direction,free);goto displacement;}
    direction=ClearDirection(free,direction);
    if(m->kind==3){if(direction<8)QueueDraw();goto displacement;}
    if(m->kind!=0x12&&(direction<8||m->kind==24||m->kind==22)&&NearTarget(m)){
        if(m->kind==22)m->hp&=127;
        if(m->kind==24){
            if(!m->hp){Remove(slot,m);return;}
            --m->hp;m->due=16;
        }
        if(!player_enabled){Remove(slot,m);GAME_METRIC(++monster_contacts);return;}
        if(player_health&&!player_invulnerable&&!(player_effects[0]&32)){
            /* NES $9f4e selects strength, hero and armour for melee.
             * Sorcerers add five; Death has its separate fixed damage. */
            u8 damage=4;
            if(m->kind!=24){
                damage=SpiRamReadU8(0,LEVEL_ARMOUR_DAMAGE+(m->hp-1)*8+((player_upgrades>>3|player_class)&7));
                if(m->kind==22)damage+=5;
                if(m->kind==23)damage*=2; /* $9143: strong grunts double the armour-table result. */
            }
            player_health=player_health>damage?player_health-damage:0;
            GAME_METRIC(player_dirty=1);GAME_METRIC(++player_hits);GAME_METRIC(++monster_contacts);
            GameHurtVoice(player_health);
            GameSound(SFX_HIT);
        }
        goto stationary;
    }
displacement:
    if(direction<8){
        static const u8 exposed[8] PROGMEM={3,7,5,13,12,14,10,11};
        ObjectUnlink(slot,m->x);Occupy(m->x,m->y,0);
        if(m->kind==22)LevelRestore(m->x,m->y);
        else LevelRestorePart(m->x,m->y,pgm_read_byte(exposed+direction));
        m->x=(m->x+(s8)pgm_read_byte(dx+direction))&63;m->y+=(s8)pgm_read_byte(dy+direction);
        ObjectInsert(slot,m->x);m->direction=direction;m->flags=(m->flags&252)|1;Occupy(m->x,m->y,slot+1);
        /* NES $9367: moving sorcerers toggle invisibility from slot/frame phase. */
        if(m->kind==22){m->hp^=((slot*8^game_frame)<<1)&128;if(m->hp&128)m->flags&=254;}
        if(m->flags&1)MonsterDraw(m);GAME_METRIC(++monster_moves);
        PutMotion(slot,m);return;
    }
stationary:
    if(m->kind==22||!(m->flags&1)||
       (m->kind>=18&&m->kind<=23&&((m->flags^monster_animation_phase)&4))){
        if(m->kind==22)m->hp&=127;
        MonsterDraw(m);m->flags|=1;
    }
    PutMotion(slot,m);
    return;
}
