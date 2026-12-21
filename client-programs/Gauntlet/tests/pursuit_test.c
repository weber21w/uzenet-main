#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
typedef struct {u8 x,y,kind,direction,hp,flags;u16 due;} Monster;
u16 player_px,player_py,game_frame;
u8 player_effects[4],player_repellent;
extern u16 Pursuit(u8,const Monster *,u8);
volatile u8 passed;volatile u16 failure;volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static u16 reference(u8 slot,const Monster*m,u8 wrap){
 s8 rx=(player_px>>1)-m->x*4;
 s16 ry=(s16)(player_py>>1)-m->y*4;
 if(wrap){if(ry>=120)ry-=240;else if(ry<=-120)ry+=240;}else ry=(s8)ry;
 u8 ax=rx<0?-rx:rx,ay=ry<0?-ry:ry;
 s8 sx=ax<4?0:rx<0?-1:1,sy=ay<4?0:ry<0?-1:1;
 const u8 faces[9]={5,4,3,6,4,2,7,0,1};
 u8 dir=faces[sy*3+sx+4];
 if(player_effects[0]&1)dir=(slot^(game_frame>>8)^m->kind)&7;
 if(player_repellent)dir=(dir+4)&7;
 return dir|((u16)(u8)(ax+ay)<<8);
}
int main(void){
 for(u8 y=0;y<60;y+=3)for(u16 py=0;py<480;py+=2)for(u8 wrap=0;wrap<2;++wrap)for(u8 mode=0;mode<4;++mode){
  Monster m={y, y,25,0,0,0,0};player_px=(py*19)&511;player_py=py;game_frame=py*17;
  player_repellent=mode&1;player_effects[0]=mode>>1;
  CHECK(Pursuit(y,&m,wrap)==reference(y,&m,wrap));++cases;
 }
 passed=1;test_done();for(;;);
}
