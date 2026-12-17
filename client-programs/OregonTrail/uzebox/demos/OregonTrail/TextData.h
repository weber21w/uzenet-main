// ============================================================================
// TextData.h  —  All big strings / text pages / quotes in PROGMEM
// ----------------------------------------------------------------------------
// Usage:
//   In OregonTrail85.c:   #define TEXTDATA_DEFINE
//                         #include "TextData.h"
//   In UI.c and others:   #include "TextData.h"
// ============================================================================

#pragma once
#include "OregonTrail85.h"  // for OT85_PGM and basic types

#ifdef TEXTDATA_DEFINE
  #define TD_EXTERN
#else
  #define TD_EXTERN extern
#endif

// ============================================================================
// Main menu labels (Apple II vibe)
// ============================================================================
TD_EXTERN const char MM_TRAVEL[] OT85_PGM;   // "1. Travel the trail"
TD_EXTERN const char MM_LEARN[]  OT85_PGM;   // "2. Learn about the trail"
TD_EXTERN const char MM_TOPTEN[] OT85_PGM;   // "3. See the Oregon Top Ten"
TD_EXTERN const char MM_SOUND[]  OT85_PGM;   // "4. Turn sound on/off"

// ============================================================================
// Learn about the trail — titles, pages, submenus
// ============================================================================
TD_EXTERN const char LRN_T[]             OT85_PGM;   // "Learn about the trail"

TD_EXTERN const char LRN_P1[]            OT85_PGM;
TD_EXTERN const char LRN_P2[]            OT85_PGM;
TD_EXTERN const char LRN_P3[]            OT85_PGM;
TD_EXTERN const char LRN_P4[]            OT85_PGM;
TD_EXTERN const char LRN_P5[]            OT85_PGM;
TD_EXTERN const char* const LRN_INTRO[]  OT85_PGM;   // null-terminated page list

// Monitor/TV adjust
TD_EXTERN const char LRN_MONO_T[]        OT85_PGM;
TD_EXTERN const char LRN_MONO_1[]        OT85_PGM;
TD_EXTERN const char LRN_MONO_2[]        OT85_PGM;
TD_EXTERN const char* const LRN_MONO[]   OT85_PGM;

// Control-S (sound) info
TD_EXTERN const char LRN_SND_T[]         OT85_PGM;
TD_EXTERN const char LRN_SND_P[]         OT85_PGM;

// Points explanation
TD_EXTERN const char LRN_PTS_T[]         OT85_PGM;
TD_EXTERN const char LRN_PTS_P1[]        OT85_PGM;
TD_EXTERN const char LRN_PTS_P2[]        OT85_PGM;
TD_EXTERN const char LRN_PTS_P3[]        OT85_PGM;

// Learn menu entries
TD_EXTERN const char LRN_MENU_1[]        OT85_PGM;   // "1. Read about the journey"
TD_EXTERN const char LRN_MENU_2[]        OT85_PGM;   // "2. Adjust your monitor/TV"
TD_EXTERN const char LRN_MENU_3[]        OT85_PGM;   // "3. Control-S (sound) info"
TD_EXTERN const char LRN_MENU_4[]        OT85_PGM;   // "4. How points are earned"
TD_EXTERN const char LRN_MENU_5[]        OT85_PGM;   // "5. Help / Keys"

// Help / Keys pages
TD_EXTERN const char HELP_T[]            OT85_PGM;   // "Help / Keys"
TD_EXTERN const char HELP_INTRO[]        OT85_PGM;
TD_EXTERN const char HELP_KEYS1[]        OT85_PGM;
TD_EXTERN const char HELP_KEYS2[]        OT85_PGM;
TD_EXTERN const char HELP_KEYS3[]        OT85_PGM;
TD_EXTERN const char HELP_KEYS4[]        OT85_PGM;
TD_EXTERN const char HELP_KEYS5[]        OT85_PGM;
TD_EXTERN const char* const HELP_PAGES[] OT85_PGM;   // null-terminated

// Travel interrupt hint
TD_EXTERN const char TRV_HINT[]          OT85_PGM;

// ============================================================================
// In-travel command menu labels (Apple II order) & prompts
// ============================================================================
TD_EXTERN const char CM_HUNT[]    OT85_PGM; // "1. Hunt for food"
TD_EXTERN const char CM_BUY[]     OT85_PGM; // "2. Buy supplies"
TD_EXTERN const char CM_TALK[]    OT85_PGM; // "3. Talk to people"
TD_EXTERN const char CM_TRADE[]   OT85_PGM; // "4. Attempt to trade"
TD_EXTERN const char CM_REST[]    OT85_PGM; // "5. Stop to rest"
TD_EXTERN const char CM_RATIONS[] OT85_PGM; // "6. Change food rations"
TD_EXTERN const char CM_PACE[]    OT85_PGM; // "7. Change pace"
TD_EXTERN const char CM_MAP[]     OT85_PGM; // "8. Look at map"
TD_EXTERN const char CM_CHECK[]   OT85_PGM; // "9. Check supplies"
TD_EXTERN const char CM_CONT[]    OT85_PGM; // "0. Continue on trail"

TD_EXTERN const char REST_Q[]     OT85_PGM; // "How many days..."
TD_EXTERN const char PACE_T[]     OT85_PGM; // "Pace"
TD_EXTERN const char PAC1[]       OT85_PGM; // "steady"
TD_EXTERN const char PAC2[]       OT85_PGM; // "strenuous"
TD_EXTERN const char PAC3[]       OT85_PGM; // "grueling"
TD_EXTERN const char RAT_T[]      OT85_PGM; // "Food rations"
TD_EXTERN const char RAT1[]       OT85_PGM; // "filling"
TD_EXTERN const char RAT2[]       OT85_PGM; // "meager"
TD_EXTERN const char RAT3[]       OT85_PGM; // "bare bones"

// ============================================================================
// River UI strings (summary, options, outcomes)
// ============================================================================
TD_EXTERN const char RN_KANSAS[]   OT85_PGM; // river names
TD_EXTERN const char RN_BIGBLUE[]  OT85_PGM;
TD_EXTERN const char RN_GREEN[]    OT85_PGM;
TD_EXTERN const char RN_SNAKE[]    OT85_PGM;
TD_EXTERN const char RN_DALLES[]   OT85_PGM;

