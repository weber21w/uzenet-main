#include <stdint.h>

#ifdef __AVR__
  #include <avr/pgmspace.h>
  #define OT85_PGM PROGMEM
  #define pgm_rd_u8(p)   pgm_read_byte((const void*)(p))
  #define pgm_rd_u16(p)  pgm_read_word((const void*)(p))
#else
  #define OT85_PGM
  static inline uint8_t  pgm_rd_u8 (const void* p){ return *(const uint8_t*)p; }
  static inline uint16_t pgm_rd_u16(const void* p){ return *(const uint16_t*)p; }
#endif

// ---- one-TU definition switch for tables -----------------------------------
#ifdef OT_DEFINE_TABLES
  #define OT_TAB_EXTERN
#else
  #define OT_TAB_EXTERN extern
#endif

// ---- short types ------------------------------------------------------------
typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;

// ============================================================================
// Public IDs (landmarks)
// ============================================================================
#define LMID_KANSAS             1
#define LMID_BIGBLUE            2
#define LMID_FORT_KEARNEY       3
#define LMID_CHIMNEY_ROCK       4
#define LMID_FORT_LARAMIE       5
#define LMID_INDEPENDENCE_ROCK  6
#define LMID_SOUTH_PASS         7
#define LMID_FORT_BRIDGER       8
#define LMID_GREEN_RIVER        9
#define LMID_SODA_SPRINGS       10
#define LMID_FORT_HALL          11
#define LMID_SNAKE_RIVER        12
#define LMID_FORT_BOISE         13
#define LMID_BLUE_MOUNTAINS     14
#define LMID_FORT_WALLA_WALLA   15
#define LMID_THE_DALLES         16
#define LMID_WILLAMETTE         17

// ============================================================================
// Core game state (owned/defined in OregonTrail85.c; UI reads these)
// ============================================================================
extern u16 MILES;
extern u8  MONTH;          // 0..11
extern u16 DAY;
extern u16 FOOD, AMMO, CASH;
extern u8  CLOTH, PARTS, OXEN;
extern u8  PACE;           // 0=steady,1=strenuous,2=grueling
extern u8  RATIONS;        // 0=filling,1=meager,2=bare bones
extern u8  OCCUP;          // 0=banker,1=carpenter,2=farmer
extern u8  P_HEALTH[5];    // 0..100
extern u8  P_ALIVE[5];     // 0/1

// ============================================================================
// UI shims (implemented in UI.c; called by core)
// ============================================================================
typedef enum { RX_WAGON=0, RX_RAFT=1 } RiverAnimKind;

void UI_Title(const char* s);
void UI_Line(const char* s);
void UI_BlockText(const char* s);
void UI_Msg(const char* s);
void UI_Pause(void);
void NewLine(void);
void Print(const char* s);

int  UI_MenuDyn(const char* title, const char (*opts)[28], u8 count);
int  UI_ReadDigit0to9(void);
int  UI_ReadChoice12(void);
u8   UI_YN(const char* prompt);

void UI_AnimateRiverSimple(const char* name, u16 width_px, u8 depth, RiverAnimKind kind);
void Day_AnimateWagon(void);
void Day_AnimateIdle(void);

// ============================================================================
// Core entry points
// ============================================================================
void NewGame_Setup(void);
void Game_Run(void);

// Helpers exposed for UI or other modules
void Supplies_Show(void);
void Party_Name(u8 idx, char* out, u8 outsz);

// Weather flags
u8 WEATHER_RAINY(void);
u8 WEATHER_SNOWY(void);
u8 WEATHER_COLD(void);

// ============================================================================
// Landmark tables (SMALL) + accessors  —— lives in this header via switch
// ============================================================================
/* Flags */
#define LMF_IS_FORT    0x01
#define LMF_IS_RIVER   0x02
#define LMF_HAS_FERRY  0x04
#define LMF_IS_DALLES  0x08

