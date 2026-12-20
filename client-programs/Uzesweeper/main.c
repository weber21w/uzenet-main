#include <avr/pgmspace.h>
#include <string.h>
#include <uzebox.h>
#include <stdint.h>
#include <stdlib.h>

#include "data/patches.inc"
#include "data/graphics.inc"
#include "data/music.inc" /* generated mconvert STREAM arrays */
#include "data/title.inc"

#define MINE_SWEEPER_ID 68
//#define DEBUGGING 1

// Keep all derived dimensions parenthesized.  The old MAXWIDTH macro was
// SCREEN_TILES_H-2 without outer parentheses, so MAXWIDTH/2 expanded to
// SCREEN_TILES_H-(2/2): 31 instead of the intended 15.  That pushed every
// 2x2-cell board off-screen and also doubled both packed field arrays.
#define MAXWIDTH          (SCREEN_TILES_H - 2)
#define MAXHEIGHT         (SCREEN_TILES_V - 8)
#define MAX_LOGICAL_WIDTH (MAXWIDTH / 2)
#define MAX_LOGICAL_HEIGHT (MAXHEIGHT / 2)
#define MAXMINES 99
#define MINMINES 10

#define OPEN 0
#define CLICKED 1
#define MINE 10
#define MINERED 11
#define MINEX 12
#define FLAG 13
#define QUESTION 14

#define GMAIN 1
#define GLOSE 10

#define BLANKT 13

#define NUMSONGS 5

#ifndef MOUSE_SIGNATURE
#define MOUSE_SIGNATURE 0x8000u
#endif
#ifndef BTN_MOUSE_LEFT
#define BTN_MOUSE_LEFT 0x0200u
#endif
#ifndef BTN_MOUSE_RIGHT
#define BTN_MOUSE_RIGHT 0x0100u
#endif

#define INPUT_DEVICE_PAD   0u
#define INPUT_DEVICE_MOUSE 1u
#define PAD_REPEAT_DELAY   10u
#define PAD_REPEAT_RATE    3u
#define COOP_TIMEOUT_FRAMES 600u /* 10 seconds at 60 Hz */
#define PLAYER_COUNT       2u
#define INPUT_EVENT_UI      0x01u
#define INPUT_EVENT_GAME    0x02u
#define FLOOD_PENDING          15u
#define MENU_BACKUP_SIZE       216u
#define FLOOD_SEARCH_CAPACITY  (MENU_BACKUP_SIZE / sizeof(uint16_t))


extern unsigned char vram[];

typedef struct {
	uint8_t x,y;
	uint8_t gridX,gridY;
	uint8_t repeat;
	uint8_t device;
	uint16_t pad,oldPad;
	bool lb,oldLb,rb,oldRb;
	uint16_t activeFrames;
	uint8_t chordState; /* 0 idle, 1 both held, 2 consume until release */
	uint8_t chordX,chordY;
} PlayerInputState;

uint8_t mx,my;
bool mlb,mlbwd,mrb,mrbwd;
uint8_t mgridx,mgridy;
uint16_t padstate;
uint16_t oldpadstate;
uint8_t xoff,yoff;
uint8_t inputDevice;
uint8_t mouseSpeed; /* software mouse sensitivity multiplier, 1..4 */
uint8_t mousePort;  /* current UI owner's physical port */
static PlayerInputState players[PLAYER_COUNT];
static uint8_t soloPort;
static uint8_t uiPort;
static uint8_t lastActivePort;
static bool coopActive;
static uint8_t boardAffectedMask; /* bit 0=P1 changed board, bit 1=P2 changed board */
static uint8_t gameplayInputGuard;

#ifdef MOUSE_DIAGNOSTICS
static uint16_t diagRawWord;
static uint16_t diagMotionWord;
#endif

uint8_t field[MAX_LOGICAL_WIDTH][MAXHEIGHT];
// Visible cell state is kept separately from Mode 3 VRAM.  VRAM entries under
// sprites are temporarily replaced by RAM-tile indices, so decoding game state
// from vram[] is not reliable, particularly for the 2x2-cell modes.
uint8_t viewfield[MAX_LOGICAL_WIDTH][MAXHEIGHT];
// Flood fill and menu restoration can never run at the same time, so they
// share one scratch area.  The largest animated menu covers 24 x 9 tiles
// (216 bytes); during flood fill the same storage becomes a bounded queue of
// 108 packed board coordinates.
typedef union {
	uint8_t menu[MENU_BACKUP_SIZE];
	uint16_t search[FLOOD_SEARCH_CAPACITY];
} ScratchBuffer;

static ScratchBuffer scratch;
uint8_t menuBackupX, menuBackupY, menuBackupW, menuBackupH;

uint8_t fwidth, fheight;
uint8_t nummines;
uint8_t numflags;
char name[8]="PLAYER ";
unsigned short time;

uint8_t flags;
#define LOST		0b00000001
#define WON		0b00000010
#define STARTED		0b00000100
#define SOUND		0b00001000
#define MARKS		0b00010000
#define GUIOPEN		0b00100000
#define BIGFIELD	0b01000000
#define DEBUG		0b10000000

uint8_t skill=0;
uint8_t music=1;
uint8_t customwidth, customheight, custommines;

uint8_t fracs;
int seconds;

static bool onlineActive;
static uint16_t safeRemaining;
static uint32_t boardRandom;
/* The provisional minefield already occupies field[]. Keep only its key and
 * completed PRNG state so a matching first grant need not generate it again. */
static struct {
	uint32_t seed,after;
	uint16_t cell;
	uint8_t width,height,mines;
	bool valid;
} openingCandidate;
static void NetworkPoll(void);
static void NetworkGame(void);
static void DrawNetworkCursors(void);
static int NetworkPreviewFlagCount(void);
static bool NetworkPreviewHasLoss(void);
static void RevealCell(uint8_t x, uint8_t y, uint8_t playerIndex);
static void MarkCell(uint8_t x, uint8_t y, uint8_t playerIndex);
static void InitField(uint8_t safeX, uint8_t safeY);
inline void SetGrid(uint8_t x, uint8_t y, uint8_t g);
inline uint8_t GetGrid(uint8_t x, uint8_t y);
inline void SetViewGrid(uint8_t x, uint8_t y, uint8_t g);
inline uint8_t GetViewGrid(uint8_t x, uint8_t y);
static void SetVidGrid(uint8_t x, uint8_t y, uint8_t g);
static void PaintGrid(uint8_t x, uint8_t y, uint8_t g);
static uint8_t GetVidGrid(uint8_t x, uint8_t y);


static void printnum(u8 x,u8 y, int val,bool zeropad);
void print(int x,int y,const char *string);
static void ReadControllersExtended(uint16_t *raw1, uint16_t *extended1,
                                    uint16_t *raw2, uint16_t *extended2);
static int8_t DecodeMouseAxis(uint8_t raw);
static void ApplyMouseAxis(uint8_t raw, uint8_t *position, uint8_t maximum);
static bool PointerCoordsToGrid(uint8_t px, uint8_t py, uint8_t *gx, uint8_t *gy);
static bool PointerToGrid(uint8_t *gx, uint8_t *gy);
static void PositionPlayerCursorOnGrid(PlayerInputState *player, uint8_t gx, uint8_t gy);
static void CopyPlayerToGlobals(uint8_t playerIndex);
static void Input();
static void MainLoop();
static void NewGame();
static void CustomMenu();
static void DrawFace(uint8_t x, uint8_t y, uint8_t override);
static void DrawTimer();
static void DrawMineCount();
static void DrawMenu(uint8_t x, uint8_t y, uint8_t w, uint8_t h);
static void DrawCursor();
static bool ProcessGameplayPlayer(uint8_t playerIndex);
static void MainMenu();
static void InGameMenu();
static void ScoreMenu();
static void AboutMenu();
static void VictoryMenu();
static void Win();
static void Loss();
static void FloodFill(uint8_t xs, uint8_t ys);
static bool ChordCell(uint8_t x, uint8_t y, uint8_t playerIndex);
static void ResetBoard();
static bool CheckVictory();
static void Draw();
static bool PadPressed(uint16_t mask);
static void ApplyMusicSelection(void);
static uint8_t CustomMineMaximum(void);
static void ClampCustomSettings(void);
#ifdef MOUSE_DIAGNOSTICS
static void MouseDiagnosticsLoop(void);
#endif

static bool ChordCell(uint8_t x, uint8_t y, uint8_t playerIndex){
	uint8_t value = GetGrid(x,y);
	if(value < 2u || value > 9u)
		return false;

	uint8_t requiredFlags = value - 1u;
	uint8_t adjacentFlags = 0u;

	for(int8_t dy=-1;dy<=1;dy++){
		for(int8_t dx=-1;dx<=1;dx++){
			if(dx == 0 && dy == 0)
				continue;
			int8_t nx = (int8_t)x + dx;
			int8_t ny = (int8_t)y + dy;
			if(nx < 0 || ny < 0 || nx >= fwidth || ny >= fheight)
				continue;
			if(GetVidGrid((uint8_t)nx,(uint8_t)ny) == FLAG)
				adjacentFlags++;
		}
	}

	if(adjacentFlags != requiredFlags)
		return false;

	for(int8_t dy=-1;dy<=1;dy++){
		for(int8_t dx=-1;dx<=1;dx++){
			if(dx == 0 && dy == 0)
				continue;
			int8_t nx = (int8_t)x + dx;
			int8_t ny = (int8_t)y + dy;
			if(nx < 0 || ny < 0 || nx >= fwidth || ny >= fheight)
				continue;

			uint8_t ux = (uint8_t)nx;
			uint8_t uy = (uint8_t)ny;
			uint8_t visible = GetVidGrid(ux,uy);
			if(visible != OPEN && visible != QUESTION)
				continue;

			/* This chord is about to change at least one visible cell. Record
			   the responsible physical port before Loss()/Win() can inspect
			   high-score eligibility. */
			boardAffectedMask |= (uint8_t)(1u << playerIndex);

			if(GetGrid(ux,uy) == MINE){
				mgridx = ux;
				mgridy = uy;
				flags |= LOST;
				Loss();
				return true;
			}
			FloodFill(ux,uy);
		}
	}

	if(CheckVictory())
		Win();
	return true;
}

