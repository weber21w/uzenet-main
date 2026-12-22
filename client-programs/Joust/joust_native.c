/* Native Mode 13 integration; FRAME_LINES may trim the bottom lava row. */
#include "joust7800_game.h"
#include "joust7800_consts.h"
#include "joust7800_view.h"
#include "joust7800_ram.h"
#include "joust_uzebox_assets.h"
#include "joust_uzebox_input.h"
#include "joust_frontend.h"
#include "joust_net.h"
#include "uzebox.h"
#include <avr/pgmspace.h>
#include <string.h>

#define JOUST_UZEBOX_ASSET_PROGMEM PROGMEM
#include "joust_native_asset_banks.h"

u8 joust_native_cell_count __attribute__((used, externally_visible));
#define sprite_count joust_native_cell_count
static u8 rotation;
/* The admission stop flag needs one bit; share its other seven bits with the
 * tile count instead of spending another byte at the SRAM/stack boundary. */
extern volatile u8 joust_native_planned_tiles __attribute__((alias("joust_native_sprite_overflow"),used,externally_visible));
#define tile_count (joust_native_sprite_overflow & 127u)
u16 joust_native_admitted_birds __attribute__((used, externally_visible));
#define admitted_birds joust_native_admitted_birds
u8 joust_native_tile_scratch[(JOUST_VIEW_TILE_COLUMNS * SCREEN_TILES_V + 7u) / 8u];
#define tile_map joust_native_tile_scratch
volatile u8 joust_native_compositor_busy;
volatile u8 joust_native_prepare_stage;
extern void ProcessSprites(void);
extern void CopyTileToRam(unsigned char romTile, unsigned char ramTile);
extern u8 free_tile_index;
extern u8 ram_tiles[];
extern const u8 PaletteExtendedToStandardTable[] PROGMEM;
extern const u8 PaletteStandardToExtendedTable[] PROGMEM;
static u8 BlankLinesRemaining(void);
#if WITH_UZENET
u8 *JoustNet_Workspace(void){return (u8 *)sprites;}
static u8 command_limit(void){return joust_frontend_mode==JPAUSE?MAX_SPRITES-4u:MAX_SPRITES;}
#else
#define command_limit() MAX_SPRITES
#endif

