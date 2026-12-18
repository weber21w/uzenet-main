#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "car_physics.h"
#include "rcp_contact.h"
uint8_t RcpCarsCollideReference(RcpCar *,uint8_t,uint8_t *);
void RcpMapRead(uint8_t x,uint8_t y,uint8_t n,uint8_t *p){(void)x;(void)y;memset(p,0,n);}
uint8_t RcpMapReadU8(uint8_t x,uint8_t y){(void)x;(void)y;return 0;}
void RcpMapReadWindow(uint8_t x,uint8_t y,uint8_t *p){(void)x;(void)y;memset(p,0,16);}
static uint32_t seed=12345;
static uint32_t random_u32(void){seed=seed*1664525u+1013904223u;return seed;}
int main(void){
 for(unsigned test=0;test<100000;test++){
  RcpCar current[4],reference[4];uint8_t a,b;
  memset(current,0,sizeof(current));
  for(unsigned i=0;i<4;i++){
   RcpCarInit(current+i,480+random_u32()%40,480+random_u32()%40,random_u32());
   current[i].speed=random_u32()%100;current[i].speed_frac=random_u32();
   current[i].x_frac=random_u32();current[i].y_frac=random_u32();
   current[i].vx=(int8_t)(random_u32()%241)-120;current[i].vy=(int8_t)(random_u32()%241)-120;
  }
  memcpy(reference,current,sizeof(current));
  assert(RcpCarsCollide(current,4,&a)==RcpCarsCollideReference(reference,4,&b));
  assert(a==b && !memcmp(current,reference,sizeof(current)));
 }
 puts("PASS 100000 four-car contacts are byte-exact against original wide division");return 0;
}