#ifdef MOUSE_DIAGNOSTICS
static void PrintHexNibble(uint8_t x, uint8_t y, uint8_t value){
	value &= 0x0fu;
	if(value < 10u){
		SetTile(x,y,ZEROSTART+value);
	}else{
		char c = (char)('A' + value - 10u);
		c = ((c&127)-32) + RAM_TILES_COUNT;
		SetTile(x,y,c+FONTSTART-17);
	}
}

static void PrintHex16(uint8_t x, uint8_t y, uint16_t value){
	PrintHexNibble(x+0u,y,(uint8_t)(value>>12));
	PrintHexNibble(x+1u,y,(uint8_t)(value>>8));
	PrintHexNibble(x+2u,y,(uint8_t)(value>>4));
	PrintHexNibble(x+3u,y,(uint8_t)value);
}

static void PrintSignedAxis(uint8_t x, uint8_t y, uint8_t raw){
	int8_t delta = DecodeMouseAxis(raw);
	if(delta < 0){
		print(x,y,PSTR("-"));
		printnum(x+3u,y,-delta,false);
	}else{
		print(x,y,PSTR("+"));
		printnum(x+3u,y,delta,false);
	}
}

static void MouseDiagnosticsLoop(void){
	for(uint8_t y=0;y<SCREEN_TILES_V;y++)
		for(uint8_t x=0;x<SCREEN_TILES_H;x++)
			SetTile(x,y,BLANKT);

	print(2,3,PSTR("SUPER MOUSE DIAGNOSTICS"));
	print(2,6,PSTR("RAW"));
	print(2,7,PSTR("MOTION"));
	print(2,9,PSTR("X RAW"));
	print(2,10,PSTR("Y RAW"));
	print(2,12,PSTR("DX"));
	print(2,13,PSTR("DY"));
	print(2,15,PSTR("LEFT"));
	print(2,16,PSTR("RIGHT"));
	print(2,18,PSTR("CURSOR X"));
	print(2,19,PSTR("CURSOR Y"));
	print(2,22,PSTR("BIT15 MUST BE 1 FOR MOUSE"));

	while(1){
		Input();
		PrintHex16(12,6,diagRawWord);
		PrintHex16(12,7,diagMotionWord);
		PrintHexNibble(12,9,(uint8_t)(diagMotionWord>>4));
		PrintHexNibble(13,9,(uint8_t)diagMotionWord);
		PrintHexNibble(12,10,(uint8_t)(diagMotionWord>>12));
		PrintHexNibble(13,10,(uint8_t)(diagMotionWord>>8));
		PrintSignedAxis(12,12,(uint8_t)diagMotionWord);
		PrintSignedAxis(12,13,(uint8_t)(diagMotionWord>>8));
		printnum(14,15,(diagRawWord & BTN_MOUSE_LEFT) ? 1 : 0,false);
		printnum(14,16,(diagRawWord & BTN_MOUSE_RIGHT) ? 1 : 0,false);
		printnum(14,18,mx,false);
		printnum(14,19,my,false);
		DrawCursor();
		WaitVsync(1);
	}
}
#endif

static void SaveHighScore(uint8_t slot, unsigned short scoreTime, const char *playerName);
static void LoadHighScore(uint8_t slot);

static void SaveBG(uint8_t x, uint8_t y, uint8_t w, uint8_t h){
	uint16_t i = 0;

	menuBackupX = x;
	menuBackupY = y;
	menuBackupW = w + 1;
	menuBackupH = h + 1;

	for(uint8_t yo=0;yo<menuBackupH;yo++)
	for(uint8_t xo=0;xo<menuBackupW;xo++){
		if(i >= MENU_BACKUP_SIZE)
			return;
		scratch.menu[i++] = vram[((uint16_t)(menuBackupY+yo)*VRAM_TILES_H)+menuBackupX+xo];
	}
}

static void RestoreBG(void){
	uint16_t i = 0;

	for(uint8_t yo=0;yo<menuBackupH;yo++)
	for(uint8_t xo=0;xo<menuBackupW;xo++){
		if(i >= MENU_BACKUP_SIZE)
			return;
		vram[((uint16_t)(menuBackupY+yo)*VRAM_TILES_H)+menuBackupX+xo] = scratch.menu[i++];
	}
}

static void printnum(u8 x,u8 y, int val,bool zeropad){
	unsigned char c,i;

	for(i=0;i<3;i++){
		c=val%10;
		if(val>0 || i==0){
			SetTile(x--,y,c+ZEROSTART);
		}else{
			if(zeropad){
				SetTile(x--,y,ZEROSTART);
			}else{
				//SetTile(x--,y,ZEROSTART);
			}
		}
		val=val/10;
	}
		
}

void print(int x,int y,const char *string){
	int i=0;
	char c;

	while(1){
		c=pgm_read_byte(&(string[i++]));		
		if(c!=0){
			 if(c == ' '){c = '3';}//convert space for funky font
			else if(c >= '0' && c <= '9'){printnum(x++,y,c-'0',false);continue;}
			c=((c&127)-32) + RAM_TILES_COUNT;			
			SetTile(x++,y,c+FONTSTART-17);
		}else{
			break;
		}
	}
	
}

static bool PadPressed(uint16_t mask){
	return inputDevice == INPUT_DEVICE_PAD && (padstate & mask) && !(oldpadstate & mask);
}

static void ApplyMusicSelection(void){
	/* STREAM StartSong() already resets the stream reader.  Starting the newly
	   selected song directly also avoids carrying StopSong()'s release state
	   into the first frame of the replacement song.  StopSong() is only needed
	   for the explicit MUSIC X setting. */
	switch(music){
		case 1u: StartSong(Song1); break;
		case 2u: StartSong(Song2); break;
		case 3u: StartSong(Song3); break;
		case 4u: StartSong(Song4); break;
		case 5u: StartSong(Song5); break;
		default: StopSong(); break;
	}
}

static uint8_t CustomMineMaximum(void){
	uint16_t cells = (uint16_t)customwidth * customheight;
	/* First reveal protects up to a full 3x3 neighborhood.  Keep enough
	   non-mine cells for that guarantee even on the densest custom board. */
	uint16_t maximum = cells > 9u ? cells - 9u : 1u;
	if(maximum > MAXMINES)
		maximum = MAXMINES;
	return (uint8_t)maximum;
}

static void ClampCustomSettings(void){
	if(customwidth < 9u) customwidth = 9u;
	if(customwidth > MAXWIDTH) customwidth = MAXWIDTH;
	if(customheight < 9u) customheight = 9u;
	if(customheight > MAXHEIGHT) customheight = MAXHEIGHT;

	uint8_t maximum = CustomMineMaximum();
	if(custommines < MINMINES) custommines = MINMINES;
	if(custommines > maximum) custommines = maximum;
}

static void DrawMenu(u8 x, u8 y, u8 w, u8 h){
	SetTile(x+0,y+0,23);//draw the corners
	SetTile(x+w,y+0,25);
	SetTile(x+0,y+h,28);
	SetTile(x+w,y+h,29);

	for(u8 i=x+1;i<x+w;i++){SetTile(i,y,24);SetTile(i,y+h,1);}//draw top and bottom
	for(u8 i=y+1;i<y+h;i++){SetTile(x,i,26);SetTile(x+w,i,27);}

	for(u8 i=y+1;i<y+h;i++)
	for(u8 j=x+1;j<x+w;j++)
		SetTile(j,i,BLANKT);

	
}

static void DrawOpeningMenu(u8 x, u8 y, u8 w, u8 h, int speed){
	SaveBG(x,y,w,h);

	u8 mt;
	u8 count;
	mt = 1;
	count = speed;
	while(mt<w+1){//open horizontally
		DrawMenu(x,y,mt,1);
		if(speed < 0){
			WaitVsync(abs(speed));
		}
		else{
			if(!count){WaitVsync(1);count=speed;}else{count--;}
		}
		mt++;
	}
	mt = 1;
	count = speed;
	while(mt<h+1){
		DrawMenu(x,y,w,mt);
		if(speed < 0){
			WaitVsync(abs(speed));
		}
		else{
			if(!count){WaitVsync(1);count=speed;}else{count--;}
		}
		mt++;
	}
}

/* Title text shares the logo's table. Only the alphabet is duplicated, using
 * the space formerly occupied by the decorative face; no extra SRAM tiles. */
static void TitlePrint(uint8_t x, uint8_t y, const char *text){
	char c;
	while((c=pgm_read_byte(text++)))
		SetTile(x++,y,c==' ' ? 112u : TITLEFONTSTART+c-'A');
}

static uint8_t TitleMenuItem(uint8_t x, uint8_t y){
	if(x<5u*8u || x>=27u*8u || y<11u*8u || y>=20u*8u) return 255u;
	return (y/8u-11u)/3u;
}

