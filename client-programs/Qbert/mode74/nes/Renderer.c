#include <avr/pgmspace.h>
#include <string.h>
#include "../game/renderer.h"
#include "../game/assets.h"
#include "../game/audio.h"
volatile u8 stock_peak_tiles,stock_render_error,stock_snapped;
volatile u8 stock_view,stock_view_height,stock_physical_lines;
static u8 palette[16],used,reserve;
static s16 camera_y;
static const u8 heights[3] PROGMEM={128,112,96};
static const u8 lines[3] PROGMEM={180,160,144};
#define MAP ((u8 *)M74_VRAM_OFF)
#ifdef QBERT_STOCK_HOST
extern u8 stock_test_rows[160],stock_test_scratch[32];
#define ROWS stock_test_rows
#define SCRATCH stock_test_scratch
#else
#define ROWS ((u8 *)0x0d00)
#define SCRATCH ((u8 *)0x0e80)
#endif
static u8 Glyph(u8 c){
 if(c>='a'&&c<='z')c-=32;
 return c>=32&&c<96?pgm_read_byte((const u8 *)(STOCK_FONT_INDEX+c-32)):0;
}
static u8 Sprite(u8 id,u8 part){
 if(part==2)return id>=59&&id<=62?pgm_read_byte((const u8 *)(STOCK_COILY_TAILS+id-59)):255;
 return id<STOCK_FRAME_COUNT?pgm_read_byte((const u8 *)(STOCK_SPRITE_INDEX+(u16)id*2+part)):255;
}
static u8 Metric(u8 id,u8 n){return id<STOCK_FRAME_COUNT?pgm_read_byte((const u8 *)(STOCK_FRAME_METRICS+(u16)id*2+n)):0;}
static u8 Height(u8 id){return ((Metric(id,0)&7)+1)*4;}
static u8 Parts(u8 id){return Sprite(id,2)!=255?3:Sprite(id,1)!=255?2:1;}
static void Text(u8 x,u8 y,const char *s){
    if(y>=stock_view_height/8)return;
    while(*s&&x<18){u8 c=*s++;MAP[(u16)y*18+x++]=Glyph(c);}
}
static void Flash(u8 x,u8 y,const char *s){
    if(y>=stock_view_height/8)return;
    u8 c;while((c=pgm_read_byte(s++))&&x<18){MAP[(u16)y*18+x++]=Glyph(c);}
}
#define Label(x,y,s) Flash(x,y,PSTR(s))
static void Number(u8 x,u8 y,u32 n){char b[7];u8 at=6;b[at]=0;do{b[--at]='0'+n%10;n/=10;}while(n&&at);Text(x,y,b+at);}
static void Rows(u8 height){
    stock_view_height=height;
    u8 at=2,previous=0;ROWS[0]=ROWS[1]=0;
    for(u8 line=1;line<stock_physical_lines;line++){
        u8 logical=(u16)line*height/stock_physical_lines;
        if(logical!=previous+1){ROWS[at++]=line;ROWS[at++]=logical;ROWS[at++]=0;}
        previous=logical;
    }
    ROWS[at]=255;
}
void StockSetView(u8 view){
    stock_view=view%3;stock_physical_lines=pgm_read_byte(lines+stock_view);
    Rows(pgm_read_byte(heights+stock_view));
    SetRenderingParameters(20+(224-stock_physical_lines)/2,stock_physical_lines);
}
void StockVideoInit(void){
    m74_config=0;StockSetView(1);
    memcpy_P(palette,(const void *)STOCK_PALETTE,16);
    m74_config=0;m74_rows=0x0d00;m74_tdesc=STOCK_ASSET_BASE+0x20;m74_tidx=STOCK_ASSET_BASE+0x40;
    m74_pal=(u16)palette;m74_rtmax=32;
}
static u8 Need(s16 x,s16 y,u8 height){
    u8 count=0;
    for(s16 yy=y&~7;yy<y+height;yy+=8)for(s16 xx=x&~7;xx<x+8;xx+=8)
        if(xx>=0&&xx<144&&yy>=0&&yy<128&&MAP[(yy/8)*18+xx/8]<192)count++;
    return count;
}
static u8 MaskAt(s16 x,s16 y){
    if(x<0||x>=144||y<0||y>=stock_view_height)return 0;
    u8 tile=MAP[(y/8)*18+x/8];
    if(tile>=192)tile=((const u8 *)M74_RTLIST_OFF)[(tile-192)*3+2];
    if(tile>=STOCK_BOARD_TILES)return 0;
    u8 b=pgm_read_byte((const u8 *)(STOCK_TILE_BASE+(u16)tile*32+(y&7)*4+((x&7)/2)));
    return (x&1)?b&15:b>>4;
}
static void BlitPart(u8 index,s16 x,s16 y,u8 behind){
    if(index==255||y<=-8||y>=stock_view_height)return;
    u16 source=STOCK_SPRITES+(u16)(index&127)*32;
    u8 flip=index&128,flags=flip?M74_SPR_FLIPX:0;
    if(behind){
        memset(SCRATCH,0,32);
        for(u8 yy=0;yy<8;yy++)for(u8 xx=0;xx<8;xx++){
            u8 sx=flip?7-xx:xx;
            u8 b=pgm_read_byte((const u8 *)(source+yy*4+sx/2));
            u8 c=(sx&1)?b&15:b>>4;
            if(c&&!MaskAt(x+xx,y+yy))SCRATCH[yy*4+xx/2]|=(xx&1)?c:c<<4;
        }
        source=(u16)SCRATCH;flags=M74_SPR_RAM;
    }
    M74_BlitSprite(source,x+8,y+8,flags);
    for(s16 yy=y&~7;yy<y+8;yy+=8)for(s16 xx=x&~7;xx<x+8;xx+=8){
        if(xx<0||xx>=144||yy<0||yy>=128)continue;
        u8 tile=MAP[(yy/8)*18+xx/8];if(tile>=192&&tile-191>used)used=tile-191;
    }
    if(used>stock_peak_tiles)stock_peak_tiles=used;
}
static void Blit(u8 id,s16 x,s16 y,u8 behind){
    u8 parts=Parts(id),height=Height(id);
    reserve=reserve>=parts?reserve-parts:0;
    if(x<=-8||x>=144||y<=-height||y>=stock_view_height)return;
    u8 need=Need(x,y,parts*8);
    if(used+need+reserve>32){x=(x+4)&~7;y=(y+4)&~7;need=Need(x,y,parts*8);stock_snapped++;}
    if(used+need+reserve>32){stock_render_error=1;return;}
    for(u8 part=0;part<parts;part++)BlitPart(Sprite(id,part),x,y+(u16)part*8,behind);
}
/* Preserve NES coordinates/timing in gameplay; this is a presentation transform. */
static s16 ActorY(u8 i){
 s16 row=((s16)qbert.objects[0x70+i]-56)/24;if(row<0)row=0;if(row>6)row=6;
 s16 base=row*12+24;
 return ((s16)qbert.objects[0x60+i]-56)/2+28+(s8)Metric(qbert.objects[0x10+i],1)+((base&~7)-base);
}
static u8 Visible(u8 i){
 u8 id=qbert.objects[0x10+i];if(Sprite(id,0)==255&&Sprite(id,1)==255&&Sprite(id,2)==255)return 0;
 if(i<2&&qbert.invulnerable[i]&&(qbert.frame&1))return 0;
 return 1;
}
static void Camera(void){
 u8 height=pgm_read_byte(heights+stock_view),players=0;s16 top=0,bottom=0,low,high;
 for(u8 i=0;i<2;i++){
  u8 phase=qbert.zp[0x53+i];if(phase>=5&&phase<12)continue;
  s16 y=ActorY(i),base=y+Height(qbert.objects[0x10+i])-8;if(!players||y<top)top=y;if(!players||base>bottom)bottom=base;players++;
 }
 for(;;){low=(bottom+16-height+7)&~7;high=(top-8)&~7;if(!players||low<=high||height==128)break;height+=16;}
 if(height!=stock_view_height)Rows(height);
 camera_y=((112-height)/2)&~7;
 if(players&&low<=high){if(camera_y<low)camera_y=low;if(camera_y>high)camera_y=high;}
}
static void Board(void){
 u8 maximum=NesInitialColour();
 for(u8 cell=0;cell<56;cell++)if(qbert.level[cell]&128){
  s16 xx=NesRom(0xc87a+(cell&15))/2;
  s16 yy=(((cell/8)*12+24)&~7)-camera_y;
  u8 remaining=qbert.level[cell]&3,colour=remaining<=maximum?maximum-remaining:0;if(colour>2)colour=2;
  for(u8 part=0;part<4;part++){
   s16 x=xx+(part&1)*8,y=yy+(part>>1)*8;
   if(x<0||x>=144||y<8||y>=stock_view_height)continue;
   u8 *tile=MAP+(y/8)*18+x/8;
   if(*tile>=STOCK_BOARD_TILES)*tile=0;
   *tile=pgm_read_byte((const u8 *)(STOCK_COMBINE+(u16)*tile*8+(part<2?part*3+colour:part+4)));
  }
 }
}
static void Actor(u8 i){
 u8 id=qbert.objects[0x10+i];
 s16 x=(s16)qbert.objects[0x80+i]/2+8+(s8)(Metric(id,0)>>3)-16,y=ActorY(i)-camera_y;
 if(i<2&&qbert.objects[0x80]==qbert.objects[0x81]&&qbert.objects[0x60]==qbert.objects[0x61])x+=i?2:-2;
 Blit(qbert.objects[0x10+i],x,y,!!(qbert.objects[0x40+i]&32));
}
void StockMenu(u8 mode,u8 selection){
 u8 height=pgm_read_byte(heights+stock_view);if(height!=stock_view_height)Rows(height);
 memset(MAP,0,288);M74_ResReset();used=reserve=0;memcpy_P(palette,(const void *)STOCK_PALETTE,16);
 Label(2,1,"QBERT NES CO-OP");Label(3,3,"START LEVEL");Number(15,3,mode+1);
 Label(3,6,"LOCAL PAIR");Label(3,8,"UZENET ONLINE");Label(1,selection?8:6,">");
#ifdef __AVR__
 if(nes_audio_error){Label(1,10,"SD/AUDIO ERROR");Number(16,10,nes_audio_error);}
#endif
 Label(0,height/8-2,"A START  B LEVEL");Label(0,height/8-1,"L/R VIEW:");
 if(stock_view==0)Label(10,height/8-1,"FULL");else if(stock_view==1)Label(10,height/8-1,"COMPACT");else Label(10,height/8-1,"SHORT");
 Blit(1,44,32,0);Blit(9,92,32,0);m74_config=M74_CFG_RAM_PALETTE|M74_CFG_ENABLE;
}
void StockLobby(u8 error){
 u8 height=pgm_read_byte(heights+stock_view);if(height!=stock_view_height)Rows(height);
 u8 middle=height/16;memset(MAP,0,288);M74_ResReset();
 Label(3,middle-3,"UZENET CO-OP");
 if(error){Label(2,middle-1,"NETWORK ERROR");Number(8,middle+1,error);Label(2,height/8-3,"START RETRY");}
 else Label(1,middle,"WAITING FOR TEAM");
 Label(5,height/8-1,"B BACK");m74_config=M74_CFG_RAM_PALETTE|M74_CFG_ENABLE;
}
void StockDraw(void){
 memset(MAP,0,288);M74_ResReset();used=reserve=0;Camera();
 palette[0]=0;memcpy_P(palette+1,(const void *)(STOCK_LEVEL_PALETTES+(qbert.zp[0x49]/4%9)*3),3);
 Board();
 u8 order[16],count=0;
 for(u8 i=0;i<16;i++)if(Visible(i)){
  reserve+=Parts(qbert.objects[0x10+i]);u8 at=count++;
  while(at&&qbert.objects[0x60+order[at-1]]>qbert.objects[0x60+i]){order[at]=order[at-1];at--;}
  order[at]=i;
 }
 for(u8 i=0;i<count;i++)Actor(order[i]);
 Label(0,0,"P1");Number(3,0,NesScore()*10);Label(10,0,"L");Number(11,0,qbert.zp[0x4c]);
 Number(13,0,qbert.zp[0x49]/4+1);Label(14,0,"-");Number(15,0,qbert.zp[0x49]%4+1);
 if(qbert.phase==3)Label(4,stock_view_height/8-2,"TEAM WINS!");
 else if(qbert.fault){Label(2,stock_view_height/8-2,"NES CORE ERROR");Number(8,stock_view_height/8-1,qbert.fault);}
 else if(qbert.phase==2)Label(4,stock_view_height/8-2,"GAME OVER");
 else if(qbert.zp[0x34]>=7&&qbert.zp[0x34]<=10)Label(3,stock_view_height/8-2,"ROUND CLEAR");

 m74_config=M74_CFG_RAM_PALETTE|M74_CFG_ENABLE;
}