volatile u8 joust_native_rejected[3];
volatile u8 joust_native_blit_count;
static u8 planned_blits;
static u16 planned_work;
volatile u8 joust_native_sprite_overflow;
static u8 CompositorLines(u16 work,u8 tiles,u8 blits){
 /* Setup, active destination blends and fresh background copies all matter.
  * Constants include interrupt overhead and are checked against AVR timing. */
 return (u8)((work+blits+tiles+7u)/8u+3u);
}
static u8 map_background(u8 tile){
 if(tile>=JOUST_VIEW_TILE_GLYPH_BASE)tile=JOUST_UZEBOX_TILE_GLYPH_BASE+tile-JOUST_VIEW_TILE_GLYPH_BASE;
 else if(tile>=JOUST_VIEW_TILE_ROM_BASE)tile+=JOUST_UZEBOX_TILE_ROM_BASE-JOUST_VIEW_TILE_ROM_BASE-15u;
 return pgm_read_byte(&JoustUzeboxTileBankBgRemap[tile]);
}
static void put_tile(void *context,u8 x,u8 y,u8 tile){
 (void)context;if(y>=SCREEN_TILES_V)return;
 u8 mapped=map_background(tile);
 if(mapped&128u){
  const u8 *recipe=JoustNativeBgPatches[mapped&127u];
  u8 base=pgm_read_byte(recipe),slot=free_tile_index++;
  CopyTileToRam(base&127u,slot);
  for(u8 row=0;row<3;row++)for(u8 pair=0;pair<4;pair++){
   u8 *out=ram_tiles+(u16)slot*32+row*4+pair;
   u8 original=pgm_read_byte(PaletteExtendedToStandardTable+*out),lo=original&15,hi=original>>4;
   if(base&128u){
    u8 color=pgm_read_byte(recipe+1);
    if(lo==JOUST_BG_GREY)lo=color;
    if(hi==JOUST_BG_GREY)hi=color;
   }else{
    u8 mask=pgm_read_byte(recipe+row+1)>>(pair*2);
    if(lo==0 || lo==JOUST_BG_GOLD)lo=mask&1?JOUST_BG_GOLD:0;
    if(hi==0 || hi==JOUST_BG_GOLD)hi=mask&2?JOUST_BG_GOLD:0;
   }
   *out=pgm_read_byte(PaletteStandardToExtendedTable+(lo|(hi<<4)));
  }
  mapped=slot;
 }else mapped|=128u;
 vram[(u16)y*20+x]=mapped;
}
static void put_span(void *context,u8 x0,u8 x1,u8 y,u8 tile){
 (void)context;if(y<SCREEN_TILES_V)memset(&vram[(u16)y*20+x0],map_background(tile)|128u,x1-x0+1u);
}
static void mark_background(void *context,u8 x,u8 y,u8 tile){
 (void)context;
 if(y<SCREEN_TILES_V && (map_background(tile)&128u)){
  u16 cell=(u16)y*20+x;tile_map[cell>>3]|=1u<<(cell&7);
 }
}
static void seed_background(void){JoustView_VisitBackgroundPatches(mark_background,NULL);}
/* Command flag bits 2..5 select nonempty destination quadrants. */
#include "tools/native_mode13_coverage.h"
static u8 coverage(u8 bank,u8 tile,u8 x,u8 y,u8 flip){
 const u8 *src=(const u8 *)pgm_read_word(&JoustNativeCoverage[bank])+(u16)tile*8;
 u8 bits=JoustCoverageMask(src,x&7,y&7,flip);
 if((x>>3)==19)bits&=(u8)~0x28u;
 if(x>=248)bits&=(u8)~0x14u;
 if((y>>3)==SCREEN_TILES_V-1)bits&=(u8)~0x30u;
 /* The black score band stays above every world object. */
 u8 col=x>>3,mask=0,row=y>>3;
 if(col>=2u && col<=17u)mask|=4u;
 if(col>=1u && col<=16u)mask|=8u;
 if(row==21u)bits&=(u8)~mask;
 if(row==20u)bits&=(u8)~(mask<<2);
 return bits;
}
static u8 append_cells(const JoustViewSprite *sprite,u8 count){
 /* Write a candidate into the unused command tail; admit whole objects. */
 JoustUzeboxSpriteAsset asset;
 if(!JoustUzebox_LoadSpriteAsset(sprite->sprite_id,&asset))return count;
 u8 frame=sprite->tile_id-asset.view_tile_start;
 u8 tile=asset.tile_start+frame*asset.frame_stride,bank=asset.tile_bank-1;
 if(bank!=3)tile-=0x20;
 const u8 *remap=(const u8 *)pgm_read_word(&JoustNativeSpriteRemaps[bank]);
 const u8 *work=(const u8 *)pgm_read_word(&JoustNativeWork[bank]);
 u8 cols=(sprite->w+7)>>3,rows=(sprite->h+7)>>3,flip=sprite->flags&JoustViewSpriteFlag_FlipX;
 for(u8 row=0;row<rows;row++)for(u8 col=0;col<cols;col++){
  u8 mapped=pgm_read_byte(remap+(u8)(tile+row*cols+col));if(mapped==255)continue;
  u8 x=sprite->x+(bank==0?(flip?-(s8)(col*8):col*8):(flip?cols-1-col:col)*8),y=sprite->y+row*8;
  if((x>=160 && x<248) || y>=FRAME_LINES)continue;
  u8 mask=coverage(bank,mapped,x,y,flip);if(!mask)continue;
  if(count>=command_limit())return 255;
  u8 cost=pgm_read_byte(work+mapped);
  planned_work+=(cost&31)+((x&1)?(cost>>5)-2:0)+2;
  u8 tint=sprite->flags&JoustViewSpriteFlag_PaletteTintMask;
  u8 special=tint || sprite->type==JoustViewSprite_Flame;
  if(special)planned_work+=tint?32:40;
  sprites[count].x=x;sprites[count].y=y;sprites[count].tileIndex=mapped|tint;
  sprites[count].flags=(bank<<6)|mask|(flip?SPRITE_FLIP_X:0)|(special?2:0);count++;
 }
 return count;
}
static u8 mark_cells(u8 first,u8 end){
 u8 added=0;
 for(u8 n=first;n<end;n++){
  u16 pos=(u16)(sprites[n].y>>3)*20+(sprites[n].x>>3);
  if(sprites[n].x>=248)pos-=32;
  for(u8 q=0;q<4;q++)if(sprites[n].flags&(4u<<q)){
   u16 cell=pos+(q&1)+((q&2)?20:0);u8 bit=1u<<(cell&7);
   if(!(tile_map[cell>>3]&bit)){tile_map[cell>>3]|=bit;added++;}
  }
 }
 return added;
}
static void put_sprite(void *context,const JoustViewSprite *sprite){
 (void)context;
 if(joust_frontend_mode==JPAUSE && (sprite->type==JoustViewSprite_Bird || sprite->type==JoustViewSprite_Rider || sprite->type==JoustViewSprite_Pterry))return;
 if(sprite->type==JoustViewSprite_Rider && sprite->object_index<10)return;
 u16 before_work=planned_work;
 u8 end=append_cells(sprite,sprite_count);
 if(sprite->type==JoustViewSprite_Bird && RP(GameObjectAlive)[sprite->object_index] && end!=255){
  u8 obj=sprite->object_index,x=RP(GameObjectXCoordHi)[obj]+RP(GameObjectDirection)[obj],y=RP(GameObjectYCoordHi)[obj];
  JoustViewSprite rider;
  if(RP(GameObjectState)[obj]==State_Invincible){
   rider.type=JoustViewSprite_SpawnFeet;rider.object_index=obj;rider.sprite_id=JoustViewSpriteId_SpawnFeet;
   rider.tile_id=0xC0+(obj<2?obj:2);rider.x=sprite->x+(RP(GameObjectDirection)[obj]==Direction_Right);rider.y=y>=5?y-5:0;
   rider.w=8;rider.h=8;rider.flags=sprite->flags;end=append_cells(&rider,end);
   if(end==255){planned_work=before_work;joust_native_rejected[0]++;return;}
  }
  rider.type=JoustViewSprite_Rider;rider.object_index=obj;
  rider.sprite_id=obj==0?JoustViewSpriteId_Player0Rider:obj==1?JoustViewSpriteId_Player1Rider:JoustViewSpriteId_EnemyRider;
  rider.tile_id=0x40+(RP(ObjectBirdLevelAndType)[obj]&7);
  rider.x=x-32;rider.y=y>=15?y-15:0;
  rider.w=8;rider.h=8;rider.flags=sprite->flags;
  /* The rider normally uses palette 3 while the body uses palette 5/6.
   * Only the phases explicitly switching it to the body's palette tint it. */
  if(RP(RiderObjectPaletteAndWidth)[obj]!=RP(BirdObjectPaletteAndWidth)[obj])rider.flags&=~JoustViewSpriteFlag_PaletteTintMask;
  end=append_cells(&rider,end);
 }
 if(end==255){
  planned_work=before_work;joust_native_rejected[0]++;return;
 }
 if(end==sprite_count)return;
 u8 blits=planned_blits;
 for(u8 n=sprite_count;n<end;n++)for(u8 q=0;q<4;q++)if(sprites[n].flags&(4u<<q))blits++;
 u8 added=mark_cells(sprite_count,end),reason=255;
 if(tile_count+added>RAM_TILES_COUNT)reason=1;
 /* The next interval also services input/NMI, then builds the background.
  * Reserve their combined cost, including sync interrupt entry/exit. */
 else if(CompositorLines(planned_work,tile_count+added,blits)+22u>262u-FRAME_LINES)reason=2;
 if(reason!=255){
  /* Recover accepted occupancy without another SRAM-sized bitmap. */
  planned_work=before_work;joust_native_rejected[reason]++;
  memset(tile_map,0,sizeof(tile_map));
  seed_background();
  mark_cells(0,sprite_count);
  if(reason==2)joust_native_sprite_overflow|=128;return;
 }
 sprite_count=end;joust_native_sprite_overflow=(joust_native_sprite_overflow&128u)|(tile_count+added);planned_blits=blits;
 if(sprite->type==JoustViewSprite_Bird)admitted_birds|=1u<<sprite->object_index;
}

