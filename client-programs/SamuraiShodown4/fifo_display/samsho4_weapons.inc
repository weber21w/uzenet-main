/* Dropped weapons use the two dormant SFA2 dizzy counters: nine bits of
 * ground origin and seven bits of flight age. No extra simulation SRAM. */
/* Weapon flags in game.dizzy_threshold: see samsho4_state.h. */
static uint16_t Ss4WeaponPosition(uint8_t i){return game.dizzy[i]|((uint16_t)game.dizzy_timer[i]<<8);}
static void Ss4WeaponSet(uint8_t i,uint16_t value){game.dizzy[i]=value;game.dizzy_timer[i]=value>>8;}
static void Ss4WeaponFrame(uint8_t i){
    uint8_t flags=ss4[i].frame.count;
    if(flags&8)game.fighter[i].face^=1;
    if(flags&128)game.dizzy_threshold[i]|=SS4_UNARMED;
    if(flags&64)game.dizzy_threshold[i]|=SS4_DROPPED;
    if(flags&16){game.dizzy_threshold[i]&=~(SS4_UNARMED|SS4_DROPPED|SS4_DISCARD_PATH|SS4_CATCH_PATH);Ss4WeaponSet(i,0);}
}
#if defined(__AVR__) && SS4_ASM
void Ss4WeaponBegin(uint8_t i,uint8_t kind); /* ss4_asm.S */
#else
SS4_SHARED void Ss4WeaponBegin(uint8_t i,uint8_t kind){
    if(kind==2||kind==5||kind==6){
        Ss4WeaponSet(i,game.fighter[i].x&511);
        game.dizzy_threshold[i]&=~(SS4_DROPPED|SS4_DISCARD_PATH|SS4_WEAPON_LEFT|SS4_WEAPON_FRACTION|SS4_CATCH_PATH);
        if(kind==6)game.dizzy_threshold[i]|=SS4_DISCARD_PATH;
        if(kind==5)game.dizzy_threshold[i]|=SS4_CATCH_PATH;
        if(game.fighter[i].face)game.dizzy_threshold[i]|=SS4_WEAPON_LEFT;
        if(ss4[i].fraction)game.dizzy_threshold[i]|=SS4_WEAPON_FRACTION;
    }
    game.special_strength[i]=kind;
    Ss4State(i,SS4_G_WEAPON,BYTE(ss4_weapon_clips[FighterIdentity(i)][kind]));
#ifdef SS4_WEAPON_CUES
    Ss4CueLater(i,ss4_weapon_sound[FighterIdentity(i)][kind]);
#endif
    Ss4ApplyFrame(i);
}
#endif
static void Ss4WeaponTick(uint8_t i){
    Fighter *f=game.fighter+i;
    if(!Ss4Advance(ss4+i)){
        if(game.special_strength[i]==5){
            game.reaction[i].forced=f->face;
            Ss4State(i,G_DOWNED,BYTE(ss4_down_lookup[FighterIdentity(i)][0]));
            game.pending_normal[i]=game.hit_age[i]=game.air_guard[i]=0;
        }else Ss4State(i,G_IDLE,SS4_IDLE);
    }
    Ss4ApplyFrame(i);
}
static void Ss4WeaponClock(uint8_t i){
    if(!(game.dizzy_threshold[i]&SS4_DROPPED))return;
    uint16_t packed=Ss4WeaponPosition(i);
    uint8_t length=BYTE(ss4_weapon_lengths[FighterIdentity(i)][((game.dizzy_threshold[i]&SS4_DISCARD_PATH)?1:(game.dizzy_threshold[i]&SS4_CATCH_PATH)?2:0)]);
    if((packed>>9)+1<length)Ss4WeaponSet(i,packed+512);
}
static uint8_t Ss4WeaponRead(uint8_t i,uint8_t *entry){
    if(!(game.dizzy_threshold[i]&SS4_DROPPED))return 0;
    uint8_t mode=((game.dizzy_threshold[i]&SS4_DISCARD_PATH)?1:(game.dizzy_threshold[i]&SS4_CATCH_PATH)?2:0);
    uint32_t address=Ss4Bank(ss4+i)+SS4_DWORD(ss4_weapon_offsets[FighterIdentity(i)][mode])+
        (uint16_t)(Ss4WeaponPosition(i)>>9)*7;
#ifdef __AVR__
    AudioRead(address,entry,7);
#else
    memcpy(entry,ss4_frame_data+address,7);
#endif
    return 1;
}
/* Half-pixel x of the dropped weapon's current drawing origin, or 0x7fff. */
static __attribute__((noinline)) int16_t Ss4WeaponX(uint8_t i,uint8_t *entry){
    if(!Ss4WeaponRead(i,entry))return 0x7fff;
    uint8_t flags=game.dizzy_threshold[i];
    int16_t dx=(int16_t)(entry[2]|((uint16_t)entry[3]<<8));
    return (Ss4WeaponPosition(i)&511)*2+!!(flags&SS4_WEAPON_FRACTION)+(flags&SS4_WEAPON_LEFT?-dx:dx);
}
/* Signed half-pixel distance from fighter i to its weapon, if it can be taken. */
static __attribute__((noinline)) int16_t Ss4WeaponGap(uint8_t i){
#ifdef __AVR__
    uint8_t *entry=walk_cache+240;
#else
    static uint8_t data[7];uint8_t *entry=data;
#endif
    int16_t x=Ss4WeaponX(i,entry);
    if(x==0x7fff||!entry[6])return 0x7fff;
    return x-game.fighter[i].x*2-ss4[i].fraction;
}
static uint8_t Ss4WeaponInput(uint8_t i,uint16_t input,uint16_t edge,uint8_t quarter){
    if(!Ready(game.fighter+i))return 0;
    uint8_t bare=game.dizzy_threshold[i]&SS4_UNARMED;
    if(quarter==4&&(edge&G_A)){
        game.motion[i].qcf.step=game.motion[i].qcf.timer=0;
        Ss4WeaponBegin(i,bare?3:0);return 1;
    }
    if(!bare){
        uint8_t shift=i*2,count=(game.dizzy_pending>>shift)&3;
        if(game.air_guard[i])game.air_guard[i]--;
        else{game.dizzy_pending&=~(3<<shift);count=0;}
        if(edge&G_L){
            game.dizzy_pending=(game.dizzy_pending&~(3<<shift))|((count+1)<<shift);
            game.air_guard[i]=30;
            if(count==2){game.dizzy_pending&=~(3<<shift);game.air_guard[i]=0;Ss4WeaponBegin(i,6);return 1;}
        }
    }else if((input&G_DOWN)&&(edge&G_B)){
        int16_t gap=Ss4WeaponGap(i);
        if(gap>=-SS4_WEAPON_PICKUP_RANGE&&gap<=SS4_WEAPON_PICKUP_RANGE){Ss4WeaponBegin(i,7);return 1;}
    }
    return 0;
}
/* A parry is resolved against the active defensive box, before a body hit.
 * Fists and kicks do not match its ROM blade mask. */
