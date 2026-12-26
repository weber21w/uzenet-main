#include "arena_layout.h"

void beep(){
#ifdef MEGABOMBER_ADPCM
TriggerFx(0,255,true);
#else
TriggerFx(4,255,true);
#endif
}

#ifdef MEGABOMBER_ADPCM
#define EX_SFX(id) MbAdpcmTriggerSfx((id),255,true)
#define EX_SFX_NR(id) MbAdpcmTriggerSfx((id),255,false)
#define EX_VOICE(id) MbAdpcmTriggerVoice((id),255,true)
#define EX_VOICE_NR(id) MbAdpcmTriggerVoice((id),255,false)
#else
#include "midi_sfx.h"
#include "midi_music.h"
#define EX_SFX(id) MbMidiSfx((id),true)
#define EX_SFX_NR(id) MbMidiSfx((id),false)
#define EX_VOICE(id) MbMidiVoice((id),true)
#define EX_VOICE_NR(id) MbMidiVoice((id),false)
#endif

#define MAX_PLAYERS 4

/* Ghost bombers travel a compact 54-position perimeter ring (0..53). */
#define GHOST_PERIMETER_LAST 53U
#define GHOST_PERIMETER_COUNT 54U

/* Unsigned coordinates dominate gameplay geometry.  Using libc abs() on an
   expression such as (u8-u8) promotes both operands to 16-bit int on AVR.
   Keep these common distance tests in 8 bits instead. */
static inline u8 MbU8Diff(u8 a,u8 b){
   return (a>b)?(u8)(a-b):(u8)(b-a);
}
#define NUM_PLAYER_FRAMES 8
#define PLAYER_FRAME_TIME 8

#define SEC 60
#define BOMBSTARTTIME 4*SEC
#define BOMBSPEED 4
#define CONVEYOR_BOMB_MARK 1
#define KICK_GRACE_MARK 2
#define MAGNET_GRACE_MARK 3
#define EXPLODETIME 30
#define BOMBTRIGGERDELAY 0//when a bomb would be hit by fire, how long before it explodes
#define STUNLENGTH (2*SEC)
#define STUN_RECOVERY_GUARD 254
#define BLOCK_TIME 25

#ifdef MEGABOMBER_ADPCM4
#define NORMAL_VOL 255
#define ROUND_AUDIO_FADE_STEP 8U
#else
#define NORMAL_VOL 128
#define ROUND_AUDIO_FADE_STEP 4U
#endif

/* Destroyed-soft-block item distribution, expressed as cumulative u8 cutoffs.
   0..178 : no item       179..204: fire       (26/256)
   205..212: speed        213..228: extra bomb (8/256, 16/256)
   229..246: kick         247..255: glove      (18/256,  9/256)
   The total item rate stays unchanged (~30%).  Kick is intentionally more
   common than throw/glove so moving bombs remain the primary advanced pickup,
   while throw still appears often enough to matter. */
#define POWERUPCHANCE 179
#define FIRECHANCE    205
#define SPEEDCHANCE   213
#define BOMBCHANCE    229
#define KICKCHANCE    247
#define THROWCHANCE   256

/* Normal release profile: throw/glove is acquired from its powerup. */
#define START_WITH_THROW 0

extern unsigned char ram_tiles[];
extern unsigned char masterVolume;
extern unsigned char fadeStep;
extern bool fadeActive;
#define FADER_STEPS 12


//input
unsigned int  padstate[MAX_PLAYERS];
unsigned int  oldpadstate[MAX_PLAYERS];
/* Physical input is stored in the same compact 8-bit shape used by UzeNet:
   D-pad, A/B/X, START.  The release polls ten SNES bits on the two physical
   ports; P3/P4 are CPU/network slots rather than Four Score inputs. */
u8 mb_hwpad[MAX_PLAYERS];
void MbReadControllers(void);
u16 MbReadJoypad(u8 i);
void MbSoftResetToBase(void);
u8 MbReadPackedPad(u8 i);

u8 guistate;
u8 selected_map = MAP;

