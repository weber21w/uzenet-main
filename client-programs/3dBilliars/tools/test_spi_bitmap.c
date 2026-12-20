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
#include "reference_flat3d.inc"
static u8 pixel(u8 buffer,u8 x,u8 y){
 u16 base=(u16)buffer*FRAME_STRIDE;
 u16 address;
 if(x<24)address=RIGHT_BYTES+(u16)y*12+(x>>1);else address=(u16)y*84+((x-24)>>1);
 u8 pair=memory[base+address];
 return x&1?pair&15:pair>>4;
}
static void view_input_tests(void){
 camera_pose=4;camera_goal=4;camera_clock=0;host_video_clock=6;
 assert(Pool_ViewInput(BTN_SR|BTN_LEFT)==0 && camera_goal==19);
 Pool_RenderBegin();assert(camera_pose==3);
 Pool_DrawCueStick(40,80,90,2,0);assert(camera_goal==19);
 assert(Pool_ViewInput(BTN_SR|BTN_UP)==0 && camera_goal==20);
 assert(Pool_ViewInput(BTN_SR|BTN_DOWN)==0 && camera_goal==4);
 camera_pose=4;camera_goal=4;camera_drag=0;
 assert(Pool_ViewInput(POOL_MOUSE_PRESENT|POOL_MOUSE_RIGHT)==POOL_MOUSE_PRESENT);
 assert(Pool_ViewInput(POOL_MOUSE_PRESENT)==(POOL_MOUSE_PRESENT|POOL_MOUSE_RIGHT));
 assert(Pool_ViewInput(POOL_MOUSE_PRESENT)==POOL_MOUSE_PRESENT);
 camera_goal=4;
 assert(Pool_ViewInput(POOL_MOUSE_PRESENT|POOL_MOUSE_RIGHT|((u32)32<<16))==POOL_MOUSE_PRESENT);
 assert(camera_goal==24 && (camera_drag&64));
 assert(Pool_ViewInput(POOL_MOUSE_PRESENT)==POOL_MOUSE_PRESENT);
 Pool_DrawCueStick(40,80,0,2,0);assert(camera_goal==24);
 assert(Pool_ViewInput(POOL_MOUSE_PRESENT|POOL_MOUSE_RIGHT|((u32)(u8)-16<<24))==POOL_MOUSE_PRESENT);
 assert(camera_goal==20);Pool_ViewInput(0);
 assert(Pool_ViewInput(POOL_MOUSE_PRESENT|POOL_MOUSE_RIGHT|((u32)16<<24))==POOL_MOUSE_PRESENT);
 assert(camera_goal==4);assert(Pool_ViewInput(0)==0);
 assert(Pool_ViewInput(POOL_MOUSE_BUTTONS)==POOL_MOUSE_BUTTONS);
 camera_goal=132;
 assert(Pool_ViewInput(BTN_SR|BTN_LEFT)==(BTN_SR|BTN_LEFT));
 camera_goal=4;bitmap_physics=1;
 assert(Pool_ViewInput(POOL_MOUSE_RIGHT|((u32)12<<16))==(POOL_MOUSE_RIGHT|((u32)12<<16)));
 bitmap_physics=0;camera_goal=132;camera_pose=4;
 puts("Camera input: independent manual view, centering/auto, mouse drag, preserved click/pause and inactive-state passthrough: PASS");
}
int main(void){
 memset(memory+0x8000,0xa5,0x1000);
 Pool_RenderInit();
 /* Check every cached pixel against the independent polygon raster. */
 for(u8 pose=0;pose<9;pose++)for(u8 y=32;y<128;y++)for(u8 x=0;x<192;x++){
  s16 source=x-((s16)(pose-4)*(y-73))/16;
  u8 expected=1;
  if(source>=0 && source<192){u8 pair=reference_table[(u16)(y-32)*96+(source>>1)];expected=source&1?pair&15:pair>>4;}
  unsigned long base=pose<3?0x9000UL+(unsigned long)pose*0x2400:65536UL+(unsigned long)(pose-3)*0x2400;
  u8 pair=memory[base+(u16)(y-32)*96+(x>>1)];
  assert((x&1?pair&15:pair>>4)==expected);
 }
 view_input_tests();
 for(unsigned long i=0x8000;i<0x9000;i++)assert(memory[i]==0xa5);
 memset(vram,POOL_TILE_BASE+POOL_TILE_HUD,sizeof vram);
 for(u8 glyph=0;glyph<38;glyph++){
  Pool_RenderBegin();vram[0]=POOL_TILE_BASE+POOL_FONT_TILE_BASE+glyph;
  Pool_RenderEnd();callback();
  for(u8 y=0;y<8;y++)for(u8 x=0;x<8;x++)
   assert(pixel(bitmap_front,x,y)==((reference_font[glyph][y]&(128>>x))?8:1));
 }
 Pool_DrawTable();
 for(u8 yy=5;yy<15;yy++)for(u8 xx=1;xx<23;xx++)vram[yy*24+xx]=POOL_TILE_BASE+POOL_TILE_HUD;
 Pool_RenderBegin();Pool_DrawGhostCue(0,24,40,8);
 assert(overlay_stage[0].x==24 && overlay_stage[0].y==40);
 Pool_DrawAimDot(172,12,4);assert(overlay_stage[1].x==172 && overlay_stage[1].y==12);
 Pool_RenderBegin();Pool_DrawTable();
 s16 x,y;project(0,0,&x,&y);assert(x==38 && y==38);
 project(176,80,&x,&y);assert(x==168 && y==112);
 /* Both the baked and live camera put each pocket well on black. */
 static const s16 centers[6][2]={{-4,-4},{88,-4},{180,-4},{-4,84},{88,84},{180,84}};
 for(camera_pose=0;camera_pose<9;camera_pose++)for(u8 i=0;i<6;i++){
  project(centers[i][0],centers[i][1],&x,&y);flat_background(y,0,192);
  u8 pair=bitmap_pixels[x>>1];assert((x&1?pair&15:pair>>4)==0);
 }
 camera_pose=4;
 /* Parallax is depth-dependent, rather than translating the entire image. */
 camera_pose=0;project(88,0,&x,&y);s16 far_left=x;
 project(88,80,&x,&y);s16 near_left=x;
 camera_pose=8;project(88,0,&x,&y);assert(x<far_left);
 project(88,80,&x,&y);assert(x>near_left);
 camera_pose=4;camera_goal=132;camera_clock=0;host_video_clock=0;
 Pool_RenderBegin();Pool_DrawCueStick(40,80,5,2,0);
 host_video_clock=6;Pool_RenderBegin();assert(camera_pose==4);
 Pool_DrawCueStick(40,80,90,2,0);host_video_clock=12;Pool_RenderBegin();assert(camera_pose==3);
 camera_goal=0;host_video_clock=18;Pool_RenderBegin();assert(camera_pose==2);
 Pool_DrawCueStick(40,80,90,2,1);assert(camera_pose==3); /* cancel a due step at stroke start */
 host_video_clock=24;Pool_RenderBegin();assert(camera_pose==3);
 camera_goal=0;Pool_BitmapPhysicsBackground(1);host_video_clock=30;Pool_RenderBegin();assert(camera_pose==3);
 Pool_BitmapPhysicsBackground(0);camera_goal=132;camera_pose=4;
 static u8 reference[FRAME_BYTES];
 for(u8 frame=0;frame<80;frame++){
  camera_pose=frame%9;
  Pool_RenderBegin();Pool_DrawTable();Pool_BitmapPhysicsBackground(frame!=37);
  Pool_DrawHudText_P(0,0,frame&1?PSTR("PLAYER ONE"):PSTR("OPEN"));
  for(u8 i=0;i<16;i++){
   Pool_LoadBallFrame4bpp(i,i>=9?BALL_STRIPE:(i==8?BALL_EIGHT:(i?BALL_SOLID:BALL_CUE)),i,frame%32,8,frame%9?8:2+(i%3)*2);
   Pool_StampBallBlock(i,12+((i*11+frame)%156),40+((i*13+frame)%64),8);
  }
  if(frame&1)Pool_DrawAimDot(37,75,4);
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
 camera_pose=4;
 /* Stable faceted stripe caps remain visible without animation flicker. */
 Pool_RenderBegin();Pool_DrawTable();for(u8 i=0;i<16;i++)Pool_HideBall(i);
 Pool_LoadBallFrame4bpp(1,BALL_STRIPE,9,0,8,8);Pool_StampBallBlock(1,88,100,8);
 Pool_RenderEnd();callback();u8 white=0,colored=0;
 for(u8 yy=bitmap_balls[1].y;yy<bitmap_balls[1].y+8;yy++)for(u8 xx=bitmap_balls[1].x;xx<bitmap_balls[1].x+8;xx++){
  u8 c=pixel(bitmap_front,xx,yy);white+=c==8;colored+=c==9;
 }
 assert(white>=2 && colored>=2);
 /* A six-pixel sphere remains six pixels tall, including its shaded base. */
 Pool_RenderBegin();Pool_DrawTable();for(u8 i=0;i<16;i++)Pool_HideBall(i);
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
 Pool_RenderBegin();Pool_DrawTable();for(u8 i=0;i<16;i++)Pool_HideBall(i);
 bitmap_balls[1]=(struct BitmapBall){80,70,(6<<4)|1};
 bitmap_balls[0]=(struct BitmapBall){80,72,(6<<4)|2};
 Pool_RenderEnd();callback();assert(pixel(bitmap_front,82,74)==10);
 for(u8 i=0;i<3;i++){Pool_RenderEnd();if(bitmap_pending)callback();}
 u16 stable_count=gBitmapFrames;
 for(u8 i=0;i<20;i++){Pool_RenderEnd();assert(!bitmap_pending&&gBitmapFrames==stable_count);}
 /* Title pixels and the RAM scanout margin are checked independently. */
 Pool_BitmapPhysicsBackground(0);camera_goal=132;camera_pose=4;
 static const char logo[]="BILLIARDS";
 for(u8 pose=0;pose<9;pose++){
  camera_pose=pose;Pool_RenderBegin();Pool_DrawTable();Pool_DrawTitleMenu(pose%5,2);
  for(u8 i=0;i<16;i++)Pool_HideBall(i);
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
 u16 poses=0;camera_pose=4;camera_clock=0;host_video_clock=0;
 for(u8 i=0;i<40;i++){
  host_video_clock+=12;Pool_RenderBegin();Pool_DrawTitleMenu(0,1);poses|=1U<<camera_pose;
 }
 assert(poses==511);
 Pool_RenderBegin();Pool_DrawTable();for(u8 i=0;i<16;i++)Pool_HideBall(i);
 Pool_DrawHudText_P(0,0,PSTR("A"));Pool_RenderEnd();callback();
 assert(!(memory[bitmap_front*FRAME_STRIDE+COVER_OFFSET+OBJECT_BYTES-2]&64));
 for(u8 y=0;y<8;y++)for(u8 x=0;x<8;x++)assert(pixel(bitmap_front,24+x,y)==((reference_font[0][y]&(128>>x))?8:1));
 puts("Title: all nine views, complete rack/cue scene, double-size logo pixel oracle, idle sweep and clean HUD exit: PASS");
 assert(gBitmapSpiRetries>0);
 puts("Flat 3D: all 38 compact glyphs, nine SPI camera poses/pockets, parallax, precision/shot freeze, dirty restoration against full redraw, depth ordering, stripe caps, both buffers, atomic publication and interrupted SPI retry: PASS");
}
