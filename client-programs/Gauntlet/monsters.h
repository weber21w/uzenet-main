#pragma once
#include <uzebox.h>
/* Select readable implementations for component comparisons only.
 * TAS_COMPAT still independently controls original ROM behavior. */
#ifndef GAUNTLET_C_REFERENCE
#define GAUNTLET_C_REFERENCE 0
#endif
/* Confirmed ROM bugs are optional; see NES_COMPATIBILITY.md. */
#ifndef GAUNTLET_TAS_COMPAT
#define GAUNTLET_TAS_COMPAT 0
#endif
#ifndef GAUNTLET_DIAGNOSTICS
#define GAUNTLET_DIAGNOSTICS GAUNTLET_TAS_COMPAT
#endif
/* These fields are owned by foreground simulation, never an ISR. Keep
 * forced debugger reloads for reference/instrumented builds. External game
 * calls still invalidate cached globals in the normal build. */
#if GAUNTLET_TAS_COMPAT || GAUNTLET_DIAGNOSTICS || GAUNTLET_C_REFERENCE
#define GAME_STATE volatile
#else
#define GAME_STATE
#endif
#if !GAUNTLET_TAS_COMPAT
/* Most modal waits are exactly one field. Share argument setup without
 * changing the kernel wait or the number of fields requested. */
void WaitFrame(void);
#define WaitVsync(n) (__builtin_constant_p(n)&&(n)==1?WaitFrame():(WaitVsync)(n))
#endif
#if GAUNTLET_DIAGNOSTICS
#define GAME_METRIC(x) do{x;}while(0)
#else
#define GAME_METRIC(x) do{}while(0)
#endif
/* Cooperative render checkpoints publish valid partial progress on overruns. */
#ifndef GAUNTLET_DEADLINE_YIELD
#define GAUNTLET_DEADLINE_YIELD (!GAUNTLET_TAS_COMPAT)
#endif
#if GAUNTLET_DEADLINE_YIELD
extern u8 render_enemy_shots;
#endif
#ifndef GAUNTLET_PASSWORDS
#define GAUNTLET_PASSWORDS GAUNTLET_TAS_COMPAT
#endif
#if GAUNTLET_PASSWORDS != 0 && GAUNTLET_PASSWORDS != 1
#error GAUNTLET_PASSWORDS must be 0 or 1
#endif
#if GAUNTLET_TAS_COMPAT && !GAUNTLET_PASSWORDS
#error TAS compatibility requires passwords for original exit selection
#endif
#if GAUNTLET_TAS_COMPAT != 0 && GAUNTLET_TAS_COMPAT != 1
#error GAUNTLET_TAS_COMPAT must be 0 or 1
#endif
#ifndef GAUNTLET_TEST_PRESET
#define GAUNTLET_TEST_PRESET 1
#endif
#define PLAYER_TEST_HEALTH (GAUNTLET_TEST_PRESET?9999:820)
#define PLAYER_TEST_BOMBS (GAUNTLET_TEST_PRESET?9:0)
/* Synthetic stress spawning is a separate profiling build, not NES play. */
#ifndef GAUNTLET_STRESS_TEST
#define GAUNTLET_STRESS_TEST 0
#endif
extern GAME_STATE u8 player_rank,player_notice,player_exit;
extern GAME_STATE u8 player_class;
u8 PlayerClass(u8 who);
void PlayerSetClass(u8 who,u8 hero);
#define PlayerOtherClass() PlayerClass(1)
#define PlayerSetOtherClass(h) PlayerSetClass(1,(h))
extern GAME_STATE u16 room_frames;
extern u16 game_frame;
void LevelFloorFlash(u8 x,u8 y,u8 kind,u8 visible);

typedef struct {u8 x,y,kind,direction,hp,flags;u16 due;} Monster;
typedef char MonsterRecordSize[(sizeof(Monster)==8)?1:-1];
void MonstersInit(void);
void MonstersTick(u16 buttons);
void RankScreen(u16 previous_limit);
void LevelObject(u8 x,u8 y,u8 kind);
void LevelRestore(u8 x,u8 y);
void LevelRestorePart(u8 x,u8 y,u8 mask);
void LevelWallRemoved(u8 x,u8 y);
u8 LevelWallTick(void);
void LevelMonster(u8 x,u8 y,u8 kind,u8 direction);
void LevelMarker(u8 x,u8 y,u8 show);
void PlayerSpritesRestore(void);
void PlayerSpritesDraw(void);
extern GAME_STATE u8 player_enabled,player_x,player_y,player_direction;
extern GAME_STATE u16 player_px,player_py,player_treasure,player_doors;
extern GAME_STATE u8 player_keys,player_bombs,player_transition;
extern GAME_STATE u8 player_pose;
/* Player shots use life as a countdown; demon shots use owner+1 (zero inactive). */
typedef struct {u16 x,y;u8 direction,life;} Shot;
extern Shot shots[4];
#define FIREBALL_BASE 120160UL
#define SACK_BASE 120196UL
#define SACK_UPGRADES 120220UL
#define SACK_ACTIVE 120224UL
#define OTHER_COLD_SPI 129408UL
#define FIREBALL_COUNT 6
#define ENEMY_SHOT_COUNT (FIREBALL_COUNT+4)
#define DEMON_FIREBALL_COUNT 4
void FireballGet(u8 slot,Shot *shot);
extern GAME_STATE u16 player_shots,shot_hits;
extern GAME_STATE u16 player_health,player_moves,player_attacks,player_kills,player_hits;
extern GAME_STATE u8 monster_paused,monster_stress,monster_active,monster_peak;
extern GAME_STATE u8 monster_work_limit,monster_work,monster_cursor;
extern GAME_STATE u16 monster_tick,monster_spawns,monster_moves,monster_contacts;
extern GAME_STATE u16 monster_tiles,monster_tiles_peak,monster_delay_peak;

/* The primary context remains exported for the debugger. Swap selects slot 1..3. */
extern GAME_STATE u8 player_count,player_mask,view_player;
extern u16 player_buttons[4];
void ReadPlayerPads(void);
void PlayerSwap(u8 who);
void PlayerJoin(u8 slot);
/* Set the newly admitted hero after restoring its canonical spawn context. */
void PlayerJoinClass(u8 slot,u8 hero);
/* Nonzero: count pending player bits and return those still waiting.
 * Zero: finalize escaped-player health and password state. */
u8 PlayerResults(u8 pending);
void MonstersSave(void);
void MonstersLoad(void);
u8 PlayerHurt(void);

/* World-row reads split at the horizontal seam. */
void ReadWorldRow(u16 base,u16 cell,u8 *dst,u8 n);

#define PASSWORD_SPI 120196UL
extern u8 password_key[4];

/* Synchronized dragon destruction phase; zero during ordinary play. */
extern u8 dragon_scene;
