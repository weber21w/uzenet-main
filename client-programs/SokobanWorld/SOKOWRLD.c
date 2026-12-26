//2010 Lee Weber (D3thAdd3r)
//Released under GPL >= 3.0, do what you will with it.

//Don't have the time to clean this up properly, had to get it done and things went wrong :)
//Both original level packs and solutions are selected at runtime from SOKOWRLD.DAT.



#include <avr/pgmspace.h>
#include <string.h>
#include <uzebox.h>
#include <petitfatfs/pff.h>
#include <stdint.h>

#include "data/tiles.inc"
#include "data/sprites.inc"
#include "data/frames.inc"
#include "pce_audio/pce_audio.h"
#include "soko_coop.h"
/* Authentic PC Engine (HuC6280 PSG) music, SFX & Coprocessor VM live in SOKOWRLD.DAT. */

//////////////RUNTIME EPISODE SELECTION///////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

#define NUMLEVELS 50
#define NUMDEMOS 50
#define SOKOBAN_WORLD_ID 62
#define FIRSTEGYPTLEVEL 10
#define FIRSTCHINALEVEL 20
#define FIRSTSOUTHPOLELEVEL 30
#define FIRSTJAPANLEVEL 40

/* Both stock episodes and both solution packs live in SOKOWRLD.DAT.  One
 * EEPROM block still stores progress for both episodes: episode 0 uses bytes
 * 0..13, episode 1 uses bytes 15..28, matching the old separate builds. */
#define EPISODE_SAVE_OFFSET (episode ? 15u : 0u)

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////




#define TITLEWAITSEC 5

#define TITLEWAITTIME  TITLEWAITSEC*60
#define SCREEN_WIDTH  30*8
#define SCREEN_HEIGHT 28*8



#define NUMTILES 6
#define NUMTILESETS 5
#define NUMTILESPERSET NUMTILES*4
#define NUMSPRITESPERSET 32

#define BLANK  0
#define FLOOR  1
#define TARGET 2
#define BLOCK  3
#define TBLOCK 4
#define WALL	5
#define SOKOSTART 6//not counted

#define LEVELWIDE 15
#define LEVELHIGH 14
#define LEVELSIZE LEVELWIDE*LEVELHIGH
#define LEVELINFOSIZE 1//tile set
#define STOCK_LEVEL_RECORD_SIZE (LEVELINFOSIZE+(LEVELHIGH*8u))

#define MOVELISTSIZE 64//undo/redo where 4 moves/byte (64=256moves)

u8 spritecount;
u8 tileset;

u8 level;
u8 opentargets;
/*
u8 movepos,nummoves;
u8 movelist[MOVELISTSIZE];
*/
u16 moves,pushes;
u16 optimummoves,optimumpushes;
bool levelcompleted,levelparmet;//whether the level has been completed before and the par met
u8 numlevels;

u8 demonum;
bool demoplaying;

bool musicoff = false;//user wants the music off, don't restart it
bool musicplaying = true;//a song is currently playing
bool musicpreference = false;//user has manually set music, don't change this setting from now on
bool graphicspreference = false;
u8	preferredtrack = 0;

unsigned int padstate,oldpadstate;
u16 pad1raw, pad2raw;
#define UP		1
#define DOWN	 2
#define LEFT	 4
#define RIGHT	8
#define MOVE	16
#define PUSH	32

u8 px,py,pstate,poffset;
u8 pframe,pftime;
#define NUMPFRAMES 0
#define PFRAMELENGTH 7

u8 bx,by,bnx,bny;

u8 guistate,gamestate;
bool			 guijuststarted;
u8 cursorpos;
#define GMAINMENU	 1
#define GLEVELSELECT 2
#define GOPTIONS	  3
#define GEDITOR		4
#define GVICTORY	  5
#define GHELP		  6
#define GINGAMEMENU  7
#define GCUSTOMSELECT 8
#define GCOOP         9

#define SCANNINGOPTIMUM 64//we are only running logic to calculate the optimum moves/pushes for a solution. kind of ugly hack.
#define FASTMOVE 128

/*
 * Mouse support intentionally does not use the kernel SNES mouse reader.
 * CONTROLLERS_VSYNC_READ is disabled in the Makefile and FillPad() owns the
 * controller bus using the hardware-verified UzeVBP cadence and button layout.
 */
#define MOUSE_LEFT_MASK      0x0100u
#define MOUSE_RIGHT_MASK     0x0200u
#define MOUSE_CURSOR_TILE    160u
/* Two small editor-only glyphs appended after the 37 title tiles in GameTiles. */
#define EDITOR_LEFT_ARROW_TILE  (TITLESTART+37u)
#define EDITOR_RIGHT_ARROW_TILE (TITLESTART+38u)
#define MOUSE_CURSOR_MAX_X   232u
#define MOUSE_CURSOR_MAX_Y   216u
#define MOUSE_UI_STEP        8
#define MOUSE_PATH_QUEUE_OFF  0u
#define MOUSE_PATH_PARENT_OFF LEVELSIZE
/* BFS needs queue+parent only. Once found, the route is packed in-place into
 * the first ceil(LEVELSIZE/4) bytes at MOUSE_PATH_QUEUE_OFF (2 bits/move). */
#define MOUSE_BFS_BYTES       (LEVELSIZE*2u)
#define MOUSE_ROUTE_BYTES     ((LEVELSIZE+3u)/4u)

/* SD-backed data is appended to the .UZE by packrom.  The program occupies
 * a fixed 60 KiB region after the 512-byte UZE header, so dependency byte 0
 * is at 61952.  The game opens its own .UZE through PFF and only writes inside
 * the dependency's custom-level region; stock levels/solutions stay read-only. */
#define SOKODATA_FILE_NAME       "SOKOWRLD.UZE"
#define SOKODATA_BASE_OFFSET     (512UL+61440UL)
#define SOKODATA_MAGIC0          'S'
#define SOKODATA_MAGIC1          'O'
#define SOKODATA_MAGIC2          'K'
#define SOKODATA_MAGIC3          'O'
#define SOKODATA_VERSION         6u
#define SOKOEDIT_VALID           0xa5u
#define SOKOEDIT_RECORD_VERSION  1u
#define CUSTOM_LEVEL_COUNT       52u
#define CUSTOM_RECORD_SIZE       128u
#define CUSTOM_MAP_OFFSET        16u
#define STOCK_EP1_OFFSET         512UL
#define STOCK_EPISODE_REGION     (12UL*512UL)
#define STOCK_EP2_OFFSET         (STOCK_EP1_OFFSET+STOCK_EPISODE_REGION)
#define SOL_EP1_INDEX_OFFSET     (STOCK_EP2_OFFSET+STOCK_EPISODE_REGION)
#define SOL_EP1_DATA_OFFSET      (SOL_EP1_INDEX_OFFSET+512UL)
#define SOL_EP1_DATA_REGION      (7UL*512UL)
#define SOL_EP2_INDEX_OFFSET     (SOL_EP1_DATA_OFFSET+SOL_EP1_DATA_REGION)
#define SOL_EP2_DATA_OFFSET      (SOL_EP2_INDEX_OFFSET+512UL)
#define SOL_EP2_DATA_REGION      (10UL*512UL)
#define CUSTOM_REGION_OFFSET     (SOL_EP2_DATA_OFFSET+SOL_EP2_DATA_REGION)
#define MUSIC_REGION_OFFSET      (CUSTOM_REGION_OFFSET+(13UL*512UL))
#define CUSTOM_SECTOR_BUFFER_OFF 0u
#define SOLUTION_BUFFER_OFF      0u
#define SOLUTION_BUFFER_SIZE     256u
/* Persistent editor map uses the same packed 14x8-byte format as disk.  It
 * begins immediately after the transient 512-byte PFF sector buffer. */
#define EDITOR_MAP_OFF           512u
#define EDITOR_MAP_BYTES         (LEVELHIGH*8u)
#define EDITOR_BRUSH_PLAYER      6u
#define EDITOR_TOOL_PAINT         0u
#define EDITOR_TOOL_RECT          1u

#define RAM_TILES_FOR_BYTES(n)   (((n)+63u)/64u)
#define SOLUTION_RAM_TILES       RAM_TILES_FOR_BYTES(SOLUTION_BUFFER_SIZE)
#define CUSTOM_SECTOR_RAM_TILES  RAM_TILES_FOR_BYTES(512u)
#define MOUSE_BFS_RAM_TILES      RAM_TILES_FOR_BYTES(MOUSE_BFS_BYTES)
#define MOUSE_ROUTE_RAM_TILES    RAM_TILES_FOR_BYTES(MOUSE_ROUTE_BYTES)
#define EDITOR_RAM_TILES         RAM_TILES_FOR_BYTES(EDITOR_MAP_OFF+EDITOR_MAP_BYTES)
#define INGAME_MENU_RAM_TILES    15u /* old 25-cell restore cache starts at tile 14 */

#if (EDITOR_MAP_OFF+EDITOR_MAP_BYTES) > (RAM_TILES_COUNT*64u)
#error Editor map exceeds RAM tile workspace
#endif
#if EDITOR_MAP_OFF < 512u
#error Editor map overlaps PFF sector scratch
#endif
#if MOUSE_BFS_BYTES > EDITOR_MAP_OFF
#error Mouse BFS scratch overlaps packed editor map
#endif
#if EDITOR_RAM_TILES >= RAM_TILES_COUNT
#error Editor reservation leaves no sprite RAM tiles
#endif

#ifdef __AVR__
#define Wait200nsMouse() asm volatile("lpm\n\tlpm\n\t")
#else
#define Wait200nsMouse() do { } while(0)
#endif

static u8 mousepresent;
static u8 mouseleft, mouseright;
static u8 mouselefthit, mouserighthit;
static u8 mousex = SCREEN_WIDTH/2, mousey = SCREEN_HEIGHT/2;
static s16 mouseuiaccumx, mouseuiaccumy;
static s8 mousedx, mousedy;
static u8 mousepathpos, mousepathlen;
static u8 mousepending, mousependingx, mousependingy;
static u8 mousepushclick;

static FATFS sokofs;
static u8 sokodataready;
static u8 episode;
static u8 custommode;
static u8 customslot;
static u8 customdefaulttileset;
static u8 stockdefaulttileset;
static u8 customtrack;
static u8 editortest;
static u8 editorpx = 255u, editorpy = 255u;
static u8 editorbrush = FLOOR;
static u8 editortileset;
static u8 editormusic; /* 0=follow GFX, 1..5=explicit track */
static u8 editortool;
static u8 editorrectactive, editorrectx, editorrecty;
static u8 editorpreviewvalid, editorpreviewx0, editorpreviewy0, editorpreviewx1, editorpreviewy1;
static u8 editorslot;

u8 tracknum;

u8 outeffectnum;




////////////TODO CLEAN THIS UP!!////////////
extern u8 ram_tiles[];

/* Mode 3's sprite blitter owns unreserved RAM tiles.  These helpers reserve
 * only the prefix whose contents must survive a VSync, while leaving the rest
 * available for normal sprite compositing. */
static u8 PersistentUserRamTiles(){
	u8 count = 0;
	if(demoplaying) count = SOLUTION_RAM_TILES;
	if(mousepathpos < mousepathlen && count < MOUSE_ROUTE_RAM_TILES) count = MOUSE_ROUTE_RAM_TILES;
	if((guistate == GEDITOR || editortest) && count < EDITOR_RAM_TILES) count = EDITOR_RAM_TILES;
	return count;
}

static void ReserveUserRamTiles(u8 minimum){
	u8 count = PersistentUserRamTiles();
	if(count < minimum) count = minimum;
	SetUserRamTilesCount(count);
}

static void RestoreUserRamTiles(){
	SetUserRamTilesCount(PersistentUserRamTiles());
}

void __attribute__((noinline)) print(u8 x,u8 y,const char *string);
void StartMusicTrack(u8 track);
static const char * __attribute__((noinline)) print_advance(u8 x, u8 y, const char *s){
	u8 c;
	while((c = pgm_read_byte(s++)) != 0u)
		SetTile(x++, y, (u8)(((c&127u)-32u)+FONTSTART-19u));
	return s;
}
void __attribute__((noinline)) print(u8 x,u8 y,const char *string){ (void)print_advance(x, y, string); }
/* Packed PROGMEM string list: repeated { x, y, chars..., 0 }, terminated by x==0 */
void __attribute__((noinline)) SokoPrintPacked(const char *p){
	u8 x;
	while((x = pgm_read_byte(p++)) != 0u){
		u8 y = pgm_read_byte(p++);
		p = print_advance(x, y, p);
	}
}
void __attribute__((noinline)) SokoDrawCursorCol(u8 x, u8 y0, u8 count, u8 sel){
	for(u8 i=0;i<count;i++) SetTile(x,(u8)(y0+i), (i==sel) ? (u8)(MENUSTART+4) : (u8)(MENUSTART+2));
}
#define draw_cursor_col SokoDrawCursorCol
static void __attribute__((noinline)) apply_level_music(u8 def_track, bool skipsong){
	if(musicoff || skipsong) return;
	u8 wanted = musicpreference ? preferredtrack : def_track;
	if(!musicplaying || tracknum != wanted){ tracknum = wanted; StartMusicTrack(wanted); musicplaying = true; }
}

