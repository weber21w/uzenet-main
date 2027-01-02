/* Original-size NES artwork on the stock Mode 74 tile scanout.
 * Compose final 8x8 cells once, share identical immutable RAM tiles, and use
 * ROM tiles whenever the completed cell matches. No sprite pixels are scaled,
 * snapped, flickered or dropped to make the tile budget fit. */
#include <avr/pgmspace.h>
#include <string.h>
#include <spiram.h>
#include "../game/renderer.h"
#include "../game/assets.h"
#include "../game/audio.h"
#include "../game/merge.h"
volatile u8 stock_peak_tiles,stock_render_error,stock_snapped;
volatile u8 stock_view,stock_view_height,stock_physical_lines,stock_focus;
volatile s16 stock_camera_x,stock_camera_y;
static u8 palette[16],used[2],camera_ready;
static u16 source_tags[3];
typedef char RowTypesFit[(3+3*(STOCK_SCANLINES-STOCK_VIEW_HEIGHT)<=0x40)?1:-1];
volatile u8 stock_game_saved;

#define MAP ((u8 *)M74_VRAM_OFF)
#ifdef QBERT_STOCK_HOST
extern u8 stock_test_rows[160],stock_test_work[256],stock_test_ram[35][32],stock_row_types[32],stock_test_padded[48];
#define ROWS stock_test_rows
#define WORK ((u8 *)&qbert)
#define PADDED stock_test_padded
#define RAMTILE(bank,i) ((bank)?(u8 *)&qbert+256+(u16)(i)*32:stock_test_ram[i])
#else
#define ROWS ((u8 *)0x0d00)
#define WORK ((u8 *)0x0100)
#define PADDED ((u8 *)0x0d60)
#define RAMTILE(bank,i) ((u8 *)((bank)?0x0200+(u16)(i)*32:STOCK_RAM_TILE_BASE+(u16)(i)*32))
extern u8 stock_row_types[32];
#endif
/* Compose uses the first 256 bytes of the fully saved game. Unlike the
 * palette buffer, this scratch remains valid if a video interrupt arrives. */
#define HASHES (WORK)
#define DEST (WORK+68)
#define SOURCE(slot) ((slot)<2?WORK+100+(u8)(slot)*48:PADDED)
#define SOURCE_NEXT WORK[67]
#define DIRTY (WORK+196)

