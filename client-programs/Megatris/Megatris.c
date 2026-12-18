/*
 *  Uzebox(tm) Megatris
 *  Copyright (C) 2008-2009  Alec Bourque
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

/*
About this program:
-------------------

The game's main complication is the "multi-tasking" aspect. 2 players (game fields)
must play simultaneously, at there own speed, plus all the
animations. To avoid using a RTOS or develop some complex task
scheduler, a simpler approach was taken. A global "active field" variable
"f" is used by all functions implicated in parallel execution. That
way, both field code can be executed sequentially. A master loop call in turn
both fields. A state machine enable to have "non-blocking" animations. That
is, if player 1 "Tetris" animation is playing (and the next block is frozen), 
player 2 continues playing, unnafected. 

Concerning graphics, the main screen uses a special map, called the main map.
It is the size of VRAM (40x28) and is stored as the normal kernel RLE map. During
gameplay a tetramino overwrites VRAM locations. RestoreTile() uses a compact
per-row RLE decoder index generated at build time to recover the original
background tile at an arbitrary (x,y), without keeping a second full map.

Side notes
----------
Your should keep free RAM under 85-86% to leave space for the heap and the stack.
IF you use more than that, your risk random collisions that will crash the program.

Also, the game is not optimized at all, its even quite terrible. So if your find something
weird or seems inneficient, well, your are probably right! In fact that was 
quite the idea. Program, have fun and don't care about CPU power, theres plenty left!

*/

#include <stdbool.h>
#include <avr/io.h>
#include <stdlib.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "ai_trainer.h"
#ifndef MEGATRIS_NET
#define MEGATRIS_NET 0
#endif
#if MEGATRIS_NET
#include <string.h>
#include "mt_network.h"
static bool networkMode;

static u16 networkButtons[2], networkGarbageRng[2];
static u8 networkAttack;
static void NetworkMain(void);
#endif

#if AI_TRAINER
/* The trainer links no stock sound engine. Compile every legacy/menu audio call
 * to a true no-op so discarded/retained UI helpers cannot leave unresolved
 * StartSong/StopSong/ResumeSong/TriggerFx references. */
#define InitMusicPlayer(x) ((void)0)
#define StartSong(x) ((void)0)
#define StopSong() ((void)0)
#define ResumeSong() ((void)0)
#define TriggerFx(a,b,c) ((void)0)

/* soundMixerInline.s always calls ProcessMusic once per video frame.  The
 * trainer deliberately omits uzeboxSoundEngine.c, so provide the ABI hook
 * without pulling the music engine (and its RAM) back into the build. */
void ProcessMusic(void) {}
#endif

struct tetraminoStruct {
				  char size;
				  const char blocks[4][16];

				  };

const struct tetraminoStruct tetraminos[] PROGMEM={

										//Tetrimino: S
										{3,
										{{0,1,1,
										 1,1,0,
										 0,0,0},

										 {0,1,0,
										  0,1,1,
										  0,0,1},

										 {0,0,0,
										  0,1,1,
										  1,1,0},

										 {1,0,0,
										  1,1,0,
										  0,1,0}}
										},

										//J
										{3,

										{{2,0,0,
										 2,2,2,
										 0,0,0},

										 {0,2,2,
										  0,2,0,
										  0,2,0},

										 {0,0,0,
										  2,2,2,
										  0,0,2},

										 {0,2,0,
										  0,2,0,
										  2,2,0}}
										},

										//Tetrimino: L
 										{3,
										{{0,0,3,
										 3,3,3,
										 0,0,0},

										 {0,3,0,
										  0,3,0,
										  0,3,3},

										 {0,0,0,
										  3,3,3,
										  3,0,0},

										 {3,3,0,
										  0,3,0,
										  0,3,0}}
										},

										//Tetrimino: O
										{2,
										{{4,4,
										 4,4},

										{4,4,
										 4,4},

										{4,4,
										 4,4},

										{4,4,
										 4,4}}
										},

										//Tetrimino: T										
										{3,
										{{0,5,0,
										 5,5,5,
										 0,0,0},

										 {0,5,0,
										  0,5,5,
										  0,5,0},

										 {0,0,0,
										  5,5,5,
										  0,5,0},

										 {0,5,0,
										  5,5,0,
										  0,5,0}}
										},

										//I
										{4,
									   {{0,0,0,0,
										 6,6,6,6,
										 0,0,0,0,
										 0,0,0,0},

										{0,0,6,0,
										 0,0,6,0,
										 0,0,6,0,
										 0,0,6,0},
										
										{0,0,0,0,
										 0,0,0,0,
										 6,6,6,6,
										 0,0,0,0},

										{0,6,0,0,
										 0,6,0,0,
										 0,6,0,0,
										 0,6,0,0}}

										},


										//Tetrimino: Z
										{3,
										{{7,7,0,
										 0,7,7,
										 0,0,0},

										 {0,0,7,
										  0,7,7,
										  0,7,0},

										 {0,0,0,
										  7,7,0,
										  0,7,7},

										 {0,7,0,
										  7,7,0,
										  7,0,0}}
										}
										
			


									  };

#define O_TETRAMINO 3
#define T_TETRAMINO 4
#define I_TRETRAMINO 5
#define BG_TILE 21
#define CURSOR_TILE 11

#define LOCK_DELAY 31
#define DAS_DEFAULT 8
#define DAS_MIN 1
#define DAS_MAX 20
#define APR_DEFAULT 4
#define APR_MIN 1
#define APR_MAX 10
#define SOFT_DROP_DELAY 3
#define LOCK_RESET_LIMIT 15
#define PREVIEW_Y 12
#define PREVIEW_X_P1 14
#define PREVIEW_X_P2 22
#define HOLD_X_P1 14
#define HOLD_X_P2 22
#define HOLD_Y 21
#define GARBAGE_X_P1 13
#define GARBAGE_X_P2 20
#define GARBAGE_Y 24

#define CPU_SKILL_MIN 1
#define CPU_SKILL_MAX 9
#define CPU_SKILL_DEFAULT 4
#define CPU_BEAM_WIDTH 8
#define CPU_PACKED_ROWS 28
#define CPU_WORK_PER_SKILL 6
#define CPU_STRATEGY_BUILD 0
#define CPU_STRATEGY_BALANCED 1
#define CPU_STRATEGY_SURVIVE 2
#define DEMO_IDLE_FRAMES (60U*30U)
#define GARBAGE_ALIGNMENT_PROBABILITY 72
#define CPU_X_MIN -2
#define CPU_X_MAX 9
#define ANIMATE_LOCK 1
#define ANIMATE_NONE 0

#define FIELD_HEIGHT 22
#define FIELD_WIDTH 10
#define NEW_BLOCK -1
#define NO_BLOCK -1
#define UNDEFINED -1
#define INACTIVE -1
#define GHOST_TILE 19 //9
#define LINES_PER_LEVEL 10
#define CPU_VS_CPU_LEVEL 10

#define ANIM_BACK_TO_BACK 0
#define ANIM_T_SPIN 1
#define ANIM_TETRIS 2

/*
 * Compact collision profiles for fast gravity, ghost landing and CPU search.
 * Each rotation stores four local row masks plus the bottom occupied cell for
 * each local column.  This deliberately duplicates a little tetramino data in
 * flash so hot paths do not repeatedly LPM the 4x4 source matrix.
 */
struct cpuShapeStruct {
	unsigned char rowMask[4];
	char bottom[4];
	char minX;
	char maxX;
};

#define CPU_SHAPE(r0,r1,r2,r3,b0,b1,b2,b3,mn,mx) \
	{{r0,r1,r2,r3},{b0,b1,b2,b3},mn,mx}

const struct cpuShapeStruct cpuShapes[7][4] PROGMEM={
	/* S */ {
		CPU_SHAPE(6,3,0,0, 1,1,0,-1, 0,2),
		CPU_SHAPE(2,6,4,0, -1,1,2,-1, 1,2),
		CPU_SHAPE(0,6,3,0, 2,2,1,-1, 0,2),
		CPU_SHAPE(1,3,2,0, 1,2,-1,-1, 0,1)},
	/* J */ {
		CPU_SHAPE(1,7,0,0, 1,1,1,-1, 0,2),
		CPU_SHAPE(6,2,2,0, -1,2,0,-1, 1,2),
		CPU_SHAPE(0,7,4,0, 1,1,2,-1, 0,2),
		CPU_SHAPE(2,2,3,0, 2,2,-1,-1, 0,1)},
	/* L */ {
		CPU_SHAPE(4,7,0,0, 1,1,1,-1, 0,2),
		CPU_SHAPE(2,2,6,0, -1,2,2,-1, 1,2),
		CPU_SHAPE(0,7,1,0, 2,1,1,-1, 0,2),
		CPU_SHAPE(3,2,2,0, 0,2,-1,-1, 0,1)},
	/* O */ {
		CPU_SHAPE(3,3,0,0, 1,1,-1,-1, 0,1),
		CPU_SHAPE(3,3,0,0, 1,1,-1,-1, 0,1),
		CPU_SHAPE(3,3,0,0, 1,1,-1,-1, 0,1),
		CPU_SHAPE(3,3,0,0, 1,1,-1,-1, 0,1)},
	/* T */ {
		CPU_SHAPE(2,7,0,0, 1,1,1,-1, 0,2),
		CPU_SHAPE(2,6,2,0, -1,2,1,-1, 1,2),
		CPU_SHAPE(0,7,2,0, 1,2,1,-1, 0,2),
		CPU_SHAPE(2,3,2,0, 1,2,-1,-1, 0,1)},
	/* I */ {
		CPU_SHAPE(0,15,0,0, 1,1,1,1, 0,3),
		CPU_SHAPE(4,4,4,4, -1,-1,3,-1, 2,2),
		CPU_SHAPE(0,0,15,0, 2,2,2,2, 0,3),
		CPU_SHAPE(2,2,2,2, -1,3,-1,-1, 1,1)},
	/* Z */ {
		CPU_SHAPE(3,6,0,0, 0,1,1,-1, 0,2),
		CPU_SHAPE(4,6,2,0, -1,2,1,-1, 1,2),
		CPU_SHAPE(0,3,6,0, 1,2,2,-1, 0,2),
		CPU_SHAPE(2,3,1,0, 2,1,-1,-1, 0,1)}
};
#undef CPU_SHAPE

/* 4-bit population count used by the row-mask scorer. */
const unsigned char cpuPop4[16] PROGMEM={0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4};

//RLE-aware background restore (implemented below after graphics.inc).
void RestoreTile(unsigned char x,unsigned char y);

void menu(void);
void drawTetramino(int x,int y,int tetramino,int rotation,int forceTile,bool restore,bool clipToField);
void drawBigLetter(int cx,int cy,char letter,int tile);
void game(void);
bool processGravity(void);
unsigned char processControls(void);
bool updateFields(void);
void initFields(void);
bool moveBlock(int dispX,int dispY);
void issueNewBlock(int block);
void drawPreview(unsigned char field);
void PrintUnsignedRight(unsigned char right,unsigned char y,unsigned long value);
unsigned char PeekPiece(unsigned char field,unsigned char offset);
bool lockBlock(void);
void doGameOver(void);
bool rotateBlock(int newRotation);
bool fitCheck(int x,int y,int block,int rotation);
void hardDrop(void);
void fillFieldLine(int y,int tile);
void copyFieldLines(int rowSource,int rowDest,int len);
unsigned char waitKey();
void fill(int x,int y,int width,int height,int tile);
void updateStats(int lines,int softDropTiles,int hardDropTiles,int tSpin);
void hold(void);
void waitForStartGame(void);
void updateGhostPiece(bool restore);
void restore(int x,int y,int width,int height);
unsigned int pieceRngNext(unsigned int *state);
void shufflePieceBag(unsigned char *bag,unsigned int *state);
void initPieceQueue(unsigned char field,unsigned int seed);
unsigned char takeQueuedPiece(unsigned char field);
void applyManipulationLockReset(bool wasGrounded);
bool processGarbage();
void optionsMenu();
void runStateMachine();
bool animFields(void);
void WaitVsyncAndProcessAnimations(int count);
bool doGameContinue(void);
void DrawLogo(void);
void DrawMainMenu(void);
void OptionsMenu(void);
void restoreFields(void);

unsigned char processCpuControls(void);
void cpuResetSearch(void);
void cpuThink(unsigned char budget);
bool cpuFrameExpired(void);
void DrawCpuMenuEntry(void);
void cpuRecordMatchResult(void);
void RunDemo(void);
void PlayFx(unsigned char patch,unsigned char volume,bool retrigger);
unsigned char cpuClearRows(unsigned int *rows);
bool cpuHasHoleFreeLanding(const unsigned char *heights,unsigned char block,bool *aborted);
unsigned char cpuRotationCount(unsigned char block);
void rebuildFieldTopRows(unsigned char field);
char fastDropYFromTops(const unsigned char *topRows,unsigned char block,unsigned char rotation,char pieceX,bool *valid);

bool updateFieldsEvent(void);
void processAnimations(unsigned char f);

#if AI_TRAINER
/* The trainer needs collision/gameplay state but not the 220-byte color surface.
 * rowBits[] is already the authoritative occupancy map.  Legacy human/UI-only
 * members are retained as aliases in one 4-byte scratch union so all shared
 * source still compiles without charging SRAM for state the trainer never uses
 * semantically. */
struct fieldStruct {
	unsigned char currentState;
	unsigned char subState;
	unsigned char lastClearCount;
	union {
		bool hardDroppped;
		char nextBlock;
		char currBlockSize;
		char right;
		char bottom;
		unsigned long score;
		unsigned int nextLevel;
		unsigned char height;
		unsigned char level;
		unsigned int lastButtons;
		unsigned char autoRepeatDelay;
		unsigned char interRepeatDelay;
		unsigned char dasDelay;
		unsigned char aprDelay;
		unsigned char softDropDelay;
		unsigned char nextBlockPosX;
		unsigned char nextBlockPosY;
	};
	unsigned char currBlock;
	char holdBlock;
	char currBlockX;
	char currBlockY;
	unsigned char currBlockRotation;
	char ghostBlockY;
	char left;
	char top;
	bool locking;
	char currLockDelay;
	unsigned char lockResetCount;
	char gravity;
	char currGravity;
	unsigned int lines;
	bool gameOver;
	bool canHold;
	bool kickUp;
	bool useGhostBlock;
	unsigned char backToBack;
	unsigned char garbageQueue;
	unsigned char lastHole;
	unsigned int rowBits[22];
	unsigned char topRow[10];
	unsigned char holdBlockPosX;
	unsigned char holdBlockPosY;
	unsigned char bag[7];
	unsigned char nextBag[7];
	unsigned char bagPos;
	unsigned int pieceRng;
	bool tSpin;
	bool lastOpIsRotation;
	unsigned char tSpinAnimFrame;
	unsigned char backToBackAnimFrame;
	unsigned char tetrisAnimFrame;
};
#else
struct fieldStruct {
					unsigned char currentState;
					unsigned char subState;	
					unsigned char lastClearCount;
					bool hardDroppped;
					char nextBlock;
					unsigned char currBlock;
					char holdBlock;
					char currBlockSize;
					char currBlockX;
					char currBlockY;
					unsigned char currBlockRotation;
					char ghostBlockY;
					char left;
					char right;
					char bottom;
					char top;
					bool locking;
					char currLockDelay;
					unsigned char lockResetCount;
					char gravity;			//the delay in frames between blocks moving down
					char currGravity;				
					unsigned long score;
					unsigned int lines;
					unsigned int nextLevel;
					unsigned char height;
					unsigned char level;					
					bool gameOver;
					bool canHold;
					unsigned int lastButtons;
					unsigned char autoRepeatDelay;
					unsigned char interRepeatDelay;
					unsigned char dasDelay;		// horizontal delayed-auto-shift, in 60 Hz ticks
					unsigned char aprDelay;		// horizontal auto-repeat period, in 60 Hz ticks
					unsigned char softDropDelay;
					bool kickUp;
					bool useGhostBlock;
					unsigned char backToBack;
					unsigned char garbageQueue;
					unsigned char lastHole;
					unsigned char surface[22][10];
					unsigned int rowBits[22];		//10-bit collision occupancy mirror for fast AI/line tests
					unsigned char topRow[10];		//first occupied row per column; FIELD_HEIGHT = empty
					unsigned char nextBlockPosX;
					unsigned char nextBlockPosY;
					unsigned char holdBlockPosX;
					unsigned char holdBlockPosY;
					unsigned char bag[7];			//current deterministic 7-bag
					unsigned char nextBag[7];		//precomputed following 7-bag
					unsigned char bagPos;			//next unread entry in bag[]
					unsigned int pieceRng;			//per-field queue RNG
					bool tSpin;		   //t-spin detected on last lock 1,2,3 (or zero=no t-spin)
					bool lastOpIsRotation;		//true if last move was a rotation (gravity, or move -> false)
					unsigned char tSpinAnimFrame;
					unsigned char backToBackAnimFrame;
					unsigned char tetrisAnimFrame;
					};

#endif
struct fieldStruct fields[2];

#include "mt_storage.h"

struct cpuAiStruct {
	bool searching;
	bool planReady;
	unsigned char piece;
	unsigned char searchPiece;
	bool searchUseHold;
	unsigned char rotation;
	char x;
	int bestScore;
	char bestX;
	unsigned char bestRotation;
	bool bestUseHold;

	/* Incremental two-ply beam search state.  All of it survives a VSync yield. */
	unsigned char phase;
	unsigned char beamCount;
	unsigned char beamIndex;
	unsigned char secondRotation;
	char secondX;
	bool secondPrepared;
	unsigned char strategyMode;
	unsigned char actionCooldown;
	bool firstHasTetris;          //hard-priority: if any reachable Tetris exists, only Tetrises enter the beam
};

struct cpuAiStruct cpuAi[2];
/* The beam itself is shared. Only one CPU planner owns it at a time; this
 * preserves the full 8-wide search while avoiding a second 320-byte copy for
 * attract mode. The other CPU still advances gameplay and simply waits for
 * planner ownership. */
#if MEGATRIS_NET
union MT_Storage mtStorage;
_Static_assert(sizeof(mtStorage.cpuBeam)/sizeof(mtStorage.cpuBeam[0])==CPU_BEAM_WIDTH,
    "Shared storage must preserve the full AI beam");