void __attribute__((noinline)) MainMenu();
void __attribute__((noinline)) InGameMenu();
void __attribute__((noinline)) VictoryMenu();
void __attribute__((noinline)) LevelSelect();
static void __attribute__((noinline)) Editor();
static void __attribute__((noinline)) CustomLevelSelect();
void __attribute__((noinline)) GameIntro();
void __attribute__((noinline)) GameEnding();
static u8 __attribute__((noinline)) EditorPalette();
void StripeScreenOut(int speed, bool hrz);
void StripeScreenIn(int speed,  bool hrz);
void BlockScreenOut(int speed);
bool PlayDemo(u8 demonum);
void CalculateOptimum(u8 demonum);
void DoScreenOutEffect();
void ttoram(int toff, int roff, int len);
void storam(int soff, int roff, int len);
void DrawMenu(u8 x, u8 y, u8 w, u8 h);
void DrawOpeningMenu(u8 x, u8 y, u8 w, u8 h, s8 speed);
void RetryLevel();
void SaveUserMap(u8 slot);
void rotateram(u8 r);

bool HasMetLevelPar(u8 map);
void SetMetLevelPar(u8 map);
void SetLevelCompleted(u8 map);
bool IsLevelCompleted(u8 map);

void SwapTileSet(u8 newset);

static bool SokoMove();
u8 GetMapTile(u8 x, u8 y);
static void ReadInputDevices();
static void MouseClickTile(u8 tx, u8 ty);
static void MouseCancelRoute();
static void MouseQueueNextMove();
static bool LoadCustomLevel(u8 slot, bool skiptoprow, bool skipsong);
static void CustomLevelSelect();
static bool EpisodeSelect();
static void Editor();
static void EditorDrawMap();
static bool EditorValidate();
static void EditorTest();
static void MusicService();
static void MusicStart(u8 song);

/* PCE audio (15.734 kHz AVR native or 31.468 kHz Coprocessor BRR4) is serviced
 * right after each VSync, including during blocking fades so audio never stalls. */
extern volatile bool fadeActive;
void __attribute__((noinline)) SokoWaitVsync(u8 frames){
	while(frames--){ (WaitVsync)(1); MusicService(); }
}
void __attribute__((noinline)) SokoFade(u8 speed, bool blocking, u8 dir){
	if(dir) (FadeIn)(speed, false);
	else    (FadeOut)(speed, false);
	if(blocking){ while(fadeActive){ (WaitVsync)(1); MusicService(); } }
}
void SokoMusicStart(u8 song){ MusicStart(song); }
void SokoPlaySfx(u8 sfx){ PceAudioTriggerSfx(sfx); }
#define WaitVsync(n)      do{SokoWaitVsync(n);}while(0)
#define FadeIn(s,b)       do{SokoFade((s),(b),1u);}while(0)
#define FadeOut(s,b)      do{SokoFade((s),(b),0u);}while(0)
#define StopSong()        do{PceAudioStopSong();}while(0)
#define TriggerFx(p,v,r)  do{PceAudioTriggerSfx(p);}while(0)
#define SetMasterVolume(v) do{PceAudioSetMasterVolume(v);}while(0)

void GameEnding();
bool AllLevelsCompleted();
void StartMusicTrack(u8 track);

void SetVram(u8 x, u8 y, u8 t){//direct vram, bypass RAM_TILES_COUNT
	vram[(y*30)+x] = t;
}

void __attribute__((noinline)) printb(u8 x,u8 y, u8 val){
	u8 c = val%10u;
	SetTile(x+1,y,FONTSTART+4+c);
	c=(val/10u);
	SetTile(x,y,c ? (u8)(FONTSTART+4+c) : (u8)(BLANKT+1));
}

void __attribute__((noinline)) printi(u8 x,u8 y, u16 val){
	if(val > 999u) val = 999u;
	for(u8 i=0;i<4;i++){
		u8 c=(u8)(val%10u);
		SetTile(x--,y,(val>0 || i==0) ? (u8)(c+FONTSTART+4) : FONTSTART);
		val/=10u;
	}
}

static __attribute__((noinline)) void copy_glyph_ram(u8 x, u8 y, u8 tile, u8 ramoff,
                                                     u8 sc, u8 dc, u8 sc2, u8 dc2);
static void __attribute__((noinline)) printdigitoverlaid(u8 x,u8 y, u8 val, u8 ramoff){
	copy_glyph_ram(x, y, (u8)(FONTSTART+4u+val), ramoff, 0xC0u, 0u, 0u, 0u);
}

void FillScreen(u8 t);
void ResetSpriteCount();
void DoHideSprites();
static void PutSprite(u8 x, u8 y, u8 t, bool flip);
void Render();
void DrawSpriteTile(u8 x, u8 y, u8 f);


void Undo();
void Redo();

void __attribute__((noinline)) HideSprites(u8 start, u8 end){
	 for(u8 i=start;i<end;i++)
		sprites[i].x = SCREEN_TILES_H*TILE_WIDTH;
}


__attribute__((noinline)) void ClearSprites(){//hides all sprites, resets sprite count
	HideSprites(0,MAX_SPRITES);
	//ResetSpriteCount();
}



void SetGuiState(u8 state);
void LoadLevel(bool skiptoprow, bool skipsong);

void SetMapTile(u8 x, u8 y, u8 t);
bool IsBlock(u8 t){if(t==BLOCK||t==TBLOCK){return true;}return false;}
bool IsSolid(u8 t){return (t==BLOCK || t==TBLOCK || t==WALL);}



#include "ramfx.h"


//these functions return true if the button was just pressed and not held
static bool __attribute__((noinline)) BtnHit(u16 m){ return (padstate & m) && !(oldpadstate & m); }
#define StartDown()  BtnHit(BTN_START)
#define SelectDown() BtnHit(BTN_SELECT)
#define UpDown()     BtnHit(BTN_UP)
#define DownDown()   BtnHit(BTN_DOWN)
#define LeftDown()   BtnHit(BTN_LEFT)
#define RightDown()  BtnHit(BTN_RIGHT)

static s8 MouseSignedMagnitude(u8 v){
	s8 mag = (s8)(v & 0x7fu);
	return (v & 0x80u) ? -mag : mag;
}

static void ReadInputDevices(){
	u16 p1 = 0, p2 = 0, e1 = 0, e2 = 0;
	u8 i;

	/* Exact UzeVBP latch/clock cadence; read both ports in parallel. */
	JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
	for(i=0;i<9;i++) Wait200nsMouse();
	JOYPAD_OUT_PORT &= ~_BV(JOYPAD_LATCH_PIN);

	for(i=0;i<16;i++){
		p1 >>= 1;
		p2 >>= 1;
		JOYPAD_OUT_PORT &= ~_BV(JOYPAD_CLOCK_PIN);
		if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA1_PIN)) == 0) p1 |= 0x8000u;
		if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN)) == 0) p2 |= 0x8000u;
		JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
		for(u8 j=0;j<34;j++) Wait200nsMouse();
	}

	if(p1 == (BTN_START|BTN_SELECT|BTN_Y|BTN_B) ||
	   p2 == (BTN_START|BTN_SELECT|BTN_Y|BTN_B)) SoftReset();

	if((p1|p2) & MOUSE_SIGNATURE){
		for(i=0;i<9;i++) Wait200nsMouse();
		for(i=0;i<16;i++){
			e1 <<= 1;
			e2 <<= 1;
			JOYPAD_OUT_PORT &= ~_BV(JOYPAD_CLOCK_PIN);
			if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA1_PIN)) == 0) e1 |= 1u;
			if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN)) == 0) e2 |= 1u;
			JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
			for(u8 j=0;j<34;j++) Wait200nsMouse();
		}
	}

	u16 mw = 0, ew = 0;
	if(p1 & MOUSE_SIGNATURE){ mw = p1; ew = e1; }
	else if(p2 & MOUSE_SIGNATURE){ mw = p2; ew = e2; }

	const u8 oldleft = mouseleft;
	const u8 oldright = mouseright;
	mousepresent = (mw != 0);
	mousedx = mousedy = 0;
	mouseleft = mouseright = 0;

	if(mousepresent){
		mousedx = MouseSignedMagnitude((u8)ew);
		mousedy = MouseSignedMagnitude((u8)(ew>>8));
		mouseleft = (mw & MOUSE_LEFT_MASK) != 0;
		mouseright = (mw & MOUSE_RIGHT_MASK) != 0;
		mouselefthit |= mouseleft && !oldleft;
		mouserighthit |= mouseright && !oldright;

		s16 nx = (s16)mousex + mousedx;
		s16 ny = (s16)mousey + mousedy;
		if(nx < 0) nx = 0; else if(nx > MOUSE_CURSOR_MAX_X) nx = MOUSE_CURSOR_MAX_X;
		if(ny < 0) ny = 0; else if(ny > MOUSE_CURSOR_MAX_Y) ny = MOUSE_CURSOR_MAX_Y;
		mousex = (u8)nx;
		mousey = (u8)ny;
	}

	/* This is a one-player game, so either physical controller port may drive it.
	 * Merge every non-mouse report: P1 pad, P2 pad, or both all behave as the
	 * same logical joypad while a mouse may coexist on the other port. */
	pad1raw = (p1 & MOUSE_SIGNATURE) ? 0u : p1;
	pad2raw = (p2 & MOUSE_SIGNATURE) ? 0u : p2;
	padstate = 0;
	if(!(p1 & MOUSE_SIGNATURE)) padstate |= p1;
	if(!(p2 & MOUSE_SIGNATURE)) padstate |= p2;
}

void __attribute__((noinline)) FillPad(){
	oldpadstate = padstate;
	padstate = 0;
	ReadInputDevices();

	/* Existing non-editor menus also accept mouse-only operation.  Synthesize
	 * menu bits on top of the real merged joypad state instead of replacing it,
	 * so P1 joypad + P2 mouse (or the reverse) can be used simultaneously. */
	if(mousepresent && guistate && guistate != GEDITOR){
		u16 realpad = padstate;
		u16 mousebits = 0;
		/* GUI consumes button edges as normal START/SELECT actions. Do not
		 * carry those clicks into the first gameplay frame. */
		mouselefthit = mouserighthit = 0;
		if(mouseleft) mousebits |= BTN_START;
		if(mouseright) mousebits |= BTN_SELECT;
		mouseuiaccumx += mousedx;
		mouseuiaccumy += mousedy;
		if(mouseuiaccumx >= MOUSE_UI_STEP){ mouseuiaccumx -= MOUSE_UI_STEP; mousebits |= BTN_RIGHT; }
		else if(mouseuiaccumx <= -MOUSE_UI_STEP){ mouseuiaccumx += MOUSE_UI_STEP; mousebits |= BTN_LEFT; }
		if(mouseuiaccumy >= MOUSE_UI_STEP){ mouseuiaccumy -= MOUSE_UI_STEP; mousebits |= BTN_DOWN; }
		else if(mouseuiaccumy <= -MOUSE_UI_STEP){ mouseuiaccumy += MOUSE_UI_STEP; mousebits |= BTN_UP; }
		/* Quantized mouse motion is an edge/pulse.  Clear the old bit only when
		 * the real joypad is not holding that same direction. */
		u16 pulse = mousebits & (BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT);
		oldpadstate &= (u16)~(pulse & (u16)~realpad);
		padstate = realpad | mousebits;
	}
}

static void MouseInvalid(){
	TriggerFx(SFX_INVALID,SFX_INVALID_VOL,false);
}

static void MouseCancelRoute(){
	mousepathpos = mousepathlen = 0;
	mousepending = 0;
	RestoreUserRamTiles();
}

static u8 MouseDirMask(u8 dir){ return (u8)(1u << dir); }

static const s8 k_mdir_x[4] PROGMEM = { 0, 0, -1, 1 };
static const s8 k_mdir_y[4] PROGMEM = { -1, 1, 0, 0 };

/* Build a shortest route through FLOOR/TARGET only. Blocks are hard barriers,
 * so automated movement can never push a crate accidentally. The BFS scratch
 * area lives in ram_tiles[]; gameplay does not display those RAM tiles. */
