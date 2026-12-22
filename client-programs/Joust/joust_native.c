/* Native Mode 13 integration; FRAME_LINES may trim the bottom lava row. */
#include "joust7800_game.h"
#include "joust7800_consts.h"
#include "joust7800_view.h"
#include "joust7800_ram.h"
#include "joust_uzebox_assets.h"
#include "joust_uzebox_input.h"
#include "joust_frontend.h"
#include "joust_net.h"
#include "joust_audio.h"
#include "joust_prediction.h"
#include "joust_chat.h"
#include "uzebox.h"
#include <avr/pgmspace.h>
#include <string.h>
#if EXTENDED_PALETTE != 1 || MAX_PALETTE_COLORS != 15
#error Native palette workspace requires the 15-colour extended palette
#endif

#define JOUST_UZEBOX_ASSET_PROGMEM PROGMEM
#include "joust_native_asset_banks.h"

extern u8 joust_native_cell_count;
#define sprite_count joust_native_cell_count
extern u8 joust_native_rotation;
#define rotation joust_native_rotation
/* The admission stop flag needs one bit; share its other seven bits with the
 * tile count instead of spending another byte at the SRAM/stack boundary. */
extern volatile u8 joust_native_planned_tiles;
#define tile_count (joust_native_sprite_overflow & 127u)
extern u16 joust_native_admitted_birds;
#define admitted_birds joust_native_admitted_birds
u8 joust_native_tile_scratch[(JOUST_VIEW_TILE_COLUMNS * SCREEN_TILES_V + 7u) / 8u] __attribute__((used,externally_visible));
#define tile_map joust_native_tile_scratch
extern volatile u8 joust_native_compositor_busy;
extern volatile u8 joust_native_prepare_stage;
extern void ProcessSprites(void);
extern u8 free_tile_index;
extern u8 ram_tiles[];
extern const u8 PaletteExtendedToStandardTable[] PROGMEM;
extern const u8 PaletteStandardToExtendedTable[] PROGMEM;
u8 JoustBlankLinesRemaining(void) __attribute__((used,externally_visible));
#define BlankLinesRemaining JoustBlankLinesRemaining
#if WITH_UZENET
extern u8 *JoustBorrowWorkspace(void);
#if !defined(__AVR__) || defined(JOUST_C_NET_WORKSPACE_REFERENCE)
u8 *JoustNet_Workspace(void){return JoustBorrowWorkspace();}
#endif
static u8 command_limit(void){return joust_frontend_mode==JPAUSE?MAX_SPRITES-4u:MAX_SPRITES;}
#else
#define command_limit() MAX_SPRITES
#endif

extern volatile u8 joust_native_rejected[3];
extern volatile u8 joust_native_blit_count;
extern u8 planned_blits;
extern u16 planned_work;
extern volatile u8 joust_native_sprite_overflow;
#if defined(JOUST_C_RENDER_REFERENCE)
static u8 CompositorLines(u16 work,u8 tiles,u8 blits){
 /* Setup, active destination blends and fresh background copies all matter.
  * Constants include interrupt overhead and are checked against AVR timing. */
 return (u8)((work+blits+tiles+7u)/8u+3u
#if JOUST_SAMPLE_AUDIO
 +4u /* Additional foreground time spent in the 242-cycle audio ISR. */
#endif
 );
}
#else
extern u8 JoustCompositorLines(u16 work,u8 tiles,u8 blits);
#define CompositorLines JoustCompositorLines
#endif
extern void JoustPackScoreRow(const u8 *,u8);
extern void JoustBuildScoreBitmap(void);
extern void JoustLavaEdge(u8,u8,u8);
#if !defined(JOUST_C_RENDER_REFERENCE)
typedef char JoustBackgroundVisitorLayout[(JOUST_VIEW_TILE_GLYPH_BASE==160 &&
 JOUST_UZEBOX_TILE_GLYPH_BASE==32 && JOUST_VIEW_TILE_ROM_BASE==23 &&
 JOUST_UZEBOX_TILE_ROM_BASE==96 && JOUST_NATIVE_BG_REMAP_GAP==9)?1:-1];