_Static_assert(sizeof(mtStorage.cpuBeam[0].packedRows)==CPU_PACKED_ROWS,
    "Shared storage must preserve every packed board row");
#define cpuBeam mtStorage.cpuBeam
#define networkPlay mtStorage.online.play
#else
struct cpuBeamStruct cpuBeam[CPU_BEAM_WIDTH];
#endif
signed char cpuBeamOwner=-1;
/* Shared candidate scratch: AI fields are serviced sequentially. */
unsigned int cpuWorkRows[FIELD_HEIGHT];
unsigned char cpuWorkHeights[FIELD_WIDTH];
/* Second-ply unpack state is also shared because planner ownership persists
 * across VSync yields until that CPU's search is complete. */
unsigned int cpuSecondRows[FIELD_HEIGHT];
unsigned char cpuSecondTops[FIELD_WIDTH];

/* Visible controller cadence is intentionally independent from planning speed. */
const unsigned char cpuActionCadence[CPU_SKILL_MAX] PROGMEM={8,7,6,5,4,4,3,3,2};

const char strCopyright[] PROGMEM ="2008 ALEC BOURQUE";
const char strWebsite[] PROGMEM ="HTTP://WWW.UZEBOX.ORG"; //"HTTP://WWW.BELOGIC.COM/UZEBOX";
const char strLicence[] PROGMEM ="LICENCED UNDER GNU GPL V3";

const char strMenu1PGame[] PROGMEM ="1 PLAYER";
const char strMenu2PGame[] PROGMEM ="2 PLAYER";
const char strMenuVsCpuGame[] PROGMEM ="VS CPU  ";
const char strMenuOptions[] PROGMEM ="OPTIONS";
const char strMenuUzenet[] PROGMEM ="UZENET";
const char strLines[] PROGMEM = "LINES";
const char strLevel[] PROGMEM = "LEVEL";
const char strScore[] PROGMEM = "SCORE";
const char strNext[] PROGMEM = "NEXT";

const char strGameOver[] PROGMEM ="GAME OVER!";
const char strYouWin[] PROGMEM ="YOU WIN!";
const char strYouLose[] PROGMEM ="YOU LOSE!!";

const char strPress[] PROGMEM ="PRESS";
const char strStart[] PROGMEM ="START";

const char strGameOptions[] PROGMEM ="GAME OPTIONS";
const char strSong[] PROGMEM = "SONG:";
const char strBackToMenu[] PROGMEM = "BACK TO MENU";

const char strMenu[] PROGMEM = "MENU";
const char strPlay[] PROGMEM = "PLAY";
const char strUseGhostBlock[] PROGMEM="GHOST PIECE:";
const char strYes[] PROGMEM = "YES";
const char strNo[] PROGMEM = "NO ";

const char strContinue[] PROGMEM ="RESUME";
const char strRestart[] PROGMEM ="RESTART";
const char strDas[] PROGMEM ="DAS:";
const char strApr[] PROGMEM ="APR:";
const char strP1Pause[] PROGMEM ="P1 PAUSE";
const char strP2Pause[] PROGMEM ="P2 PAUSE";

//import compressed tunes (mconvert output, flash STREAM player)
#if !AI_TRAINER
#include "data/music/generated/music-compressed.inc"
#endif

//import tiles & maps
#if MEGATRIS_NET
#include "data/compact-graphics.inc"
#include "compact_maps.inc"
#else
#include "data/fonts.pic.inc"
#include "data/graphics.inc"
#endif

/*
 * Restore one tile from the compressed map_main without keeping a second
 * 40x28 background map in RAM/flash. The generated row table stores the RLE
 * decoder state at each row boundary, so arbitrary restores decode at most
 * 40 cells instead of scanning the map from its beginning.
 */
void RestoreTile(unsigned char x,unsigned char y){
#if MEGATRIS_NET
    if(x>=MAP_MAIN_WIDTH || y>=MAP_MAIN_HEIGHT) return;
    struct CompactRowReader r={(const unsigned char*)pgm_read_word(map_main+1+y),0,0,0};
    unsigned int tile=0;
    for(unsigned char col=0;col<=x;col++) tile=CompactNext(&r);
    SetTile(x,y,tile);
#else
	const int *map;
	unsigned int offset,state,repeatVal,repeatLen;
	unsigned char cx;

	if(x>=MAP_MAIN_RESTORE_WIDTH || y>=MAP_MAIN_RESTORE_HEIGHT) return;

	offset=pgm_read_word(&map_main_restore_rows[(unsigned int)y*2]);
	state=pgm_read_word(&map_main_restore_rows[((unsigned int)y*2)+1]);
	repeatVal=state&0x01ff;
	repeatLen=state>>9;
	map=map_main+3+offset;

	for(cx=0;cx<=x;cx++){
		if(repeatLen){
			repeatLen--;
		}else{
			repeatVal=pgm_read_word(map++);
			if(repeatVal>MAP_MAIN_RESTORE_MAX){
				repeatLen=repeatVal-MAP_MAIN_RESTORE_MAX;
				repeatVal=pgm_read_word(map++);
			}
		}
	}

	SetTile(x,y,repeatVal);
#endif
}

//import patches
#if !AI_TRAINER
#if MEGATRIS_COMPACT_AUDIO
#include "data/offline-patches.inc"
#else
#include "data/patches.inc"
#endif
#endif

/*
* Global config
*/
int randomSeed=0;
int f=0; 					//active field
bool vsMode=false; 			//two player mode
#if MEGATRIS_NET
bool cpuMode=false;
static const bool demoMode=false;
#else
bool cpuMode=false;			//player 2 is the bounded-work CPU opponent
bool demoMode=false;			//30-second attract mode: CPU vs CPU, silent
#endif
unsigned char cpuSkill=CPU_SKILL_DEFAULT; //1-9; requested AI work units, always hard-capped to one video frame
char cpuMatchResult=0;		//+1 player win, -1 player loss, 0 no completed CPU match yet
u16 cpuFrameToken=0;		//VSync counter captured at the start of the current gameplay tick
bool restart=false;			//user choose to restart level
bool goMenu=false;			//user choose to go back to menu
unsigned char P1Level=20;	//Player 1 level
unsigned char P2Level=20;	//Player 2 level
unsigned char songNo=0;		//default song
unsigned char maxSongNo=1;	//highest selectable gameplay song index



/* Surface receptiveness probe used by both the live AI and the trainer.
 * A "clean fit" means the piece's bottom contour can land on the skyline
 * without bridging a cavity.  This deliberately measures the usefulness of
 * the surface rather than doing another full move search; actual AI placements
 * are still separately reachability-checked before entering the beam. */
#define CPU_FIT_NO_CLEAN 31U

static unsigned char cpuPieceLandingHeight(unsigned char block,unsigned char rotation,char y){
	const struct cpuShapeStruct *shape=&cpuShapes[block][rotation&3U];
	unsigned char localY,cells=0;
	unsigned int sum=0;
	for(localY=0;localY<4;localY++){
		unsigned char mask=pgm_read_byte(&shape->rowMask[localY]);
		unsigned char count=pgm_read_byte(&cpuPop4[mask&0x0fU]);
		if(count){
			int cellHeight=FIELD_HEIGHT-((int)y+(int)localY);
			if(cellHeight<0) cellHeight=0;
			sum+=(unsigned int)count*(unsigned int)cellHeight;
			cells=(unsigned char)(cells+count);
		}
	}
	return cells?(unsigned char)((sum+(cells>>1))/cells):0;
}

static unsigned char cpuBestCleanFitCost(const unsigned char *heights,unsigned char block,
	bool enforceDeadline,bool *aborted)
{
	unsigned char rotation,rotations,col,baseMax=0,best=CPU_FIT_NO_CLEAN;
	char x,localX;
	if(aborted) *aborted=false;
	if(block>=7) return CPU_FIT_NO_CLEAN;
	for(col=0;col<FIELD_WIDTH;col++) if(heights[col]>baseMax) baseMax=heights[col];
	rotations=cpuRotationCount(block);
	for(rotation=0;rotation<rotations;rotation++){
		const struct cpuShapeStruct *shape=&cpuShapes[block][rotation];
		char minX=(char)pgm_read_byte(&shape->minX);
		char maxX=(char)pgm_read_byte(&shape->maxX);
		if(enforceDeadline && cpuFrameExpired()){ if(aborted) *aborted=true; return best; }
		for(x=CPU_X_MIN;x<=CPU_X_MAX;x++){
			bool used=false,ok=true;
			char targetY=127;
			unsigned char landing,pieceMax=0,cost;
			if(x+minX<0 || x+maxX>=FIELD_WIDTH) continue;
			for(localX=minX;localX<=maxX;localX++){
				char bottom=(char)pgm_read_byte(&shape->bottom[(unsigned char)localX]);
				if(bottom>=0){
					char fieldX=x+localX;
					char py=(char)((FIELD_HEIGHT-(char)heights[(unsigned char)fieldX])-bottom-1);
					used=true;
					if(targetY==127) targetY=py;
					else if(targetY!=py){ ok=false; break; }
				}
			}
			if(!ok || !used || targetY<-3) continue;
			landing=cpuPieceLandingHeight(block,rotation,targetY);
			{
				unsigned char localY;
				for(localY=0;localY<4;localY++){
					unsigned char mask=pgm_read_byte(&shape->rowMask[localY]);
					if(mask){
						int h=FIELD_HEIGHT-((int)targetY+(int)localY);
						if(h>(int)pieceMax) pieceMax=(unsigned char)h;
					}
				}
			}
			cost=landing;
			if(pieceMax>baseMax){
				unsigned int raised=(unsigned int)(pieceMax-baseMax)*2U;
				unsigned int total=(unsigned int)cost+raised;
				cost=(total>CPU_FIT_NO_CLEAN)?CPU_FIT_NO_CLEAN:(unsigned char)total;
			}
			if(cost<best) best=cost;
		}
	}
	return best;
}

static unsigned char cpuKnownFitCost(const unsigned char *heights,unsigned char nextPiece,
	unsigned char tailPiece,char holdPiece,bool enforceDeadline,bool *aborted)
{
	unsigned char immediate=CPU_FIT_NO_CLEAN,tail=0,cost;
	bool localAbort=false;
	if(aborted) *aborted=false;
	if(nextPiece<7) immediate=cpuBestCleanFitCost(heights,nextPiece,enforceDeadline,&localAbort);
	if(localAbort){ if(aborted) *aborted=true; return CPU_FIT_NO_CLEAN; }
	if(holdPiece>=0 && holdPiece<7){
		unsigned char hold=cpuBestCleanFitCost(heights,(unsigned char)holdPiece,enforceDeadline,&localAbort);
		if(localAbort){ if(aborted) *aborted=true; return CPU_FIT_NO_CLEAN; }
		if(hold<immediate) immediate=hold;
	}
	if(tailPiece<7){
		tail=cpuBestCleanFitCost(heights,tailPiece,enforceDeadline,&localAbort);
		if(localAbort){ if(aborted) *aborted=true; return CPU_FIT_NO_CLEAN; }
	}
	cost=(unsigned char)(immediate+(tail>>1));
	return (cost>47U)?47U:cost;
}


#include "ai_trainer.inc"

/*
* The game's entry point and main menu screen
*/
int main(){
#if MEGATRIS_NET
	NetworkMain();
	return 0;
#elif AI_TRAINER
	TrainerMain();
	return 0;
#else
	int rnd=0;
	unsigned char option=0;
	unsigned int c,c2;
	unsigned int idleFrames=0;


	InitMusicPlayer(patches);
	
	fields[0].useGhostBlock=true;
	fields[1].useGhostBlock=true;
	fields[0].dasDelay=DAS_DEFAULT;
	fields[1].dasDelay=DAS_DEFAULT;
	fields[0].aprDelay=APR_DEFAULT;
	fields[1].aprDelay=APR_DEFAULT;

	SetFontTable(fonts);
	SetTileTable((const char *)tetrisTiles);


	DrawMainMenu();
	SetTile(14,15+option,CURSOR_TILE); //draw cursor


	while(1){
		WaitVsync(1);
		rnd+=13;
		c=ReadJoypad(0);
		c2=ReadJoypad(1);

		/* Any controller activity postpones attract mode. */
		if((c|c2)!=0){
			idleFrames=0;
		}else{
			idleFrames++;
			if(idleFrames>=DEMO_IDLE_FRAMES){
				srand(rnd);
				RunDemo();
				idleFrames=0;
				DrawMainMenu();
				SetTile(14,15+option,CURSOR_TILE);
				continue;
			}
		}
		
		if(c&BTN_START || c&BTN_A){
			while(ReadJoypad(0)!=0); //wait for key release
			srand(rnd);			
			
			if(option==0){
				vsMode=false;
				cpuMode=false;
				game();
			}else if(option==1){
				vsMode=true;
				cpuMode=false;
				game();
			}else if(option==2){
				vsMode=true;
				cpuMode=true;
				game();
			}else if(option==3){
				OptionsMenu();
			}else{
				/* UZENET placeholder: intentionally no action yet. */
			}

			DrawMainMenu();
			SetTile(14,15+option,CURSOR_TILE); //draw cursor
			
			
		}
		
		if(c&BTN_LEFT){
			if(option==2 && cpuSkill>CPU_SKILL_MIN){
				cpuSkill--;
				DrawCpuMenuEntry();
				PlayFx(1,0x90,true);
			}
			while(ReadJoypad(0)!=0); //wait for key release	
		}
		if(c&BTN_RIGHT){
			if(option==2 && cpuSkill<CPU_SKILL_MAX){
				cpuSkill++;
				DrawCpuMenuEntry();
				PlayFx(1,0x90,true);
			}
			while(ReadJoypad(0)!=0); //wait for key release	
		}

		if(c&BTN_UP || c&BTN_DOWN || c&BTN_SELECT){
			SetTile(14,15+option,0); //erase old cursor
			PlayFx(1,0x90,true);

			if(c&BTN_UP){
				if(option==0){
					option=4;
				}else{
					option--;
				}

			}else if(c&BTN_DOWN || c&BTN_SELECT){
				if(option==4){
					option=0;
				}else{
					option++;
				}
			}
			
			SetTile(14,15+option,CURSOR_TILE); //draw new cursor
			while(ReadJoypad(0)!=0); //wait for key release
		}

		
	}


#endif
}

void StartSongNo(unsigned char songNo){
#if AI_TRAINER
	(void)songNo;
	return;
#else
	if(demoMode) return;

	switch(songNo){
		case 0:
			StartSong(song_testrisnt);
			break;				
		case 1:
			StartSong(song_korobeiniki);
			break;				
			
	}
#endif
}

void OptionsMenu(){
	unsigned char c,option=0;
	bool playing=false;

	ClearVram();
	
	Print(14,8,strGameOptions);
	
	Print(11,13,strSong);
	PrintHexByte(17,13,songNo);
	
	Print(11,14,strUseGhostBlock);
	if(fields[0].useGhostBlock==true){
		Print(11+13,14,strYes);
	}else{
		Print(11+13,14,strNo);
	}	
	
	Print(11,15,PSTR("P1 LEVEL:"));
	PrintByte(11+11,15,P1Level,true);
	Print(11,16,PSTR("P2 LEVEL:"));
	PrintByte(11+11,16,P2Level,true);

	Print(11,17,strBackToMenu);

	SetTile(10,13+option,CURSOR_TILE); //draw cursor

	while(1){
		c=ReadJoypad(0);
		
		if(c&(BTN_START|BTN_A|BTN_B)){
			
			while(ReadJoypad(0)!=0); //wait for key release
			
			if(option==0){
				if(playing==true){
					StopSong();
					playing=false;
				}else{
					StartSongNo(songNo);
					playing=true;
				}
			}else if(option==4){
				StopSong();
				return;
			}

			
		}
		
		if(c&BTN_LEFT){
			if(option==0 && songNo>0){
				songNo--;
				PrintHexByte(17,13,songNo);
				PlayFx(1,0x90,true);
			}else if(option==1){
				PlayFx(1,0x90,true);
				if(fields[0].useGhostBlock==true){
					Print(11+13,14,strNo);
					fields[0].useGhostBlock=false;
					fields[1].useGhostBlock=false;
				}else{
					Print(11+13,14,strYes);
					fields[0].useGhostBlock=true;
					fields[1].useGhostBlock=true;
				}				
			}else if(option==2 && P1Level>0){
				P1Level--;
				PrintByte(11+11,15,P1Level,true);
				PlayFx(1,0x90,true);
			}else if(option==3 && P2Level>0){
				P2Level--;
				PrintByte(11+11,16,P2Level,true);
				PlayFx(1,0x90,true);
			}

			while(ReadJoypad(0)!=0); //wait for key release	
		}
		if(c&BTN_RIGHT){
			if(option==0 && songNo<maxSongNo){
				songNo++;
				PrintHexByte(17,13,songNo);
				PlayFx(1,0x90,true);
			}else if(option==1){
				PlayFx(1,0x90,true);
				if(fields[0].useGhostBlock==true){
					Print(11+13,14,strNo);
					fields[0].useGhostBlock=false;
					fields[1].useGhostBlock=false;
				}else{
					Print(11+13,14,strYes);
					fields[0].useGhostBlock=true;
					fields[1].useGhostBlock=true;
				}				
			}else if(option==2 && P1Level<30){
				P1Level++;
				PrintByte(11+11,15,P1Level,true);
				PlayFx(1,0x90,true);
	
			}else if(option==3 && P2Level<30){
				P2Level++;
				PrintByte(11+11,16,P2Level,true);
				PlayFx(1,0x90,true);
			}

			while(ReadJoypad(0)!=0); //wait for key release	
		}

		if(c&BTN_UP || c&BTN_DOWN || c&BTN_SELECT){
			SetTile(10,13+option,0); //erase old cursor
			PlayFx(1,0x90,true);

			if(c&BTN_UP){
				if(option==0){
					option=4;
				}else{
					option--;
				}

			}else if(c&BTN_DOWN || c&BTN_SELECT){
				if(option==4){
					option=0;
				}else{
					option++;
				}
			}
			
			SetTile(10,13+option,CURSOR_TILE); //draw new cursor
			while(ReadJoypad(0)!=0); //wait for key release
		}

		
	}
}


