#ifndef P_RULES_H
#define P_RULES_H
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
enum {P_BID=1,P_PLAY=2,P_ROUND=4,P_WON=5};
typedef struct {uint8_t hand[4][13],counts[4],bids[4],tricks[4],deck[52],trick[4],owners[4],trickN,last[4],lastOwners[4],lastWinner,history[52],histOwners[52],histN,voids[4],score[2][2],delta[2][2],bags[2],phase,dealer,turn,leader,broken,trickNo,winner,round[2];} PGame;
static uint8_t pRank(uint8_t c){return c%13?c%13+1:14;}
static uint16_t pWord(const uint8_t *v){return v[0]|((uint16_t)v[1]<<8);}
static int16_t pSigned(const uint8_t *v){return (int16_t)pWord(v);}
static void pPut(uint8_t *v,int16_t n){v[0]=n;v[1]=(uint16_t)n>>8;}
static uint16_t pRandom(uint16_t *seed){*seed=(uint16_t)(*seed*109U+89U);return *seed;}
static void pDeal(PGame *g,uint16_t *seed){
    if(!++g->round[0])g->round[1]++;memset(g->counts,13,4);memset(g->bids,255,4);memset(g->tricks,0,4);memset(g->trick,255,4);memset(g->owners,255,4);memset(g->last,255,4);memset(g->lastOwners,255,4);memset(g->history,255,52);memset(g->histOwners,255,52);memset(g->voids,0,4);memset(g->delta,0,4);g->trickN=g->histN=g->broken=g->trickNo=0;g->lastWinner=g->winner=255;g->phase=P_BID;g->turn=g->leader=(g->dealer+1)%4;
    for(uint8_t i=0;i<52;i++)g->deck[i]=i;for(uint8_t i=51;i;i--){uint8_t j=pRandom(seed)%(i+1),v=g->deck[i];g->deck[i]=g->deck[j];g->deck[j]=v;}
    for(uint8_t p=0;p<4;p++){for(uint8_t i=0;i<13;i++)g->hand[p][i]=g->deck[i*4+((p+4-g->leader)%4)];for(uint8_t i=0;i<13;i++)for(uint8_t j=i+1;j<13;j++)if(g->hand[p][j]<g->hand[p][i]){uint8_t v=g->hand[p][i];g->hand[p][i]=g->hand[p][j];g->hand[p][j]=v;}}
}
static void pInit(PGame *g,uint16_t *seed){memset(g,0,sizeof(*g));pDeal(g,seed);}
static uint8_t pBid(PGame *g,uint8_t p,uint8_t bid){if(g->phase!=P_BID || p!=g->turn || bid>13 || g->bids[p]!=255)return 0;g->bids[p]=bid;g->turn=(p+1)%4;uint8_t all=1;for(uint8_t q=0;q<4;q++)if(g->bids[q]==255)all=0;if(all){g->phase=P_PLAY;g->turn=g->leader;}return 1;}
static uint8_t pLegal(const PGame *g,uint8_t p,uint8_t card){
    if(g->phase!=P_PLAY || p!=g->turn || p>3 || card>51)return 0;uint8_t owned=0;for(uint8_t i=0;i<g->counts[p];i++)if(g->hand[p][i]==card)owned=1;if(!owned)return 0;
    uint8_t suit=card/13;if(g->trickN){uint8_t lead=g->trick[0]/13;if(suit==lead)return 1;for(uint8_t i=0;i<g->counts[p];i++)if(g->hand[p][i]/13==lead)return 0;return 1;}
    if(suit!=3 || g->broken)return 1;for(uint8_t i=0;i<g->counts[p];i++)if(g->hand[p][i]/13!=3)return 0;return 1;
}
static uint8_t pBeats(uint8_t card,uint8_t best,uint8_t lead){uint8_t s=card/13,t=best/13;if(s==t)return pRank(card)>pRank(best);return s==3 || (t!=3 && s==lead);}
static uint8_t pTrickWinner(const uint8_t *cards,uint8_t n){uint8_t best=0;for(uint8_t i=1;i<n;i++)if(pBeats(cards[i],cards[best],cards[0]/13))best=i;return best;}
static void pScore(PGame *g){
    for(uint8_t team=0;team<2;team++){uint8_t bid=0,taken=0,nilBags=0;int16_t nil=0;
        for(uint8_t p=team;p<4;p+=2)if(g->bids[p]){bid+=g->bids[p];taken+=g->tricks[p];}else{nil+=g->tricks[p]?-100:100;nilBags+=g->tricks[p];}
        uint8_t extras=(taken>=bid?taken-bid:0)+nilBags;int16_t delta=(taken>=bid?(int16_t)bid*10:-(int16_t)bid*10)+extras+nil;uint8_t bags=g->bags[team]+extras;delta-=(bags/10)*100;g->bags[team]=bags%10;pPut(g->delta[team],delta);int32_t score=(int32_t)pSigned(g->score[team])+delta;if(score>30000)score=30000;if(score< -30000)score=-30000;pPut(g->score[team],score);
    }
    int16_t a=pSigned(g->score[0]),b=pSigned(g->score[1]);g->turn=255;g->phase=P_ROUND;if((a>=500 || b>=500) && a!=b){g->phase=P_WON;g->winner=a>b?0:1;}
}
static uint8_t pPlay(PGame *g,uint8_t p,uint8_t card){
    if(!pLegal(g,p,card))return 0;uint8_t i=0;while(g->hand[p][i]!=card)i++;memmove(g->hand[p]+i,g->hand[p]+i+1,g->counts[p]-i-1);g->hand[p][--g->counts[p]]=255;
    if(g->trickN && card/13!=g->trick[0]/13)g->voids[p]|=1<<(g->trick[0]/13);if(card/13==3)g->broken=1;
    g->trick[g->trickN]=card;g->owners[g->trickN++]=p;g->history[g->histN]=card;g->histOwners[g->histN++]=p;
    if(g->trickN==4){uint8_t winner=g->owners[pTrickWinner(g->trick,4)];g->tricks[winner]++;memcpy(g->last,g->trick,4);memcpy(g->lastOwners,g->owners,4);g->lastWinner=winner;g->leader=g->turn=winner;g->trickNo++;g->trickN=0;memset(g->trick,255,4);memset(g->owners,255,4);if(g->trickNo==13)pScore(g);}else g->turn=(p+1)%4;return 1;
}
static uint8_t pNext(PGame *g,uint16_t *seed){if(g->phase!=P_ROUND)return 0;g->dealer=(g->dealer+1)%4;pDeal(g,seed);return 1;}
/* Bids and card choices use only own cards, public bids and trick history. */
static uint8_t pBotBid(const PGame *g,uint8_t p,uint8_t level){uint8_t lengths[4]={0},spades=0,maxSpade=0;int16_t points=0;for(uint8_t i=0;i<g->counts[p];i++)lengths[g->hand[p][i]/13]++;
    for(uint8_t i=0;i<g->counts[p];i++){uint8_t c=g->hand[p][i],r=pRank(c),s=c/13;if(r==14)points+=4;else if(r==13)points+=lengths[s]>=2?3:1;else if(r==12 && lengths[s]>=3)points++;if(s==3){spades++;if(r>maxSpade)maxSpade=r;if(r>=11 && r<14)points+=2;}}
    if(level && spades>=4)points+=(spades-3)*2;if(level==2 && spades>=2)for(uint8_t s=0;s<3;s++)if(!lengths[s])points+=2;
    if(level && points<=3 && spades<=2 && maxSpade<=10)return 0;uint8_t bid=(points+2)/4;if(!bid)bid=1;return bid>13?13:bid;
}
static uint8_t pBotPlay(const PGame *g,uint8_t level){uint8_t p=g->turn,partner=(p+2)%4,best=255,winning=g->trickN?g->owners[pTrickWinner(g->trick,g->trickN)]:255;int16_t highest=-32767;uint8_t need=0,taken=0;for(uint8_t q=p%2;q<4;q+=2)if(g->bids[q]){need+=g->bids[q];taken+=g->tricks[q];}
    for(uint8_t i=0;i<g->counts[p];i++){uint8_t c=g->hand[p][i];if(!pLegal(g,p,c))continue;if(!level)return c;uint8_t r=pRank(c),strength=r+(c/13==3?20:0),wins=!g->trickN || pBeats(c,g->trick[pTrickWinner(g->trick,g->trickN)],g->trick[0]/13);int16_t score;
        if(!g->bids[p] && !g->tricks[p])score=wins?-300-strength:300+strength;
        else if(!g->bids[partner] && !g->tricks[partner])score=wins?200+strength:-strength;
        else if(taken>=need)score=wins?-strength:200+strength;
        else if(winning==partner)score=wins?-strength:300-strength;
        else if(!g->trickN)score=r*4-(c/13==3?20:0);
        else score=wins?200-strength:-strength;
        if(level==2 && !g->trickN && c/13!=3)for(uint8_t q=0;q<4;q++)if((q%2)!=(p%2) && (g->voids[q]&(1<<(c/13))))score-=30;
        if(best==255 || score>highest){best=c;highest=score;}
    }return best;
}
#endif
