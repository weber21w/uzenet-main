#include <assert.h>
#include <stdio.h>
#include <string.h>
#define POOL_TEST_VIDEO_CLOCK 1
#include <uzebox.h>
u16 host_video_clock;
#define POOL_HOST_BITMAP 1
#include "../spi_bitmap_renderer.c"
u8 m74_config,m74_m4_bank,palette_host[16];
u16 m74_m4_addr;
uintptr_t m74_paddr=(uintptr_t)palette_host;
volatile u8 sync_flags;
static u8 memory[131072],inject_cancel;
static void (*callback)(void);
u8 SpiRamInit(void){return 1;}
void SetUserPreVsyncCallback(void(*fn)(void)){callback=fn;}
void SpiRamReadInto(u8 bank,u16 addr,void* p,u16 n){assert(bank<2);memcpy(p,memory+(unsigned long)bank*65536+addr,n);if(inject_cancel){memset(p,0,n);sync_flags^=2;inject_cancel=0;}}
void SpiRamWriteFrom(u8 bank,u16 addr,void* p,u16 n){assert(bank<2);if(inject_cancel){sync_flags^=2;inject_cancel=0;return;}memcpy(memory+(unsigned long)bank*65536+addr,p,n);}
#include "reference_font_bits.inc"
#include "reference_orbit_hashes.inc"
static u8 pixel(u8 buffer,u8 x,u8 y){
 u16 base=(u16)buffer*FRAME_STRIDE;
 u16 address;
 if(x<24)address=RIGHT_BYTES+(u16)y*12+(x>>1);else address=(u16)y*84+((x-24)>>1);
 u8 pair=memory[base+address];
 return x&1?pair&15:pair>>4;
}
static void view_input_tests(void){
 camera_pose=0;camera_goal=0;camera_clock=0;host_video_clock=6;
 assert(Pool_ViewInput(BTN_SR|BTN_LEFT)==0 && camera_goal==127);
 Pool_RenderBegin();assert(camera_pose==63);
 Pool_DrawCueStick(40,80,90,2,0);assert(camera_goal==127);
 assert(Pool_ViewInput(BTN_SR|BTN_UP)==0 && camera_goal==64);
 assert(Pool_ViewInput(BTN_SR|BTN_DOWN)==0 && camera_goal==0);
 camera_pose=0;camera_goal=0;camera_drag=0;
 assert(Pool_ViewInput(POOL_MOUSE_PRESENT|POOL_MOUSE_RIGHT)==POOL_MOUSE_PRESENT);
 assert(Pool_ViewInput(POOL_MOUSE_PRESENT)==(POOL_MOUSE_PRESENT|POOL_MOUSE_RIGHT));
 assert(Pool_ViewInput(POOL_MOUSE_PRESENT)==POOL_MOUSE_PRESENT);
 camera_goal=0;
 assert(Pool_ViewInput(POOL_MOUSE_PRESENT|POOL_MOUSE_RIGHT|((u32)32<<16))==POOL_MOUSE_PRESENT);
 assert(camera_goal==68 && (camera_drag&64));
 assert(Pool_ViewInput(POOL_MOUSE_PRESENT)==POOL_MOUSE_PRESENT);
 Pool_DrawCueStick(40,80,0,2,0);assert(camera_goal==68);
 assert(Pool_ViewInput(POOL_MOUSE_PRESENT|POOL_MOUSE_RIGHT|((u32)(u8)-16<<24))==POOL_MOUSE_PRESENT);
 assert(camera_goal==64);Pool_ViewInput(0);
 assert(Pool_ViewInput(POOL_MOUSE_PRESENT|POOL_MOUSE_RIGHT|((u32)16<<24))==POOL_MOUSE_PRESENT);
 assert(camera_goal==0);assert(Pool_ViewInput(0)==0);
 assert(Pool_ViewInput(POOL_MOUSE_BUTTONS)==POOL_MOUSE_BUTTONS);
 camera_goal=128;
 assert(Pool_ViewInput(BTN_SR|BTN_LEFT)==(BTN_SR|BTN_LEFT));
 camera_goal=0;bitmap_physics=1;
 assert(Pool_ViewInput(POOL_MOUSE_RIGHT|((u32)12<<16))==(POOL_MOUSE_RIGHT|((u32)12<<16)));
 bitmap_physics=0;camera_goal=128;camera_pose=0;
 puts("Orbit input: joypad and mouse, wrap, center/auto, click/pause and inactive passthrough: PASS");
}
int main(void){
 memset(memory+0x8000,0xa5,0x1000);
 Pool_RenderInit();
 /* Compare every generated background to the independent raster oracle. */
 for(camera_pose=0;camera_pose<64;camera_pose++){
  uint32_t hash=2166136261UL;
  for(u8 y=32;y<128;y++){flat_background(y,0,192);for(u8 off=0;off<96;off++)hash=(hash^bitmap_pixels[off])*16777619UL;}
  assert(hash==reference_orbit_hash[camera_pose]);
 }
 camera_pose=camera_previous=0;camera_goal=128;
 /* Expanded shot backgrounds must match every compressed camera raster. */
 for(camera_pose=0;camera_pose<64;camera_pose++){
  if(camera_pose==23)inject_cancel=1;
  prepare_shot_background();assert(bitmap_cache_pose==camera_pose);
  uint32_t hash=2166136261UL;
  for(u16 off=0;off<9216;off++)hash=(hash^memory[0x9000U+off])*16777619UL;
  assert(hash==reference_orbit_hash[camera_pose]);
 }
 static const s32 numerators[]={-2147483647L,-65537,-65536,-65535,-1,0,1,65535,65536,65537,2147483647L};
 static const u16 denominators[]={1,127,400,512,2048,65535};
 for(u8 n=0;n<sizeof numerators/sizeof *numerators;n++)for(u8 d=0;d<sizeof denominators/sizeof *denominators;d++)
  assert(projection_div(numerators[n],denominators[d])==(s16)(numerators[n]/denominators[d]));
 view_input_tests();
 for(unsigned long i=0x8000;i<0x9000;i++)assert(memory[i]==0xa5);
 memset(vram,POOL_TILE_BASE+POOL_TILE_HUD,sizeof vram);
 for(u8 glyph=0;glyph<38;glyph++){
  Pool_RenderBegin();vram[0]=POOL_TILE_BASE+POOL_FONT_TILE_BASE+glyph;
  Pool_RenderEnd();callback();
  for(u8 y=0;y<8;y++)for(u8 x=0;x<8;x++)
   assert(pixel(bitmap_front,x,y)==((reference_font[glyph][y]&(128>>x))?8:1));
 }
 Pool_DrawFlatTable();
 for(u8 yy=5;yy<15;yy++)for(u8 xx=1;xx<23;xx++)vram[yy*24+xx]=POOL_TILE_BASE+POOL_TILE_HUD;
 Pool_RenderBegin();Pool_DrawGhostCue(0,24,40,8);
 assert(overlay_stage[0].x==24 && overlay_stage[0].y==40);
 Pool_DrawAimDot(172,12,4);assert(overlay_stage[1].x==172 && overlay_stage[1].y==12);
 Pool_RenderBegin();Pool_DrawFlatTable();
 s16 x,y;project(88,40,&x,&y);assert(x==96 && y==78);
 /* Every mouth is on black, allowing one pixel for the tiny end-on views. */
 static const s16 centers[6][2]={{-4,-4},{88,-4},{180,-4},{-4,84},{88,84},{180,84}};
 for(camera_pose=0;camera_pose<64;camera_pose++){

  for(u8 i=0;i<6;i++){
   project(centers[i][0],centers[i][1],&x,&y);u8 black=0;
   for(s16 yy=y-1;yy<=y+1;yy++)for(s16 xx=x-1;xx<=x+1;xx++){
    assert(xx>=0 && xx<192 && yy>=32 && yy<128);
    flat_background(yy,0,192);u8 pair=bitmap_pixels[xx>>1];black|=(xx&1?pair&15:pair>>4)==0;
   }
   assert(black);
  }
 }
 /* A 180-degree rotation swaps near/far; 360 degrees closes exactly. */
 camera_pose=0;project(44,40,&x,&y);assert(x<96);
 camera_pose=32;project(44,40,&x,&y);assert(x>96);
 camera_pose=16;project(44,40,&x,&y);assert(y<78);
 camera_pose=48;project(44,40,&x,&y);assert(y>78);
 camera_pose=0;camera_goal=128;camera_previous=0;camera_clock=0;host_video_clock=0;
 Pool_RenderBegin();Pool_DrawCueStick(40,80,5,2,0);
 host_video_clock=6;Pool_RenderBegin();assert(camera_pose==0);
 Pool_DrawCueStick(40,80,90,2,0);host_video_clock=12;Pool_RenderBegin();assert(camera_pose==63);
 camera_goal=60;host_video_clock=18;Pool_RenderBegin();assert(camera_pose==62);
 Pool_DrawCueStick(40,80,90,2,1);assert(camera_pose==63);
 host_video_clock=24;Pool_RenderBegin();assert(camera_pose==63);
 camera_goal=60;Pool_BitmapPhysicsBackground(1);host_video_clock=30;Pool_RenderBegin();assert(camera_pose==63);
 Pool_BitmapPhysicsBackground(0);camera_goal=128;camera_pose=0;
 static u8 reference[FRAME_BYTES];
 for(u8 frame=0;frame<80;frame++){
  camera_pose=frame%64;
  Pool_RenderBegin();Pool_DrawFlatTable();Pool_BitmapPhysicsBackground(frame!=37);
  Pool_DrawHudText_P(0,0,frame&1?PSTR("PLAYER ONE"):PSTR("OPEN"));
  for(u8 i=0;i<16;i++){
   Pool_LoadBallFrame4bpp(i,i>=9?BALL_STRIPE:(i==8?BALL_EIGHT:(i?BALL_SOLID:BALL_CUE)),i,frame%32,8,frame%9?8:2+(i%3)*2);
   Pool_StampBallBlock(i,12+((i*11+frame)%156),40+((i*13+frame)%64),8);
  }
  if(frame&1)Pool_DrawAimDot(37,75,4);
  Pool_DrawCueStick(TABLE_OFF_X+88,TABLE_OFF_Y+40,frame*4,4,0);
  u8 previous=bitmap_front;u16 previous_count=gBitmapFrames;
  if(frame==3)inject_cancel=1;
  Pool_RenderEnd();assert(bitmap_front==previous&&gBitmapFrames==previous_count&&bitmap_pending);
  u8 back=previous^1;memcpy(reference,memory+back*FRAME_STRIDE,FRAME_BYTES);
  /* Compare incremental restoration with an unconditional full scene redraw. */
  u8 order[16];sort_balls(order);
  for(u8 row=0;row<17;row++)render_span(back*FRAME_STRIDE,row,0,23,order);
  assert(!memcmp(reference,memory+back*FRAME_STRIDE,FRAME_BYTES));
  callback();assert(bitmap_front==back&&!bitmap_pending&&m74_m4_addr==back*FRAME_STRIDE);
  for(u8 yy=32;yy<128;yy++)for(u8 xx=0;xx<24;xx++){
   u8 b=bitmap_rows[(yy>>3)-3].data[(u16)(yy&7)*12+(xx>>1)];
   assert((xx&1?b&15:b>>4)==pixel(back,xx,yy));
  }
 }
 camera_pose=0;
 /* Stable faceted stripe caps remain visible without animation flicker. */
 Pool_RenderBegin();Pool_DrawFlatTable();for(u8 i=0;i<16;i++)Pool_HideBall(i);
 Pool_LoadBallFrame4bpp(1,BALL_STRIPE,9,0,8,8);Pool_StampBallBlock(1,88,100,8);
 Pool_RenderEnd();callback();u8 white=0,colored=0;
 for(u8 yy=bitmap_balls[1].y;yy<bitmap_balls[1].y+8;yy++)for(u8 xx=bitmap_balls[1].x;xx<bitmap_balls[1].x+8;xx++){
  u8 c=pixel(bitmap_front,xx,yy);white+=c==8;colored+=c==9;
 }
 assert(white>=2 && colored>=2);
 /* A six-pixel sphere remains six pixels tall, including its shaded base. */
 Pool_RenderBegin();Pool_DrawFlatTable();for(u8 i=0;i<16;i++)Pool_HideBall(i);
 bitmap_balls[0]=(struct BitmapBall){70,70,(6<<4)};
 Pool_RenderEnd();callback();
 static const u8 widths[6]={2,4,6,6,4,2};
 for(u8 row=0;row<6;row++){
  u8 count=0;
  for(u8 col=0;col<6;col++)count+=pixel(bitmap_front,70+col,70+row)!=2;
  assert(count==widths[row]);
 }
 assert(pixel(bitmap_front,72,75)==15 && bitmap_palette[15]==0xad);
 /* Reverse index order: the nearer blue ball must occlude the yellow one. */
 Pool_RenderBegin();Pool_DrawFlatTable();for(u8 i=0;i<16;i++)Pool_HideBall(i);
 bitmap_balls[1]=(struct BitmapBall){80,70,(6<<4)|1};
 bitmap_balls[0]=(struct BitmapBall){80,72,(6<<4)|2};
 Pool_RenderEnd();callback();assert(pixel(bitmap_front,82,74)==10);
 for(u8 i=0;i<3;i++){Pool_RenderEnd();if(bitmap_pending)callback();}
 u16 stable_count=gBitmapFrames;
 for(u8 i=0;i<20;i++){Pool_RenderEnd();assert(!bitmap_pending&&gBitmapFrames==stable_count);}
 /* Title pixels and the RAM scanout margin are checked independently. */
 Pool_BitmapPhysicsBackground(0);camera_goal=128;camera_pose=0;
 static const char logo[]="BILLIARDS";
 for(u8 pose=0;pose<64;pose++){
  camera_pose=pose;Pool_RenderBegin();Pool_DrawFlatTable();Pool_DrawTitleMenu(pose%5,2);
  for(u8 i=0;i<16;i++)Pool_HideBall(i);
  for(u8 i=0;i<16;i++){
   Pool_LoadBallFrame4bpp(i,BALL_SOLID,i,0,8,8);
   Pool_StampBallBlock(i,TABLE_OFF_X+12+(i*37)%136,TABLE_OFF_Y+8+(i*23)%56,8);
  }
  Pool_RenderEnd();callback();
  assert(memory[bitmap_front*FRAME_STRIDE+COVER_OFFSET+OBJECT_BYTES-2]&64);
  for(u8 i=0;i<16;i++)assert(bitmap_balls[i].x<192);
  assert(pixel(bitmap_front,30,129)==8);
  for(u8 y=0;y<32;y++)for(u8 x=0;x<192;x++){
   u8 expected=1;
   if(y<8 && x>=104 && x<120){u8 glyph=x<112?29:3;expected=(reference_font[glyph][y]&(128>>(x&7)))?8:1;}
   if(y>=8 && y<24 && x>=40 && x<184){
    char ch=logo[(x-40)>>4];u8 glyph=ch-'A';
    expected=(reference_font[glyph][(y-8)>>1]&(128>>(((x-40)>>1)&7)))?8:1;
   }
   assert(pixel(bitmap_front,x,y)==expected);
   if(x<24)assert(pixel(bitmap_front,x,y)==1);
  }
 }
 uint64_t poses=0;camera_pose=0;camera_clock=0;host_video_clock=0;
 for(u8 i=0;i<70;i++){
  host_video_clock+=12;Pool_RenderBegin();Pool_DrawTitleMenu(0,1);poses|=(uint64_t)1<<camera_pose;
 }
 assert(poses==UINT64_MAX);
 Pool_RenderBegin();Pool_DrawFlatTable();for(u8 i=0;i<16;i++)Pool_HideBall(i);
 Pool_DrawHudText_P(0,0,PSTR("A"));Pool_RenderEnd();callback();
 assert(!(memory[bitmap_front*FRAME_STRIDE+COVER_OFFSET+OBJECT_BYTES-2]&64));
 for(u8 y=0;y<8;y++)for(u8 x=0;x<8;x++)assert(pixel(bitmap_front,24+x,y)==((reference_font[0][y]&(128>>x))?8:1));
 puts("Title: all 64 orbit views, complete rack/cue scene, double-size logo pixel oracle, idle sweep and clean HUD exit: PASS");
 assert(gBitmapSpiRetries>0);
 puts("Flat 3D: all 38 compact glyphs, 64 world-mesh camera poses/pockets, full orbit, precision/shot freeze, dirty restoration against full redraw, depth ordering, stripe caps, both buffers, atomic publication and interrupted SPI retry: PASS");
}
