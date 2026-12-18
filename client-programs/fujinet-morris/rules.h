#ifndef M_RULES_H
#define M_RULES_H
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
enum {M_PLAY=1,M_WON=2,M_NONE=255,M_PLACE=2,M_MOVE=3,M_TAKE=4};
/* Ring order: NW,N,NE,E,SE,S,SW,W. Outer, middle, inner. */
static const uint8_t mMills[48] ROM={0,1,2,2,3,4,4,5,6,6,7,0,8,9,10,10,11,12,12,13,14,14,15,8,16,17,18,18,19,20,20,21,22,22,23,16,1,9,17,3,11,19,5,13,21,7,15,23};
typedef struct {uint8_t board[24],reserve[2],turn,phase,winner,capture,quiet,moves[2],from,to,taken;} MGame;
typedef struct {uint8_t keys[101][7],n;} MHistory;
static uint16_t mRandom(uint16_t *s){*s=(uint16_t)(*s*109U+89U);return *s;}
static void mInit(MGame *g){memset(g,0,sizeof(*g));g->reserve[0]=g->reserve[1]=9;g->phase=1;g->winner=g->from=g->to=g->taken=255;}
static uint8_t mCount(const MGame *g,uint8_t p){uint8_t n=0;for(uint8_t z=0;z<24;z++)n+=g->board[z]==p+1;return n;}
static uint8_t mAdjacent(uint8_t a,uint8_t b){if(a>=24 || b>=24 || a==b)return 0;uint8_t x=a%8,y=b%8;return a/8==b/8?((x+1)%8==y || (y+1)%8==x):x==y && (x&1) && (a+8==b || b+8==a);}
static uint8_t mMill(const MGame *g,uint8_t z){uint8_t v=z<24?g->board[z]:0;if(!v)return 0;for(uint8_t i=0;i<48;i+=3){uint8_t a=RD(mMills+i),b=RD(mMills+i+1),c=RD(mMills+i+2);if((z==a || z==b || z==c) && g->board[a]==v && g->board[b]==v && g->board[c]==v)return 1;}return 0;}
static uint8_t mFlying(const MGame *g,uint8_t p){return !g->reserve[0] && !g->reserve[1] && mCount(g,p)==3;}
static uint8_t mCanTake(const MGame *g,uint8_t z){if(z>=24 || g->board[z]!=2-g->turn)return 0;if(!mMill(g,z))return 1;for(uint8_t i=0;i<24;i++)if(g->board[i]==2-g->turn && !mMill(g,i))return 0;return 1;}
static uint8_t mLegal(const MGame *g,uint8_t op,uint8_t a,uint8_t b){
    if(g->phase!=1)return 0;
    if(g->capture)return op==M_TAKE && mCanTake(g,a);
    if(op==M_PLACE)return a<24 && g->reserve[g->turn] && !g->board[a];
    return op==M_MOVE && !g->reserve[0] && !g->reserve[1] && a<24 && b<24 && g->board[a]==g->turn+1 && !g->board[b] && (mFlying(g,g->turn) || mAdjacent(a,b));
}
static uint8_t mHasMove(const MGame *g,uint8_t p){if(g->reserve[p])return 1;for(uint8_t a=0;a<24;a++)if(g->board[a]==p+1)for(uint8_t b=0;b<24;b++)if(!g->board[b] && (mFlying(g,p) || mAdjacent(a,b)))return 1;return 0;}
static void mEnd(MGame *g){uint8_t p=g->turn;g->turn^=1;if(!++g->moves[0])g->moves[1]++;if(!g->reserve[0] && !g->reserve[1] && (mCount(g,g->turn)<3 || !mHasMove(g,g->turn))){g->phase=2;g->winner=p;}else if(g->quiet>=100){g->phase=2;g->winner=2;}}
static uint8_t mDo(MGame *g,uint8_t op,uint8_t a,uint8_t b){
    if(!mLegal(g,op,a,b))return 0;
    if(op==M_TAKE){g->board[a]=0;g->taken=a;g->capture=0;g->quiet=0;mEnd(g);return 1;}
    if(op==M_PLACE){g->reserve[g->turn]--;g->quiet=0;g->from=255;}else{g->board[a]=0;g->quiet++;g->from=a;a=b;}
    g->board[a]=g->turn+1;g->to=a;g->taken=255;
    if(mMill(g,a) && mCount(g,g->turn^1))g->capture=1;else mEnd(g);return 1;
}
/* Exact repetition, bounded by the 100 quiet-ply draw. Reset after capture or placement. */
static void mRecord(MGame *g,MHistory *h){
    if(g->capture || g->phase!=1)return;
    uint8_t key[7]={0},n=0;for(uint8_t z=0;z<24;z++)key[z/4]|=g->board[z]<<((z%4)*2);key[6]=g->turn;
    if(!g->quiet)h->n=0;
    for(uint8_t i=0;i<h->n;i++)if(!memcmp(key,h->keys[i],7))n++;
    if(n>=2){g->phase=2;g->winner=2;}if(h->n<101)memcpy(h->keys[h->n++],key,7);
}
/* Open mill opportunities count only empty endpoints; no hidden information. */
static uint8_t mThreats(const MGame *g,uint8_t p){uint8_t n=0;for(uint8_t i=0;i<48;i+=3){uint8_t own=0,empty=0;for(uint8_t j=0;j<3;j++){uint8_t v=g->board[RD(mMills+i+j)];own+=v==p+1;empty+=!v;}n+=own==2 && empty==1;}return n;}
static int16_t mEval(const MGame *g,uint8_t p,uint8_t level){
    int16_t s=((int8_t)mCount(g,p)-(int8_t)mCount(g,p^1))*150;
    s+=(int16_t)mThreats(g,p)*24-(int16_t)mThreats(g,p^1)*30;
    if(level==2){for(uint8_t z=0;z<24;z++)if(g->board[z]){int8_t v=0;for(uint8_t b=0;b<24;b++)if(!g->board[b] && mAdjacent(z,b))v++;s+=g->board[z]==p+1?v*3:-v*3;}}
    return s;
}
static uint8_t mBot(const MGame *g,uint8_t level,uint16_t *seed,uint8_t *args){
    int16_t best=-32767;uint8_t found=0,p=g->turn,op=g->capture?M_TAKE:g->reserve[p]?M_PLACE:M_MOVE;
    for(uint8_t a=0;a<24;a++)for(uint8_t b=0;b<(op==M_MOVE?24:1);b++)if(mLegal(g,op,a,b)){
        uint16_t r=mRandom(seed);int16_t s=r&63;
        if(level){MGame copy=*g;mDo(&copy,op,a,b);s=mEval(&copy,p,level)+(r&7);if(copy.capture)s+=180;if(copy.phase==2)s+=copy.winner==p?20000:copy.winner==2?0:-20000;
            if(level==2 && copy.capture){int16_t cap=-30000;for(uint8_t z=0;z<24;z++)if(mCanTake(&copy,z)){MGame after=copy;mDo(&after,M_TAKE,z,0);int16_t v=mEval(&after,p,level);if(after.phase==2 && after.winner==p)v+=20000;if(v>cap)cap=v;}s=cap+180+(r&7);}
        }
        if(!found || s>best){best=s;args[0]=op;args[1]=a;args[2]=b;found=1;}
    }return found;
}
#endif