extern u8 JoustMapBackground(u8);
extern void JoustPutBackgroundTile(void *,u8,u8,u8);
extern void JoustPutBackgroundSpan(void *,u8,u8,u8,u8);
extern void JoustMarkBackgroundTile(void *,u8,u8,u8);
#define map_background JoustMapBackground
#define put_tile JoustPutBackgroundTile
#define put_span JoustPutBackgroundSpan
#define mark_background JoustMarkBackgroundTile
#else
static u8 map_background(u8 tile){
 if(tile>=JOUST_VIEW_TILE_GLYPH_BASE)tile=JOUST_UZEBOX_TILE_GLYPH_BASE+tile-JOUST_VIEW_TILE_GLYPH_BASE;
 else if(tile>=JOUST_VIEW_TILE_ROM_BASE)tile+=JOUST_UZEBOX_TILE_ROM_BASE-JOUST_VIEW_TILE_ROM_BASE-JOUST_NATIVE_BG_REMAP_GAP;
 return pgm_read_byte(&JoustUzeboxTileBankBgRemap[tile]);
}
static void put_tile(void *context,u8 x,u8 y,u8 tile){
 (void)context;if(y>=SCREEN_TILES_V)return;
 if(tile>=0xE0u){JoustLavaEdge(x,y,tile&7u);return;}
 u8 mapped=map_background(tile);
 if(mapped&128u){
  const u8 *recipe=JoustNativeBgPatches[mapped&127u];
  u8 slot=free_tile_index++;
  extern void JoustPatchBackground(u8,const u8 *);
  JoustPatchBackground(slot,recipe);
  mapped=slot;
 }else mapped|=128u;
 vram[(u16)y*20+x]=mapped;
}
static void put_span(void *context,u8 x0,u8 x1,u8 y,u8 tile){
 (void)context;if(y<SCREEN_TILES_V)memset(&vram[(u16)y*20+x0],map_background(tile)|128u,x1-x0+1u);
}
static void mark_background(void *context,u8 x,u8 y,u8 tile){
 (void)context;
 if(y<SCREEN_TILES_V && (tile>=0xE0u || (map_background(tile)&128u))){
  u16 cell=(u16)y*20+x;tile_map[cell>>3]|=1u<<(cell&7);
 }
}
#endif
extern void JoustMarkShakeSpan(void *,u8,u8,u8,s8);
#define mark_shake JoustMarkShakeSpan

#if !defined(JOUST_C_PREPARE_VIEW_REFERENCE) && JOUST_DIRECT_OBJECTS
extern void JoustSeedBackground(void);
#else
__attribute__((noinline,used,externally_visible)) void JoustSeedBackground(void){JoustView_VisitBackgroundPatches(mark_background,NULL);JoustView_VisitShakeSpans(mark_shake,NULL);}
#endif
#define seed_background JoustSeedBackground
extern void JoustShiftTile(u8 *,const u8 *,u8);
#if !defined(JOUST_C_RENDER_REFERENCE)
extern void JoustShiftBackground(void *,u8,u8,u8,s8);
#define shift_background JoustShiftBackground
#else
static void shift_background(void *context,u8 left,u8 right,u8 row,s8 shift){
 (void)context;
 for(u8 n=0;n<=right-left;n++){
  u8 x=shift>0?right-n:left+n;
  u16 cell=(u16)row*20+x;
  u8 tile=vram[cell],neighbor=(shift>0?x==0:x==19)?128:vram[cell+(shift>0?-1:1)];
  const u8 *edge=(neighbor&128)?JoustUzeboxTileBankBg+(u16)(neighbor&127)*32:ram_tiles+(u16)neighbor*32;
  if(shift>0)edge+=3;
  if(tile&128){tile=free_tile_index++;CopyTileToRam(vram[cell]&127,tile);vram[cell]=tile;}
  u8 *out=ram_tiles+(u16)tile*32;
  JoustShiftTile(out,edge,((neighbor&128)?0:1)|(shift>0?2:0));
 }
}
#endif
/* Command flag bits 2..5 select nonempty destination quadrants. */
#include "tools/native_mode13_coverage.h"
extern u8 JoustSpriteCoverage(u8,u8,u8,u8,u8);
#if !defined(JOUST_C_RENDER_REFERENCE)
typedef char JoustCommandLayout[(sizeof(JoustViewSprite)==9 && offsetof(JoustViewSprite,flags)==8 &&
 sizeof(JoustPreviewPose)==5 && offsetof(JoustPreviewPose,tile)==4 && sizeof(struct SpriteStruct)==4 &&
 SPRITE_FLIP_X==1 && JoustViewSprite_Flame==8 && Direction_Left==255)?1:-1];
