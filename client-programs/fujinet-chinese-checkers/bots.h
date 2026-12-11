#ifndef CC_BOTS_H
#define CC_BOTS_H
#include <string.h>
#include <stdlib.h>
#include "rules.h"
/* Bounded endpoint search, no recursion or additional AVR scratch allocation. */
static int16_t ccDistance(uint8_t a,uint8_t z){
    int16_t q=(int8_t)RD(axisQ+a)-(int8_t)RD(axisQ+z),r=(int8_t)RD(axisR+a)-(int8_t)RD(axisR+z);
    return (abs(q)+abs(r)+abs(q+r))/2;
}
static uint8_t ccGoalTip(uint8_t p){for(uint8_t i=0;i<121;i++)if(camp(i)==target(p)){uint8_t n=0;for(uint8_t d=0;d<6;d++)if(neighbor(i,d)<121)n++;if(n==2)return i;}return 0;}
static int16_t ccEmptyGoalDistance(const uint8_t *b,uint8_t a,uint8_t p,uint8_t src){
    int16_t best=99;for(uint8_t i=0;i<121;i++)if(camp(i)==target(p) && (b[i]!=p || i==src)){int16_t n=ccDistance(a,i);if(n<best)best=n;}return best;
}
static uint8_t ccBotChoose(const uint8_t *b,uint8_t p,uint8_t level,uint16_t *seed,const uint8_t *last,uint8_t *out,uint8_t *candidate,uint8_t *queue,uint8_t *parent){
    int16_t best=-32767;uint8_t result=0,tip=ccGoalTip(p),inGoal=0;
    for(uint8_t i=0;i<121;i++)if(b[i]==p && camp(i)==target(p))inGoal++;
    for(uint8_t src=0;src<121;src++)if(b[src]==p){
        memset(parent,255,121);uint8_t head=0,tail=1;queue[0]=src;parent[src]=src;
        while(head<tail){uint8_t a=queue[head++];for(uint8_t d=0;d<6;d++){
            uint8_t mid=neighbor(a,d),z=mid<121?neighbor(mid,d):255;
            if(z<121 && z!=src && !b[z] && b[mid] && mid!=src && parent[z]==255 && !(camp(a)==target(p) && camp(z)!=target(p))){parent[z]=a;queue[tail++]=z;}
        }}
        for(uint8_t z=0;z<121;z++){
            uint8_t n=0;
            if(z!=src && parent[z]!=255){uint8_t a=z;while(a!=src && n<120){candidate[n++]=a;a=parent[a];}candidate[n++]=src;for(uint8_t k=0;k<n/2;k++){uint8_t t=candidate[k];candidate[k]=candidate[n-1-k];candidate[n-1-k]=t;}}
            else{candidate[0]=src;candidate[1]=z;n=2;}
            if(!pathLegal(b,p,candidate,n))continue;
            *seed=(uint16_t)(*seed*109U+89U);
            int16_t progress=ccDistance(src,tip)-ccDistance(z,tip),score=*seed&1023;
            if(level){
                score=progress*128+(camp(z)==target(p)?16:0)+(*seed&31);
                if(src==last[1] && z==last[0])score-=level==2?512:64;
                if(level==2){
                    score+=(ccEmptyGoalDistance(b,src,p,src)-ccEmptyGoalDistance(b,z,p,src))*48;
                    score+=progress*(ccDistance(src,tip)+8)*4;
                    if(camp(src)!=target(p) && camp(z)==target(p))score+=180;
                    if(camp(src)==p && camp(z)!=p)score+=20;
                    score+=(n<6?n:6)*6;
                }
            }
            if(inGoal==9 && camp(src)!=target(p) && camp(z)==target(p))score=30000;
            if(score>best){best=score;result=n;memcpy(out,candidate,n);}
        }
    }
    return result;
}
#endif