TD_EXTERN const char RIV_SUM_HDR[]   OT85_PGM;
TD_EXTERN const char RIV_WIDTH[]     OT85_PGM; // "Width: %u ft"
TD_EXTERN const char RIV_DEPTH[]     OT85_PGM; // "Depth: %u ft"
TD_EXTERN const char RIV_FERRY[]     OT85_PGM; // "Ferry available: $%u"
TD_EXTERN const char RIV_CHO_TITLE[] OT85_PGM;
TD_EXTERN const char RIV_OPT_FORD[]  OT85_PGM;
TD_EXTERN const char RIV_OPT_CAULK[] OT85_PGM;
TD_EXTERN const char RIV_OPT_FERRY[] OT85_PGM;
TD_EXTERN const char RIV_OPT_WAIT[]  OT85_PGM;
TD_EXTERN const char RIV_WARN_DEEP[] OT85_PGM;
TD_EXTERN const char RIV_WAITED[]    OT85_PGM;
TD_EXTERN const char RIV_PAY[]       OT85_PGM;
TD_EXTERN const char RIV_SUCC[]      OT85_PGM;
TD_EXTERN const char RIV_SWAMP[]     OT85_PGM;
TD_EXTERN const char RIV_WRECK[]     OT85_PGM;
TD_EXTERN const char RIV_LOSS_FOOD[] OT85_PGM;
TD_EXTERN const char RIV_LOSS_AMMO[] OT85_PGM;
TD_EXTERN const char RIV_LOSS_PART[] OT85_PGM;
TD_EXTERN const char RIV_OX_DROWN[]  OT85_PGM;
TD_EXTERN const char RIV_PERS_DROWN[]OT85_PGM;
TD_EXTERN const char RIV_TOOPOOR[]   OT85_PGM;
TD_EXTERN const char RIV_BARGE[]     OT85_PGM;

// River ASCII/tile animation labels (optional)
TD_EXTERN const char RA_TITLE[]   OT85_PGM; // "Crossing %s"
TD_EXTERN const char RA_WD[]      OT85_PGM; // "Width %u ft  Depth %u ft"
TD_EXTERN const char RA_HINT[]    OT85_PGM; // "(A to skip)"
TD_EXTERN const char RA_WATER1[]  OT85_PGM;
TD_EXTERN const char RA_WATER2[]  OT85_PGM;
TD_EXTERN const char RA_BANK[]    OT85_PGM;
TD_EXTERN const char RA_WAGON[]   OT85_PGM;
TD_EXTERN const char RA_FERRY[]   OT85_PGM;
TD_EXTERN const char RA_RAFT[]    OT85_PGM;

// ============================================================================
// The Dalles strings (decision + flavor + results)
// ============================================================================
TD_EXTERN const char DL_TTL[]   OT85_PGM;
TD_EXTERN const char DL_TXT[]   OT85_PGM;
TD_EXTERN const char DL_OPT1[]  OT85_PGM;
TD_EXTERN const char DL_OPT2[]  OT85_PGM;
TD_EXTERN const char DL_NOCASH[]OT85_PGM;
TD_EXTERN const char DL_BRP[]   OT85_PGM;
TD_EXTERN const char DL_RFT[]   OT85_PGM;
TD_EXTERN const char DL_DAYS[]  OT85_PGM;
TD_EXTERN const char DL_CAP[]   OT85_PGM;
TD_EXTERN const char DL_LOSS1[] OT85_PGM;
TD_EXTERN const char DL_LOSS2[] OT85_PGM;
TD_EXTERN const char DL_SAFE[]  OT85_PGM;
TD_EXTERN const char DL_GOAL[]  OT85_PGM;

// Optional Dalles “Look around” flavor scene
TD_EXTERN const char DL_SC_TTL[] OT85_PGM;
TD_EXTERN const char DL_SC_1[]   OT85_PGM;
TD_EXTERN const char DL_SC_2[]   OT85_PGM;

// ============================================================================
// Event strings (daily mishaps)
// ============================================================================
TD_EXTERN const char EV_AXLE[]    OT85_PGM;
TD_EXTERN const char EV_TONGUE[]  OT85_PGM;
TD_EXTERN const char EV_WHEEL[]   OT85_PGM;
TD_EXTERN const char EV_PARTFIX[] OT85_PGM;
TD_EXTERN const char EV_NOPART[]  OT85_PGM;
TD_EXTERN const char EV_FIXDAYS[] OT85_PGM;
TD_EXTERN const char EV_LOST[]    OT85_PGM;
TD_EXTERN const char EV_BADW[]    OT85_PGM;
TD_EXTERN const char EV_IMPASS[]  OT85_PGM;
TD_EXTERN const char EV_THIEF[]   OT85_PGM;
TD_EXTERN const char EV_OX[]      OT85_PGM;

// Starvation / no-ox messages (referenced by core)
TD_EXTERN const char MSG_NOFOOD[] OT85_PGM;   // if you use this in core
TD_EXTERN const char MSG_STV_WARN[] OT85_PGM;
TD_EXTERN const char MSG_NOOX[]   OT85_PGM;
TD_EXTERN const char MSG_NOOX_HINT[] OT85_PGM;

// ============================================================================
// Illness / injury strings
// ============================================================================
TD_EXTERN const char DN_FEV[] OT85_PGM;
TD_EXTERN const char DN_DYS[] OT85_PGM;
TD_EXTERN const char DN_MEA[] OT85_PGM;
TD_EXTERN const char DN_CHO[] OT85_PGM;
TD_EXTERN const char DN_TYP[] OT85_PGM;
TD_EXTERN const char DN_EXH[] OT85_PGM;
TD_EXTERN const char DN_SNK[] OT85_PGM;
TD_EXTERN const char DN_BLG[] OT85_PGM;
TD_EXTERN const char DN_BAR[] OT85_PGM;

TD_EXTERN const char MSG_SICK[]  OT85_PGM;  // "%s has %s."
TD_EXTERN const char MSG_DIED[]  OT85_PGM;  // "%s has died of %s."
TD_EXTERN const char MSG_RECOV[] OT85_PGM;  // "%s has recovered from %s."

// ============================================================================
// Teacher / Management menu strings
// ============================================================================
TD_EXTERN const char MG_T[]      OT85_PGM; // "Management Options"
TD_EXTERN const char MG_PWQ[]    OT85_PGM; // "Enter password:"
TD_EXTERN const char MG_BADPW[]  OT85_PGM; // "Incorrect password."
TD_EXTERN const char MG_MENU_1[] OT85_PGM; // "1. Reset saves to defaults"
TD_EXTERN const char MG_MENU_2[] OT85_PGM; // "2. View the Oregon Top Ten"
TD_EXTERN const char MG_DONE[]   OT85_PGM; // "Done"
TD_EXTERN const char MG_AREYOU[] OT85_PGM; // "Reset Top Ten & Graves? (Y/N)"
TD_EXTERN const char MG_RESET[]  OT85_PGM; // "Saves reset."
TD_EXTERN const char MG_ERR[]    OT85_PGM; // "Unable to reset."
TD_EXTERN const char MG_PW_DEF[] OT85_PGM; // default password "MECC"

// ============================================================================
// Talk to people — multiple packs (generic pools + authentic landmark quotes)
// ============================================================================

