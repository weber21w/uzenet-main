/* Special-move ("art") commands, casting and victim holds. An art reuses the
 * dormant SFA2 reaction motion for its command history, and AirMotion vx/vy
 * for an airborne start offset and the held victim's path position. */
/* EXPLODE alone is the Rage Explosion; with RAGE it is Issen. */
enum {SS4_ART_AIR=1,SS4_ART_OVERHEAD=2,SS4_ART_LOW=4,SS4_ART_GRAB=8,SS4_ART_RAGE=16,SS4_ART_EXPLODE=32,SS4_ART_ANTIAIR=64,SS4_ART_RUSH=128};
/* The caster's air_attack: link state, then the connected hits from bit 2. */
enum {SS4_CLIP_ART=254,SS4_ART_LINKED=1,SS4_ART_HOLDING=2,SS4_ART_HIT=4};
SS4_SHARED uint8_t Ss4Height(uint8_t i);
SS4_SHARED uint8_t Ss4Damage(uint8_t i,uint8_t raw,uint8_t hp,uint8_t rage,uint8_t counter);
SS4_SHARED void Ss4RageGain(uint8_t i,uint8_t damage);
SS4_SHARED void Ss4ImpactAt(Ss4Impact *impact,uint8_t i,uint8_t move,uint8_t phase);

SS4_SHARED void Ss4ArtRead(uint8_t i,uint16_t offset,void *out,uint8_t bytes){
    uint32_t address=Ss4Bank(ss4+i)+SS4_DWORD(ss4_art_paths[FighterIdentity(i)])+offset;
#ifdef __AVR__
    AudioRead(address,out,bytes);
#else
    memcpy(out,ss4_frame_data+address,bytes);
#endif
}
/* Remember the last eight pad directions, the slash mash and the held kick. */
#if defined(__AVR__) && SS4_ASM
void Ss4ArtHistory(uint8_t i,uint16_t input,uint16_t edge); /* ss4_asm.S */
#else
static __attribute__((noinline)) void Ss4ArtHistory(uint8_t i,uint16_t input,uint16_t edge){
    ReactionMotion *r=game.reaction+i;
    uint32_t *history=(uint32_t *)&r->height;
    uint8_t *clock=(uint8_t *)&r->fraction;   /* direction timer, previous direction */
    uint8_t *mash=(uint8_t *)&r->vy;          /* presses, window */
    uint8_t *hold=(uint8_t *)&r->vx;          /* held fields, last slash */
    uint8_t direction=(input>>4)&15;
    if(clock[0])clock[0]--;else *history=0;
    if(direction!=clock[1]){
        clock[1]=direction;
        if(direction){*history=(*history<<4)|direction;clock[0]=14;}
    }
    if(mash[1]&&!--mash[1])mash[0]=0;
    uint8_t button=AttackButton(edge);
    if(button<3){
        if(button!=hold[1])mash[0]=0;
        hold[1]=button;mash[1]=14;
        if(mash[0]<255)mash[0]++;
    }
    if(input&G_A){if(hold[0]<255)hold[0]++;}
    else if(hold[0]>=100)hold[0]=hold[0]==100?0:100; /* One release field. */
    else hold[0]=0;
}
#endif
static uint8_t Ss4ArtCommand(uint8_t i,uint8_t kind,uint8_t motion){
    ReactionMotion *r=game.reaction+i;
    uint8_t face=game.fighter[i].face;
    uint32_t pattern,mask=0xfffffUL;
    /* Nibbles are up 1, down 2, left 4, right 8. */
    if(kind==0)pattern=face?0x8A264UL:0x462A8UL;
    else if(kind==1)pattern=face?0x462A8UL:0x8A264UL;
    else if(kind==2){pattern=face?0x8462UL:0x48A2UL;mask=0xffffUL;}
    else if(kind==3){pattern=0x22;mask=255;}
    else if(kind==4)return ((uint8_t *)&r->vy)[0]>=3&&(((uint8_t *)&r->vx)[1]!=2||ss4[i].left<3);
    else if(kind==5)return ((uint8_t *)&r->vx)[0]==100;
    else if(kind==6)return ((uint8_t *)&r->fraction)[1]&2;
    /* 8 to 11: the 623, 421, 236 and 214 motions. */
    else return kind==7||motion==kind-8;
    return (*(uint32_t *)&r->height&mask)==pattern;
}
static void Ss4ArtClip(uint8_t i,uint16_t index){Ss4StartIndex(ss4+i,SS4_CLIP_ART,index);}
SS4_SHARED __attribute__((noinline)) void Ss4ArtPlace(uint8_t i,int16_t x){
    game.fighter[i].x=Clamp(x>>1);
    ss4[i].fraction=x>=0&&x<=ARENA_RIGHT*2?(x&1):0;
}
/* Teleports land a measured distance from the opponent's live position. */
static void Ss4ArtWarp(uint8_t i){
    Fighter *f=game.fighter+i,*b=game.fighter+(i^1);
    int16_t warp=(int16_t)WORD(ss4_arts[game.special_strength[i]].warp);
    int16_t x=b->x*2+ss4[i^1].fraction;
    Ss4ArtPlace(i,f->x<b->x?x+warp:x-warp);
    f->face=f->x>b->x;
}
SS4_SHARED void Ss4ArtApply(uint8_t i){
    Ss4Playback *p=ss4+i;int16_t *offset=&game.air[i].vx;
    if(*offset>0)*offset=*offset>3?*offset-3:0;
    else if(*offset<0)*offset=*offset<-3?*offset+3:0;
    int8_t dx=p->frame.dx;
    Ss4Apply(i,Ss4Height(i),game.fighter[i].face?-dx:dx);
}
#ifdef SS4_FLAME_ART
/* Kazuki's saien stores up to three flames, kept between rounds. The arts are
 * ordered: fireball, throw, enmetsu, saien, then one to three flames on the
 * fireball and on the throw. B, C and D use up to one, two and three. */