void DrawMainMenu(){

	ClearVram();


	Print(15,15,strMenu1PGame);
	Print(15,16,strMenu2PGame);
	DrawCpuMenuEntry();
	Print(15,18,strMenuOptions);
	Print(15,19,strMenuUzenet);
	
	PrintChar(10,22,92);
	Print(12,22,strCopyright);
	Print(7,23,strLicence);
	Print(9,25,strWebsite);
	


	//draw tetris TITLE
	DrawMapRLE(3,3,map_title);



}

void DrawCpuMenuEntry(void){
	Print(15,17,strMenuVsCpuGame);
	PrintChar(22,17,(char)('0'+cpuSkill));
}

void PlayFx(unsigned char patch,unsigned char volume,bool retrigger){
#if AI_TRAINER
	(void)patch; (void)volume; (void)retrigger;
#else
	if(!demoMode) TriggerFx(patch,volume,retrigger);
#endif
}

#if !MEGATRIS_NET
void RunDemo(void){
	bool savedVsMode=vsMode;
	bool savedCpuMode=cpuMode;
	unsigned char savedP1Level=P1Level;
	unsigned char savedP2Level=P2Level;

	/* Attract CPU-vs-CPU uses a fixed, moderate gravity. Keeping it at level 10
	 * (rather than merely starting there) gives both multi-frame planners enough
	 * time to finish decisions even in long/high-stack demonstrations. */
	StopSong();
	demoMode=true;
	vsMode=true;
	cpuMode=true;
	P1Level=P2Level=CPU_VS_CPU_LEVEL;
	game();
	StopSong();
	demoMode=false;
	P1Level=savedP1Level;
	P2Level=savedP2Level;
	vsMode=savedVsMode;
	cpuMode=savedCpuMode;

	/* Consume the button that dismissed the demo before restoring the title. */
	while((ReadJoypad(0)|ReadJoypad(1))!=0) WaitVsync(1);
}

#endif

void cpuRecordMatchResult(void){
	/* Record and apply the first natural game-over result only.
	 * f==1 means the CPU topped out, so the human won. */
	if(demoMode || !cpuMode || cpuMatchResult!=0) return;

	if(f==1){
		cpuMatchResult=1;
		if(cpuSkill<CPU_SKILL_MAX) cpuSkill++;
	}else{
		cpuMatchResult=-1;
		if(cpuSkill>CPU_SKILL_MIN) cpuSkill--;
	}
}


void game(void){


	do{

		do{

			DrawMapRLE(0,0,map_main);//LoadMap();
			initFields();	

			SetTile(14,25,8);
			SetTile(15,25,20);
			PrintHexByte(16,25,0);

			SetTile(22,25,8);
			SetTile(23,25,20);
			PrintHexByte(24,25,0);

			StartSongNo(songNo);

			fields[0].currentState=0;
		 	fields[1].currentState=0;
			cpuBeamOwner=-1;
			f=0; cpuResetSearch();
			f=1; cpuResetSearch();
			f=0;
			cpuMatchResult=0;
			restart=false;
			goMenu=false;

			u16 gameplayFrame=GetVsyncCounter();
			while(fields[0].gameOver==false && fields[1].gameOver==false){
				/*
				 * Normally wait for the next 60 Hz field. If AI (or other work)
				 * used the rest of the previous field and VSync already happened,
				 * do not wait a second time: service controls immediately.
				 */
				if(GetVsyncCounter()==gameplayFrame) WaitVsync(1);
				gameplayFrame=GetVsyncCounter();
				cpuFrameToken=gameplayFrame;

				/* Any controller input immediately dismisses attract mode. */
				if(demoMode && ((ReadJoypad(0)|ReadJoypad(1))!=0)){
					StopSong();
					return;
				}

				if(demoMode && vsMode && (gameplayFrame&1U)){
					/* Both sides are AI in attract mode. Alternate first service so one
					 * CPU cannot monopolize every frame's spare-time budget. */
					f=1;
					runStateMachine();
					processAnimations(1);
					f=0;
					runStateMachine();
					processAnimations(0);
				}else{
					f=0;
					runStateMachine();
					processAnimations(0);

					if(vsMode){
						f=1;
						runStateMachine();
						processAnimations(1);
					}
				}

			}

		}while(restart);

		if(demoMode){
			StopSong();
			return;
		}

	}while(!goMenu && doGameContinue());



}


bool doGameContinue(void){
	unsigned char option=0,cx=fields[0].left+2,cy=15;
	unsigned int c;


	restoreFields();
	//restore(fields[0].left,fields[0].top+2,FIELD_WIDTH,FIELD_HEIGHT-2);
	//restore(fields[1].left,fields[1].top+2,FIELD_WIDTH,FIELD_HEIGHT-2);

	Print(cx+1,cy,strPlay);
	Print(cx+1,cy+1,strMenu);
	SetTile(cx,cy+option,CURSOR_TILE); //draw new cursor

	while(1){
		c=ReadJoypad(0);
	
		if(c&(BTN_START|BTN_A|BTN_B)){
		
			while(ReadJoypad(0)!=0); //wait for key release
		
			if(option==0){
				return true;
			}else{
				return false;
			}		
		}
	

		if(c&BTN_UP || c&BTN_DOWN || c&BTN_SELECT){
			SetTile(cx,cy+option,0); //OptionsMenu background is blank
			PlayFx(1,0x90,true);

			if(c&BTN_UP){
				if(option==0){
					option=1;
				}else{
					option--;
				}

			}else if(c&BTN_DOWN || c&BTN_SELECT){
				if(option==1){
					option=0;
				}else{
					option++;
				}
			}
		
			SetTile(cx,cy+option,CURSOR_TILE); //draw new cursor
			while(ReadJoypad(0)!=0); //wait for key release
		}

	
	}


}

void startAnimation(unsigned char type){
	if(type==ANIM_T_SPIN){
		fields[f].tSpinAnimFrame=90;
	}
	if(type==ANIM_BACK_TO_BACK){
		fields[f].backToBackAnimFrame=90;
	}
	if(type==ANIM_TETRIS){
		
		fields[f].tetrisAnimFrame=90;
	}
}

//animate non-locking stuff
void processAnimations(unsigned char field){
	unsigned char dx,frame;
	unsigned char oldf=(unsigned char)f;

	/* The Uzenet graphics reserve a 6x3 panel over HOLD for B2B and a
	 * separate 6x3 panel over the garbage/status row for Tetris/T-spin.
	 * This keeps all three NEXT previews visible throughout the animation. */
	dx=(field==0)?GARBAGE_X_P1:GARBAGE_X_P2;

	if(fields[field].backToBackAnimFrame>0){
		frame=fields[field].backToBackAnimFrame;
		switch(frame){
			case 3:
			case 80: DrawMapRLE(dx,HOLD_Y,map_anim_backtoback1); break;
			case 6:
			case 77: DrawMapRLE(dx,HOLD_Y,map_anim_backtoback2); break;
			case 9:
			case 74: DrawMapRLE(dx,HOLD_Y,map_anim_backtoback3); break;
			case 1:
				restore(dx,HOLD_Y,6,3);
				if(fields[field].holdBlock!=NO_BLOCK){
					f=field;
					drawTetramino((field==0)?HOLD_X_P1:HOLD_X_P2,HOLD_Y,
						fields[field].holdBlock,0,0,false,false);
					f=oldf;
				}
				break;
		}
		fields[field].backToBackAnimFrame--;
	}

	if(fields[field].tSpinAnimFrame>0){
		frame=fields[field].tSpinAnimFrame;
		if(frame==78){
			if(fields[field].lastClearCount==1) DrawMapRLE(dx,GARBAGE_Y,map_anim_single);
			else if(fields[field].lastClearCount==2) DrawMapRLE(dx,GARBAGE_Y,map_anim_double);
			else DrawMapRLE(dx,GARBAGE_Y,map_anim_triple);
		}else if(frame==1){
			restore(dx,GARBAGE_Y,6,3);
			PrintHexByte((field==0)?16:24,25,fields[field].garbageQueue);
		}
		fields[field].tSpinAnimFrame--;
	}

	if(fields[field].tetrisAnimFrame>0){
		frame=fields[field].tetrisAnimFrame;
		if(frame==1){
			restore(dx,GARBAGE_Y,6,3);
			PrintHexByte((field==0)?16:24,25,fields[field].garbageQueue);
		}else if(frame>10 && frame<83){
			/* Original Uzenet four-phase text animation, paced at 60 Hz. */
			switch((frame&15)>>2){
				case 0: DrawMapRLE(dx,GARBAGE_Y,map_anim_tetris1); break;
				case 1: DrawMapRLE(dx,GARBAGE_Y,map_anim_tetris2); break;
				case 2: DrawMapRLE(dx,GARBAGE_Y,map_anim_tetris3); break;
				default: DrawMapRLE(dx,GARBAGE_Y,map_anim_tetris2); break;
			}
		}
		fields[field].tetrisAnimFrame--;
	}
}

void runStateMachine(){
	unsigned char next,op;

	next=fields[f].currentState;
	
	switch(next){
		case 0:
			if(processGravity()==true){
				PlayFx(4,0x90,true);
				fields[f].subState=0;
				next=1;
				break;				
			}
			
			if(demoMode || (cpuMode && f==1)){
				op=processCpuControls();
			}else{
				op=processControls();
			}
			if(op==1){
				next=7;
			}
			break;

		case 1:
			if(lockBlock()==true){
				fields[f].subState=0;
				next=3;
			}
			break;
		case 3:
			if(animFields()==true){
				fields[f].subState=0;
				next=4;
			}
			break;			
		case 4:
			if(updateFields()==true){
				fields[f].subState=0;
				next=5;
			}
			break;	
		case 5:
			if(processGarbage()==true){
				fields[f].subState=0;
				next=6;			
			}
			break;	
		case 6:
#if AI_TRAINER
			TrainerRecordSettledBoard();
#endif
			issueNewBlock(NEW_BLOCK);
			updateGhostPiece(false);
			next=0;
			break;			
		case 7:
			hardDrop();
			PlayFx(4,0x90,true);
			fields[f].subState=0;
			next=1;
	}
	
	fields[f].currentState=next;
}



void initFields(void){
	int x,y;

	//set common config to both fields
	for(x=0;x<2;x++){
		
		if(x==0){
			fields[x].level=P1Level;
			fields[x].gravity=30-P1Level;
		}else{
			fields[x].level=P2Level;
			fields[x].gravity=30-P2Level;		
		}
		// In the 30 Hz build gravity 0 and 1 both moved once per tick.
		// At 60 Hz both therefore become two ticks; larger delays simply double.
		if(fields[x].gravity<2){
			fields[x].gravity=2;
		}else{
			fields[x].gravity*=2;
		}
		fields[x].currGravity=0;
		fields[x].currLockDelay=0;
		fields[x].lockResetCount=0;
		fields[x].locking=false;
		fields[x].bottom=25;
		fields[x].top=4;
		fields[x].gameOver=false;
		fields[x].lastButtons=0;
		fields[x].autoRepeatDelay=0;
		fields[x].interRepeatDelay=0;
		fields[x].softDropDelay=0;
		fields[x].kickUp=false;		
		fields[x].lines=0;
		fields[x].nextLevel=10;
		fields[x].score=0;
		fields[x].height=1;
		fields[x].currBlockX=3;
		fields[x].currBlockY=0;
		fields[x].currBlockRotation=0;
		fields[x].holdBlock=NO_BLOCK;
		fields[x].nextBlock=0;
		fields[x].canHold=true;
		fields[x].ghostBlockY=UNDEFINED;
		fields[x].bagPos=0;
		fields[x].pieceRng=1;
		fields[x].nextBlockPosY=PREVIEW_Y;
		fields[x].holdBlockPosY=HOLD_Y;
		fields[x].garbageQueue=0;
		fields[x].lastHole=FIELD_WIDTH; // sentinel: no previous garbage hole yet
		fields[x].backToBack=0;
		fields[x].tSpin=false;
		fields[x].tSpinAnimFrame=0;
		fields[x].backToBackAnimFrame=0;
		fields[x].tetrisAnimFrame=0;

		//fields[x].lastClearedLines=0;
		//fields[x].animClearLinesPhase=INACTIVE;
	}

	//set field specifics
	fields[0].left=2;
	fields[0].right=13;
	fields[0].nextBlockPosX=PREVIEW_X_P1;
	fields[0].holdBlockPosX=HOLD_X_P1;

	fields[1].left=28;
	fields[1].right=39;
	fields[1].nextBlockPosX=PREVIEW_X_P2;
	fields[1].holdBlockPosX=HOLD_X_P2;

	for(y=0;y<FIELD_HEIGHT;y++){
		fields[0].rowBits[y]=0;
		fields[1].rowBits[y]=0;
#if !AI_TRAINER
		for(x=0;x<FIELD_WIDTH;x++){
			fields[0].surface[y][x]=0;
			fields[1].surface[y][x]=0;
		}
#endif
	}
	for(x=0;x<FIELD_WIDTH;x++){
		fields[0].topRow[x]=FIELD_HEIGHT;
		fields[1].topRow[x]=FIELD_HEIGHT;
	}

	

	/* One deterministic seed drives independent but identical VS queues. Each
	 * field owns its queue state, so consumption timing cannot perturb the other. */
	{
#if AI_TRAINER
		unsigned int pieceSeed=trainerPieceSeed;
#else
		unsigned int pieceSeed=(unsigned int)rand();
#if MEGATRIS_NET
		if(networkMode) {
			u32 seed=MT_NetworkSeed();
			pieceSeed=(u16)(seed^(seed>>16));
		}
#endif
#endif
		if(pieceSeed==0) pieceSeed=0xACE1U;
		initPieceQueue(0,pieceSeed);
		initPieceQueue(1,pieceSeed);
	}

	f=0;
	fields[0].currBlock=takeQueuedPiece(0);
	fields[0].nextBlock=PeekPiece(0,0);
	drawPreview(0);
	rebuildFieldTopRows(0);
	updateGhostPiece(false);

	if(vsMode){
		f=1;
		fields[1].currBlock=takeQueuedPiece(1);
		fields[1].nextBlock=PeekPiece(1,0);
		drawPreview(1);
		rebuildFieldTopRows(1);
		updateGhostPiece(false);
	}else{
		drawPreview(1);
	}
	f=0;

}

bool processGravity(void){


	//check lock delay
	if(fields[f].locking){
		fields[f].currLockDelay++;
		if(fields[f].currLockDelay>LOCK_DELAY){
			fields[f].locking=false;
			fields[f].currLockDelay=0;
			fields[f].currGravity=0;

			//lockBlock();
			//processGarbage();
			//issueNewBlock(NEW_BLOCK);
			return true;
		}
	}else{

		fields[f].currGravity++;
		if(fields[f].currGravity>=fields[f].gravity){
			fields[f].currGravity=0;
			//attemp to move block down
			if(moveBlock(fields[f].currBlockX,fields[f].currBlockY+1)){

			}else{
				fields[f].locking=true;
			}
		}
	}
	return false;
}

bool lockBlock(void){
#if AI_TRAINER
	/* Trainer skips the five visual lock-flash frames. */
	fields[f].subState=5;
#endif

	//if(fields[f].hardDroppped==true)fields[f].subState=8;



	switch(fields[f].subState){

		case 0 ... 1:
			drawTetramino(fields[f].currBlockX+fields[f].left,fields[f].currBlockY+fields[f].top,fields[f].currBlock,fields[f].currBlockRotation,10,false,true);
			break;
		case 2 ... 3:
			drawTetramino(fields[f].currBlockX+fields[f].left,fields[f].currBlockY+fields[f].top,fields[f].currBlock,fields[f].currBlockRotation,12+fields[f].currBlock,false,true);
			break;
		case 4:
			drawTetramino(fields[f].currBlockX+fields[f].left,fields[f].currBlockY+fields[f].top,fields[f].currBlock,fields[f].currBlockRotation,0,false,true);
			break;

		default:
			drawTetramino(fields[f].currBlockX+fields[f].left,fields[f].currBlockY+fields[f].top,fields[f].currBlock,fields[f].currBlockRotation,0,false,true);
			//draw block on surface
			char s=pgm_read_byte(&(tetraminos[fields[f].currBlock].size));

			char cy,cx,tile;
			for(cy=0;cy<s;cy++){
				for(cx=0;cx<s;cx++){
					tile=pgm_read_byte(&(tetraminos[fields[f].currBlock].blocks[fields[f].currBlockRotation][(cy*s)+cx]));
					if(tile!=0){
						unsigned char sy=(unsigned char)(fields[f].currBlockY+cy);
						unsigned char sx=(unsigned char)(fields[f].currBlockX+cx);
#if !AI_TRAINER
						fields[f].surface[sy][sx]=fields[f].currBlock+1;
#endif
						fields[f].rowBits[sy]|=(1U<<sx);
					}
				}
			}

			fields[f].currLockDelay=0;
			fields[f].locking=false;
			fields[f].hardDroppped=false;

			//detect potential t-spin
			if(fields[f].currBlock==T_TETRAMINO && fields[f].lastOpIsRotation==true){
				//check if at least 3 corners are occupied
				unsigned char occupied=0;

#if AI_TRAINER
				{
					unsigned char ty=(unsigned char)fields[f].currBlockY;
					unsigned char tx=(unsigned char)fields[f].currBlockX;
					if(fields[f].rowBits[ty]&(1U<<tx)) occupied++;
					if(fields[f].rowBits[ty]&(1U<<(unsigned char)(tx+2))) occupied++;
					if(fields[f].rowBits[(unsigned char)(ty+2)]&(1U<<tx)) occupied++;
					if(fields[f].rowBits[(unsigned char)(ty+2)]&(1U<<(unsigned char)(tx+2))) occupied++;
				}
#else
				if(fields[f].surface[(unsigned char)fields[f].currBlockY][(unsigned char)fields[f].currBlockX]!=0)occupied++;
				if(fields[f].surface[(unsigned char)fields[f].currBlockY][(unsigned char)fields[f].currBlockX+2]!=0)occupied++;
				if(fields[f].surface[(unsigned char)fields[f].currBlockY+2][(unsigned char)fields[f].currBlockX]!=0)occupied++;
				if(fields[f].surface[(unsigned char)fields[f].currBlockY+2][(unsigned char)fields[f].currBlockX+2]!=0)occupied++;
#endif
				if(occupied>=3){
					fields[f].tSpin=true;
				}else{
					fields[f].tSpin=false;
				}
			}


			return true;
	}

	fields[f].subState++;
	return false;
}