// --- Small advice pools (trail/fort/river/mountains/Dalles/Oregon) --------
typedef struct { const char* const* lines; uint8_t count; } OT85_QPool;

TD_EXTERN const char Q_TR_1[] OT85_PGM;
TD_EXTERN const char Q_TR_2[] OT85_PGM;
TD_EXTERN const char Q_TR_3[] OT85_PGM;
TD_EXTERN const char* const Q_TRAIL[] OT85_PGM;

TD_EXTERN const char Q_FT_1[] OT85_PGM;
TD_EXTERN const char Q_FT_2[] OT85_PGM;
TD_EXTERN const char Q_FT_3[] OT85_PGM;
TD_EXTERN const char* const Q_FORT[] OT85_PGM;

TD_EXTERN const char Q_RV_1[] OT85_PGM;
TD_EXTERN const char Q_RV_2[] OT85_PGM;
TD_EXTERN const char Q_RV_3[] OT85_PGM;
TD_EXTERN const char* const Q_RIVER[] OT85_PGM;

TD_EXTERN const char Q_MT_1[] OT85_PGM;
TD_EXTERN const char Q_MT_2[] OT85_PGM;
TD_EXTERN const char Q_MT_3[] OT85_PGM;
TD_EXTERN const char* const Q_MOUNT[] OT85_PGM;

TD_EXTERN const char Q_DL_1[] OT85_PGM;
TD_EXTERN const char Q_DL_2[] OT85_PGM;
TD_EXTERN const char Q_DL_3[] OT85_PGM;
TD_EXTERN const char* const Q_DALLES[] OT85_PGM;

TD_EXTERN const char Q_OR_1[] OT85_PGM;
TD_EXTERN const char Q_OR_2[] OT85_PGM;
TD_EXTERN const char Q_OR_3[] OT85_PGM;
TD_EXTERN const char* const Q_OREGON[] OT85_PGM;

enum { QP_TRAIL, QP_FORT, QP_RIVER, QP_MOUNT, QP_DALLES, QP_OREGON, QP__N };
TD_EXTERN const OT85_QPool OT85_QPOOLS[QP__N] OT85_PGM;

// --- Authentic quote groups per landmark/region (Apple II 1985 text) ------
TD_EXTERN const char* const Talk_IND_ROCK[]     OT85_PGM; TD_EXTERN const uint8_t TALK_IND_ROCK_COUNT;
TD_EXTERN const char* const Talk_INDEPENDENCE[] OT85_PGM; TD_EXTERN const uint8_t TALK_INDEPENDENCE_COUNT;
TD_EXTERN const char* const Talk_KANSAS[]       OT85_PGM; TD_EXTERN const uint8_t TALK_KANSAS_COUNT;
TD_EXTERN const char* const Talk_KEARNEY[]      OT85_PGM; TD_EXTERN const uint8_t TALK_KEARNEY_COUNT;
TD_EXTERN const char* const Talk_CHIMNEY[]      OT85_PGM; TD_EXTERN const uint8_t TALK_CHIMNEY_COUNT;
TD_EXTERN const char* const Talk_LARAMIE[]      OT85_PGM; TD_EXTERN const uint8_t TALK_LARAMIE_COUNT;
TD_EXTERN const char* const Talk_SOUTH_PASS[]   OT85_PGM; TD_EXTERN const uint8_t TALK_SOUTH_PASS_COUNT;
TD_EXTERN const char* const Talk_SODA[]         OT85_PGM; TD_EXTERN const uint8_t TALK_SODA_COUNT;
TD_EXTERN const char* const Talk_FORT_HALL[]    OT85_PGM; TD_EXTERN const uint8_t TALK_FORT_HALL_COUNT;
TD_EXTERN const char* const Talk_SNAKE[]        OT85_PGM; TD_EXTERN const uint8_t TALK_SNAKE_COUNT;
TD_EXTERN const char* const Talk_BOISE[]        OT85_PGM; TD_EXTERN const uint8_t TALK_BOISE_COUNT;
TD_EXTERN const char* const Talk_BLUE_MTNS[]    OT85_PGM; TD_EXTERN const uint8_t TALK_BLUE_MTNS_COUNT;
TD_EXTERN const char* const Talk_DALLES[]       OT85_PGM; TD_EXTERN const uint8_t TALK_DALLES_COUNT;
TD_EXTERN const char* const Talk_WILLAMETTE[]   OT85_PGM; TD_EXTERN const uint8_t TALK_WILLAMETTE_COUNT;
TD_EXTERN const char* const Talk_PLATTE[]       OT85_PGM; TD_EXTERN const uint8_t TALK_PLATTE_COUNT;
TD_EXTERN const char* const Talk_PAWNEE_SIOUX[] OT85_PGM; TD_EXTERN const uint8_t TALK_PAWNEE_SIOUX_COUNT;

// --- Tiny generic talk sets (optional) -------------------------------------
TD_EXTERN const char TALK_GENERIC_0[] OT85_PGM;
TD_EXTERN const char TALK_GENERIC_1[] OT85_PGM;
TD_EXTERN const char TALK_GENERIC_2[] OT85_PGM;
TD_EXTERN const char TALK_GENERIC_3[] OT85_PGM;
TD_EXTERN const char* const TALK_GENERIC[] OT85_PGM;

TD_EXTERN const char TALK_RIVER_0[] OT85_PGM;
TD_EXTERN const char TALK_RIVER_1[] OT85_PGM;
TD_EXTERN const char* const TALK_RIVER[] OT85_PGM;

TD_EXTERN const char TALK_FORT_0[] OT85_PGM;
TD_EXTERN const char TALK_FORT_1[] OT85_PGM;
TD_EXTERN const char* const TALK_FORT[] OT85_PGM;

// --- Packed Talk blob & offsets (compact alternate system) -----------------
TD_EXTERN const char TALK_BLOB[]  OT85_PGM;
TD_EXTERN const uint16_t TALK_OFFS[] OT85_PGM;

// ============================================================================
// ====== DEFINITIONS (only in the TU that sets TEXTDATA_DEFINE) ============
// ============================================================================
#ifdef TEXTDATA_DEFINE

// Main menu
const char MM_TRAVEL[] OT85_PGM = "1. Travel the trail";
const char MM_LEARN[]  OT85_PGM = "2. Learn about the trail";
const char MM_TOPTEN[] OT85_PGM = "3. See the Oregon Top Ten";
const char MM_SOUND[]  OT85_PGM = "4. Turn sound on/off";