static bool MouseBuildPath(u8 tx, u8 ty){
	u8 *queue = &ram_tiles[MOUSE_PATH_QUEUE_OFF];
	u8 *parent = &ram_tiles[MOUSE_PATH_PARENT_OFF];
	u8 head = 0, tail = 0;
	u8 start = (u8)(py*LEVELWIDE + px);
	u8 dest = (u8)(ty*LEVELWIDE + tx);

	/* The queue+parent arrays are transient, but SD/video VSyncs may occur while
	 * this routine runs, so protect their seven RAM tiles during the BFS. */
	ReserveUserRamTiles(MOUSE_BFS_RAM_TILES);
	memset(parent, 0xff, LEVELSIZE);
	parent[start] = 0xfeu;
	queue[tail++] = (u8)((py<<4)|px);

	while(head != tail && parent[dest] == 0xffu){
		u8 packed = queue[head++];
		u8 cx = packed & 15u, cy = packed >> 4;
		for(u8 dir=0;dir<4;dir++){
			s8 sx = (s8)cx + (s8)pgm_read_byte(&k_mdir_x[dir]);
			s8 sy = (s8)cy + (s8)pgm_read_byte(&k_mdir_y[dir]);
			if(sx < 0 || sx >= LEVELWIDE || sy < 0 || sy >= LEVELHIGH) continue;
			u8 nx = (u8)sx, ny = (u8)sy;
			u8 ni = (u8)(ny*LEVELWIDE + nx);
			if(parent[ni] != 0xffu || IsSolid(GetMapTile(nx,ny))) continue;
			parent[ni] = dir;
			queue[tail++] = (u8)((ny<<4)|nx);
			if(ni == dest) break;
		}
	}

	if(parent[dest] == 0xffu){ RestoreUserRamTiles(); return false; }

	/* Queue storage is no longer needed. Reuse it for the reverse route, turn
	 * that into forward order, then pack four 2-bit directions per byte. */
	u8 cur = dest, len = 0;
	static const s8 k_rev_step[4] PROGMEM = { LEVELWIDE, -LEVELWIDE, 1, -1 };
	while(cur != start){
		u8 dir = parent[cur];
		queue[len++] = dir;
		cur = (u8)((s8)cur + (s8)pgm_read_byte(&k_rev_step[dir]));
	}
	for(u8 i=0;i<(len>>1);i++){
		u8 t = queue[i]; queue[i] = queue[len-1-i]; queue[len-1-i] = t;
	}
	for(u8 i=0;i<len;i++){
		u8 dir = queue[i];
		u8 bi = i>>2, shift = (u8)((i&3u)<<1);
		if(!shift) queue[bi] = dir;
		else queue[bi] |= (u8)(dir<<shift);
	}
	mousepathpos = 0;
	mousepathlen = len;
	RestoreUserRamTiles(); /* route now needs only the first RAM tile */
	return true;
}

static void MouseClickTile(u8 tx, u8 ty){
	if(tx >= LEVELWIDE || ty >= LEVELHIGH) return;
	u8 t = GetMapTile(tx,ty);
	MouseCancelRoute();

	if(IsBlock(t)){
		/* Deliberately never pathfind to a crate: it can only be pushed by an
		 * explicit second click while the player is already beside it. */
		u8 dir = 0xffu;
		s8 dx = (s8)tx - (s8)px, dy = (s8)ty - (s8)py;
		if(!dx && dy == -1) dir = 0;
		else if(!dx && dy == 1) dir = 1;
		else if(!dy && dx == -1) dir = 2;
		else if(!dy && dx == 1) dir = 3;
		if(dir == 0xffu){ MouseInvalid(); return; }
		pstate = MouseDirMask(dir) | MOVE;
		mousepushclick = 1;
		return;
	}

	if(IsSolid(t)){ MouseInvalid(); return; }
	if(tx == px && ty == py) return;
	if(!MouseBuildPath(tx,ty)) MouseInvalid();
}

static void MouseQueueNextMove(){
	if(mousepathpos >= mousepathlen){ MouseCancelRoute(); return; }
	u8 pos = mousepathpos++;
	u8 packed = ram_tiles[MOUSE_PATH_QUEUE_OFF + (pos>>2)];
	u8 dir = (u8)((packed >> ((pos&3u)<<1)) & 3u);
	pstate = MouseDirMask(dir) | MOVE;
	if(mousepathpos >= mousepathlen) RestoreUserRamTiles();
}

void Input(){
	FillPad();

	/* Any real joypad command immediately takes ownership from mouse autopilot. */
	if(padstate & (BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT|BTN_START|BTN_SELECT)){
		MouseCancelRoute();
		mousepushclick = 0;
	}

	if(mousepresent && !guistate && !demoplaying){
		if(mouserighthit){
			mouserighthit = 0;
			MouseCancelRoute();
			if(editortest){ editortest = 0; return; }
		}
		if(mouselefthit){
			mouselefthit = 0;
			MouseCancelRoute();
			mousependingx = mousex >> 4;
			mousependingy = mousey >> 4;
			mousepending = 1;
		}
		if(!poffset && !(pstate & MOVE)){
			if(mousepending){
				u8 tx = mousependingx, ty = mousependingy;
				mousepending = 0;
				MouseClickTile(tx,ty);
			}else if(mousepathpos < mousepathlen){
				MouseQueueNextMove();
			}
		}
	}
	
	if(StartDown()){
		MouseCancelRoute();
		if(editortest){ editortest = 0; return; }
		guijuststarted=true;guistate=GINGAMEMENU;
	}
	if(SelectDown()){
		MouseCancelRoute();
		if(editortest){ editortest = 0; return; }
		RetryLevel();return;
	};

/*
	if(padstate & BTN_A && !(oldpadstate & BTN_A))
		opentargets = 0;
	  
	  Undo();
	if(padstate & BTN_B && !(oldpadstate & BTN_B))
		Redo();
*/


	if(BtnHit(BTN_SR)){
		if(gamestate & FASTMOVE){gamestate ^= FASTMOVE;}
	  else						  {gamestate |= FASTMOVE;}
	}

	if(poffset)
		return;

	if(padstate & BTN_UP)		  {MouseCancelRoute();pstate = UP	| MOVE;}
	else if(padstate & BTN_DOWN) {MouseCancelRoute();pstate = DOWN | MOVE;}
	else if(padstate & BTN_LEFT) {MouseCancelRoute();pstate = LEFT | MOVE;}
	else if(padstate & BTN_RIGHT){MouseCancelRoute();pstate = RIGHT| MOVE;}
}


__attribute__((noinline)) static u8 EditorGet(u8 x, u8 y){
	u8 v = ram_tiles[EDITOR_MAP_OFF + (y<<3) + (x>>1)];
	return (x&1u) ? (u8)(v>>4) : (u8)(v&15u);
}

__attribute__((noinline)) static void EditorSet(u8 x, u8 y, u8 t){
	u16 i = (u16)(EDITOR_MAP_OFF + (y<<3) + (x>>1));
	if(x&1u) ram_tiles[i] = (u8)((ram_tiles[i]&0x0fu) | ((t&15u)<<4));
	else     ram_tiles[i] = (u8)((ram_tiles[i]&0xf0u) | (t&15u));
}

static bool SokoDataOpen(){
	if(sokodataready) return true;
	FRESULT res = FR_OK;
	WORD br = 0;
	u8 hdr[16];
	/* Current Petit FatFs does not implement pf_mount(NULL) as an unmount.
	 * Mount the one filesystem normally, open the game's own UZE once, and keep
	 * it active: every SD-backed object in Sokoban World lives in this file. */
	for(u8 tries=0; tries<4; tries++){
		res = pf_mount(&sokofs);
		if(!res) res = pf_open(SOKODATA_FILE_NAME);
		if(!res) res = pf_lseek(SOKODATA_BASE_OFFSET);
		if(!res) res = pf_read((BYTE *)hdr,sizeof(hdr),&br);
		if(!res && br == sizeof(hdr) && hdr[0]==SOKODATA_MAGIC0 && hdr[1]==SOKODATA_MAGIC1 &&
		   hdr[2]==SOKODATA_MAGIC2 && hdr[3]==SOKODATA_MAGIC3 && hdr[8]==SOKODATA_VERSION){
			sokodataready = 1u;
			return true;
		}
		WaitVsync(2);
	}
	return false;
}

static FRESULT SokoDataSeek(uint32_t offset){
	return pf_lseek(SOKODATA_BASE_OFFSET + offset);
}

bool __attribute__((noinline)) SokoDataReadSeq(void *dst, uint16_t len){
	WORD br = 0;
	return !pf_read((BYTE *)dst, len, &br) && br == len;
}

bool __attribute__((noinline)) SokoDataReadAt(uint32_t offset, void *dst, uint16_t len){
	return SokoDataOpen() && !SokoDataSeek(offset) && SokoDataReadSeq(dst, len);
}

static u8 pceaudioinited;

static void PceAudioEnsureInit(){
	if(pceaudioinited || !sokodataready) return;
	pceaudioinited = PceAudioInit(&sokofs, SOKODATA_BASE_OFFSET + MUSIC_REGION_OFFSET);
}

static void MusicService(){
	if(!sokodataready || !pceaudioinited) return;
	PceAudioService();
}

/* song 0 = level clear, 1..5 = music tracks (authentic PCE Soukoban World tracks). */
static void MusicStart(u8 song){
	if(!SokoDataOpen()) return;
	PceAudioEnsureInit();
	PceAudioPlayTrack(song);
}

/* Read a stock level directly from SD a row at a time.  Do not stage the
 * record in ram_tiles[]: Mode 3 legitimately owns that workspace for sprite
 * compositing, and normal level loading does not need a persistent copy. */
static bool SokoDataLoadStockLevel(u8 lev, bool skiptoprow){
	if(lev >= NUMLEVELS || !SokoDataOpen()) return false;
	WORD br = 0;
	uint32_t base = episode ? STOCK_EP2_OFFSET : STOCK_EP1_OFFSET;
	uint32_t off = base + ((uint32_t)lev*STOCK_LEVEL_RECORD_SIZE);
	FRESULT res = SokoDataSeek(off);
	u8 defaulttileset;
	if(!res) res = pf_read((BYTE *)&defaulttileset,1,&br);
	if(res || br != 1u || defaulttileset >= NUMTILESETS) return false;
	stockdefaulttileset = defaulttileset;
	if(!graphicspreference) tileset = defaulttileset;

	u8 row[8];
	for(u8 y=0;y<LEVELHIGH;y++){
		br = 0;
		res = pf_read((BYTE *)row,sizeof(row),&br);
		if(res || br != sizeof(row)) return false;
		if(y < skiptoprow) continue;
		for(u8 x=0;x<LEVELWIDE;x++){
			u8 t = row[x>>1];
			t = (u8)((t >> ((x&1u)<<2)) & 15u);
			if(t >= SOKOSTART){
				px=x; py=y;
				if(t > SOKOSTART) t=TARGET;
				else t=FLOOR;
			}else if(t == TARGET){
				opentargets++;
			}
			if(t > WALL) return false;
			SetMapTile(x,y,t);
		}
	}
	return true;
}

/* Load one complete solution into the reserved prefix of RAM tiles. The
 * longest shipped solution is under 256 bytes, so playback/optimum scanning
 * needs no SD traffic while moves are being executed. */
static bool SokoDataLoadSolution(u8 lev, u8 *len){
	if(lev >= NUMDEMOS || !len) return false;
	ReserveUserRamTiles(SOLUTION_RAM_TILES);
	u8 meta[4];
	uint32_t indexbase = episode ? SOL_EP2_INDEX_OFFSET : SOL_EP1_INDEX_OFFSET;
	uint32_t database = episode ? SOL_EP2_DATA_OFFSET : SOL_EP1_DATA_OFFSET;
	if(!SokoDataReadAt(indexbase + ((uint32_t)lev*2UL), meta, sizeof(meta))){ RestoreUserRamTiles(); return false; }
	u16 start = (u16)meta[0] | ((u16)meta[1]<<8);
	u16 end = (u16)meta[2] | ((u16)meta[3]<<8);
	u16 count = (u16)(end-start);
	if(end <= start || count >= SOLUTION_BUFFER_SIZE ||
	   !SokoDataReadAt(database + start, &ram_tiles[SOLUTION_BUFFER_OFF], count) ||
	   ram_tiles[SOLUTION_BUFFER_OFF+count-1u] != 17u){ RestoreUserRamTiles(); return false; }
	*len = (u8)count;
	/* demoplaying is true in both consumers, so the four solution tiles remain
	 * reserved after dropping the temporary minimum. */
	RestoreUserRamTiles();
	return true;
}

static bool __attribute__((noinline)) SokoEditReadSector(u8 slot){
	if(slot >= CUSTOM_LEVEL_COUNT) return false;
	return SokoDataReadAt(CUSTOM_REGION_OFFSET + ((uint32_t)(slot>>2)*512UL),
	                      &ram_tiles[CUSTOM_SECTOR_BUFFER_OFF], 512u);
}

static u8 *SokoEditRecord(u8 slot){
	return &ram_tiles[CUSTOM_SECTOR_BUFFER_OFF + ((slot&3u)*CUSTOM_RECORD_SIZE)];
}

static bool SokoEditRecordValid(const u8 *rec){
	return rec[0] == SOKOEDIT_VALID && rec[1] == SOKOEDIT_RECORD_VERSION && rec[2] < NUMTILESETS;
}