static void MainMenu(){
	uint8_t selection=0u;
	for(;;){
		flags |= GUIOPEN;
		FadeOut(1,true);
		SetTileTable(TitleTiles);
		for(uint8_t y=0;y<SCREEN_TILES_V;y++)
		for(uint8_t x=0;x<SCREEN_TILES_H;x++) SetTile(x,y,112);
		DrawMap2((SCREEN_TILES_H/2)-14,3,TitleMap);
		TitlePrint(4,8,PSTR("MINESWEEPER WITH FRIENDS"));
		TitlePrint(8,12,PSTR("LOCAL GAME"));
		TitlePrint(8,15,PSTR("UZENET ONLINE"));
		TitlePrint(8,18,PSTR("LEVEL"));
		ApplyMusicSelection();
		FadeIn(3,false);
		/* A held click/START from cancellation must not immediately rejoin. */
		bool released=false;
		for(;;){
			Input();
			bool activate=false;
			if(!mlb && !mrb && !(padstate&(BTN_A|BTN_B|BTN_START|BTN_SELECT))) released=true;
			if(inputDevice==INPUT_DEVICE_MOUSE){
				uint8_t hovered=TitleMenuItem(mx,my);
				if(hovered!=255u) selection=hovered;
				activate=released && hovered!=255u && mlb && !mlbwd;
			}else{
				if(PadPressed(BTN_UP)) selection=selection ? selection-1u : 2u;
				if(PadPressed(BTN_DOWN)) selection=selection<2u ? selection+1u : 0u;
				if(PadPressed(BTN_LEFT)) skill=skill ? skill-1u : 3u;
				if(PadPressed(BTN_RIGHT)) skill=skill<3u ? skill+1u : 0u;
				activate=released && PadPressed(BTN_A|BTN_START);
				mx=6u*8u;my=(12u+3u*selection)*8u;
			}
			if(activate && selection==2u){skill=skill<3u ? skill+1u : 0u;activate=false;}
			TitlePrint(15,18,PSTR("       "));
			TitlePrint(15,18,skill==0u ? PSTR("NOVICE") : skill==1u ? PSTR("MIDDLE") : skill==2u ? PSTR("EXPERT") : PSTR("CUSTOM"));
			for(uint8_t i=0;i<3u;i++) SetTile(5,12+3u*i,112);
			TitlePrint(5,12+3u*selection,PSTR("X"));
			TitlePrint(2,21,PSTR("                            "));
			TitlePrint(3,21,selection==1u ? PSTR("TWO CONSOLES SHARED BOARD") : PSTR("LOCAL SHARED BOARD PLAY"));
			TitlePrint(1,24,inputDevice==INPUT_DEVICE_MOUSE ? PSTR("CLICK TO PLAY OR CHANGE LEVEL ") : PSTR("UP DOWN CHOOSE  A START PLAY  "));
			TitlePrint(1,26,inputDevice==INPUT_DEVICE_MOUSE ? PSTR("CHOOSE ONLINE ON BOTH CONSOLES") : PSTR("      LEFT RIGHT LEVEL       "));
			DrawCursor();GetPrngNumber(0);WaitVsync(1);
			if(activate) break;
		}
		FadeOut(2,true);
		SetTileTable(GameTiles);
		for(uint8_t y=0;y<SCREEN_TILES_V;y++)
		for(uint8_t x=0;x<SCREEN_TILES_H;x++) SetTile(x,y,BLANKT);
		FadeIn(2,false);
		if(selection==1u){
			NetworkGame();
			/* Online leave/cancel returns to the mode choice, never a surprise
			 * local board. The existing in-game ONLINE shortcut still works. */
			continue;
		}
		flags &= (uint8_t)~GUIOPEN;
		gameplayInputGuard=2u;
		return;
	}
}

static uint8_t InGameMenuRow(uint8_t selection){
	switch(selection){
		case 0: return 10; /* BACK */
		case 1: return 11; /* NEW */
		case 2: return 13; /* NOVICE */
		case 3: return 14; /* MIDDLE */
		case 4: return 15; /* EXPERT */
		case 5: return 16; /* CUSTOM */
		case 6: return 18; /* MARKS */
		case 7: return 19; /* SOUND */
		case 8: return 20; /* MUSIC */
		case 9: return 21; /* MOUSE */
		case 10:return 22; /* SCORE */
		case 11:return 23; /* ABOUT */
		default:return 12; /* ONLINE */
	}
}

static uint8_t InGameMenuItemFromRow(uint8_t row){
	switch(row){
		case 10: return 0;
		case 11: return 1;
		case 13: return 2;
		case 14: return 3;
		case 15: return 4;
		case 16: return 5;
		case 18: return 6;
		case 19: return 7;
		case 20: return 8;
		case 21: return 9;
		case 22: return 10;
		case 23: return 11;
		case 12: return 12;
		default: return 255;
	}
}

static void InGameMenu(){
	flags |= GUIOPEN;
	uint8_t selection = 0;

	DrawOpeningMenu((SCREEN_TILES_H/2)-4,9,9,15,0);

	print((SCREEN_TILES_H/2)-2,10,PSTR("BACK"));
	print((SCREEN_TILES_H/2)-2,11,PSTR("NEW"));
	print((SCREEN_TILES_H/2)-2,12,PSTR("ONLINE"));
	print((SCREEN_TILES_H/2)-2,13,PSTR("NOVICE"));
	print((SCREEN_TILES_H/2)-2,14,PSTR("MIDDLE"));
	print((SCREEN_TILES_H/2)-2,15,PSTR("EXPERT"));
	print((SCREEN_TILES_H/2)-2,16,PSTR("CUSTOM"));
	print((SCREEN_TILES_H/2)-2,18,PSTR("MARKS"));
	print((SCREEN_TILES_H/2)-2,19,PSTR("SOUND"));
	print((SCREEN_TILES_H/2)-2,20,PSTR("MUSIC"));
	print((SCREEN_TILES_H/2)-2,21,PSTR("MOUSE"));
	print((SCREEN_TILES_H/2)-2,22,PSTR("SCORE"));
	print((SCREEN_TILES_H/2)-2,23,PSTR("ABOUT"));
	
	u8 secretcount = 0;

	while(true){
		Input();
		bool activate = false;
		bool musicChanged = false;

		if(inputDevice == INPUT_DEVICE_MOUSE){
			if(mx >= 14u*8u && mx < 17u*8u && my >= 2u*8u && my < 5u*8u){
				if(mrb && !mrbwd && ++secretcount > 45){
					DrawFace(14u*8u,2u*8u,4u);
					flags |= DEBUG;
					print((SCREEN_TILES_H/2)-4,8,PSTR("DEBUG MODE"));
				}
			}
			uint8_t hovered = InGameMenuItemFromRow(my/8u);
			bool validHover = hovered != 255 &&
			                  mx >= ((SCREEN_TILES_H/2)-3)*8 && mx <= ((SCREEN_TILES_H/2)+6)*8;
			if(validHover)
				selection = hovered;
			activate = mlb && !mlbwd && validHover;
		}else{
			if(PadPressed(BTN_UP)){
				selection = selection==0u ? 11u : selection==2u ? 12u : selection==12u ? 1u : selection-1u;
			}else if(PadPressed(BTN_DOWN)){
				selection = selection==1u ? 12u : selection==12u ? 2u : selection<11u ? selection+1u : 0u;
			}

			if(PadPressed(BTN_B | BTN_START)){
				RestoreBG();
				return;
			}

			/* Left/right are useful immediately on settings; A retains the
			   original activate/toggle behavior. */
			if(selection == 8u && PadPressed(BTN_LEFT | BTN_RIGHT)){
				if(PadPressed(BTN_LEFT))
					music = music ? music-1u : NUMSONGS;
				else
					music = music < NUMSONGS ? music+1u : 0u;
				musicChanged = true;
			}
			if(selection == 9u && PadPressed(BTN_LEFT | BTN_RIGHT)){
				if(PadPressed(BTN_LEFT))
					mouseSpeed = mouseSpeed > 1u ? mouseSpeed-1u : 4u;
				else
					mouseSpeed = mouseSpeed < 4u ? mouseSpeed+1u : 1u;
			}
			if((selection == 6u || selection == 7u) && PadPressed(BTN_LEFT | BTN_RIGHT))
				activate = true;
			if(PadPressed(BTN_A))
				activate = true;

			mx = ((SCREEN_TILES_H/2)-3)*8;
			my = InGameMenuRow(selection)*8;
		}

		if(musicChanged)
			ApplyMusicSelection();

		if(activate){
			switch(selection){
				case 12:
					RestoreBG();
					NetworkGame();
					NewGame();
					gameplayInputGuard = 2u;
					return;
				case 0:
					RestoreBG();
					return;
				case 1:
					ResetBoard();
					return;
				case 2:
				case 3:
				case 4:
				case 5:
					skill = selection-2u;
					if(skill == 3){
						RestoreBG();
						CustomMenu();
						return;
					}
					NewGame();
					return;
				case 6:
					flags ^= MARKS;
					break;
				case 7:
					flags ^= SOUND;
					break;
				case 8:
					if(!musicChanged){
						music = music < NUMSONGS ? music+1u : 0u;
						ApplyMusicSelection();
					}
					break;
				case 9:
					mouseSpeed = mouseSpeed < 4u ? mouseSpeed+1u : 1u;
					break;
				case 10:
					RestoreBG();
					ScoreMenu();
					return;
				case 11:
					RestoreBG();
					AboutMenu();
					return;
			}
		}
		
		for(u8 i=0;i<4;i++) SetTile((SCREEN_TILES_H/2)+4,13+i,BLANKT);
		SetTile((SCREEN_TILES_H/2)+4,13+skill,FONTSTART+21);
		SetTile((SCREEN_TILES_H/2)+4,18,(flags & MARKS) ? FONTSTART+21 : BLANKT);
		SetTile((SCREEN_TILES_H/2)+4,19,(flags & SOUND) ? FONTSTART+21 : BLANKT);
		/* The value field overlaps the final MUSIC glyph when it is cleared.
		   Draw the value first, then redraw the label so the C remains visible. */
		for(u8 i=0;i<3;i++) SetTile((SCREEN_TILES_H/2)+2+i,20,BLANKT);
		if(music)
			printnum((SCREEN_TILES_H/2)+4,20,music,false);
		else
			print((SCREEN_TILES_H/2)+4,20,PSTR("X"));
		print((SCREEN_TILES_H/2)-2,20,PSTR("MUSIC"));
		SetTile((SCREEN_TILES_H/2)+4,21,BLANKT);
		printnum((SCREEN_TILES_H/2)+4,21,mouseSpeed,false);

		/* A fixed text marker makes the active row obvious even when the sprite
		   cursor is difficult to distinguish from the menu artwork. */
		for(uint8_t item=0u;item<13u;item++)
			SetTile((SCREEN_TILES_H/2)-3,InGameMenuRow(item),BLANKT);
		print((SCREEN_TILES_H/2)-3,InGameMenuRow(selection),PSTR("X"));
			
		DrawCursor();
		GetPrngNumber(0);
		WaitVsync(1);
	}
}

