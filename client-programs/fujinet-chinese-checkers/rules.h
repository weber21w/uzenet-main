#ifndef CC_RULES_H
#define CC_RULES_H
#include <stdint.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#define ROM PROGMEM
#define RD(p) pgm_read_byte(p)
#else
#define ROM
#define RD(p) (*(const uint8_t *)(p))
#endif
#include "geometry.h"
static uint8_t camp(uint8_t i){return RD(camps+i);}
static uint8_t neighbor(uint8_t i,uint8_t d){return RD(neighbors+i*6+d);}
static uint8_t target(uint8_t p){return (p+2)%6+1;}
static uint8_t maskFor(uint8_t n){return n==2?9:n==3?21:n==4?27:63;}
static void startBoard(uint8_t *b,uint8_t mask){for(uint8_t i=0;i<121;i++){uint8_t p=camp(i);b[i]=p && (mask&(1<<(p-1)))?p:0;}}
/* Each draft is replayed against an immutable board; no captured marbles. */
static uint8_t pathLegal(const uint8_t *b,uint8_t p,const uint8_t *path,uint8_t n){
    if(n<2 || n>121 || path[0]>=121 || b[path[0]]!=p)return 0;
    uint8_t step=0,goal=camp(path[0])==target(p);
    for(uint8_t k=1;k<n;k++){
        uint8_t a=path[k-1],z=path[k],found=0;
        if(z>=121 || b[z])return 0;
        for(uint8_t j=0;j<k;j++)if(path[j]==z)return 0;
        if(goal && camp(z)!=target(p))return 0;
        for(uint8_t d=0;d<6;d++){
            uint8_t mid=neighbor(a,d);
            if(mid==z && n==2){found=1;step=1;break;}
            if(mid<121 && mid!=path[0] && b[mid] && neighbor(mid,d)==z){found=1;break;}
        }
        if(!found || (step && n!=2))return 0;
        if(camp(z)==target(p))goal=1;
    }
    return 1;
}
static uint8_t won(const uint8_t *b,uint8_t p){uint8_t n=0;for(uint8_t i=0;i<121;i++)if(b[i]==p){if(camp(i)!=target(p))return 0;n++;}return n==10;}
static void applyPath(uint8_t *b,uint8_t p,const uint8_t *path,uint8_t n){b[path[0]]=0;b[path[n-1]]=p;}
#endif
