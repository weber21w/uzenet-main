#ifndef RTS_COMBAT_H
#define RTS_COMBAT_H
#include <stdint.h>
#ifndef C_WORLD_WIDTH
#define C_WORLD_WIDTH 32
#endif
#include <string.h>
#include "../shared/roster.h"
#ifndef C_BUILDING_CAP
#define C_BUILDING_CAP 8
#endif
#ifndef C_UNIT_CAP
#define C_UNIT_CAP 11
#endif
enum {C_IDLE,C_MOVE,C_CHOP,C_BUILD,C_ATTACK,C_FARM};
enum {C_NONE=255,C_BUILDING=128,C_BUILDINGS=C_BUILDING_CAP,C_UNITS=C_UNIT_CAP};
typedef struct {unsigned char x,y,type,team,order,tx,ty,work;} Unit;
typedef struct {unsigned char x,y,w,h,team,hp,maxhp,kind;} CBuilding;
typedef struct {
    unsigned char hp[C_UNITS],target[C_UNITS],cooldown[C_UNITS],flash[C_UNITS];
    CBuilding buildings[C_BUILDINGS];
    unsigned char result,event,fxX,fxY,fxKind,fxLife;
} CBattle;
static unsigned char cMaxHp(unsigned char t){
#ifdef C_ONLINE_RULES
return rHp(t);
#else
if(t>=SKIRMISHER)return rHp(t);switch(t){case VILLAGER:return 12;case PIKEMAN:return 20;case ARCHER:return 14;case KNIGHT:return 28;default:return 40;}
#endif
}
static unsigned char cAbs(unsigned char a,unsigned char b){return a>b?a-b:b-a;}
static unsigned char cRange(unsigned char t){return rRange(t);}
static unsigned char cDamage(unsigned char a,unsigned char d,unsigned char building){
#ifdef C_ONLINE_RULES
    return rDamage(a,d,building);
#else
    if(a>=SKIRMISHER || (!building && d>=SKIRMISHER))return rDamage(a,d,building);
    if(building)return a==RAM?10:a==KNIGHT?3:a==PIKEMAN?2:1;
    if(a==RAM)return 1;if(a==PIKEMAN && d==KNIGHT)return 10;
    return a==KNIGHT?5:a==VILLAGER?1:3;
#endif
}
static void cInit(CBattle *b,Unit *u){
    unsigned char i;memset(b,0,sizeof(*b));memset(b->target,255,C_UNITS);
    for(i=0;i<C_UNITS;i++)b->hp[i]=cMaxHp(u[i].type);
    b->buildings[0].x=9;b->buildings[0].y=7;b->buildings[0].w=3;b->buildings[0].h=2;b->buildings[0].hp=b->buildings[0].maxhp=50;b->buildings[0].kind=11;
    b->buildings[1].x=7;b->buildings[1].y=12;b->buildings[1].w=b->buildings[1].h=2;b->buildings[1].hp=b->buildings[1].maxhp=24;b->buildings[1].kind=7;
    b->buildings[2].x=12;b->buildings[2].y=5;b->buildings[2].w=b->buildings[2].h=2;b->buildings[2].hp=b->buildings[2].maxhp=24;b->buildings[2].kind=7;
    b->buildings[3].x=26;b->buildings[3].y=6;b->buildings[3].w=3;b->buildings[3].h=2;b->buildings[3].team=1;b->buildings[3].hp=b->buildings[3].maxhp=60;b->buildings[3].kind=11;
}
static unsigned char cBuildingAt(const CBattle *b,unsigned char x,unsigned char y){
    unsigned char i;for(i=0;i<C_BUILDINGS;i++){const CBuilding *p=b->buildings+i;if(p->hp && x>=p->x && x<p->x+p->w && y>=p->y && y<p->y+p->h)return i;}return C_NONE;
}
static unsigned char cAddHouse(CBattle *b,unsigned char x,unsigned char y,unsigned char team){
    unsigned char i;if(x>=C_WORLD_WIDTH-1 || y>=C_WORLD_WIDTH-1)return C_NONE;
    for(i=4;i<C_BUILDINGS;i++)if(!b->buildings[i].hp){CBuilding *p=b->buildings+i;p->x=x;p->y=y;p->w=p->h=2;p->team=team;p->hp=p->maxhp=24;p->kind=7;return i;}return C_NONE;
}
static unsigned char cTarget(const CBattle *b,const Unit *u,unsigned char actor,unsigned char target,unsigned char *x,unsigned char *y){
    const CBuilding *p;if(actor>=C_UNITS || !b->hp[actor])return 0;
    if(target<C_UNITS){if(!b->hp[target] || u[target].team==u[actor].team)return 0;*x=u[target].x;*y=u[target].y;return 1;}
    if(target<C_BUILDING || target>=C_BUILDING+C_BUILDINGS)return 0;
    p=b->buildings+(target-C_BUILDING);if(!p->hp || p->team==u[actor].team)return 0;
    *x=u[actor].x<p->x?p->x:u[actor].x>=p->x+p->w?p->x+p->w-1:u[actor].x;
    *y=u[actor].y<p->y?p->y:u[actor].y>=p->y+p->h?p->y+p->h-1:u[actor].y;return 1;
}
/* Center-to-center grid ray; forests and buildings block intermediate cells. */
static unsigned char cSight(const unsigned char *world,unsigned char ax,unsigned char ay,unsigned char bx,unsigned char by){
    int x=ax,y=ay,dx=cAbs(ax,bx),dy=-(int)cAbs(ay,by),sx=ax<bx?1:-1,sy=ay<by?1:-1,err,e;
    if(ax>=C_WORLD_WIDTH || ay>=C_WORLD_WIDTH || bx>=C_WORLD_WIDTH || by>=C_WORLD_WIDTH)return 0;
    err=dx+dy;
    while(x!=bx || y!=by){e=err*2;if(e>=dy){err+=dy;x+=sx;}if(e<=dx){err+=dx;y+=sy;}
        if(x!=bx || y!=by){unsigned char t=world[y*C_WORLD_WIDTH+x];if(t==1 || (t>=7 && t<=16))return 0;}}
    return 1;
}
static unsigned char cInRange(const CBattle *b,const Unit *u,const unsigned char *world,unsigned char i){
    unsigned char x,y;if(i>=C_UNITS || !cTarget(b,u,i,b->target[i],&x,&y))return 0;
    return cAbs(u[i].x,x)+cAbs(u[i].y,y)<=cRange(u[i].type) && cAbs(u[i].x,x)+cAbs(u[i].y,y)>=rMinRange(u[i].type) && (!rNeedsSight(u[i].type) || cSight(world,u[i].x,u[i].y,x,y));
}
static unsigned char cAttack(CBattle *b,Unit *u,unsigned char i,unsigned char target){
    unsigned char x,y;if(b->result || i>=C_UNITS || rWorker(u[i].type) || !cTarget(b,u,i,target,&x,&y))return 0;
    b->target[i]=target;u[i].order=C_ATTACK;u[i].tx=x;u[i].ty=y;u[i].work=0;return 1;
}
static void cStop(CBattle *b,Unit *u,unsigned char i){if(i<C_UNITS){u[i].order=C_IDLE;b->target[i]=C_NONE;}}
static void cForget(CBattle *b,Unit *u,unsigned char target){unsigned char i;for(i=0;i<C_UNITS;i++)if(b->target[i]==target)cStop(b,u,i);}
static void cStepForTeams(CBattle *b,Unit *u,unsigned char *world,unsigned char guards,unsigned char defeatMask){
    unsigned char i,j,best,d,x,y,target,damage,hp,old,result;
    if(b->result)return;
    for(i=0;i<C_UNITS;i++){
        if(!b->hp[i])continue;
        if(b->cooldown[i])b->cooldown[i]--;
        /* Enemy guards acquire nearby units. Player units retaliate when hit. */
        if((guards&(1<<u[i].team)) && !u[i].order && !rWorker(u[i].type)){best=5;target=C_NONE;
            for(j=0;j<C_UNITS;j++)if(b->hp[j] && u[j].team!=u[i].team){d=cAbs(u[i].x,u[j].x)+cAbs(u[i].y,u[j].y);if(d<best){best=d;target=j;}}
            if(target!=C_NONE)cAttack(b,u,i,target);
        }
        if(u[i].order!=C_ATTACK)continue;target=b->target[i];
        if(!cTarget(b,u,i,target,&x,&y)){cStop(b,u,i);continue;}
        u[i].tx=x;u[i].ty=y;if(!cInRange(b,u,world,i) || b->cooldown[i])continue;
        damage=cDamage(u[i].type,target<C_UNITS?u[target].type:0,target>=C_BUILDING);
        old=target<C_UNITS?b->hp[target]:b->buildings[target-C_BUILDING].hp;hp=old>damage?old-damage:0;
        #ifdef C_ONLINE_RULES
        b->cooldown[i]=rCooldown(u[i].type);
#else
        b->cooldown[i]=u[i].type==TREBUCHET?6:u[i].type==RAM?3:2;
#endif
        b->event=1;b->fxX=rRanged(u[i].type)?(u[i].x+x)/2:x;b->fxY=rRanged(u[i].type)?(u[i].y+y)/2:y;b->fxKind=u[i].type==TREBUCHET?2:rRanged(u[i].type)?1:2;b->fxLife=12;
        if(target<C_UNITS){b->hp[target]=hp;b->flash[target]=10;
            if(!hp){cStop(b,u,target);cForget(b,u,target);b->event=2;}
            else if(!u[target].order && !rWorker(u[target].type))cAttack(b,u,target,i);
        }else{
            CBuilding *p=b->buildings+(target-C_BUILDING);p->hp=hp;b->event=3;
            if(!hp){for(y=p->y;y<p->y+p->h;y++)for(x=p->x;x<p->x+p->w;x++)world[(unsigned int)y*C_WORLD_WIDTH+x]=3;cForget(b,u,target);
                result=target==C_BUILDING?2:target==C_BUILDING+3?1:0;
                if(result){b->result=result;for(j=0;j<C_UNITS;j++)cStop(b,u,j);return;}
            }
        }
    }
    best=0;for(i=0;i<C_UNITS;i++)if(b->hp[i] && !rWorker(u[i].type))best|=1<<u[i].team;
    d=defeatMask&~best;
    if(d){b->result=d==3?3:d&1?2:1;for(i=0;i<C_UNITS;i++)cStop(b,u,i);}
}
/* Preserve the original offline Atari sandbox's guard and defeat behavior. */
static void cStep(CBattle *b,Unit *u,unsigned char *world){cStepForTeams(b,u,world,2,1);}
#endif
