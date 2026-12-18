#ifndef B_RULES_H
#define B_RULES_H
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
#include "pieces.h"
typedef struct {uint8_t board[200],used[4][3],last[4],passed,turn;} BGame;
typedef struct {uint8_t frontier[50];} BWork;
static uint8_t bGet(const BGame *g,int8_t r,int8_t c){if(r<0 || r>=20 || c<0 || c>=20)return 0;uint16_t z=r*20+c;return (g->board[z/2]>>((z&1)*4))&15;}
static void bSet(BGame *g,uint8_t r,uint8_t c,uint8_t p){uint16_t z=r*20+c;uint8_t shift=(z&1)*4;g->board[z/2]=(g->board[z/2]&~(15<<shift))|(p<<shift);}
static void bInit(BGame *g){memset(g,0,sizeof(*g));memset(g->last,255,4);}
static uint8_t bUsed(const BGame *g,uint8_t p,uint8_t k){return !!(g->used[p][k/8]&(1<<(k%8)));}
static void bPoint(uint8_t k,uint8_t o,uint8_t i,uint8_t *x,uint8_t *y){uint16_t z=((uint16_t)k*8+o)*10+i*2;*x=RD(bShapes+z);*y=RD(bShapes+z+1);}
static uint8_t bEdge(const BGame *g,uint8_t p,int8_t r,int8_t c){return bGet(g,r-1,c)==p+1 || bGet(g,r+1,c)==p+1 || bGet(g,r,c-1)==p+1 || bGet(g,r,c+1)==p+1;}
static uint8_t bCorner(const BGame *g,uint8_t p,int8_t r,int8_t c){return bGet(g,r-1,c-1)==p+1 || bGet(g,r-1,c+1)==p+1 || bGet(g,r+1,c-1)==p+1 || bGet(g,r+1,c+1)==p+1;}
static uint8_t bLegal(const BGame *g,uint8_t p,uint8_t k,uint8_t o,int8_t r,int8_t c){
    if(p>3 || k>20 || o>7 || (g->passed&(1<<p)) || bUsed(g,p,k))return 0;
    uint8_t touch=0,first=g->last[p]==255,cr=p>=2?19:0,cc=(p==1 || p==2)?19:0;
    for(uint8_t i=0;i<RD(bSizes+k);i++){uint8_t dx,dy;bPoint(k,o,i,&dx,&dy);int8_t y=r+dy,x=c+dx;
        if(y<0 || y>=20 || x<0 || x>=20 || bGet(g,y,x) || bEdge(g,p,y,x))return 0;
        if(first?(y==cr && x==cc):bCorner(g,p,y,x))touch=1;
    }return touch;
}
static void bNext(BGame *g){if(g->passed!=15)do{g->turn=(g->turn+1)%4;}while(g->passed&(1<<g->turn));}
static uint8_t bPlace(BGame *g,uint8_t k,uint8_t o,uint8_t r,uint8_t c){
    uint8_t p=g->turn;if(!bLegal(g,p,k,o,r,c))return 0;
    for(uint8_t i=0;i<RD(bSizes+k);i++){uint8_t dx,dy;bPoint(k,o,i,&dx,&dy);bSet(g,r+dy,c+dx,p+1);}
    g->used[p][k/8]|=1<<(k%8);g->last[p]=k;bNext(g);return 1;
}
static int8_t bScore(const BGame *g,uint8_t p){int8_t left=0;for(uint8_t k=0;k<21;k++)if(!bUsed(g,p,k))left+=RD(bSizes+k);return left?-left:g->last[p]==0?20:15;}
static uint8_t bWinners(const BGame *g){int8_t best=-100;uint8_t mask=0;for(uint8_t p=0;p<4;p++){int8_t s=bScore(g,p);if(s>best){best=s;mask=0;}if(s==best)mask|=1<<p;}return mask;}
/* Enumerate anchors through every available corner; no false forced passes.
   Easy returns first legal placement. Normal prioritizes size and expansion;
   Hard also values new corner access and blocks opponents' diagonal access. */
static uint8_t bBot(const BGame *g,uint8_t level,uint16_t *seed,BWork *w,uint8_t *args){
    uint8_t p=g->turn,found=0;int16_t best=-32767;memset(w,0,sizeof(*w));
    for(uint16_t z=0;z<400;z++){uint8_t r=z/20,c=z%20;if(!bGet(g,r,c) && !bEdge(g,p,r,c) && (g->last[p]==255?(r==(p>=2?19:0) && c==((p==1 || p==2)?19:0)):bCorner(g,p,r,c)))w->frontier[z/8]|=1<<(z%8);}
    for(int8_t k=20;k>=0;k--)if(!bUsed(g,p,k)){
        if(found && RD(bSizes+k)<RD(bSizes+args[0]/8))break;
        for(uint8_t o=0;o<8;o++)for(uint16_t z=0;z<400;z++)if(w->frontier[z/8]&(1<<(z%8)))for(uint8_t a=0;a<RD(bSizes+k);a++){
            uint8_t dx,dy;bPoint(k,o,a,&dx,&dy);int8_t r=z/20-dy,c=z%20-dx;if(!bLegal(g,p,k,o,r,c))continue;
            *seed=(uint16_t)(*seed*109U+89U);int16_t score=RD(bSizes+k)*1000+(*seed&7);
            for(uint8_t i=0;i<RD(bSizes+k);i++){bPoint(k,o,i,&dx,&dy);int8_t y=r+dy,x=c+dx;score+=38-abs(19-2*y)-abs(19-2*x);
                if(level==2){if(!bCorner(g,p,y,x))score+=6;for(uint8_t q=0;q<4;q++)if(q!=p && bCorner(g,q,y,x))score+=12;}}
            if(!found || score>best){best=score;args[0]=k*8+o;uint16_t anchor=r*20+c;args[1]=anchor;args[2]=anchor>>8;found=1;}
            if(!level)return 1;
        }
    }return found;
}
static void bPassKnown(BGame *g){g->passed|=1<<g->turn;bNext(g);}
static uint8_t bPass(BGame *g,BWork *w){uint8_t args[3];uint16_t seed=197;if(g->passed==15 || bBot(g,0,&seed,w,args))return 0;bPassKnown(g);return 1;}
#endif