//sprite stuff
u8 spritecount;//TODO make these local and get rid of them
u8 last_spritecount;//highest sprite slot used by the previous rendered frame
u8 ram_tiles_reserved=0;
/* Upper bound (exclusive) for dynamic sprite RAM tiles. Result/pause screens
   set this to zero while ram_tiles[] is owned by static GUI graphics. */
u8 ram_tiles_limit=RAM_TILES_COUNT;

#define SPRITE_TILE_SET 0b00000010



#define GMAINMENU        1
#define GCONTINUE        2
#define GINGAMEMENU      4
#define GSETUPMENU       8
#define GMAPSELECTMENU   9
#define GOPTIONMENU      10
#define GUZENETMENU      16
#define GLOBBYMENU       17
#define GPREGAMEMENU     32
#define GUIJUSTSTARTED   64
#define GVICTORYMENU     128

#define ROUNDTIMEBIT0 1
#define ROUNDTIMEBIT1 2
#define ROUNDTIMEBIT2 4
#define NUMROUNDBIT0  8
#define NUMROUNDBIT1  16
#define USETEAM       32
#define USEBLITZ      64
#define USEGHOST      128

u8 gamestate     = 0;
u8 gameoptions = 0b11011011;

/* Normal gameplay prepares Mode-3 sprites explicitly after Logic/Render.
   GUI/blocking paths leave this clear so the normal VSync callback can still
   composite sprites for legacy screens. */
u8 manual_sprite_processing=0;

//preference flags
#define ALLOWGHOSTS 1
#define SUDDENDEATH 2//allow sudden death


//state flags
#define BLINK       1
#define PLAYING     2
#define MAXFIRE     4//all players have maximum fire
//#define QUICKTIME   8//we are in sudden death
#define STARTMATCH  16
#define GHOSTBOMBER 32
#define VICTORY     64
//#define FADEMUSIC   128

u8 level = 0;
//u8 renderflags = 0;


//bool blink;
u8 blip=2;//hits 0 every 2 frames, used for player speed
u8 timecost;//how expensive have the calculation been so far, skip AI etc after cutoff

u16 prng = 0xA507U;
//u8 rammap[ARENA_CELLS];

#define MAX_BOMBS 16

#define EXPLODE 128

/* Per-bomb state as one struct per bomb (array-of-structs).  Indexing one
   struct lets AVR reach every field with a single pointer + LDD/STD
   displacement instead of a separate pointer per parallel array; this saved
   ~1.2 KB per map ROM.  Access as mb_bm[i].field. */
typedef struct{
   u8 x;
   u8 y;
   u8 offset;
   u8 state;
   u8 timer;
   /* Throw arc geometry is separate from the live fuse so throwing never
      restarts or repurposes mb_bm[].timer.  Outside THROWN state this byte is free
      and is deliberately reused as the conveyor marker (MAP0/MAP13) or the
      one-push-per-direction explosion mask (MAP14). During EXPLODE, MAP4/5
      use offset and throw_mid for four packed original blast lengths. */
   u8 throw_mid;
   u8 owner;
} MbBomb;
MbBomb mb_bm[MAX_BOMBS];

static inline void StartBombExplosion(u8 b){
   mb_bm[b].state=EXPLODE;
#if MAP == 4 || MAP == 5
   /* Sentinel for the first ray snapshot; valid packed reaches are <= 0xdd. */
   mb_bm[b].offset=255;
#endif
}


/* Per-player state as one struct per player (array-of-structs); see MbBomb.
   Access as mb_pl[i].field. */
typedef struct{
   u8 x;
   u8 y;
   u8 wait;   //how many ticks to wait before player offset changes(AKA speed)
   u8 offset;
   u8 state;
   u8 attrb;  //bits: 7-boot, 6-glove, 5-team2, 4-incart, 3=MAP15 falling, 2..0-fire range
   u8 attrb2; //7=ghost, 6..5=invuln, 4..3=bomb bonus, 2..0=speed
   u8 frame;
   u8 ftime;
   u8 anim;   /* 0=none,1=pickup,2=throw */
   u8 anim_timer;
} MbPlayer;
MbPlayer mb_pl[MAX_PLAYERS];
#define PLAYER_SPEED_MASK       0b00000111
#define PLAYER_SPEED_MAX        5
#define PLAYER_BOMB_MASK        0b00011000
#define PLAYER_BOMB_SHIFT       3
#define PLAYER_BOMB_BONUS_MAX   3
#if MAP == 17
/* NONSTOP slide persistence plus one packed byte per player for tunnel travel.
   Tunnel timing reuses mb_pl[].anim_timer, so the gimmick adds only 4 bytes. */