static void CustomMenu(){
	flags |= GUIOPEN;
	ClampCustomSettings();

	/* 19 x 11 tiles including the border = 209 bytes, which still fits the
	   existing 216-byte shared menu/flood scratch buffer. */
	const uint8_t menuX = (SCREEN_TILES_H/2)-9;
	const uint8_t menuY = 8;
	const uint8_t menuW = 18;
	const uint8_t menuH = 10;
	uint8_t selection = 0; /* HEIGHT, WIDTH, MINES, OK */

	DrawOpeningMenu(menuX,menuY,menuW,menuH,0);
	print(menuX+5,menuY+1,PSTR("CUSTOM GAME"));
	print(menuX+1,menuY+3,PSTR("HEIGHT"));
	print(menuX+1,menuY+4,PSTR("WIDTH"));
	print(menuX+1,menuY+5,PSTR("MINES"));
	print(menuX+1,menuY+7,PSTR("SIZE"));
	print(menuX+1,menuY+8,PSTR("DENSITY"));
	print(menuX+2,menuY+9,PSTR("B CANCEL"));
	print(menuX+14,menuY+9,PSTR("OK"));

	while(true){
		Input();
		bool changed = false;
		bool accept = false;

		if(inputDevice == INPUT_DEVICE_PAD){
			if(PadPressed(BTN_UP))
				selection = selection ? selection-1u : 3u;
			else if(PadPressed(BTN_DOWN))
				selection = selection < 3u ? selection+1u : 0u;

			if(PadPressed(BTN_B)){
				RestoreBG();
				return;
			}

			int8_t delta = 0;
			if(PadPressed(BTN_LEFT)) delta = -1;
			else if(PadPressed(BTN_RIGHT)) delta = 1;

			if(selection < 3u && delta){
				if(selection == 0u) customheight = (uint8_t)((int16_t)customheight + delta);
				else if(selection == 1u) customwidth = (uint8_t)((int16_t)customwidth + delta);
				else custommines = (uint8_t)((int16_t)custommines + delta);
				changed = true;
			}
			if(PadPressed(BTN_A)){
				if(selection == 3u) accept = true;
				else{
					/* A is a convenient increment when using one hand; left/right
					   remain the primary direct adjustment controls. */
					if(selection == 0u) customheight++;
					else if(selection == 1u) customwidth++;
					else custommines++;
					changed = true;
				}
			}

			mx = (selection < 3u ? menuX+9u : menuX+13u)*8u;
			my = (selection < 3u ? menuY+3u+selection : menuY+9u)*8u;
		}else{
			/* Mouse users get explicit -/+ controls instead of the old hidden
			   left-click-decrement/right-click-increment convention. */
			uint8_t hoverRow = my/8u;
			if(mx >= (menuX+1u)*8u && mx < (menuX+18u)*8u){
				if(hoverRow >= menuY+3u && hoverRow <= menuY+5u)
					selection = hoverRow-(menuY+3u);
				else if(hoverRow == menuY+9u && mx >= (menuX+13u)*8u)
					selection = 3u;
			}
			if(mlb && !mlbwd){
				uint8_t row = my/8u;
				if(row >= menuY+3u && row <= menuY+5u){
					selection = row-(menuY+3u);
					if(mx >= (menuX+10u)*8u && mx < (menuX+12u)*8u){
						if(selection == 0u) customheight--;
						else if(selection == 1u) customwidth--;
						else custommines--;
						changed = true;
					}else if(mx >= (menuX+16u)*8u && mx < (menuX+18u)*8u){
						if(selection == 0u) customheight++;
						else if(selection == 1u) customwidth++;
						else custommines++;
						changed = true;
					}
				}else if(row == menuY+9u && mx >= (menuX+13u)*8u){
					accept = true;
				}
			}
			if(mrb && !mrbwd){
				RestoreBG();
				return;
			}
		}

		if(changed)
			ClampCustomSettings();

		if(accept){
			RestoreBG();
			skill = 3;
			NewGame();
			return;
		}

		/* Clear the value/control area so shorter values cannot leave stale
		   digits behind. */
		for(uint8_t row=menuY+3u;row<=menuY+8u;row++)
			for(uint8_t col=menuX+9u;col<menuX+18u;col++)
				SetTile(col,row,BLANKT);

		for(uint8_t row=menuY+3u;row<=menuY+5u;row++){
			print(menuX+10u,row,PSTR("-"));
			print(menuX+16u,row,PSTR("+"));
		}
		printnum(menuX+14u,menuY+3u,customheight,false);
		printnum(menuX+14u,menuY+4u,customwidth,false);
		printnum(menuX+14u,menuY+5u,custommines,false);

		printnum(menuX+12u,menuY+7u,customwidth,false);
		print(menuX+13u,menuY+7u,PSTR("X"));
		printnum(menuX+16u,menuY+7u,customheight,false);
		uint8_t density = (uint8_t)(((uint16_t)custommines*100u) /
		                            ((uint16_t)customwidth*customheight));
		printnum(menuX+14u,menuY+8u,density,false);
		print(menuX+15u,menuY+8u,PSTR("PCT"));

		/* Selected-row marker: value rows get an X beside their -/+ controls,
		   and OK gets the same marker immediately to its left. */
		for(uint8_t row=menuY+3u;row<=menuY+5u;row++)
			SetTile(menuX+9u,row,BLANKT);
		SetTile(menuX+13u,menuY+9u,BLANKT);
		if(selection < 3u)
			print(menuX+9u,menuY+3u+selection,PSTR("X"));
		else
			print(menuX+13u,menuY+9u,PSTR("X"));

		DrawCursor();
		WaitVsync(1);
	}
}

static void AboutMenu(){
	flags |= GUIOPEN;
	DrawOpeningMenu((SCREEN_TILES_H/2)-8,9,15,7,0);

	print((SCREEN_TILES_H/2)-5,10,PSTR("UZESWEEPER"));
	print((SCREEN_TILES_H/2)-7,13,PSTR("LEE WEBER 2011"));
	print((SCREEN_TILES_H/2)-1,15,PSTR("OK"));

	while(true){
		Input();
		if(inputDevice == INPUT_DEVICE_PAD){
			mx = ((SCREEN_TILES_H/2))*8u;
			my = 15*8u;
			if(PadPressed(BTN_A | BTN_B | BTN_START)){
				RestoreBG();
				return;
			}
		}else if(mlb && !mlbwd &&
		         mx >= ((SCREEN_TILES_H/2)-1)*8 && mx <= ((SCREEN_TILES_H/2)+1)*8 &&
		         my >= 15*8 && my <= 16*8){
			RestoreBG();
			return;
		}

		DrawCursor();
		WaitVsync(1);
	}
}

static void ScoreMenu(){
	flags |= GUIOPEN;
	DrawOpeningMenu((SCREEN_TILES_H/2)-10,9,19,8,0);

	print((SCREEN_TILES_H/2)-9,10,PSTR("BEST MINE SWEEPERS"));
	print((SCREEN_TILES_H/2)-9,12,PSTR("NOVICE"));
	print((SCREEN_TILES_H/2)-9,13,PSTR("MIDDLE"));
	print((SCREEN_TILES_H/2)-9,14,PSTR("EXPERT"));
	print((SCREEN_TILES_H/2)-9,16,PSTR("        OK"));
	
	for(u8 i=0;i<3;i++){
		LoadHighScore(i);
		printnum((SCREEN_TILES_H/2),12+i,time,true);
		for(u8 j=0;j<7;j++){
			if(name[j] == ' ')
				continue;
			SetTile(((SCREEN_TILES_H/2)+2)+j,12+i,FONTSTART+name[j]-32);
		}
	}

	while(true){
		Input();
		if(inputDevice == INPUT_DEVICE_PAD){
			mx = 16*8u;
			my = 16*8u;
			if(PadPressed(BTN_A | BTN_B | BTN_START)){
				RestoreBG();
				return;
			}
		}else if(mlb && !mlbwd && mx >= 15*8 && mx < 17*8 && my >= 16*8 && my < 17*8){
			RestoreBG();
			return;
		}

		DrawCursor();
		WaitVsync(1);
	}
}

static char NextNameChar(char c, int8_t delta){
	if(delta > 0){
		if(c == ' ') return 'A';
		if(c >= 'Z') return ' ';
		return c+1;
	}
	if(c == ' ') return 'Z';
	if(c <= 'A') return ' ';
	return c-1;
}

static void VictoryMenu(){
	flags |= GUIOPEN;
	char playerName[8]="PLAYER ";
	uint8_t selection = 0; /* character 0..6, then OK */

	DrawOpeningMenu(3,9,23,8,0);
	print((SCREEN_TILES_H/2)-11,10,PSTR("YOU HAVE THE BEST TIME"));
	print((SCREEN_TILES_H/2)-11,11,PSTR("\tFOR\t\t\tLEVEL\t"));
	print((SCREEN_TILES_H/2)-11,12,PSTR("PLEASE ENTER YOUR NAME"));
	print((SCREEN_TILES_H/2)-2,16,PSTR("OK"));

	if(skill == 0)      print((SCREEN_TILES_H/2)-4,11,PSTR("NOVICE"));
	else if(skill == 1) print((SCREEN_TILES_H/2)-4,11,PSTR("MIDDLE"));
	else if(skill == 2) print((SCREEN_TILES_H/2)-4,11,PSTR("EXPERT"));
	
	while(true){
		Input();
		bool save = false;

		if(inputDevice == INPUT_DEVICE_PAD){
			if(PadPressed(BTN_LEFT))
				selection = selection ? selection-1u : 7u;
			else if(PadPressed(BTN_RIGHT))
				selection = selection < 7u ? selection+1u : 0u;

			if(selection < 7u){
				if(PadPressed(BTN_UP)) playerName[selection] = NextNameChar(playerName[selection],1);
				if(PadPressed(BTN_DOWN)) playerName[selection] = NextNameChar(playerName[selection],-1);
				if(PadPressed(BTN_A)) selection++;
			}else if(PadPressed(BTN_A | BTN_START)){
				save = true;
			}
			if(PadPressed(BTN_B))
				selection = selection ? selection-1u : 0u;

			if(selection < 7u){
				mx = (12u+selection)*8u;
				my = 14*8u;
			}else{
				mx = 15*8u;
				my = 16*8u;
			}
		}else{
			if(mlb && !mlbwd){
				if(mx >= 12*8 && mx < 19*8 && my >=14*8 && my <= 15*8){
					uint8_t index = (mx-(12*8))/8;
					playerName[index] = NextNameChar(playerName[index],-1);
				}else if(mx >= 14*8 && mx <= 16*8 && my >= 16*8 && my <= 17*8){
					save = true;
				}
			}
			if(mrb && !mrbwd && mx >= 12*8 && mx < 19*8 && my >= 14*8 && my <= 15*8){
				uint8_t index = (mx-(12*8))/8;
				playerName[index] = NextNameChar(playerName[index],1);
			}
		}

		if(save){
			SaveHighScore(skill,seconds,playerName);
			RestoreBG();
			ScoreMenu();
			return;
		}
		
		for(u8 i=0;i<7;i++) SetTile(((SCREEN_TILES_H/2)-4)+i,14,playerName[i]+80);
		DrawCursor();
		WaitVsync(1);
	}
}


