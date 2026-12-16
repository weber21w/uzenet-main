#include <avr/pgmspace.h>
//#include <string.h>
#include <uzebox.h>
#include <stdint.h>

#define MINE_SWEEPER_ID 68
//#define DEBUGGING 1

#define MAXWIDTH 28
#define MAXHEIGHT 20//16
#define MINWIDTH 9
#define MINHEIGHT 9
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
PGM_P const musicData[] PROGMEM={
NULL,
Song1,
Song2,
Song3,
Song4,
Song5,
};


extern unsigned char vram[];
extern u8 snesMouseEnabled;

u8 mx,my;
u8 mlb,mlbwd,mrb,mrbwd;
u8 mgridx,mgridy;
u16 padstate;
u16 oldpadstate;
u8 movemag;
s8 fx,fy;
u8 xoff,yoff;

u8 field[MAXWIDTH/2][MAXHEIGHT];
char searchgrid[MAXWIDTH+2][MAXHEIGHT+2];
u8 fwidth, fheight;
u8 nummines;
u8 numflags;
char name[7]="PLAYER ";
u16 time;

u8 flags;
#define LOST		0b00000001
#define WON		0b00000010
#define STARTED		0b00000100
#define SOUND		0b00001000
#define MARKS		0b00010000
#define GUIOPEN		0b00100000
#define BIGFIELD	0b01000000
#define DEBUG		0b10000000

u8 skill=0;
u8 music=1;
u8 customwidth, customheight, custommines;

u8 fracs;
u16 seconds;

static void InitField();
static inline void SetGrid(u8 x, u8 y, u8 g);
static inline u8 GetGrid(u8 x, u8 y);
static void SetVidGrid(u8 x, u8 y, u8 g);
static u8 GetVidGrid(u8 x, u8 y);

static void UpdateTimer();
static void Input();
static void MainLoop();
static void NewGame();
static void CustomMenu();
static void Gui();
static void DrawFace(u8 x, u8 y, u8 override);
static void DrawTimer();
static void DrawMineCount();
static void DrawMenu(u8 x, u8 y, u8 w, u8 h);
static void DrawCursor();
static void MainMenu();
static void InGameMenu();
static void ScoreMenu();
static void AboutMenu();
static void HelpMenu();
static void VictoryMenu();
static void Win();
static void Loss();
static void FloodFill(u8 xs, u8 ys);
static void ResetBoard();
static u8 CheckVictory();
static void Draw();

static void SaveHighScore(u8 slot, u16 time, char *name);
static void LoadHighScore(u8 slot);

static void us_printnum(u8 x, u8 y, u16 val, u8 zeropad);
static void us_print(u16 x, u16 y, const char *string);