extern u8 JoustAppendCells(const JoustViewSprite *,u8,const JoustPreviewPose *);
#define append_cells JoustAppendCells
#else
static u8 append_cells(const JoustViewSprite *sprite,u8 count,const JoustPreviewPose *preview){
 /* Write a candidate into the unused command tail; admit whole objects. */
 u32 descriptor=JoustUzebox_SpriteDescriptor(sprite->sprite_id);
 u8 bank=(u8)(descriptor>>8);
 if(!bank)return count;
 u8 frame=(preview?preview->tile:sprite->tile_id)-(u8)descriptor;
 u8 tile=(u8)(descriptor>>16)+frame*(u8)(descriptor>>24);bank--;
 if(bank!=3)tile-=0x20;
 const u8 *remap=(const u8 *)pgm_read_word(&JoustNativeSpriteRemaps[bank]);
 const u8 *work=(const u8 *)pgm_read_word(&JoustNativeWork[bank]);
 u8 flags=sprite->flags;
 if(preview)flags=(flags&~JoustViewSpriteFlag_FlipX)|(preview->direction==Direction_Left?JoustViewSpriteFlag_FlipX:0);
 u8 base_x=preview?(u8)(preview->x-32):sprite->x;
 u8 base_y=preview?(preview->y>=16?preview->y-16:0):sprite->y;
 u8 cols=(sprite->w+7)>>3,rows=(sprite->h+7)>>3,flip=flags&JoustViewSpriteFlag_FlipX;
 for(u8 row=0;row<rows;row++)for(u8 col=0;col<cols;col++){
  u8 mapped=pgm_read_byte(remap+(u8)(tile+row*cols+col));if(mapped==255)continue;
  u8 x=base_x+(bank==0?(flip?-(s8)(col*8):col*8):(flip?cols-1-col:col)*8),y=base_y+row*8;
  if((x>=160 && x<248) || y>=FRAME_LINES)continue;
  u8 mask=JoustSpriteCoverage(bank,mapped,x,y,flip);if(!mask)continue;
  if(count>=command_limit())return 255;
  u8 cost=pgm_read_byte(work+mapped);
  planned_work+=(cost&31)+((x&1)?(cost>>5)-2:0)+2;
  u8 tint=flags&JoustViewSpriteFlag_PaletteTintMask;
  u8 special=tint || sprite->type==JoustViewSprite_Flame || sprite->type==JoustViewSprite_SpawnFeet;
  if(special)planned_work+=tint && sprite->type!=JoustViewSprite_SpawnFeet?12:20;
  sprites[count].x=x;sprites[count].y=y;sprites[count].tileIndex=mapped|tint;
  sprites[count].flags=(bank<<6)|mask|(flip?SPRITE_FLIP_X:0)|(special?2:0);count++;
 }
 return count;
}
#endif
extern u16 JoustMarkCellsAndBlits(const void *,u8,u8 *);
static u16 mark_cells(u8 first,u8 end){return JoustMarkCellsAndBlits(sprites+first,end-first,tile_map);}
#if !defined(JOUST_C_RENDER_REFERENCE)
extern void JoustAdmitSprite(u8,u8,u8,u16);
#define admit_sprite JoustAdmitSprite
#else
static void admit_sprite(u8 type,u8 object_index,u8 end,u16 before_work){
 if(end==255){
  planned_work=before_work;joust_native_rejected[0]++;return;
 }
 if(end==sprite_count)return;
 u16 admission=mark_cells(sprite_count,end);
 u8 added=(u8)admission,blits=planned_blits+(u8)(admission>>8),reason=255;
 if(tile_count+added>RAM_TILES_COUNT)reason=1;
 /* The next interval also services input/NMI, then builds the background.
  * Reserve their combined cost, including sync interrupt entry/exit. */
 else if(CompositorLines(planned_work,tile_count+added,blits)+23u>262u-FRAME_LINES)reason=2;
 if(reason!=255){
  /* Recover accepted occupancy without another SRAM-sized bitmap. */
  planned_work=before_work;joust_native_rejected[reason]++;
  memset(tile_map,0,sizeof(tile_map));
  seed_background();
  mark_cells(0,sprite_count);
  if(reason==2)joust_native_sprite_overflow|=128;return;
 }
 sprite_count=end;joust_native_sprite_overflow=(joust_native_sprite_overflow&128u)|(tile_count+added);planned_blits=blits;
 if(type==JoustViewSprite_Bird)admitted_birds|=1u<<object_index;
 }