u8 nonstop_slide_mask;
u8 nonstop_tunnel_state[MAX_PLAYERS];
#endif
#if MAP == 21
u8 decked_anim_phase;
u8 decked_anim_count;
#endif
//Attributes

#define FALLING 0b00001000 /* MAP15 CLIFF PUNCH punch/fall state */
#define INCART 0b00010000
#define TEAM2  0b00100000
#define GLOVE  0b01000000
#define BOOT   0b10000000

#define INVULN_MASK 0b01100000
#define INVULN_FULL 0b01100000




/* Fixed-budget CPU AI state. Controller output lives only in padstate[].
   The same 42 bytes formerly used for double-buffered binary danger are now
   two coherent per-frame bitplanes: [0]=ANY future blast, [1]=URGENT blast. */
u8 bot_mask;                         /* bits0..3 CPU membership; bits4..7 READY */
#if defined(MEGABOMBER_COPROC)
u8 mb_phase_scratch[32];             /* 32 B scratch (replaces 59 B bot_danger/state!) */
#elif !defined(MB_DISABLE_AI)
u8 bot_state[MAX_PLAYERS];           /* root phase + pending/escape dirs + flags */
int8_t bot_best[MAX_PLAYERS];         /* route score */
u8 bot_origin[MAX_PLAYERS];          /* plan origin / glove sentinel */
u8 bot_plan_aux[MAX_PLAYERS];        /* low3 glove state; bits3..5 bombs; high2 target */
u8 bot_danger[2][ARENA_BIT_BYTES];   /* ANY + URGENT: 2 * 21 bytes for 15x11 */
#endif
u8 numplayers;
u8 score;//2 bits per player
u8 playerslots;//2 bits per player 0-MAN 1-CPU 2-OFF
u8 playerteams = 0b00001100;//bit per setup slot: 0=team 1, 1=team 2
u8 cpu_difficulty = 2;//CPU strength 1-3; 2 preserves the former middle/default tier
u8 block_minx,block_miny,block_maxx,block_maxy;
//u8 spritebase = 0;//used to define an offset into frame table, for using different frame per level(legs in water for instance)

unsigned int roundtime;

u8 block_dir;
u8 block_x;
u8 block_y;
u8 block_z;
u8 block_off;
u8 block_time;

#if MAP == 28
/* PYRAMID PANIC keeps one lightweight falling-bomb hazard outside the normal
   bomb array until impact.  Once it lands it uses bomb_owner==MAX_PLAYERS to
   mark an environmental fixed-range bomb. */
u16 pyramid_rain_wait;
u8 pyramid_rain_active;
u8 pyramid_rain_mx;
u8 pyramid_rain_my;
u8 pyramid_rain_y;
#endif

#define UP      1
#define DOWN    2
#define LEFT    4
#define RIGHT   8
#define DIR_FRAME_INDEX(d) (((d)==RIGHT)?3:((d)>>1))
#define BOMB    16
#define MOVE    32
#define GRAB    64//pick up bomb
#define STUNNED 128
#define DYING   255

#if MAP == 1
/* Closed FACTORY FLOOR loop on metatile rows 2 and 8 (CONV_T/CONV_B are
   8x8-tile rows; pass364 moved it up one metatile from rows 3/9, restoring
   the original pre-arena-origin-zero layout).  The 16x16 belt art occupies two tile rows/
   columns, while bomb/player movement follows its top-left 8-pixel path just
   like the existing kicked-bomb movement code. */
