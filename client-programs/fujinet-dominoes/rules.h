#ifndef D_RULES_H
#define D_RULES_H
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
typedef struct {uint8_t counts[4],hand[4][28],bag[28],bagCount,chain[28],length,turn,mask,passes,winner,starter,award,opening;} DGame;
static uint8_t dMask(uint8_t n){return n==2?5:15;}
static uint8_t dA(uint8_t t){uint8_t a=0;t&=31;while(t>=7-a){t-=7-a;a++;}return a;}
static uint8_t dB(uint8_t t){uint8_t a=dA(t);return a+(t&31)-(a*7-a*(a-1)/2);}
static uint8_t dLeft(uint8_t t){return t&32?dB(t):dA(t);}
static uint8_t dRight(uint8_t t){return t&32?dA(t):dB(t);}
static uint8_t dEnds(const DGame *g,uint8_t side){return side?dRight(g->chain[g->length-1]):dLeft(g->chain[0]);}
static uint16_t dRandom(uint16_t *seed){*seed=(uint16_t)(*seed*109U+89U);return *seed;}
static void dInit(DGame *g,uint8_t n,uint16_t *seed){
    memset(g,0,sizeof(*g));memset(g->hand,255,112);memset(g->chain,255,28);g->mask=dMask(n);g->winner=255;
    for(uint8_t i=0;i<28;i++)g->bag[i]=i;
    for(uint8_t i=27;i;i--){uint8_t j=dRandom(seed)%(i+1),t=g->bag[i];g->bag[i]=g->bag[j];g->bag[j]=t;}
    g->bagCount=28;int16_t best=-1;
    for(uint8_t p=0;p<4;p++)if(g->mask&(1<<p))for(uint8_t i=0;i<(n==2?7:6);i++){
        uint8_t t=g->bag[--g->bagCount];g->hand[p][g->counts[p]++]=t;int16_t value=dA(t)==dB(t)?100+dA(t):dA(t)+dB(t);
        if(value>best){best=value;g->starter=p;g->opening=t;}
    }g->turn=g->starter;
}
static uint8_t dLegal(const DGame *g,uint8_t p,uint8_t tile,uint8_t side){
    if(tile>27 || side>1 || p!=g->turn || g->winner!=255)return 0;
    uint8_t found=0;for(uint8_t i=0;i<g->counts[p];i++)if(g->hand[p][i]==tile)found=1;
    if(!found)return 0;if(!g->length)return tile==g->opening;
    uint8_t end=dEnds(g,side);return dA(tile)==end || dB(tile)==end;
}
static uint8_t dHasMove(const DGame *g){for(uint8_t i=0;i<g->counts[g->turn];i++)if(dLegal(g,g->turn,g->hand[g->turn][i],0) || dLegal(g,g->turn,g->hand[g->turn][i],1))return 1;return 0;}
static void dNext(DGame *g){do{g->turn=(g->turn+1)%4;}while(!(g->mask&(1<<g->turn)));}
static uint8_t dPips(const DGame *g,uint8_t p){uint8_t n=0;for(uint8_t i=0;i<g->counts[p];i++){uint8_t t=g->hand[p][i];if(t<28)n+=dA(t)+dB(t);}return n;}
static void dFinish(DGame *g,uint8_t out){
    uint8_t minimum=255,total=0,winners=0;
    for(uint8_t p=0;p<4;p++)if(g->mask&(1<<p)){uint8_t n=dPips(g,p);total+=n;if(n<minimum){minimum=n;winners=0;}if(n==minimum)winners|=1<<p;}
    g->winner=out<4?1<<out:(winners&(winners-1))?0:winners;g->award=g->winner?total-2*(out<4?0:minimum):0;
}
static uint8_t dPlay(DGame *g,uint8_t tile,uint8_t side){
    uint8_t p=g->turn;if(!dLegal(g,p,tile,side))return 0;uint8_t encoded=tile;
    if(g->length){uint8_t end=dEnds(g,side);if(side?(dA(tile)!=end):(dB(tile)!=end))encoded|=32;}
    if(!side){memmove(g->chain+1,g->chain,g->length);g->chain[0]=encoded;}else g->chain[g->length]=encoded;g->length++;
    uint8_t i=0;while(g->hand[p][i]!=tile)i++;memmove(g->hand[p]+i,g->hand[p]+i+1,g->counts[p]-i-1);g->hand[p][--g->counts[p]]=255;g->passes=0;
    if(!g->counts[p])dFinish(g,p);else dNext(g);return 1;
}
static uint8_t dDraw(DGame *g){if(g->winner!=255 || !g->bagCount || dHasMove(g))return 0;uint8_t p=g->turn;g->hand[p][g->counts[p]++]=g->bag[--g->bagCount];return 1;}
static uint8_t dPass(DGame *g){if(g->winner!=255 || g->bagCount || dHasMove(g))return 0;g->passes++;if(g->passes>=(g->mask==5?2:4))dFinish(g,255);else dNext(g);return 1;}
/* Bots consult only their own tiles and the public chain. */
static uint8_t dBot(const DGame *g,uint8_t level,uint8_t *args){
    int16_t best=-32767;uint8_t op=0,p=g->turn;
    for(uint8_t i=0;i<g->counts[p];i++)for(uint8_t side=0;side<2;side++){
        uint8_t t=g->hand[p][i];if(!dLegal(g,p,t,side))continue;uint8_t a=dA(t),b=dB(t),end=!g->length?a:(a==dEnds(g,side)?b:a);int16_t score=(a+b)*(level==2?12:16)+(a==b?(level==2?12:6):0);
        for(uint8_t j=0;j<g->counts[p];j++)if(i!=j){uint8_t u=g->hand[p][j];if(dA(u)==end || dB(u)==end)score+=level==2?8:2;}
        if(!op || score>best){best=score;op=2;args[0]=t;args[1]=side;args[2]=0;}if(!level)return 2;
    }return op?op:g->bagCount?3:8;
}
#endif
