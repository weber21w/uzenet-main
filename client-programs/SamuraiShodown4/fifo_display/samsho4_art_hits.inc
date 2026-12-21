/* Contact rules for special moves and their projectiles. */
SS4_SHARED uint8_t Ss4ArtTouch(const Ss4Box *box,uint8_t victim,int16_t dx,int16_t dy,uint8_t face){
    const Ss4Frame *defense=&ss4[victim].frame;
    uint32_t mask=Ss4Type(box->type,0);
    if(!(mask&0x80000000UL))return 0;
    uint8_t faces=face|(game.fighter[victim].face<<1);
    for(uint8_t n=0;n<(defense->count&7);n++){
        uint32_t hurt=Ss4Type(defense->box[n].type,1);
        if((hurt&0x40000000UL)&&(mask&hurt&0x0fffffffUL)&&Ss4Overlap(box,defense->box+n,dx,dy,faces))return 1;
    }
    return 0;
}
SS4_SHARED uint8_t Ss4ArtTarget(uint8_t victim,uint8_t linked){
    Fighter *b=game.fighter+victim;
    uint8_t held=b->state==SS4_G_HELD;
#ifdef SS4_CHAIN_ART
    /* A follow-up slash strikes the stagger of the one before it. */
    uint8_t art=game.special_strength[victim^1];
    if(game.fighter[victim^1].state==SS4_G_ART&&art!=game.special_strength[victim]&&(uint8_t)(art-SS4_CHAIN_ART-3)<6)held=0;
#endif
    return b->hp&&b->state!=G_KO&&!held&&(b->state!=G_FALL||linked)&&
        !(b->state==G_THROWN&&(ss4[victim].frame.count&64))&&
        !(b->state==SS4_G_EVADE&&ss4[victim].clip==SS4_DODGE&&b->age>=1&&b->age<=21);
}
#if defined(__AVR__) && SS4_ASM
uint16_t Ss4ArtConnect(uint8_t i); /* ss4_asm.S */
#else
SS4_SHARED uint16_t Ss4ArtConnect(uint8_t i){
    uint8_t victim=i^1;
    Fighter *a=game.fighter+i,*b=game.fighter+victim;
    const Ss4Frame *attack=&ss4[i].frame;
    uint8_t linked=a->air_attack;
    const Ss4Art *record=ss4_arts+game.special_strength[i];
#ifdef SS4_BLOWN_CLIPS
    /* The Explosion's push box deals no damage: an opponent it touches is
     * blown away, flashing and sliding back, then stands again. */
    uint8_t blow=(BYTE(record->flags)&(SS4_ART_EXPLODE|SS4_ART_RAGE))==SS4_ART_EXPLODE;
    if(blow){if(b->state==SS4_G_EXPLOSION)return 0;linked=0;}
    else
#else
#define blow 0
#endif
    if((linked&SS4_ART_HOLDING)||(linked>>2)>=BYTE(record->limit))return 0;
    if(!Ss4ArtTarget(victim,linked))return 0;
    /* Strike windows are numbered modulo eight; hit_done is the next one. */
    uint8_t phase=((attack->count>>3)&3)|((attack->count>>4)&4);
    uint8_t ahead=(phase-a->hit_done)&7;
    if(ahead>=6&&!blow)return 0;
    int16_t dx=(b->x-a->x)*2+ss4[victim].fraction-ss4[i].fraction;
    int16_t dy=(int16_t)Ss4Height(victim)-Ss4Height(i);
    if((BYTE(record->flags)&SS4_ART_RUSH)&&!a->hit_done){
        /* An unseen dash reaches four pixels farther every field. */
        uint8_t rushed=a->age-BYTE(record->grab_at);
        int16_t gap=a->face?-dx:dx;
        if(rushed<=16&&gap>=0&&gap<=BYTE(record->range)+rushed*4&&dy<60)return 1;
    }
    /* Catch boxes carry no damage of their own; the contact script deals it. */
    uint8_t catches=WORD(record->contact)!=65535;
    for(uint8_t n=0;n<(attack->count&7);n++){
        const Ss4Box *box=attack->box+n;
        if(!(Ss4Type(box->type,0)&0x80000000UL)||(!catches&&!blow&&!BYTE(ss4_box_types[box->type].raw)))continue;
        if((linked&&(b->state==G_HIT||b->state==G_FALL)&&dx<200&&dx>-200)||Ss4ArtTouch(box,victim,dx,dy,a->face)){
#ifdef SS4_BLOWN_CLIPS
            if(blow){
                Ss4State(victim,SS4_G_EXPLOSION,SS4_IDLE);
                Ss4StartIndex(ss4+victim,255,WORD(ss4_blown_clips[FighterIdentity(victim)]));
                b->face=b->x>a->x;b->lift=0;
                Ss4ApplyFrame(victim);
                return 0;
            }
#endif
            return ((uint16_t)(a->hit_done+ahead)<<8)|1;
        }
    }
    return 0;
}
#endif
#ifndef SS4_BLOWN_CLIPS
#undef blow
#endif
/* Returns 1 when the strike was blocked. */
#if defined(__AVR__) && SS4_ASM
uint8_t Ss4ArtStrike(uint8_t i,const Ss4Blow *blow,uint16_t input,uint8_t flags,uint8_t shot); /* ss4_asm.S */
#else
static uint8_t Ss4ArtStrike(uint8_t i,const Ss4Blow *blow,uint16_t input,uint8_t flags,uint8_t shot){
    uint8_t victim=i^1;Fighter *b=game.fighter+victim;
    uint8_t forced=game.reaction[victim].forced,kind=BYTE(blow->kind);
    Ss4Impact reaction;
    Ss4ImpactAt(&reaction,victim,kind&128?2:kind,0);
    if(!b->lift&&(Ready(b)||b->state==G_BLOCK||b->state==G_CROUCH_BLOCK)&&(input&(forced?G_RIGHT:G_LEFT))&&
       (!(flags&SS4_ART_LOW)||(input&G_DOWN))&&(!(flags&SS4_ART_OVERHEAD)||!(input&G_DOWN))){
        Ss4Visual(victim,SS4_FX_GUARD,b->x,46,!forced);
        game_sfx[victim]=BYTE(ss4_guard_sfx[FighterIdentity(i)][2]);
        if(shot&&b->hp>1)b->hp--;
        Ss4State(victim,input&G_DOWN?G_CROUCH_BLOCK:G_BLOCK,reaction.guard);
        return 1;
    }
    uint8_t airborne=!!b->lift;
    uint8_t damage=Ss4ArtDamage(i,BYTE(blow->raw),b->hp,flags);
    Ss4RageGain(victim,damage);
    b->hp=b->hp>damage?b->hp-damage:0;
    Ss4Visual(victim,SS4_FX_HIT,b->x+(forced?-7:7),46-b->lift,!forced);
    game_sfx[victim]=b->hp?BYTE(ss4_hit_sfx[FighterIdentity(i)][2][0]):SS4_SOUND_KO;
    if(!b->hp)Ss4Knockout(victim,0);
    else if((kind&128)||airborne)Ss4State(victim,G_FALL,kind&128?SS4_KNOCKDOWN:SS4_FALL);
    else Ss4State(victim,G_HIT,reaction.hit);
    int8_t dx=ss4[victim].frame.dx;
    Ss4Apply(victim,ss4[victim].frame.height,forced?-dx:dx);
    return 0;
}
#endif
#if defined(__AVR__) && SS4_ASM
void Ss4ArtHit(uint8_t i,uint16_t input,uint16_t contact,uint8_t traded); /* ss4_asm.S */
#else
SS4_SHARED __attribute__((noinline)) void Ss4ArtHit(uint8_t i,uint16_t input,uint16_t contact,uint8_t traded){
    uint8_t victim=i^1,number=contact>>8;
    Fighter *a=game.fighter+i,*b=game.fighter+victim;
    const Ss4Art *record=ss4_arts+game.special_strength[i];
    const Ss4Blow *blow=ss4_blows+WORD(record->blow)+number;
    uint8_t flags=BYTE(record->flags),forced=a->x<b->x;
    a->hit_done=number+1;
    game.reaction[victim].forced=forced;
    if(WORD(record->contact)!=65535){
        uint8_t guarded=!b->lift&&(Ready(b)||b->state==G_BLOCK||b->state==G_CROUCH_BLOCK)&&(input&(forced?G_RIGHT:G_LEFT))&&
            (!(flags&SS4_ART_LOW)||(input&G_DOWN));
        if(!guarded){if(!(flags&SS4_ART_GRAB))Ss4ArtBranch(i);return;}
    }
    if(Ss4ArtStrike(i,blow,input,flags,0)){if(!traded)ss4[i].freeze=8;return;}
    a->air_attack=(a->air_attack+SS4_ART_HIT)|SS4_ART_LINKED;
    if(!traded)ss4[i].freeze=BYTE(blow->pause);
}
#endif
SS4_SHARED void Ss4ShotRead(uint8_t i,uint8_t *entry){
    Projectile *shot=game.projectile+i;
    const Ss4Shot *record=ss4_shots+game.shot_strength[i];
    uint8_t field=shot->life?shot->life-1:0;
    uint16_t index=field;
    if(shot->active&128)index+=BYTE(record->length);
    Ss4ArtRead(i,WORD(record->path)+index*8,entry,8);
}
static uint8_t Ss4ShotEffect(uint8_t lane,Ss4OriginalEffect *out){
#ifdef __AVR__
    uint8_t *entry=walk_cache+240; /* Bytes 248..251 hold the graphics offset. */
#else
    uint8_t buffer[8],*entry=buffer;
#endif
    Ss4ShotRead(lane,entry);
    uint16_t pose=entry[0]|((uint16_t)entry[1]<<8);
    if(pose==65535)return 0;
    const Projectile *shot=game.projectile+lane;
    int16_t travel=(int16_t)(entry[2]|((uint16_t)entry[3]<<8));
    int16_t dx=((shot->x+(shot->face?-travel:travel))>>1)-game.fighter[lane].x;
    out->pose=pose;out->dx=(shot->face?-dx:dx)+(int8_t)entry[4];out->dy=(int8_t)entry[5];
    out->owner=lane|128|(shot->face<<6);
    return 1;
}
#ifdef SS4_FLAME_ART
/* Stored flames hover around him and, as in the arcade, take turns. */
static void Ss4FlameEffect(uint8_t lane,Ss4OriginalEffect *out){
    uint8_t count=Ss4Flames(lane);
    if(!count)return;
#ifdef __AVR__
    uint8_t *entry=walk_cache+240;
#else
    uint8_t buffer[6],*entry=buffer;
#endif
    uint8_t n=(uint8_t)game.tick%count+(count*(count-1)>>1)+(game.tick&8?6:0);
    Ss4ArtRead(lane,WORD(ss4_shots[BYTE(ss4_arts[SS4_FLAME_ART+3].shot)].path)+n*8,entry,6);
    out->pose=entry[0]|((uint16_t)entry[1]<<8);out->dx=(int8_t)entry[4];out->dy=(int8_t)entry[5];out->owner=lane;
}
#endif
/* Amakusa's orb holds the opponent instead of striking: a shot whose art has a
 * contact animation starts it while the caster still plays the art, unless
 * the opponent guards. The orb itself is drawn by that animation. */