__attribute__((noinline, used, externally_visible)) void joust_native_tick(void)
{
	if(JoustNet_Playing()){
	 u8 p0,p1;
	 if(!JoustNet_Inputs(joust_buttons[0],&p0,&p1))return;
	 joust_pressed[0]=p0&~joust_buttons[0];joust_pressed[1]=p1&~joust_buttons[1];
	 joust_buttons[0]=p0;joust_buttons[1]=p1;
	 UzeboxRawInput raw={p0,p1};InputState mapped=UzeboxInput_MapRawTo7800(&raw);
	 Platform_SetInput(&mapped);
	 Frame();NmiProcessNormalGame();JoustNet_Complete();return;
	}
	UzeboxInput_ReadAndApply();
	Frame();
}

static bool sprite_room(void *context)
{
	(void)context;
	/* Leave time for a candidate's coverage tests and occupancy rollback. */
	if(BlankLinesRemaining()<12u){joust_native_sprite_overflow|=128u;joust_native_rejected[2]++;}
	return !(joust_native_sprite_overflow & 128u) && sprite_count < command_limit();
}

__attribute__((noinline, used, externally_visible)) void joust_native_build_view(void)
{
	sprite_count = 0u;
	joust_native_sprite_overflow = 0u;
	admitted_birds = 0u;
	planned_blits=0;
	planned_work=0;
	memset((void *)joust_native_rejected,0,3);
	for(u8 i = 0u; i < sizeof(tile_map); i++){ tile_map[i] = 0u; }
	/* START borrows the otherwise unused command memory while in the lobby. */
	if(JoustFrontend_Title())return;
	seed_background();
	for(u8 n=0;n<sizeof(tile_map);n++)for(u8 bit=0;bit<8;bit++)if(tile_map[n]&(1u<<bit))joust_native_sprite_overflow++;
	planned_work=tile_count*8u;
	JoustView_VisitSpriteCommands(put_sprite, NULL, rotation++, sprite_room);
	for(u8 i=sprite_count;i<command_limit();i++)sprites[i].x=OFF_SCREEN;
}

