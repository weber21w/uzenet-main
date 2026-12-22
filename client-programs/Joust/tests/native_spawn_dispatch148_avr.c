#include <stdint.h>
#include <avr/pgmspace.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
struct SpriteStruct {u8 x,y,tileIndex,flags;} sprites[38];
u8 joust_native_cell_count;
volatile u8 joust_native_blit_count;
u8 joust_native_tile_scratch[60] __attribute__((section(".bss.dispatch_scratch")));
__asm__(".global i\n.set i,joust_native_tile_scratch");
#define i joust_native_tile_scratch[0]
static const u8 Bank0[4] PROGMEM={1},Bank1[4] PROGMEM={2},Bank2[4] PROGMEM={3},Bank3[4] PROGMEM={4};
const u16 sprites_tile_banks[4]={(u16)Bank0,(u16)Bank1,(u16)Bank2,(u16)Bank3};
static const u8 Rows[4][512] PROGMEM={{1},{2},{3},{4}};
const u8 *const JoustNativeRowMaps[4] PROGMEM={Rows[0],Rows[1],Rows[2],Rows[3]};
const u8 *const JoustNativeCoverage[4] PROGMEM={Rows[0],Rows[1],Rows[2],Rows[3]};
volatile u8 dispatch_result,dispatch_error,dispatch_marker;
volatile uint32_t dispatch_case;
static u8 phase,commands,expected_blits,change_count;
extern void ProcessSprites(void),ProcessReference(void);
#define MARK(n) do{__asm__ volatile("":::"memory");dispatch_marker=(n);__asm__ volatile("":::"memory");}while(0)
static void check(u8 yes,u8 error){if(!yes && !dispatch_error)dispatch_error=error;}
static u16 cell(void){return (u16)((u16)(sprites[i].y>>3)*20+(sprites[i].x>>3)-(sprites[i].x>=248?32:0));}
static u8 fresh(void){return (sprites[i].flags>>2)&15;}
static void check_slots(const u8 *s){
 check(s==joust_native_tile_scratch+1,4);
 for(u8 q=0;q<4;q++)check(s[q]==(u8)(sprites[i].flags+q),5);
}
u8 JoustAcquireSpriteSlots(u16 c,u8 flags,u8 *s){
 check(phase==0 && i==commands,1);check(c==cell(),2);check(flags==sprites[i].flags,3);
 check(s==joust_native_tile_scratch+1,4);check(joust_native_blit_count==expected_blits,6);
 for(u8 q=0;q<4;q++){s[q]=flags+q;if(flags&(4u<<q))expected_blits++;}
 joust_native_blit_count=expected_blits;phase=1;return fresh();
}
void JoustNormalCell(u8 flags,u8 tile,u8 dx,u8 dy,const u8 *s){
 check(phase==1 && !(sprites[i].flags&2),7);check(flags==sprites[i].flags,8);
 check(tile==(sprites[i].tileIndex&63),9);check(dx==(sprites[i].x&7) && dy==(sprites[i].y&7),10);
 check_slots(s);phase=2;
}
void JoustTintCell(const u8 *bank,const u8 *rows,u8 dx,u8 dy,u8 flip,const u8 *s,u8 color){
 static const u8 colors[4]={0,12,3,13};u8 index=sprites[i].flags>>6;
 check(phase==1 && (sprites[i].flags&2),11);check((u16)bank==sprites_tile_banks[index],12);
 check(rows==Rows[index]+(u16)(sprites[i].tileIndex&63)*8,13);
 check(dx==(sprites[i].x&7) && dy==(sprites[i].y&7) && flip==(sprites[i].flags&1),14);
 u8 want=colors[sprites[i].tileIndex>>6];if(index==1 && (sprites[i].tileIndex&63)>=11 && (sprites[i].tileIndex&63)<14)want|=128;check(color==want,15);check_slots(s);phase=2;
}
void JoustCommitSpriteSlots(u16 c,u8 f,const u8 *s){
 check(phase==2,16);check(c==cell() && f==fresh(),17);check_slots(s);
 commands++;phase=0;
 /* The loop must observe count changes at the next command boundary. */
 if(change_count && commands==1)joust_native_cell_count=change_count;
}
static void reset(u8 count){
 memset(joust_native_tile_scratch,0xa6,sizeof joust_native_tile_scratch);
 joust_native_blit_count=173;joust_native_cell_count=count;phase=commands=expected_blits=0;
}
static void verify(void){
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));check(!zero,21);
 check(!phase && commands==joust_native_cell_count && i==commands,18);
 check(joust_native_blit_count==expected_blits,19);
 for(u8 n=5;n<60;n++)check(joust_native_tile_scratch[n]==0xa6,20);
}
int main(void){
 for(dispatch_case=0;dispatch_case<65536;dispatch_case++){
  u8 x=dispatch_case,y=dispatch_case>>8;
  sprites[0]=(struct SpriteStruct){x,y,x+3*y,x^y};
  reset(1);MARK(1);ProcessSprites();MARK(2);verify();if(dispatch_error)goto fail;
  reset(1);MARK(3);ProcessReference();MARK(4);verify();if(dispatch_error)goto fail;
 }
 for(u8 n=0;n<=38;n++){
  for(u8 k=0;k<38;k++)sprites[k]=(struct SpriteStruct){248+(k&7),k*7,k*13,k*19};
  change_count=n%3==0?38:n%3==1?1:0;
  reset(n);MARK(1);ProcessSprites();MARK(2);verify();if(dispatch_error)goto fail;
  reset(n);MARK(3);ProcessReference();MARK(4);verify();if(dispatch_error)goto fail;
  dispatch_case++;
 }
 dispatch_result=0xa5;for(;;){}
fail:dispatch_result=0x5a;for(;;){}
}
