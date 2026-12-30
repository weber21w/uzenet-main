#pragma GCC push_options
#pragma GCC optimize ("no-tree-forwprop","tree-loop-optimize","move-loop-invariants")
/* Native far/crouch normal integration. The compact command clock, timed
 * regions and prefix collision pass are separate from renderer presentation.
 * Close profiles and air-command migration remain explicit parity work. */
#define normal_current (walk_cache+128)
/* Bytes 157/158 are foreground temporaries, outside the 21-byte field. */
typedef char NormalScratchFits[(128+PRIMAL_NORMAL_FIELD_BYTES<=154&&159<=COMBAT_TICK_OFFSET)?1:-1];
#define normal_prefix (*(uint8_t *)(walk_cache+172))
#define normal_prefix_reaction (*(uint8_t *)(walk_cache+173))
static inline __attribute__((always_inline)) PrimalNormal *PrimalNormalAt(uint8_t i){
    return (PrimalNormal *)((uint8_t *)primal_normals+(uint8_t)(i*sizeof(PrimalNormal)));
}
static __attribute__((noinline,section(".progmem.primal_ground_clock"))) void PrimalNormalRead(uint16_t offset,void *dst,uint8_t count){
    AudioRead((PRIMAL_NORMAL_BASE&0xffff0000UL)+(uint16_t)((uint16_t)PRIMAL_NORMAL_BASE+offset),dst,count);
}
static void PrimalNormalField(uint8_t i){
    PrimalNormalRead(PrimalNormalAt(i)->base+(uint16_t)(uint8_t)(GAME_SLOT(game.fighter,i).age-1)*PRIMAL_NORMAL_FIELD_BYTES,normal_current,PRIMAL_NORMAL_FIELD_BYTES);
}
typedef char PrimalGroundRowByteFits[PRIMAL_FIGHTERS*12<256?1:-1];
static void PrimalNormalStart(uint8_t i){
    /* The84 installed ground rows fit a byte; the SPI offset remains16-bit.
     * The foreground owns this action flag across NormalRead/Shift. */
    uint8_t close=GAME_SLOT(sequence_action,i).level&128;
    uint8_t row=FighterIdentity(i);
    uint16_t offset=PRIMAL_CLOSE_KICK_START;
    if(!close){row=row*12+sequence_move[i]-6;offset=PRIMAL_NORMAL_START;}
    PrimalNormalRead(offset+(uint16_t)row*33,walk_cache+64,33);
    int16_t correction=((int16_t)(int8_t)walk_cache[158]-(int8_t)walk_cache[69])*64;
    PrimalShift(i,GAME_SLOT(game.fighter,i).face?correction:-correction);
    GAME_SLOT(game.air,i).vx=*(int16_t *)(walk_cache+66);GAME_SLOT(game.air,i).landing=walk_cache[68];
    PrimalNormal *n=PrimalNormalAt(i);memset(n,0,sizeof *n);n->base=*(uint16_t *)(walk_cache+64);
    memcpy(&GAME_SLOT(super_combat,i),walk_cache+66,sizeof GAME_SLOT(super_combat,i));GAME_SLOT(super_combat,i).shape.mask&=~8;
    uint8_t *hurt=(uint8_t *)&GAME_SLOT(super_combat,i).shape.boxes[0];/* Native region service precedes normal selection. All348 retained
     * far/crouch starts and the supplied close kick begin with an empty box. */
    hurt[0]=hurt[1]=hurt[2]=hurt[3]=hurt[12]=hurt[13]=hurt[14]=hurt[15]=0;
    GAME_SLOT(game.reaction,i).height=0;
}
static __attribute__((noinline,section(".progmem.primal_ground_clock"))) void PrimalNormalClock(uint8_t i){
    PrimalNormal *n=PrimalNormalAt(i);
    if(n->clock.window)n->clock.window--;
    if(n->clock.hold&&!--n->clock.hold){
        n->clock.window=10;GAME_SLOT(game.fighter,i).age=n->next-1;
    }
}
static __attribute__((noinline,section(".progmem.primal_ground_clock"))) void PrimalNormalContact(uint8_t i){
    PrimalNormal *n=PrimalNormalAt(i);
    n->clock.hold=n->counter<7?7:n->counter;n->interval=0;
}
static __attribute__((optimize("tree-forwprop","tree-loop-optimize","move-loop-invariants"))) void PrimalNormalAdvance(uint8_t i){
    PrimalNormal *n=PrimalNormalAt(i);Fighter *f=&GAME_SLOT(game.fighter,i);
    if(!f->age)PrimalNormalStart(i);
    int16_t dx=0;
    if(!n->clock.hold){
        f->age++;PrimalNormalField(i);dx+=*(int16_t *)(normal_current+7);
        if(normal_current[6]&8){
            n->clock.window=0;f->lift=0;
            State(f,sequence_move[i]>=12&&!(normal_current[6]&16)?G_CROUCH:G_IDLE);
            GAME_SLOT(game.air,i).vx=0;
        }else{
            n->counter=normal_current[3];n->interval=normal_current[4];n->next=normal_current[5];
            SuperFrame *frame=(SuperFrame *)((uint8_t *)super_frame+(uint8_t)(i*sizeof(SuperFrame)));
            frame->pose=normal_current[0];frame->flags=normal_current[1];frame->combat=normal_current[2];frame->lift=frame->dx=0;
            GAME_SLOT(game.reaction,i).height+=*(int16_t *)(normal_current+9);
            int16_t height=PrimalRounded(GAME_SLOT(game.reaction,i).height);f->lift=PrimalClampLift(height,255);
        }
    }
    int16_t speed=GAME_SLOT(game.air,i).vx;
    if(speed<0)GAME_SLOT(game.air,i).vx=speed+10;
    else{int16_t next=speed-GAME_SLOT(game.air,i).landing;GAME_SLOT(game.air,i).vx=next<0?0:next;}
    dx-=speed;
    PrimalShift(i,f->face?dx:-dx);
}
static __attribute__((optimize("tree-forwprop"))) void PrimalNormalRegions(uint8_t i,uint8_t decrement){
    PrimalNormal *n=PrimalNormalAt(i);
    PrimalNormalField(i);
    uint8_t qualified=n->counter>=(int16_t)n->interval-1;
    NormalShape *shape=(NormalShape *)((uint8_t *)super_combat+(uint8_t)(i*sizeof(SuperCombat)));
    for(uint8_t hurt=0;hurt<2;hurt++){
        uint8_t *timer=&n->timer[hurt];if(decrement&&*timer)(*timer)--;
        uint8_t *box=(uint8_t *)&shape->boxes[hurt?0:3];
        uint8_t selected=0;
        if(hurt||!(GAME_SLOT(game.fighter,i).hit_done&128)){
            if(qualified&&(normal_current[6]&(hurt?128:64))){
                uint8_t *spec=normal_current+11+hurt*5;memcpy(box,spec,4);*timer=spec[4];selected=1;
            }else selected=*timer&&box[2];
        }
        if(!selected)memset(box,0,4);
        if(!hurt)shape->mask=(shape->mask&~8)|(selected?8:0);
    }
}
#undef normal_current

#pragma GCC pop_options