static bool SokoEditWriteSlot(u8 slot){
	if(slot >= CUSTOM_LEVEL_COUNT || !EditorValidate()) return false;
	ReserveUserRamTiles(EDITOR_RAM_TILES); /* protects sector + packed editor map */
	if(!SokoEditReadSector(slot)){ RestoreUserRamTiles(); return false; }
	u8 *rec = SokoEditRecord(slot);
	memset(rec,0,CUSTOM_RECORD_SIZE);
	rec[0] = SOKOEDIT_VALID;
	rec[1] = SOKOEDIT_RECORD_VERSION;
	rec[2] = editortileset;
	rec[3] = editormusic; /* 0 means use the GFX default track */
	memcpy_P(rec+8,PSTR("LEVEL "),6);
	rec[14]=(u8)('0'+((slot+1u)/10u)); rec[15]=(u8)('0'+((slot+1u)%10u));
	memcpy(&rec[CUSTOM_MAP_OFFSET],&ram_tiles[EDITOR_MAP_OFF],EDITOR_MAP_BYTES);
	/* The live editor map stores only the underlying floor/target. Put the one
	 * player marker back into the serialized record. */
	u8 pt = (EditorGet(editorpx,editorpy)==TARGET) ? (SOKOSTART+1u) : SOKOSTART;
	u8 pi = (u8)(CUSTOM_MAP_OFFSET + (editorpy<<3) + (editorpx>>1));
	if(editorpx&1u) rec[pi]=(u8)((rec[pi]&0x0fu)|(pt<<4));
	else            rec[pi]=(u8)((rec[pi]&0xf0u)|pt);
	WORD bw = 0;
	uint32_t off = CUSTOM_REGION_OFFSET + ((uint32_t)(slot>>2)*512UL);
	FRESULT res = SokoDataSeek(off);
	if(!res) res = pf_write((BYTE *)&ram_tiles[CUSTOM_SECTOR_BUFFER_OFF],512,&bw);
	res |= pf_write(0,0,0);
	bool ok = !res && bw == 512;
	RestoreUserRamTiles();
	return ok;
}

static u8 __attribute__((noinline)) GetRecNib(const u8 *rec, u8 x, u8 y){
	u8 t = rec[CUSTOM_MAP_OFFSET + (y<<3) + (x>>1)];
	return (x&1u) ? (u8)(t>>4) : (u8)(t&15u);
}

static bool __attribute__((noinline)) SokoValidateRec(const u8 *rec, bool need_boxes, u8 *out_px, u8 *out_py){
	if(!SokoEditRecordValid(rec)) return false;
	u8 players=0, blocks=0, targets=0;
	for(u8 y=0;y<LEVELHIGH;y++) for(u8 x=0;x<LEVELWIDE;x++){
		u8 vt=GetRecNib(rec,x,y);
		if(vt==SOKOSTART || vt==SOKOSTART+1u){
			players++; if(out_px){ *out_px=x; *out_py=y; }
			if(vt==SOKOSTART+1u) targets++;
		}else{
			if(vt>WALL) return false;
			if(vt==BLOCK || vt==TBLOCK) blocks++;
			if(vt==TARGET || vt==TBLOCK) targets++;
		}
	}
	return players==1u && (!need_boxes || (blocks!=0u && blocks==targets));
}

static bool EditorLoadSlot(u8 slot){
	ReserveUserRamTiles(EDITOR_RAM_TILES);
	if(!SokoEditReadSector(slot)){ RestoreUserRamTiles(); return false; }
	u8 *rec = SokoEditRecord(slot);
	u8 newpx=255u, newpy=255u;
	if(!SokoValidateRec(rec, false, &newpx, &newpy)){ RestoreUserRamTiles(); return false; }
	editorpx=newpx; editorpy=newpy; editortileset=rec[2]; editormusic=(rec[3]<=5u)?rec[3]:0u;
	for(u8 y=0;y<LEVELHIGH;y++) for(u8 x=0;x<LEVELWIDE;x++){
		u8 t=GetRecNib(rec,x,y);
		if(t==SOKOSTART) t=FLOOR;
		else if(t==SOKOSTART+1u) t=TARGET;
		EditorSet(x,y,t);
	}
	RestoreUserRamTiles();
	return true;
}

static void EditorNewMap(){
	ReserveUserRamTiles(EDITOR_RAM_TILES);
	memset(&ram_tiles[EDITOR_MAP_OFF],(u8)(FLOOR|(FLOOR<<4)),EDITOR_MAP_BYTES);
	editorpx = LEVELWIDE/2; editorpy = LEVELHIGH/2;
	editortileset = 0; editormusic = 0; editorrectactive = editorpreviewvalid = 0;
	RestoreUserRamTiles();
}

__attribute__((noinline)) static bool EditorCanTest();
static bool EditorValidate(){
	if(!EditorCanTest()) return false;
	u8 blocks=0, targets=0;
	for(u8 y=0;y<LEVELHIGH;y++) for(u8 x=0;x<LEVELWIDE;x++){
		u8 t=EditorGet(x,y);
		if(t==BLOCK || t==TBLOCK) blocks++;
		if(t==TARGET || t==TBLOCK) targets++;
	}
	return blocks != 0 && blocks == targets;
}

/* TEST is deliberately less strict than SAVE.  It is useful while a puzzle is
 * still being built, so it only requires a legal player position/map. */
__attribute__((noinline)) static bool EditorCanTest(){
	if(editorpx >= LEVELWIDE || editorpy >= LEVELHIGH) return false;
	if(IsSolid(EditorGet(editorpx,editorpy))) return false;
	for(u8 y=0;y<LEVELHIGH;y++) for(u8 x=0;x<LEVELWIDE;x++)
		if(EditorGet(x,y)>WALL) return false;
	return true;
}

static void LoadEditorMapForTest(){
	MouseCancelRoute(); mousepushclick=0; gamestate=0; moves=pushes=0; poffset=opentargets=0;
	tileset = editortileset; px=editorpx; py=editorpy; bx=255; pstate=DOWN;
	for(u8 y=0;y<LEVELHIGH;y++) for(u8 x=0;x<LEVELWIDE;x++){
		u8 t=EditorGet(x,y);
		if(t==TARGET) opentargets++;
		SetMapTile(x,y,t);
	}
}

static bool __attribute__((noinline)) LoadCustomLevel(u8 slot, bool skiptoprow, bool skipsong){
	MouseCancelRoute(); mousepushclick=0;
	ReserveUserRamTiles(CUSTOM_SECTOR_RAM_TILES);
	bool ok=false;
	if(!SokoEditReadSector(slot)) goto done;
	u8 *rec=SokoEditRecord(slot);
	if(!SokoValidateRec(rec, true, NULL, NULL)) goto done;
	gamestate=0; moves=pushes=0; px=py=poffset=opentargets=0;
	customdefaulttileset=rec[2]; customtrack=rec[3];
	if(customtrack<1u || customtrack>5u) customtrack=(u8)(customdefaulttileset+1u);
	if(!graphicspreference) tileset=customdefaulttileset;
	apply_level_music(customtrack, skipsong);
	bx=255; pstate=DOWN;
	for(u8 y=skiptoprow;y<LEVELHIGH;y++) for(u8 x=0;x<LEVELWIDE;x++){
		u8 t=GetRecNib(rec,x,y);
		if(t==SOKOSTART || t==SOKOSTART+1u){ px=x; py=y; if(t==SOKOSTART+1u){ t=TARGET; opentargets++; } else t=FLOOR; }
		else if(t==TARGET) opentargets++;
		SetMapTile(x,y,t);
	}
	levelcompleted=levelparmet=false;
	ok=true;
done:
	RestoreUserRamTiles();
	return ok;
}

static u8 CurrentDefaultTileset(){ return custommode ? customdefaulttileset : stockdefaulttileset; }

static void CustomVictory(){
	WaitVsync(12); ClearSprites(); FadeOut(2,true); FillScreen(BLANKT);
	static const char k_cv[] PROGMEM = "\x07\x0C" "PUZZLE3SOLVED\0\x05\x0F" "CLICK3OR3PRESS3START\0";
	SokoPrintPacked(k_cv);
	FadeIn(2,false);
	mouselefthit=mouserighthit=0;
	while(true){
		FillPad();
		if(StartDown() || SelectDown() || mouselefthit || mouserighthit) break;
		WaitVsync(1);
	}
	mouselefthit=mouserighthit=0;
	custommode=0; guijuststarted=true; guistate=GCUSTOMSELECT;
}


void __attribute__((noinline)) LoadLevel(bool skiptoprow, bool skipsong){
	MouseCancelRoute();
	mousepushclick = 0;
	gamestate = 0;//turn off fast flag
	moves = pushes = 0;
	px = py = poffset = opentargets = 0;

	if(level >= NUMLEVELS){level = NUMLEVELS-1;}

	levelcompleted = IsLevelCompleted(level);
	levelparmet	 = HasMetLevelPar(level);

	bx = 255;
	pstate = DOWN;
	if(!SokoDataLoadStockLevel(level,skiptoprow)){
		FillScreen(BLANKT);
		print(6,12,PSTR("SOKOWRLD3DAT3ERROR"));
		while(1) WaitVsync(1);
	}
	apply_level_music((u8)(stockdefaulttileset+1u), skipsong);
}

static void __attribute__((noinline)) pstate_dxy(s8 *dx, s8 *dy);
void Logic(){
	if(guijuststarted)
		return;
	
	if(!opentargets && !(gamestate & SCANNINGOPTIMUM) && !editortest){//victory!
		if(demoplaying)
		  return;
		if(custommode){ CustomVictory(); return; }

		WaitVsync(5);//let box sfx finish
		VictoryMenu();
	  FadeOut(2,true);

		level++;
	  if(level >= (numlevels-1)){
		  level = numlevels-1;

#ifndef NOENDING
		 if(!episode && AllLevelsCompleted())
				GameEnding();
#endif
		 guijuststarted = true;
		 guistate = GLEVELSELECT;
		}
	  WaitVsync(1);
	  LoadLevel(false,false);
	  FadeIn(2,false);
	  return;
	}

	if(pftime)
		pftime--;
	else{
		pftime = PFRAMELENGTH;
		pframe = !pframe;
	}
	
	if(pstate & MOVE){
		if(poffset == 0){//user just pressed move, see if it's valid
			if(!SokoMove()){
			 pstate &= (u8)~(MOVE | PUSH);
			 if(mousepushclick){mousepushclick = 0;MouseInvalid();}
			 return;
		  }
		  mousepushclick = 0;
		}

		//if(poffset == 0 || poffset == 8){TriggerFx(SFX_STEP,SFX_STEP_VOL);}//play the foot step sound
	  poffset++;
	  if(gamestate & FASTMOVE){poffset++;}
	  if(poffset > 15){//we moved a whole square so do whatever needs to be done
		 poffset = 0;
		 pstate ^= MOVE;

/*
			//Add the move to the undo list
			if(movepos != 255){//is there enough space left in the list 256 moves 64*4
			 if(movepos == nummoves){nummoves++;movepos++;}//make sure there are no moves after this that would be overwritten
			  u8 ts;
			if(pstate & UP)		 {ts=0;}
			else if(pstate & DOWN){ts=1;}
			else if(pstate & LEFT){ts=2;}
			else						{ts=3;}
				
			ts = movelist[movepos/4];
			ts +=  ts<<((movepos%4)*2);//shift 2 bits into position
			
			movelist[movepos/4] = ts;//store 2 bits
			 movepos++;
			printb(movepos,0,ts<<(movepos%4));
			printb(20,0,movepos);
			if(gamestate & FASTMOVE)
				poffset++;
		 }
*/

		 s8 dx, dy;
		 pstate_dxy(&dx, &dy);
		 px = (u8)((s8)px + dx);
		 py = (u8)((s8)py + dy);
			
		 moves++;
		 if(bx != 255){//a block was active during this move
			 pushes++;
			 bool is_t = (GetMapTile(bnx,bny)==TARGET);
			 SetMapTile(bnx,bny, is_t ? TBLOCK : BLOCK);
			 if(is_t){
				 if(!(gamestate & SCANNINGOPTIMUM)) TriggerFx(SFX_TARGET,SFX_TARGET_VOL,false);
				 opentargets--;
			 }
		 }
		 bx = 255;//deactivate the block
	  }
	}
	else//pstate & MOVE
		if(pstate & PUSH){pstate ^= PUSH;}

}

static void __attribute__((noinline)) pstate_dxy(s8 *dx, s8 *dy){
	*dx = (pstate & RIGHT) ? 1 : (pstate & LEFT) ? -1 : 0;
	*dy = (pstate & DOWN)  ? 1 : (pstate & UP)   ? -1 : 0;
}

static bool __attribute__((noinline)) SokoMove(){
	s8 dx, dy;
	pstate_dxy(&dx, &dy);
	s8 nx = (s8)px + dx, ny = (s8)py + dy;
	if(nx < 0 || nx >= LEVELWIDE || ny < 0 || ny >= LEVELHIGH) return false;
	u8 x = (u8)nx, y = (u8)ny;
	u8 t = GetMapTile(x,y);
	if(IsBlock(t)){
		s8 nx2 = nx + dx, ny2 = ny + dy;
		if(nx2 < 0 || nx2 >= LEVELWIDE || ny2 < 0 || ny2 >= LEVELHIGH) return false;
		u8 x2 = (u8)nx2, y2 = (u8)ny2;
		if(IsSolid(GetMapTile(x2,y2))) return false;
		if(t==TBLOCK){ SetMapTile(x,y,TARGET); opentargets++; }
		else         { SetMapTile(x,y,FLOOR); }
		bx = x; by = y; bnx = x2; bny = y2;
		pstate |= PUSH;
	}else if(IsSolid(t)){
		pstate &= (u8)~PUSH;
		return false;
	}
	return true;
}

u8 __attribute__((noinline)) GetMapTile(u8 x, u8 y){
	u8 t = (u8)((vram[((u16)y*60u)+(x<<1)]-RAM_TILES_COUNT)>>2);
	return (u8)(t - (u8)(tileset*NUMTILES));
}