static void WaitFreshVsync(void)
{
	/* A boundary reached during composition belongs to that old field.
	 * Start the next update from a genuinely fresh end-of-scanout boundary. */
	ClearVsyncFlag();
	while(!GetVsyncFlag()){JoustNet_Pump();}
	ClearVsyncFlag();
}

static u8 BlankLinesRemaining(void)
{
	extern volatile u8 sync_phase, sync_pulse;
	u8 before, after, phase;
	do{
		before = sync_pulse;
		phase = sync_phase;
		after = sync_pulse;
	}while(before != after);
	/* Leave the current, possibly almost exhausted line out of the budget. */
	if(phase == 0u){ return (u8)(before / 2u + FIRST_RENDER_LINE - 1u); }
	if(before > SYNC_HSYNC_PULSES - FIRST_RENDER_LINE){
		return (u8)(before - (SYNC_HSYNC_PULSES - FIRST_RENDER_LINE) - 1u);
	}
	if(before < SYNC_HSYNC_PULSES - FIRST_RENDER_LINE - FRAME_LINES){
		return (u8)(before + 9u + FIRST_RENDER_LINE - 1u);
	}
	return 0u;
}

static void WaitForCompositorWindow(void)
{
	/* One source cell can touch four destinations. Reserve pixel work,
	 * background copies, and sync-interrupt overhead before starting it. */
	u8 need = CompositorLines(planned_work, tile_count, planned_blits);
	if(GetVsyncFlag() || BlankLinesRemaining() < need){ WaitFreshVsync(); }
}

