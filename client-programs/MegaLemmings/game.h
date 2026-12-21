#ifndef MEGALEMMINGS_GAME_H
#define MEGALEMMINGS_GAME_H

#ifdef MEGALEMMINGS_HOST
#include <stdint.h>
#include <stdbool.h>
typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t s16;
typedef uint32_t u32;
#else
#include <uzebox.h>
#endif

#include "megalemmings_config.h"

enum {
    LEM_UNUSED=0,
    LEM_WALKER,
    LEM_FALLER,
    LEM_DIGGER,
    LEM_BASHER,
    LEM_BUILDER,
    LEM_MINER,
    LEM_BLOCKER,
    LEM_CLIMBER,
    LEM_FLINGER,
    LEM_DROWNER,
    LEM_BURNER,
    LEM_PLATFORMER,
    LEM_CUBER,
    LEM_BATTER,
    /* Pass 59: preserve Lix's distinct hoist state without growing the packed
     * 4-bit state field; value 15 was unused. */
    LEM_ASCENDER
};

enum {
    SKILL_CLIMBER=0,
    SKILL_FLOATER,
    SKILL_BOMBER,
    SKILL_BLOCKER,
    SKILL_BUILDER,
    SKILL_BASHER,
    SKILL_MINER,
    SKILL_DIGGER,
    /* Lix adds six assignable skills to the classic eight. Stunner/Burner
     * are states, not HUD skills. */
    SKILL_WALKER,
    SKILL_JUMPER,
    SKILL_RUNNER,
    SKILL_PLATFORMER,
    SKILL_BATTER,
    SKILL_CUBER,
    SKILL_COUNT
};

enum {
    LEM_FLAG_CLIMBER=0x01,
    LEM_FLAG_FLOATER=0x02,
    LEM_FLAG_BOMBER=0x04,
    /* Pass 65: Pass 59 made the old Basher-pending bit obsolete. Reuse that
     * fourth packed flag for Platformer's Shrugger2 stand-up phase; flags is a
     * four-bit field, so the previous 0x10 definition could never persist. */
    LEM_FLAG_SHRUGGER2=0x08
};


enum {
    GAME_LOAD_ERROR_NONE=0,
    GAME_LOAD_ERROR_SELECTOR,
    GAME_LOAD_ERROR_META,
    GAME_LOAD_ERROR_PALETTE,
    GAME_LOAD_ERROR_WORLD,
    GAME_LOAD_ERROR_SOLUTION
};

enum {
    GAME_TITLE=0,
    GAME_LEVEL_SELECT,
    GAME_LOADING,
    GAME_PLAY,
    GAME_MENU,
    GAME_WON,
    GAME_FAILED,
    GAME_LINK_RESULT
};

/* Per-lemming state is deliberately bit-packed: state needs four bits,
 * direction only stores -1/+1, animation frame is modulo four, and the
 * permanent/action flags use four bits. This cuts LemState from 12 to 10
 * bytes without changing the public field names or gameplay semantics. */
typedef struct __attribute__((packed)) LemState {
    s16 x;
    s16 y;
    u8 state:4;
    s8 dir:2;
    u8 frame:2;
    u8 flags:4;
    u8 fallSpeed;
    u8 fallen;
    u8 timer;
    u8 work;
} LemState;
typedef char UzelemLemStateSizeCheck[(sizeof(LemState)==10u)?1:-1];

void Game_Init(void);
void Game_Reset(void);
void Game_HandleInput(void);
void Game_Draw(void);
void Game_AfterPublish(void);
void Game_DisplayFieldsElapsed(u16 fields);

u16 Game_CameraX(void);
u16 Game_CameraY(void);
u8 Game_Spawned(void);
u8 Game_Saved(void);
u8 Game_Dead(void);
u8 Game_Paused(void);
s8 Game_Selected(void);
u8 Game_CurrentSkill(void);
u8 Game_ReleaseRate(void);
u8 Game_ReleaseTicks(void);
u8 Game_SpeedMode(void);
u16 Game_TimeRemaining(void);
u8 Game_SkillRemaining(u8 skill);
u8 Game_LinkScore(u8 player);
u8 Game_WorldLoadPending(void);
u8 Game_SolutionRequested(void);
u8 Game_SolutionActive(void);
void Game_CancelSolution(void);
/* Pass 42 selector-directory staging. Main performs the bulk copy only after a
 * loading frame is visible and while it owns the long SPI reservation. */
u8 Game_SelectorLoadPending(void);
u8 Game_LoadSelectorCache(void);
u16 Game_LevelIndex(void);
u16 Game_LevelWidth(void);
u16 Game_LevelHeight(void);
u8 Game_LevelWrap(void);
u8 Game_Mode(void);
/* Temporary 240-byte game-work union. It may be borrowed only while a level is
 * loading; Game_AcknowledgeWorldLoad() reinitializes it before gameplay. */
u8 *Game_LoadScratch(void);
u8 Game_LoadScratchBytes(void);
void Game_AcknowledgeWorldLoad(void);
void Game_ReportLoadError(u8 reason);
const LemState *Game_Lem(u8 i);

#ifdef MEGALEMMINGS_HOST
void Game_HostSetCamera(u16 x,u16 y);
u16 Game_HostSelectorCompleted(void);
u8 Game_HostLoadingError(void);
void Game_HostEnterSelector(void);
void Game_HostPhysicsTick(void);
void Game_HostSetLem(u8 i,s16 x,s16 y,s8 dir,u8 state);
void Game_HostSetLemDynamics(u8 i,u8 fallSpeed,u8 fallen,u8 work,u8 flags,u8 timer);
u8 Game_HostAssignSkill(u8 i,u8 skill);
u8 Game_HostTryAssignSkill(u8 i,u8 skill);
void Game_HostRequestLevel(u16 level);
void Game_HostRequestSolution(u16 level);
void Game_HostSetCounts(u8 spawnedCount,u8 savedCount,u8 deadCount);
void Game_HostSetVisualClock(u8 clock);
void Game_HostSetSkillCount(u8 skill,u8 count);
void Game_HostSetTimer(u16 seconds);
void Game_HostResetPerf(void);
u32 Game_HostBlockerFullScans(void);
u32 Game_HostDrawStateBuilds(void);
u8 Game_HostActiveSlotLimit(void);
void Game_HostReplaySpawnInterval(u8 ticks);
void Game_HostReplayNuke(void);

typedef struct GameHostReplayEvent {
    u16 tick;
    u8 op;
    u8 arg;
} GameHostReplayEvent;
void Game_HostReplaySet(const GameHostReplayEvent *events,u16 count);
u8 Game_HostReplayFailed(void);
u16 Game_HostReplayTick(void);
#endif

#endif