int main(){
	UCSR0B = 0;
	PORTA &= (uint8_t)~_BV(PA7);
	DDRA &= (uint8_t)~_BV(PA7);
	InitMusicPlayer(patches);
	SetSpritesTileTable(GameSprites);
	SetTileTable(GameTiles);
	SetFontTilesIndex(FONTSTART);
	SetMasterVolume(200);
	GetPrngNumber(0xACE1u);
	FadeIn(1,false);

#ifdef DEBUGGING
	flags |= DEBUG;
#endif
	music = 1;
	mouseSpeed = 1u;
	mousePort = 0u;
	soloPort = uiPort = lastActivePort = 0u;
	coopActive = false;
	boardAffectedMask = 0u;
	gameplayInputGuard = 0u;
	mx = my = ((SCREEN_TILES_H/2)+1)*8;
	for(uint8_t i=0u;i<PLAYER_COUNT;i++){
		memset(&players[i],0,sizeof(players[i]));
		players[i].x = mx;
		players[i].y = my;
		players[i].device = INPUT_DEVICE_PAD;
		players[i].chordX = players[i].chordY = 255u;
	}
	xoff = yoff = 0;

	// Controller reads are performed by this game.  The kernel's automatic
	// reader is disabled so both ports can be sampled in one 16-bit low-word
	// transaction followed by optional 16-bit mouse motion data. Give an SNES
	// mouse time to settle before the first custom read.
	WaitVsync(8);

#ifdef MOUSE_DIAGNOSTICS
	MouseDiagnosticsLoop();
#endif

	skill = 1;
	customwidth = 14;//MAXWIDTH;
	customheight = 10;//MAXHEIGHT;
	custommines = 25;
	flags = SOUND | MARKS;

STACKTOP:
	MainMenu();
	NewGame();
	MainLoop();
	goto STACKTOP;
	return 0;
}



static void UpdateTimer(){
	if(!(flags & STARTED) || (flags & (LOST|WON)))
		return;

	if(++fracs >= 60){
		fracs = 0;
		if(++seconds > 999)
			seconds = 999;
	}
}

static void ResetBoard(){
	FadeOut(1,true);
	FadeIn(1,false);
	seconds=fracs=0;
	NewGame();
}

static bool PointerOnHudFace(const PlayerInputState *player){
	/* The face is now a 3x3 background-tile object at tile (14,2). */
	return player->x >= 14u*8u && player->x < 17u*8u &&
	       player->y >= 2u*8u && player->y < 5u*8u;
}

static bool ProcessGameplayPlayer(uint8_t playerIndex){
	PlayerInputState *player = &players[playerIndex];
	uint8_t gx,gy;
	bool onGrid = PointerCoordsToGrid(player->x,player->y,&gx,&gy);

	if(onGrid){
		mgridx = gx;
		mgridy = gy;
	}else{
		mgridx = mgridy = 255u;
	}

	/* A mouse can still click the face directly. Joypads open the same menu
	   with START, so their logical board cursors never need to enter the HUD. */
	if(player->device == INPUT_DEVICE_MOUSE && player->lb && !player->oldLb && PointerOnHudFace(player)){
		if(flags & LOST){
			DrawFace(14u*8u,2u*8u,3u);
			WaitVsync(1);
			do{
				Input();
				WaitVsync(1);
			}while(players[playerIndex].lb);
			ResetBoard();
		}else if(flags & WON){
			ResetBoard();
		}else{
			InGameMenu();
		}
		gameplayInputGuard = 2u;
		return true;
	}

	if(flags & (LOST|WON)){
		player->chordState = 0u;
		return false;
	}

	bool chordConsumes = false;
	if(player->device == INPUT_DEVICE_MOUSE){
		if(player->chordState == 0u && player->lb && player->rb){
			player->chordState = 1u;
			player->chordX = player->chordY = 255u;
			if(onGrid){
				uint8_t visible = GetVidGrid(gx,gy);
				if(visible >= 2u && visible <= 9u){
					player->chordX = gx;
					player->chordY = gy;
				}
			}
			chordConsumes = true;
		}else if(player->chordState == 1u){
			chordConsumes = true;
			if(!(player->lb && player->rb)){
				if(player->chordX != 255u){
					mgridx = player->chordX;
					mgridy = player->chordY;
					ChordCell(player->chordX,player->chordY,playerIndex);
				}
				player->chordState = 2u;
			}
		}else if(player->chordState == 2u){
			chordConsumes = true;
			if(!player->lb && !player->rb)
				player->chordState = 0u;
		}
	}else{
		player->chordState = 0u;
	}

	if(flags & (WON|LOST))
		return false;

	if(!chordConsumes){
		if(player->oldLb && !player->lb && onGrid){
			uint8_t visible = GetVidGrid(gx,gy);
			if(visible != OPEN){
				if(visible >= 2u && visible <= 9u)
					ChordCell(gx,gy,playerIndex);
				return false;
			}

			RevealCell(gx,gy,playerIndex);
		}else if(player->rb && !player->oldRb && onGrid){
			MarkCell(gx,gy,playerIndex);
		}
	}
	return false;
}

/* All board mutations enter through these helpers, including canonical online
 * actions. Network servicing never calls them recursively. */
static void RevealCell(uint8_t gx, uint8_t gy, uint8_t playerIndex){
	if(flags & (LOST|WON)) return;
	uint8_t visible = GetVidGrid(gx,gy);
	if(visible >= 2u && visible <= 9u){ChordCell(gx,gy,playerIndex);return;}
	if(visible != OPEN) return;
	boardAffectedMask |= (uint8_t)(1u << playerIndex);
	if(!(flags & STARTED)){
		InitField(gx,gy);
		flags |= STARTED;
	}
	if(GetGrid(gx,gy) == MINE){
		mgridx=gx;mgridy=gy;flags |= LOST;Loss();
	}else{
		FloodFill(gx,gy);
		if(CheckVictory()) Win();
	}
}

static void MarkCell(uint8_t gx, uint8_t gy, uint8_t playerIndex){
	if(flags & (LOST|WON)) return;
	uint8_t mark = GetVidGrid(gx,gy);
	if(mark == OPEN){SetVidGrid(gx,gy,FLAG);numflags++;}
	else if(mark == FLAG){SetVidGrid(gx,gy,(flags & MARKS)?QUESTION:OPEN);numflags--;}
	else if(mark == QUESTION) SetVidGrid(gx,gy,OPEN);
	else return;
	boardAffectedMask |= (uint8_t)(1u << playerIndex);
}

static void MainLoop(){
	while(true){
		Input();

		if(flags & GUIOPEN){/* don't use the click that got us out of the GUI */
			if(mlb || mlbwd || mrb || mrbwd){
				Draw();
				WaitVsync(1);
				continue;
			}else{
				flags ^= GUIOPEN;
				gameplayInputGuard = 1u;
				WaitVsync(1);
				continue;
			}
		}

		if(gameplayInputGuard){
			/* Do not let the control used to leave a menu/title become a board
			   action. Stay armed while either reveal/mark control is held, then
			   consume one fully released frame before accepting edges again. */
			if(players[0].lb || players[0].rb || players[1].lb || players[1].rb)
				gameplayInputGuard = 2u;
			else
				gameplayInputGuard--;
			Draw();
			WaitVsync(1);
			continue;
		}

		if(((players[0].pad & BTN_START) && !(players[0].oldPad & BTN_START)) ||
		   ((players[1].pad & BTN_START) && !(players[1].oldPad & BTN_START))){
			/* Either physical port can open the single-pointer menu. */
			if((players[1].pad & BTN_START) && !(players[1].oldPad & BTN_START))
				soloPort = 1u;
			else
				soloPort = 0u;
			CopyPlayerToGlobals(soloPort);
			InGameMenu();
			continue;
		}

		if(!PointerToGrid(&mgridx,&mgridy))
			mgridx = mgridy = 255u;

		if(flags & DEBUG){
			print((SCREEN_TILES_H/2)-7,2,PSTR("X"));
			print((SCREEN_TILES_H/2)-7,3,PSTR("Y"));
			print((SCREEN_TILES_H/2)-7,4,PSTR("G"));
			print((SCREEN_TILES_H/2)+2,2,PSTR("V"));
			if(mgridx == 255){
				for(uint8_t i=0;i<3;i++) print((SCREEN_TILES_H/2)-6,2+i,PSTR("NULL"));
				print((SCREEN_TILES_H/2)+2,2,PSTR("NULL"));
			}else{
				for(uint8_t i=0;i<3;i++) print((SCREEN_TILES_H/2)-6,2+i,PSTR("	 "));
				printnum((SCREEN_TILES_H/2)+5,2,GetVidGrid(mgridx,mgridy),true);
				printnum(11,2,mgridx,true);
				printnum((SCREEN_TILES_H/2)-4,3,mgridy,true);
				printnum((SCREEN_TILES_H/2)-4,4,GetGrid(mgridx,mgridy),true);
			}
			if(flags & WON) print(0,0,PSTR("WON"));
		}

		if(coopActive){
			if(ProcessGameplayPlayer(0u)) continue;
			if(ProcessGameplayPlayer(1u)) continue;
		}else{
			if(ProcessGameplayPlayer(soloPort)) continue;
		}

		UpdateTimer();
		GetPrngNumber(0);
		Draw();
		WaitVsync(1);
	}
}