OT_TAB_EXTERN const u8  LM_COUNT;           // = 18
OT_TAB_EXTERN const u16 LM_MILES[]  OT85_PGM; // index 0..17
OT_TAB_EXTERN const u8  LM_FLAGS[]  OT85_PGM; // index 0..17
OT_TAB_EXTERN const u8  LM_FEEUSD[] OT85_PGM; // index 0..17

static inline u16 LM_MilesFromStart(u8 id){ return pgm_rd_u16(&LM_MILES[id]); }
static inline u8  LM_FlagsVal(u8 id){ return pgm_rd_u8(&LM_FLAGS[id]); }
static inline u8  LM_FeeUSD_Val(u8 id){ return pgm_rd_u8(&LM_FEEUSD[id]); }

static inline u8 LM_IsFort(u8 id){   return (LM_FlagsVal(id) & LMF_IS_FORT)?1:0; }
static inline u8 LM_IsRiver(u8 id){  return (LM_FlagsVal(id) & LMF_IS_RIVER)?1:0; }
static inline u8 LM_HasFerry(u8 id){ return (LM_FlagsVal(id) & LMF_HAS_FERRY)?1:0; }
static inline u8 LM_IsDallesFlag(u8 id){ return (LM_FlagsVal(id) & LMF_IS_DALLES)?1:0; }

// Convenience helpers (defined in core .c)
u8 Landmark_CurrentId(void);
u8 Landmark_CurrentIsDalles(void);

// ============================================================================
// Leg difficulty multipliers (tiny) —— 100 = neutral
// ============================================================================
OT_TAB_EXTERN const u8 kLegMD_x100[] OT85_PGM;
OT_TAB_EXTERN const u8 kLegMD_COUNT;

// ============================================================================
// Fort pricing knobs (tiny)
// ============================================================================
#define FPCT_PER_100MI   3u
#define FPCT_NEAR_FORT   0u
#define FPCT_MID_FORT    4u
#define FPCT_FAR_FORT    8u
#define FPCT_MAX_TOTAL  60u

OT_TAB_EXTERN const u8 FPCT_SEASON[12] OT85_PGM; // Jan..Dec

static inline u8 FP_RemotePct(u16 mile){
  if(mile >= 1300) return FPCT_FAR_FORT;
  if(mile >= 800)  return FPCT_MID_FORT;
  return FPCT_NEAR_FORT;
}

// ============================================================================
// Rivers (small defs; names are in TextData.h as RN_* strings)
// ============================================================================
typedef struct {
  const char* name;   // PROGMEM string pointer (from TextData.h)
  u16  mile;          // absolute trail mile (can point to LM_MILES[id])
  u16  width_ft;
  u8   depth_ft;      // whole feet
  u8   hasFerry;
  u8   ferryCost;
} RiverDef;

OT_TAB_EXTERN const RiverDef RIVERS[] OT85_PGM;
OT_TAB_EXTERN const u8 RIVER_CT;

// Animation kind enum is declared above (RiverAnimKind)

// ============================================================================
// Trading (tiny base values)
// ============================================================================
typedef enum { IT_NONE=0, IT_FOOD, IT_AMMO, IT_CLOTH, IT_PARTS, IT_OXEN, IT__COUNT } ItemId;
OT_TAB_EXTERN const u8 TV_BASE[IT__COUNT] OT85_PGM;

// ============================================================================
// Random event base rates (permille) — small tunables used by core
// ============================================================================
#define OD_AXLE_PM    2u
#define OD_TONGUE_PM  2u
#define OD_WHEEL_PM   3u
#define OD_LOST_PM    3u
#define OD_BADW_PM    3u
#define OD_IMPASS_PM  2u
#define OD_THIEF_PM   2u
#define OD_OX_PM      2u