#if defined(__AVR__) && SS4_ASM
uint8_t Ss4WeaponParry(uint8_t i); /* ss4_asm.S */
#else
static uint8_t Ss4WeaponParry(uint8_t i){
    uint8_t victim=i^1;
    const Fighter *attacker=game.fighter+i;
    if(!IsNormal(attacker)&&!attacker->air_attack&&attacker->state!=G_UPPERCUT&&attacker->state!=SS4_G_COMBO&&attacker->state!=SS4_G_DASH_ATTACK)return 0;
    uint8_t phase=((ss4[i].frame.count>>3)&3)|((ss4[i].frame.count>>4)&4);
    if(attacker->hit_done&(1<<phase))return 0;
    if(game.fighter[victim].state!=SS4_G_WEAPON)return 0;
    uint8_t kind=game.special_strength[victim];
    if(kind!=0&&kind!=3)return 0;
    if(game.dizzy_threshold[i]&SS4_UNARMED)return 0;
    const Ss4Frame *attack=&ss4[i].frame,*defense=&ss4[victim].frame;
    int16_t dx=(game.fighter[victim].x-game.fighter[i].x)*2+ss4[victim].fraction-ss4[i].fraction;
    int16_t dy=(int16_t)Ss4Height(victim)-Ss4Height(i);
    for(uint8_t a=0;a<(attack->count&7);a++){
        const Ss4Box *blade=attack->box+a;uint32_t mask=Ss4Type(blade->type,0);
        if(!(mask&0x80000000UL))continue;
        for(uint8_t b=0;b<(defense->count&7);b++){
            const Ss4Box *parry=defense->box+b;
            if(Ss4Type(parry->type,0)!=0x40400000UL)continue;
            if(!(mask&Ss4Type(parry->type,1)&0x0fffffffUL)||
               !Ss4Overlap(blade,parry,dx,dy,game.fighter[i].face|(game.fighter[victim].face<<1)))continue;
            game.reaction[i].forced=game.fighter[i].face;
            if(kind==3){Ss4WeaponBegin(victim,4);Ss4WeaponBegin(i,5);}
            else{
                uint8_t level=game.normal_move[i]&3;
                if(!IsNormal(game.fighter+i)&&game.fighter[i].state!=SS4_G_DASH_ATTACK){
                    uint8_t raw=BYTE(ss4_box_types[blade->type].raw);
                    level=raw>=25?2:raw>=10?1:0;
                }
                Ss4WeaponBegin(i,level==2?2:level?1:8);
            }
            return 1;
        }
    }
    return 0;
}
#endif