static void Draw(){
	DrawTimer();
	DrawFace(14u*8u,2u*8u,255u);
	DrawMineCount();
	DrawCursor();
}

static void NewGame(){
	openingCandidate.valid=false;
	if(skill == 0){
		fwidth = (SCREEN_TILES_V/2)-4;
		fheight = fwidth;
		nummines = 10;
	}
	else if(skill == 1){
		// Middle uses the largest board that still fits the 2x2-cell renderer.
		// The old 9x9 temporary values accidentally made it smaller than Novice.
		fwidth = MAX_LOGICAL_WIDTH;
		fheight = MAX_LOGICAL_HEIGHT;
		nummines = 28;
	}
	else if(skill == 2){
		fwidth = MAXWIDTH;
		fheight = MAXHEIGHT;
		nummines = 99;
	}
	else{
		fwidth = customwidth;
		fheight = customheight;
		nummines = custommines;
	}

	safeRemaining = (uint16_t)fwidth*fheight-nummines;
	numflags = 0;
	seconds = 0;
	fracs = 0;
	if(flags & LOST){flags ^= LOST;}
	if(flags & WON){flags ^= WON;}
	if(flags & STARTED){flags ^= STARTED;}
	if(fwidth > MAX_LOGICAL_WIDTH || fheight > MAX_LOGICAL_HEIGHT){flags |= BIGFIELD;}else if(flags & BIGFIELD){flags ^= BIGFIELD;}
	
	if(flags & BIGFIELD){
		xoff = (MAXWIDTH-fwidth)/2;
		yoff = (MAXHEIGHT-fheight)/2;
	}
	else{
		xoff = (MAX_LOGICAL_WIDTH-fwidth)/2;
		yoff = (MAX_LOGICAL_HEIGHT-fheight)/2;
	}

	coopActive = false;
	boardAffectedMask = 0u;
	for(uint8_t i=0u;i<PLAYER_COUNT;i++){
		players[i].gridX = fwidth / 2u;
		players[i].gridY = fheight / 2u;
		players[i].repeat = 0u;
		players[i].activeFrames = 0u;
		players[i].chordState = 0u;
		players[i].chordX = players[i].chordY = 255u;
		if(players[i].device == INPUT_DEVICE_PAD)
			PositionPlayerCursorOnGrid(&players[i],players[i].gridX,players[i].gridY);
	}
	CopyPlayerToGlobals(soloPort);

	GetPrngNumber(0);
	// The minefield is generated on the first reveal so that the protected
	// opening is known.  Clear both logical layers before drawing the board.
	memset(field,0,sizeof(field));
	memset(viewfield,0,sizeof(viewfield));

	DrawMap2(0,0,BGMap);

	for(uint8_t x=0;x<MAXWIDTH;x++)
	for(uint8_t y=0;y<MAXHEIGHT;y++)
		SetTile(1+x,7+y,13);

	for(uint8_t x=0;x<fwidth;x++)
	for(uint8_t y=0;y<fheight;y++)
		SetVidGrid(x,y,0);
	
	//draw border edge
	if(flags & BIGFIELD){
		if(fheight < MAXHEIGHT)
			for(uint8_t x=0;x<fwidth;x++)
				SetTile(x+1+xoff,fheight+7+yoff,GRIDSTART+5);
		if(fwidth < MAXWIDTH)
			for(uint8_t y=0;y<fheight;y++)
				SetTile(fwidth+1+xoff,y+7+yoff,GRIDSTART+6);
	}
	else{
		if(fheight < MAXHEIGHT)
			for(uint8_t x=0;x<(fwidth*2);x++)
				SetTile(x+1+(xoff*2),(fheight*2)+7+(yoff*2),GRIDSTART+5);
		if(fwidth < MAXWIDTH)
			for(uint8_t y=0;y<(fheight*2);y++)
				SetTile((fwidth*2)+1+(xoff*2),y+7+(yoff*2),GRIDSTART+6);
	}

}

static uint16_t BoardRandom(void){
	/* The video/music/input PRNG is deliberately separate from board generation. */
	boardRandom ^= boardRandom << 13;
	boardRandom ^= boardRandom >> 17;
	boardRandom ^= boardRandom << 5;
	return (uint16_t)boardRandom;
}

static void InitField(uint8_t safeX, uint8_t safeY){
	bool reuse=onlineActive && !(flags&STARTED) && openingCandidate.valid &&
		openingCandidate.seed==boardRandom && openingCandidate.width==fwidth &&
		openingCandidate.height==fheight && openingCandidate.mines==nummines &&
		openingCandidate.cell==(((uint16_t)safeY<<5)|safeX);
	/* Any generator call either consumes the exact candidate or replaces its
	 * storage. Publish a new candidate only after generation has completed. */
	openingCandidate.valid=false;
	if(reuse){boardRandom=openingCandidate.after;return;}
	if(!onlineActive){
		boardRandom = GetPrngNumber(0);
		if(!boardRandom) boardRandom=0xace1u;
	}
	memset(field,0x11,sizeof(field));
	uint8_t work=0;
	for(uint8_t i=0;i<nummines;i++){
		uint8_t x,y;
		do{
			x=BoardRandom()%fwidth;y=BoardRandom()%fheight;
			NetworkPoll();
			if(++work==64u){work=0;if(!onlineActive) WaitVsync(1);}
		}while(GetGrid(x,y)==MINE ||
		        (abs((int)x-safeX)<=1 && abs((int)y-safeY)<=1));
		SetGrid(x,y,MINE);
		/* Update just the eight neighbours of each new mine. Previously every
		 * safe cell scanned its neighbourhood after all mines were placed. */
		for(int8_t dy=-1;dy<=1;dy++)
		for(int8_t dx=-1;dx<=1;dx++){
			int8_t nx=x+dx,ny=y+dy;
			if(nx<0 || ny<0 || nx>=fwidth || ny>=fheight) continue;
			uint8_t v=GetGrid(nx,ny);
			if(v!=MINE) SetGrid(nx,ny,v+1u);
		}
	}
}

/* UzeVBP's hardware-verified ~200 ns delay.  Keep this local: Wait200ns() is
 * not a public/linkable kernel API in every Uzebox configuration.  At the
 * 28.63636 MHz Uzebox clock, two LPM instructions take six cycles (~209 ns). */
#ifdef __AVR__
#define MOUSE_WAIT_200NS() __asm__ __volatile__("lpm\n\tlpm\n\t")
#else
#define MOUSE_WAIT_200NS() do { } while(0)
#endif

static void ReadControllersExtended(uint16_t *raw1, uint16_t *extended1,
                                    uint16_t *raw2, uint16_t *extended2){
	uint16_t low1 = 0, low2 = 0;
	uint16_t high1 = 0, high2 = 0;

	/*
	 * One shared 32-clock transaction reads both physical controller ports.
	 * The latch and clock lines are common, so sampling DATA1 and DATA2 on
	 * every clock costs essentially nothing and lets an SNES/Super Mouse live
	 * in either port.  Extended clocks are issued when either low word carries
	 * the mouse signature; the non-mouse port's extra bits are simply ignored.
	 */
	JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
	JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
	for(uint8_t i=0;i<9u;i++)
		MOUSE_WAIT_200NS();
	JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);

	for(uint8_t i=0;i<16u;i++){
		low1 >>= 1;
		low2 >>= 1;
		JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
		if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA1_PIN)) == 0)
			low1 |= 0x8000u;
		if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN)) == 0)
			low2 |= 0x8000u;
		JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
		for(uint8_t j=0;j<34u;j++)
			MOUSE_WAIT_200NS();
	}

	if((low1 | low2) & MOUSE_SIGNATURE){
		for(uint8_t i=0;i<9u;i++)
			MOUSE_WAIT_200NS();

		/* Clocks 17..24 are Y, 25..32 are X, both MSB first. */
		for(uint8_t i=0;i<16u;i++){
			high1 <<= 1;
			high2 <<= 1;
			JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
			if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA1_PIN)) == 0)
				high1 |= 1u;
			if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN)) == 0)
				high2 |= 1u;
			JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
			for(uint8_t j=0;j<34u;j++)
				MOUSE_WAIT_200NS();
		}
	}

	*raw1 = low1;
	*raw2 = low2;
	*extended1 = (low1 & MOUSE_SIGNATURE) ? high1 : 0u;
	*extended2 = (low2 & MOUSE_SIGNATURE) ? high2 : 0u;
}

static int8_t DecodeMouseAxis(uint8_t raw){
	int8_t amount = (int8_t)(raw & 0x7fu);
	return (raw & 0x80u) ? (int8_t)-amount : amount;
}

static void ApplyMouseAxis(uint8_t raw, uint8_t *position, uint8_t maximum){
	int16_t delta = (int16_t)DecodeMouseAxis(raw) * mouseSpeed;
	int16_t next = (int16_t)*position + delta;

	if(next < 0)
		next = 0;
	else if(next > maximum)
		next = maximum;

	*position = (uint8_t)next;
}

static bool PointerCoordsToGrid(uint8_t px, uint8_t py, uint8_t *gx, uint8_t *gy){
	uint16_t px0, py0, cellSize;
	uint16_t x = px;
	uint16_t y = py;

	if(!fwidth || !fheight)
		return false;

	if(flags & BIGFIELD){
		px0 = ((uint16_t)xoff + 1u) * 8u;
		py0 = ((uint16_t)yoff + 7u) * 8u;
		cellSize = 8u;
	}else{
		px0 = ((uint16_t)xoff * 2u + 1u) * 8u;
		py0 = ((uint16_t)yoff * 2u + 7u) * 8u;
		cellSize = 16u;
	}

	if(x < px0 || y < py0)
		return false;
	x -= px0;
	y -= py0;
	if(x >= (uint16_t)fwidth * cellSize || y >= (uint16_t)fheight * cellSize)
		return false;

	*gx = (uint8_t)(x / cellSize);
	*gy = (uint8_t)(y / cellSize);
	return true;
}