// ============================================================================
// Optional: simple river risk bands (tiny) — kept compact here
// ============================================================================
typedef struct {
  u8  depth_max_ft;    // inclusive ceiling for this band
  u16 disaster_pm;     // per-1000 full disaster
  u16 swamp_pm;        // per-1000 partial loss/swamp
} RiverRiskBand;

typedef struct {
  const RiverRiskBand* bands;   // PROGMEM
  u8 band_ct;
  u16 width_bump_ft;            // if width >= bump, add below
  u8  width_add_dis_pm;
  u8  width_add_swp_pm;
} RiverRiskChoice;

OT_TAB_EXTERN const RiverRiskBand RR_FORD_BANDS[]  OT85_PGM;
OT_TAB_EXTERN const RiverRiskBand RR_CAULK_BANDS[] OT85_PGM;
OT_TAB_EXTERN const RiverRiskBand RR_FERRY_BANDS[] OT85_PGM;

OT_TAB_EXTERN const RiverRiskChoice RR_CHOICES[3]  OT85_PGM; // 0=Ford,1=Caulk,2=Ferry

// Global modifiers (kept small)
typedef struct {
  u8 weather_bad_pct;
  u16 load_b1; u8 load_b1_swp_pct; u8 load_b1_dis_pct;
  u16 load_b2; u8 load_b2_swp_pct; u8 load_b2_dis_pct;
  u8 ford_oxen_ge8_dis_pct;
  u8 ford_oxen_le4_dis_pct;
  u8 ford_oxen_le4_swp_pct;
  u8 pace_grueling_pct;
} RiverGlobalMod;

OT_TAB_EXTERN const RiverGlobalMod RR_MOD OT85_PGM;

// ============================================================================
// ======= DEFINITIONS (only when OT_DEFINE_TABLES is set) ===================
// ============================================================================
#ifdef OT_DEFINE_TABLES

const u8 LM_COUNT = 18;

const u16 LM_MILES[] OT85_PGM = {
/*0*/ 0,
/*1*/ 170, /* Kansas River */
/*2*/ 340, /* Big Blue */
/*3*/ 500, /* Fort Kearney */
/*4*/ 640, /* Chimney Rock */
/*5*/ 780, /* Fort Laramie */
/*6*/ 920, /* Independence Rock */
/*7*/ 1020,/* South Pass */
/*8*/ 1080,/* Fort Bridger */
/*9*/ 1120,/* Green River */
/*10*/1200,/* Soda Springs */
/*11*/1280,/* Fort Hall */
/*12*/1360,/* Snake River */
/*13*/1500,/* Fort Boise */
/*14*/1700,/* Blue Mountains */
/*15*/1880,/* Fort Walla Walla */
/*16*/1900,/* The Dalles */
/*17*/2000 /* Willamette */
};

const u8 LM_FLAGS[] OT85_PGM = {
/*0*/0,
/*1*/ LMF_IS_RIVER | LMF_HAS_FERRY,   /* Kansas */
/*2*/ LMF_IS_RIVER,                   /* Big Blue */
/*3*/ LMF_IS_FORT,                    /* Kearney */
/*4*/ 0,                              /* Chimney Rock */
/*5*/ LMF_IS_FORT,                    /* Laramie */
/*6*/ 0,                              /* Independence Rock */
/*7*/ 0,                              /* South Pass */
/*8*/ LMF_IS_FORT,                    /* Bridger */
/*9*/ LMF_IS_RIVER | LMF_HAS_FERRY,   /* Green */
/*10*/0,                              /* Soda */
/*11*/LMF_IS_FORT,                    /* Hall */
/*12*/LMF_IS_RIVER,                   /* Snake */
/*13*/LMF_IS_FORT,                    /* Boise */
/*14*/0,                              /* Blue Mtns */
/*15*/LMF_IS_FORT,                    /* Walla Walla */
/*16*/LMF_IS_DALLES,                  /* The Dalles */
/*17*/0                               /* Willamette */
};

