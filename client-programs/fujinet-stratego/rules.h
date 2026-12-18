#ifndef S_RULES_H
#define S_RULES_H
#include <stdint.h>
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#define ROM PROGMEM
#define RD(p) pgm_read_byte(p)
#else
#define ROM
#define RD(p) (*(const uint8_t *)(p))
#endif
enum {S_SETUP=1,S_PLAY=2,S_WON=3,S_NONE=255};
typedef struct {uint8_t board[100],from[2],to[2],repeat[2],turn,winner,phase,ready,battle[6],moves[2],quiet[2];} SGame;
static const uint8_t sArmy[12] ROM={1,8,5,4,4,4,3,2,1,1,6,1};
static uint16_t sWord(const uint8_t *v){return v[0]|((uint16_t)v[1]<<8);}
static void sInc(uint8_t *v){if(!++v[0])v[1]++;}
static uint16_t sRandom(uint16_t *seed){*seed=(uint16_t)(*seed*109U+89U);return *seed;}
static uint8_t sLake(uint8_t z){return z<100 && (z/10==4 || z/10==5) && (z%10==2 || z%10==3 || z%10==6 || z%10==7);}
static uint8_t sOwner(uint8_t v){return (v>>4)&1;}
static uint8_t sHome(uint8_t p,uint8_t z){return z<100 && (p?z<40:z>=60);}
static void sDeploy(SGame *g,uint8_t p,uint16_t *seed){
    uint8_t bag[40],n=0;for(uint8_t rank=1;rank<=12;rank++)for(uint8_t i=0;i<RD(sArmy+rank-1);i++)bag[n++]=rank;
    for(uint8_t i=39;i;i--){uint8_t j=sRandom(seed)%(i+1),v=bag[i];bag[i]=bag[j];bag[j]=v;}
    uint8_t back=(p?0:30)+sRandom(seed)%10,flag=0;while(bag[flag]!=12)flag++;uint8_t old=bag[back];bag[back]=12;bag[flag]=old;
    for(uint8_t i=0;i<40;i++)g->board[(p?0:60)+i]=bag[i]|(p<<4);
}
static void sInit(SGame *g,uint16_t *seed){memset(g,0,sizeof(*g));memset(g->from,255,2);memset(g->to,255,2);memset(g->battle,255,6);g->winner=255;g->phase=1;sDeploy(g,0,seed);sDeploy(g,1,seed);}
static uint8_t sSwap(SGame *g,uint8_t p,uint8_t a,uint8_t b){if(g->phase!=1 || p>1 || (g->ready&(1<<p)) || !sHome(p,a) || !sHome(p,b))return 0;uint8_t v=g->board[a];g->board[a]=g->board[b];g->board[b]=v;return 1;}
static uint8_t sHasMove(const SGame *g,uint8_t p);
static uint8_t sReady(SGame *g,uint8_t p){if(g->phase!=1 || p>1 || (g->ready&(1<<p)))return 0;g->ready|=1<<p;if(g->ready==3){g->phase=2;g->turn=0;if(!sHasMove(g,0)){g->winner=1;g->phase=3;}}return 1;}
static uint8_t sLegal(const SGame *g,uint8_t p,uint8_t a,uint8_t b){
    if(g->phase!=2 || p>1 || a>=100 || b>=100 || a==b || sLake(b))return 0;uint8_t v=g->board[a],rank=v&15,w=g->board[b];
    if(!v || sOwner(v)!=p || rank==11 || rank==12 || rank==15 || (w && sOwner(w)==p))return 0;
    if(g->from[p]==b && g->to[p]==a && g->repeat[p]>=3)return 0;
    int8_t ar=a/10,ac=a%10,br=b/10,bc=b%10,step;
    if(ar==br)step=bc>ac?1:-1;else if(ac==bc)step=br>ar?10:-10;else return 0;
    if(rank!=2 && (int16_t)a+step!=b)return 0;
    for(int16_t z=(int16_t)a+step;z!=b;z+=step)if(sLake(z) || g->board[z])return 0;return 1;
}
static uint8_t sHasMove(const SGame *g,uint8_t p){for(uint8_t a=0;a<100;a++)if(g->board[a] && sOwner(g->board[a])==p)for(uint8_t b=0;b<100;b++)if(sLegal(g,p,a,b))return 1;return 0;}
/* 0 attacker loses, 1 attacker wins, 2 both removed. */
static uint8_t sFight(uint8_t a,uint8_t d){if(d==12)return 1;if(d==11)return a==3?1:0;if(a==1 && d==10)return 1;return a==d?2:a>d?1:0;}
static uint8_t sMove(SGame *g,uint8_t a,uint8_t b){
    uint8_t p=g->turn;if(!sLegal(g,p,a,b))return 0;uint8_t v=g->board[a],w=g->board[b],rank=v&15;
    g->repeat[p]=(g->from[p]==b && g->to[p]==a)?g->repeat[p]+1:1;g->from[p]=a;g->to[p]=b;g->board[a]=0;v|=64;
    if(rank==2 && (a/10==b/10?(a>b?a-b:b-a):(a>b?a-b:b-a)/10)>1)v|=32;
    if(w){uint8_t result=sFight(rank,w&15);g->battle[0]=a;g->battle[1]=b;g->battle[2]=rank;g->battle[3]=w&15;g->battle[4]=result;g->battle[5]=p;
        g->board[b]=result==1?v|32:result==0?w|32:0;g->quiet[0]=g->quiet[1]=0;if((w&15)==12){g->winner=p;g->phase=3;}
    }else{g->board[b]=v;sInc(g->quiet);}
    sInc(g->moves);
    if(g->phase==2){g->turn^=1;if(!sHasMove(g,g->turn)){g->winner=p;g->phase=3;}else if(sWord(g->quiet)>=200){g->winner=2;g->phase=3;}}
    return 1;
}
static uint8_t sView(uint8_t v,uint8_t viewer,uint8_t finished){return !v || finished || sOwner(v)==viewer || (v&32)?v:(v&112)|15;}
/* No opponent hidden rank is inspected when scoring candidates. */
static uint8_t sBot(const SGame *g,uint8_t level,uint16_t *seed,uint8_t *args){
    int16_t best=-32767;uint8_t found=0,p=g->turn;
    for(uint8_t a=0;a<100;a++)if(g->board[a] && sOwner(g->board[a])==p)for(uint8_t b=0;b<100;b++)if(sLegal(g,p,a,b)){
        uint8_t rank=g->board[a]&15,target=sView(g->board[b],p,0),enemy=target&15;int16_t score=sRandom(seed)&31;
        if(level){score=(p?(int8_t)(b/10)-(a/10):(int8_t)(a/10)-(b/10))*7+(sRandom(seed)&7);if(b==g->from[p])score-=12;
            if(target){if(enemy==15)score+=target&64?40+rank*3:50-rank*3+(rank==3?25:0);else{uint8_t result=sFight(rank,enemy);score+=enemy==12?30000:result==1?120+enemy*12:result==2?40+enemy*4:-200-rank*8;}}
            if(level==2)for(uint8_t z=0;z<100;z++)if(g->board[z] && sOwner(g->board[z])!=p && ((z/10==b/10 && (z+1==b || b+1==z)) || (z%10==b%10 && (z+10==b || b+10==z)))){uint8_t e=sView(g->board[z],p,0)&15;if(e!=15 && e<11 && sFight(e,rank)==1)score-=50+rank*5;}
        }
        if(!found || score>best){best=score;args[0]=a;args[1]=b;args[2]=0;found=1;}
    }return found;
}
#endif