bool moveBlock(int x,int y){
	bool updateGhost=(fields[f].currBlockX!=x);
	bool horizontal=updateGhost;
	bool wasGrounded=(fields[f].ghostBlockY!=UNDEFINED && fields[f].currBlockY>=fields[f].ghostBlockY);
	bool cachedVertical=(x==fields[f].currBlockX && y>=fields[f].currBlockY && fields[f].ghostBlockY!=UNDEFINED);

	/* Straight downward motion cannot cross the cached landing row.  Gravity,
	 * soft drop and hard drop therefore avoid the full 4x4 fitCheck() hot path. */
	if(cachedVertical){
		if(y>fields[f].ghostBlockY) return false;
	}else if(!fitCheck(x,y,fields[f].currBlock,fields[f].currBlockRotation)){
		return false;
	}

	//erase previous block
	if(updateGhost) updateGhostPiece(true);
	drawTetramino(fields[f].currBlockX+fields[f].left,fields[f].currBlockY+fields[f].top,fields[f].currBlock,fields[f].currBlockRotation,0,true,true);	

	fields[f].currBlockX=x;
	fields[f].currBlockY=y;

	//draw new one
	if(updateGhost) updateGhostPiece(false);
	drawTetramino(fields[f].currBlockX+fields[f].left,fields[f].currBlockY+fields[f].top,fields[f].currBlock,fields[f].currBlockRotation,0,false,true);

	if(horizontal) applyManipulationLockReset(wasGrounded);
	fields[f].lastOpIsRotation=false;

	return true;
}

unsigned int pieceRngNext(unsigned int *state){
	unsigned int x=*state;
	if(x==0) x=0xACE1U;
	x=(x>>1)^((0U-(x&1U))&0xB400U);
	*state=x;
	return x;
}

void shufflePieceBag(unsigned char *bag,unsigned int *state){
	char i;
	for(i=0;i<7;i++) bag[(unsigned char)i]=(unsigned char)i;
	/* Fixed-cost Fisher-Yates: six swaps, no duplicate-rejection loop. */
	for(i=6;i>0;i--){
		unsigned int r=pieceRngNext(state);
		unsigned char j=(unsigned char)(((unsigned long)r*(unsigned char)(i+1))>>16);
		unsigned char t=bag[(unsigned char)i];
		bag[(unsigned char)i]=bag[j];
		bag[j]=t;
	}
}

void initPieceQueue(unsigned char field,unsigned int seed){
	fields[field].pieceRng=seed?seed:0xACE1U;
	shufflePieceBag(fields[field].bag,&fields[field].pieceRng);
	shufflePieceBag(fields[field].nextBag,&fields[field].pieceRng);
	fields[field].bagPos=0;
}

unsigned char PeekPiece(unsigned char field,unsigned char offset){
	unsigned char pos=(unsigned char)(fields[field].bagPos+offset);
	if(pos<7) return fields[field].bag[pos];
	pos=(unsigned char)(pos-7);
	return fields[field].nextBag[pos];
}

unsigned char takeQueuedPiece(unsigned char field){
	unsigned char piece=fields[field].bag[fields[field].bagPos++];
	if(fields[field].bagPos>=7){
		unsigned char i;
		for(i=0;i<7;i++) fields[field].bag[i]=fields[field].nextBag[i];
		shufflePieceBag(fields[field].nextBag,&fields[field].pieceRng);
		fields[field].bagPos=0;
	}
	return piece;
}

void drawPreview(unsigned char field){
	unsigned char oldf=(unsigned char)f;
	unsigned char prex=(field==0)?PREVIEW_X_P1:PREVIEW_X_P2;
	if(field==1 && !vsMode) return;
	/* NEXT/HOLD/GARBAGE labels are part of the Uzenet background artwork.
	 * Clear only the 4x8 piece well so labels and neighboring preview lane stay intact. */
	fill(prex,PREVIEW_Y,4,8,BG_TILE);
	f=field;
	drawTetramino(prex,PREVIEW_Y,PeekPiece(field,0),0,0,false,false);
	drawTetramino(prex,PREVIEW_Y+3,PeekPiece(field,1),0,0,false,false);
	drawTetramino(prex,PREVIEW_Y+6,PeekPiece(field,2),0,0,false,false);
	f=oldf;
}

void issueNewBlock(int block){
	(void)block;
	if(fields[f].gameOver) return;
	fields[f].currBlock=takeQueuedPiece((unsigned char)f);
	fields[f].nextBlock=PeekPiece((unsigned char)f,0);
	fields[f].currBlockX=3;
	fields[f].currBlockY=0;
	fields[f].currBlockRotation=0;
	fields[f].ghostBlockY=UNDEFINED;
	fields[f].kickUp=false;
	fields[f].canHold=true;
	fields[f].lockResetCount=0;
	fields[f].currLockDelay=0;
	fields[f].locking=false;
	cpuResetSearch();
	drawPreview((unsigned char)f);
	rebuildFieldTopRows((unsigned char)f);
	if(!moveBlock(fields[f].currBlockX,fields[f].currBlockY)) doGameOver();
}

void rebuildFieldTopRows(unsigned char field){
	unsigned char x,y;
	for(x=0;x<FIELD_WIDTH;x++){
		unsigned int bit=(1U<<x);
		fields[field].topRow[x]=FIELD_HEIGHT;
		for(y=0;y<FIELD_HEIGHT;y++){
			if(fields[field].rowBits[y]&bit){
				fields[field].topRow[x]=y;
				break;
			}
		}
	}
}

/*
 * Return the final Y reached by straight gravity using only the board's cached
 * top contour and the tetramino bottom profile.  Because a falling piece can
 * never pass the first occupied cell in any column, buried holes are irrelevant
 * to the landing calculation.  This replaces repeated full fitCheck() scans.
 */
char fastDropYFromTops(const unsigned char *topRows,unsigned char block,unsigned char rotation,char pieceX,bool *valid){
	char localX;
	char y=FIELD_HEIGHT;
	const struct cpuShapeStruct *shape;
	char minX,maxX;

	*valid=false;
	if(block>=7) return UNDEFINED;
	shape=&cpuShapes[block][rotation&3];
	minX=(char)pgm_read_byte(&shape->minX);
	maxX=(char)pgm_read_byte(&shape->maxX);
	if(pieceX+minX<0 || pieceX+maxX>=FIELD_WIDTH) return UNDEFINED;

	for(localX=minX;localX<=maxX;localX++){
		char bottom=(char)pgm_read_byte(&shape->bottom[(unsigned char)localX]);
		if(bottom>=0){
			char fieldX=pieceX+localX;
			char candidate=(char)topRows[(unsigned char)fieldX]-bottom-1;
			if(candidate<y) y=candidate;
		}
	}
	if(y<0) return UNDEFINED;
	*valid=true;
	return y;
}

void updateGhostPiece(bool restore){
	bool valid;

	/* Restore uses the exact cached old landing instead of recomputing it after
	 * X/rotation has already changed. */
	if(restore){
		if(fields[f].useGhostBlock && fields[f].ghostBlockY!=UNDEFINED){
			drawTetramino(fields[f].currBlockX+fields[f].left,
				fields[f].ghostBlockY+fields[f].top,
				fields[f].currBlock,fields[f].currBlockRotation,GHOST_TILE,true,true);
		}
		fields[f].ghostBlockY=UNDEFINED;
		return;
	}

	fields[f].ghostBlockY=fastDropYFromTops(fields[f].topRow,fields[f].currBlock,
		fields[f].currBlockRotation,fields[f].currBlockX,&valid);
	if(!valid) return;

	/* Keep the landing cached even when the visual ghost is disabled: gravity,
	 * soft drop and hard drop can still use the fast collision result. */
	if(fields[f].useGhostBlock && fields[f].ghostBlockY>fields[f].currBlockY){
		drawTetramino(fields[f].currBlockX+fields[f].left,
			fields[f].ghostBlockY+fields[f].top,
			fields[f].currBlock,fields[f].currBlockRotation,GHOST_TILE,false,true);
	}
}

void hardDrop(void){
	bool valid;
	char y=fields[f].ghostBlockY;

	if(y==UNDEFINED){
		y=fastDropYFromTops(fields[f].topRow,fields[f].currBlock,
			fields[f].currBlockRotation,fields[f].currBlockX,&valid);
		if(!valid) return;
	}
	moveBlock(fields[f].currBlockX,y);

	fields[f].locking=false;
	fields[f].currLockDelay=0;
	fields[f].currGravity=0;
	fields[f].hardDroppped=true;
}


void hold(void){


	if(fields[f].canHold){
		//erase current block from field	
		updateGhostPiece(true);	
		drawTetramino(fields[f].currBlockX+fields[f].left,fields[f].currBlockY+fields[f].top,fields[f].currBlock,fields[f].currBlockRotation,0,true,true);

		if(fields[f].holdBlock==NO_BLOCK){

			fields[f].holdBlock=fields[f].currBlock;

			//update the hold block unless the B2B panel currently owns that area
			if(fields[f].backToBackAnimFrame==0)
				drawTetramino(fields[f].holdBlockPosX,fields[f].holdBlockPosY,fields[f].holdBlock,0,0,false,false);

			issueNewBlock(NEW_BLOCK);
			updateGhostPiece(false);	
		}else{
			//swap the hold block and current block.  B2B temporarily owns the HOLD panel.
			if(fields[f].backToBackAnimFrame==0){
				drawTetramino(fields[f].holdBlockPosX,fields[f].holdBlockPosY,fields[f].holdBlock,0,0,true,false);
				drawTetramino(fields[f].holdBlockPosX,fields[f].holdBlockPosY,fields[f].currBlock,0,0,false,false);
			}
		

			int temp=fields[f].currBlock;		
			fields[f].currBlock=fields[f].holdBlock;
			fields[f].holdBlock=temp;

			fields[f].currBlockX=3;
			fields[f].currBlockY=0;
			fields[f].currBlockRotation=0;
			fields[f].kickUp=false;

			fields[f].currLockDelay=0;
			fields[f].lockResetCount=0;
			fields[f].locking=false;

			//check if game over
			if(!fitCheck(fields[f].currBlockX,fields[f].currBlockY,fields[f].currBlock,fields[f].currBlockRotation))
				doGameOver();
			
			updateGhostPiece(false);						
		}
	
		fields[f].canHold=false;
	}
}

void restoreFields(){
	restore(fields[0].left,fields[0].top+2,FIELD_WIDTH,FIELD_HEIGHT-2);
	restore(fields[1].left,fields[1].top+2,FIELD_WIDTH,FIELD_HEIGHT-2);
}


void pause(){
	unsigned char option=0;
	unsigned char pauser=(unsigned char)f;
	unsigned char cx=fields[pauser].left+1;
	unsigned char cy=14;
	unsigned int c;

	StopSong();
	restoreFields();

	Print(cx+1,cy-1,(pauser==0)?strP1Pause:strP2Pause);
	Print(cx+1,cy,strContinue);
	PrintByte(cx+6,cy+1,fields[pauser].dasDelay,true);
	Print(cx+1,cy+1,strDas);
	PrintByte(cx+6,cy+2,fields[pauser].aprDelay,true);
	Print(cx+1,cy+2,strApr);
	Print(cx+1,cy+3,strRestart);
	Print(cx+1,cy+4,strMenu);

	while(ReadJoypad(pauser)&BTN_START);
	SetTile(cx,cy+option,CURSOR_TILE);

	while(1){
		/* PrintByte() is right-aligned and its leading zero reaches the label.
		 * Draw the values first, then redraw DAS:/APR: every paused frame so
		 * the labels always win that overlap. */
		PrintByte(cx+6,cy+1,fields[pauser].dasDelay,true);
		PrintByte(cx+6,cy+2,fields[pauser].aprDelay,true);
		Print(cx+1,cy+1,strDas);
		Print(cx+1,cy+2,strApr);

		c=ReadJoypad(pauser);

		if(c&BTN_LEFT){
			if(option==1 && fields[pauser].dasDelay>DAS_MIN){
				fields[pauser].dasDelay--;
				PlayFx(1,0x90,true);
			}else if(option==2 && fields[pauser].aprDelay>APR_MIN){
				fields[pauser].aprDelay--;
				PlayFx(1,0x90,true);
			}
			while(ReadJoypad(pauser)!=0);
		}

		if(c&BTN_RIGHT){
			if(option==1 && fields[pauser].dasDelay<DAS_MAX){
				fields[pauser].dasDelay++;
				PlayFx(1,0x90,true);
			}else if(option==2 && fields[pauser].aprDelay<APR_MAX){
				fields[pauser].aprDelay++;
				PlayFx(1,0x90,true);
			}
			while(ReadJoypad(pauser)!=0);
		}

		if(c&(BTN_START|BTN_A|BTN_B)){
			while(ReadJoypad(pauser)!=0);

			if(option==0){
				restoreFields();

				for(cy=2;cy<FIELD_HEIGHT;cy++){
					for(cx=0;cx<FIELD_WIDTH;cx++){
#if !AI_TRAINER
						if(fields[0].surface[cy][cx]!=0){
							SetTile(fields[0].left+cx,fields[0].top+cy,fields[0].surface[cy][cx]);
						}
						if(fields[1].surface[cy][cx]!=0){
							SetTile(fields[1].left+cx,fields[1].top+cy,fields[1].surface[cy][cx]);
						}
#endif
					}
				}

				f=1;
				updateGhostPiece(false);
				f=0;
				updateGhostPiece(false);
				f=pauser;

				/* Do not inherit held horizontal movement across the pause. */
				fields[pauser].autoRepeatDelay=0;
				fields[pauser].interRepeatDelay=0;
				fields[pauser].lastButtons=0;

				ResumeSong();
				return;
			}else if(option==3){
				fields[0].gameOver=true;
				restart=true;
				f=pauser;
				return;
			}else if(option==4){
				fields[0].gameOver=true;
				goMenu=true;
				f=pauser;
				return;
			}
		}

		if(c&BTN_UP || c&BTN_DOWN || c&BTN_SELECT){
			RestoreTile(cx,cy+option);
			PlayFx(1,0x90,true);

			if(c&BTN_UP){
				if(option==0) option=4;
				else option--;
			}else{
				if(option==4) option=0;
				else option++;
			}

			SetTile(cx,cy+option,CURSOR_TILE);
			while(ReadJoypad(pauser)!=0);
		}

		WaitVsync(1);
	}
}

// ---------------------------------------------------------------------------
// Hard-frame-bounded CPU opponent: two-ply beam search + humanized execution
// ---------------------------------------------------------------------------

#define CPU_PHASE_FIRST  0
#define CPU_PHASE_SECOND 1

struct cpuEvalStruct {
	bool valid;
	unsigned char clears;
	unsigned char holes;
	unsigned char aggregateHeight;
	unsigned char bumpiness;
	unsigned char heightRange;
	unsigned int cliffPenalty;
	unsigned int towerPenalty;
	unsigned char maxHeight;
	unsigned char landingHeight;
	unsigned char szFitCost;
	unsigned char knownFitCost;
	unsigned char maxWell;
	unsigned char deepWells;
	unsigned char wellCol;
	unsigned char b2bAfter;
	unsigned char pendingAfter;
	int structural;
	int tactical;
	int rank;
};

bool cpuFrameExpired(void){
#if AI_TRAINER
	/* Training evaluates decision quality, not whether a two-ply search happens
	 * to fit inside the live 60 Hz control deadline.  The normal game retains
	 * the VSync deadline below; the trainer is allowed to finish the complete
	 * search before gravity/controller execution resumes. */
	return false;
#else
	/* VSync itself, not an estimated work count, is the absolute deadline. */
	return GetVsyncCounter()!=cpuFrameToken;
#endif
}

unsigned char cpuRotationCount(unsigned char block){
	if(block==O_TETRAMINO) return 1;
	if(block==0 || block==I_TRETRAMINO || block==6) return 2;
	return 4;
}

static int cpuClampScore(long value){
	if(value>30000L) return 30000;
	if(value<-30000L) return -30000;
	return (int)value;
}

static unsigned char cpuFieldMaxHeight(void){
	unsigned char col,maxHeight=0;
	for(col=0;col<FIELD_WIDTH;col++){
		unsigned char h=(unsigned char)(FIELD_HEIGHT-fields[f].topRow[col]);
		if(h>maxHeight) maxHeight=h;
	}
	return maxHeight;
}

static unsigned char cpuChooseStrategy(void){
	unsigned char h=cpuFieldMaxHeight();
	if(h<=10) return CPU_STRATEGY_BUILD;
	if(h<=14) return CPU_STRATEGY_BALANCED;
	return CPU_STRATEGY_SURVIVE;
}

void cpuResetSearch(void){
	struct cpuAiStruct *ai=&cpuAi[(unsigned char)f];
	if(cpuBeamOwner==(signed char)f) cpuBeamOwner=-1;
	ai->searching=false;
	ai->planReady=false;
	ai->piece=0xff;
	ai->searchPiece=0xff;
	ai->searchUseHold=false;
	ai->rotation=0;
	ai->x=CPU_X_MIN;
	ai->bestScore=-32767;
	ai->bestX=3;
	ai->bestRotation=0;
	ai->bestUseHold=false;
	ai->phase=CPU_PHASE_FIRST;
	ai->beamCount=0;
	ai->beamIndex=0;
	ai->secondRotation=0;
	ai->secondX=CPU_X_MIN;
	ai->secondPrepared=false;
	ai->strategyMode=CPU_STRATEGY_BUILD;
	ai->actionCooldown=0;
	ai->firstHasTetris=false;
}

static inline __attribute__((always_inline)) void cpuCopyRowsFast(unsigned int *dst,const unsigned int *src){
	/* Fixed 22-row copy: spend flash to remove loop/index overhead from the
	 * hottest AI path. */
	dst[0]=src[0];   dst[1]=src[1];   dst[2]=src[2];   dst[3]=src[3];
	dst[4]=src[4];   dst[5]=src[5];   dst[6]=src[6];   dst[7]=src[7];
	dst[8]=src[8];   dst[9]=src[9];   dst[10]=src[10]; dst[11]=src[11];
	dst[12]=src[12]; dst[13]=src[13]; dst[14]=src[14]; dst[15]=src[15];
	dst[16]=src[16]; dst[17]=src[17]; dst[18]=src[18]; dst[19]=src[19];
	dst[20]=src[20]; dst[21]=src[21];
}