// Learn pages
const char LRN_T[]  OT85_PGM = "Learn about the trail";
const char LRN_P1[] OT85_PGM =
"Try taking a journey by covered wagon across 2000 miles of plains, rivers, "
"and mountains. On the plains you might slog oxen through water-filled ruts "
"or plod through dust six inches deep.";
const char LRN_P2[] OT85_PGM =
"How will you cross the rivers? If you have money, you might take a ferry "
"(if there is one). Or you can ford the river and hope your wagon isn't "
"swallowed alive!";
const char LRN_P3[] OT85_PGM =
"What about supplies? If you're low on food you can hunt. You might get a "
"buffalo... you might. There are bear in the mountains.";
const char LRN_P4[] OT85_PGM =
"At The Dalles you can try navigating the Columbia River rapids, but if that "
"makes you queasy, better take the Barlow Road.";
const char LRN_P5[] OT85_PGM =
"If for some reason you don't survive—your wagon burns, thieves steal your "
"oxen, you run out of provisions, or you die of illness—don't give up! Try "
"again until your name is up with the others on The Oregon Top Ten.";
const char* const LRN_INTRO[] OT85_PGM = { LRN_P1, LRN_P2, LRN_P3, LRN_P4, LRN_P5, 0 };

// Monitor/TV adjust
const char LRN_MONO_T[] OT85_PGM = "Monitor/TV Adjust";
const char LRN_MONO_1[] OT85_PGM =
"Use your TV/monitor controls to get clear, readable text.\n"
"(Original Apple II offered color swatches: Orange, Green, Blue, Violet.)";
const char LRN_MONO_2[] OT85_PGM =
"Uzebox note: you can fine-tune brightness/contrast on your display; "
"the game's UI will keep high-contrast palettes.";
const char* const LRN_MONO[] OT85_PGM = { LRN_MONO_1, LRN_MONO_2, 0 };

// Control-S (sound) info
const char LRN_SND_T[] OT85_PGM = "Control-S key";
const char LRN_SND_P[] OT85_PGM =
"You may turn the sound on or off during the program by pressing Control-S.\n"
"(On Uzebox, map this to your chosen controller button or menu toggle.)";

// Points explanation
const char LRN_PTS_T[]  OT85_PGM = "How points are earned";
const char LRN_PTS_P1[] OT85_PGM =
"Your most important resource is the people you have with you. You receive "
"points for each member of your party who arrives; more points if they arrive "
"in better health!";
const char LRN_PTS_P2[] OT85_PGM =
"You also receive points for the supplies you bring safely to Oregon.";
const char LRN_PTS_P3[] OT85_PGM =
"You receive extra points for your occupation: farmers ×3, carpenters ×2, "
"bankers ×1.";

// Learn menu items
const char LRN_MENU_1[] OT85_PGM = "1. Read about the journey";
const char LRN_MENU_2[] OT85_PGM = "2. Adjust your monitor/TV";
const char LRN_MENU_3[] OT85_PGM = "3. Control-S (sound) info";
const char LRN_MENU_4[] OT85_PGM = "4. How points are earned";
const char LRN_MENU_5[] OT85_PGM = "5. Help / Keys";

// Help / Keys
const char HELP_T[] OT85_PGM = "Help / Keys";
const char HELP_INTRO[] OT85_PGM =
"Controls are simple. Most screens accept D-Pad to move, A to select, "
"B to go back, and START to open/confirm menus.";
const char HELP_KEYS1[] OT85_PGM =
"D-Pad: Move cursor / change option\n"
"A: Select / Continue / Yes\n"
"B: Back / No / Cancel\n"
"START: Open menu / Confirm prompts\n"
"SELECT: Toggle sound (Control-S)\n";
const char HELP_KEYS2[] OT85_PGM =
"During travel:\n"
"  A: Interrupt the day (to change pace, rations, trade, etc.)\n"
"  (Days auto-advance ~1–2s with wagon animation.)";
const char HELP_KEYS3[] OT85_PGM =
"River crossings:\n"
"  Choose 1=Ford, 2=Caulk & float, 3=Ferry (if offered), 4=Wait.\n"
"  Waiting advances one day and may change river conditions.";
const char HELP_KEYS4[] OT85_PGM =
"Hunting (stub for now):\n"
"  You’ll spend bullets and gain food; full mode comes later.";
const char HELP_KEYS5[] OT85_PGM =
"Other tips:\n"
"  • Check supplies often.\n"
"  • Map shows progress and the next landmark.\n"
"  • Illness & weather get harsher in winter.\n"
"  • The Dalles: pay Barlow toll (safe, slower) or raft (riskier).";
const char* const HELP_PAGES[] OT85_PGM = {
  HELP_INTRO, HELP_KEYS1, HELP_KEYS2, HELP_KEYS3, HELP_KEYS4, HELP_KEYS5, 0
};

const char TRV_HINT[] OT85_PGM = "(Press A to interrupt)";

// In-travel command menu
const char CM_HUNT[]    OT85_PGM = "1. Hunt for food";
const char CM_BUY[]     OT85_PGM = "2. Buy supplies";
const char CM_TALK[]    OT85_PGM = "3. Talk to people";
const char CM_TRADE[]   OT85_PGM = "4. Attempt to trade";
const char CM_REST[]    OT85_PGM = "5. Stop to rest";
const char CM_RATIONS[] OT85_PGM = "6. Change food rations";
const char CM_PACE[]    OT85_PGM = "7. Change pace";
const char CM_MAP[]     OT85_PGM = "8. Look at map";
const char CM_CHECK[]   OT85_PGM = "9. Check supplies";
const char CM_CONT[]    OT85_PGM = "0. Continue on trail";

const char REST_Q[] OT85_PGM = "How many days would you like to rest? (0-9)";
const char PACE_T[] OT85_PGM = "Pace";
const char PAC1[]   OT85_PGM = "steady";
const char PAC2[]   OT85_PGM = "strenuous";
const char PAC3[]   OT85_PGM = "grueling";
const char RAT_T[]  OT85_PGM = "Food rations";
const char RAT1[]   OT85_PGM = "filling";
const char RAT2[]   OT85_PGM = "meager";
const char RAT3[]   OT85_PGM = "bare bones";

// River names
const char RN_KANSAS[]  OT85_PGM = "the Kansas River crossing";
const char RN_BIGBLUE[] OT85_PGM = "the Big Blue River crossing";
const char RN_GREEN[]   OT85_PGM = "Green River crossing";
const char RN_SNAKE[]   OT85_PGM = "the Snake River crossing";
const char RN_DALLES[]  OT85_PGM = "The Dalles (Columbia)";