void RetryLevel(){
	//DoScreenOutEffect();
	FadeOut(3,true);
	WaitVsync(1);
	if(custommode) LoadCustomLevel(customslot,false,true);
	else LoadLevel(false,true);
	WaitVsync(1);
	Render();//make sure player gets drawn once so he doesn't "warp" to place
	FadeIn(3,false);
}


/*
void Redo(){
	if(movepos >= nummoves){return;}//nothing to redo	

	u8 ts = (( movelist[movepos/4]>>((movepos%4)*2) ) & 3);//get 2 bits from the current move list position

	if(ts == 0)		{pstate = UP|MOVE;}
	else if(ts == 1) {pstate = DOWN|MOVE;}
	else if(ts == 2) {pstate = LEFT|MOVE;}
	else				 {pstate = RIGHT|MOVE;}

	poffset = 0;	Logic();//let logic setup any blocks
	poffset = 16;  Logic();//let logic finish a move
	//movepos++;// done in logic
}


void Undo(){//do this the easy way
	if(nummoves == 0 || nummoves == 254){return;}//nothing to undo or out of space
	u8 nm = nummoves-1;
	u8 count = 0;
	LoadLevel(false,false);//reload level
	//movepos = 0;//already done in load level

	while(movepos < nm){//just step back through
		//if(++count > 20){WaitVsync(1);count = 0;}//give the kernel some time...

	  Redo();
	}
	WaitVsync(1);
}
*/

static bool __attribute__((noinline)) eep_bit(u8 map, bool set){
	struct EepromBlockStruct ebs;
	ebs.id = SOKOBAN_WORLD_ID;
	u8 idx = (u8)((map>>3)+EPISODE_SAVE_OFFSET);
	u8 mask = (u8)(1u<<(map&7u));
	if(EepromReadBlock(ebs.id, &ebs) != 0){
		memset(ebs.data, 0, 30);
		if(set) ebs.data[idx] = mask;
		EepromWriteBlock(&ebs);
		return false;
	}
	if(!set) return (ebs.data[idx] & mask) != 0u;
	ebs.data[idx] |= mask;
	EepromWriteBlock(&ebs);
	return true;
}

bool IsLevelCompleted(u8 map){ return eep_bit(map, false); }
void SetLevelCompleted(u8 map){ (void)eep_bit(map, true); }


void SetMetLevelPar(u8 map){
	//To save some code space, well simply store this like level complete progress.
	//We will offset the data by 56 levels(7 bytes) from the start of level completed progress.
	//Maximum 56 levels per pack, can store save progress for 2 episodes in one block
	SetLevelCompleted(map+56);
}

bool HasMetLevelPar(u8 map){//Same concept as above
	return IsLevelCompleted(map+56);
}

bool AllLevelsCompleted(){
	for(u8 i=0;i<NUMLEVELS;i++){
		if(!IsLevelCompleted(i))
		  return false;
	}
	return true;
}


void StartMusicTrack(u8 track){
	
	MusicStart((track >= 1u && track <= 4u) ? track : 5u);
	
}


void GuiScreenFlush();
//This whole gui is a mess. Enjoy...

void SetGuiState(u8 state){
	guijuststarted = true;
	guistate = state;
}

void AttractMode(){
	if(demonum==NUMDEMOS){demonum = 0;}
	PlayDemo(demonum++);
}

void __attribute__((noinline)) DrawMenu(u8 x, u8 y, u8 w, u8 h){
	u8 *row = &vram[(u16)y*30u + x];
	u8 m = (u8)(MENUSTART + RAM_TILES_COUNT);
	for(u8 i = 0u; i <= h; i++, row += 30u){
		u8 l = (u8)(m+2u), mid = (u8)(FONTSTART+RAM_TILES_COUNT), r = (u8)(m+3u);
		if(!i)       { l = (u8)(m+5u); mid = m;           r = (u8)(m+6u); }
		else if(i==h){ l = (u8)(m+7u); mid = (u8)(m+1u);  r = (u8)(m+8u); }
		row[0] = l;
		memset(row + 1u, mid, (u8)(w - 1u));
		row[w] = r;
	}
}

void __attribute__((noinline)) DrawOpeningMenu(u8 x, u8 y, u8 w, u8 h, s8 speed){
	u8 d = (u8)(-speed);
	for(u8 mt=1; mt<=w; mt++){ DrawMenu(x,y,mt,1); WaitVsync(d); }
	for(u8 mt=1; mt<=h; mt++){ DrawMenu(x,y,w,mt); WaitVsync(d); }
}

void __attribute__((noinline)) FillScreen(u8 t){
	memset(vram, (u8)(t+RAM_TILES_COUNT), 30u*28u);
}

void GuiScreenFlush(){
	guijuststarted = false;
	WaitVsync(1);
	FillScreen(2);
	ClearSprites();
	FadeOut(0,true);
}

void CloseGui(){
	guistate = 0;
	guijuststarted = 0;
	WaitVsync(1);
	SetTileTable(GameTiles);
	FadeIn(5,false);
}

void VramFillWindow(u8 x, u8 y, u8 w, u8 h, u8 rt){
	int off = 0;
	int roff = rt*64;
	for(u8 j=y;j<y+h;j++)
	for(u8 i=x;i<x+w;i++)
		vram[(j*30)+i+roff] = off++;
}

void LinearWindow(u8 x, u8 y, u8 w, u8 h, int t){
	for(u8 j=y;j<y+h;j++)
	for(u8 i=x;i<x+w;i++){
		vram[(j*30)+i] = RAM_TILES_COUNT+t;
		t++;
	}
}

static void SokoDataErrorMenu(){
	SetUserRamTilesCount(0);
	SetSpriteVisibility(true);
	ClearSprites();
	DrawMenu(5,9,20,7);
	static const char k_err[] PROGMEM =
		"\x07\x0A" "SD3DATA3ERROR\0\x07\x0C" "SOKOWRLD4UZE\0\x07\x0D" "DATA3NOT3FOUND\0\x07\x0F" "PRESS3START\0";
	SokoPrintPacked(k_err);
	while(true){
		FillPad();
		if(StartDown() || SelectDown()) break;
		WaitVsync(1);
	}
	sokodataready=0;
}

static const u8 k_title_x[5] PROGMEM = { 64, 96, 112, 128, 160 };
static void __attribute__((noinline)) draw_title_worker(u8 i, u8 ybase, u8 fbase, u8 flop, u8 alt){
	tileset = i;
	u8 y = (i==0 || i==4) ? ybase : (u8)(ybase+16u);
	u8 f = (alt && (i&1u)) ? (u8)(fbase + 1u - flop) : (u8)(fbase + flop);
	DrawSpriteTile(pgm_read_byte(&k_title_x[i]), y, f);
}
static bool EpisodeSelect(){
	SetUserRamTilesCount(0);
	SetSpriteVisibility(true);
	u8 sel = episode;
	DrawMenu(8,9,13,5);
	print(10,10,PSTR("SELECT3PACK"));
	/* print() uses the game's compact pseudo-character mapping: ASCII '1' is
	 * actually a menu-corner tile. Draw the real numeric glyphs directly. */
	print(9,12,PSTR("EPISODE3"));
	print(9,13,PSTR("EPISODE3"));
	SetTile(17,12,FONTSTART+5); /* digit 1 */
	SetTile(17,13,FONTSTART+6); /* digit 2 */
	while(true){
		FillPad();
		if(UpDown() || DownDown()) sel ^= 1u;
		else if(StartDown()){ episode=sel; return true; }
		else if(SelectDown()) return false;
		/* MENUSTART+4 already contains the left window border, so replace the
		 * actual border tile instead of drawing a second border one cell inside. */
		SetTile(8,12,MENUSTART+2); SetTile(8,13,MENUSTART+2);
		SetTile(8,(u8)(12u+sel),MENUSTART+4);
		WaitVsync(1);
	}
}

void MainMenu(){
	static bool firstrun = false;
	/* Title animation needs all 30 Mode-3 RAM tiles available to its five
	 * simultaneous 16x16 sprites. Never inherit an editor/demo reservation. */
	SetUserRamTilesCount(0);
	SetSpriteVisibility(true);
	custommode=0; editortest=0;
	int idleticks = 0;
	cursorpos = 0;
	tileset = 0;
	u8 t;
	
	graphicspreference = false;
	musicpreference = false;

	ClearSprites();
	FillScreen(BLANKT);
	WaitVsync(1);
	FadeIn(2,false);

	if(!firstrun){
		MusicStart(1);
		musicplaying = true;
		tracknum = 1;
		firstrun = true;
	}

	WaitVsync(1);
	ClearSprites();
	bool flop = true;
	u8 flopcount = 4;
	for(u8 yoff = 22;yoff>2;yoff--){
		for(u8 y=0;y<4;y++){
			for(u8 x=0;x<14;x++){
				t = pgm_read_byte(&TitleMap[((y)*14)+x]);
				vram[((y+yoff)*30)+x+8] = t+169+RAM_TILES_COUNT;
			}
		}
		spritecount = 0;
		for(u8 i=0;i<5;i++) draw_title_worker(i, (u8)((yoff<<3)+16u), 3u, flop, 1u);
		WaitVsync(1);
		memset(&vram[((u16)(yoff+4u)*30u)+10u], BLANKT+RAM_TILES_COUNT, 10u);
		if(!--flopcount){ flop = !flop; flopcount = 4; }
		WaitVsync(1);
	}

	WaitVsync(20);

	DrawOpeningMenu(19,17,10,7,-4);
	static const char k_mm[] PROGMEM =
		"\x14\x12" "NEW3GAME\0\x14\x13" "CONTINUE\0\x14\x14" "CO3OP\0\x14\x15" "CUSTOM\0\x14\x16" "EDITOR\0";
	SokoPrintPacked(k_mm);
	WaitVsync(40);

	while(true){
		FillPad();
		if(UpDown()){ if(cursorpos) cursorpos--; else cursorpos=4; idleticks=0; }
		else if(DownDown()){ cursorpos=(cursorpos<4)?(u8)(cursorpos+1):0; idleticks=0; }
		else if(StartDown()){
			if(!SokoDataOpen()){ SokoDataErrorMenu(); idleticks=0; continue; }
			guijuststarted = true;
			custommode = 0;
			level = 0;
			if(cursorpos <= 1){
				if(!EpisodeSelect()){ guistate=GMAINMENU; FadeOut(1,true); ClearSprites(); return; }
				guistate = GLEVELSELECT;
				if(cursorpos == 1){
					while(level < numlevels && IsLevelCompleted(level)) level++;
					if(level >= numlevels) level = numlevels-1;
				}
			}else if(cursorpos == 2){
				guistate = GCOOP;
			}else if(cursorpos == 3){
				guistate = GCUSTOMSELECT;
			}else{
				guistate = GEDITOR;
			}
			FadeOut(1,true);
			ClearSprites();
			return;
		}
		draw_cursor_col(19,18,5,cursorpos);
		if(++idleticks > TITLEWAITTIME){
			FadeOut(1,true);
			ClearSprites();
			guijuststarted = false;
			AttractMode();
			guijuststarted = true;
			return;
		}
		WaitVsync(1);
		if(++flopcount>7){ flop = !flop; flopcount = 0; }
		spritecount = 0;
		for(u8 i=0;i<5;i++) draw_title_worker(i, 40u, 5u, flop, 0u);
		WaitVsync(1);
	}
}


static void __attribute__((noinline)) igm_bak(bool restore){
	u16 off = 14u*64u;
	for(u8 y=5;y<10;y++) for(u8 x=5;x<10;x++){
		if(restore) SetMapTile(x,y,ram_tiles[off++]);
		else        ram_tiles[off++] = GetMapTile(x,y);
	}
}