/* Pack four 10-bit rows into five bytes.  Five groups cover rows 0..19,
 * followed by a final 20-bit pair.  This is fixed-cost and much cheaper than
 * bit-at-a-time packing. */
static void cpuPackRows(unsigned char *dst,const unsigned int *src){
	unsigned char g;
	for(g=0;g<5;g++){
		unsigned char r=(unsigned char)(g*4);
		unsigned int a=src[r]&0x03ffU;
		unsigned int b=src[(unsigned char)(r+1)]&0x03ffU;
		unsigned int c=src[(unsigned char)(r+2)]&0x03ffU;
		unsigned int d=src[(unsigned char)(r+3)]&0x03ffU;
		unsigned char o=(unsigned char)(g*5);
		dst[o]=(unsigned char)a;
		dst[(unsigned char)(o+1)]=(unsigned char)((a>>8)|((b&0x003fU)<<2));
		dst[(unsigned char)(o+2)]=(unsigned char)((b>>6)|((c&0x000fU)<<4));
		dst[(unsigned char)(o+3)]=(unsigned char)((c>>4)|((d&0x0003U)<<6));
		dst[(unsigned char)(o+4)]=(unsigned char)(d>>2);
	}
	{
		unsigned int a=src[20]&0x03ffU;
		unsigned int b=src[21]&0x03ffU;
		dst[25]=(unsigned char)a;
		dst[26]=(unsigned char)((a>>8)|((b&0x003fU)<<2));
		dst[27]=(unsigned char)(b>>6);
	}
}

static void cpuUnpackRows(unsigned int *dst,const unsigned char *src){
	unsigned char g;
	for(g=0;g<5;g++){
		unsigned char r=(unsigned char)(g*4);
		unsigned char o=(unsigned char)(g*5);
		unsigned char b0=src[o];
		unsigned char b1=src[(unsigned char)(o+1)];
		unsigned char b2=src[(unsigned char)(o+2)];
		unsigned char b3=src[(unsigned char)(o+3)];
		unsigned char b4=src[(unsigned char)(o+4)];
		dst[r]=(unsigned int)b0|((unsigned int)(b1&0x03U)<<8);
		dst[(unsigned char)(r+1)]=(unsigned int)(b1>>2)|((unsigned int)(b2&0x0fU)<<6);
		dst[(unsigned char)(r+2)]=(unsigned int)(b2>>4)|((unsigned int)(b3&0x3fU)<<4);
		dst[(unsigned char)(r+3)]=(unsigned int)(b3>>6)|((unsigned int)b4<<2);
	}
	dst[20]=(unsigned int)src[25]|((unsigned int)(src[26]&0x03U)<<8);
	dst[21]=(unsigned int)(src[26]>>2)|((unsigned int)(src[27]&0x0fU)<<6);
}

static inline __attribute__((always_inline)) unsigned char cpuPopcount10(unsigned int v){
	v&=((1U<<FIELD_WIDTH)-1U);
	return pgm_read_byte(&cpuPop4[v&0x0f])+
		pgm_read_byte(&cpuPop4[(v>>4)&0x0f])+
		pgm_read_byte(&cpuPop4[(v>>8)&0x03]);
}

static inline __attribute__((always_inline)) unsigned int cpuShiftRowMask(unsigned char localMask,char pieceX){
	if(pieceX>=0) return ((unsigned int)localMask)<<(unsigned char)pieceX;
	return ((unsigned int)localMask)>>(unsigned char)(-pieceX);
}

static inline __attribute__((always_inline)) void cpuOverlayPieceFast(unsigned int *rows,unsigned char block,unsigned char rotation,char pieceX,char pieceY){
	unsigned char localY;
	const struct cpuShapeStruct *shape=&cpuShapes[block][rotation&3];
	for(localY=0;localY<4;localY++){
		unsigned char localMask=pgm_read_byte(&shape->rowMask[localY]);
		if(localMask){
			unsigned char fieldY=(unsigned char)(pieceY+(char)localY);
			rows[fieldY]|=cpuShiftRowMask(localMask,pieceX);
		}
	}
}

unsigned char cpuClearRows(unsigned int *rows){
	char src,dst;
	unsigned char clears=0;
	const unsigned int full=(1U<<FIELD_WIDTH)-1U;

	dst=FIELD_HEIGHT-1;
	for(src=FIELD_HEIGHT-1;src>=0;src--){
		if(rows[(unsigned char)src]==full){
			clears++;
		}else{
			rows[(unsigned char)dst]=rows[(unsigned char)src];
			dst--;
		}
	}
	while(dst>=0){
		rows[(unsigned char)dst]=0;
		dst--;
	}
	return clears;
}

#define CPU_ROUTE_ROTATE_FIRST 0x01U
#define CPU_ROUTE_MOVE_FIRST   0x02U

/* Collision test against an arbitrary projected board.  This deliberately
 * mirrors fitCheck(), but has no dependency on the live field selected by f. */
static bool cpuFitRows(const unsigned int *rows,char x,char y,unsigned char block,unsigned char rotation){
	unsigned char localY;
	const struct cpuShapeStruct *shape;
	char minX,maxX;

	if(block>=7) return false;
	shape=&cpuShapes[block][rotation&3];
	minX=(char)pgm_read_byte(&shape->minX);
	maxX=(char)pgm_read_byte(&shape->maxX);
	if(x+minX<0 || x+maxX>=FIELD_WIDTH) return false;
	for(localY=0;localY<4;localY++){
		unsigned char localMask=pgm_read_byte(&shape->rowMask[localY]);
		char fieldY=y+(char)localY;
		if(!localMask) continue;
		if(fieldY>=FIELD_HEIGHT) return false;
		if(fieldY>=0 && (rows[(unsigned char)fieldY]&cpuShiftRowMask(localMask,x))) return false;
	}
	return true;
}

/* Simulate the exact clockwise rotation/kick behavior used by rotateBlock(),
 * but against projected rows and without touching VRAM/live field state. */
static bool cpuRotateRows(const unsigned int *rows,unsigned char block,char *x,char *y,
	unsigned char *rotation,bool *kickUp,unsigned char newRotation)
{
	char nx=*x,ny=*y;
	bool rotateRight=false;

	if(block==O_TETRAMINO){ *rotation=newRotation; return true; }
	if(*rotation==3 && newRotation==0) rotateRight=true;
	else if(*rotation==0 && newRotation==3) rotateRight=false;
	else if(newRotation>*rotation) rotateRight=true;

	if(!cpuFitRows(rows,nx,ny,block,newRotation)){
		if(cpuFitRows(rows,(char)(nx+1),ny,block,newRotation)) nx++;
		else if(cpuFitRows(rows,(char)(nx-1),ny,block,newRotation)) nx--;
		else if(cpuFitRows(rows,nx,(char)(ny-1),block,*rotation) &&
			cpuFitRows(rows,nx,(char)(ny-1),block,newRotation)){
			ny--; *kickUp=true;
		}else if(rotateRight && cpuFitRows(rows,(char)(nx-1),(char)(ny+1),block,newRotation)){
			nx--; ny++;
		}else if(rotateRight && cpuFitRows(rows,(char)(nx-1),(char)(ny+2),block,newRotation)){
			nx--; ny+=2;
		}else if(!rotateRight && cpuFitRows(rows,(char)(nx+1),(char)(ny+1),block,newRotation)){
			nx++; ny++;
		}else if(!rotateRight && cpuFitRows(rows,(char)(nx+1),(char)(ny+2),block,newRotation)){
			nx++; ny+=2;
		}else if(cpuFitRows(rows,(char)(nx+2),ny,block,newRotation)) nx+=2;
		else if(cpuFitRows(rows,(char)(nx-2),ny,block,newRotation)) nx-=2;
		else return false;
	}

	if(*kickUp && cpuFitRows(rows,nx,(char)(ny+1),block,newRotation)) ny++;
	*x=nx; *y=ny; *rotation=newRotation;
	return true;
}

static bool cpuWalkRowsX(const unsigned int *rows,unsigned char block,char *x,char y,
	unsigned char rotation,char targetX,bool *aborted)
{
	while(*x!=targetX){
		char nx=(char)(*x+((*x<targetX)?1:-1));
		if(cpuFrameExpired()){ *aborted=true; return false; }
		if(!cpuFitRows(rows,nx,y,block,rotation)) return false;
		*x=nx;
	}
	return true;
}

static bool cpuRotateRowsTo(const unsigned int *rows,unsigned char block,char *x,char *y,
	unsigned char *rotation,bool *kickUp,unsigned char targetRotation,bool *aborted)
{
	while(*rotation!=targetRotation){
		unsigned char next=(unsigned char)((*rotation+1U)&3U);
		if(cpuFrameExpired()){ *aborted=true; return false; }
		if(!cpuRotateRows(rows,block,x,y,rotation,kickUp,next)) return false;
	}
	return true;
}

/* Conventional reachability only: no tucks/T-spin pathfinding.  A placement is
 * accepted when at least one human-executable route exists from the current
 * state: rotate-then-slide, or slide-then-rotate (with a final correction for
 * kick-induced X movement).  The final state must still be above the ordinary
 * straight-drop landing; this prevents kicks from smuggling in a tuck. */
static unsigned char cpuReachableRoutes(const unsigned int *rows,const unsigned char *tops,
	unsigned char block,char startX,char startY,unsigned char startRotation,bool startKickUp,
	char targetX,unsigned char targetRotation,bool *aborted)
{
	unsigned char route,mask=0;
	bool dropValid=false;
	char dropY;

	*aborted=false;
	if(!cpuFitRows(rows,startX,startY,block,startRotation)) return 0;
	dropY=fastDropYFromTops(tops,block,targetRotation,targetX,&dropValid);
	if(!dropValid) return 0;

	for(route=0;route<2;route++){
		char x=startX,y=startY;
		unsigned char rot=startRotation;
		bool kickUp=startKickUp,ok=true;
		if(cpuFrameExpired()){ *aborted=true; return 0; }
		if(route==0){
			ok=cpuRotateRowsTo(rows,block,&x,&y,&rot,&kickUp,targetRotation,aborted);
			if(ok && !*aborted) ok=cpuWalkRowsX(rows,block,&x,y,rot,targetX,aborted);
		}else{
			ok=cpuWalkRowsX(rows,block,&x,y,rot,targetX,aborted);
			if(ok && !*aborted) ok=cpuRotateRowsTo(rows,block,&x,&y,&rot,&kickUp,targetRotation,aborted);
			/* Wall kicks may move X; finish at the requested column conventionally. */
			if(ok && !*aborted) ok=cpuWalkRowsX(rows,block,&x,y,rot,targetX,aborted);
		}
		if(*aborted) return 0;
		if(ok && x==targetX && rot==targetRotation && y<=dropY)
			mask|=(route==0)?CPU_ROUTE_ROTATE_FIRST:CPU_ROUTE_MOVE_FIRST;
	}
	return mask;
}

/* One-pass bit-row scorer. */
static bool cpuScoreRowsFast(const unsigned int *rows,unsigned char *heights,
	unsigned char *holes,unsigned char *aggregateHeight,unsigned char *bumpiness,
	unsigned char *heightRange,unsigned int *cliffPenalty,unsigned int *towerPenalty,
	unsigned char *maxHeight,unsigned char *maxWell,unsigned char *deepWells,
	unsigned char *wellCol,bool *aborted)
{
	unsigned char row,col;
	unsigned int covered=0;
	const unsigned int full=(1U<<FIELD_WIDTH)-1U;

	*holes=0;
	for(col=0;col<FIELD_WIDTH;col++) heights[col]=0;

	for(row=0;row<FIELD_HEIGHT;row++){
		unsigned int bits=rows[row]&full;
		unsigned int newColumns=bits&~covered;
		if((row&3U)==0 && cpuFrameExpired()){ *aborted=true; return false; }

		*holes+=(unsigned char)cpuPopcount10(covered&(~bits)&full);
		if(newColumns&0x001) heights[0]=FIELD_HEIGHT-row;
		if(newColumns&0x002) heights[1]=FIELD_HEIGHT-row;
		if(newColumns&0x004) heights[2]=FIELD_HEIGHT-row;
		if(newColumns&0x008) heights[3]=FIELD_HEIGHT-row;
		if(newColumns&0x010) heights[4]=FIELD_HEIGHT-row;
		if(newColumns&0x020) heights[5]=FIELD_HEIGHT-row;
		if(newColumns&0x040) heights[6]=FIELD_HEIGHT-row;
		if(newColumns&0x080) heights[7]=FIELD_HEIGHT-row;
		if(newColumns&0x100) heights[8]=FIELD_HEIGHT-row;
		if(newColumns&0x200) heights[9]=FIELD_HEIGHT-row;
		covered|=bits;
	}

	*aggregateHeight=0;
	*bumpiness=0;
	*maxHeight=0;
	*maxWell=0;
	*deepWells=0;
	*wellCol=0xff;
	for(col=0;col<FIELD_WIDTH;col++){
		unsigned char h=heights[col];
		unsigned char left=(col==0)?FIELD_HEIGHT:heights[col-1];
		unsigned char right=(col==(FIELD_WIDTH-1))?FIELD_HEIGHT:heights[col+1];
		unsigned char side=(left<right)?left:right;
		*aggregateHeight+=h;
		if(h>*maxHeight) *maxHeight=h;
		if(side>h){
			unsigned char depth=side-h;
			if(depth>*maxWell){ *maxWell=depth; *wellCol=col; }
			if(depth>=3) (*deepWells)++;
		}
		if(col){
			char d=(char)h-(char)heights[col-1];
			if(d<0) d=-d;
			*bumpiness+=(unsigned char)d;
		}
	}

	/* Bumpiness is only total adjacent variation, so a gentle staircase and one
	 * enormous cliff can have the same value. Measure the dangerous shapes
	 * separately. A single clean EDGE well is excluded: the intended Tetris
	 * column must not look like a pathological height gradient. */
	{
		bool excludeWell=(*holes==0 && *wellCol!=0xff && *deepWells<=1 &&
			(*wellCol==0 || *wellCol==(FIELD_WIDTH-1)) && *maxWell>0);
		unsigned char minH=FIELD_HEIGHT,maxH2=0,have=0;
		*cliffPenalty=0;
		*towerPenalty=0;
		for(col=0;col<FIELD_WIDTH;col++){
			unsigned char h=heights[col];
			if(excludeWell && col==*wellCol) continue;
			if(!have || h<minH) minH=h;
			if(!have || h>maxH2) maxH2=h;
			have=1;
			if(col && !(excludeWell && (col==*wellCol || (unsigned char)(col-1)==*wellCol))){
				char d=(char)h-(char)heights[(unsigned char)(col-1)];
				unsigned char excess;
				if(d<0) d=-d;
				if(d>2){
					excess=(unsigned char)(d-2);
					*cliffPenalty+=(unsigned int)excess*(unsigned int)excess;
				}
			}
		}
		*heightRange=have?(unsigned char)(maxH2-minH):0;

		for(col=0;col<FIELD_WIDTH;col++){
			unsigned char h=heights[col],ref=0;
			bool haveNeighbor=false;
			if(excludeWell && col==*wellCol) continue;
			if(col>0 && !(excludeWell && (unsigned char)(col-1)==*wellCol)){
				ref=heights[(unsigned char)(col-1)];
				haveNeighbor=true;
			}
			if(col<(FIELD_WIDTH-1) && !(excludeWell && (unsigned char)(col+1)==*wellCol)){
				unsigned char rh=heights[(unsigned char)(col+1)];
				if(!haveNeighbor || rh>ref) ref=rh;
				haveNeighbor=true;
			}
			if(haveNeighbor && h>(unsigned char)(ref+2)){
				unsigned char excess=(unsigned char)(h-ref-2);
				*towerPenalty+=(unsigned int)excess*(unsigned int)excess;
			}
		}
	}
	return true;
}

static bool cpuRowsToTops(const unsigned int *rows,unsigned char *tops,bool *aborted){
	unsigned char col,row;
	for(col=0;col<FIELD_WIDTH;col++){
		unsigned int bit=(1U<<col);
		tops[col]=FIELD_HEIGHT;
		if((col&1U)==0 && cpuFrameExpired()){ *aborted=true; return false; }
		for(row=0;row<FIELD_HEIGHT;row++){
			if(rows[row]&bit){ tops[col]=row; break; }
		}
	}
	return true;
}

/* Fast contour-only future viability test.  This is deliberately not a T-spin
 * reachability search: AI16 focuses on conventional stacking/Tetrises. */
bool cpuHasHoleFreeLanding(const unsigned char *heights,unsigned char block,bool *aborted){
	unsigned char rotation,rotations;
	char x,localX;

	if(block>=7) return false;
	if(cpuFrameExpired()){ *aborted=true; return false; }
	rotations=cpuRotationCount(block);
	for(rotation=0;rotation<rotations;rotation++){
		const struct cpuShapeStruct *shape=&cpuShapes[block][rotation];
		char minX=(char)pgm_read_byte(&shape->minX);
		char maxX=(char)pgm_read_byte(&shape->maxX);
		if(cpuFrameExpired()){ *aborted=true; return false; }
		for(x=CPU_X_MIN;x<=CPU_X_MAX;x++){
			bool used=false,ok=true;
			char targetY=127;
			if(x+minX<0 || x+maxX>=FIELD_WIDTH) continue;
			if(cpuFrameExpired()){ *aborted=true; return false; }
			for(localX=minX;localX<=maxX;localX++){
				char bottom=(char)pgm_read_byte(&shape->bottom[(unsigned char)localX]);
				if(bottom>=0){
					char fieldX=x+localX;
					char y=(FIELD_HEIGHT-(char)heights[(unsigned char)fieldX])-bottom-1;
					used=true;
					if(targetY==127) targetY=y;
					else if(targetY!=y){ ok=false; break; }
				}
			}
			if(ok && used && targetY>=-3) return true;
		}
	}
	return false;
}