// River UI
const char RIV_SUM_HDR[]   OT85_PGM = "River information";
const char RIV_WIDTH[]     OT85_PGM = "Width: %u ft";
const char RIV_DEPTH[]     OT85_PGM = "Depth: %u ft";
const char RIV_FERRY[]     OT85_PGM = "Ferry available: $%u";
const char RIV_CHO_TITLE[] OT85_PGM = "How will you cross?";
const char RIV_OPT_FORD[]  OT85_PGM = "1. Ford the river";
const char RIV_OPT_CAULK[] OT85_PGM = "2. Caulk the wagon and float";
const char RIV_OPT_FERRY[] OT85_PGM = "3. Take a ferry";
const char RIV_OPT_WAIT[]  OT85_PGM = "4. Wait to see if conditions improve";
const char RIV_WARN_DEEP[] OT85_PGM = "This river looks deep for fording.";
const char RIV_WAITED[]    OT85_PGM = "You wait a day.";
const char RIV_PAY[]       OT85_PGM = "You pay $%u for the ferry.";
const char RIV_SUCC[]      OT85_PGM = "You made it safely across.";
const char RIV_SWAMP[]     OT85_PGM = "The wagon swamps; you lose some supplies.";
const char RIV_WRECK[]     OT85_PGM = "Disaster! Wagon tips and breaks up in the swift current.";
const char RIV_LOSS_FOOD[] OT85_PGM = "Food lost: %u lbs";
const char RIV_LOSS_AMMO[] OT85_PGM = "Ammunition lost: %u bullets";
const char RIV_LOSS_PART[] OT85_PGM = "A wagon part is lost.";
const char RIV_OX_DROWN[]  OT85_PGM = "%u oxen drown.";
const char RIV_PERS_DROWN[]OT85_PGM = "%s drowns.";
const char RIV_TOOPOOR[]   OT85_PGM = "You don't have enough cash.";
const char RIV_BARGE[]     OT85_PGM = "You build makeshift rafts and try the rapids...";

// River animation labels
const char RA_TITLE[]  OT85_PGM = "Crossing %s";
const char RA_WD[]     OT85_PGM = "Width %u ft  Depth %u ft";
const char RA_HINT[]   OT85_PGM = "(A to skip)";
const char RA_WATER1[] OT85_PGM = "~~~~~~~~~~~~~~~~~~~~~~~~~~~~";
const char RA_WATER2[] OT85_PGM = "~~~~~~ ~~~~~~  ~~~~  ~~~~~~~";
const char RA_BANK[]   OT85_PGM = "============================";
const char RA_WAGON[]  OT85_PGM = "[=W=]";
const char RA_FERRY[]  OT85_PGM = "[BAR]";
const char RA_RAFT[]   OT85_PGM = "[RFT]";

// The Dalles
const char DL_TTL[]    OT85_PGM = "The Dalles";
const char DL_TXT[]    OT85_PGM = "You may:";
const char DL_OPT1[]   OT85_PGM = "1. Take the Barlow Toll Road ($%u)";
const char DL_OPT2[]   OT85_PGM = "2. Float down the Columbia River";
const char DL_NOCASH[] OT85_PGM = "You don't have enough money.";
const char DL_BRP[]    OT85_PGM = "You take the Barlow Road.";
const char DL_RFT[]    OT85_PGM = "You choose to raft the Columbia.";
const char DL_DAYS[]   OT85_PGM = "This takes %u day(s).";
const char DL_CAP[]    OT85_PGM = "Your raft capsizes!";
const char DL_LOSS1[]  OT85_PGM = "You lose some supplies.";
const char DL_LOSS2[]  OT85_PGM = "A member of your party drowns.";
const char DL_SAFE[]   OT85_PGM = "You make it safely.";
const char DL_GOAL[]   OT85_PGM = "You arrive in the Willamette Valley.";
// Dalles flavor scene
const char DL_SC_TTL[] OT85_PGM = "The Dalles";
const char DL_SC_1[]   OT85_PGM =
"Beyond the basalt walls the Columbia surges hard and fast.\n"
"Rafts shoot between black rocks; spray hangs in the air.";
const char DL_SC_2[]   OT85_PGM =
"Some emigrants hire passage with river guides. Others pay the\n"
"Barlow Toll Road and take the wagons over the Cascades.";

// Events
const char EV_AXLE[]    OT85_PGM = "A wagon axle breaks.";
const char EV_TONGUE[]  OT85_PGM = "A wagon tongue breaks.";
const char EV_WHEEL[]   OT85_PGM = "A wagon wheel breaks.";
const char EV_PARTFIX[] OT85_PGM = "You replace it with a spare part.";
const char EV_NOPART[]  OT85_PGM = "You have no spare parts. You must stop to make repairs.";
const char EV_FIXDAYS[] OT85_PGM = "Repairs take %u day(s).";
const char EV_LOST[]    OT85_PGM = "You lose the trail for %u day(s).";
const char EV_BADW[]    OT85_PGM = "You find bad water.";
const char EV_IMPASS[]  OT85_PGM = "Impassable trail. You lose %u day(s).";
const char EV_THIEF[]   OT85_PGM = "A thief comes in the night and steals %u bullets.";
const char EV_OX[]      OT85_PGM = "An ox is injured. You lose %u day(s).";

// Starvation / no-ox messages (fill to taste)
const char MSG_NOFOOD[]   OT85_PGM = "You have no food left!";
const char MSG_STV_WARN[] OT85_PGM = "Your party grows weaker from hunger.";
const char MSG_NOOX[]     OT85_PGM = "You cannot travel—no oxen to pull the wagon.";
const char MSG_NOOX_HINT[]OT85_PGM = "Try trading or buying oxen at the next fort.";

// Illness names & messages
const char DN_FEV[] OT85_PGM = "a fever";
const char DN_DYS[] OT85_PGM = "dysentery";
const char DN_MEA[] OT85_PGM = "measles";
const char DN_CHO[] OT85_PGM = "cholera";
const char DN_TYP[] OT85_PGM = "typhoid";
const char DN_EXH[] OT85_PGM = "exhaustion";
const char DN_SNK[] OT85_PGM = "a snakebite";
const char DN_BLG[] OT85_PGM = "a broken leg";
const char DN_BAR[] OT85_PGM = "a broken arm";

const char MSG_SICK[]  OT85_PGM = "%s has %s.";
const char MSG_DIED[]  OT85_PGM = "%s has died of %s.";
const char MSG_RECOV[] OT85_PGM = "%s has recovered from %s.";

// Teacher / Management
const char MG_T[]      OT85_PGM = "Management Options";
const char MG_PWQ[]    OT85_PGM = "Enter password:";
const char MG_BADPW[]  OT85_PGM = "Incorrect password.";
const char MG_MENU_1[] OT85_PGM = "1. Reset saves to defaults";
const char MG_MENU_2[] OT85_PGM = "2. View the Oregon Top Ten";
const char MG_DONE[]   OT85_PGM = "Done";
const char MG_AREYOU[] OT85_PGM = "Reset Top Ten & Graves? (Y/N)";
const char MG_RESET[]  OT85_PGM = "Saves reset.";
const char MG_ERR[]    OT85_PGM = "Unable to reset.";
const char MG_PW_DEF[] OT85_PGM = "MECC";

