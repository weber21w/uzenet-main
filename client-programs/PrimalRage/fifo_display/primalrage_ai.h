/* Arcade CPU controller: ROM reactions -> native distance bands -> weighted
 * input scripts. All SPI reads and decisions run in foreground simulation. */

#define PrimalCpuWord(offset) PrimalCpuData((offset),2)
static __attribute__((noinline,noclone)) uint8_t PrimalCpuClass(uint8_t previous,uint8_t input){
    Fighter *f=&game.fighter[0];uint8_t state=f->state;
    uint8_t category;
    if(state==G_PRIMAL_REACTION&&(primal_replay[0]&32))return PrimalAirborne(0)?12:7;
    if(state==G_SUPER||state==G_PRIMAL_REACTION){
        category=GAME_SLOT(super_combat,0).shape.mask>>4;
    }else if(state==G_WALK||state==G_CROUCH){
        FighterShape(0,(NormalShape *)walk_cache);category=walk_cache[16]>>4;
    }else if(state==G_IDLE)return 2;
    else if(state==G_RISE)return 9;
    else return 8;
    if(category==14)return input&(f->face?G_LEFT:G_RIGHT)?5:6;
    return category==15?(previous<2?1:0):category;
}
static __attribute__((noinline,noclone)) uint8_t PrimalCpuKey(uint8_t category){
    if(category==11){
        uint8_t pending=GAME_SLOT(super_combat,0).impact.impact.variance;
        if(game.projectile[0].active)return 32+game.shot_strength[0];
        return pending==255?136:pending;
    }
    static const uint8_t reactions[11] FLASH={130,133,135,131,132,129,136,134,136,136,137};
    uint8_t key;
    if(category<2){
        uint8_t move=GAME_SLOT(super_combat,0).impact.impact.variance;
        if(move==255)move=PrimalNativeMove(0);
        key=category&&!game.fighter[0].hit_done?136:move+(category?64:0);
    }else key=BYTE(reactions[category-2]);
    return key;
}
static uint16_t PrimalCpu(uint16_t player){
    primal_cpu.sample=0;
    if(primal_finish[0]==PRIMAL_FINISH_WINDOW)return G_CPU_COMMAND|((uint16_t)(50+((game.tick>>4)&1))<<8);
    if(primal_finish[0]>=PRIMAL_FINISH_LOAD)return 0;
    uint8_t previous=primal_cpu.category,category=PrimalCpuClass(previous,player),air=PrimalAirborne(1);
    primal_cpu.category=category;
    if((category==0&&!air)||(category==7&&previous!=7&&!air)||(category==9&&previous!=9&&air))primal_cpu.active=0;
    Fighter *cpu=&game.fighter[1];
    /* Native $1C0DE requires substate zero. The cached field owns that
     * predicate, including jump startup and interruptible special phases.
     * Frozen reactions retain a saved combat field, so cannot use its bit. */
    uint8_t ready=Ready(cpu)||(cpu->state==G_SUPER&&(GAME_SLOT(super_combat,1).shape.boxes[1].half_width&32));
    /* Render catch-up must not defer an eligible native CPU decision. */
    if(!primal_cpu.active&&ready){
        uint8_t key=PrimalCpuKey(category);
        uint8_t identity=FighterIdentity(1);
        uint16_t table=PrimalCpuWord(((uint16_t)identity*7+FighterIdentity(0))*PRIMAL_AI_REACTIONS*2+(uint16_t)key*2);
        uint8_t count;AudioRead(PRIMAL_AI_BASE+table++,&count,1);
        int16_t gap=5*(game.fighter[0].x-cpu->x)+(game.air[0].fraction>>5)-(game.air[1].fraction>>5);
        int8_t center=PrimalCurrentCenter(0);gap+=game.fighter[0].face?2*center:-2*center;
        center=PrimalCurrentCenter(1);gap-=cpu->face?2*center:-2*center;
        if(gap<0)gap=-gap;gap/=2;if(gap>255)gap=255;
        for(uint8_t n=0;n<count;n++,table+=4){
            AudioRead(PRIMAL_AI_BASE+table,walk_cache,4);
            if(gap<walk_cache[2]||gap>walk_cache[3])continue;
            uint8_t group=walk_cache[0],weights=walk_cache[1];
            AudioRead(PRIMAL_AI_BASE+PRIMAL_AI_WEIGHT_DIRECTORY+(uint16_t)weights*80+primal_adaptive.level*10,walk_cache,10);
            uint8_t random=PrimalCpuRandom(),index=9,total=0;
            for(uint8_t k=0;k<9;k++)if(walk_cache[k]){total+=walk_cache[k];if(random<=total){index=k;break;}}
            uint16_t choices=PrimalCpuWord(PRIMAL_AI_GROUP_DIRECTORY+((uint16_t)identity*PRIMAL_AI_GROUPS+group)*2);
            uint8_t action;AudioRead(PRIMAL_AI_BASE+choices+index,&action,1);
            primal_cpu.script=PrimalCpuWord(PRIMAL_AI_SCRIPT_DIRECTORY+((uint16_t)identity*PRIMAL_AI_SCRIPTS+action)*2);
            primal_cpu.timer=0;primal_cpu.active=1;break;
        }
    }
    if(!primal_cpu.active)return 0;
    AudioRead(PRIMAL_AI_BASE+primal_cpu.script,walk_cache,3);
    uint16_t sample=*(uint16_t *)walk_cache;
    if(sample==65535){primal_cpu.active=0;return 0;}
    /* Native $1CA9A emits first, then advances at >= duration. A new script
     * starts at age zero; subsequent records start at age one. */
    if(primal_cpu.timer>=walk_cache[2]){primal_cpu.timer=0;primal_cpu.script+=3;}
    primal_cpu.timer++;primal_cpu.sample=sample;
    return PrimalCpuPad(sample|(sample>>8));
}

/* Arcade $16918-$16942 retries defensive input during active guard recoil,
 * while an opponent's committed attack is still running. */
static uint16_t PrimalCpuRecovery(uint16_t input){
    Fighter *cpu=&game.fighter[1];
    if(!(game_mode|cpu->lift|game.special_contacts[1])&&game.fighter[0].state==G_SUPER&&
       (cpu->state==G_BLOCK||cpu->state==G_CROUCH_BLOCK)&&cpu->age<32){
        uint8_t move=PrimalNativeMove(0);
        if(move<64){
            /* Guard eligibility occupies the same two low bits in both
             * stance records. Use the shared matchup contact reader. */
            uint8_t flags=PrimalGuardFlags(0,move,0);
            return PrimalCpuGuardInput(input,flags,game.fighter[0].face?G_LEFT:G_RIGHT);
        }
    }
    return input;
}
