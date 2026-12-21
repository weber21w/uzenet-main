/* NES kind $1a, $93cd-$94e3. The state byte is a four-phase cycle,
 * not hit points. Relocation probes from the target in the stored direction;
 * firing uses the current pursuit direction and the shared four-shot pool. */
static u8 TeleporterProbe(u8 x,u8 y){
    if(ProjectileTerrain(x,y))return 2;
    u8 object=ContactAt(x,y,0);
    return object?NesRead(0x400+object-1):0;
}
static void __attribute__((noinline)) Teleporter(u8 slot,Monster *m){
    u8 phase=m->hp&96;
    if(!phase){
        /* Bit 1 of $bbdc controls the ray; the final point rejects any
         * object. The target player is excluded by $76 in the NES probe. */
        u8 x=((player_px>>1)+2)&248,y=((player_py>>1)+2)&248;
        u8 direction=m->hp&7,kind;
        for(u8 i=0;i<4;++i){
            kind=TeleporterProbe(x,y);
            if(ShotFlags(kind)&1)break;
            x-=8*(s8)pgm_read_byte(dx+direction);
            y-=8*(s8)pgm_read_byte(dy+direction);
        }
        if(TeleporterProbe(x,y)){
            m->hp=128|((m->hp+1)&7);m->due=2;
        }else{
            ObjectUnlink(slot,m->x);Occupy(m->x,m->y,0);
            m->x=x>>2;m->y=y>>2;ObjectInsert(slot,m->x);
            Occupy(m->x,m->y,slot+1);m->hp=(m->hp+32)&103;
            GAME_METRIC(++monster_moves);
        }
    }else{
        m->due=10;
        if(phase==96){
            m->hp=128|(game_frame&7);m->flags=0;
            LevelRestore(m->x,m->y);QueueDraw();
        }else{
#if !GAUNTLET_C_REFERENCE
            u8 direction=Pursuit(slot,m,1);
#else
            s8 rx=(player_px>>1)-m->x*4;
            s16 ry=(s16)(player_py>>1)-m->y*4;
            if(ry>=120)ry-=240;else if(ry<=-120)ry+=240;
            u8 direction=Facing(rx>=4?1:rx<=-4?-1:0,ry>=4?1:ry<=-4?-1:0);
            direction=EffectDirection(slot,m->kind,direction);
            if(player_repellent)direction=(direction+4)&7;
#endif
            if(phase==32){
                m->direction=direction;
                /* $a87f skips the draw queue if neither CHR bank has art. */
                m->flags=SpiRamReadU8(0,LEVEL_TELEPORTER_ART)!=0;
                if(m->flags){LevelMonster(m->x,m->y,26,direction);QueueDraw();}
            }else{
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
                extern u8 EnemyShot(u8 owner,Monster *m,u8 direction);
                if(EnemyShot(slot,m,direction))GameSound(0x28);
#else
                for(s8 i=DEMON_FIREBALL_COUNT-1;i>=0;--i){
                    Shot s;FireballGet(i,&s);if(s.life)continue;
                    s.x=(u16)m->x*8+8;s.y=(u16)m->y*8+8;
                    s.direction=direction;s.life=slot+1;FireballPut(i,&s);
                    GameSound(0x28);break;
                }
#endif
            }
            m->hp=(m->hp+32)&103;
        }
    }
    PutMotion(slot,m);
}
