#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;
typedef struct {u16 x,y;u8 pose;} HeroPreview;
#define HERO_FRAMES 120256UL
#define HERO_PALETTES 126912UL
#define HUD_FONT_SPI 130690UL
u8 s240_pair_lut[256],hero_colors[17];
const u8 timer_pair[4] PROGMEM={0,5,80,85};
u8 player_enabled,dragon_scene,player_count,player_pose,player_exit,player_transition,player_class;
u8 view_player,cached_x,cached_y,hud_valid,s240_busy,render_enemy_shots;
u16 player_px,player_py,player_health,room_frames,monster_tick,s240_x,s240_y;
static u16 other_x,other_y,other_health;
static u8 other_pose,other_exit,hurt,checkpoint,checkpoint_mask,preview_pose;
static int8_t preview_x,preview_y;
static u16 trace;
volatile u16 failure,case_number;
volatile u8 passed;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static void mark(u16 v){trace=(trace<<3)|(trace>>13);trace^=v;trace+=17;}
void SpecialDraw(void){mark(1);}
void PlayerRenderSwap(void){
 mark(2);
#define SWAP(a,b) do{__typeof__(a) t=a;a=b;b=t;}while(0)
 SWAP(player_px,other_x);SWAP(player_py,other_y);SWAP(player_health,other_health);
 SWAP(player_pose,other_pose);SWAP(player_exit,other_exit);
}
void PreviewLocal(HeroPreview *p){mark(3);mark(p->x);mark(p->y);mark(p->pose);p->x+=preview_x;p->y+=preview_y;p->pose=preview_pose;}
u8 RenderCheckpoint(u8 n){mark(4);mark(n);return (checkpoint_mask>>(checkpoint++&7))&1;}
void RenderResume(void){mark(5);memset(s240_pair_lut,0x55,128);}
void HeroSlots(u16 x,u16 y,u8 height,u8 *slots){mark(6);mark(x);mark(y);mark(height);CHECK(slots==s240_pair_lut+144);for(u8 i=0;i<9;i++)slots[i]=x+y+i;}
void SpiReadSmall1(u16 address,void *out,u8 count){
 mark(7);mark(address);mark(count);mark((u8 *)out-s240_pair_lut);
 for(u8 i=0;i<count;i++)((u8 *)out)[i]=(address+i)^((address+i)>>8);
}
#define Read1(a,p,n) SpiReadSmall1((a),(p),(n))
void MonoTile(const u8 *src,u8 *dst,u16 stride,const u8 *pairs){
 mark(8);mark(src-s240_pair_lut);mark(dst-s240_pair_lut);mark(stride);CHECK(pairs==timer_pair);
 for(u8 i=0;i<8;i++){dst[i*stride]=src[i];dst[i*stride+1]=~src[i];}
}
u8 PlayerHurt(void){mark(9);return hurt;}
void ComposeHeroRows(u8 *art,u8 *slots,u8 x,u8 y,u8 color,u8 height){
 mark(10);mark(x);mark(y);mark(color);mark(height);CHECK(art==s240_pair_lut && slots==art+144);
 for(u8 i=0;i<128;i++)mark(art[i]);for(u8 i=0;i<9;i++)mark(slots[i]);
 art[0]=color;art[1]=height;art[2]=x;art[3]=y;
}
u8 ShotReserve(void){mark(11);return 13;}
void DrawShots(u8 n){mark(12);mark(n);}
void HudUpdate(void){mark(13);}
/* The runner extracts the unchanged C body from Gauntlet.c here. */
#include "player_draw_reference.inc"
extern void PlayerSpritesDraw(void);
static uint32_t random_state;
static u16 random16(void){random_state=random_state*1664525UL+1013904223UL;return random_state>>16;}
static void setup(u16 seed){
 random_state=seed+1;
 memset(s240_pair_lut,0xa3,256);for(u8 i=0;i<17;i++)hero_colors[i]=random16();
 player_enabled=seed%23!=0;dragon_scene=seed%29==0;player_count=1+(seed&1);
 room_frames=seed%3?0:random16();view_player=(seed>>1)&1;
 cached_x=random16()%64;cached_y=random16()%60;
 player_px=(random16()%280+cached_x*8-16)&511;player_py=random16()%220+cached_y*8-16;
 other_x=(random16()%280+cached_x*8-16)&511;other_y=random16()%220+cached_y*8-16;
 if(seed%31==0){cached_x=255;cached_y=255;}
 player_health=seed%5?820:0;other_health=seed%7?820:0;
 player_pose=seed%11?random16()%24:255;other_pose=seed%13?random16()%24:255;
 player_exit=seed%17==0;other_exit=seed%19==0;player_transition=seed%3;
 player_class=seed&3;monster_tick=random16();s240_x=random16()&511;s240_y=random16()%400;
 hud_valid=seed%5!=0;s240_busy=seed%3;render_enemy_shots=seed%7!=0;
 hurt=random16()&15;checkpoint_mask=random16();checkpoint=0;
 preview_x=(random16()%7)-3;preview_y=(random16()%7)-3;preview_pose=random16()%24;
 trace=0;
}
int main(void){
 u8 expected[256];
 for(case_number=0;case_number<2048;case_number++){
  setup(case_number);u16 x=player_px,y=player_py;u8 pose=player_pose;
  PlayerSpritesDrawReference();u16 expected_trace=trace;memcpy(expected,s240_pair_lut,256);
  CHECK(player_px==x&&player_py==y&&player_pose==pose);
  setup(case_number);PlayerSpritesDraw();
  CHECK(trace==expected_trace);CHECK(!memcmp(expected,s240_pair_lut,256));
  CHECK(player_px==x&&player_py==y&&player_pose==pose);
 }
 passed=1;test_done();for(;;);
}