#endif
#if !defined(JOUST_C_RENDER_REFERENCE)
extern void JoustPutSprite(void *,const JoustViewSprite *);
#define put_sprite JoustPutSprite
#else
static void put_sprite(void *context,const JoustViewSprite *sprite){
 const JoustPreviewPose *preview=context;
 if(sprite->type!=JoustViewSprite_Bird || !preview || preview->slot!=sprite->object_index)preview=NULL;
 if(joust_frontend_mode==JPAUSE && (sprite->type==JoustViewSprite_Bird || sprite->type==JoustViewSprite_Rider || sprite->type==JoustViewSprite_Pterry))return;
 if(sprite->type==JoustViewSprite_Rider && sprite->object_index<10)return;
 u16 before_work=planned_work;
 u8 end=append_cells(sprite,sprite_count,preview);
 if(sprite->type==JoustViewSprite_Bird && JoustObjectFlag(GameObjectAlive,sprite->object_index) && end!=255){
  u8 obj=sprite->object_index,direction=preview?preview->direction:JoustObjectFlag(GameObjectDirection,obj);
  u8 x=(preview?preview->x:RP(GameObjectXCoordHi)[obj])+direction,y=preview?preview->y:RP(GameObjectYCoordHi)[obj];
  JoustViewSprite rider;
  if(RP(GameObjectState)[obj]==State_Invincible){
   rider.type=JoustViewSprite_SpawnFeet;rider.object_index=obj;rider.sprite_id=JoustViewSpriteId_SpawnFeet;
   rider.tile_id=0xC0+(obj<2?obj:2);rider.x=sprite->x+(JoustObjectFlag(GameObjectDirection,obj)==Direction_Right);rider.y=y>=5?y-5:0;
   rider.w=8;rider.h=8;rider.flags=sprite->flags;end=append_cells(&rider,end,NULL);
   if(end==255){planned_work=before_work;joust_native_rejected[0]++;return;}
  }
  rider.type=JoustViewSprite_Rider;rider.object_index=obj;
  rider.sprite_id=obj==0?JoustViewSpriteId_Player0Rider:obj==1?JoustViewSpriteId_Player1Rider:JoustViewSpriteId_EnemyRider;
  rider.tile_id=0x40+(RP(ObjectBirdLevelAndType)[obj]&7);
  rider.x=x-32;rider.y=y>=15?y-15:0;
  rider.w=8;rider.h=8;rider.flags=sprite->flags;
  if(preview)rider.flags=(rider.flags&~JoustViewSpriteFlag_FlipX)|(direction==Direction_Left?JoustViewSpriteFlag_FlipX:0);
  /* The rider normally uses palette 3 while the body uses palette 5/6.
   * Only the phases explicitly switching it to the body's palette tint it. */
  if(RP(RiderObjectPaletteAndWidth)[obj]!=RP(BirdObjectPaletteAndWidth)[obj])rider.flags&=~JoustViewSpriteFlag_PaletteTintMask;
  end=append_cells(&rider,end,NULL);
 }
 admit_sprite(sprite->type,sprite->object_index,end,before_work);
}

#endif
#if JOUST_DIRECT_OBJECTS
extern bool JoustSpriteRoom(void *);
#define sprite_room JoustSpriteRoom
#include "tools/native_object_plan.h"
#endif

#if !defined(JOUST_C_TICK_REFERENCE)
typedef char JoustTickInputLayout[(sizeof(InputState)==4 && offsetof(InputState,swcha)==0 && offsetof(InputState,p0_fire)==1 && offsetof(InputState,p1_fire)==2 && offsetof(InputState,console_switches)==3)?1:-1];
extern void joust_native_tick(void);
#else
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
	JoustScores_Observe();Frame();JoustScores_Observe();
}

#endif