static int cpuStructuralScore(unsigned char strategy,const struct cpuEvalStruct *e,bool futureI){
	long score=0;
	unsigned char holes=e->holes;
	unsigned char highExcess=(e->maxHeight>8U)?(unsigned char)(e->maxHeight-8U):0U;
	unsigned int highSq=(unsigned int)highExcess*(unsigned int)highExcess;

	/* Height now has both linear and quadratic pressure. Ordinary bumpiness
	 * remains a secondary signal; the fit metrics measure whether the skyline
	 * is actually useful for S/Z and the pieces already visible in NEXT/HOLD. */
	if(holes>10){
		score=-23000;
	}else if(strategy==CPU_STRATEGY_BUILD){
		score-=(long)holes*AI_W(AIG_BUILD_HOLES,1200);
		score-=(long)e->aggregateHeight*AI_W(AIG_BUILD_AGGREGATE,10);
		score-=(long)e->bumpiness*AI_W(AIG_BUILD_BUMPINESS,13);
		score-=(long)e->heightRange*AI_W(AIG_BUILD_RANGE,90);
		score-=(long)e->cliffPenalty*AI_W(AIG_BUILD_CLIFF,55);
		score-=(long)e->towerPenalty*AI_W(AIG_BUILD_TOWER,40);
		score-=(long)e->maxHeight*AI_W(AIG_BUILD_MAXHEIGHT,60);
		score-=(long)highSq*AI_W(AIG_BUILD_HEIGHT_SQ,40);
		score-=(long)e->landingHeight*AI_W(AIG_BUILD_LANDING,70);
		score-=(long)e->szFitCost*AI_W(AIG_BUILD_SZ_FIT,50);
		score-=(long)e->knownFitCost*AI_W(AIG_BUILD_KNOWN_FIT,60);
	}else if(strategy==CPU_STRATEGY_BALANCED){
		score-=(long)holes*AI_W(AIG_BAL_HOLES,1400);
		score-=(long)e->aggregateHeight*AI_W(AIG_BAL_AGGREGATE,12);
		score-=(long)e->bumpiness*AI_W(AIG_BAL_BUMPINESS,15);
		score-=(long)e->heightRange*AI_W(AIG_BAL_RANGE,120);
		score-=(long)e->cliffPenalty*AI_W(AIG_BAL_CLIFF,75);
		score-=(long)e->towerPenalty*AI_W(AIG_BAL_TOWER,55);
		score-=(long)e->maxHeight*AI_W(AIG_BAL_MAXHEIGHT,80);
		score-=(long)highSq*AI_W(AIG_BAL_HEIGHT_SQ,65);
		score-=(long)e->landingHeight*AI_W(AIG_BAL_LANDING,90);
		score-=(long)e->szFitCost*AI_W(AIG_BAL_SZ_FIT,60);
		score-=(long)e->knownFitCost*AI_W(AIG_BAL_KNOWN_FIT,80);
	}else{
		score-=(long)holes*AI_W(AIG_SURV_HOLES,1700);
		score-=(long)e->aggregateHeight*AI_W(AIG_SURV_AGGREGATE,16);
		score-=(long)e->bumpiness*AI_W(AIG_SURV_BUMPINESS,17);
		score-=(long)e->heightRange*AI_W(AIG_SURV_RANGE,180);
		score-=(long)e->cliffPenalty*AI_W(AIG_SURV_CLIFF,110);
		score-=(long)e->towerPenalty*AI_W(AIG_SURV_TOWER,80);
		score-=(long)e->maxHeight*AI_W(AIG_SURV_MAXHEIGHT,110);
		score-=(long)highSq*AI_W(AIG_SURV_HEIGHT_SQ,100);
		score-=(long)e->landingHeight*AI_W(AIG_SURV_LANDING,120);
		score-=(long)e->szFitCost*AI_W(AIG_SURV_SZ_FIT,50);
		score-=(long)e->knownFitCost*AI_W(AIG_SURV_KNOWN_FIT,90);
	}

	if(e->maxHeight>=18){
		unsigned char danger=(unsigned char)(e->maxHeight-17);
		score-=(long)danger*AI_W(AIG_DANGER,1200);
	}

	if(strategy==CPU_STRATEGY_BUILD){
		/* Below half height, deliberately cultivate one clean Tetris well. */
		if(e->holes==0 && e->maxWell>0 && e->deepWells<=1){
			score+=(long)e->maxWell*AI_W(AIG_BUILD_WELL_DEPTH,300);
			if(e->maxWell>=3) score+=AI_W(AIG_BUILD_WELL3,500);
			if(futureI && e->maxWell>=2) score+=AI_W(AIG_BUILD_FUTURE_I,800);
			if(e->wellCol==0 || e->wellCol==(FIELD_WIDTH-1)) score+=AI_W(AIG_BUILD_EDGE,500);
			else score-=AI_W(AIG_BUILD_CENTER_PENALTY,150);
		}else if(e->deepWells>1){
			score-=(long)(e->deepWells-1)*AI_W(AIG_BUILD_MULTI_WELL,400);
		}else if(e->maxHeight<10){
			score-=AI_W(AIG_BUILD_NO_WELL,300);
		}
	}else if(strategy==CPU_STRATEGY_BALANCED){
		if(e->holes==0 && e->maxWell>0 && e->deepWells<=1){
			score+=(long)e->maxWell*AI_W(AIG_BAL_WELL_DEPTH,150);
			if(futureI && e->maxWell>=3) score+=AI_W(AIG_BAL_FUTURE_I,500);
			if(e->wellCol==0 || e->wellCol==(FIELD_WIDTH-1)) score+=AI_W(AIG_BAL_EDGE,150);
		}else if(e->deepWells>1){
			score-=(long)(e->deepWells-1)*AI_W(AIG_BAL_MULTI_WELL,280);
		}
	}else{
		if(e->maxWell>4) score-=(long)(e->maxWell-4)*AI_W(AIG_SURV_DEEP_WELL,150);
		if(e->deepWells>1) score-=(long)(e->deepWells-1)*AI_W(AIG_SURV_MULTI_WELL,220);
	}
	return cpuClampScore(score);
}

static int cpuTacticalScore(unsigned char strategy,unsigned char clears,
	unsigned char b2bBefore,unsigned char pendingBefore,
	unsigned char *b2bAfter,unsigned char *pendingAfter)
{
	unsigned char attack=0,cancel=0,outgoing=0;
	bool difficult=(clears==4); /* T-spin planning intentionally omitted. */
	int score=0;

	if(clears==2) attack=1;
	else if(clears==3) attack=2;
	else if(clears==4) attack=4;
	if(difficult && b2bBefore) attack++;

	cancel=(attack<pendingBefore)?attack:pendingBefore;
	outgoing=(unsigned char)(attack-cancel);
	*pendingAfter=(unsigned char)(pendingBefore-cancel);
	if(clears==0) *b2bAfter=b2bBefore;
	else if(difficult) *b2bAfter=(b2bBefore==255)?255:(unsigned char)(b2bBefore+1);
	else *b2bAfter=0;

	if(strategy==CPU_STRATEGY_BUILD){
		if(clears==1) score+=AI_W(AIG_BUILD_CLEAR1,-700);
		else if(clears==2) score+=AI_W(AIG_BUILD_CLEAR2,-150);
		else if(clears==3) score+=AI_W(AIG_BUILD_CLEAR3,300);
		else if(clears==4) score+=AI_W(AIG_BUILD_CLEAR4,5000);
		score+=(int)outgoing*AI_W(AIG_BUILD_OUTGOING,1000);
		score+=(int)cancel*AI_W(AIG_BUILD_CANCEL,800);
		if(difficult && b2bBefore) score+=AI_W(AIG_BUILD_B2B,1400);
		if(clears>0 && !difficult && b2bBefore) score-=AI_W(AIG_BUILD_BREAK_B2B,1000);
		score-=(int)((*pendingAfter>12)?12:*pendingAfter)*AI_W(AIG_BUILD_PENDING,100);
	}else if(strategy==CPU_STRATEGY_BALANCED){
		if(clears==1) score+=AI_W(AIG_BAL_CLEAR1,150);
		else if(clears==2) score+=AI_W(AIG_BAL_CLEAR2,800);
		else if(clears==3) score+=AI_W(AIG_BAL_CLEAR3,1700);
		else if(clears==4) score+=AI_W(AIG_BAL_CLEAR4,4300);
		score+=(int)outgoing*AI_W(AIG_BAL_OUTGOING,1200);
		score+=(int)cancel*AI_W(AIG_BAL_CANCEL,1100);
		if(difficult && b2bBefore) score+=AI_W(AIG_BAL_B2B,1400);
		if(clears>0 && !difficult && b2bBefore) score-=AI_W(AIG_BAL_BREAK_B2B,650);
		score-=(int)((*pendingAfter>12)?12:*pendingAfter)*AI_W(AIG_BAL_PENDING,250);
	}else{
		if(clears==1) score+=AI_W(AIG_SURV_CLEAR1,1100);
		else if(clears==2) score+=AI_W(AIG_SURV_CLEAR2,2100);
		else if(clears==3) score+=AI_W(AIG_SURV_CLEAR3,3300);
		else if(clears==4) score+=AI_W(AIG_SURV_CLEAR4,4800);
		score+=(int)outgoing*AI_W(AIG_SURV_OUTGOING,700);
		score+=(int)cancel*AI_W(AIG_SURV_CANCEL,1700);
		if(difficult && b2bBefore) score+=AI_W(AIG_SURV_B2B,500);
		score-=(int)((*pendingAfter>12)?12:*pendingAfter)*AI_W(AIG_SURV_PENDING,550);
	}
	return score;
}

static bool cpuEvaluatePlacement(const unsigned int *baseRows,const unsigned char *baseTops,
	unsigned char block,char x,unsigned char rotation,unsigned char strategy,
	unsigned char b2bBefore,unsigned char pendingBefore,bool futureI,
	unsigned char knownNext,unsigned char knownTail,char knownHold,
	struct cpuEvalStruct *e,bool *aborted)
{
	bool dropValid=false;
	char y;

	*aborted=false;
	e->valid=false;
	if(cpuFrameExpired()){ *aborted=true; return false; }

	cpuCopyRowsFast(cpuWorkRows,baseRows);
	y=fastDropYFromTops(baseTops,block,rotation,x,&dropValid);
	if(!dropValid) return true;
	e->landingHeight=cpuPieceLandingHeight(block,rotation,y);
	if(cpuFrameExpired()){ *aborted=true; return false; }

	cpuOverlayPieceFast(cpuWorkRows,block,rotation,x,y);
	e->clears=cpuClearRows(cpuWorkRows);
	if(cpuFrameExpired()){ *aborted=true; return false; }

	if(!cpuScoreRowsFast(cpuWorkRows,cpuWorkHeights,&e->holes,&e->aggregateHeight,
		&e->bumpiness,&e->heightRange,&e->cliffPenalty,&e->towerPenalty,
		&e->maxHeight,&e->maxWell,&e->deepWells,&e->wellCol,aborted)) return false;
	if(*aborted) return false;

	{
		unsigned char sCost=cpuBestCleanFitCost(cpuWorkHeights,0,true,aborted);
		unsigned char zCost;
		if(*aborted) return false;
		zCost=cpuBestCleanFitCost(cpuWorkHeights,6,true,aborted);
		if(*aborted) return false;
		e->szFitCost=(sCost>zCost)?sCost:zCost;
		e->knownFitCost=cpuKnownFitCost(cpuWorkHeights,knownNext,knownTail,knownHold,true,aborted);
		if(*aborted) return false;
	}

	e->structural=cpuStructuralScore(strategy,e,futureI);
	e->tactical=cpuTacticalScore(strategy,e->clears,b2bBefore,pendingBefore,
		&e->b2bAfter,&e->pendingAfter);
	e->rank=cpuClampScore((long)e->structural+(long)e->tactical);
	e->valid=true;
	return true;
}

static int cpuTailScore(unsigned char strategy,unsigned char tailPiece,char holdAfter,
	const struct cpuEvalStruct *e,bool *aborted)
{
	bool tailSafe=false,holdSafe=false;
	int score=0;
	if(tailPiece<7) tailSafe=cpuHasHoleFreeLanding(cpuWorkHeights,tailPiece,aborted);
	if(*aborted) return 0;
	if(holdAfter>=0 && holdAfter<7) holdSafe=cpuHasHoleFreeLanding(cpuWorkHeights,(unsigned char)holdAfter,aborted);
	if(*aborted) return 0;

	if(tailSafe) score+=AI_W(AIG_TAIL_SAFE,550); else score-=AI_W(AIG_TAIL_UNSAFE,500);
	if(holdSafe) score+=AI_W(AIG_HOLD_SAFE,250);
	if(tailSafe && holdSafe) score+=AI_W(AIG_BOTH_SAFE,150);
	if(strategy==CPU_STRATEGY_BUILD && e->maxWell>=3 &&
		(tailPiece==I_TRETRAMINO || holdAfter==I_TRETRAMINO)) score+=AI_W(AIG_BUILD_I_WELL,650);
	return score;
}

void cpuBeginPieceSearch(unsigned char block,bool useHold){
	struct cpuAiStruct *ai=&cpuAi[(unsigned char)f];
	ai->searchPiece=block;
	ai->searchUseHold=useHold;
	ai->rotation=0;
	ai->x=CPU_X_MIN;
}

bool cpuCanSearchHold(void){
	unsigned char alt;
	if(!fields[f].canHold) return false;
	alt=(fields[f].holdBlock==NO_BLOCK)?PeekPiece((unsigned char)f,0):(unsigned char)fields[f].holdBlock;
	return alt<7 && alt!=fields[f].currBlock;
}

static void cpuFirstBranchFuture(bool useHold,unsigned char *second,unsigned char *tail,char *holdAfter){
	if(useHold && fields[f].holdBlock==NO_BLOCK){
		/* Empty HOLD consumes NEXT immediately, so ply two is NEXT+1. */
		*second=PeekPiece((unsigned char)f,1);
		*tail=PeekPiece((unsigned char)f,2);
		*holdAfter=(char)fields[f].currBlock;
	}else{
		*second=PeekPiece((unsigned char)f,0);
		*tail=PeekPiece((unsigned char)f,1);
		*holdAfter=useHold?(char)fields[f].currBlock:fields[f].holdBlock;
	}
}

static void cpuBeamInsert(struct cpuAiStruct *ai,const struct cpuEvalStruct *e,
	char x,unsigned char rotation,bool useHold,unsigned char second,unsigned char tail,char holdAfter)
{
	unsigned char slot,i;
	struct cpuBeamStruct *b;

	/* Immediate reachable Tetris is a hard strategic priority. Once one has
	 * been found, discard all non-Tetris first-ply candidates and compare only
	 * Tetrises with one another using the second ply. */
	if(e->clears==4){
		if(!ai->firstHasTetris){ ai->firstHasTetris=true; ai->beamCount=0; }
	}else if(ai->firstHasTetris){
		return;
	}

	if(ai->beamCount<CPU_BEAM_WIDTH){
		slot=ai->beamCount++;
	}else{
		int weakest=cpuBeam[0].rankScore;
		slot=0;
		for(i=1;i<CPU_BEAM_WIDTH;i++){
			if(cpuBeam[i].rankScore<weakest){
				weakest=cpuBeam[i].rankScore;
				slot=i;
			}
		}
		if(e->rank<=weakest) return;
	}

	b=&cpuBeam[slot];
	cpuPackRows(b->packedRows,cpuWorkRows);
	b->rankScore=e->rank;
	b->firstTactical=e->tactical;
	b->firstX=x;
	b->firstRotation=rotation;
	b->firstUseHold=useHold;
	b->secondPiece=second;
	b->tailPiece=tail;
	b->holdAfter=holdAfter;
	b->b2bAfter=e->b2bAfter;
	b->pendingAfter=e->pendingAfter;
}

static void cpuBeginSecondPhase(struct cpuAiStruct *ai){
	unsigned char i,best=0;
	ai->phase=CPU_PHASE_SECOND;
	ai->beamIndex=0;
	ai->secondRotation=0;
	ai->secondX=CPU_X_MIN;
	ai->secondPrepared=false;
	ai->bestScore=-32767;

	/* Fallback to the strongest first-ply move if every projected next move
	 * tops out. A valid second-ply result will replace this metadata. */
	for(i=1;i<ai->beamCount;i++)
		if(cpuBeam[i].rankScore>cpuBeam[best].rankScore) best=i;
	if(ai->beamCount){
		ai->bestX=cpuBeam[best].firstX;
		ai->bestRotation=cpuBeam[best].firstRotation;
		ai->bestUseHold=cpuBeam[best].firstUseHold;
	}
}

static void cpuStartSearch(struct cpuAiStruct *ai){
	ai->searching=true;
	ai->planReady=false;
	ai->piece=fields[f].currBlock;
	ai->bestScore=-32767;
	ai->bestX=fields[f].currBlockX;
	ai->bestRotation=fields[f].currBlockRotation;
	ai->bestUseHold=false;
	ai->phase=CPU_PHASE_FIRST;
	ai->beamCount=0;
	ai->beamIndex=0;
	ai->firstHasTetris=false;
	ai->strategyMode=cpuChooseStrategy();
	cpuBeginPieceSearch(fields[f].currBlock,false);
}

static bool cpuThinkFirst(struct cpuAiStruct *ai,bool *aborted){
	unsigned char rotations=cpuRotationCount(ai->searchPiece);
	unsigned char second,tail,routes;
	char holdAfter,startX,startY;
	unsigned char startRotation;
	bool startKickUp,futureI;
	struct cpuEvalStruct e;

	cpuFirstBranchFuture(ai->searchUseHold,&second,&tail,&holdAfter);
	futureI=(second==I_TRETRAMINO || tail==I_TRETRAMINO || holdAfter==I_TRETRAMINO);
	if(ai->searchUseHold){
		/* Either HOLD form respawns the alternate piece at the normal spawn state. */
		startX=3; startY=0; startRotation=0; startKickUp=false;
	}else{
		startX=fields[f].currBlockX; startY=fields[f].currBlockY;
		startRotation=fields[f].currBlockRotation; startKickUp=fields[f].kickUp;
	}
	routes=cpuReachableRoutes(fields[f].rowBits,fields[f].topRow,ai->searchPiece,
		startX,startY,startRotation,startKickUp,ai->x,ai->rotation,aborted);
	if(*aborted) return false;
	if(routes){
		if(!cpuEvaluatePlacement(fields[f].rowBits,fields[f].topRow,ai->searchPiece,ai->x,
			ai->rotation,ai->strategyMode,fields[f].backToBack,fields[f].garbageQueue,
			futureI,second,tail,holdAfter,&e,aborted)) return false;
		if(*aborted) return false;
		if(e.valid) cpuBeamInsert(ai,&e,ai->x,ai->rotation,ai->searchUseHold,second,tail,holdAfter);
	}

	ai->x++;
	if(ai->x>CPU_X_MAX){
		ai->x=CPU_X_MIN;
		ai->rotation++;
		if(ai->rotation>=rotations){
			if(!ai->searchUseHold && cpuCanSearchHold()){
				unsigned char alt=(fields[f].holdBlock==NO_BLOCK)?PeekPiece((unsigned char)f,0):(unsigned char)fields[f].holdBlock;
				cpuBeginPieceSearch(alt,true);
			}else if(ai->beamCount){
				cpuBeginSecondPhase(ai);
			}else{
				ai->searching=false;
				ai->planReady=true;
			}
		}
	}
	return true;
}

