/* Focused host fixture using the real physics, art and SPI compositor. */
#define POOL_HOST_BITMAP 1
#include "../spi_bitmap_renderer.c"
#include <string.h>
u8 m74_config,m74_m4_bank,palette_host[16];
u16 m74_m4_addr;
uintptr_t m74_paddr=(uintptr_t)palette_host;
volatile u8 sync_flags;
static u8 memory[131072];
static void (*callback)(void);
u8 SpiRamInit(void){return 1;}
void SetUserPreVsyncCallback(void(*fn)(void)){callback=fn;}
void SpiRamReadInto(u8 bank,u16 addr,void* p,u16 n){memcpy(p,memory+(unsigned long)bank*65536+addr,n);}
void SpiRamWriteFrom(u8 bank,u16 addr,void* p,u16 n){(void)bank;memcpy(memory+(unsigned long)bank*65536+addr,p,n);}
static Ball subject;
static const BilliardsParams params={
 .dt=(fix)((1L<<16)/22),.g=FX_FROM_INT(420),.mu_slide=FX_ONE>>2,
 .mu_roll=FX_ONE>>7,.e_ball=FX_ONE-(FX_ONE>>6),.e_rail=FX_ONE-(FX_ONE>>4),.magnus_k=FX_FROM_INT(2)
};
static void present(void){
 Pool_RenderBegin();Pool_DrawTable();Pool_BitmapPhysicsBackground(0);
 for(u8 i=0;i<16;i++)Pool_HideBall(i);
 if(!subject.pocketed || subject.drop_t){
  s16 x,y;u8 size;Billiards_GetRenderXYSize(&subject,0,6,&x,&y,&size);
  Pool_LoadBallFrame4bpp(0,BALL_SOLID,1,0,8,size);
  Pool_StampBallBlock(0,TABLE_OFF_X+x-((8-size)>>1),TABLE_OFF_Y+y-((8-size)>>1),8);
 }
 Pool_RenderEnd();callback();
}
void PreviewReset(u8 pocket){
 static const s16 x[6]={12,TABLE_W-12,TABLE_W/2,TABLE_W/2,12,TABLE_W-12};
 static const s16 y[6]={12,12,12,TABLE_H-12,TABLE_H-12,TABLE_H-12};
 static const s8 vx[6]={-60,60,0,0,-60,60},vy[6]={-60,-60,-60,60,60,60};
 Pool_RenderInit();
 Billiards_InitBall(&subject,x[pocket],y[pocket],vx[pocket],vy[pocket],0,0,0);
 subject.kind=BALL_SOLID;subject.number=1;present();
}
void PreviewStep(void){
 if(!subject.pocketed)Billiards_StepWithPockets(&subject,1,&params,0,6);
 if(subject.drop_t)subject.drop_t--;
 present();
}
void PreviewPixels(u8* output){
 u16 base=(u16)bitmap_front*FRAME_STRIDE;
 for(u16 y=0;y<136;y++)for(u16 x=0;x<192;x++){
  u16 address=x<24?RIGHT_BYTES+y*12U+(x>>1):y*84U+((x-24U)>>1);
  u8 pair=memory[base+address];*output++=(x&1)?pair&15:pair>>4;
 }
}