// ---- Talk to people: small advice pools ---------------------------------
const char Q_TR_1[] OT85_PGM = "Keep your wagon light. Extra weight will snap an axle.";
const char Q_TR_2[] OT85_PGM = "Rest a day when folks fall ill. Pushing on makes it worse.";
const char Q_TR_3[] OT85_PGM = "Hunt early. Later on, game grows scarce.";
const char* const Q_TRAIL[] OT85_PGM = { Q_TR_1, Q_TR_2, Q_TR_3 };

const char Q_FT_1[] OT85_PGM = "Prices rise the farther west you go.";
const char Q_FT_2[] OT85_PGM = "Buy spare parts. Wheels break on the plains.";
const char Q_FT_3[] OT85_PGM = "Ferries don’t always run—be patient.";
const char* const Q_FORT[]  OT85_PGM = { Q_FT_1, Q_FT_2, Q_FT_3 };

const char Q_RV_1[] OT85_PGM = "Float when it’s deep. Ford when it’s low.";
const char Q_RV_2[] OT85_PGM = "Wait a day after rain. The water drops.";
const char Q_RV_3[] OT85_PGM = "Hire a guide if the current looks mean.";
const char* const Q_RIVER[] OT85_PGM = { Q_RV_1, Q_RV_2, Q_RV_3 };

const char Q_MT_1[] OT85_PGM = "Thin air and cold winds—keep food and clothes ready.";
const char Q_MT_2[] OT85_PGM = "Steady pace over the passes beats hurrying.";
const char Q_MT_3[] OT85_PGM = "Snow comes early—watch the month.";
const char* const Q_MOUNT[] OT85_PGM = { Q_MT_1, Q_MT_2, Q_MT_3 };

const char Q_DL_1[] OT85_PGM = "Some take the river, some pay for the Barlow Road.";
const char Q_DL_2[] OT85_PGM = "Tie down your gear tight before the rapids.";
const char Q_DL_3[] OT85_PGM = "Rafting’s quick, but one rock can cost you dearly.";
const char* const Q_DALLES[] OT85_PGM = { Q_DL_1, Q_DL_2, Q_DL_3 };

const char Q_OR_1[] OT85_PGM = "Almost there. Keep your people healthy for more points.";
const char Q_OR_2[] OT85_PGM = "Save some cash for getting started in Oregon.";
const char Q_OR_3[] OT85_PGM = "Folks say the Willamette soil is rich and dark.";
const char* const Q_OREGON[] OT85_PGM = { Q_OR_1, Q_OR_2, Q_OR_3 };

const OT85_QPool OT85_QPOOLS[QP__N] OT85_PGM = {
  { Q_TRAIL,  (uint8_t)(sizeof(Q_TRAIL)/sizeof(Q_TRAIL[0]))  },
  { Q_FORT,   (uint8_t)(sizeof(Q_FORT)/sizeof(Q_FORT[0]))    },
  { Q_RIVER,  (uint8_t)(sizeof(Q_RIVER)/sizeof(Q_RIVER[0]))  },
  { Q_MOUNT,  (uint8_t)(sizeof(Q_MOUNT)/sizeof(Q_MOUNT[0]))  },
  { Q_DALLES, (uint8_t)(sizeof(Q_DALLES)/sizeof(Q_DALLES[0]))},
  { Q_OREGON, (uint8_t)(sizeof(Q_OREGON)/sizeof(Q_OREGON[0]))},
};

// ---- Authentic landmark quotes (Apple II 1985 text) ----------------------
// (For brevity in this header, each group is defined exactly as you shared.)

// Independence Rock
const char Talk_IND_ROCK_0[] OT85_PGM =
"I carved my name way up the side of Independence Rock, near the top. "
"There are hundreds of names up there! The oldest ones were carved by mountain men and fur trappers -- famous names like Fremont, Bonneville, and DeSmet!";
const char Talk_IND_ROCK_1[] OT85_PGM =
"Goodbye Platte River! Goodbye sand hills and white buffalo skulls! "
"Now we climb the Sweetwater valley to cross the Continental Divide at South Pass. "
"Once across the Rockies, we'll make a steep descent into the Green River valley.";
const char* const Talk_IND_ROCK[] OT85_PGM = { Talk_IND_ROCK_0, Talk_IND_ROCK_1 };
const uint8_t TALK_IND_ROCK_COUNT = (uint8_t)(sizeof(Talk_IND_ROCK)/sizeof(Talk_IND_ROCK[0]));

// Independence (jumping-off)
const char Talk_INDEPENDENCE_0[] OT85_PGM =
"The trails from the jumping off places -- Independence, St. Joseph, Council Bluffs -- "
"start about 200 miles farther east, along the Missouri river. The trail is so heavily traveled "
"there are very little game left. But it's a branch of the Oregon Trail, and has been cleared by the U.S. Army "
"to protect those bound for California and Oregon.";
const char Talk_INDEPENDENCE_1[] OT85_PGM =
"One child drowned in the Platte River. My husband acknowledges that we are only 30 miles from the crossing. "
"We have lost time and many cattle. One of our boys, Caleb, is eleven. I fear he'll be a man before we reach Oregon.";
const char Talk_INDEPENDENCE_2[] OT85_PGM =
"My family didn't buy enough food in Independence. We have been eating very small rations since Fort Kearney. "
"I'm afraid now that the deep snows we encountered in the Blue Mountains will be too much for us to bear. "
"My sister has mountain fever, so we're stopped here for a while.";
const char Talk_INDEPENDENCE_3[] OT85_PGM =
"At every fort along the trail each store we've come to the prices have been higher than at the previous fort! "
"This is outrageous! They have the supply and we have the demand! I hear the same for Fort Walla Walla.";
const char Talk_INDEPENDENCE_4[] OT85_PGM =
"My father is very sick and we are resting here until he gets better. "
"We have been pushing too hard and our health has suffered. "
"We consider ourselves fortunate that none have died yet.";
const char* const Talk_INDEPENDENCE[] OT85_PGM = {
  Talk_INDEPENDENCE_0, Talk_INDEPENDENCE_1, Talk_INDEPENDENCE_2, Talk_INDEPENDENCE_3, Talk_INDEPENDENCE_4
};
const uint8_t TALK_INDEPENDENCE_COUNT = (uint8_t)(sizeof(Talk_INDEPENDENCE)/sizeof(Talk_INDEPENDENCE[0]));

