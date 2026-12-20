#include <stdio.h>
#include <stdlib.h>
#include "car_physics.h"
#include <string.h>
/* Pass224: map reads come from SPI RAM on the AVR; flat road on the host. */
void RcpMapRead(uint8_t tx,uint8_t ty,uint8_t n,uint8_t *dst){(void)tx;(void)ty;memset(dst,0,n);}
uint8_t RcpMapReadU8(uint8_t tx,uint8_t ty){(void)tx;(void)ty;return 0;}
void RcpMapReadWindow(uint8_t ox,uint8_t oy,uint8_t *d){ (void)ox;(void)oy;memset(d,0,16); }
void RcpTestResolveImpact(RcpCar *c,uint8_t angle,uint8_t side);
static void dump(const RcpCar*c){
  printf("%u %u %u %u %u %u %u %u %d %d %u %u %u\n",c->x,c->x_frac,c->y,c->y_frac,c->heading,c->speed,c->speed_frac,
    c->slip_frac,c->slip,c->kick,c->recoil_mag,c->recoil_angle,c->target_speed);
}
int main(int argc,char**argv){
  /* stdin: first line: class tire accel engine ; then commands:
     F input frame   -> update and dump
     I x xf y yf heading speed spf slipf slip kick recmag recang -> set state
     R angle side    -> resolve impact and dump */
  RcpCarSetup s; RcpCar c; RcpCarInit(&c,512,512,0);
  unsigned a,b,cc,d; if(scanf("%u %u %u %u",&a,&b,&cc,&d)!=4) return 1;
  s.vehicle_class=a;s.tire_level=b;s.accel_level=cc;s.engine_level=d;
  char cmd[4];
  while(scanf("%3s",cmd)==1){
    if(cmd[0]=='F'){unsigned in,fr; scanf("%u %u",&in,&fr); RcpCarUpdate(&c,&s,in,fr); dump(&c);}
    else if(cmd[0]=='I'){int v[12]; for(int i=0;i<12;i++) scanf("%d",&v[i]);
      c.x=v[0];c.x_frac=v[1];c.y=v[2];c.y_frac=v[3];c.heading=v[4];c.speed=v[5];c.speed_frac=v[6];c.slip_frac=v[7];c.slip=v[8];c.kick=v[9];c.recoil_mag=v[10];c.recoil_angle=v[11];}
    else if(cmd[0]=='J'){unsigned mg,an; scanf("%u %u",&mg,&an); c.recoil_mag=mg; c.recoil_angle=an;}
    else if(cmd[0]=='R'){unsigned an,sd; scanf("%u %u",&an,&sd); RcpTestResolveImpact(&c,an,sd); dump(&c);}
  }
  return 0;
}