#if defined(JOUST_C_OBJECT_CONTROL_REFERENCE)
bool JoustSpriteRoom(void *context)
{
	(void)context;
	/* Leave time for a candidate's coverage tests and occupancy rollback. */
	if(BlankLinesRemaining()<12u){joust_native_sprite_overflow|=128u;joust_native_rejected[2]++;}
	return !(joust_native_sprite_overflow & 128u) && sprite_count < 254u;
}
#endif

#if !defined(JOUST_C_PREPARE_VIEW_REFERENCE) && JOUST_DIRECT_OBJECTS
typedef char JoustPrepareModeLayout[(JGAME==2 && JPAUSE==3 && JDEMO==5)?1:-1];
extern void joust_native_build_view(void);
#else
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
	#if JOUST_DIRECT_OBJECTS
    JoustObjectPlanReset();
#endif
    if(JoustFrontend_Title())return;
#if JOUST_DIRECT_OBJECTS
    JoustPlanObjects();
#else
	seed_background();
	/* Only foreground owns this byte; publish the seeded occupancy once. */
	extern u8 JoustCountBackgroundCells(const u8 *,u8);
	joust_native_sprite_overflow=JoustCountBackgroundCells(tile_map,sizeof(tile_map));
	planned_work=tile_count*8u;
 JoustPreviewPose preview;JoustPreview_Build(&preview);
 JoustView_VisitSpriteCommands(put_sprite, &preview, rotation++, sprite_room);
	for(u8 i=sprite_count;i<command_limit();i++)sprites[i].x=OFF_SCREEN;
#endif
}

#endif

#if !defined(JOUST_C_TIMING_REFERENCE) && JOUST_DIRECT_OBJECTS
extern void JoustWaitFreshVsync(void);
#define WaitFreshVsync JoustWaitFreshVsync
#else
static void WaitFreshVsync(void)
{
	/* A boundary reached during composition belongs to that old field.
	 * Start the next update from a genuinely fresh end-of-scanout boundary. */
	ClearVsyncFlag();
	while(!GetVsyncFlag()){
#if JOUST_DIRECT_OBJECTS
 if(joust_native_stream_phase!=2)
#endif
 JoustNet_Pump();JoustAudio_Service();}
	ClearVsyncFlag();
}

#endif

#if defined(JOUST_C_TIMING_REFERENCE) || !JOUST_DIRECT_OBJECTS
u8 JoustBlankLinesRemaining(void)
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

#endif

#if !defined(JOUST_C_COMPOSITOR_WINDOW_REFERENCE) && !defined(JOUST_C_RENDER_REFERENCE) && !defined(JOUST_C_TIMING_REFERENCE) && JOUST_DIRECT_OBJECTS
extern void JoustWaitCompositorWindow(void);
#define WaitForCompositorWindow JoustWaitCompositorWindow
#else
static void WaitForCompositorWindow(void)
{
	/* One source cell can touch four destinations. Reserve pixel work,
	 * background copies, and sync-interrupt overhead before starting it. */
	u8 need = CompositorLines(planned_work, tile_count, planned_blits);
	if(GetVsyncFlag() || BlankLinesRemaining() < need){ WaitFreshVsync(); }
}

#endif

/* The title owns 45 logo tiles and three independently phased border tiles. */
#include "joust_title.h"
extern const u8 PaletteStandardToExtendedTable[] PROGMEM;
extern u8 ram_tiles[];
/* Network names use only existing flash glyphs; no dynamic font tiles. */
#if defined(JOUST_C_MAIN_REFERENCE) || !JOUST_DIRECT_OBJECTS
static void DrawTitleArt(void){
#if RAM_TILES_COUNT >= 48
 extern void JoustDrawTitleArt(void);
 JoustDrawTitleArt();
#endif
}

#endif

/* Keep the tile callback constant while LTO compiles the C menu painter. */
typedef char JoustRenderModeABI[(JTITLE==0 && JGAME==2 && JPAUSE==3)?1:-1];
#if defined(JOUST_C_MENU_DRAW_REFERENCE)
__attribute__((noinline,used,externally_visible)) void JoustNativeDrawFrontend(void){
 JoustFrontend_Draw(put_tile);
}
#endif

