#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "car_physics.h"
void RcpCarUpdateReference(RcpCar *,const RcpCarSetup *,uint8_t,uint8_t);
static uint8_t map[16384];
void RcpMapRead(uint8_t x,uint8_t y,uint8_t n,uint8_t *p){memcpy(p,map+(unsigned)y*128+x,n);}
uint8_t RcpMapReadU8(uint8_t x,uint8_t y){return map[(unsigned)y*128+x];}
void RcpMapReadWindow(uint8_t x,uint8_t y,uint8_t *p){for(unsigned a=0;a<4;a++)for(unsigned b=0;b<4;b++)p[a*4+b]=RcpMapReadU8(x+a,y+b);}
static uint32_t seed=17321;
static uint32_t rnd(void){seed=seed*1664525u+1013904223u;return seed;}
int main(void){
 FILE *f=fopen("assets/track_catalog.bin","rb");assert(f);unsigned checked=0;
 for(unsigned track=0;track<14;track++){
  assert(!fseek(f,track*0x20000u,SEEK_SET));assert(fread(map,1,sizeof map,f)==sizeof map);
  for(unsigned test=0;test<1000;test++){
   RcpCar a,b;RcpCarSetup setup={rnd()%3,rnd()%5,rnd()%5,rnd()%5};
   RcpCarInit(&a,rnd()%1024,rnd()%1024,rnd());
   a.speed=rnd()%120;a.speed_frac=rnd();a.x_frac=rnd();a.y_frac=rnd();a.slip=(int8_t)(rnd()%65)-32;
   a.kick=(int8_t)(rnd()%17)-8;a.recoil_mag=rnd()%64;a.recoil_angle=rnd();b=a;
   for(unsigned frame=0;frame<64;frame++){
    uint8_t input=rnd()&7u;
    RcpCarUpdate(&a,&setup,input,frame);RcpCarUpdateReference(&b,&setup,input,frame);
    assert(!memcmp(&a,&b,sizeof a));checked++;
   }
  }
 }
 fclose(f);printf("PASS %u byte-exact physics updates across all 14 tracks, including walls and impact responses\n",checked);return 0;
}