static bool PointerToGrid(uint8_t *gx, uint8_t *gy){
	return PointerCoordsToGrid(mx,my,gx,gy);
}

static void PositionPlayerCursorOnGrid(PlayerInputState *player, uint8_t gx, uint8_t gy){
	uint16_t px, py;

	if(gx >= fwidth || gy >= fheight)
		return;

	if(flags & BIGFIELD){
		px = ((uint16_t)xoff + 1u + gx) * 8u + 4u;
		py = ((uint16_t)yoff + 7u + gy) * 8u + 4u;
	}else{
		px = ((uint16_t)xoff * 2u + 1u + (uint16_t)gx * 2u) * 8u + 8u;
		py = ((uint16_t)yoff * 2u + 7u + (uint16_t)gy * 2u) * 8u + 8u;
	}

	player->x = (uint8_t)px;
	player->y = (uint8_t)py;
}

static uint8_t UpdatePhysicalPlayer(uint8_t playerIndex, uint16_t raw, uint16_t extended){
	PlayerInputState *player = &players[playerIndex];
	bool movementActivity = false;
	bool uiActivity = false;

	player->oldPad = player->pad;
	player->oldLb = player->lb;
	player->oldRb = player->rb;

	if(raw & MOUSE_SIGNATURE){
		uint8_t oldX = player->x;
		uint8_t oldY = player->y;
		bool motionInput = ((extended & 0x007fu) != 0u) || ((extended & 0x7f00u) != 0u);
		player->device = INPUT_DEVICE_MOUSE;
		player->pad = raw & (uint16_t)~(MOUSE_SIGNATURE | BTN_MOUSE_LEFT | BTN_MOUSE_RIGHT);
		ApplyMouseAxis((uint8_t)extended,&player->x,(uint8_t)(SCREEN_TILES_H*8u-9u));
		ApplyMouseAxis((uint8_t)(extended>>8),&player->y,(uint8_t)(SCREEN_TILES_V*8u-9u));
		player->lb = (raw & BTN_MOUSE_LEFT) != 0;
		player->rb = (raw & BTN_MOUSE_RIGHT) != 0;

		movementActivity = motionInput || player->x != oldX || player->y != oldY;
		uiActivity = movementActivity || player->pad != player->oldPad ||
		             player->lb != player->oldLb || player->rb != player->oldRb;

		uint8_t gx,gy;
		if(PointerCoordsToGrid(player->x,player->y,&gx,&gy)){
			player->gridX = gx;
			player->gridY = gy;
		}
	}else{
		player->device = INPUT_DEVICE_PAD;
		player->pad = raw;
		player->lb = (raw & BTN_A) != 0;
		player->rb = (raw & BTN_B) != 0;

		if(fwidth && fheight && !(flags & GUIOPEN) && !(flags & LOST) && !(flags & WON)){
			uint16_t dirs = player->pad & (BTN_RIGHT|BTN_LEFT|BTN_UP|BTN_DOWN);
			uint16_t olddirs = player->oldPad & (BTN_RIGHT|BTN_LEFT|BTN_UP|BTN_DOWN);
			bool step = false;

			if(!dirs){
				player->repeat = 0u;
			}else if(dirs != olddirs){
				player->repeat = 0u;
				step = true;
			}else if(player->repeat < PAD_REPEAT_DELAY){
				player->repeat++;
			}else{
				player->repeat++;
				if(player->repeat >= PAD_REPEAT_DELAY + PAD_REPEAT_RATE){
					player->repeat = PAD_REPEAT_DELAY;
					step = true;
				}
			}

			uint8_t oldGX = player->gridX;
			uint8_t oldGY = player->gridY;
			if(step){
				if((dirs & BTN_RIGHT) && !(dirs & BTN_LEFT) && player->gridX+1u < fwidth)
					player->gridX++;
				else if((dirs & BTN_LEFT) && !(dirs & BTN_RIGHT) && player->gridX)
					player->gridX--;

				if((dirs & BTN_DOWN) && !(dirs & BTN_UP) && player->gridY+1u < fheight)
					player->gridY++;
				else if((dirs & BTN_UP) && !(dirs & BTN_DOWN) && player->gridY)
					player->gridY--;
			}
			movementActivity = (step && dirs) || oldGX != player->gridX || oldGY != player->gridY;
			PositionPlayerCursorOnGrid(player,player->gridX,player->gridY);
		}else{
			player->repeat = 0u;
		}
		uiActivity = movementActivity || player->pad != player->oldPad;
	}

	if((player->pad & (BTN_START|BTN_SELECT|BTN_Y|BTN_B)) ==
	   (BTN_START|BTN_SELECT|BTN_Y|BTN_B))
		SoftReset();

	/* Movement or reveal/mark button activity keeps a second cursor alive.
	   This only controls drop-in co-op visibility; high-score qualification is
	   tracked separately and changes only when a player actually changes the board. */
	bool gameplayActivity = movementActivity ||
	                        player->lb != player->oldLb || player->rb != player->oldRb;
	if(gameplayActivity)
		player->activeFrames = COOP_TIMEOUT_FRAMES;
	else if(player->activeFrames)
		player->activeFrames--;

	uint8_t events = 0u;
	if(uiActivity) events |= INPUT_EVENT_UI;
	if(gameplayActivity) events |= INPUT_EVENT_GAME;
	return events;
}

static void CopyPlayerToGlobals(uint8_t playerIndex){
	PlayerInputState *player = &players[playerIndex];
	mx = player->x;
	my = player->y;
	inputDevice = player->device;
	oldpadstate = player->oldPad;
	padstate = player->pad;
	mlbwd = player->oldLb;
	mlb = player->lb;
	mrbwd = player->oldRb;
	mrb = player->rb;
	mousePort = playerIndex;
}

static void Input(){
	uint16_t raw1, raw2, extended1, extended2;
	ReadControllersExtended(&raw1,&extended1,&raw2,&extended2);

	uint8_t events0 = UpdatePhysicalPlayer(0u,raw1,extended1);
	uint8_t events1 = UpdatePhysicalPlayer(1u,raw2,extended2);
	bool uiActivity0 = (events0 & INPUT_EVENT_UI) != 0u;
	bool uiActivity1 = (events1 & INPUT_EVENT_UI) != 0u;
	bool gameActivity0 = (events0 & INPUT_EVENT_GAME) != 0u;
	bool gameActivity1 = (events1 & INPUT_EVENT_GAME) != 0u;

	if(uiActivity0)
		lastActivePort = 0u;
	if(uiActivity1)
		lastActivePort = 1u;

	/* Menus remain a one-pointer UI: whichever physical port acts most recently
	   owns the normal white/gray pointer.  Gameplay is different: activity from
	   the other port while the current player's ten-second activity window is
	   still live drops directly into shared-board co-op. */
	if(flags & GUIOPEN){
		coopActive = false;
		if(uiActivity0) soloPort = 0u;
		if(uiActivity1) soloPort = 1u;
	}else if(fwidth && fheight && !(flags & LOST) && !(flags & WON)){
		if(coopActive){
			if(!players[0].activeFrames || !players[1].activeFrames){
				coopActive = false;
				if(players[0].activeFrames) soloPort = 0u;
				else if(players[1].activeFrames) soloPort = 1u;
				else soloPort = lastActivePort;
			}
		}else if(gameActivity0 && gameActivity1){
			coopActive = true;
		}else if(gameActivity0){
			if(soloPort != 0u && players[soloPort].activeFrames){
				coopActive = true;
			}else{
				soloPort = 0u;
			}
		}else if(gameActivity1){
			if(soloPort != 1u && players[soloPort].activeFrames){
				coopActive = true;
			}else{
				soloPort = 1u;
			}
		}
	}else{
		if(uiActivity0) soloPort = 0u;
		if(uiActivity1) soloPort = 1u;
	}

	uiPort = coopActive ? lastActivePort : soloPort;
	CopyPlayerToGlobals(uiPort);

#ifdef MOUSE_DIAGNOSTICS
	if(uiPort == 0u){
		diagRawWord = raw1;
		diagMotionWord = extended1;
	}else{
		diagRawWord = raw2;
		diagMotionWord = extended2;
	}
#endif
}

static void Win(){
	for(uint8_t x=0;x<fwidth;x++)
	for(uint8_t y=0;y<fheight;y++)
		if(GetGrid(x,y) == MINE)
			SetVidGrid(x,y,FLAG);
	numflags = nummines;
	DrawFace(14u*8u,2u*8u,4u);
	flags |= WON;
	if(flags & SOUND)
		TriggerFx(VICTORYFX,255,true);
	if(!onlineActive && skill < 3 && boardAffectedMask != 0x03u){
		LoadHighScore(skill);
		if(seconds < time)
			VictoryMenu();
	}
}

static void Loss(){
	uint8_t t,t2;
	
	WaitVsync(1);

	//expose all mines
	for(uint8_t x=0;x<fwidth;x++)
	for(uint8_t y=0;y<fheight;y++){
		t = GetGrid(x,y);
		t2 = GetVidGrid(x,y);
		if(t == MINE){
			if(t2 != FLAG)
				SetVidGrid(x,y,MINE+(x == mgridx && y == mgridy));
		}
		else if(t2 == FLAG)//falsely marked mine
			SetVidGrid(x,y,MINE+2);//draw a mine with an x over it
	}
	
	flags |= LOST;

	if(flags & SOUND){
		TriggerFx(EXPLODEFX,128,false);
		TriggerFx(EXPLODEFX+1,128,false);
	}
}

inline void SetGrid(uint8_t x, uint8_t y, uint8_t g){
	uint8_t t;

	if(x%2 || x == 1){
		t = (field[x/2][y] & 0b11110000);
		field[x/2][y] = (t|g);
	}
	else{
		t = (field[x/2][y] & 0b00001111);
		g <<= 4;
		field[x/2][y] = (t|g);
	}
}