// Kansas River
const char Talk_KANSAS_0[] OT85_PGM =
"With the crowds of people waiting to get on the ferry, we could be stranded here for days! "
"Hope there's enough graze for all those animals, not to mention the people waiting to get over! "
"I'd rather wait, though, than cross in a rickety wagon boat!";
const char Talk_KANSAS_1[] OT85_PGM =
"Can't afford to take a ferry. We're making our wagon into a boat. We'll turn it over, caulk the bottom and sides with pitch, and float it. "
"The current's strong and the water deep, though. We'll have to swim the animals. "
"Hope it doesn't rain -- the river's high enough!";
const char Talk_KANSAS_2[] OT85_PGM =
"Don't try to ford any river deeper than the wagon bed -- about two and a half feet. "
"You'll swamp your wagon and lose your supplies. You might drown. "
"Wait 'til the water lowers, or be smart and hire me to take your wagon on my ferry!";
const char Talk_KANSAS_3[] OT85_PGM =
"Better take extra sets of clothing. Trade 'em to Indians for fresh vegetables, fish, or meat. "
"It's well worth hiring an Indian guide at the larger rivers -- they know the safe places. Expect to pay them! "
"They're sharp traders, not easily cheated.";
const char* const Talk_KANSAS[] OT85_PGM = { Talk_KANSAS_0, Talk_KANSAS_1, Talk_KANSAS_2, Talk_KANSAS_3 };
const uint8_t TALK_KANSAS_COUNT = (uint8_t)(sizeof(Talk_KANSAS)/sizeof(Talk_KANSAS[0]));

// Fort Kearney
const char Talk_KEARNEY_0[] OT85_PGM =
"The Platte River valley forms a natural roadway from Fort Kearney to Fort Laramie. "
"Grass grows thick along the banks, and the water is clear and cool. "
"Lots of folks say this is the easiest stretch of the whole trip. Should see antelope and plenty of buffalo.";
const char* const Talk_KEARNEY[] OT85_PGM = { Talk_KEARNEY_0 };
const uint8_t TALK_KEARNEY_COUNT = 1;

// Chimney Rock
const char Talk_CHIMNEY_0[] OT85_PGM =
"Chimney Rock by moonlight is awfully sublime. Many Indians came there to worship and offer gifts. "
"Traders often come to buy and sell at the rock. They sign with their hands, and say 'swap' and 'no swap.' "
"Seem most anxious to get shirts and socks.";
const char Talk_CHIMNEY_1[] OT85_PGM =
"About noon yesterday we came in sight of Chimney Rock looming up in the distance. "
"It was about 20 miles from us, and stayed in sight 'til we reached it today.";
const char* const Talk_CHIMNEY[] OT85_PGM = { Talk_CHIMNEY_0, Talk_CHIMNEY_1 };
const uint8_t TALK_CHIMNEY_COUNT = (uint8_t)(sizeof(Talk_CHIMNEY)/sizeof(Talk_CHIMNEY[0]));

// Fort Laramie
const char Talk_LARAMIE_0[] OT85_PGM =
"No butter or cheese or fresh fruit since Fort Laramie! Bless me, but I'd rather have my larder full of food back East than have this 'cursed' wagon. "
"Ain't far to go now, though. Well, 'tis a sight more cheery than all the graves we passed.";
const char* const Talk_LARAMIE[] OT85_PGM = { Talk_LARAMIE_0 };
const uint8_t TALK_LARAMIE_COUNT = 1;

// South Pass
const char Talk_SOUTH_PASS_0[] OT85_PGM =
"These greenhorns heading across the Rockies know nothing about surviving in the mountains. "
"It gets awful cold up there, even in summer. People who push into the mountains too late in the year "
"has gotten snowbound and died!";
const char* const Talk_SOUTH_PASS[] OT85_PGM = { Talk_SOUTH_PASS_0 };
const uint8_t TALK_SOUTH_PASS_COUNT = 1;

// Soda Springs
const char Talk_SODA_0[] OT85_PGM =
"These soda springs taste funny, but they're safe. We all stopped here to fill our barrels.";
const char* const Talk_SODA[] OT85_PGM = { Talk_SODA_0 };
const uint8_t TALK_SODA_COUNT = 1;

// Fort Hall
const char Talk_FORT_HALL_0[] OT85_PGM =
"Fort Hall's supplies are limited, but it's a welcome stop. The trail gets rougher from here.";
const char Talk_FORT_HALL_1[] OT85_PGM =
"My family and I travel with 40 other families to the valley of the Great Salt Lake to seek religious freedom. "
"Back east, the people accuse us of things we did not do. We are building our lives together to build a new community, changing desert into farm land.";
const char* const Talk_FORT_HALL[] OT85_PGM = { Talk_FORT_HALL_0, Talk_FORT_HALL_1 };
const uint8_t TALK_FORT_HALL_COUNT = (uint8_t)(sizeof(Talk_FORT_HALL)/sizeof(Talk_FORT_HALL[0]));

// Snake River
const char Talk_SNAKE_0[] OT85_PGM =
"The Snake River is the trickiest of all. If you don't hire an Indian to help you cross, you might lose everything.";
const char Talk_SNAKE_1[] OT85_PGM =
"My cousin Catherine was one of six children orphaned and left at Whitman's Mission. "
"Many died along the trail. We've seen drownings, snakebites, stampedes, falls, fights -- not to mention a massacre.";
const char* const Talk_SNAKE[] OT85_PGM = { Talk_SNAKE_0, Talk_SNAKE_1 };
const uint8_t TALK_SNAKE_COUNT = (uint8_t)(sizeof(Talk_SNAKE)/sizeof(Talk_SNAKE[0]));

// Fort Boise
const char Talk_BOISE_0[] OT85_PGM =
"Fort Boise is small, but traders come through with goods. Beware: prices are very high.";
const char Talk_BOISE_1[] OT85_PGM =
"When the white man first crossed our lands their wagons were few. Now they crowd the trail in great numbers. "
"The land is not for the taking; it belongs to my people. Do any white men still live in the East? "
"My people talk of moving.";
const char Talk_BOISE_2[] OT85_PGM =
"You ask about the Whitman massacre. I ask you why Doctor Whitman's medicine cured your children but not our children? "
"Did his medicine poison our children and cure the children of white people?";
const char* const Talk_BOISE[] OT85_PGM = { Talk_BOISE_0, Talk_BOISE_1, Talk_BOISE_2 };
const uint8_t TALK_BOISE_COUNT = (uint8_t)(sizeof(Talk_BOISE)/sizeof(Talk_BOISE[0]));

// Blue Mountains
const char Talk_BLUE_MTNS_0[] OT85_PGM =
"The Blue Mountains are steep. It's hard on the oxen, and hard on us. Best to rest before you try to cross.";
const char* const Talk_BLUE_MTNS[] OT85_PGM = { Talk_BLUE_MTNS_0 };
const uint8_t TALK_BLUE_MTNS_COUNT = 1;

// The Dalles
const char Talk_DALLES_0[] OT85_PGM =
"At The Dalles you must choose: float down the Columbia River, or take the Barlow Road. "
"Neither way is easy.";
const char Talk_DALLES_1[] OT85_PGM =
"These last hundred miles to the Willamette Valley are the roughest part. "
"You must find your way down the Columbia River or over the steep Cascade Mountains. "
"Hire an Indian guide if you take the river.";
const char Talk_DALLES_2[] OT85_PGM =
"My cousin Lydia engaged passage down the Columbia with Indians -- and nearly drowned! "
"The rapids came up over their heads! Finally, they made it to shore safely.";
const char* const Talk_DALLES[] OT85_PGM = { Talk_DALLES_0, Talk_DALLES_1, Talk_DALLES_2 };
const uint8_t TALK_DALLES_COUNT = (uint8_t)(sizeof(Talk_DALLES)/sizeof(Talk_DALLES[0]));