typedef struct __attribute__((packed)) {u8 x,y;u16 grid;u8 width,height,flags;} ActorImage;
#define BEHIND(a) ((a)->flags>>7)
#define AX(a) ((s16)(a)->x-32)
#define AY(a) ((s16)(a)->y-64)
static u8 TileId(u8 bank,u8 slot){return 192+(bank?8:5)+slot;}
static void SaveGame(void){if(!stock_game_saved){SpiRamWriteFrom(1,0xc000,&qbert,sizeof(qbert));stock_game_saved=1;}}
void StockRestoreGame(void){if(stock_game_saved){SpiRamReadInto(1,0xc000,&qbert,sizeof(qbert));stock_game_saved=0;}}
static u8 Glyph(u8 c){if(c>='a'&&c<='z')c-=32;return c>=32&&c<96?pgm_read_byte((const u8 *)(STOCK_FONT_INDEX+c-32)):0;}
static void Text(u8 x,u8 y,const char *s){if(y>=stock_view_height/8)return;while(*s&&x<STOCK_VIEW_TILES)MAP[(u16)y*STOCK_VIEW_TILES+x++]=Glyph(*s++);}
static void Flash(u8 x,u8 y,const char *s){if(y>=stock_view_height/8)return;u8 c;while((c=pgm_read_byte(s++))&&x<STOCK_VIEW_TILES)MAP[(u16)y*STOCK_VIEW_TILES+x++]=Glyph(c);}
#define Label(x,y,s) Flash(x,y,PSTR(s))
static void Number(u8 x,u8 y,u32 n){char b[7];u8 at=6;b[at]=0;do{b[--at]='0'+n%10;n/=10;}while(n&&at);Text(x,y,b+at);}
static void Rows(u8 height){
 stock_view_height=height;u8 at=2,previous=0;ROWS[0]=ROWS[1]=0;
 for(u8 line=1;line<stock_physical_lines;line++){
  u8 logical=(u16)line*height/stock_physical_lines;
  if(logical!=previous+1){ROWS[at++]=line;ROWS[at++]=logical;ROWS[at++]=0;}
  previous=logical;
 }
 ROWS[at]=255;
}
void StockSetView(u8 view){(void)view;stock_view=0;stock_physical_lines=STOCK_SCANLINES;Rows(STOCK_VIEW_HEIGHT);SetRenderingParameters(20+(224-stock_physical_lines)/2,stock_physical_lines);camera_ready=0;}
void StockSetFocus(u8 player){stock_focus=player<=2?player:0;camera_ready=0;}
void StockVideoInit(void){
 m74_config=0;StockSetView(0);memcpy_P(palette,(const void *)STOCK_PALETTE,16);
 memset(stock_row_types,0,32);m74_rows=0x0d00;m74_tdesc=(u16)stock_row_types;m74_tidx=STOCK_ASSET_BASE+0x40;m74_pal=(u16)palette;
}
static u8 Image(ActorImage *a,u8 id,s16 x,s16 y,u8 behind){
 if(!id||id>=STOCK_FRAME_COUNT)return 0;
 const u8 *p=(const u8 *)(STOCK_FRAME_TABLE+(u16)id*7);
 a->grid=STOCK_FRAME_GRID+pgm_read_word(p)*2;
 a->width=pgm_read_byte(p+4);a->height=pgm_read_byte(p+5);a->flags=id|(behind?128:0);
 x+=(s8)pgm_read_byte(p+2);y+=(s8)pgm_read_byte(p+3);
 if(x>=STOCK_VIEW_WIDTH||x+a->width<=0||y>=stock_view_height||y+a->height<=0)return 0;
 a->x=x+32;a->y=y+64;
 return 1;
}
static u8 Live(u8 i){u8 phase=qbert.zp[0x53+i];return phase<5||phase>=12;}
static u8 Visible(u8 i){return qbert.objects[0x10+i]&&qbert.objects[0x10+i]<STOCK_FRAME_COUNT&&!(i<2&&qbert.invulnerable[i]&&(qbert.frame&1));}
static s16 Limit(s16 v,s16 hi){return v<0?0:v>hi?hi:v;}
static void Camera(void){
 s16 left=0,right=0,top=0,bottom=0;u8 players=0;
 for(u8 i=0;i<2;i++){
  if(!Live(i)||(stock_focus&&stock_focus!=i+1))continue;
  s16 x=(s16)qbert.objects[0x80+i]-16,y=qbert.objects[0x70+i];
  if(!players||x<left)left=x;if(!players||x>right)right=x;
  if(!players||y<top)top=y;if(!players||y>bottom)bottom=y;players++;
 }
 if(!players){for(u8 i=0;i<2;i++)if(Live(i)){left=right=(s16)qbert.objects[0x80+i]-16;top=bottom=qbert.objects[0x70+i];players=1;break;}}
 s16 x=players?(left+right)/2:144,y=players?(top+bottom)/2:56;
 s16 wantx=Limit(x-STOCK_VIEW_WIDTH/2,256-STOCK_VIEW_WIDTH)&~7,wanty=Limit(y-(stock_view_height+16)/2,224-stock_view_height)&~7;
 if(!camera_ready){stock_camera_x=wantx;stock_camera_y=wanty;camera_ready=1;}
 else{
  if(x-stock_camera_x<STOCK_VIEW_WIDTH/2-24)stock_camera_x=Limit(x-(STOCK_VIEW_WIDTH/2-24),256-STOCK_VIEW_WIDTH)&~7;
  else if(x-stock_camera_x>STOCK_VIEW_WIDTH/2+24)stock_camera_x=(Limit(x-(STOCK_VIEW_WIDTH/2+24),256-STOCK_VIEW_WIDTH)+7)&~7;
  s16 upper=stock_view_height/2-8,lower=stock_view_height/2+24;
  if(y-stock_camera_y<upper)stock_camera_y=Limit(y-upper,224-stock_view_height)&~7;
  else if(y-stock_camera_y>lower)stock_camera_y=(Limit(y-lower,224-stock_view_height)+7)&~7;
 }
}
static void Board(void){
 u8 maximum=NesInitialColour();
 for(u8 cell=0;cell<56;cell++)if(qbert.level[cell]&128){
  s16 xx=(s16)NesRom(0xc87a+(cell&15))-stock_camera_x,yy=(cell/8)*24+48-stock_camera_y;
  u8 remaining=qbert.level[cell]&3,colour=remaining<=maximum?maximum-remaining:0;if(colour>2)colour=2;
  if(xx+32<=0||xx>=STOCK_VIEW_WIDTH||yy+32<=8||yy>=stock_view_height)continue;
  u8 left=xx<0?(-xx)>>3:0,top=yy<8?(8-yy)>>3:0;
  u8 right=xx+32>STOCK_VIEW_WIDTH?(STOCK_VIEW_WIDTH-xx)>>3:4,bottom=yy+32>stock_view_height?(stock_view_height-yy)>>3:4;
  for(u8 py=top;py<bottom;py++){
   u8 *tile=MAP+((yy>>3)+py)*STOCK_VIEW_TILES+(xx>>3)+left;
   for(u8 px=left;px<right;px++,tile++){
    u8 op=pgm_read_byte((const u8 *)(STOCK_CUBE_OPS+(py*4+px)*3+colour));
    u8 target=255;
    if(!*tile)target=pgm_read_byte((const u8 *)(STOCK_COMBINE+op));
    else{u8 first=pgm_read_byte((const u8 *)(STOCK_COMBINE_OFFSETS+*tile)),last=pgm_read_byte((const u8 *)(STOCK_COMBINE_OFFSETS+*tile+1));
     for(u8 at=first;at<last;at++)if(pgm_read_byte((const u8 *)(STOCK_COMBINE_PAIRS+(u16)at*2))==op){target=pgm_read_byte((const u8 *)(STOCK_COMBINE_PAIRS+(u16)at*2+1));break;}}
    if(target==255){stock_render_error=2;return;}*tile=target;
   }
  }
 }
}
static u8 Hash(const u8 *p){u8 h=0;for(u8 i=0;i<32;i++)h=((h<<1)|(h>>7))^p[i];return h;}
static u8 RomMatch(u8 hash){
 u8 lo=0,hi=STOCK_TILES;
 while(lo<hi){u8 mid=lo+(hi-lo)/2,h=pgm_read_byte((const u8 *)(STOCK_ROM_HASHES+(u16)mid*2));if(h<hash)lo=mid+1;else hi=mid;}
 while(lo<STOCK_TILES&&pgm_read_byte((const u8 *)(STOCK_ROM_HASHES+(u16)lo*2))==hash){
  u8 id=pgm_read_byte((const u8 *)(STOCK_ROM_HASHES+(u16)lo*2+1));
  if(!memcmp_P(DEST,(const void *)(STOCK_TILE_BASE+(u16)id*32),32))return id;
  lo++;
 }
 return 255;
}
static u8 Intern(u8 bank){
 u8 hash=Hash(DEST),id=RomMatch(hash);if(id!=255)return id;
 for(u8 i=0;i<used[bank];i++)if(HASHES[(bank?35:0)+i]==hash&&!memcmp(DEST,RAMTILE(bank,i),32))return TileId(bank,i);
 if(used[bank]==(bank?32:35))return 255;
 if(bank)SaveGame();
 memcpy(RAMTILE(bank,used[bank]),DEST,32);HASHES[(bank?35:0)+used[bank]]=hash;id=TileId(bank,used[bank]++);
 if(used[0]+used[1]>stock_peak_tiles)stock_peak_tiles=used[0]+used[1];return id;
}
static void Mark(const ActorImage *a){
 s16 left=AX(a)<0?0:AX(a),top=AY(a)<0?0:AY(a),right=AX(a)+a->width,bottom=AY(a)+a->height;
 if(right>STOCK_VIEW_WIDTH)right=STOCK_VIEW_WIDTH;if(bottom>stock_view_height)bottom=stock_view_height;
 if(left>=right||top>=bottom)return;
 for(u8 y=top/8;y<=(bottom-1)/8;y++)for(u8 x=left/8;x<=(right-1)/8;x++){u16 at=(u16)y*STOCK_VIEW_TILES+x;DIRTY[at>>3]|=1<<(at&7);}
}
static void Piece(const ActorImage *a,u8 cellx,u8 celly,u8 gx,u8 gy,u8 background){
 u16 entry=pgm_read_word((const u16 *)(a->grid+((u16)gy*((a->width+7)/8)+gx)*2));if(entry==65535)return;
 u8 slot=0;while(slot<3&&source_tags[slot]!=entry)slot++;
 u8 *pixels;
 if(slot==3){
  slot=SOURCE_NEXT;if(++SOURCE_NEXT==3)SOURCE_NEXT=0;pixels=SOURCE(slot);u16 index=entry&32767;
  if(index<STOCK_ROM_SPRITES)memcpy_P(pixels,(const void *)(STOCK_TILE_BASE+(u16)(STOCK_ROM_SPRITE_FIRST+index)*32),32);
  else SpiRamReadInto(1,index*32,pixels,32);
  /* Expand backwards in place. Sentinels permit odd-nibble shifts at either
   * edge. Cache the finished rows, including the original horizontal flip. */
  for(u8 row=8;row--;){
   u8 *out=pixels+row*6,*in=pixels+row*4;
   u8 b0=in[0],b1=in[1],b2=in[2],b3=in[3];out[0]=out[5]=0;
   if(entry&32768){out[1]=(b3<<4)|(b3>>4);out[2]=(b2<<4)|(b2>>4);out[3]=(b1<<4)|(b1>>4);out[4]=(b0<<4)|(b0>>4);}
   else{out[1]=b0;out[2]=b1;out[3]=b2;out[4]=b3;}
  }
  source_tags[slot]=entry;
 }else pixels=SOURCE(slot);
 u8 x=a->x+gx*8,y=a->y+gy*8;
 u8 top=celly>y?celly-y:0,bottom=celly+8-y;if(bottom>8)bottom=8;
 u8 first=x>cellx?(x-cellx)/2:0,last=x+8<cellx+8?(x+9-cellx)/2:4;
 s8 source_index=((cellx-x)>>1)+first;u8 flags=((cellx-x)&1)|(BEHIND(a)&&background?2:0);
 u8 off=(y+top-celly)*4+first;
 StockMergeRoi(DEST+off,pixels+top*6+1+source_index,(const u8 *)(STOCK_TILE_BASE+(u16)background*32+off),bottom-top,last-first,flags);

}
static u8 ComposeCell(const ActorImage *const *actors,u8 count,u8 x,u8 y,u8 background,u8 bank){
 if(background>=STOCK_BOARD_TILES)return background; /* HUD stays in front. */
 memcpy_P(DEST,(const void *)(STOCK_TILE_BASE+(u16)background*32),32);
 for(u8 i=0;i<count;i++){
  const ActorImage *a=actors[i];u8 ax=a->x,ay=a->y;if(ax>=x+8||ax+a->width<=x)continue;
  u8 left=x>ax?(x-ax)/8:0,top=y>ay?(y-ay)/8:0;
  /* A sole, aligned sprite on blank background is already a finished ROM
   * cell. Use its exact original pixels without preparing or hashing it. */
  if(count==1&&!background&&!((x-ax)&7)&&!((y-ay)&7)){
   u16 entry=pgm_read_word((const u16 *)(a->grid+((u16)top*((a->width+7)/8)+left)*2));
   if(entry==65535)return 0;
   if(entry<STOCK_ROM_SPRITES)return STOCK_ROM_SPRITE_FIRST+entry;
  }
  u8 right=(u8)(x+7-ax)>>3,bottom=(u8)(y+7-ay)>>3,cols=(a->width+7)/8;
  if(right>=cols)right=cols-1;u8 rows=(a->height+7)/8;if(bottom>=rows)bottom=rows-1;
  for(u8 gy=top;gy<=bottom;gy++)for(u8 gx=left;gx<=right;gx++)Piece(a,x,y,gx,gy,background);
 }
 return Intern(bank);
}
static void Compose(const ActorImage *actors,u8 count){
 SaveGame();used[0]=used[1]=0;for(u8 i=0;i<3;i++)source_tags[i]=65535;SOURCE_NEXT=0;memset(stock_row_types,0,32);memset(DIRTY,0,24);for(u8 i=0;i<count;i++)Mark(actors+i);
 for(u8 row=1;row<stock_view_height/8;row++){
  u8 background[STOCK_VIEW_TILES];memcpy(background,MAP+(u16)row*STOCK_VIEW_TILES,STOCK_VIEW_TILES);
  const ActorImage *row_actors[16];u8 row_count=0;u8 row_y=row*8+64;
  for(u8 i=0;i<count;i++)if(actors[i].y<row_y+8&&actors[i].y+actors[i].height>row_y)row_actors[row_count++]=actors+i;
  u8 done=0;
  for(u8 attempt=0;attempt<2;attempt++){
   u8 bank=attempt^((35-used[0])<(32-used[1])),before=used[bank];
   for(u8 col=0;col<STOCK_VIEW_TILES;col++){
    u16 at=(u16)row*STOCK_VIEW_TILES+col;u8 id=background[col];
    if(DIRTY[at>>3]&(1<<(at&7)))id=ComposeCell(row_actors,row_count,col*8+32,row_y,id,bank);
    if(id==255)break;MAP[at]=id;
    if(col==STOCK_VIEW_TILES-1)done=1;
   }
   if(done){stock_row_types[row]=bank?5:0;break;}
   used[bank]=before;
  }
  if(!done){stock_render_error=1;return;}
 }
}
static void Indicators(void){
 for(u8 i=0;i<2;i++)if(Live(i)){
  s16 x=(s16)qbert.objects[0x80+i]-16-stock_camera_x,y=(s16)qbert.objects[0x70+i]-stock_camera_y;
  u8 tx=x<8?0:x>STOCK_VIEW_WIDTH-16?STOCK_VIEW_TILES-2:x/8,ty=y<16?1:y>=stock_view_height-8?stock_view_height/8-1:y/8;
  if(x<8)Flash(0,ty,i?PSTR("<2"):PSTR("<1"));
  else if(x>STOCK_VIEW_WIDTH-8)Flash(STOCK_VIEW_TILES-2,ty,i?PSTR("2>"):PSTR("1>"));
  else if(y<24)Flash(tx,1,i?PSTR("2^"):PSTR("1^"));
  else if(y>stock_view_height-8)Flash(tx,stock_view_height/8-1,i?PSTR("2V"):PSTR("1V"));
 }
}
void StockMenu(u8 mode,u8 selection){
 StockRestoreGame();memset(MAP,0,288);memcpy_P(palette,(const void *)STOCK_PALETTE,16);
 Label(5,0,"QBERT NES CO-OP");Label(6,1,"START LEVEL");Number(18,1,mode+1);
 Label(7,4,"LOCAL PAIR");Label(7,5,"UZENET ONLINE");Label(5,selection?5:4,">");
#ifdef __AVR__
 if(nes_audio_error){Label(4,6,"SD/AUDIO ERROR");Number(18,6,nes_audio_error);}
#endif
 Label(4,7,"A START  B LEVEL");
 ActorImage actors[2];Image(actors,1,64,32,0);Image(actors+1,9,128,32,0);Compose(actors,2);
 m74_config=M74_CFG_RAM_TDESC|M74_CFG_RAM_PALETTE|M74_CFG_ENABLE;
}
void StockLobby(u8 error){
 StockRestoreGame();memset(stock_row_types,0,32);memset(MAP,0,288);Label(5,1,"UZENET CO-OP");
 if(error){Label(3,3,"NETWORK ERROR");Number(18,3,error);Label(6,5,"START RETRY");}
 else Label(4,4,"WAITING FOR TEAM");Label(9,7,"B BACK");m74_config=M74_CFG_RAM_TDESC|M74_CFG_RAM_PALETTE|M74_CFG_ENABLE;
}
void StockDraw(void){
 memset(MAP,0,288);Camera();palette[0]=0;memcpy_P(palette+1,(const void *)(STOCK_LEVEL_PALETTES+(qbert.zp[0x49]/4%9)*3),3);Board();
 ActorImage actors[16];u8 count=0,order[16],ordered=0;
 for(u8 i=0;i<16;i++)if(Visible(i)){u8 at=ordered++;while(at&&qbert.objects[0x60+order[at-1]]>qbert.objects[0x60+i]){order[at]=order[at-1];at--;}order[at]=i;}
 for(u8 n=0;n<ordered;n++){u8 i=order[n];s16 x=(s16)qbert.objects[0x80+i]-16-stock_camera_x;
  if(i<2&&qbert.objects[0x80]==qbert.objects[0x81]&&qbert.objects[0x60]==qbert.objects[0x61])x+=i?4:-4;
  if(Image(actors+count,qbert.objects[0x10+i],x,(s16)qbert.objects[0x60+i]-stock_camera_y,!!(qbert.objects[0x40+i]&32)))count++;}
 Label(0,0,"SC");Number(3,0,NesScore()*10);Label(14,0,"L");Number(15,0,qbert.zp[0x4c]);Label(18,0,"LV");Number(20,0,qbert.zp[0x49]/4+1);Label(21,0,"-");Number(22,0,qbert.zp[0x49]%4+1);
 Indicators();
 if(qbert.phase==3)Label(4,stock_view_height/8-2,"TEAM WINS!");
 else if(qbert.fault){Label(2,stock_view_height/8-2,"NES CORE ERROR");Number(8,stock_view_height/8-1,qbert.fault);}
 else if(qbert.phase==2)Label(4,stock_view_height/8-2,"GAME OVER");
 else if(qbert.zp[0x34]>=7&&qbert.zp[0x34]<=10)Label(3,stock_view_height/8-2,"ROUND CLEAR");
 Compose(actors,count);
 m74_config=M74_CFG_RAM_TDESC|M74_CFG_RAM_PALETTE|M74_CFG_ENABLE;
}
