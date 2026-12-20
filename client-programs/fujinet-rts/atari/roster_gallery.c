/* Actual 48K Atari display proof: 16 units, twelve reusable type glyph groups. */
#include <stdint.h>
#include <string.h>
#include "assets.h"
#include "../shared/wire.h"
#include "../build/wire_fixture.h"
#define P(a) (*(volatile uint8_t*)(a))
#define W(a) (*(volatile unsigned int*)(a))
#define FONT ((uint8_t*)0x8400)
#define SCREEN ((uint8_t*)0x9000)
#define TOP ((uint8_t*)0x9400)
#define BOTTOM ((uint8_t*)0x9428)
#define DL ((uint8_t*)0x9500)
extern void dli(void);
static const uint8_t badgeGlyph[7]={0,0,120,121,122,123,1};
volatile uint8_t galleryDone,galleryFrame,galleryErrors,galleryPage;
static void text(uint8_t *p,const char *s){while(*s)*p++=*s++-32;}
static void cell(uint8_t x,uint8_t y,uint8_t g){unsigned int z=(unsigned int)y*80+x*2;SCREEN[z]=g;SCREEN[z+1]=g+1;SCREEN[z+40]=g+2;SCREEN[z+41]=g+3;}
int main(void){uint8_t i,j,x,y,v,phase,last=255;unsigned int z;
 P(559)=0;P(0xD40E)=0;memcpy((void*)0x8000,(void*)0xE000,1024);memcpy(FONT,initialFont,1024);memcpy(FONT+120*8,buildingBadges,32);memcpy(FONT+8,buildingBadges+32,8);memset(SCREEN,0,880);memset(TOP,0,80);
 text(TOP,"ATARI 800 48K - 16 UNITS / 12 TYPES");text(BOTTOM,"LAND / NAVAL ROSTER - BOTH TEAM PALETTES");
 z=0;DL[z++]=0x70;DL[z++]=0x70;DL[z++]=0x70;DL[z++]=0xC2;DL[z++]=0;DL[z++]=0x94;DL[z++]=0x44;DL[z++]=0;DL[z++]=0x90;
 for(i=1;i<22;i++)DL[z++]=i==21?0x84:4;
 DL[z++]=0x42;DL[z++]=0x28;DL[z++]=0x94;DL[z++]=0x41;DL[z++]=0;DL[z++]=0x95;
 W(512)=(unsigned int)dli;W(560)=0x9500;P(756)=0x80;P(755)=2;P(712)=0xC6;P(708)=0;P(709)=0x0E;P(710)=0;P(711)=0x48;P(0xD019)=0x48;P(0xD40E)=0xC0;P(559)=34;
 if(!rStateValid(rosterFixture))galleryErrors++;
 for(i=0;i<16;i++)if(rosterFixture[20+i*5+3]==0 || (rosterFixture[20+i*5+2]&7)!=i%8)galleryErrors++;
 phase=0;
   for(i=0;i<R_TYPES;i++){
     memset(FONT+72*8+(unsigned int)i*32,0,32);
     for(y=0;y<16;y++)for(x=0;x<8;x++){
       v=unitPixels[(unsigned int)(i*2+phase)*128+y*8+x];if(i>=FISHING_SHIP && !v)v=(initialFont[(16+(y/8)*2+x/4)*8+y%8]>>(6-(x%4)*2))&3;z=(unsigned int)(72+i*4+(y/8)*2+x/4)*8+y%8;FONT[z]|=v<<(6-(x%4)*2);
     }
   }
 for(;;){galleryFrame=P(20);galleryPage=(galleryFrame>>6)&1;if(galleryPage!=last){last=galleryPage;
   for(i=0;i<16;i++){j=galleryPage?8+i%4:i%8;cell(2+(i%8)*2,i<8?0:2,(72+j*4)|(i>=8?128:0));}
   for(i=0;i<14;i++){uint8_t type=i%7,team=i/7,bx=type==1?3:type?type*3-1:0,by=team?8:4,w=rBWidth(type),xx,yy;
     for(yy=0;yy<2;yy++)for(xx=0;xx<w;xx++){uint8_t g=(rBTile(type)+yy*w+xx)*4;cell(bx+xx,by+yy,g|(team?128:0));}
     if(type>=2)SCREEN[(unsigned int)by*80+bx*2]=badgeGlyph[i%7]|(team?128:0);
   }
   galleryDone=0xA5;
 }}return 0;
}