// Willamette
const char Talk_WILLAMETTE_0[] OT85_PGM =
"The Willamette Valley at last! It's been a hard journey, but we've made it to Oregon.";
const char Talk_WILLAMETTE_1[] OT85_PGM =
"I collect the tolls for the Barlow Road -- a bargain at twice the price! "
"Thanks to Sam Barlow's new road, you can drive your wagon right into Oregon City!";
const char* const Talk_WILLAMETTE[] OT85_PGM = { Talk_WILLAMETTE_0, Talk_WILLAMETTE_1 };
const uint8_t TALK_WILLAMETTE_COUNT = (uint8_t)(sizeof(Talk_WILLAMETTE)/sizeof(Talk_WILLAMETTE[0]));

// Platte Valley
const char Talk_PLATTE_0[] OT85_PGM =
"Be warned, stranger. Don't dig a water hole! Drink only river water. "
"Salty as the Platte River is -- it's better than the standing water. There's cholera on this trail.";
const char Talk_PLATTE_1[] OT85_PGM =
"The game is still plentiful along here, but gettin' harder to find. "
"Trail men kill buffalo for sport, take a small piece, and let the rest rot in the sun.";
const char Talk_PLATTE_2[] OT85_PGM =
"I hear terrible stories about wagon parties running out of food before Oregon, "
"counting on hunting to feed the family. We may not get there as soon as we think. Always plan for the worst, I say.";
const char Talk_PLATTE_3[] OT85_PGM =
"Some folks seem to think that two oxen are enough to get them to Oregon! "
"Two oxen can barely move a fully loaded wagon, and if one goes lame you ain't going anywhere. "
"I wouldn't go overland with less than six.";
const char Talk_PLATTE_4[] OT85_PGM =
"Did you read the Missouri Republican today? --Says some folk start for Oregon without carrying spare parts, "
"not even an extra wagon wheel! Must be they can't read the signs -- some put messages on trees! "
"Hope they're lucky enough to find an abandoned wagon.";
const char* const Talk_PLATTE[] OT85_PGM = {
  Talk_PLATTE_0, Talk_PLATTE_1, Talk_PLATTE_2, Talk_PLATTE_3, Talk_PLATTE_4
};
const uint8_t TALK_PLATTE_COUNT = (uint8_t)(sizeof(Talk_PLATTE)/sizeof(Talk_PLATTE[0]));

// Pawnee / Sioux
const char Talk_PAWNEE_SIOUX_0[] OT85_PGM =
"The Pawnee are the mortal enemies of the Sioux. I would not hesitate to kill any Pawnee I met. "
"But I have never killed a white man. The only good white man is to leave me alone, and to leave my buffalo alone.";
const char* const Talk_PAWNEE_SIOUX[] OT85_PGM = { Talk_PAWNEE_SIOUX_0 };
const uint8_t TALK_PAWNEE_SIOUX_COUNT = 1;

// Tiny generic talk sets (optional)
const char TALK_GENERIC_0[] OT85_PGM =
 "A young boy in the wagon ahead of you is sick.\n"
 "\"We’re hoping he makes it the rest of the way,\" his father says.";
const char TALK_GENERIC_1[] OT85_PGM =
 "A woman traveler tells you:\n"
 "\"The trail ahead is rugged, but the scenery is beautiful.\"";
const char TALK_GENERIC_2[] OT85_PGM =
 "An emigrant heading east warns:\n"
 "\"Many wagons have broken down in the mountains.\"";
const char TALK_GENERIC_3[] OT85_PGM =
 "A fellow traveler says:\n"
 "\"Our oxen are exhausted. I hope yours are stronger.\"";
const char* const TALK_GENERIC[] OT85_PGM = {
  TALK_GENERIC_0, TALK_GENERIC_1, TALK_GENERIC_2, TALK_GENERIC_3
};

const char TALK_RIVER_0[] OT85_PGM =
 "A ferryman tells you:\n"
 "\"The current is swift today. It’s risky to ford.\"";
const char TALK_RIVER_1[] OT85_PGM =
 "Another emigrant says:\n"
 "\"Last week a wagon tipped over while crossing here.\n"
 "Be cautious.\"";
const char* const TALK_RIVER[] OT85_PGM = { TALK_RIVER_0, TALK_RIVER_1 };

const char TALK_FORT_0[] OT85_PGM =
 "A soldier at the fort says:\n"
 "\"Supplies are expensive here, but you may need them.\"";
const char TALK_FORT_1[] OT85_PGM =
 "A storekeeper offers advice:\n"
 "\"Stock up on food now. Hunting will be harder in the mountains.\"";
const char* const TALK_FORT[] OT85_PGM = { TALK_FORT_0, TALK_FORT_1 };

// Packed talk blob + offsets
const char TALK_BLOB[] OT85_PGM =
"Independence: Some folks start with barely a spare shirt. Others buy wagonloads.\0"
"Kansas River: Caulk if water is low, pay ferryman if you can, or risk a ford.\0"
"Big Blue River: We lost two oxen in the mud. Should've waited a day.\0"
"Fort Kearney: Prices here are high, but better than starving.\0"
"Chimney Rock: A good place to rest. The kids are amazed.\0"
"Fort Laramie: Many wagons turned back. But we keep on.\0"
"Independence Rock: We carved our names; maybe our children will see them.\0"
"South Pass: Snow already in the mountains — we must hurry!\0"
"Fort Bridger: Some say to take Hastings Cutoff, but most advise against it.\0"
"Green River: Ferry is busy, but safer than swimming the wagons.\0"
"Soda Springs: The water bubbles like it’s boiling, but it’s cold!\0"
"Fort Hall: The trail divides; supplies are scarce here.\0"
"Snake River: Crossing here is dangerous. We lost half our flour.\0"
"Fort Boise: The mountains ahead are steep. Guard your animals.\0"
"Blue Mountains: Rough country; many wagons broken.\0"
"Fort Walla Walla: Almost there, but oxen are tired and food is low.\0"
"The Dalles: You can float rafts or pay for the Barlow Toll Road.\0"
"Willamette Valley: We made it! But many graves line the trail.\0";

const uint16_t TALK_OFFS[] OT85_PGM = {
    0,   93,  176,  233,  282,  330,
    380,  457,  526,  606,  669,  719,
    768,  831,  890,  948, 1013, 1081
};

#endif /* TEXTDATA_DEFINE */