int main(void)
{
	#if defined(JOUST_C_MAIN_REFERENCE) || !JOUST_DIRECT_OBJECTS
	u8 title_palette_active=0;
#endif
	SetTileTable((const char *)JoustUzeboxTileBankBg);
	SetSpritesTileBank(0u, (const char *)JoustUzeboxTileBankActors);
	SetSpritesTileBank(1u, (const char *)JoustUzeboxTileBankRidersEggs);
	SetSpritesTileBank(2u, (const char *)JoustUzeboxTileBankLargeEffects);
	SetSpritesTileBank(3u, (const char *)JoustUzeboxTileBankHud);
	SetPalette(JoustUzeboxMode13Palette, JOUST_UZEBOX_GENERATED_MODE13_COLOR_COUNT);
	JoustAudio_Init();
#if JOUST_SAMPLE_AUDIO
	/* The startup bar temporarily uses the first four palette entries. */
	SetPalette(JoustUzeboxMode13Palette, JOUST_UZEBOX_GENERATED_MODE13_COLOR_COUNT);
	if(joust_audio_status!=0){
	 JoustFrontend_BootError(put_tile);
	 WaitVsync(120);
	 memset(vram,128u,VRAM_SIZE);
	}
#endif
	/* The boot-only audio status shares this byte until gameplay starts. */
	rotation=0;
	ColdInit();
	JoustNet_Init();
	WaitFreshVsync();
	#if !defined(JOUST_C_MAIN_REFERENCE) && JOUST_DIRECT_OBJECTS
	extern void JoustNativeRun(void) __attribute__((noreturn));
	JoustNativeRun();
	#else
	for(;;){
		JoustAudio_Service();
		/* Logic field: retain the preceding completed RAM-tile image. */
		joust_native_prepare_stage = 1u;
		joust_native_tick();
		joust_native_prepare_stage = 2u;
		/* Preparing commands does not touch the retained VRAM/RAM image. */
		if(BlankLinesRemaining()<8u)WaitFreshVsync();
		joust_native_build_view();
#if JOUST_DIRECT_OBJECTS
        joust_native_stream_phase=2; /* Keep the admitted world stable until drawn. */
#endif
		joust_native_prepare_stage = 4u;
		JoustBuildScoreBitmap();
		WaitFreshVsync();
		/* Blit field: sample input/service timers at 60 Hz, but spend this
		 * blanking interval preparing the next 30 Hz image, without logic. */
		if(!JoustNet_Playing()){UzeboxInput_ReadAndApply();NmiProcessNormalGame();}
		joust_native_prepare_stage = 3u;
		/* Recovery must precede any write to the retained image. */
		WaitForCompositorWindow();
        JoustChat_Frame();
		memset(vram, 128u, VRAM_SIZE);
		/* The detailed title has its own palette; restore all game inks on exit. */
		/* The SD score screen borrows title pixels, invalidating the logo.
         * VRAM is already black before a new logo is decoded, so transitions
         * can cross a field without exposing partially rebuilt title pixels. */
		if(joust_frontend_mode==JTITLE){
			if(title_palette_active!=1){
				SetPalette(TitlePalette,15);
				if(!title_palette_active){extern void JoustDecodeTitle(void);JoustDecodeTitle();}
				title_palette_active=1;
			}
		}else{
			if(title_palette_active==1)SetPalette(JoustUzeboxMode13Palette,15);
			title_palette_active=0;
		}
		free_tile_index=0;
		if(!JoustFrontend_Title()){
			JoustView_VisitBackground(put_tile,NULL);
			JoustView_VisitShakeSpans(shift_background,NULL);
			JoustPackScoreRow(RP(HudDisplayStringBuffer),R8(PlayerCount));
		}
		if(joust_frontend_mode!=JGAME)JoustFrontend_Draw(put_tile);
		if(joust_frontend_mode==JTITLE)DrawTitleArt();
		joust_native_prepare_stage = 0u;
		/* Like MegaBomber, start blitting as soon as the view is ready.
		 * If preparation already crossed scanout, recover a full blank interval. */
		joust_native_compositor_busy = 128u;
		ProcessSprites();
		/* Keep menu glyphs above the remaining frozen effects. */
		if(joust_frontend_mode==JPAUSE || joust_frontend_mode==JGAME)JoustFrontend_Draw(put_tile);
		JoustBuildScoreBitmap();
		joust_native_compositor_busy = 0u;
#if JOUST_DIRECT_OBJECTS
        joust_native_stream_phase=0;
#endif
		joust_native_prepare_stage = 5u;
		WaitFreshVsync();
	}
	#endif
}