void InGameMenu(){
	/* This legacy menu keeps 25 logical map cells in RAM tile 14 across many
	 * VSyncs. Reserve through tile 14 while the menu is open. */
	ReserveUserRamTiles(INGAME_MENU_RAM_TILES);
	cursorpos = 0;
	u8 oldgfx = tileset, oldtrack = tracknum, gfxnum = tileset;
	igm_bak(false);
	
	ClearSprites();
	DrawMenu(10,10,8,8);
	WaitVsync(1);
	static const char k_igm[] PROGMEM =
		"\x0B\x0B" "BACK\0\x0B\x0C" "RETRY\0\x0B\x0D" "GIVEUP\0\x0B\x0E" "SOLVE\0\x0B\x0F" "BGM\0\x0B\x10" "GFX\0\x0B\x11" "QUIT\0";
	SokoPrintPacked(k_igm);
	//now replace those ugly blocky corners with rounded ram tiles
	//...
	while(true){
		FillPad();
		if(UpDown() && cursorpos > 0)	  {cursorpos--;}
	  else if(DownDown() && cursorpos < 6){cursorpos++;}
	  else if(StartDown()){
		  if(cursorpos==3 && custommode){ MouseInvalid(); continue; }
		  igm_bak(true);
			
		 guijuststarted = false;
		 guistate = 0;
		 RestoreUserRamTiles();
		 if(cursorpos == 0){//back
			 tracknum = oldtrack;
			tileset = oldgfx;
		 }
		 else if(cursorpos == 1){//retry
			  RetryLevel();
		 }
		 else if(cursorpos == 2){//give up
			DoScreenOutEffect();
			guijuststarted = true;
			  guistate = custommode ? GCUSTOMSELECT : GLEVELSELECT;
		 }
		 else if(cursorpos == 3){//solve
			  // DoScreenOutEffect();
			PlayDemo(level);
			ClearSprites();
			guijuststarted = true;
			guistate = GLEVELSELECT;
		 }
		 else if(cursorpos == 4){//bgm
			StopSong();
			WaitVsync(2);
			musicoff = (tracknum == 0u || tracknum > 5u);
			musicplaying = !musicoff;
			musicpreference = !musicoff && (tracknum != (u8)(tileset + 1u));
			preferredtrack = tracknum;
			if(musicplaying) StartMusicTrack(tracknum);
		 }
		 else if(cursorpos == 5){//gfx
			graphicspreference = (gfxnum != tileset);
			if(graphicspreference){ Render(); SwapTileSet(gfxnum); }
		 }
		 else{//quit
				guistate = GMAINMENU;
			guijuststarted = true;
			DoScreenOutEffect();//there is a strange bug here, apply band-aid
			ClearSprites();
			FillScreen(BLANKT);
		 }
		 return;
	  }
	  if(cursorpos == 4 || cursorpos == 5){
		 u8 *p = (cursorpos == 4) ? &tracknum : &gfxnum;
		 u8 mx = (cursorpos == 4) ? 5u : 4u;
		 if(*p > 0 && LeftDown()) (*p)--;
		 else if(*p < mx && RightDown()) (*p)++;
	  }
	  u8 def_ts = CurrentDefaultTileset();
	  if(!tracknum || tracknum == 255u) print(15,15,PSTR("OFF"));
	  else{ SetTile(16,15,FONTSTART); SetTile(17,15,(tracknum==(u8)(def_ts+1u))?(FONTSTART+2):FONTSTART); printb(15,15,tracknum); }
	  printb(15,16,gfxnum+1u); SetTile(17,16,(def_ts==gfxnum)?(FONTSTART+2):FONTSTART);
	  draw_cursor_col(10,11,7,cursorpos);
	  WaitVsync(1);
	}
};


/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////


void VictoryMenu(){
	StopSong();

	poffset = px*16;//move the player off the screen
	px = 0;
	bx = 255;
	pstate = RIGHT;	
	guijuststarted = false;
	while(poffset < (28*8)){
		poffset += 2;
		if(pftime){pftime--;}else{pftime = 4;pframe=!pframe;}
	  Render();
	}
	ClearSprites();

	MusicStart(0);
	musicplaying = false;//make sure this is reloaded if necessary inside LoadLevel
	
	WaitVsync(10);
	DoScreenOutEffect();
	WaitVsync(1);
	FillScreen(BLANKT);
	FadeOut(1,true);//go blank so we avoid graphical artifacts

	int m = moves, p = pushes;
	CalculateOptimum(level);
	FillScreen(BLANKT);

	SetLevelCompleted(level);
	if(m <= optimummoves)
		SetMetLevelPar(level);

	FadeIn(1,true);

	DrawOpeningMenu(9,15,11,10,-2);

	static const char k_vm[] PROGMEM =
		"\x0A\x10" "MOVES\0\x0A\x11" "PUSHES\0\x0B\x15" "CPU3BEST\0\x0A\x17" "MOVES35\0\x0A\x18" "PUSHES5\0";
	SokoPrintPacked(k_vm);
	bool par_m = (m <= optimummoves), par_p = (p <= optimumpushes);
	if(par_m) SetTile(16,16,FONTSTART+2);
	if(par_p) SetTile(16,17,FONTSTART+2);
	printi(19,16,m);
	printi(19,17,p);
	print((par_m && par_p) ? 11 : 13, 19,
	      (par_m && par_p) ? PSTR("GREAT444") : PSTR("OK44"));
	printi(19,23,optimummoves);
	printi(19,24,optimumpushes);
	
	WaitVsync(1);

	u8 lvl = (u8)(level + 1u);

	u8 banneroff = 29;
	for(u8 i=0;i<90;i++){
		memset(&vram[12*30], BLANKT+RAM_TILES_COUNT, 60u);
		printrainbow(banneroff,12,PSTR("STAGE3333CLEARED"),0,0xC0,0x00,i%5);
		if(banneroff < 30-9){
		  if(lvl>9) printdigitoverlaid((u8)(banneroff+6u),12,(u8)(lvl/10u),21);
		  printdigitoverlaid((u8)(banneroff+7u),12,(u8)(lvl%10u),20);
	  }

	  if(banneroff > 7)
		  banneroff--;
		  

	  for(u8 i=0;i<6;i++){
		  FillPad();
		  if(StartDown()){
			  StopSong();
			WaitVsync(1);
			return;
			}

  
			 WaitVsync(1);
	  }
	}
	StopSong();
	WaitVsync(1);
}


/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////


static void DrawLevelSelectHeaderStatus(){
	/* FONTSTART+2 is the star glyph and FONTSTART+3 is the dash glyph.  The
	 * original source reached them indirectly with print("5")/print("6"). */
	print(1,1,PSTR("E"));
	SetTile(2,1,(u8)(FONTSTART+5+episode)); /* E1 / E2 */
	SetTile(26,1,levelcompleted ? FONTSTART+2 : FONTSTART+3);
	SetTile(27,1,levelparmet    ? FONTSTART+2 : FONTSTART+3);
}

static const char k_stage_t0[] PROGMEM = "AMERICA";
static const char k_stage_t1[] PROGMEM = "EGYPT";
static const char k_stage_t2[] PROGMEM = "CHINA";
static const char k_stage_t3[] PROGMEM = "SOUTHPOLE";
static const char k_stage_t4[] PROGMEM = "JAPAN";
static const char *const k_stage_names[5] PROGMEM = {
	k_stage_t0, k_stage_t1, k_stage_t2, k_stage_t3, k_stage_t4
};

static bool __attribute__((noinline)) list_step(u8 *pos, u8 maxv){
	u8 p = *pos;
	if     (BtnHit(BTN_SL) && p)      p = (p < 10u) ? 0u : (u8)(p - 10u);
	else if(BtnHit(BTN_SR) && p<maxv) p = (p + 10u >= maxv) ? maxv : (u8)(p + 10u);
	else if(LeftDown()     && p)      p--;
	else if(RightDown()    && p<maxv) p++;
	else return false;
	*pos = p;
	return true;
}

void LevelSelect(){
	WaitVsync(1);
	FadeIn(1,false);
	FillScreen(BLANKT);
	WaitVsync(1);
	u8 mappos = level;
	u8 coff = 0;
	u8 cwait = 30;
	LoadLevel(false,true);

	DrawMenu(0,0,29,2);
	DrawLevelSelectHeaderStatus();

	while(true){
		FillPad();
		if(StartDown()){
			guijuststarted = false;
			guistate = 0;
			level = mappos;
			LoadLevel(false,false);
			return;
		}
		if(list_step(&mappos, NUMLEVELS-1u)){
			DoScreenOutEffect();
			level = mappos;
			LoadLevel(true,true);
			DrawMenu(0,0,29,2);
			DrawLevelSelectHeaderStatus();
			FadeIn(2,false);
		}
		if(!cwait){
			cwait = 30;
			const char *nm = (const char *)pgm_read_word(&k_stage_names[tileset < 5u ? tileset : 4u]);
			print(6,1,PSTR("STAGE"));
			printrainbow(15,1,nm,16,0,0,coff++);
			printb(12,1,mappos+1u);
			if(coff > 3u) coff = 0u;
		}else cwait--;

		spritecount = 0;
		DrawSpriteTile((u8)(px<<4),(u8)(py<<4),(u8)(5+(cwait>14)));
		WaitVsync(1);
	}
}


/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////


static void __attribute__((noinline)) EditorDrawMap(){
	tileset=editortileset;
	for(u8 y=0;y<LEVELHIGH;y++) for(u8 x=0;x<LEVELWIDE;x++) SetMapTile(x,y,EditorGet(x,y));
}

static u8 EditorSelectedTrack(){
	return editormusic ? editormusic : (u8)(editortileset+1u);
}

static void EditorPreviewMusic(){
	u8 wanted=EditorSelectedTrack();
	if(wanted>=1u && wanted<=5u && (!musicplaying || tracknum!=wanted)){
		tracknum=wanted;
		StartMusicTrack(wanted);
		musicplaying=true;
	}
}

static void EditorPaint(u8 x,u8 y){
	if(x>=LEVELWIDE || y>=LEVELHIGH) return;
	u8 old=EditorGet(x,y);
	if(editorbrush==EDITOR_BRUSH_PLAYER){
		if(IsSolid(old)){ EditorSet(x,y,FLOOR); SetMapTile(x,y,FLOOR); }
		editorpx=x; editorpy=y;
	}else{
		EditorSet(x,y,editorbrush);
		if(x==editorpx && y==editorpy && IsSolid(editorbrush)) editorpx=editorpy=255u;
		SetMapTile(x,y,editorbrush);
	}
}

/* Rectangle preview never changes the packed editor map. It restores the
 * previous preview from that map, then overlays a flashing checkerboard using
 * the current brush. Cost scales with the selected rectangle and needs no
 * additional map-sized SRAM buffer. */
static void EditorRestoreRectPreview(){
	if(!editorpreviewvalid) return;
	tileset=editortileset;
	for(u8 y=editorpreviewy0;y<=editorpreviewy1;y++)
	for(u8 x=editorpreviewx0;x<=editorpreviewx1;x++) SetMapTile(x,y,EditorGet(x,y));
	editorpreviewvalid=0;
}

static void EditorCancelRect(){
	EditorRestoreRectPreview();
	editorrectactive=0;
}

static void __attribute__((noinline)) EditorRectBounds(u8 x, u8 y, u8 *b){
	b[0]=(editorrectx<x)?editorrectx:x; b[1]=(editorrectx>x)?editorrectx:x;
	b[2]=(editorrecty<y)?editorrecty:y; b[3]=(editorrecty>y)?editorrecty:y;
}

static void EditorDrawRectPreview(){
	if(!editorrectactive || editorbrush==EDITOR_BRUSH_PLAYER) return;
	EditorRestoreRectPreview();
	u8 cx=(u8)(mousex>>4), cy=(u8)(mousey>>4);
	if(cx>=LEVELWIDE) cx=LEVELWIDE-1u;
	if(cy>=LEVELHIGH) cy=LEVELHIGH-1u;
	u8 b[4];
	EditorRectBounds(cx, cy, b);
	editorpreviewx0=b[0]; editorpreviewx1=b[1]; editorpreviewy0=b[2]; editorpreviewy1=b[3]; editorpreviewvalid=1;
	u8 phase=(u8)((GetVsyncCounter()>>3)&1u);
	tileset=editortileset;
	for(u8 y=b[2];y<=b[3];y++) for(u8 x=b[0];x<=b[1];x++)
		if(((x+y)&1u)==phase) SetMapTile(x,y,editorbrush);
}

static void EditorClick(u8 x,u8 y){
	if(x>=LEVELWIDE || y>=LEVELHIGH) return;
	if(editortool==EDITOR_TOOL_PAINT){ EditorPaint(x,y); return; }
	if(editorbrush==EDITOR_BRUSH_PLAYER){ MouseInvalid(); editortool=EDITOR_TOOL_PAINT; return; }
	if(!editorrectactive){ editorrectx=x; editorrecty=y; editorrectactive=1; return; }
	EditorRestoreRectPreview();
	u8 b[4];
	EditorRectBounds(x, y, b);
	u8 x0=b[0], x1=b[1], y0=b[2], y1=b[3];
	editorrectactive=0;
	for(u8 yy=y0;yy<=y1;yy++) for(u8 xx=x0;xx<=x1;xx++) EditorPaint(xx,yy);
}

static void EditorFrame(){
	EditorDrawRectPreview();
	spritecount=0;
	if(editorpx<LEVELWIDE && editorpy<LEVELHIGH){ tileset=editortileset; DrawSpriteTile(editorpx<<4,editorpy<<4,5); }
	PutSprite(mousex,mousey,MOUSE_CURSOR_TILE,false);
	HideSprites(spritecount,MAX_SPRITES);
	WaitVsync(1);
}

static void EditorPaletteFrame(){
	spritecount=0;
	if(mousepresent) PutSprite(mousex,mousey,MOUSE_CURSOR_TILE,false);
	HideSprites(spritecount,MAX_SPRITES);
	WaitVsync(1);
}

static void EditorPaletteValues(){
	/* GFX/MUSIC/TOOL/SLOT use D-pad left/right.  The same visible < and >
	 * tiles are direct mouse targets. */
	for(u8 y=13;y<=16;y++){
		memset(&vram[(u16)y*30u + 14u], FONTSTART+RAM_TILES_COUNT, 8u);
		SetTile(13,y,EDITOR_LEFT_ARROW_TILE);
		SetTile(22,y,EDITOR_RIGHT_ARROW_TILE);
	}
	printb(17,13,editortileset+1u);
	if(!editormusic) print(16,14,PSTR("DEF"));
	else SetTile(17,14,(u8)(FONTSTART+4u+editormusic));
	print((editortool==EDITOR_TOOL_RECT)?16:15,15,(editortool==EDITOR_TOOL_RECT)?PSTR("RECT"):PSTR("PAINT"));
	printb(17,16,editorslot+1u);
}