SS4_SHARED __attribute__((noinline)) uint8_t Ss4ShotHold(uint8_t i,uint16_t input){
    uint8_t victim=i^1;
    Fighter *a=game.fighter+i,*b=game.fighter+victim;
    if(a->state!=SS4_G_ART||a->air_attack||WORD(ss4_arts[game.special_strength[i]].contact)==65535)return 0;
    if(!b->lift&&(Ready(b)||b->state==G_BLOCK||b->state==G_CROUCH_BLOCK)&&
       (input&(game.reaction[victim].forced?G_RIGHT:G_LEFT)))return 0;
    game.projectile[i].active=0;
    Ss4ArtBranch(i);
    return 1;
}
#if defined(__AVR__) && SS4_ASM
void Ss4ShotTick(uint8_t i,uint16_t input); /* ss4_asm.S */
#else
SS4_SHARED __attribute__((noinline)) void Ss4ShotTick(uint8_t i,uint16_t input){
    uint8_t victim=i^1;
    Fighter *b=game.fighter+victim;
    Projectile *shot=game.projectile+i;
    const Ss4Shot *record=ss4_shots+game.shot_strength[i];
    uint8_t field=shot->life++;
    if(field>=((shot->active&128)?BYTE(record->impact):BYTE(record->length))){shot->active=0;return;}
    if(shot->active&128)return;
    uint8_t hits=shot->active-2;
    uint8_t entry[8];
    Ss4ShotRead(i,entry);
    uint8_t window=entry[7]&127,apart=entry[7]&128; /* Separate strikers must arrive. */
    if(entry[6]==255||window<hits||!Ss4ArtTarget(victim,hits))return;
    int16_t travel=(int16_t)(entry[2]|((uint16_t)entry[3]<<8));
    int16_t x=shot->x+(shot->face?-travel:travel);
    int16_t dx=b->x*2+ss4[victim].fraction-x;
    Ss4ArtRead(i,WORD(record->boxes)+entry[6]*5,entry,5);
    if((apart||!(hits&&(b->state==G_HIT||b->state==G_FALL)&&dx<200&&dx>-200))&&
       !Ss4ArtTouch((Ss4Box *)entry,victim,dx,Ss4Height(victim),shot->face))return;
    game.reaction[victim].forced=!shot->face;
    if(!hits&&Ss4ShotHold(i,input))return;
    Ss4ArtStrike(i,ss4_blows+WORD(record->blow)+window,input,0,1);
    if(window+1>=BYTE(record->hits)){
        shot->x=x;shot->life=0;shot->active=128;
    }else shot->active=window+3;
}
#endif