static bool cpuThinkSecond(struct cpuAiStruct *ai,bool *aborted){
	struct cpuBeamStruct *b;
	struct cpuEvalStruct e;
	unsigned char rotations,routes;
	bool futureI;
	int tailScore;
	int projected;

	if(ai->beamIndex>=ai->beamCount){
		ai->searching=false;
		ai->planReady=true;
		return true;
	}
	b=&cpuBeam[ai->beamIndex];
	if(!ai->secondPrepared){
		cpuUnpackRows(cpuSecondRows,b->packedRows);
		if(!cpuRowsToTops(cpuSecondRows,cpuSecondTops,aborted)) return false;
		if(*aborted) return false;
		ai->secondPrepared=true;
	}

	rotations=cpuRotationCount(b->secondPiece);
	futureI=(b->tailPiece==I_TRETRAMINO || b->holdAfter==I_TRETRAMINO);
	routes=cpuReachableRoutes(cpuSecondRows,cpuSecondTops,b->secondPiece,
		3,0,0,false,ai->secondX,ai->secondRotation,aborted);
	if(*aborted) return false;
	if(routes){
		if(!cpuEvaluatePlacement(cpuSecondRows,cpuSecondTops,b->secondPiece,ai->secondX,
			ai->secondRotation,ai->strategyMode,b->b2bAfter,b->pendingAfter,
			futureI,b->tailPiece,0xff,b->holdAfter,&e,aborted)) return false;
		if(*aborted) return false;

		if(e.valid){
			tailScore=cpuTailScore(ai->strategyMode,b->tailPiece,b->holdAfter,&e,aborted);
			if(*aborted) return false;
			/* Final-board structure dominates. Immediate attack/cancellation is kept
			 * at full value; second-ply tactical value is slightly discounted. */
			projected=cpuClampScore((long)e.structural+(long)b->firstTactical+
				(((long)e.tactical*3L)/4L)+(long)tailScore);
			if(projected>ai->bestScore){
				ai->bestScore=projected;
				ai->bestX=b->firstX;
				ai->bestRotation=b->firstRotation;
				ai->bestUseHold=b->firstUseHold;
			}
		}
	}

	ai->secondX++;
	if(ai->secondX>CPU_X_MAX){
		ai->secondX=CPU_X_MIN;
		ai->secondRotation++;
		if(ai->secondRotation>=rotations){
			ai->beamIndex++;
			ai->secondRotation=0;
			ai->secondX=CPU_X_MIN;
			ai->secondPrepared=false;
		}
	}
	return true;
}

void cpuThink(unsigned char budget){
	struct cpuAiStruct *ai=&cpuAi[(unsigned char)f];
	bool needsStart=(ai->piece!=fields[f].currBlock || (!ai->searching && !ai->planReady));

	/* The 8-wide beam is intentionally shared to save SRAM. A CPU that starts
	 * a search owns it across as many VSync yields as necessary. In attract
	 * mode the other CPU continues gameplay but waits until the owner finishes
	 * planning; plan execution itself does not retain the beam. */
	if(needsStart){
		if(cpuBeamOwner>=0 && cpuBeamOwner!=(signed char)f) return;
		if(cpuBeamOwner<0) cpuBeamOwner=(signed char)f;
		cpuStartSearch(ai);
	}else if(ai->searching && cpuBeamOwner!=(signed char)f){
		/* This should only be reachable after an external reset. Never resume
		 * against another CPU's beam contents. */
		return;
	}

	while(budget>0 && ai->searching){
		bool aborted=false;
		if(cpuFrameExpired()) return;
		if(ai->phase==CPU_PHASE_FIRST){
			if(!cpuThinkFirst(ai,&aborted) || aborted || cpuFrameExpired()) return;
		}else{
			if(!cpuThinkSecond(ai,&aborted) || aborted || cpuFrameExpired()) return;
		}
		budget--;
	}

	/* A completed plan no longer needs beam storage. Release immediately so
	 * the other attract-mode CPU may begin its own full-quality 2-ply search. */
	if(!ai->searching && cpuBeamOwner==(signed char)f) cpuBeamOwner=-1;
}

static void cpuSetActionCooldown(struct cpuAiStruct *ai){
#if AI_TRAINER
	/* Controller cadence is a presentation/gameplay constraint, not a property
	 * of the genome.  Execute the chosen route on consecutive simulation ticks. */
	ai->actionCooldown=0;
#else
	unsigned char skill=cpuSkill;
	unsigned char delay;
	if(skill<CPU_SKILL_MIN) skill=CPU_SKILL_MIN;
	if(skill>CPU_SKILL_MAX) skill=CPU_SKILL_MAX;
	delay=pgm_read_byte(&cpuActionCadence[skill-1]);
	ai->actionCooldown=(delay>0)?(unsigned char)(delay-1):0;
#endif
}

unsigned char processCpuControls(void){
	unsigned char rot,routes;
	bool aborted=false;
	struct cpuAiStruct *ai=&cpuAi[(unsigned char)f];

	if(cpuFrameExpired()) return 0;

	if(!ai->planReady){
#if AI_TRAINER
		/* Finish a complete two-ply decision before allowing this simulated piece
		 * to continue falling.  cpuThink() has an 8-bit work budget, so feed it
		 * full chunks until the incremental search is complete. */
		do{
			cpuThink(255U);
		}while(ai->searching && !ai->planReady);
		if(!ai->planReady) return 0;
#else
		/* Candidate count is only a throughput hint. VSync remains authoritative. */
		cpuThink((unsigned char)(cpuSkill*CPU_WORK_PER_SKILL));
		if(cpuFrameExpired() || !ai->planReady) return 0;
#endif
	}

	/* Thinking may finish early, but visible controller input is paced like a
	 * human player rather than emitted every 60 Hz field. */
	if(ai->actionCooldown){
		ai->actionCooldown--;
		return 0;
	}

	if(ai->bestUseHold && fields[f].canHold){
		bool empty=(fields[f].holdBlock==NO_BLOCK);
		char targetX=ai->bestX;
		unsigned char targetRotation=ai->bestRotation;
		hold();
		/* Empty HOLD calls issueNewBlock(), which resets the planner. Restore the
		 * already-computed target for the now-active queued piece. */
		ai=&cpuAi[(unsigned char)f];
		ai->piece=fields[f].currBlock;
		ai->searching=false;
		ai->planReady=true;
		ai->bestUseHold=false;
		ai->bestX=targetX;
		ai->bestRotation=targetRotation;
		(void)empty;
		cpuSetActionCooldown(ai);
		return 0;
	}

	/* Re-check the completed plan from the LIVE falling state before every
	 * visible input. Gravity may have changed reachability while the 2-ply search
	 * was running. If neither ordinary route remains, abandon immediately rather
	 * than repeatedly pushing into a tower until lock. */
	routes=cpuReachableRoutes(fields[f].rowBits,fields[f].topRow,fields[f].currBlock,
		fields[f].currBlockX,fields[f].currBlockY,fields[f].currBlockRotation,
		fields[f].kickUp,ai->bestX,ai->bestRotation,&aborted);
	if(aborted || cpuFrameExpired()) return 0;
	if(!routes){ ai->planReady=false; ai->searching=false; return 0; }

	/* Prefer the historical rotate-first execution when it remains valid. If a
	 * wall/tower blocks it but move-first is valid, slide first. */
	if(fields[f].currBlockRotation!=ai->bestRotation){
		if(routes&CPU_ROUTE_ROTATE_FIRST){
			rot=(unsigned char)((fields[f].currBlockRotation+1U)&3U);
			if(rotateBlock(rot)){
				PlayFx(5,0x30,true);
				cpuSetActionCooldown(ai);
				return 0;
			}
			/* No state changed. Try the already-validated alternate route now. */
			if((routes&CPU_ROUTE_MOVE_FIRST) && fields[f].currBlockX!=ai->bestX){
				char nx=(char)(fields[f].currBlockX+((fields[f].currBlockX<ai->bestX)?1:-1));
				if(moveBlock(nx,fields[f].currBlockY)){
					PlayFx(5,0x20,true); cpuSetActionCooldown(ai); return 0;
				}
			}
		}else if((routes&CPU_ROUTE_MOVE_FIRST) && fields[f].currBlockX!=ai->bestX){
			char nx=(char)(fields[f].currBlockX+((fields[f].currBlockX<ai->bestX)?1:-1));
			if(moveBlock(nx,fields[f].currBlockY)){
				PlayFx(5,0x20,true); cpuSetActionCooldown(ai); return 0;
			}
		}else{
			rot=(unsigned char)((fields[f].currBlockRotation+1U)&3U);
			if(rotateBlock(rot)){
				PlayFx(5,0x30,true); cpuSetActionCooldown(ai); return 0;
			}
		}
		ai->planReady=false; ai->searching=false; return 0;
	}

	if(fields[f].currBlockX<ai->bestX){
		if(moveBlock(fields[f].currBlockX+1,fields[f].currBlockY)){
			PlayFx(5,0x20,true);
			cpuSetActionCooldown(ai);
			return 0;
		}
		ai->planReady=false; ai->searching=false; return 0;
	}
	if(fields[f].currBlockX>ai->bestX){
		if(moveBlock(fields[f].currBlockX-1,fields[f].currBlockY)){
			PlayFx(5,0x20,true);
			cpuSetActionCooldown(ai);
			return 0;
		}
		ai->planReady=false; ai->searching=false; return 0;
	}

	return 1;
}

unsigned char processControls(void){
		
	int dispX=0,dispY=0;
	unsigned int joy=ReadJoypad(f);
#if MEGATRIS_NET
	if(networkMode) joy=networkButtons[f]&~BTN_START;
#endif


	//process reset (check if joystick is unplugged first)
	//if((joy!=0xff) && (joy&BTN_START) && (joy&BTN_SELECT) && (joy&BTN_A) && (joy&BTN_B)){
	//	while(ReadJoypad(f)!=0);
	//	SoftReset();
	//}
	

	//process hard drop
	if((joy&BTN_UP) && !(fields[f].lastButtons&BTN_UP) && !(joy&BTN_RIGHT) && !(joy&BTN_LEFT)){
		//hardDrop();	
		fields[f].lastButtons=joy;
		//randomSeed+=17;		
		return 1;
	}

	//process hold
	if(((joy&BTN_SELECT) && !(fields[f].lastButtons&BTN_SELECT)) || ((joy&BTN_SR) && !(fields[f].lastButtons&BTN_SR)) ){
		hold();
		fields[f].lastButtons=joy;
		//randomSeed+=67;
		return 0;
	}

	//process pause
	if((joy&BTN_START) && !(fields[f].lastButtons&BTN_START)){
		pause();
		return 0;
	}

	//process left-right-down
	if(joy&BTN_RIGHT){
		if(!(fields[f].lastButtons&BTN_RIGHT) || (fields[f].autoRepeatDelay>=fields[f].dasDelay && fields[f].interRepeatDelay>=fields[f].aprDelay)){		
			dispX=1;

		}
		//randomSeed+=83;
	}
	
	if(joy&BTN_LEFT){
		if(!(fields[f].lastButtons&BTN_LEFT) || (fields[f].autoRepeatDelay>=fields[f].dasDelay && fields[f].interRepeatDelay>=fields[f].aprDelay)){		
			dispX=-1;
			
		}
		//randomSeed+=113;
	}

	if(joy&BTN_DOWN){
		if(fields[f].softDropDelay>SOFT_DROP_DELAY){		
			dispY=1;
			fields[f].softDropDelay=0;
		}
		//randomSeed+=41;
	}

	if((dispX!=0 || dispY!=0) && moveBlock(fields[f].currBlockX+dispX,fields[f].currBlockY+dispY)){
		fields[f].interRepeatDelay=0;
		PlayFx(5,0x40,true);
	}

	if(joy&(BTN_LEFT|BTN_RIGHT)){
		fields[f].autoRepeatDelay++;
		fields[f].interRepeatDelay++;
	}else{
		fields[f].autoRepeatDelay=0;
		fields[f].interRepeatDelay=0;		
	}
	
	if(joy&BTN_DOWN){
		fields[f].softDropDelay++;
	}else{
		fields[f].softDropDelay=0;
	}

	//process rotation
	int rot=0;
	if(joy&BTN_A && !(fields[f].lastButtons&BTN_A)){
		//rotate right
		rot=fields[f].currBlockRotation+1;
		if(rot==4) rot=0;
		PlayFx(5,0x40,true);
		rotateBlock(rot);
	}
	if(joy&BTN_B && !(fields[f].lastButtons&BTN_B)){
		//rotate right
		if(fields[f].currBlockRotation==0){
			rot=3;
		}else{
			rot=fields[f].currBlockRotation-1;
		}		
		PlayFx(5,0x40,true);
		rotateBlock(rot);
	}

	
	fields[f].lastButtons=joy;
	
	return 0;
}

void applyManipulationLockReset(bool wasGrounded){
	bool groundedNow=(fields[f].ghostBlockY!=UNDEFINED && fields[f].currBlockY>=fields[f].ghostBlockY);
	if(!wasGrounded) return;

	if(fields[f].lockResetCount<LOCK_RESET_LIMIT){
		fields[f].lockResetCount++;
		fields[f].currLockDelay=0;
		fields[f].locking=groundedNow;
	}else{
		/* Movement remains legal after the cap, but it cannot buy more lock time. */
		fields[f].locking=groundedNow;
	}
}

bool fitCheck(int x,int y,int block,int rotation){
	unsigned char localY;
	const struct cpuShapeStruct *shape;
	char minX,maxX;

	if(block<0 || block>=7) return false;
	shape=&cpuShapes[(unsigned char)block][rotation&3];
	minX=(char)pgm_read_byte(&shape->minX);
	maxX=(char)pgm_read_byte(&shape->maxX);
	if(x+minX<0 || x+maxX>=FIELD_WIDTH) return false;

	/* Four compact row-mask tests replace the old size*size PROGMEM matrix walk.
	 * Negative rows are simply above the playfield and do not collide. */
	for(localY=0;localY<4;localY++){
		unsigned char localMask=pgm_read_byte(&shape->rowMask[localY]);
		char fieldY=y+(char)localY;
		if(!localMask) continue;
		if(fieldY>=FIELD_HEIGHT) return false;
		if(fieldY>=0 && (fields[f].rowBits[(unsigned char)fieldY]&cpuShiftRowMask(localMask,(char)x)))
			return false;
	}
	return true;
}




bool rotateBlock(int newRotation){
	int x,y;
	bool rotateRight=false;
	bool wasGrounded=(fields[f].ghostBlockY!=UNDEFINED && fields[f].currBlockY>=fields[f].ghostBlockY);

	if(fields[f].currBlockRotation==3 && newRotation==0){
		rotateRight=true;
	}else if(fields[f].currBlockRotation==0 && newRotation==3){
		rotateRight=false;
	}else if(newRotation > fields[f].currBlockRotation){
		rotateRight=true;
	}


	x=fields[f].currBlockX;
	y=fields[f].currBlockY;

	if(fields[f].currBlock==O_TETRAMINO) return true; //can't rotate the square tetramino


	if(!fitCheck(x,y,fields[f].currBlock,newRotation)){
		//try simple wall kicks
		if(fitCheck(x+1,y,fields[f].currBlock,newRotation)){
			x++;
		}else{
			if(fitCheck(x-1,y,fields[f].currBlock,newRotation)){
				x--;
			}else{
				if(fitCheck(x,y-1,fields[f].currBlock,fields[f].currBlockRotation) && fitCheck(x,y-1,fields[f].currBlock,newRotation)){
					y--;
					fields[f].kickUp=true;
				}else{
					
					//special srs moves
					if(rotateRight==true && fitCheck(x-1,y+1,fields[f].currBlock,newRotation)){
						x--;
						y++;
					}else if(rotateRight==true && fitCheck(x-1,y+2,fields[f].currBlock,newRotation)){
						x--;
						y+=2;
					}else if(rotateRight==false && fitCheck(x+1,y+1,fields[f].currBlock,newRotation)){
						x++;
						y++;
					}else if(rotateRight==false && fitCheck(x+1,y+2,fields[f].currBlock,newRotation)){
						x++;
						y+=2;
					}else{
						
						//test 2 blocks for I tetramino
						if(fitCheck(x+2,y,fields[f].currBlock,newRotation)){
							x+=2;
						}else{
							if(fitCheck(x-2,y,fields[f].currBlock,newRotation)){
								x-=2;
							}else{
								return false;
							}	
						}

					}

				
					
				}
			}
		}
	}


	//if past rotations on same block resulted in a "kick-up" insure
	//this rotation will not result in a space under it
	if(fields[f].kickUp){
		if(fitCheck(x,y+1,fields[f].currBlock,newRotation)){
			y++;
		}
	}

	//erase previous block
	updateGhostPiece(true);
	drawTetramino(fields[f].currBlockX+fields[f].left,fields[f].currBlockY+fields[f].top,fields[f].currBlock,fields[f].currBlockRotation,0,true,true);

	fields[f].currBlockRotation=newRotation;
	fields[f].currBlockX=x;
	fields[f].currBlockY=y;

	//draw new one
	updateGhostPiece(false);
	drawTetramino(fields[f].currBlockX+fields[f].left,fields[f].currBlockY+fields[f].top,fields[f].currBlock,fields[f].currBlockRotation,0,false,true);

	fields[f].lastOpIsRotation=true;
	applyManipulationLockReset(wasGrounded);

	return true;
		
}

bool lineCleared(int y){
	return fields[f].rowBits[(unsigned char)y]==0;
}

