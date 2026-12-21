/* Original air-throw rules; compile-only oracle for air_throws.S.
 * No runtime C translation unit is linked. All temporary records use the
 * foreground combat workspace, leaving interrupts and the stack untouched.
 * Owner reaction fields are free while G_THROW: vy=ax, vx=ay, fraction=bank,
 * profile=node, phase=phase, forced=grip, script=animation wait. */
#ifndef AIR_THROW_IN_GAME
#include "game.h"
#include "combat_scratch.h"
#include "super_moves.h"
#include "sequence_moves.h"
#include <string.h>
extern uint8_t game_sfx[2];
extern uint8_t walk_cache[];
extern SuperFrame super_frame[2];
extern SuperCombat super_combat[2];
extern uint16_t command_victim_pose;
extern uint8_t sequence_move[2],sequence_age_high[2];
extern void State(Fighter *,uint8_t);
extern void Voice(uint8_t,uint8_t);
extern int16_t Clamp(int16_t);
extern int16_t SourceX(int16_t);
extern uint8_t CollisionLift(uint8_t);
extern uint8_t Invulnerable(Fighter *);
extern uint8_t Recoiling(uint8_t);
extern void FighterShape(uint8_t,NormalShape *);
#endif
#define AIR_HEAD (walk_cache+64)
#define AIR_NODE (walk_cache+82)
#define AIR_ATTACH (walk_cache+86)
#define AIR_SEED ((int16_t *)(walk_cache+96))
#define AIR_THROW_FLAG 64
#define AIR_NODE_BYTES 107
static uint16_t AirWord(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static void AirBankRead(uint8_t i,uint16_t offset,void *dst,uint8_t n){
    SequenceRead(i,game.reaction[i].fraction+offset,dst,n);
}
static void AirNodeRead(uint8_t i){
    AirBankRead(i,AirWord(AIR_HEAD+4)+(uint16_t)game.reaction[i].profile*AIR_NODE_BYTES-game.reaction[i].fraction,AIR_NODE,4);
}
static void AirNodeBegin(uint8_t i,uint8_t node){
    game.reaction[i].profile=node;AirNodeRead(i);game.reaction[i].script=AIR_NODE[1];
}
static void AirAnimate(uint8_t i){
    if(!--game.reaction[i].script)AirNodeBegin(i,AIR_NODE[3]);
}
/* Signed fixed-point displacement retains fractional position through a
 * reversal. The product needs more than16 bits for accelerating launches. */
static __attribute__((noinline)) int8_t AirDisplace(uint16_t *fraction,int16_t vx){
    int32_t next=(int32_t)vx*25+*fraction;
    *fraction=(uint16_t)next&8191;return next>>13;
}
static void AirIntegrate(uint8_t i){
    AirMotion *a=&game.air[i];ReactionMotion *r=&game.reaction[i];
    game.fighter[i].x=Clamp(game.fighter[i].x+AirDisplace(&a->fraction,a->vx));
    a->height+=a->vy;a->vx+=r->vy;a->vy+=r->vx;
}
static void AirDamage(uint8_t i,uint8_t amount){
    Fighter *b=&game.fighter[i^1];uint8_t id=FighterIdentity(i);
    if((game.throw_flags&2)&&id!=3&&id!=6)amount>>=1;
    b->hp=b->hp>amount?b->hp-amount:0;
    game_sfx[i^1]=SFX_HIT_HARD;Voice(i^1,b->hp?VOICE_HIT1:VOICE_DEFEAT);
}
static void AirRelease(uint8_t i){
    uint8_t v=i^1;Fighter *a=&game.fighter[i],*b=&game.fighter[v];
    uint8_t reverse=FighterIdentity(i)==1||FighterIdentity(i)==6;
    uint8_t face=a->face^reverse;ReactionMotion *r=&game.reaction[v];
    int16_t vx=(int16_t)AirWord(AIR_HEAD+10),ax=(int16_t)AirWord(AIR_HEAD+12);
    int16_t vy=(int16_t)AirWord(AIR_HEAD+14),ay=(int16_t)AirWord(AIR_HEAD+16);
    if(game.throw_flags&2){vx=426;ax=0;vy=1344;ay=-63;}
    uint8_t identity=FighterIdentity(v);
    if(identity==2||identity==8||identity==9||identity==11)ay=!(game.throw_flags&2)&&FighterIdentity(i)==4?-72:-66;
    ReactionInit(r,r->height,0,face,!(game.throw_flags&2),7);
    r->vx=face?-vx:vx;r->vy=vy;r->profile=128;
    game.air[v].vx=face?-ax:ax;game.air[v].vy=ay;
    State(b,b->hp?G_FALL:G_KO);b->age=1;if(!b->hp)r->forced=1;
}
static void AirPublish(uint8_t i){
    Fighter *a=&game.fighter[i],*b=&game.fighter[i^1];
    ReactionMotion *r=&game.reaction[i];
    uint16_t node=AirWord(AIR_HEAD+4)+(uint16_t)r->profile*AIR_NODE_BYTES-r->fraction;
    super_frame[i]=(SuperFrame){AIR_NODE[0],0,0,0,0};
    AirBankRead(i,node+4,&super_combat[i],31);
    int16_t h=game.air[i].height;uint16_t lift=h>0?((h+255)>>8)*5/7:0;
    a->lift=lift>127?127:lift;
    if(b->state==G_THROWN){
        AirBankRead(i,node+35+(uint16_t)FighterIdentity(i^1)*4,AIR_ATTACH,4);
        int16_t dx=(int8_t)AIR_ATTACH[0];if(!a->face)dx=-dx;
        dx=(dx*25+16)>>5;
        int16_t x=a->x+dx,shift=x<0?-x:x>368?368-x:0;
        a->x=Clamp(a->x+shift);b->x=Clamp(x+shift);
        int32_t height=(int32_t)game.air[i].height+(int16_t)(int8_t)AIR_ATTACH[1]*256;
        game.reaction[i^1].height=height;
        lift=height>0?((height+255)>>8)*5/7:0;b->lift=lift>127?127:lift;
        b->face=a->face^!!(AIR_ATTACH[2]&64);b->age=AIR_ATTACH[3]>>2;
        b->hit_done=!!(AIR_ATTACH[2]&128);b->air_attack=height<0?((uint16_t)-height>>8)*5/7:0;
    }
}
void JumpSeed(uint8_t i){
    Fighter *a=&game.fighter[i];
    uint8_t direction=0;int8_t dx=game.jump_dx[i];
    if(a->state==G_SUPER){if(sequence_move[i]==5)direction=dx<0?2:1;}
    else if(dx)direction=((dx<0)==!!a->face)?1:2;
    TauntRead(i,12,walk_cache+90,2);
    SequenceRead(i,AirWord(walk_cache+90)+(uint16_t)direction*12,AIR_SEED,12);
    int16_t h=0,vx=AIR_SEED[2],vy=AIR_SEED[3],ax=AIR_SEED[4],ay=AIR_SEED[5];
    for(uint8_t t=AIR_SEED[0];t<a->age;t++){h+=vy;vx+=ax;vy+=ay;}
    AIR_SEED[1]=h;AIR_SEED[2]=vx;AIR_SEED[3]=vy;AIR_SEED[4]=ax;AIR_SEED[5]=ay;
}
void TryAirThrow(uint8_t i,uint16_t input,uint16_t edge){
    Fighter *a=&game.fighter[i],*b=&game.fighter[i^1];
    uint8_t jumping=a->state==G_JUMP||(a->state==G_SUPER&&sequence_move[i]>=4&&sequence_move[i]<=5);
    if(!(edge&(G_Y|G_L))||input&G_CPU_COMMAND||!jumping||
       (a->air_attack&&a->air_attack!=255)||Recoiling(i)||!a->hp||!b->hp||
       !a->lift||!b->lift||Invulnerable(b)||
       !(b->state==G_JUMP||b->state==G_AIR_TATSU||b->state==G_SUPER))return;
    TauntRead(i,10,walk_cache+176,2);uint16_t bank=AirWord(walk_cache+176);if(!bank)return;
    SequenceRead(i,bank,AIR_HEAD,18);
    JumpSeed(i);
    int16_t h=AIR_SEED[1],vx=AIR_SEED[2],vy=AIR_SEED[3],ax=AIR_SEED[4],ay=AIR_SEED[5];
    uint8_t id=FighterIdentity(i),minimum=id==4&&vy<0?32:48;
    if(h<(int16_t)minimum*256)return;
    int16_t x=SourceX(a->x)-SourceX(b->x),cx=(int8_t)AIR_HEAD[0];if(!a->face)cx=-cx;
    int16_t y=CollisionLift(i^1)-(h>>8)-(int8_t)AIR_HEAD[2];
    if(x+cx<-(int16_t)AIR_HEAD[1]||x+cx>AIR_HEAD[1]||y<-(int16_t)AIR_HEAD[3]||y>AIR_HEAD[3])return;
    FighterShape(i^1,(NormalShape *)walk_cache);if(!(((NormalShape *)walk_cache)->mask&7))return;
    command_victim_pose=GamePose(i^1);State(a,G_THROW);State(b,G_THROWN);
    game.throw_flags=AIR_THROW_FLAG;
    game.pending_special[i]=game.pending_normal[i]=0;
    game.dizzy_pending&=~(1<<(i^1));game.dizzy[i^1]=game.dizzy_timer[i^1]=0;
    game.special_push[i^1]=game.special_hurt[i^1]=game.air_guard[i^1]=0;
    AirMotion *air=&game.air[i];ReactionMotion *r=&game.reaction[i];
    *air=(AirMotion){h,vy,a->face?-vx:vx,4096,0};
    r->vy=a->face?-ax:ax;r->vx=ay;r->fraction=bank;r->phase=2;
    r->forced=id==8?0:id==1?10:12;
    if(id==1&&air->vx)a->face=air->vx>0?1:0;
    if(id==6){a->face=!!(input&G_LEFT)?0:1;air->vx=r->vy=0;}
    if(id==4)a->face=!!(input&G_LEFT)?1:0;
    if(id==8)air->vy=0;
    AirNodeBegin(i,AIR_HEAD[6]);Voice(i,VOICE_THROW);
}
void AirThrowAdvance(uint8_t i){
    Fighter *a=&game.fighter[i];AirMotion *air=&game.air[i];ReactionMotion *r=&game.reaction[i];
    AirBankRead(i,0,AIR_HEAD,18);AirNodeRead(i);uint8_t id=FighterIdentity(i),finish=0,animate=1;
    if(!a->age){a->age=1;AirPublish(i);return;}
    if(a->age<255)a->age++;
    if(id==1){
        if(r->phase==2){if(!--r->forced)r->phase=4;}
        else if(r->phase==4){
            r->vy=0;AirIntegrate(i);
            if(air->height<=0){air->height=-(uint8_t)-air->height;r->phase=6;air->vx=a->face?1024:-1024;r->vy=air->vy=r->vx=0;}
        }else if(r->phase==6){AirIntegrate(i);if(AIR_NODE[2]&127){r->phase=8;AirDamage(i,AIR_HEAD[9]);AirRelease(i);}}
        else if(AIR_NODE[2]&128){a->face^=1;finish=1;}
    }else if(id==3){
        if(r->phase==2&&!--r->forced)r->phase=4;
        if(r->phase==4){AirIntegrate(i);if(air->height<=0){r->phase=6;air->height=0;AirDamage(i,AIR_HEAD[9]);AirNodeBegin(i,AIR_HEAD[7]);animate=0;}}
        else if(r->phase==6){if(AIR_NODE[2]){r->phase=8;AirRelease(i);}}
        else if(r->phase==8&&(AIR_NODE[2]&128))finish=1;
    }else if(id==6||id==4){
        if(r->phase==2){if(!--r->forced)r->phase=4;animate=0;}
        else if(r->phase==4){
            AirIntegrate(i);
            if(air->vy<0&&air->height<=-256){r->phase=id==6?6:8;air->height=0;if(id==6)AirDamage(i,AIR_HEAD[9]);AirNodeBegin(i,AIR_HEAD[id==6?7:8]);animate=0;}
            else if(id==4&&(AIR_NODE[2]&127)){r->phase=6;AirDamage(i,AIR_HEAD[9]);AirRelease(i);}
        }else if(id==6&&r->phase==6){if(AIR_NODE[2]){r->phase=8;AirRelease(i);air->vy=1024;AirIntegrate(i);}}
        else if((id==6&&r->phase==8)||(id==4&&r->phase==6)){AirIntegrate(i);if(air->vy<0&&air->height<=-256)finish=1;}
        else if(id==4&&r->phase==8){r->phase=10;AirDamage(i,17); /* Original damage ID0F, default level16. */AirRelease(i);}
        else if(id==4&&r->phase==10&&(AIR_NODE[2]&128))finish=1;
    }else{
        if(r->phase==2){
            if(AIR_NODE[2]!=2)AirIntegrate(i);
            if(AIR_NODE[2]==1){r->phase=4;AirDamage(i,AIR_HEAD[9]);AirRelease(i);air->vy=0;air->vx=a->face?170:-170;r->vy=a->face?-3:3;}
        }else{AirIntegrate(i);if(air->height<=0)finish=1;}
    }
    if(finish){a->lift=0;State(a,G_IDLE);memset(r,0,sizeof *r);game.throw_flags=0;return;}
    if(animate)AirAnimate(i);AirPublish(i);
}
/* Called only for a victim with reaction profile128 and phase0. All four
 * velocity/acceleration components are retained from the original table. */
int8_t AirReactionAdvance(ReactionMotion *r){
    uint8_t i=r==&game.reaction[1];
    r->height+=r->vy;if(r->height<0)r->height=0;
    int8_t dx=AirDisplace(&r->fraction,r->vx);
    r->vx+=game.air[i].vx;r->vy+=game.air[i].vy;return dx;
}
