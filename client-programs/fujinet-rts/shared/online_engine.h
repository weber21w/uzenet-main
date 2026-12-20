#ifndef RTS_ONLINE_ENGINE_H
#define RTS_ONLINE_ENGINE_H
#define C_WORLD_WIDTH 128
#define C_UNIT_CAP 16
#define C_BUILDING_CAP 14
#define C_ONLINE_RULES 1
#include "../atari/combat.h"
#include "wire.h"
#include "../atari/assets.h"
typedef struct {Unit u[16];CBattle b;uint8_t world[16384],phase,humans,bots,ready,train[2][2][4],buildKind[16];uint16_t wood[2],food[2],epoch,tick;} NGame;
static void nInit(NGame *g,uint16_t epoch){
    uint8_t i,x,y;memset(g,0,sizeof(*g));/* Preserve the starter clearing; the surrounding world is server-only. */
    for(y=0;y<128;y++)for(x=0;x<128;x++){
        uint8_t t=0;
        if((x%29<4 && y%23<7) || (x%31==9 && y%19<3))t=1;
        if(x%37==30 && y%29==20)t=17;
        if(y%32==16 || x%32==16)t=3;
        g->world[(uint16_t)y*128+x]=t;
    }
    for(y=0;y<32;y++)memcpy(g->world+(uint16_t)y*128,initialWorld+(uint16_t)y*32,32);g->epoch=epoch;g->wood[0]=g->wood[1]=200;g->food[0]=g->food[1]=100;
    /* A sea and a southern channel connect to the starter river. Shore stays walkable. */
    for(y=8;y<40;y++)for(x=36;x<76;x++)g->world[(uint16_t)y*128+x]=x<40?0:4;
    for(y=27;y<30;y++)for(x=20;x<41;x++)g->world[(uint16_t)y*128+x]=4;
    for(i=0;i<16;i++){g->u[i].team=i/8;g->u[i].type=i%8<5?i%8:0;g->u[i].x=i<8?5+i%8:24+i%8;g->u[i].y=i<8?9:10;}
    cInit(&g->b,g->u);for(i=0;i<16;i++)if(i%8>=5)g->b.hp[i]=0;
    for(i=0;i<2;i++){g->train[i][0][0]=g->train[i][0][3]=255;g->train[i][1][0]=g->train[i][1][3]=255;}g->b.buildings[3].hp=g->b.buildings[3].maxhp=50;
    for(y=15;y<18;y++)for(x=25;x<29;x++)g->world[(uint16_t)y*128+x]=6;
    /* Equal starting houses; remove the old extra friendly house. */
    for(y=5;y<7;y++)for(x=12;x<14;x++)g->world[(uint16_t)y*128+x]=0;
    g->b.buildings[2].x=26;g->b.buildings[2].y=12;g->b.buildings[2].team=1;
    for(y=0;y<2;y++)for(x=0;x<2;x++)g->world[(uint16_t)(12+y)*128+26+x]=7+y*2+x;
}
static uint8_t nAt(const NGame *g,uint8_t x,uint8_t y){uint8_t i;for(i=0;i<16;i++)if(g->b.hp[i] && g->u[i].x==x && g->u[i].y==y)return i;return 255;}
static uint8_t nPass(const NGame *g,uint8_t x,uint8_t y){uint8_t t;if(x>=128 || y>=128)return 0;t=g->world[(uint16_t)y*128+x];return t==0 || t==2 || t==3 || t==5 || t==6;}
static uint8_t nPassType(const NGame *g,uint8_t type,uint8_t x,uint8_t y){return x<128 && y<128 && (rShip(type)?g->world[(uint16_t)y*128+x]==4:nPass(g,x,y));}
static uint8_t nCoast(const NGame *g,uint8_t x,uint8_t y){int xx,yy;for(yy=(int)y-1;yy<=y+2;yy++)for(xx=(int)x-1;xx<=x+2;xx++)if(xx>=0 && yy>=0 && xx<128 && yy<128 && g->world[yy*128+xx]==4 && (xx==x || xx==x+1 || yy==y || yy==y+1))return 1;return 0;}
static uint8_t nHouse(const NGame *g,uint8_t x,uint8_t y){uint8_t dx,dy;if(x>=127 || y>=127)return 0;for(dy=0;dy<2;dy++)for(dx=0;dx<2;dx++)if(!nPass(g,x+dx,y+dy) || nAt(g,x+dx,y+dy)!=255)return 0;return 1;}
static uint8_t nPopulation(const NGame *g,uint8_t team){uint8_t i,n=0;for(i=team*8;i<team*8+8;i++)if(g->b.hp[i])n++;return n;}
static uint8_t nPopLimit(const NGame *g,uint8_t team){uint8_t i,n=5;for(i=0;i<C_BUILDINGS;i++)if(g->b.buildings[i].hp && g->b.buildings[i].team==team && g->b.buildings[i].kind==7)n+=2;return n>8?8:n;}
static uint8_t nBuildingSlot(const NGame *g,uint8_t team){uint8_t i,start=team?9:4;for(i=start;i<start+5;i++)if(!g->b.buildings[i].hp)return i;return 255;}
static uint8_t nSiteSlot(const NGame *g,uint8_t team,uint8_t type){uint8_t house=team?2:1;if(type==B_HOUSE && !g->b.buildings[house].hp)return house;return nBuildingSlot(g,team);}
static uint8_t nAddBuilding(NGame *g,uint8_t team,uint8_t type,uint8_t x,uint8_t y){
 uint8_t id,dx,dy;CBuilding *p;
 if(type<B_HOUSE || type>=B_TYPES || !nHouse(g,x,y) || (type==B_DOCK && !nCoast(g,x,y)) || (id=nSiteSlot(g,team,type))==255)return 255;
 p=g->b.buildings+id;p->x=x;p->y=y;p->w=p->h=2;p->team=team;p->hp=p->maxhp=rBHp(type);p->kind=rBKind(type);
 for(dy=0;dy<2;dy++)for(dx=0;dx<2;dx++)g->world[(uint16_t)(y+dy)*128+x+dx]=7+dy*2+dx;
 return id;
}
static void nCredit(uint16_t *bank,uint8_t amount){*bank=*bank<=65535U-amount?*bank+amount:65535;}
static uint8_t nReserved(const NGame *g,uint8_t team){return (g->train[team][0][0]!=255)+(g->train[team][1][0]!=255);}
static uint8_t nBusyBuilding(const NGame *g,uint8_t id){uint8_t t,l;for(t=0;t<2;t++)for(l=0;l<2;l++)if(g->train[t][l][0]!=255 && (g->train[t][l][3]>>4)==id)return 1;return 0;}
static uint8_t nProducer(const NGame *g,uint8_t team,uint8_t kind,uint8_t freeOnly){uint8_t i;for(i=0;i<C_BUILDINGS;i++)if(g->b.buildings[i].hp && g->b.buildings[i].team==team && rBFromKind(g->b.buildings[i].kind)==rTrainSite(kind) && (!freeOnly || !nBusyBuilding(g,i)))return i;return 255;}
static void nRefund(NGame *g,uint8_t team,uint8_t lane){uint8_t *q=g->train[team][lane];if(q[0]!=255){nCredit(g->wood+team,rCostWood(q[0]));nCredit(g->food+team,rCostFood(q[0]));}q[0]=q[3]=255;q[1]=q[2]=0;}
static uint8_t nCancel(NGame *g,uint8_t team,uint8_t source){uint8_t l;if(source>=C_BUILDINGS || g->b.buildings[source].team!=team)return 0;for(l=0;l<2;l++)if(g->train[team][l][0]!=255 && (g->train[team][l][3]>>4)==source){nRefund(g,team,l);return 1;}return 0;}
static uint8_t nTrainAt(NGame *g,uint8_t team,uint8_t kind,uint8_t source){
 uint8_t i,l,j,busy,*q;
 if(team>1 || kind>=R_TYPES || nPopulation(g,team)+nReserved(g,team)>=nPopLimit(g,team) || g->wood[team]<rCostWood(kind) || g->food[team]<rCostFood(kind))return 0;
 if(source==255)source=nProducer(g,team,kind,1);
 if(source>=C_BUILDINGS || !g->b.buildings[source].hp || g->b.buildings[source].team!=team || rBFromKind(g->b.buildings[source].kind)!=rTrainSite(kind) || nBusyBuilding(g,source))return 0;
 for(l=0;l<2;l++)if(g->train[team][l][0]==255)break;if(l==2)return 0;
 for(i=team*8;i<team*8+8;i++)if(!g->b.hp[i]){busy=0;for(j=0;j<2;j++)if(g->train[team][j][0]!=255 && (g->train[team][j][3]&15)==i)busy=1;if(!busy)break;}
 if(i==team*8+8)return 0;q=g->train[team][l];
 g->wood[team]-=rCostWood(kind);g->food[team]-=rCostFood(kind);q[0]=kind;q[1]=q[2]=rTrainTime(kind);q[3]=(source<<4)|i;return 1;
}
static uint8_t nTrain(NGame *g,uint8_t team,uint8_t kind){return nTrainAt(g,team,kind,255);}
static void nProduction(NGame *g){
 uint8_t team,lane,*q;int x,y;Unit *u;
 for(team=0;team<2;team++)for(lane=0;lane<2;lane++){
  CBuilding *base;q=g->train[team][lane];if(q[0]==255)continue;base=g->b.buildings+(q[3]>>4);
  if(!base->hp || base->team!=team || rBFromKind(base->kind)!=rTrainSite(q[0])){nRefund(g,team,lane);continue;}
  if(q[1]>1){q[1]--;continue;}if(nPopulation(g,team)>=nPopLimit(g,team))continue;
  for(y=(int)base->y-1;y<=base->y+base->h;y++)for(x=(int)base->x-1;x<=base->x+base->w;x++)if(x>=0 && y>=0 && x<128 && y<128 && nPassType(g,q[0],x,y) && nAt(g,x,y)==255){
   uint8_t id=q[3]&15;u=g->u+id;memset(u,0,sizeof(*u));u->x=x;u->y=y;u->type=q[0];u->team=team;g->b.hp[id]=rHp(u->type);g->b.target[id]=255;g->b.cooldown[id]=g->b.flash[id]=g->buildKind[id]=0;
   q[0]=q[3]=255;q[1]=q[2]=0;goto nextLane;
  }
  nextLane:;
 }
}
static uint8_t nOrder(NGame *g,uint8_t team,uint8_t op,uint8_t unit,uint8_t a,uint8_t b){
    Unit *u;uint8_t x,y;
    if(g->phase!=1 || team>1)return 0;
    if(op==R_TRAIN)return !b && nTrainAt(g,team,unit,a);
    if(op==R_CANCEL)return !(a || b) && nCancel(g,team,unit);
    if(unit>=16 || !g->b.hp[unit] || g->u[unit].team!=team)return 0;u=g->u+unit;
    if(op==R_STOP){if(a || b)return 0;cStop(&g->b,g->u,unit);return 1;}
    if(op==R_ATTACK){if(b || !cTarget(&g->b,g->u,unit,a,&x,&y))return 0;return cAttack(&g->b,g->u,unit,a);}
    if(op==R_BUILD || op==R_DOCK || (op>=R_BARRACKS && op<=R_WORKSHOP)){
        uint8_t type=op==R_BUILD?B_HOUSE:op==R_DOCK?B_DOCK:op-8;
        if(u->type!=VILLAGER || g->wood[team]<rBCost(type) || !nHouse(g,a,b) || (type==B_DOCK && !nCoast(g,a,b)) || nSiteSlot(g,team,type)==255)return 0;
        cStop(&g->b,g->u,unit);g->buildKind[unit]=type;u->order=C_BUILD;u->tx=a;u->ty=b;u->work=0;return 1;
    }
    if(op==R_FARM){if(!rWorker(u->type) || a>=128 || b>=128 || g->world[(uint16_t)b*128+a]!=(u->type==FISHING_SHIP?4:6))return 0;op=C_FARM;}
    if(a>=128 || b>=128 || op<1 || (op>3 && op!=C_FARM) || ((op==R_CHOP || op==R_BUILD) && u->type!=VILLAGER))return 0;
    if(op==R_MOVE && (!nPassType(g,u->type,a,b) || (nAt(g,a,b)!=255 && nAt(g,a,b)!=unit)))return 0;
    if(op==R_CHOP && g->world[(uint16_t)b*128+a]!=1)return 0;
    cStop(&g->b,g->u,unit);u->order=op;u->tx=a;u->ty=b;u->work=0;return 1;
}
/* All eight edge-adjacent cells are valid work positions for a 2x2 site. */
static uint8_t nBuildReach(const Unit *u,uint8_t x,uint8_t y){return ((x+1==u->tx || x==u->tx+2) && (y==u->ty || y==u->ty+1)) || ((y+1==u->ty || y==u->ty+2) && (x==u->tx || x==u->tx+1));}
/* Bounded server-only BFS: clients receive positions, never search routes. */
static uint8_t nGoal(const NGame *g,const Unit *u,uint8_t x,uint8_t y){
    uint8_t tx=u->tx,ty=u->ty,d;
    if(u->order==C_ATTACK){uint8_t target=g->b.target[(uint8_t)(u-g->u)];if(target>=128 && target<142){const CBuilding *b=g->b.buildings+target-128;tx=x<b->x?b->x:x>=b->x+b->w?b->x+b->w-1:x;ty=y<b->y?b->y:y>=b->y+b->h?b->y+b->h-1:y;}}
    d=cAbs(x,tx)+cAbs(y,ty);
    if(u->order==C_MOVE)return !d;
    if(u->order==C_BUILD)return nBuildReach(u,x,y);
    if(u->order==C_CHOP || u->order==C_FARM)return d<=1;
    return d<=cRange(u->type) && d>=rMinRange(u->type) && (!rNeedsSight(u->type) || cSight(g->world,x,y,tx,ty));
}
static uint8_t nNext(const NGame *g,const Unit *u,uint8_t *x,uint8_t *y){
    uint16_t queue[16384],head=0,tail=1,start=(uint16_t)u->y*128+u->x,z,next,back;uint8_t prev[16384],d,nx,ny;
    memset(prev,0,16384);queue[0]=start;prev[start]=255;
    while(head<tail){z=queue[head++];nx=z%128;ny=z/128;
        if(z!=start && nGoal(g,u,nx,ny)){
            while(1){d=prev[z];back=d==1?z+1:d==2?z-1:d==3?z+128:z-128;if(back==start){*x=z%128;*y=z/128;return 1;}z=back;}
        }
        for(d=0;d<4;d++){
            if((!d && !nx) || (d==1 && nx==127) || (d==2 && !ny) || (d==3 && ny==127))continue;
            next=d==0?z-1:d==1?z+1:d==2?z-128:z+128;
            if(!prev[next] && nPassType(g,u->type,next%128,next/128) && nAt(g,next%128,next/128)==255){prev[next]=d+1;queue[tail++]=next;}
        }
    }return 0;
}
/* Modest deterministic skirmish AI: gather, house, recruit and attack. */
static void nBots(NGame *g){
 uint8_t team,i,j,worker,kind,target,best,d;int x,y,cx,cy;
 if(g->tick&1)return;
 for(team=0;team<2;team++)if(g->bots&(1<<team)){
  uint16_t woodGoal;worker=255;kind=SCOUT;
  for(i=team*8;i<team*8+8;i++)if(g->b.hp[i] && g->u[i].type==VILLAGER){worker=i;break;}
  if(worker==255)kind=VILLAGER;else for(i=(1-team)*8;i<(1-team)*8+8;i++)if(g->b.hp[i]){if(g->u[i].type==ARCHER){kind=SKIRMISHER;break;}if(g->u[i].type==KNIGHT || g->u[i].type==SCOUT)kind=PIKEMAN;}
  woodGoal=rCostWood(kind)+(nProducer(g,team,kind,0)==255?rBCost(rTrainSite(kind)):0);if(nPopulation(g,team)+nReserved(g,team)>=nPopLimit(g,team) && nPopLimit(g,team)<8)woodGoal+=40;if(woodGoal<80)woodGoal=80;
  nTrain(g,team,kind);
  if(worker!=255){
   Unit *u=g->u+worker;
   if(u->order==C_FARM && g->wood[team]<woodGoal && g->food[team]>=rCostFood(kind)+20)cStop(&g->b,g->u,worker);
   if(!u->order){
    {uint8_t need=nPopulation(g,team)+nReserved(g,team)>=nPopLimit(g,team) && nPopLimit(g,team)<8?B_HOUSE:nProducer(g,team,kind,0)==255?rTrainSite(kind):0;
     if(need && g->wood[team]>=rBCost(need)){
      const CBuilding *base=g->b.buildings+(team?3:0);
      for(y=base->y-4;y<=base->y+5 && !u->order;y++)for(x=base->x-4;x<=base->x+5;x++)if(x>=0 && y>=0 && x<127 && y<127 && nHouse(g,x,y) && nOrder(g,team,need==B_HOUSE?R_BUILD:need+8,worker,x,y))break;
     }
    }
    if(!u->order){
     best=255;cx=cy=-1;
     for(y=(int)u->y-12;y<=(int)u->y+12;y++)for(x=(int)u->x-12;x<=(int)u->x+12;x++)if(x>=0 && y>=0 && x<128 && y<128){
      uint8_t t=g->world[(uint16_t)y*128+x];d=cAbs(u->x,x)+cAbs(u->y,y);
      if(t==(g->wood[team]<woodGoal?1:6) && d<best){best=d;cx=x;cy=y;}
     }
     if(cx>=0)nOrder(g,team,g->wood[team]<woodGoal?R_CHOP:R_FARM,worker,cx,cy);
    }
   }
  }
  if(g->tick<24)continue;
  for(i=team*8;i<team*8+8;i++)if(g->b.hp[i] && g->u[i].type!=VILLAGER && (g->u[i].order==C_IDLE || g->u[i].order==C_ATTACK)){
   target=128+(team?0:3);best=rRange(g->u[i].type)>6?rRange(g->u[i].type)+1:7;
   for(j=(1-team)*8;j<(1-team)*8+8;j++)if(g->b.hp[j]){d=cAbs(g->u[i].x,g->u[j].x)+cAbs(g->u[i].y,g->u[j].y);if(d<best){best=d;target=j;}}
   if(g->b.target[i]!=target)cAttack(&g->b,g->u,i,target);
  }
 }
}
static void nStep(NGame *g){
    uint8_t i,nx,ny,d;Unit *u;
    if(g->phase!=1)return;g->tick++;nBots(g);g->b.event=g->b.fxKind=0;cStepForTeams(&g->b,g->u,g->world,g->bots,0);
    if(g->b.result){uint8_t t,l;for(t=0;t<2;t++)for(l=0;l<2;l++)nRefund(g,t,l);g->phase=2;return;}
    nProduction(g);
    for(i=0;i<16;i++){
        u=g->u+i;if(!g->b.hp[i] || !u->order)continue;
        if(u->order==C_ATTACK && cInRange(&g->b,g->u,g->world,i))continue;
        d=cAbs(u->x,u->tx)+cAbs(u->y,u->ty);
        if(u->order==C_FARM && d<=1){if(g->world[(uint16_t)u->ty*128+u->tx]!=(u->type==FISHING_SHIP?4:6)){cStop(&g->b,g->u,i);continue;}if(++u->work>=8){u->work=0;if(g->food[u->team]<=65525)g->food[u->team]+=10;}continue;}
        if((u->order==C_CHOP && d<=1) || (u->order==C_BUILD && nBuildReach(u,u->x,u->y))){
            if(++u->work<(u->order==C_BUILD?rBWork(g->buildKind[i]):4))continue;
            if(u->order==C_CHOP && g->world[(uint16_t)u->ty*128+u->tx]==1){g->world[(uint16_t)u->ty*128+u->tx]=2;if(g->wood[u->team]<=65525)g->wood[u->team]+=10;}
            if(u->order==C_BUILD && g->wood[u->team]>=rBCost(g->buildKind[i]) && nAddBuilding(g,u->team,g->buildKind[i],u->tx,u->ty)!=255){
                g->wood[u->team]-=rBCost(g->buildKind[i]);
            }cStop(&g->b,g->u,i);continue;
        }
        if(!d && u->order!=C_BUILD){cStop(&g->b,g->u,i);continue;}
        if(g->tick%rMoveTime(u->type))continue;
        if(nNext(g,u,&nx,&ny)){u->x=nx;u->y=ny;}
    }
}
static void nSnapshot(const NGame *g,uint8_t *s){
    uint8_t i,*p;memset(s,0,176);s[0]=R_PROFILE;s[1]=g->phase;s[3]=g->b.result==1?0:g->b.result==2?1:255;s[4]=g->epoch;s[5]=g->epoch>>8;s[6]=g->tick;s[7]=g->tick>>8;s[10]=g->humans;s[11]=g->bots;
    for(i=0;i<2;i++){s[12+i*2]=g->wood[i];s[13+i*2]=g->wood[i]>>8;s[16+i*2]=g->food[i];s[17+i*2]=g->food[i]>>8;}
    for(i=0;i<16;i++){const Unit *u=g->u+i;p=s+20+i*5;p[0]=u->x;p[1]=u->y;p[2]=rUnitMeta(u->type,u->team,u->order);p[3]=g->b.hp[i];p[4]=g->b.target[i];}
    for(i=0;i<4;i++)memcpy(s+rQOffset(i&1,i>>1),g->train[i&1][i>>1],4);
    for(i=0;i<C_BUILDINGS;i++){const CBuilding *b=g->b.buildings+i;uint8_t type=rBFromKind(b->kind);p=s+108+i*4;if(type>=B_TYPES)continue;p[0]=b->x;p[1]=b->y;p[2]=type|(b->team<<3);p[3]=b->hp;}
    s[172]=g->b.event;s[173]=g->b.fxX;s[174]=g->b.fxY;s[175]=g->b.fxKind;
}
#endif