#define Ss4Flames(i) game.reaction[i].profile
static uint8_t Ss4FlameArt(uint8_t i,uint8_t art,uint8_t button){
    uint8_t kind=art-SS4_FLAME_ART,count=Ss4Flames(i);
    if(button<count)count=button;
    return kind<2&&count?art+3+kind*2+count:art;
}
SS4_SHARED __attribute__((noinline)) void Ss4FlameSpend(uint8_t i,uint8_t first){
    uint8_t count=game.special_strength[i]-SS4_FLAME_ART-first;
    if(count<3)Ss4Flames(i)-=count+1;
}
#endif
#if defined(__AVR__) && SS4_ASM
uint8_t Ss4ArtStart(uint8_t i,uint8_t art); /* ss4_asm.S */
#else
SS4_SHARED __attribute__((noinline)) uint8_t Ss4ArtStart(uint8_t i,uint8_t art){
    const Ss4Art *record=ss4_arts+art;
    uint8_t flags=BYTE(record->flags);
    uint16_t *left=ss4_rage_left+i;
    if((flags&SS4_ART_RAGE)&&!*left)return 0;
    if(BYTE(record->shot)!=255&&game.projectile[i].active)return 0;
    uint8_t height=Ss4Height(i);
    /* The Explosion is once a match and lasts longer at lower life. Its
     * gauge holds through the animation, then drains while Ready. Issen
     * needs it, and hits harder the more of it is left. */
    if(flags&SS4_ART_EXPLODE){
        uint8_t *exploded=game.dizzy_threshold+i,done=*exploded&SS4_EXPLODED;
        if(flags&SS4_ART_RAGE){
            if(!done)return 0;
            ss4_issen=BYTE(ss4_issen_damage[*left>>5]);
        }else{
            if(done)return 0;
            *exploded|=SS4_EXPLODED;game.super[i]=G_MAX_SUPER;
            *left=WORD(ss4_explosion_fields[game.fighter[i].hp>>4]);
            flags=0;
        }
    }
    /* The gauge keeps its damage bonus through the move, then expires. */
    if(flags&SS4_ART_RAGE)*left=1;
    game.special_strength[i]=art;game.normal_move[i]=2;
    ss4[i].motion=game.motion[i].qcf.timer=0;
    *(uint32_t *)&game.reaction[i].height=0;game.reaction[i].vy=0;
    State(&game.fighter[i],SS4_G_ART);
    Ss4ArtClip(i,WORD(record->clip));
    game.air[i].vx=(flags&SS4_ART_AIR)?(int16_t)height-ss4[i].frame.height:0;
#ifdef SS4_ART_CUES
    /* The move's own voice and swishes; the heavy swing where none was captured. */
    if(BYTE(ss4_art_sound[art][0]))Ss4CueLater(i,ss4_art_sound[art]);else
#endif
    game_sfx[i]=BYTE(ss4_swing_sfx[FighterIdentity(i)][2]);
    Ss4ArtApply(i);
#ifdef SS4_FLAME_ART
    Ss4FlameSpend(i,4);
#endif
    return 1;
}
#endif
#if defined(__AVR__) && SS4_ASM
uint8_t Ss4ArtInput(uint8_t i,uint16_t input,uint16_t edge,uint8_t motion,uint8_t setup); /* ss4_asm.S */
#else
static __attribute__((noinline)) uint8_t Ss4ArtInput(uint8_t i,uint16_t input,uint16_t edge,uint8_t motion,uint8_t setup){
#ifdef SS4_WEAPON_COUNT
    if(game.dizzy_threshold[i]&1)return 0;
    uint8_t identity=FighterIdentity(i);
    uint8_t n=BYTE(ss4_art_input_start[identity]),end=BYTE(ss4_art_input_start[identity+1]);
    for(;n<end;n++){
        uint8_t wanted=BYTE(ss4_art_inputs[n][2]);
        if(wanted!=setup&&(setup||wanted<4))continue;
        /* The version of a special that only a full Rage gauge plays. */
        if(wanted==9&&!ss4_rage_left[i])continue;
        uint8_t button=BYTE(ss4_art_inputs[n][1]);
        if(wanted!=6){
            uint16_t chord=WORD(ss4_art_chords[button]);
            if(chord?(input&chord)!=chord||!(edge&chord):AttackButton(edge)!=button)continue;
        }
        if(Ss4ArtCommand(i,BYTE(ss4_art_inputs[n][0]),motion)&&Ss4ArtStart(i,BYTE(ss4_art_inputs[n][3])))return 1;
    }
    return 0;
}
#endif
#endif
#ifdef SS4_CHAIN_ART
/* Genjuro's slashes: arts are ordered by step, then button. After a hit, the
 * next step may be entered early and then waits for its original field. */