static u8 __attribute__((noinline)) wrap_step(u8 v, s8 d, u8 maxv){
	if(d < 0) return v ? (u8)(v-1u) : maxv;
	return (v < maxv) ? (u8)(v+1u) : 0u;
}

static void __attribute__((noinline)) EditorSetBrush(u8 b){
	editorbrush = b;
	EditorCancelRect();
	if(editorbrush == EDITOR_BRUSH_PLAYER) editortool = EDITOR_TOOL_PAINT;
}

static void __attribute__((noinline)) EditorChangeOption(u8 row, s8 d){
	if(row==7u){ editortileset = wrap_step(editortileset, d, NUMTILESETS-1u); if(!editormusic) EditorPreviewMusic(); }
	else if(row==8u){ editormusic = wrap_step(editormusic, d, 5u); EditorPreviewMusic(); }
	else if(row==9u){ EditorCancelRect(); if(editorbrush==EDITOR_BRUSH_PLAYER){ editortool=EDITOR_TOOL_PAINT; MouseInvalid(); } else editortool ^= 1u; }
	else if(row==10u){ editorslot = wrap_step(editorslot, d, CUSTOM_LEVEL_COUNT-1u); }
}

/* Returns 1=test, 2=exit, otherwise close palette. */
static const char k_ep_packed[] PROGMEM =
	"\x08\x06" "SKY\0\x08\x07" "FLOOR\0\x08\x08" "TARGET\0\x08\x09" "BLOCK\0\x08\x0A" "BOX3TARGET\0"
	"\x08\x0B" "WALL\0\x08\x0C" "PLAYER\0\x08\x12" "SAVE\0\x08\x13" "LOAD\0\x08\x14" "NEW\0"
	"\x08\x15" "TEST\0\x08\x16" "EXIT\0\x08\x17" "BACK\0";

static u8 EditorPalette(){
	/* Opening on the current brush makes the most common operation fast. */
	u8 row=editorbrush;
	mouselefthit=mouserighthit=0;
	DrawMenu(5,4,19,20);
	print(7,5,PSTR("BRUSH33SELECT"));
	SokoPrintPacked(k_ep_packed);
	print(7,13,PSTR("GFX")); print(7,14,PSTR("MUSIC")); print(7,15,PSTR("TOOL")); print(7,16,PSTR("SLOT"));
	while(true){
		/* The menu arrow owns the left border at x=5.  A star marks the current
		 * brush separately from the navigation row. */
		draw_cursor_col(5,6,11,(row<=10u)?row:255u);
		draw_cursor_col(5,18,6,(row>10u)?(u8)(row-11u):255u);
		for(u8 i=0;i<7;i++) SetTile(6,6+i,(i==editorbrush)?FONTSTART+2:FONTSTART);
		EditorPaletteValues();
		FillPad();
		u8 mx=mousex>>3, my=mousey>>3;
		if(mouserighthit){ mouserighthit=0; return 0; }

		if(UpDown()) row = wrap_step(row, -1, 16u);
		else if(DownDown()) row = wrap_step(row, 1, 16u);
		if(row>=7u && row<=10u){
			if(LeftDown()) EditorChangeOption(row,-1);
			else if(RightDown()) EditorChangeOption(row,1);
		}

		bool activate=StartDown() || BtnHit(BTN_A);
		if(mouselefthit){
			mouselefthit=0;
			bool inx = (mx>=6u && mx<=22u);
			/* Brush is the common operation: one click selects and closes. */
			if(my>=6 && my<=12 && inx){ EditorSetBrush((u8)(my-6)); return 0; }
			/* Only the visible arrow tiles alter option values. */
			if(my>=13 && my<=16 && (mx==13u || mx==22u)){
				row=(u8)(7u+(my-13u));
				EditorChangeOption(row,(mx==13u)?-1:1);
				continue;
			}
			if(my>=18 && my<=23 && inx){ row=(u8)(11u+(my-18u)); activate=true; }
		}
		if(activate){
			if(row<=6u){ EditorSetBrush(row); return 0; }
			/* On an option row A/START is a convenient 'next' operation; D-pad
			 * left/right remains the primary joypad control. */
			if(row>=7u && row<=10u){ EditorChangeOption(row,1); continue; }
			EditorCancelRect();
			if(row==11u){ if(!SokoEditWriteSlot(editorslot)){MouseInvalid();} else TriggerFx(SFX_TARGET,SFX_TARGET_VOL,false); }
			else if(row==12u){ if(!EditorLoadSlot(editorslot)) MouseInvalid(); else return 0; }
			else if(row==13u){ EditorNewMap(); return 0; }
			else if(row==14u) return 1;
			else if(row==15u) return 2;
			else return 0;
		}
		EditorPaletteFrame();
	}
}

static void EditorTest(){
	if(!EditorCanTest()){ MouseInvalid(); return; }
	EditorCancelRect();
	ReserveUserRamTiles(EDITOR_RAM_TILES);
	FadeOut(2,true); ClearSprites(); LoadEditorMapForTest();
	guistate=0; guijuststarted=false; editortest=1; mouselefthit=mouserighthit=0;
	RestoreUserRamTiles(); /* editortest keeps the packed editor map reserved */
	FadeIn(2,false);
	while(editortest){
		Input(); if(!editortest) break;
		Logic(); if(!editortest) break;
		Render();
	}
	/* Switch back to editor state before any helper is allowed to lower the
	 * reservation; otherwise a blocking fade could let the blitter overwrite
	 * the map that must be restored after test play. */
	guistate=GEDITOR;
	MouseCancelRoute(); mousepushclick=0; FadeOut(2,true); ClearSprites();
	guijuststarted=false; EditorDrawMap(); FadeIn(2,false);
}

static void EditorRestoreMusic(u8 oldtrack, bool oldplaying){
	if(oldplaying && oldtrack>=1u && oldtrack<=5u){ tracknum=oldtrack; StartMusicTrack(oldtrack); musicplaying=true; }
	else{ StopSong(); tracknum=oldtrack; musicplaying=false; }
}

static u8 __attribute__((noinline)) clamp_step16(u8 v, s8 d, u8 maxv){
	if(d < 0) return (v < 16u) ? 0u : (u8)(v - 16u);
	return (v >= maxv) ? maxv : (u8)(v + 16u);
}

static void Editor(){
	u8 oldtrack=tracknum; bool oldmusicplaying=musicplaying;
	ReserveUserRamTiles(EDITOR_RAM_TILES);
	DoScreenOutEffect(); custommode=0; mouselefthit=mouserighthit=0;
	editorrectactive=editorpreviewvalid=0;
	if(!EditorLoadSlot(editorslot)) EditorNewMap();
	EditorDrawMap(); EditorPreviewMusic(); FadeIn(2,false); guijuststarted=false;
	while(true){
		FillPad();
		if(UpDown()) mousey = clamp_step16(mousey, -1, (LEVELHIGH-1u)*16u);
		else if(DownDown()) mousey = clamp_step16(mousey, 1, (LEVELHIGH-1u)*16u);
		if(LeftDown()) mousex = clamp_step16(mousex, -1, (LEVELWIDE-1u)*16u);
		else if(RightDown()) mousex = clamp_step16(mousex, 1, (LEVELWIDE-1u)*16u);
		bool open_pal = false;
		if(mousepresent && mouselefthit){ mouselefthit=0; EditorClick(mousex>>4,mousey>>4); }
		if(mousepresent && mouserighthit){
			mouserighthit=0;
			if(editorrectactive){ EditorCancelRect(); }
			else open_pal = true;
		}
		if(BtnHit(BTN_SL)) EditorSetBrush(wrap_step(editorbrush, -1, EDITOR_BRUSH_PLAYER));
		if(BtnHit(BTN_SR)) EditorSetBrush(wrap_step(editorbrush,  1, EDITOR_BRUSH_PLAYER));
		if(BtnHit(BTN_A)) EditorClick(mousex>>4,mousey>>4);
		if(StartDown()){ EditorCancelRect(); open_pal = true; }
		if(open_pal){
			u8 action=EditorPalette(); EditorDrawMap();
			if(action==1){ EditorTest(); EditorDrawMap(); }
			else if(action==2){ FadeOut(2,true); guijuststarted=true; guistate=GMAINMENU; EditorRestoreMusic(oldtrack,oldmusicplaying); RestoreUserRamTiles(); return; }
		}
		EditorFrame();
	}
}

static void CustomLevelSelect(){
	FadeOut(1,true); FillScreen(BLANKT); ClearSprites(); FadeIn(1,false);
	u8 pos=customslot; bool reload=true, valid=false;
	while(true){
		if(reload){
			FillScreen(BLANKT); valid=LoadCustomLevel(pos,false,true); custommode=0;
			DrawMenu(0,0,29,2);
			print(4,1,PSTR("CUSTOM3LEVEL")); printb(18,1,pos+1u);
			if(!valid) print(22,1,PSTR("EMPTY"));
			reload=false;
		}
		FillPad();
		if(SelectDown()){ guijuststarted=true; guistate=GMAINMENU; return; }
		if(list_step(&pos, CUSTOM_LEVEL_COUNT-1u)) reload=true;
		else if(StartDown()){
			if(!valid){ MouseInvalid(); }
			else{ customslot=pos; custommode=1; guijuststarted=false; guistate=0; LoadCustomLevel(customslot,false,false); return; }
		}
		if(valid){ spritecount=0; DrawSpriteTile(px<<4,py<<4,5); HideSprites(spritecount,MAX_SPRITES); }
		WaitVsync(1);
	}
}


void OptionsMenu(){
	
	while(true){
		FillPad();
		WaitVsync(1);
	}
}


/*
void HelpMenu(){
	FillScreen(BLANKT);
	u8 coff = 0;
	u8 coffcount = 0;
	cursorpos = 0;
	FadeIn(1,true);
	
	DrawOpeningMenu(0,25,5,2,0);
	DrawOpeningMenu(2,2,21,6,0);
	DrawOpeningMenu(10,18,16,5,0);
	
 //  DrawMenu(10,18,16,8);
	print(11,19,strHelpMenu2);
	print(11,20,strHelpMenu3);
	//print(11,21,strHelpMenu4);
	print(11,21,strHelpMenu5);
	//print(11,23,strHelpMenu6);
	print(11,22,strBack);
	printramtiles(10,17,strHelpMenu1,0,0xC0,0x00);
//	print(11,24,strHelpMenu7);
	while(true){
		FillPad();
	  if(UpDown() && cursorpos > 0)		 {cursorpos--;DrawMenu(2,2,21,6);}
	  else if(DownDown() && cursorpos < 3){cursorpos++;DrawMenu(2,2,21,6);}
	  else if(StartDown()){
			if(cursorpos == 0){

		 }
		 else{
				guistate = GMAINMENU;
			 FadeOut(1,true);
			 FadeIn(1,false);
			 return;
		 }
  
	  }

	  for(u8 i=0;i<4;i++){SetTile(10,19+i,MENUSTART+2);}//blank out cursor
		SetTile(10,19+cursorpos,MENUSTART+4);
	  //Draw the menu specific stuff
	  if(cursorpos == 0){//game controls
			print(3,3,strControls1);
			print(3,4,strControls2);
			print(3,5,strControls3);
			print(3,6,strControls4);
			print(3,7,strControls5);
	  }
	  else if(cursorpos == 1){//game basics
			print(3,3,strGameBasics1);
			print(3,4,strGameBasics2);
			print(3,5,strGameBasics3);
			print(3,6,strGameBasics4);
			print(3,7,strGameBasics5);
	  }
	  else if(cursorpos == 2){//editor controls
			print(3,3,strEdControls1);
			print(3,4,strEdControls2);
			print(3,5,strEdControls3);
			print(3,6,strEdControls4);
			print(3,7,strEdControls5);
			print(3,7,strEdControls6);
			print(3,7,strEdControls7);
	  }
	  else{//back
			print(3,3,strHelpMenu7);
	  }
	  if(coffcount < 5){coffcount++;}else{coffcount=0;coff++; if(coff>4){coff = 0;}}
		printrainbow(1,26,strMainMenu4,19,0,0,coff);
	  WaitVsync(1);
	}
}
*/

void __attribute__((noinline)) DoScreenOutEffect(){
	ClearSprites();
	FadeOut(2,true);
}






void ColorSection(u8 x, u8 y, u8 w, u8 h, u8 c, u8 rt){//fill a section with color
	for(u8 j=y;j<y+h+1;j++){
	for(u8 i=x;i<x+w+1;i++){//first set up the section with the ram tile index
		vram[(j*30)+i] = rt;
	  }
	}
	int off = rt<<6;//get offset to the ram tile we are using
	for(u8 i=0;i<64;i++){ram_tiles[off++] = c;}
}

const char strIntro1[] PROGMEM = "UZEBOX";