const u8 LM_FEEUSD[] OT85_PGM = {
/*0*/0,
/*1*/5,   /* Kansas ferry */
/*2*/0,
/*3*/0,
/*4*/0,
/*5*/0,
/*6*/0,
/*7*/0,
/*8*/0,
/*9*/6,   /* Green ferry  */
/*10*/0,
/*11*/0,
/*12*/0,
/*13*/0,
/*14*/0,
/*15*/0,
/*16*/10, /* Barlow toll  */
/*17*/0
};

const u8 kLegMD_x100[] OT85_PGM = {
  110, 105, 100, 95, 90, 92, 95, 88, 92, 85, 90, 100
};
const u8 kLegMD_COUNT = (u8)(sizeof(kLegMD_x100)/sizeof(kLegMD_x100[0]));

const u8 FPCT_SEASON[12] OT85_PGM = { 0,0,0,0, 0,2,4,6, 8,12,16,20 };

/* River names are defined in TextData.h; declare here to reference them */
extern const char RN_KANSAS[]  OT85_PGM;
extern const char RN_BIGBLUE[] OT85_PGM;
extern const char RN_GREEN[]   OT85_PGM;
extern const char RN_SNAKE[]   OT85_PGM;
extern const char RN_DALLES[]  OT85_PGM;

const RiverDef RIVERS[] OT85_PGM = {
  { RN_KANSAS,  LM_MILES[LMID_KANSAS],      620, 3, 1,  5 },
  { RN_BIGBLUE, LM_MILES[LMID_BIGBLUE],     200, 3, 0,  0 },
  { RN_GREEN,   LM_MILES[LMID_GREEN_RIVER], 400, 6, 1,  6 },
  { RN_SNAKE,   LM_MILES[LMID_SNAKE_RIVER], 900, 6, 1, 10 },
  { RN_DALLES,  LM_MILES[LMID_THE_DALLES],  500, 7, 0,  0 }, // rafting handled elsewhere
};
const u8 RIVER_CT = (u8)(sizeof(RIVERS)/sizeof(RiverDef));

const u8 TV_BASE[IT__COUNT] OT85_PGM = {
/*NONE*/0, /*FOOD*/1, /*AMMO*/2, /*CLOTH*/20, /*PARTS*/45, /*OXEN*/80
};

/* --- River risk bands: compact placeholder values (Apple-II feel) --- */
const RiverRiskBand RR_FORD_BANDS[]  OT85_PGM = {
  {2,   5,  10},
  {3,  15,  40},
  {4,  60, 120},
  {6, 160, 220},
};
const RiverRiskBand RR_CAULK_BANDS[] OT85_PGM = {
  {3,  8,  20},
  {4, 18,  45},
  {5, 30,  80},
  {6, 55, 120},
};
const RiverRiskBand RR_FERRY_BANDS[] OT85_PGM = {
  {6,  3,   8},
};

const RiverRiskChoice RR_CHOICES[3]  OT85_PGM = {
  { RR_FORD_BANDS,  (u8)(sizeof(RR_FORD_BANDS)/sizeof(RiverRiskBand)), 250, 10, 20 },
  { RR_CAULK_BANDS, (u8)(sizeof(RR_CAULK_BANDS)/sizeof(RiverRiskBand)), 300,  8, 12 },
  { RR_FERRY_BANDS, (u8)(sizeof(RR_FERRY_BANDS)/sizeof(RiverRiskBand)), 400,  2,  4 },
};

const RiverGlobalMod RR_MOD OT85_PGM = {
  /* weather_bad_pct */ 120,
  /* load_b1 */ 1200, /*swp*/120, /*dis*/100,
  /* load_b2 */ 2000, /*swp*/140, /*dis*/115,
  /* ford_oxen_ge8_dis_pct */ 85,
  /* ford_oxen_le4_dis_pct */ 115,
  /* ford_oxen_le4_swp_pct */ 110,
  /* pace_grueling_pct */    110
};