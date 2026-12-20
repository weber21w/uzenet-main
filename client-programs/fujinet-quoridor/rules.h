#ifndef Q_RULES_H
#define Q_RULES_H
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#define ROM PROGMEM
#define RD(p) pgm_read_byte(p)
#else
#define ROM
#define RD(p) (*(const uint8_t *)(p))
#endif
enum {Q_NONE=255,Q_MOVE=2,Q_WALL=3,Q_PASS=8};
typedef struct {uint8_t pawn[4],stock[4],h[8],v[8],mask,turn,winner;} QGame;
typedef struct {uint8_t queue[81],dist[81];} QWork;
static uint8_t qMask(uint8_t n){return n==2?5:15;}
static uint8_t qGoal(uint8_t cell,uint8_t p){return p==0?cell/9==0:p==1?cell%9==8:p==2?cell/9==8:cell%9==0;}
static uint8_t qNeighbor(uint8_t a,uint8_t d){return d==0?(a>=9?a-9:255):d==1?(a%9<8?a+1:255):d==2?(a<72?a+9:255):(a%9?a-1:255);}
static uint8_t qBlocked(const QGame *g,uint8_t a,uint8_t d){
    uint8_t b=qNeighbor(a,d);if(b==255)return 1;
    uint8_t r=a/9,c=a%9;
    if(d==0 || d==2){if(d==0)r--;uint8_t m=(c<8?(1<<c):0)|(c?(1<<(c-1)):0);return !!(g->h[r]&m);}
    if(d==3)c--;uint8_t m=1<<c;return !!((r<8?g->v[r]&m:0)|(r?g->v[r-1]&m:0));
}
static void qInit(QGame *g,uint8_t n,uint8_t starter){
    memset(g,0,sizeof(*g));g->mask=qMask(n);g->turn=starter;g->winner=255;
    const uint8_t start[4]={76,36,4,44};
    for(uint8_t p=0;p<4;p++){g->pawn[p]=g->mask&(1<<p)?start[p]:255;g->stock[p]=g->mask&(1<<p)?(n==2?10:5):0;}
}
static uint8_t qOccupied(const QGame *g,uint8_t cell){for(uint8_t p=0;p<4;p++)if((g->mask&(1<<p)) && g->pawn[p]==cell)return 1;return 0;}
static void qAdd(uint8_t *out,uint8_t *n,uint8_t z){for(uint8_t i=0;i<*n;i++)if(out[i]==z)return;out[(*n)++]=z;}
static uint8_t qMoves(const QGame *g,uint8_t p,uint8_t *out){
    uint8_t n=0;if(p>3 || !(g->mask&(1<<p)))return 0;uint8_t a=g->pawn[p];
    for(uint8_t d=0;d<4;d++)if(!qBlocked(g,a,d)){
        uint8_t b=qNeighbor(a,d);
        if(!qOccupied(g,b))qAdd(out,&n,b);
        else{
            uint8_t z=qNeighbor(b,d);
            if(!qBlocked(g,b,d) && !qOccupied(g,z))qAdd(out,&n,z);
            else for(uint8_t k=1;k<=3;k+=2){uint8_t side=(d+k)%4;
                if(!qBlocked(g,b,side)){z=qNeighbor(b,side);if(!qOccupied(g,z))qAdd(out,&n,z);}
            }
        }
    }return n;
}
/* Wall-path distances deliberately ignore temporary pawn occupancy. */
static uint8_t qDistance(const QGame *g,uint8_t start,uint8_t p,QWork *w){
    memset(w->dist,255,81);w->queue[0]=start;w->dist[start]=0;uint8_t head=0,tail=1;
    while(head<tail){uint8_t a=w->queue[head++];if(qGoal(a,p))return w->dist[a];
        for(uint8_t d=0;d<4;d++)if(!qBlocked(g,a,d)){uint8_t z=qNeighbor(a,d);if(w->dist[z]==255){w->dist[z]=w->dist[a]+1;w->queue[tail++]=z;}}
    }return 255;
}
static uint8_t qPaths(const QGame *g,QWork *w,uint8_t *dist){
    for(uint8_t p=0;p<4;p++)if(g->mask&(1<<p)){uint8_t n=qDistance(g,g->pawn[p],p,w);if(dist)dist[p]=n;if(n==255)return 0;}return 1;
}
static uint8_t qWallGeometry(const QGame *g,uint8_t o,uint8_t r,uint8_t c){
    if(o>1 || r>7 || c>7)return 0;uint8_t bit=1<<c;
    if(o==0){uint8_t m=bit|(c?bit>>1:0)|(c<7?bit<<1:0);return !(g->h[r]&m) && !(g->v[r]&bit);}
    return !(g->v[r]&bit) && !(r && (g->v[r-1]&bit)) && !(r<7 && (g->v[r+1]&bit)) && !(g->h[r]&bit);
}
static uint8_t qWallLegal(QGame *g,uint8_t p,uint8_t o,uint8_t r,uint8_t c,QWork *w,uint8_t *dist){
    if(p>3 || !(g->mask&(1<<p)) || !g->stock[p] || !qWallGeometry(g,o,r,c))return 0;
    uint8_t *row=o?g->v+r:g->h+r,bit=1<<c;*row|=bit;uint8_t ok=qPaths(g,w,dist);*row&=~bit;return ok;
}
static void qNext(QGame *g){do{g->turn=(g->turn+1)%4;}while(!(g->mask&(1<<g->turn)));}
static uint8_t qMove(QGame *g,uint8_t dst){
    if(g->winner!=255)return 0;uint8_t moves[12],n=qMoves(g,g->turn,moves);
    for(uint8_t i=0;i<n;i++)if(moves[i]==dst){g->pawn[g->turn]=dst;if(qGoal(dst,g->turn))g->winner=g->turn;else qNext(g);return 1;}return 0;
}
static uint8_t qWall(QGame *g,uint8_t o,uint8_t r,uint8_t c,QWork *w){
    if(g->winner!=255 || !qWallLegal(g,g->turn,o,r,c,w,0))return 0;(o?g->v:g->h)[r]|=1<<c;g->stock[g->turn]--;qNext(g);return 1;
}
static uint8_t qHasAction(QGame *g,QWork *w){
    uint8_t moves[12];if(qMoves(g,g->turn,moves))return 1;
    for(uint8_t o=0;o<2;o++)for(uint8_t r=0;r<8;r++)for(uint8_t c=0;c<8;c++)if(qWallLegal(g,g->turn,o,r,c,w,0))return 1;return 0;
}
static uint8_t qPass(QGame *g,QWork *w){if(g->winner!=255 || qHasAction(g,w))return 0;qNext(g);return 1;}
/* Three bounded heuristic levels; no recursive search or hidden information. */
static uint8_t qBot(QGame *g,uint8_t level,uint16_t *seed,uint8_t previous,QWork *w,uint8_t *args){
    uint8_t p=g->turn,moves[12],n=qMoves(g,p,moves),base[4]={0,0,0,0},bestOp=0,bestArgs[3]={0,0,0};int16_t best=-32767;
    qPaths(g,w,base);
    for(uint8_t i=0;i<n;i++){
        uint8_t z=moves[i];*seed=(uint16_t)(*seed*109U+89U);int16_t score=*seed&1023;
        if(level){score=((int16_t)base[p]-qDistance(g,z,p,w))*64+(*seed&7);if(z==previous)score-=level==2?24:8;}
        if(qGoal(z,p))score=30000;
        if(score>best){best=score;bestOp=Q_MOVE;bestArgs[0]=z;bestArgs[1]=bestArgs[2]=0;}
    }
    if(g->stock[p])for(uint8_t o=0;o<2;o++)for(uint8_t r=0;r<8;r++)for(uint8_t c=0;c<8;c++){
        uint8_t after[4]={0,0,0,0};if(!qWallLegal(g,p,o,r,c,w,after))continue;
        *seed=(uint16_t)(*seed*109U+89U);int16_t score=(*seed&1023)-600;
        if(level){
            int16_t pressure=0,extra=0;
            for(uint8_t q=0;q<4;q++)if(q!=p && (g->mask&(1<<q))){int16_t gain=(int16_t)after[q]-base[q];int16_t value=gain*(level==2?(base[q]<=base[p]+2?96:32):80);if(value>pressure)pressure=value;extra+=gain;}
            score=pressure-((int16_t)after[p]-base[p])*(level==2?112:96)-(level==2?12:8)+(*seed&7);
            if(level==2){score+=extra*8;if(g->stock[p]<=2)score-=20;}
        }
        if(score>best){best=score;bestOp=Q_WALL;bestArgs[0]=o;bestArgs[1]=r;bestArgs[2]=c;}
    }
    memcpy(args,bestArgs,3);return bestOp?bestOp:Q_PASS;
}
#endif
