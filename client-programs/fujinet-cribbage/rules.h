#ifndef C_RULES_H
#define C_RULES_H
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
enum {C_DISCARD=1,C_PEG=2,C_SHOW=3,C_ROUND=4,C_WON=5};
typedef struct {uint8_t hand[2][6],keep[2][4],crib[4],deck[52],discard[2],played[2],seq[8],seqN,total,passed,last,history[8],owners[8],histN,score[2],rear[2],phase,dealer,turn,cut,winner,round[2],stage,event[4],shown[3];} CGame;
static uint8_t cRank(uint8_t c){return c%13+1;}
static uint8_t cValue(uint8_t c){uint8_t n=cRank(c);return n>10?10:n;}
static uint16_t cWord(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static uint16_t cRandom(uint16_t *seed){*seed=(uint16_t)(*seed*109U+89U);return *seed;}
static uint8_t cBits(uint8_t n){uint8_t s=0;while(n){s+=n&1;n>>=1;}return s;}
/* Components: fifteens, pairs, longest runs with multiplicity, flush, nobs. */
static uint8_t cCount(const uint8_t *h,uint8_t cut,uint8_t crib,uint8_t *parts){
    uint8_t a[5],r[5],best=0,runs=0;memcpy(a,h,4);a[4]=cut;memset(parts,0,5);for(uint8_t i=0;i<5;i++)r[i]=cRank(a[i]);
    for(uint8_t mask=1;mask<32;mask++){uint8_t sum=0,n=0,min=14,max=0,unique=1;uint16_t ranks=0;
        for(uint8_t i=0;i<5;i++)if(mask&(1<<i)){sum+=cValue(a[i]);n++;if(r[i]<min)min=r[i];if(r[i]>max)max=r[i];if(ranks&(1<<r[i]))unique=0;ranks|=1<<r[i];}
        if(sum==15)parts[0]+=2;if(n>=3 && unique && max-min==n-1){if(n>best){best=n;runs=0;}if(n==best)runs++;}
    }
    for(uint8_t i=0;i<5;i++)for(uint8_t j=i+1;j<5;j++)if(r[i]==r[j])parts[1]+=2;
    parts[2]=best*runs;uint8_t flush=1;for(uint8_t i=1;i<4;i++)if(h[i]/13!=h[0]/13)flush=0;
    if(flush){if(cut/13==h[0]/13)parts[3]=5;else if(!crib)parts[3]=4;}
    for(uint8_t i=0;i<4;i++)if(cRank(h[i])==11 && h[i]/13==cut/13)parts[4]++;
    uint8_t score=0;for(uint8_t i=0;i<5;i++)score+=parts[i];return score;
}
static void cPegPoints(const uint8_t *seq,uint8_t n,uint8_t total,uint8_t *parts){
    memset(parts,0,3);if(total==15 || total==31)parts[0]=2;uint8_t same=1;while(same<n && cRank(seq[n-1-same])==cRank(seq[n-1]))same++;parts[1]=same*(same-1);
    for(uint8_t length=n;length>=3;length--){uint16_t seen=0;uint8_t min=14,max=0,unique=1;
        for(uint8_t i=n-length;i<n;i++){uint8_t r=cRank(seq[i]);if(seen&(1<<r))unique=0;seen|=1<<r;if(r<min)min=r;if(r>max)max=r;}
        if(unique && max-min==length-1){parts[2]=length;break;}
    }
}
static void cAward(CGame *g,uint8_t p,uint8_t points,uint8_t kind,uint8_t detail){if(!points || g->phase==C_WON)return;g->rear[p]=g->score[p];uint16_t n=g->score[p]+points;g->score[p]=n>=121?121:n;g->event[0]=p;g->event[1]=kind;g->event[2]=points;g->event[3]=detail;if(n>=121){g->winner=p;g->phase=C_WON;}}
static void cSort(uint8_t *h,uint8_t n){for(uint8_t i=0;i<n;i++)for(uint8_t j=i+1;j<n;j++)if(h[j]<h[i]){uint8_t v=h[i];h[i]=h[j];h[j]=v;}}
static void cDeal(CGame *g,uint16_t *seed){
    if(++g->round[0]==0)g->round[1]++;memset(g->discard,0,2);memset(g->played,0,2);memset(g->keep,255,8);memset(g->crib,255,4);memset(g->seq,255,8);memset(g->history,255,8);memset(g->owners,255,8);memset(g->shown,0,3);
    g->seqN=g->total=g->passed=g->histN=g->stage=0;g->last=g->turn=g->cut=g->winner=255;g->phase=C_DISCARD;
    for(uint8_t i=0;i<52;i++)g->deck[i]=i;for(uint8_t i=51;i;i--){uint8_t j=cRandom(seed)%(i+1),c=g->deck[i];g->deck[i]=g->deck[j];g->deck[j]=c;}
    for(uint8_t i=0;i<6;i++)for(uint8_t k=0;k<2;k++)g->hand[(g->dealer^1)^k][i]=g->deck[i*2+k];cSort(g->hand[0],6);cSort(g->hand[1],6);
}
static void cInit(CGame *g,uint16_t *seed){memset(g,0,sizeof(*g));g->dealer=0;cDeal(g,seed);}
static uint8_t cDiscard(CGame *g,uint8_t p,uint8_t a,uint8_t b){
    if(g->phase!=C_DISCARD || p>1 || g->discard[p] || a>=6 || b>=6 || a==b)return 0;g->discard[p]=(1<<a)|(1<<b);uint8_t n=0,k=0;
    for(uint8_t i=0;i<6;i++)if(g->discard[p]&(1<<i))g->crib[p*2+n++]=g->hand[p][i];else g->keep[p][k++]=g->hand[p][i];
    if(g->discard[0] && g->discard[1]){g->cut=g->deck[12];g->phase=C_PEG;g->turn=g->dealer^1;if(cRank(g->cut)==11)cAward(g,g->dealer,2,1,0);}return 1;
}
static uint8_t cRemain(const CGame *g,uint8_t p){return g->played[p]!=15;}
static uint8_t cLegal(const CGame *g,uint8_t p,uint8_t i){return g->phase==C_PEG && p==g->turn && i<4 && !(g->played[p]&(1<<i)) && g->keep[p][i]<52 && g->total+cValue(g->keep[p][i])<=31;}
static uint8_t cCanPlay(const CGame *g,uint8_t p){for(uint8_t i=0;i<4;i++)if(!(g->played[p]&(1<<i)) && g->keep[p][i]<52 && g->total+cValue(g->keep[p][i])<=31)return 1;return 0;}
static void cShow(CGame *g){g->phase=C_SHOW;g->stage=0;g->turn=255;uint8_t parts[5];g->shown[0]=cCount(g->keep[g->dealer^1],g->cut,0,parts);g->shown[1]=cCount(g->keep[g->dealer],g->cut,0,parts);g->shown[2]=cCount(g->crib,g->cut,1,parts);}
static void cReset(CGame *g,uint8_t lead){g->total=g->seqN=g->passed=0;g->last=255;memset(g->seq,255,8);if(!cRemain(g,0) && !cRemain(g,1))cShow(g);else g->turn=cRemain(g,lead)?lead:lead^1;}
static void cClose(CGame *g){uint8_t last=g->last;if(last<2)cAward(g,last,1,3,0);if(g->phase!=C_WON)cReset(g,last<2?last^1:g->dealer^1);}
static uint8_t cPlay(CGame *g,uint8_t p,uint8_t index){
    if(!cLegal(g,p,index))return 0;uint8_t card=g->keep[p][index],parts[3];g->played[p]|=1<<index;g->seq[g->seqN++]=card;g->total+=cValue(card);g->history[g->histN]=card;g->owners[g->histN++]=p;g->last=p;
    cPegPoints(g->seq,g->seqN,g->total,parts);cAward(g,p,parts[0]+parts[1]+parts[2],2,g->total);if(g->phase==C_WON)return 1;
    if(g->total==31)cReset(g,p^1);
    else if(!cRemain(g,0) && !cRemain(g,1)){cAward(g,p,1,5,0);if(g->phase!=C_WON)cShow(g);}
    else if(!(g->passed&(1<<(p^1))) && cRemain(g,p^1))g->turn=p^1;
    else if(cRemain(g,p))g->turn=p;else cClose(g);return 1;
}
static uint8_t cGo(CGame *g,uint8_t p){if(g->phase!=C_PEG || g->turn!=p || cCanPlay(g,p))return 0;g->passed|=1<<p;if((g->passed&(1<<(p^1))) || !cRemain(g,p^1))cClose(g);else g->turn=p^1;return 1;}
static uint8_t cNext(CGame *g,uint16_t *seed){if(g->phase==C_SHOW){uint8_t stage=g->stage,p=stage==0?g->dealer^1:g->dealer;cAward(g,p,g->shown[stage],4,stage);if(g->phase!=C_WON){if(++g->stage==3)g->phase=C_ROUND;}return 1;}if(g->phase==C_ROUND){g->dealer^=1;cDeal(g,seed);return 1;}return 0;}
/* Discard expectation sees only the six own cards; crib adjustment is heuristic. */
static uint8_t cBotDiscard(const CGame *g,uint8_t p,uint8_t level,uint8_t *args){
    int16_t best=-32767;uint8_t found=0,parts[5];
    for(uint8_t a=0;a<6;a++)for(uint8_t b=a+1;b<6;b++){
        if(!level){args[0]=a;args[1]=b;return 1;}uint8_t kept[4],n=0;for(uint8_t i=0;i<6;i++)if(i!=a && i!=b)kept[n++]=g->hand[p][i];int16_t sum=0;uint8_t samples=0;
        for(uint8_t cut=0;cut<52;cut++){uint8_t own=0;for(uint8_t i=0;i<6;i++)if(g->hand[p][i]==cut)own=1;if(own || (level==1 && cut%4))continue;sum+=cCount(kept,cut,0,parts);samples++;}
        int16_t value=sum*8/samples;uint8_t x=g->hand[p][a],y=g->hand[p][b];int8_t crib=(cRank(x)==cRank(y)?6:0)+(cValue(x)==5?4:0)+(cValue(y)==5?4:0)+(x/13==y/13?1:0);value+=(p==g->dealer?crib:-crib);
        if(!found || value>best){found=1;best=value;args[0]=a;args[1]=b;}
    }return found;
}
/* The UI evaluates a few starters per frame rather than blocking input for
   an entire expectation search. Same candidate order and scoring as above. */
typedef struct {uint16_t sum;int16_t best;uint8_t active,p,a,b,cut,samples,bestA,bestB,level;} CThink;
static uint8_t cThinkStep(const CGame *g,uint8_t p,uint8_t level,CThink *w,uint8_t *args){
    if(!level)return cBotDiscard(g,p,0,args);
    if(!w->active){memset(w,0,sizeof(*w));w->active=1;w->p=p;w->b=1;w->level=level;w->best=-32767;}
    uint8_t budget=4;
    while(budget){
        if(w->cut<52){uint8_t cut=w->cut++,own=0;for(uint8_t i=0;i<6;i++)if(g->hand[p][i]==cut)own=1;if(own || (level==1 && cut%4))continue;
            uint8_t kept[4],n=0,parts[5];for(uint8_t i=0;i<6;i++)if(i!=w->a && i!=w->b)kept[n++]=g->hand[p][i];w->sum+=cCount(kept,cut,0,parts);w->samples++;budget--;
        }else{
            uint8_t x=g->hand[p][w->a],y=g->hand[p][w->b];int8_t crib=(cRank(x)==cRank(y)?6:0)+(cValue(x)==5?4:0)+(cValue(y)==5?4:0)+(x/13==y/13?1:0);int16_t value=w->sum*8/w->samples+(p==g->dealer?crib:-crib);
            if(value>w->best){w->best=value;w->bestA=w->a;w->bestB=w->b;}
            w->sum=w->samples=w->cut=0;if(++w->b==6){w->a++;w->b=w->a+1;}if(w->a==5){args[0]=w->bestA;args[1]=w->bestB;w->active=0;return 1;}
        }
    }return 0;
}
static uint8_t cBotPeg(const CGame *g,uint8_t level,uint8_t *args){
    int16_t best=-32767;uint8_t found=0,p=g->turn;for(uint8_t i=0;i<4;i++)if(cLegal(g,p,i)){if(!level){args[0]=i;return 3;}uint8_t seq[8],parts[3];memcpy(seq,g->seq,g->seqN);seq[g->seqN]=g->keep[p][i];uint8_t total=g->total+cValue(seq[g->seqN]);cPegPoints(seq,g->seqN+1,total,parts);int16_t value=(parts[0]+parts[1]+parts[2])*32-(total==5 || total==21?10:0);
        if(level==2){value-=total==10?6:0;for(uint8_t j=0;j<4;j++)if(i!=j && !(g->played[p]&(1<<j)) && cRank(g->keep[p][j])==cRank(g->keep[p][i]))value+=3;}
        if(!found || value>best){found=1;best=value;args[0]=i;}
    }return found?3:8;
}
#endif