inline uint8_t GetGrid(uint8_t x, uint8_t y){

	if(x%2 || x == 1)
		return (field[x/2][y] & 0b00001111);
	else
		return (field[x/2][y] & 0b11110000)>>4;
}

inline void SetViewGrid(uint8_t x, uint8_t y, uint8_t g){
	uint8_t t;

	if(x & 1){
		t = viewfield[x/2][y] & 0xf0;
		viewfield[x/2][y] = t | (g & 0x0f);
	}else{
		t = viewfield[x/2][y] & 0x0f;
		viewfield[x/2][y] = t | ((g & 0x0f)<<4);
	}
}

inline uint8_t GetViewGrid(uint8_t x, uint8_t y){
	if(x & 1)
		return viewfield[x/2][y] & 0x0f;
	return viewfield[x/2][y] >> 4;
}

static uint8_t GetVidGrid(uint8_t x, uint8_t y){
	if(x >= fwidth || y >= fheight)
		return 0xff;
	return GetViewGrid(x,y);
}

static void SetVidGrid(uint8_t x, uint8_t y, uint8_t t){
	if(x >= fwidth || y >= fheight)
		return;

	uint8_t previous=GetViewGrid(x,y);
	if(t>=1u && t<=9u && (previous==OPEN || previous==QUESTION || previous==FLOOD_PENDING))
		safeRemaining--;
	SetViewGrid(x,y,t);
	PaintGrid(x,y,t);
}

/* Presentation can draw unconfirmed local actions without modifying either
 * logical board layer or the remaining-safe-cell counter. */
static void PaintGrid(uint8_t x, uint8_t y, uint8_t t){
	if(!(flags & BIGFIELD)){
		x *= 2;
		y *= 2;
		t *= 4;
		x += xoff*2;
		y += yoff*2;
		t += GRIDSTART;
		SetTile(x+1,y+7,t+0);
		SetTile(x+2,y+7,t+1);
		SetTile(x+1,y+8,t+2);
		SetTile(x+2,y+8,t+3);
	}
	else{
		x += xoff;
		y += yoff;
		t += GRIDSTART+60;//offset to small tiles
		SetTile(x+1,y+7,t);
	}
}

static void DrawNumber(uint8_t x, uint8_t y, int num){

	for(uint8_t yo=0;yo<3;yo++)
	for(uint8_t xo=0;xo<2;xo++)
		SetTile(x+xo,y+yo,pgm_read_byte(&NumberMaps[(num*6)+(yo*2)+xo])+NUMBERSTART-1);
}

static void DrawTimer(){
	uint8_t c,i,x;

	x = 26;
	int val = seconds;
	 
	for(i=0;i<3;i++){
		c=val%10;
		if(val>0 || i==0){
			DrawNumber(x,2,c);
			 x -= 2;
		}else{
			DrawNumber(x,2,0);
			x -= 2;
		}
		val=val/10;
	}
}

static void DrawMineCount(){
	uint8_t c,i,x;

	x = 6;
	 int displayFlags=onlineActive ? NetworkPreviewFlagCount() : numflags;
	 int val = abs(nummines-displayFlags);
	 if(val > 99)
		val = 99;

	for(i=0;i<3;i++){
		c=val%10;
		if(val>0 || i==0){
			DrawNumber(x,2,c);
			 x -= 2;
		}else{
			DrawNumber(x,2,0);
			x -= 2;
		}
		val=val/10;
	}

	if(displayFlags > nummines){//draw negative sign
		 DrawNumber(2,2,10);
	}
 
}

static void DrawFaceBase(uint8_t x, uint8_t y, uint8_t override, uint8_t tileBase){
	uint8_t face = 0u;
	bool pressed = mlb;
	if(!(flags & GUIOPEN) && coopActive)
		pressed = players[0].lb || players[1].lb;

	if(override != 255u)
		face = override;
	else if(flags & LOST)
		face = 2u;
	else if(flags & WON)
		face = 4u;
	else if(pressed)
		face = 1u;

	uint8_t tx = x / 8u;
	uint8_t ty = y / 8u;
	for(uint8_t yo=0u;yo<3u;yo++)
		for(uint8_t xo=0u;xo<3u;xo++)
			SetTile(tx+xo,ty+yo,tileBase+pgm_read_byte(&FaceMaps[face*9u+yo*3u+xo])-1u);
}

static void DrawFace(uint8_t x, uint8_t y, uint8_t override){
	/* Gameplay face tiles are appended to GameTiles. */
	if(onlineActive && override==255u && NetworkPreviewHasLoss()) override=2u;
	DrawFaceBase(x,y,override,FACESTART);
}



static void HideCursorSprite(uint8_t spriteIndex){
	sprites[spriteIndex].x = 255u;
	sprites[spriteIndex].y = 255u;
	sprites[spriteIndex].tileIndex = CURSOR_WHITE;
	sprites[spriteIndex].flags = 0u;
}

static void SetCursorSprite(uint8_t spriteIndex, uint8_t x, uint8_t y, uint8_t tile){
	sprites[spriteIndex].x = x;
	sprites[spriteIndex].y = y;
	sprites[spriteIndex].tileIndex = tile;
	sprites[spriteIndex].flags = 0u;
}

static void DrawCursor(){
	if(onlineActive){DrawNetworkCursors();return;}
	if(!(flags & GUIOPEN) && coopActive){
		SetCursorSprite(0u,players[0].x,players[0].y,CURSOR_RED);
		SetCursorSprite(1u,players[1].x,players[1].y,CURSOR_BLUE);
	}else{
		SetCursorSprite(0u,mx,my,CURSOR_WHITE);
		HideCursorSprite(1u);
	}
}

static bool CheckVictory(){
	return (flags & STARTED) && safeRemaining==0;
}

static void FloodFill(uint8_t x, uint8_t y){
	/* A ring handles the usual frontier without whole-board scans. In the
	 * exceptional full-ring case, pending nibbles retain overflow work. Only
	 * after the ring drains do we collect another bounded batch. */
	uint8_t head=0,tail=0,count=1,work=0;
	bool overflow=false;
	scratch.search[0]=((uint16_t)y<<5)|x;
	head=1;
	SetViewGrid(x,y,FLOOD_PENDING);
	for(;;){
		while(count){
			uint16_t packed=scratch.search[tail];
			if(++tail==FLOOD_SEARCH_CAPACITY) tail=0;
			count--;
			uint8_t cx=packed&31u,cy=packed>>5;
			uint8_t value=GetGrid(cx,cy);
			SetVidGrid(cx,cy,value);
			if(value==1u){
				for(int8_t dy=-1;dy<=1;dy++)
				for(int8_t dx=-1;dx<=1;dx++){
					int8_t nx=cx+dx,ny=cy+dy;
					if(nx<0 || ny<0 || nx>=fwidth || ny>=fheight || GetViewGrid(nx,ny)!=OPEN) continue;
					SetViewGrid(nx,ny,FLOOD_PENDING);
					if(count<FLOOD_SEARCH_CAPACITY){
						scratch.search[head]=((uint16_t)ny<<5)|(uint8_t)nx;
						if(++head==FLOOD_SEARCH_CAPACITY) head=0;
						count++;
					}else overflow=true;
				}
			}
			NetworkPoll();
			/* NetworkPoll captures input at each video tick. The video ISR
			 * preempts this work; online play needs no extra animation wait. */
			if(++work==64u){work=0;if(!onlineActive) WaitVsync(1);}
		}
		if(!overflow) break;
		overflow=false;
		for(uint8_t cy=0;cy<fheight;cy++){
			for(uint8_t cx=0;cx<fwidth;cx++){
				if(GetViewGrid(cx,cy)==FLOOD_PENDING){
					if(count<FLOOD_SEARCH_CAPACITY){
						scratch.search[head]=((uint16_t)cy<<5)|cx;
						if(++head==FLOOD_SEARCH_CAPACITY) head=0;
						count++;
					}else overflow=true;
				}
				if(++work==32u){work=0;NetworkPoll();}
			}
		}
	}
}

/* Kept in this translation unit to share the board/input helpers without
 * exporting mutable game state. */
#include "network/uzesweeper_net.inc"

static void SaveHighScore(uint8_t slot, unsigned short scoreTime, const char *playerName){
	if(slot >= 3)
		return;

	struct EepromBlockStruct ebs;
	ebs.id = MINE_SWEEPER_ID;

	if(EepromReadBlock(ebs.id, &ebs) != 0){
		for(uint8_t s=0;s<3;s++){
			ebs.data[(s*10)+0] = 'P';
			ebs.data[(s*10)+1] = 'L';
			ebs.data[(s*10)+2] = 'A';
			ebs.data[(s*10)+3] = 'Y';
			ebs.data[(s*10)+4] = 'E';
			ebs.data[(s*10)+5] = 'R';
			ebs.data[(s*10)+6] = ' ';
			ebs.data[(s*10)+7] = 0;
			ebs.data[(s*10)+8] = 999 & 255;
			ebs.data[(s*10)+9] = 999 >> 8;
		}
	}

	for(uint8_t i=0;i<7;i++)
		ebs.data[i+(slot*10)] = playerName[i];
	ebs.data[7+(slot*10)] = 0;
	ebs.data[8+(slot*10)] = scoreTime & 255;
	ebs.data[9+(slot*10)] = (scoreTime>>8)&255;
	EepromWriteBlock(&ebs);
}

static void LoadHighScore(uint8_t slot){
	if(slot >= 3)
		return;

	struct EepromBlockStruct ebs;
	ebs.id = MINE_SWEEPER_ID;

	if(EepromReadBlock(ebs.id, &ebs) != 0){//no save game
		SaveHighScore(0,999,"PLAYER ");
		if(EepromReadBlock(ebs.id, &ebs) != 0){
			time = 999;
			strcpy(name,"ERROR");
			return;
		}
	}

	for(uint8_t i=0;i<7;i++)
		name[i] = ebs.data[i+(slot*10)];
	name[7] = 0;
	time = (ebs.data[8+(slot*10)] & 255)+(ebs.data[9+(slot*10)]<<8);
}