#define CONV_L 8
#define CONV_R 20
#define CONV_T 4
#define CONV_B 16
static inline u8 Map0ConveyorDir(u8 x,u8 y){
   if(y==CONV_T && x>=CONV_L && x<=CONV_R)
      return (x==CONV_R)?DOWN:RIGHT;
   if(x==CONV_R && y>=CONV_T && y<=CONV_B)
      return (y==CONV_B)?LEFT:DOWN;
   if(y==CONV_B && x>=CONV_L && x<=CONV_R)
      return (x==CONV_L)?UP:LEFT;
   if(x==CONV_L && y>=CONV_T && y<=CONV_B)
      return (y==CONV_T)?RIGHT:UP;
   return 0;
}
#endif

#if MAP == 14
/* CONTRAPTION: four independent quadrant conveyor runs, matching the supplied
   reference.  Each quadrant is an L: a five-cell vertical leg meets a five-cell
   horizontal leg.  The wider 15-column MegaBomber arena leaves a five-cell
   neutral gap in the middle rather than stretching the horizontal belts across
   the whole stage.  Keeping the legs on even map cells also avoids the normal
   hard-wall lattice, so each conveyor is continuous beneath removable blocks. */
#define CONTRA_L_MX 4
#define CONTRA_R_MX 10
#define CONTRA_TOP_MY 4
#define CONTRA_BOTTOM_MY 6
#define CONTRA_L_X (ARENA_START_X+(CONTRA_L_MX*2))
#define CONTRA_R_X (ARENA_START_X+(CONTRA_R_MX*2))
#define CONTRA_TOP_Y (ARENA_START_Y+(CONTRA_TOP_MY*2))
#define CONTRA_BOTTOM_Y (ARENA_START_Y+(CONTRA_BOTTOM_MY*2))
static inline u8 Map13ConveyorDir(u8 x,u8 y){
   /* Horizontal corner cells own the turn.  Flow enters each inner corner from
      the vertical leg and exits toward the nearest outer edge. */
   if(y==CONTRA_TOP_Y){
      if(x>=ARENA_START_X && x<=CONTRA_L_X) return LEFT;
      if(x>=CONTRA_R_X && x<=ARENA_END_X) return RIGHT;
      return 0;
   }
   if(y==CONTRA_BOTTOM_Y){
      if(x>=ARENA_START_X && x<=CONTRA_L_X) return LEFT;
      if(x>=CONTRA_R_X && x<=ARENA_END_X) return RIGHT;
      return 0;
   }
   if(x==CONTRA_L_X || x==CONTRA_R_X){
      if(y>=ARENA_START_Y && y<CONTRA_TOP_Y) return DOWN;
      if(y>CONTRA_BOTTOM_Y && y<=ARENA_END_Y) return UP;
   }
   return 0;
}
#endif

//special bomb states for throwing
#define THROWN 16
#define CARRIED 64//bomb is being carried; bomb_offset stores carrier player

/* One authoritative carrier lookup is shared by input, logic and rendering.
   Keep it out-of-line: the 16-bomb scan was previously duplicated at each
   call site by the forced inline and consumed scarce EX flash. */
static u8 __attribute__((noinline)) GetCarriedBomb(u8 p){
   for(u8 i=0;i<MAX_BOMBS;i++){
      /* CARRIED is only assigned to an allocated bomb and is cleared before
         that bomb can be released, so the owner test is redundant here. */
      if((mb_bm[i].state & CARRIED) && mb_bm[i].offset == p)
         return i;
   }
   return 255;
}
#define STEPPED_OFF 128//owner has totally stepped off the bomb TODO NOT NEEDED??
//#define FALLING 128


//Attributes 2

#define GHOST 128



//AI Goals
#define AVOIDFIRE 1
#define DESTROYBRICK 2
#define AVOIDPLAYER 4
#define SEEKPLAYER 8
#define SEEKPOWERUP 16
#define CHOOSEGOAL  32

//Powerup Types
#define PFIRE 0
#define PBOMB 1
#define PBOOT 2
#define PGLOVE 3
#define PSPEED 4
#define PVEST  5



extern bool playSong;

#include "functiondefs.h"
