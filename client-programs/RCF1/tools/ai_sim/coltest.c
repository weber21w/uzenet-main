#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "car_physics.h"
#include "rcp_contact.h"
static uint8_t map[16384];
void RcpMapRead(uint8_t tx,uint8_t ty,uint8_t n,uint8_t *dst){ (void)tx;(void)ty;memset(dst,0,n); }
uint8_t RcpMapReadU8(uint8_t tx,uint8_t ty){ (void)tx;(void)ty;return 0; }
void RcpMapReadWindow(uint8_t ox,uint8_t oy,uint8_t *d){ (void)ox;(void)oy;memset(d,0,16); }
/* flat road everywhere (tile 0 = road) */
static void run(const char*name,int ax,int ay,int ah,int as,int bx,int by,int bh,int bs,int ain,int bin){
    RcpCar c[2]; RcpCarSetup s={0,0,0,0};
    RcpCarInit(&c[0],ax,ay,ah); c[0].speed=as;
    RcpCarInit(&c[1],bx,by,bh); c[1].speed=bs;
    printf("== %s\n",name);
    int first=-1;
    for(int f=0;f<50;f++){
        RcpCarUpdate(&c[0],&s,ain,f); RcpCarUpdate(&c[1],&s,bin,f);
        uint8_t m; uint8_t k=RcpCarsCollide(c,2,&m);
        if(k&&first<0) first=f;
        if(k || (first>=0 && (f-first)%8==0 && f-first<=40))
            printf("f%2d hit%3d | A x%4d y%4d h%02x sp%3d slip%4d kick%3d rec%3d@%02x | B x%4d y%4d h%02x sp%3d slip%4d kick%3d rec%3d@%02x\n",
              f,k,c[0].x,c[0].y,c[0].heading,c[0].speed,c[0].slip,c[0].kick,c[0].recoil_mag,c[0].recoil_angle,
              c[1].x,c[1].y,c[1].heading,c[1].speed,c[1].slip,c[1].kick,c[1].recoil_mag,c[1].recoil_angle);
    }
}
int main(void){
    /* heading 0xC0 = +X */
    run("rear-end: A fast behind B",500,500,0xC0,70,530,500,0xC0,30,4,4);
    run("PIT: A noses into B's left-rear quarter",500,492,0xC0,70,515,499,0xC0,40,4,4);
    run("T-bone centre: B parked",520,470,0x00,70,520,500,0xC0,0,4,0);
    run("T-bone rear: B parked, hit 5px behind centre",515,470,0x00,70,520,500,0xC0,0,4,0);
    run("T-bone: A hits B's side at 90deg",520,470,0x00,70,520,500,0xC0,30,4,4);
    run("head-on",500,500,0xC0,60,540,500,0x40,60,4,4);
    run("side rub: A drifts into B side by side",500,492,0xC0+6,65,500,502,0xC0,65,4,4);
    return 0;
}