static __attribute__((noinline)) uint8_t Ss4ArtChain(uint8_t i,uint16_t edge,uint8_t quarter){
    Fighter *f=game.fighter+i;
    uint8_t step=game.special_strength[i]-SS4_CHAIN_ART,button=AttackButton(edge);
    if(step>=6||button>2||quarter!=2||!f->air_attack)return 0;
    uint8_t ready=BYTE(ss4_arts[game.special_strength[i]].range),age=f->age;
    if(age>=ready+18)return 0;
    f->face=f->x>game.fighter[i^1].x;
    Ss4ArtStart(i,SS4_CHAIN_ART+(step<3?3:6)+button);
    if(age<ready)ss4[i].remaining+=ready-age;
    return 1;
}
/* His B and C dashes end once he has passed the opponent. */
static void Ss4ArtHome(uint8_t i){
    Fighter *f=game.fighter+i;
    uint8_t step=game.special_strength[i]-SS4_CHAIN_ART,slash=BYTE(ss4_arts[game.special_strength[i]].grab_at);
    if(step>=6||slash==255||f->age<(step<3?21:10)||f->age>=slash)return;
    int16_t gap=game.fighter[i^1].x-f->x;
    if((f->face?-gap:gap)>-5)return;
    while(f->age<slash&&Ss4Advance(ss4+i))f->age++;
}
#endif
static void Ss4ArtTick(uint8_t i){
    Fighter *f=game.fighter+i;Ss4Playback *p=ss4+i;
    const Ss4Art *record=ss4_arts+game.special_strength[i];
    if(f->age<255)f->age++;
    if(!Ss4Advance(p)){
        if(Ss4Height(i)){p->remaining=1;game.air[i].vx-=p->frame.height;p->frame.height=0;}
        else{Ss4State(i,G_IDLE,SS4_IDLE);Ss4Apply(i,0,0);return;}
    }
#ifdef SS4_CHAIN_ART
    Ss4ArtHome(i);
#endif
    Ss4ArtApply(i);
#ifdef SS4_FLAME_ART
    if(game.special_strength[i]==SS4_FLAME_ART+3&&f->age==36&&Ss4Flames(i)<3)Ss4Flames(i)++;
#endif
    uint8_t shot=BYTE(record->shot);
    if(shot!=255&&f->age<255&&f->age==BYTE(record->spawn)&&!game.projectile[i].active){
        game.projectile[i]=(Projectile){f->x*2+p->fraction,2,f->face,0};
        game.shot_strength[i]=shot;game.shot_fraction[i]=0;
    }
}
/* Issen deals the arcade's own amount, fixed when it started. */
SS4_SHARED __attribute__((noinline)) uint8_t Ss4ArtDamage(uint8_t i,uint8_t raw,uint8_t hp,uint8_t flags){
    if((flags&(SS4_ART_EXPLODE|SS4_ART_RAGE))==(SS4_ART_EXPLODE|SS4_ART_RAGE))return ss4_issen;
    return Ss4Damage(i,raw,hp,!!ss4_rage_left[i],0);
}
static void Ss4ArtRelease(uint8_t victim,uint8_t fallen){
    Fighter *b=game.fighter+victim;
    if(fallen){
        State(b,G_FALL);
        Ss4StartIndex(ss4+victim,SS4_KNOCKDOWN,WORD(ss4_art_held[FighterIdentity(victim)][2]));
    }else Ss4State(victim,G_IDLE,SS4_IDLE);
    Ss4Apply(victim,ss4[victim].frame.height,0);
}
/* Play one field of the original victim path beside the contact animation. */
#if defined(__AVR__) && SS4_ASM
void Ss4ArtFollow(uint8_t i); /* ss4_asm.S */
#else
static void Ss4ArtFollow(uint8_t i){
    uint8_t victim=i^1;
    Fighter *a=game.fighter+i,*b=game.fighter+victim;Ss4Playback *p=ss4+victim;
    /* The caster may recover before the victim lands. The held side therefore
     * keeps the art, its path position and the caster's last anchor itself. */
    const Ss4Art *record=ss4_arts+game.special_strength[victim];
    uint8_t holding=a->state==SS4_G_ART&&(a->air_attack&SS4_ART_HOLDING);
    if(holding)game.air[victim].vx=a->x*2+ss4[i].fraction;
    uint16_t index=game.air[victim].vy++;
    if(index>=WORD(record->track_length)){
        if(holding)a->air_attack=SS4_ART_LINKED;
        Ss4ArtRelease(victim,b->air_attack);return;
    }
    struct {int16_t gap;uint8_t height,code;} point;
    Ss4ArtRead(i,WORD(record->track)+index*4,&point,4);
    uint8_t kind=point.code>>5;
    if(kind!=b->air_attack){
        b->air_attack=kind;
        if(kind)Ss4StartIndex(p,SS4_KNOCKDOWN,WORD(ss4_art_held[FighterIdentity(victim)][kind-1]));
        else{Ss4Impact reaction;Ss4ImpactAt(&reaction,victim,2,0);Ss4Start(p,reaction.hit);}
    }else if(!kind&&p->left)Ss4Advance(p);
    p->frame.height=point.height;p->frame.dx=0;
    b->lift=((uint16_t)point.height*15+14)/28;
    Ss4ArtPlace(victim,game.air[victim].vx+(game.reaction[victim].forced?point.gap:-point.gap));
    uint8_t hit=point.code&31;
    if(hit){
        uint8_t damage=Ss4ArtDamage(i,BYTE(ss4_blows[WORD(record->blow)+hit-1].raw),b->hp,BYTE(record->flags));
        Ss4RageGain(victim,damage);
        b->hp=b->hp>damage?b->hp-damage:0;
        Ss4Visual(victim,SS4_FX_HIT,b->x,46-b->lift,a->face);
        game_sfx[victim]=b->hp?BYTE(ss4_hit_sfx[FighterIdentity(i)][2][0]):SS4_SOUND_KO;
        if(!b->hp){if(holding)a->air_attack=SS4_ART_LINKED;Ss4Knockout(victim,0);}
    }
}
#endif
#if defined(__AVR__) && SS4_ASM
void Ss4ArtBranch(uint8_t i); /* ss4_asm.S */
#else
SS4_SHARED void Ss4ArtBranch(uint8_t i){
    uint8_t victim=i^1;
    Fighter *a=game.fighter+i,*b=game.fighter+victim;
    game.reaction[victim].forced=!a->face;
    State(b,SS4_G_HELD);
    b->air_attack=255;b->face=!a->face;ss4[victim].freeze=0;ss4[i].freeze=0;
    a->air_attack=SS4_ART_HOLDING;
#ifdef SS4_FLAME_ART
    Ss4FlameSpend(i,7);  /* A missed throw keeps them. */
#endif
    game.special_strength[victim]=game.special_strength[i];game.air[victim].vy=0;
    Ss4ArtClip(i,WORD(ss4_arts[game.special_strength[i]].contact));
    Ss4ArtFollow(i);
}
#endif
#if defined(__AVR__) && SS4_ASM
void Ss4ArtHold(uint8_t i,uint8_t guardable); /* ss4_asm.S */
#else
static __attribute__((noinline)) void Ss4ArtHold(uint8_t i,uint8_t guardable){
    uint8_t victim=i^1;
    Fighter *a=game.fighter+i,*b=game.fighter+victim;
    if(b->state==SS4_G_HELD){
        Ss4ArtFollow(i);return;
    }
    if(a->state!=SS4_G_ART)return;
    const Ss4Art *record=ss4_arts+game.special_strength[i];
    uint8_t flags=BYTE(record->flags);
    if(!(flags&SS4_ART_GRAB)||a->age!=BYTE(record->grab_at)||a->air_attack)return;
    if((flags&SS4_ART_ANTIAIR)?b->state!=G_JUMP:!(guardable&(2>>i)))return;
    int16_t gap=(b->x-a->x)*2+ss4[victim].fraction-ss4[i].fraction;
    if(a->face)gap=-gap;
    if(gap>=0&&gap<=BYTE(record->range))Ss4ArtBranch(i);
}
#endif