bool lineFull(int y){
	return fields[f].rowBits[(unsigned char)y]==((1U<<FIELD_WIDTH)-1U);
}

//animate the cleared lines
bool animFields(void){
	unsigned char y,size,tile,temp;

	size=pgm_read_byte(&(tetraminos[fields[f].currBlock].size));
#if AI_TRAINER
	/* Visual clear animation is irrelevant to genetic fitness. Count and clear
	 * the affected rows immediately; updateFields() performs the normal compaction. */
	fields[f].lastClearCount=0;
	if(size+fields[f].currBlockY>FIELD_HEIGHT) size=FIELD_HEIGHT-fields[f].currBlockY;
	for(y=0;y<size;y++){
		if(lineFull(fields[f].currBlockY+y)){
			fillFieldLine(fields[f].currBlockY+y,0);
			fields[f].lastClearCount++;
		}
	}
	return true;
#endif

	if(size+fields[f].currBlockY>FIELD_HEIGHT){
		size=FIELD_HEIGHT-fields[f].currBlockY;
	}
	
	switch(fields[f].subState){
		
		case 0: //0 ... 1:
			//animate
			fields[f].lastClearCount=0;
			for(y=0;y<size;y++){
				if(lineFull(fields[f].currBlockY+y)){				
					fill(fields[f].left,y+fields[f].currBlockY+fields[f].top,FIELD_WIDTH,1,10);			
					fields[f].lastClearCount++;
				}		
			}

			if(fields[f].tSpin==true){
				startAnimation(ANIM_T_SPIN);
				PlayFx(19,0xff,true);
			}else if(fields[f].lastClearCount==4){
				startAnimation(ANIM_TETRIS);
				PlayFx(20,0xff,true);
			}else if(fields[f].lastClearCount==0){
				return true;				
			}else{
				//at least one line completed
				PlayFx(18,0xc0,true);
			}
			
			
			
			

			break;

		case 1 ... 24:
			//animate
			
			if(fields[f].lastClearCount<4){
				switch(fields[f].subState){
					case 1 ... 6:
						tile=22;
						break;
					case 7 ... 12:
						tile=24;
						break;
					case 13 ... 16:
						tile=26;
						break;
					default:
						tile=28;
						break;
				}
				fields[f].subState++;
			}else{
				tile=22+(fields[f].subState/4);
				
			}
			

			for(y=0;y<size;y++){
				if(lineFull(fields[f].currBlockY+y)){		

					if((y+fields[f].currBlockY)<8){
						temp=tile+8;				
					}else{
						temp=tile;
					}

					if(temp>=37) temp=0;

					fill(fields[f].left,y+fields[f].currBlockY+fields[f].top,FIELD_WIDTH,1,temp);						
				}		
			}

			break;

		default:
			for(y=0;y<size;y++){		
				if(lineFull(fields[f].currBlockY+y)){
					//we have a completed row!
					fillFieldLine(y+fields[f].currBlockY,0);
				}		
			}

			return true;  //last animation frame
	}

	fields[f].subState++;

	return false;

}

bool updateFields(void){


	//scan the surface for completed rows
	int y,size,tail,clearCount,top, garbageLines=0,fx;	
	bool difficult=false;;

	size=pgm_read_byte(&(tetraminos[fields[f].currBlock].size));

	if(size+fields[f].currBlockY>FIELD_HEIGHT){
		size=FIELD_HEIGHT-fields[f].currBlockY;
	}



	clearCount=fields[f].lastClearCount;
	if(clearCount>0){

		if(fields[f].subState==0){

				tail=size-1;

				for(top=0;top<size;top++){
	
					if(lineCleared(fields[f].currBlockY+tail)){			
						copyFieldLines(fields[f].currBlockY,fields[f].currBlockY+1,tail);
					}else{
						tail--;
					}

				}


		}else if(fields[f].subState<=clearCount){
				//move rest of field down
				//copyFieldLines(0,clearCount,fields[f].currBlockY);
				copyFieldLines(fields[f].subState-1,fields[f].subState,fields[f].currBlockY);

		}else{	
		

				//clear top lines
				for(y=0;y<clearCount;y++){
					fillFieldLine(y,0);
				}
				
				PlayFx(10,0xa0,true);

	

				//Process garbage lines 
				if(clearCount>0){

					if(fields[f].tSpin==true){
						garbageLines=2*clearCount;
					}else{
						if(clearCount==2){
							garbageLines=1;
						}else if(clearCount==3){
							garbageLines=2;
						}else if(clearCount==4){
							garbageLines=4;						
						}
					}

					if(garbageLines==4 || fields[f].tSpin==true){
						difficult=true;
					}


					if(difficult && fields[f].backToBack!=0){
						garbageLines++;

						fx=22+fields[f].backToBack-1;
						if(fx>25)fx=25;

						PlayFx(fx,0xff,true);

						startAnimation(ANIM_BACK_TO_BACK);
					}

	
					/* Outgoing attack cancels pending garbage first. */
					if(vsMode && garbageLines>0){
#if AI_TRAINER
						unsigned char attackBefore=(unsigned char)garbageLines;
#endif
						if(fields[f].garbageQueue>=(unsigned char)garbageLines){
							fields[f].garbageQueue-=(unsigned char)garbageLines;
							garbageLines=0;
						}else{
							garbageLines-=fields[f].garbageQueue;
							fields[f].garbageQueue=0;
						}
#if AI_TRAINER
						TrainerRecordAttack((unsigned char)f,(unsigned char)(attackBefore-(unsigned char)garbageLines),(unsigned char)garbageLines);
						if(!TrainerSuppressGarbage())
#endif
						if(garbageLines>0){
#if MEGATRIS_NET
                            if(networkMode) networkAttack=(u8)garbageLines;
                            else
#endif
                            {
							unsigned char other=(unsigned char)(f^1);
							unsigned int queued=(unsigned int)fields[other].garbageQueue+(unsigned int)garbageLines;
							fields[other].garbageQueue=(queued>255U)?255U:(unsigned char)queued;
                            }
						}
					}
					PrintHexByte(16,25,fields[0].garbageQueue);
					PrintHexByte(24,25,fields[1].garbageQueue);
				}

				/* Restore score/line/level progression now that flash is available. */
				if(clearCount!=0){
					unsigned int bonus;
					unsigned long add;
					if(fields[f].lines<=65535U-(unsigned int)clearCount) fields[f].lines+=(unsigned int)clearCount;
					else fields[f].lines=65535U;
					if(clearCount==1) bonus=100;
					else if(clearCount==2) bonus=300;
					else if(clearCount==3) bonus=500;
					else bonus=800;
					if(difficult && fields[f].backToBack!=0) bonus=(unsigned int)((bonus*3U)/2U);
					if(difficult) fields[f].backToBack++;
					else fields[f].backToBack=0;
					add=(unsigned long)fields[f].level*(unsigned long)bonus;
					if(fields[f].score>999990000UL-add) fields[f].score=999990000UL;
					else fields[f].score+=add;
				}

				/* CPU-vs-CPU is intentionally held at level 10. The trainer can run
				 * hundreds of pieces, so allowing normal 10-line level progression
				 * would quickly accelerate back to the point where gravity outruns the
				 * multi-frame planner. Human and human-vs-CPU games progress normally. */
				if(!demoMode){
					while(fields[f].lines>=fields[f].nextLevel){
						if(fields[f].gravity>2) fields[f].gravity-=2;
						else fields[f].gravity=2;
						if(fields[f].level<255) fields[f].level++;
						if(fields[f].nextLevel>65535U-LINES_PER_LEVEL) break;
						fields[f].nextLevel+=LINES_PER_LEVEL;
					}
				}

				fields[f].tSpin=false;
				return true;
		
		}
	}else{
		fields[f].tSpin=false;
		return true;
	}


	fields[f].subState++;
	return false;
	
}



void copyFieldLines(int rowSource,int rowDest,int len){


	if(len>0){
#if AI_TRAINER
		int y,rs,rd;
#else
		int x,y,rs,rd;
#endif

		rs=rowSource+len-1;
		rd=rowDest+len-1;

		for(y=0;y<len;y++){
			fields[f].rowBits[rd]=fields[f].rowBits[rs];
#if !AI_TRAINER
			for(x=0;x<10;x++){
				fields[f].surface[rd][x]=fields[f].surface[rs][x];
				if(rd+fields[f].top>=(fields[f].top+2)){
					if(fields[f].surface[rs][x]==0){
						RestoreTile(x+fields[f].left,rd+fields[f].top);
					}else{	
						SetTile(x+fields[f].left,rd+fields[f].top,fields[f].surface[rs][x]);
					}
				}
			}
#endif

			rs--;
			rd--;
		}		

	}
}

void fill(int x,int y,int width,int height,int tile){
	int cx,cy;
	
	for(cy=0;cy<height;cy++){
		for(cx=0;cx<width;cx++){		
			SetTile(x+cx,y+cy,tile);
		}
	}
}

void restore(int x,int y,int width,int height){
	int cx,cy;
	
	for(cy=0;cy<height;cy++){
		for(cx=0;cx<width;cx++){		
			RestoreTile(x+cx,y+cy);
		}
	}
}

void fillFieldLine(int y,int tile){
	fields[f].rowBits[(unsigned char)y]=tile?((1U<<FIELD_WIDTH)-1U):0;
#if !AI_TRAINER
	{
		int h;
		for(h=0;h<10;h++){	
			fields[f].surface[y][h]=tile;
		}
	}
#endif
}

unsigned char waitKey(){
	char c;
	while(1){
		c=ReadJoypad(0);
		if(c!=0){
			//wait for key release
			while(ReadJoypad(0)!=0);
			return c;
		}	
	}	
}



void PrintUnsignedRight(unsigned char right,unsigned char y,unsigned long value){
	/* Uzebox PrintInt/PrintLong are fixed-width/right-oriented helpers.  For the
	 * narrow 10-tile game-over panel, emit only significant digits explicitly. */
	do{
		PrintChar(right,y,(char)('0'+(value%10UL)));
		value/=10UL;
		if(value==0) break;
		right--;
	}while(1);
}

void doGameOver(void){
	fields[f].gameOver=true;
#if MEGATRIS_NET
	if(networkMode) return;
#endif
#if AI_TRAINER
	return;
#else
	unsigned char y,t,f2,tile,a,temp;
//	unsigned int joy;
	
	f2=f^1;
	if(demoMode) return;
	cpuRecordMatchResult();
	
	StopSong();
	PlayFx(21,0xff,true);
	
	WaitVsyncAndProcessAnimations(50);

	StartSong(song_ending);

	//clear field with stars animation
	for(t=0;t<FIELD_HEIGHT+5;t++){
		//for(a=0;a<1;a++){
			for(y=0;y<=t;y++){
				tile=22+y; //oscillate between adgencent sprites
				if(tile>=(22+7)) tile=29;

				if(t-y+2 < FIELD_HEIGHT){				
					if(tile!=29){

						if((t-y+2)<8){
							temp=tile+8;				
						}else{
							temp=tile;
						}

						Fill(fields[f].left,fields[f].top+t-y+2,FIELD_WIDTH,1,temp);
						if(vsMode==true){
							Fill(fields[f2].left,fields[f2].top+t-y+2,FIELD_WIDTH,1,temp);
						}	
					}else{
						restore(fields[f].left,fields[f].top+t-y+2,FIELD_WIDTH,1);
						if(vsMode==true){
							restore(fields[f2].left,fields[f2].top+t-y+2,FIELD_WIDTH,1);
						}						
					}
					
							
				}
			}
			
			WaitVsyncAndProcessAnimations(2);


	}

	for(y=0;y<10;y++){
		
		if(vsMode==false){
			if(y>0)restore( fields[f].left,fields[f].top+y-1+2,FIELD_WIDTH,1);
			Print(fields[f].left,fields[f].top+y+2,strGameOver);
		}else{
			if(y>0)restore( fields[f].left,fields[f].top+y-1+2,FIELD_WIDTH,1);
			Print(fields[f].left,fields[f].top+y+2,strYouLose);
			
			if(y>0)restore( fields[f2].left,fields[f2].top+y-1+2,FIELD_WIDTH,1);
			Print(fields[f2].left+1,fields[f2].top+y+2,strYouWin);

		}
		

		WaitVsyncAndProcessAnimations(2);
	}


	if(vsMode==false){
		/* Clear the lower field before laying out statistics.  The previous
		 * implementation put fixed-width PrintInt/PrintLong output on top of
		 * labels (and started PrintLong at the left edge), producing the stray
		 * leading digits visible off the field. */
		fill(fields[f].left,fields[f].top+8,FIELD_WIDTH,FIELD_HEIGHT-8,0);
		Print(fields[f].left,fields[f].top+9,strGameOver);
		Print(fields[f].left,fields[f].top+11,strLines);
		PrintUnsignedRight((unsigned char)(fields[f].left+FIELD_WIDTH-1),fields[f].top+12,fields[f].lines);
		Print(fields[f].left,fields[f].top+14,strLevel);
		PrintUnsignedRight((unsigned char)(fields[f].left+FIELD_WIDTH-1),fields[f].top+15,fields[f].level);
		Print(fields[f].left,fields[f].top+17,strScore);
		PrintUnsignedRight((unsigned char)(fields[f].left+FIELD_WIDTH-1),fields[f].top+18,fields[f].score);
	}else{
		Print(fields[f].left,fields[f].top+11,strYouLose);
		Fill(fields[f2].left,fields[f2].top+10,FIELD_WIDTH,3,26);
		Print(fields[f2].left+1,fields[f2].top+11,strYouWin);
	}

	a=1,y=1;
	while(1){
		
		WaitVsyncAndProcessAnimations(4);
		//joy=ReadJoypad(0);
		

		if(ReadJoypad(0)&(BTN_A|BTN_B|BTN_START)){
			
			while(ReadJoypad(0)!=0); //wait for key release			
			return;			
		}	
		
		if(vsMode==true){
			Fill(fields[f2].left,fields[f2].top+10,FIELD_WIDTH,3,22+a);			
			Print(fields[f2].left+1,fields[f2].top+11,strYouWin);
			a+=y;
			if(a==6){				
				y=-1;
			}else if(a==0){
				y=1;
			}
		}

		
	}
	
	
#endif
}

void waitForStartGame(void){
	
	Print(4,16,strPress);
	Print(4,17,strStart);	

	
	//wait for key
	unsigned int c;
	int rnd=0;
	while(1){
		rnd+=13;
		c=ReadJoypad(0);

		if(c&BTN_START){
			//wait for key release
			while((ReadJoypad(0)&BTN_START));
			
			restore(4,16,5,2);
			srand(rnd);
			
			return;
		}
		
	}
}


void WaitVsyncAndProcessAnimations(int count){
	int i;
	for(i=0;i<count;i++){
		WaitVsync(1);

		processAnimations(0);
		processAnimations(1);
	}
}






void drawTetramino(int x,int y,int tetramino,int rotation,int forceTile,bool restore,bool clipToField){

	int s=pgm_read_byte(&(tetraminos[tetramino].size));
	int cy,cx,tile;
	for(cy=0;cy<s;cy++){
		for(cx=0;cx<s;cx++){
			tile=pgm_read_byte(&(tetraminos[tetramino].blocks[rotation][(cy*s)+cx]));
			if(tile!=0){
								
				if(!clipToField || (clipToField && (cy+y)>=(fields[f].top+2)) ){

					if(restore){			
						RestoreTile(cx+x,cy+y);
					}else{
						if(forceTile!=0)tile=forceTile;
						SetTile(cx+x,cy+y,tile);
					}

				}
			}

		}
	}
}

static unsigned int garbageRandom(void){
#if MEGATRIS_NET
	if(networkMode) return pieceRngNext(&networkGarbageRng[f]);
#endif
	return (unsigned int)rand();
}

bool processGarbage(){

	if(fields[f].garbageQueue>0){
#if AI_TRAINER
		int y,rs,rd,hole;
#else
		int x,y,rs,rd,hole;
#endif

		rs=1;
		rd=0;

		//move field up
		for(y=0;y<(FIELD_HEIGHT-1);y++){
			fields[f].rowBits[rd]=fields[f].rowBits[rs];
#if !AI_TRAINER
			for(x=0;x<10;x++){

				//update the field array
				fields[f].surface[rd][x]=fields[f].surface[rs][x];
				
				//draw only the visible rows
				if(rd+fields[f].top>=(fields[f].top+2)){
					if(fields[f].surface[rs][x]==0){
						RestoreTile(x+fields[f].left,rd+fields[f].top);
					}else{	
						SetTile(x+fields[f].left,rd+fields[f].top,fields[f].surface[rs][x]);
					}
				}
			}
#endif
			rs++;
			rd++;

		}		
		
		rd=FIELD_HEIGHT-1;
#if AI_TRAINER
		if(fields[f].lastHole>=FIELD_WIDTH || (int)(TrainerGarbageRandom((unsigned char)f)%100U)>=GARBAGE_ALIGNMENT_PROBABILITY){
			hole=(int)(TrainerGarbageRandom((unsigned char)f)%FIELD_WIDTH);
#else
		if(fields[f].lastHole>=FIELD_WIDTH || (int)(garbageRandom()%100)>=GARBAGE_ALIGNMENT_PROBABILITY){
			hole=(int)(garbageRandom()%FIELD_WIDTH);
#endif
			fields[f].lastHole=(unsigned char)hole;
		}else{
			hole=fields[f].lastHole;
		}
		//draw garbage lines at bottom of field
		for(y=0;y<1;y++){
			fields[f].rowBits[rd]=((1U<<FIELD_WIDTH)-1U) & ~(1U<<(unsigned char)hole);
#if !AI_TRAINER
			for(x=0;x<10;x++){
				if(x==hole){
					RestoreTile(x+fields[f].left,fields[f].bottom-y);
					fields[f].surface[rd][x]=0;
				}else{
					SetTile(x+fields[f].left,fields[f].bottom-y,8);
					fields[f].surface[rd][x]=8;
				}
			}
#endif
			rd--;
		}

		fields[f].garbageQueue--;

		if(fields[f].garbageQueue==0){
			return true;
		}

	}else{
	
		PrintHexByte(16,25,fields[0].garbageQueue);
		PrintHexByte(24,25,fields[1].garbageQueue);
		return true;
	}
	
	fields[f].subState++;
	return false;
	
}


#if MEGATRIS_NET
#include "mt_game.inc"
#endif