void GameIntro(){
#ifndef NOINTRO
	FillScreen(FONTSTART-1);
	FadeIn(2,false);
	for(u8 i=0;i<10;i++){
		if(i==3u){ WaitVsync(35); continue; }
		printramtilesfancy(13,14,strIntro1,22,0xFF,8-i,0xC0,0);
		WaitVsync(10);
	}
	WaitVsync(50);
	FadeOut(3,true);
	FadeIn(1,false);

/*

	tileset = 1;
	u8 xpos = 27;
	u8 flop = false;
	while(xpos > 4){
		printramtiles(xpos,14,strIntro1,22,0xC0,0);
		for(u8 i=xpos+6;i<30;i++){SetTile(i,14,FONTSTART-1);}//vram[(14*30)+i] = 29;}
	  xpos--;
	  spritecount = 0;
	  tileset = 0;
		DrawSpriteTile((xpos+7)*8,(13*8),11+flop);
		WaitVsync(4);
	  flop = !flop;
	}

	while(xpos < 30-9){
		printramtiles(xpos,14,strIntro1,22,0xC0,0);
		for(u8 i=xpos-1;i>0;i--){SetTile(i,14,FONTSTART-1);}//vram[(14*30)+i] = 29;}
	  xpos++;
	  spritecount = 0;
	  tileset = 0;
		DrawSpriteTile((xpos+5)<<3,(13*8),11+flop);
		tileset = 2;
		DrawSpriteTile((xpos-3)<<3,(13*8),15+flop);
		tileset = 4;
		DrawSpriteTile((xpos-4)<<3,(13*8),15+flop);
	  WaitVsync(4);
	  flop = !flop;
	}

	

	while(xpos > 12){
		printramtiles(xpos,14,strIntro1,22,0xC0,0);
		for(u8 i=xpos+6;i<30;i++){SetTile(i,14,FONTSTART-1);}//vram[(14*30)+i] = 29;}
	  xpos--;
	  spritecount = 0;
	  tileset = 0;
		DrawSpriteTile((xpos+7)<<3,(13*8),11+flop);
	  tileset = 1;
		DrawSpriteTile((xpos+8)<<3,(13*8),11+flop);
	  tileset = 2;
		DrawSpriteTile((xpos-1)<<3,(13*8),15+flop);
	  tileset = 4;
		DrawSpriteTile((xpos-2)<<3,(13*8),15+flop);
		WaitVsync(4);
	  flop = !flop;
	}


//	u8 ypos = 1;
	
	//Not enough time to draw 5 characters plus printramtile, trashing stack. 
	//So compose the sprites onto ram tiles so we don't have to process them anymore. Now it works?? I wont ask questions...

	u8 ypos = 1;
	while(ypos < (13*8)){
		tileset = 3;
	  spritecount = 20;
		DrawSpriteTile((15*8),ypos,6);
	  ypos += 8;
	  WaitVsync(3);
	}


  // HideSprites(0,MAX_SPRITES);

	for(u8 i=0;i<2;i++)
	for(u8 y=0;y<2;y++)
	for(u8 x=0;x<3;x++){
	//	vram[((y+13)*30)+x+19] = pgm_read_byte(&IntroMap[(y*3)+x]);
	//	vram[((y+13)*30)+x+10] = pgm_read_byte(&IntroMap[(y*3)+x+6]);
	}

	WaitVsync(1);
		

	for(u8 i=0;i<8;i++){
	  spritecount = 20;
		DrawSpriteTile(15*8,12*8,6-flop);
		printramtilesfancy(13,14,strIntro1,22,0xFF,8-i,0xC0,0);WaitVsync(10);
		flop = !flop;
	}
	
	for(u8 i=0;i<8;i++){
	  spritecount = 20;
		DrawSpriteTile((15*8),(12*8),6-flop);
		printramtilesfancy(13,14,strIntro1,22,0xFF,i,0xC0,0);WaitVsync(10);
		//flop = !flop;
	}

//	u8 r,t;
//	int off;
	tileset = 0;
	spritecount = 0;
	FadeOut(5,true);
	for(u8 k=0;k<64;k++){//we'll draw 64 pixels, eventually..
		do{
		  r = GetPrngNumber(0)%64;//get a random global index
		  t = ram_tiles[r];
		}
	  while(t == 0);//go until we find a pixel we haven't drawn

	  for(u8 i=0;i<11;i++){
		  off = i*64;
			ram_tiles[r+off] = 255;

		}
	  WaitVsync(1);//finish in clumps of 3
	}
	//WaitVsync(20);
	*/
#endif
}





#define ENDING_TEXT_OFFSET 64UL
void GameEnding(){
#ifndef NOENDING
	u8 buf[36];
	uint32_t off = ENDING_TEXT_OFFSET;
	FadeIn(3,false);
	FillScreen(BLANKT+1);
	WaitVsync(1);
	for(u8 li=0; li<12u; li++){
		if(li == 7u) WaitVsync(60);
		if(!SokoDataReadAt(off, buf, sizeof(buf))) break;
		u8 x = buf[0], y = buf[1], i = 2u;
		while(buf[i]){
			SetTile(x++, y, (u8)((buf[i++]&127u)+FONTSTART-51u));
			if(li < 11u) WaitVsync(8);
		}
		off += (uint32_t)(i + 1u);
	}
	WaitVsync(255);
#endif
}

void Gui(){
	if(!guistate)
		return;
	switch(guistate){
	case GMAINMENU:
	MainMenu();
	break;
	case GLEVELSELECT:
	LevelSelect();
	break;
	case GEDITOR:
	Editor();
	break;
	case GCUSTOMSELECT:
	CustomLevelSelect();
	break;
	case GCOOP:
	CoopMenu();
	break;
//	case GOPTIONS:
//	OptionsMenu();
//	break;

//	case GHELP:
//	HelpMenu();
//  break;

	case GVICTORY:
	VictoryMenu();
	break;
	case GINGAMEMENU:
	InGameMenu();
	break;
	}
}



void PostProcess();

void __attribute__((noinline)) Render(){
	if(guijuststarted){return;}
	char xoff = 0;
	char yoff = 0;
	u8 foff = 0;
	if(pstate & UP)		 {yoff=-poffset;foff= 1;}
	else if(pstate & DOWN){yoff= poffset;foff= 5;}
	else if(pstate & LEFT){xoff=-poffset;foff= 9;}
	else/*pstate & RIGHT*/{xoff= poffset;foff=13;}
	foff += pframe;
	if(pstate & PUSH){foff+=2;}
	spritecount = 0;
	DrawSpriteTile((px<<4)+xoff,(py<<4)+yoff,foff);
	if(bx != 255){DrawSpriteTile((bx<<4)+xoff,(by<<4)+yoff,0);}
	if(mousepresent && !guistate && !demoplaying) PutSprite(mousex,mousey,MOUSE_CURSOR_TILE,false);
	HideSprites(spritecount,MAX_SPRITES);
/*	PrintB(0,27,movepos);
	PrintB(4,27,nummoves);


	PrintB(7,27,movelist[0]);
	PrintB(10,27,movelist[1]);
	PrintB(13,27,movelist[2]);
	PrintB(16,27,movelist[3]);
	PrintB(19,27,movelist[4]);
*/
//	PostProcess();
	WaitVsync(1);
}

void __attribute__((noinline)) SetMapTile(u8 x, u8 y, u8 t){//this is relative to tileset
	u16 off = ((u16)y*60u)+(x<<1);
	t = (u8)((tileset*(NUMTILES<<2)) + (t<<2) + RAM_TILES_COUNT);
	vram[off+ 0] = t++;
	vram[off+ 1] = t++;
	vram[off+30] = t++;
	vram[off+31] = t;
}

void SwapTileSet(u8 newset){
	WaitVsync(1);
	u8 oldset,t;
	oldset = tileset;
	for(u8 y=0;y<14;y++){
		for(u8 x=0;x<15;x++){
			tileset = oldset;
		  t = GetMapTile(x,y);
			tileset = newset;
		  SetMapTile(x,y,t);
		}
		if(y == py){
		  Render();
		  WaitVsync(1);
		}
		else
			WaitVsync(2);
	}

	tileset = newset;
}

static void __attribute__((noinline)) put_spr_flags(u8 x, u8 y, u8 t, u8 flags){
	if(spritecount >= MAX_SPRITES) return;
	sprites[spritecount].x = x;
	sprites[spritecount].y = y;
	sprites[spritecount].tileIndex = t;
	sprites[spritecount].flags = flags;
	spritecount++;
}

void __attribute__((noinline)) DrawBgCrateSprite(u8 x, u8 y, u8 base){
	put_spr_flags(x, y, base++, SPRITE_BANK1);
	put_spr_flags((u8)(x+8u), y, base++, SPRITE_BANK1);
	put_spr_flags(x, (u8)(y+8u), base++, SPRITE_BANK1);
	put_spr_flags((u8)(x+8u), (u8)(y+8u), base, SPRITE_BANK1);
}

void __attribute__((noinline)) DrawSpriteTile(u8 x, u8 y, u8 f){
	if(!f){ DrawBgCrateSprite(x, y, (u8)(tileset*24u + 12u)); return; }
	u8 d = pgm_read_byte(&k_frame_desc[(u8)(f - 1u)]);
	u8 fl = (d & 0x80u) ? SPR_FLIP_X : 0u;
	u8 b = (u8)((tileset << 5) + (d & 0x7Fu));
	u8 x0 = fl ? (u8)(x + 8u) : x;
	u8 x1 = fl ? x : (u8)(x + 8u);
	put_spr_flags(x0, y, b++, fl);
	put_spr_flags(x1, y, b++, fl);
	put_spr_flags(x0, (u8)(y + 8u), b++, fl);
	put_spr_flags(x1, (u8)(y + 8u), b, fl);
}

static void __attribute__((noinline)) PutSprite(u8 x, u8 y, u8 t, bool flip){
	put_spr_flags(x, y, t, flip ? SPR_FLIP_X : 0u);
}



void DemoSetup();
void DemoShutdown();

bool DemoQuit(){
	demoplaying=false;guijuststarted=true;guistate=GMAINMENU;//return true;
	RestoreUserRamTiles();
	DoScreenOutEffect();
	//FadeOut(1,true);
	//FillScreen(BLANKT);
	WaitVsync(1);
	return true;
}

bool __attribute__((noinline)) PlayDemo(u8 demonum){//TODO, don't like this, should be part of input. oh well...

	u8 t,t2;
	u8 demopos = 0, demolen = 0;
	demoplaying = true;
	u8 speed = 0;
	u8 cwait = 30;
	u8 coff = 0;
	t2 = 0;

	ClearSprites();
	WaitVsync(1);

	level = demonum;
	LoadLevel(false,false);
	if(!SokoDataLoadSolution(level,&demolen)) return DemoQuit();
	FadeIn(1,true);
	Render();//draw player once
	printrainbow(12,27,PSTR("5DEMO5"),24,0xC0,0,0);

	WaitVsync(60);

	while(demopos < demolen){
		t = ram_tiles[SOLUTION_BUFFER_OFF+demopos++];
		if(!opentargets || t == 17) break;

		for(u8 i=0;i<4;i++, t>>=2){//each byte holds up to 4 moves
			if(opentargets) t2 = (u8)((1u << (t&3u)) | MOVE);
			pstate = t2;
			for(u8 s=0;s<16;s++){
				FillPad();
				if(StartDown()){ WaitVsync(1); return DemoQuit(); }
				Logic();
				if(BtnHit(BTN_SR)){ speed = (speed < 3u) ? (u8)((speed<<1)|1u) : 7u; Render(); }
				else if(BtnHit(BTN_SL)){ speed >>= 1; Render(); }
				for(u8 j=0;j<speed;j++){ Logic(); s++; }
				spritecount = 0;
				Render();
				if(!cwait){ cwait=30; printrainbow(12,27,PSTR("5DEMO5"),24,0xC0,0,coff++); if(coff>3u) coff=0u; }
				else cwait--;
			}
		}
	}
	return DemoQuit();
}

void __attribute__((noinline)) CalculateOptimum(u8 demonum){//scan through a demo and determine optimum moves/pushes
	u8 demopos = 0, demolen = 0;
	level = demonum;
	demoplaying = true;//avoid saving progress or anything else

	LoadLevel(false,true);
	if(!SokoDataLoadSolution(level,&demolen)){
		optimummoves = optimumpushes = 999;
		demoplaying = false;
		RestoreUserRamTiles();
		return;
	}
	gamestate |= SCANNINGOPTIMUM;

	while(demopos < demolen){
		u8 t = ram_tiles[SOLUTION_BUFFER_OFF+demopos++];
		if(!opentargets || t == 17) break;
		for(u8 i=0;i<4;i++, t>>=2){
			if(opentargets){
				pstate = (u8)((1u << (t&3u)) | MOVE);
				poffset = 0;  Logic();
				poffset = 16; Logic();
			}
		}
	}

	optimummoves = moves;
	optimumpushes = pushes;
	gamestate = 0;
	demoplaying = false;
	RestoreUserRamTiles();
}


void EngineInit(){
	/* BSS globals are zero-initialized by __do_clear_bss before main(). */
	guistate = GMAINMENU;
	guijuststarted = true;
	tracknum = 1;
	numlevels = NUMLEVELS;
	editorbrush = FLOOR;
	SetSpritesTileTable(GameSprites);
	SetSpritesTileBank(1, GameTiles);
	SetTileTable(GameTiles);
	SetMasterVolume(192);
	SetUserRamTilesCount(0);
	SetSpriteVisibility(true);
	GameIntro();
	if(SokoDataOpen()) PceAudioEnsureInit();
}
	
int main(){
	EngineInit();

	while(true){
		Input();
		Gui();
		Logic();
		Render();
	}
  
	return 0;
}