/* The title owns 45 logo tiles and three independently phased border tiles. */
#include "joust_title.h"
extern const u8 PaletteStandardToExtendedTable[] PROGMEM;
extern u8 ram_tiles[];
/* Network names use only existing flash glyphs; no dynamic font tiles. */
static void DrawTitleArt(void){
#if RAM_TILES_COUNT >= 48
 u16 pos=0,out=0;u8 count=0,value=0,repeat=0;
 while(out<TITLE_TILE_COUNT*32u){
  if(!count){
   u8 control=pgm_read_byte(pos<sizeof(TitleBits)?TitleBits+pos:TitleMore+pos-sizeof(TitleBits));pos++;
   repeat=control&128;count=(control&127)+1;
   if(repeat){value=pgm_read_byte(pos<sizeof(TitleBits)?TitleBits+pos:TitleMore+pos-sizeof(TitleBits));pos++;}
  }
  if(!repeat){value=pgm_read_byte(pos<sizeof(TitleBits)?TitleBits+pos:TitleMore+pos-sizeof(TitleBits));pos++;}
  count--;ram_tiles[out++]=pgm_read_byte(TitlePairs+(value>>4));ram_tiles[out++]=pgm_read_byte(TitlePairs+(value&15));
 }
 u8 logo=0;
 for(u8 row=0;row<4;row++)for(u8 col=0;col<12;col++){
  vram[(u16)(row+3)*20+col+4]=((row==0 && col<2) || (row==1 && col==0))?128:logo++;
 }
 SetPaletteColor(6,pgm_read_byte(TitleBorderColors+R8(TitleColorIndex)));
 for(u8 tile=0;tile<3;tile++)for(u8 row=0;row<8;row++){
  u8 phase=row-R8(MenuJoyDebounceTimer)-(tile==1?6:0);
  u8 bits=pgm_read_byte(TitleBorderBits+(phase&7));
  if(tile<2)bits&=252u;
  if(tile==1)bits>>=2;
  for(u8 x=0;x<4;x++){
   u8 pair=((bits&128)?6:0)|((bits&64)?96:0);bits<<=2;
   ram_tiles[(u16)(45+tile)*32+row*4+x]=pgm_read_byte(PaletteStandardToExtendedTable+pair);
  }
 }
 for(u8 row=0;row<SCREEN_TILES_V;row++){vram[(u16)row*20]=45;vram[(u16)row*20+19]=46;}
 for(u8 col=0;col<20;col++)vram[col]=vram[(SCREEN_TILES_V-1)*20+col]=47;
#endif
}

int main(void)
{
	SetTileTable((const char *)JoustUzeboxTileBankBg);
	SetSpritesTileBank(0u, (const char *)JoustUzeboxTileBankActors);
	SetSpritesTileBank(1u, (const char *)JoustUzeboxTileBankRidersEggs);
	SetSpritesTileBank(2u, (const char *)JoustUzeboxTileBankLargeEffects);
	SetSpritesTileBank(3u, (const char *)JoustUzeboxTileBankHud);
	SetPalette(JoustUzeboxMode13Palette, JOUST_UZEBOX_GENERATED_MODE13_COLOR_COUNT);
	ColdInit();
	JoustNet_Init();
	WaitFreshVsync();
	for(;;){
		/* Logic field: retain the preceding completed RAM-tile image. */
		joust_native_prepare_stage = 1u;
		joust_native_tick();
		joust_native_prepare_stage = 2u;
		/* Preparing commands does not touch the retained VRAM/RAM image. */
		joust_native_build_view();
		joust_native_prepare_stage = 4u;
		WaitFreshVsync();
		/* Blit field: sample input/service timers at 60 Hz, but spend this
		 * blanking interval preparing the next 30 Hz image, without logic. */
		if(!JoustNet_Playing()){UzeboxInput_ReadAndApply();NmiProcessNormalGame();}
		joust_native_prepare_stage = 3u;
		/* Recovery must precede any write to the retained image. */
		WaitForCompositorWindow();
		memset(vram, 128u, VRAM_SIZE);
		/* Restore the game palette after the title's private colour cycle. */
		if(joust_frontend_mode!=JTITLE)SetPaletteColor(6,pgm_read_byte(JoustUzeboxMode13Palette+6));
		free_tile_index=0;
		if(!JoustFrontend_Title())JoustView_VisitBackgroundSpans(put_tile,put_span,NULL);
		if(joust_frontend_mode!=JGAME)JoustFrontend_Draw(put_tile);
		if(joust_frontend_mode==JTITLE)DrawTitleArt();
		joust_native_prepare_stage = 0u;
		/* Like MegaBomber, start blitting as soon as the view is ready.
		 * If preparation already crossed scanout, recover a full blank interval. */
		joust_native_compositor_busy = 128u;
		ProcessSprites();
		/* Keep menu glyphs above the remaining frozen effects. */
		if(joust_frontend_mode==JPAUSE || joust_frontend_mode==JGAME)JoustFrontend_Draw(put_tile);
		joust_native_compositor_busy = 0u;
		joust_native_prepare_stage = 5u;
		WaitFreshVsync();
	}
}
