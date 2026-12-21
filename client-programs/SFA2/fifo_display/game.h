/* Combat runtime using recovered SNES tables alongside prototype arena,
 * AI and round rules. Recovery scope is documented in README. */
#ifndef SFA2_GAME_H
#define SFA2_GAME_H
#if defined(__AVR__) && SFA2_ASM_STEP_FIGHTER
#define SFA2_STEP_FIGHTER 1
#else
#define SFA2_STEP_FIGHTER 0
#endif
#if defined(__AVR__) && SFA2_ASM_STEP_FINISH
#define SFA2_STEP_FINISH 1
#else
#define SFA2_STEP_FINISH 0
#endif
#if defined(__AVR__) && SFA2_ASM_STEP_PREPARE
#define SFA2_STEP_PREPARE 1
#else
#define SFA2_STEP_PREPARE 0
#endif
#if defined(__AVR__) && SFA2_ASM_GAME_SCHEDULER
#define SFA2_GAME_SCHEDULER 1
#define SCHEDULER_LOCAL
#else
#define SFA2_GAME_SCHEDULER 0
#define SCHEDULER_LOCAL static
#endif
#if defined(__AVR__) && SFA2_ASM_THROWS
#define SFA2_THROWS 1
#else
#define SFA2_THROWS 0
#endif
#if defined(__AVR__) && SFA2_ASM_HIT_RESOLUTION
#define SFA2_HIT_RESOLUTION 1
#else
#define SFA2_HIT_RESOLUTION 0
#endif
#if defined(__AVR__) && SFA2_ASM_COMBAT_SUPPORT
#define SFA2_COMBAT_SUPPORT 1
#else
#define SFA2_COMBAT_SUPPORT 0
#endif
#if defined(__AVR__) && SFA2_ASM_SEQUENCE_EXEC
#define SFA2_SEQUENCE_EXEC 1
#else
#define SFA2_SEQUENCE_EXEC 0
#endif
#if defined(__AVR__) && SFA2_ASM_COMMANDS
#define SFA2_COMMANDS 1
#else
#define SFA2_COMMANDS 0
#endif
#if defined(__AVR__) && SFA2_ASM_GAME_CORE
#define SFA2_GAME_CORE 1
#define CORE_DATA extern
#define CORE_LOCAL extern
#else
#define SFA2_GAME_CORE 0
#define CORE_DATA
#define CORE_LOCAL static
#endif
#include <stdint.h>
#include "voice_events.h"
#include "original_motion.h"
#include "pose_counts.h"
#include "fighter_registry.h"
#include "air_moves.h"
#include "reactions.h"
enum {G_IDLE,G_WALK,G_PUNCH,G_KICK,G_JUMP,G_HIT,G_BLOCK,G_KO,G_FIREBALL,G_UPPERCUT,G_CROUCH,G_CROUCH_PUNCH,G_CROUCH_KICK,G_CROUCH_BLOCK,G_FALL,G_DOWNED,G_RISE,G_TATSU,G_AIR_TATSU,G_SUPER,G_THROW,G_THROWN,G_DIZZY,G_KEN_ROLL};
/* Physical SNES pad layout; the engine's historical B/Y/A/X names below
 * denote LP/MP/LK/MK. Convert once at the hardware input boundary. */
#ifdef __AVR__
uint16_t GameController(uint16_t pad);
#else
static inline uint16_t GameController(uint16_t pad){
    return (pad & ~(uint16_t)(1|2|256|512)) |
        ((pad&2)>>1) | ((pad&512)>>8) | ((pad&1)<<8) | ((pad&256)<<1);
}
#endif
extern uint8_t game_seconds;
extern uint8_t game_display_wins[2]; /* Award appears when the victory pose starts. */
enum {G_B=1,G_Y=2,G_SELECT=4,G_START=8,G_UP=16,G_DOWN=32,G_LEFT=64,G_RIGHT=128,G_A=256,G_X=512,G_L=1024,G_R=2048};
/* Internal GameStep command source. GameTickPair rejects this reserved bit
 * from both human controllers, including replayed network inputs. */
enum {G_CPU_COMMAND=0x8000};
enum {G_MAX_HP=144,G_MAX_SUPER=144};
typedef struct {int16_t x;uint8_t active,face,life;} Projectile;
typedef struct {OriginalMotion qcf,dp;uint8_t random;} Motion;
typedef struct {
    int16_t x;
    uint8_t state,age,face,hp,lift,air_attack,hit_done,wins;
} Fighter;
typedef struct {
    Fighter fighter[2];
    uint16_t tick,previous[2];
    uint8_t round_delay,match_over,random;
    Projectile projectile[2];
    Motion motion[2];
    int8_t jump_dx[2];
    uint8_t hitstop,pending_special[2];
    uint8_t normal_move[2];
    uint8_t combo_hits[2],damage_random;
    uint8_t pending_normal[2]; /* Selected move + 1; initialized next unfrozen update. */
    uint8_t special_strength[2];
    OriginalMotion qcb[2];
    uint8_t shot_fraction[2],shot_strength[2];
    uint8_t special_contacts[2],knockdown_ticks[2];
    uint8_t special_push[2],push_fraction[2],push_age[2],special_hurt[2];
    AirMotion air[2];
    uint8_t juggle_hits[2];
    ReactionMotion reaction[2];
    uint8_t air_guard[2],hit_age[2],super[2];
    uint8_t dizzy[2],dizzy_timer[2],dizzy_threshold[2],dizzy_pending,throw_flags;
} Game;
/* Layout consumed by the hand-written event scheduler. */
typedef char AudioFighterLayout[(sizeof(Fighter)==10 && offsetof(Fighter,hp)==5 && offsetof(Fighter,wins)==9)?1:-1];
typedef char AudioGameLayout[(offsetof(Game,round_delay)==26 && offsetof(Game,match_over)==27)?1:-1];
extern Game game;
extern uint8_t game_opponent; /* Ladder: 0 Ken, 1 Sagat, 2 Ryu. */
extern uint8_t game_player; /* Roster: 0 Ryu, 1 Ken, 2 Sagat. */
extern uint8_t game_menu,game_campaign;
extern uint16_t game_prefight;
extern uint8_t game_fight_voice;
uint8_t GameRoundBanner(void);
void GameOpenSelect(void);
void GameOpenTitle(void);
void GameReset(void);
void GameStartFight(void);
void GameTick(uint16_t player);
void GameTickPair(uint16_t player,uint16_t second);
/* One-tick menu sound: 0 none, 1 cursor, 2 confirmation. Not simulation state. */
extern uint8_t game_gui_sound;
extern uint8_t game_mode,game_difficulty,game_title_choice,game_pause,game_select_slot;
/* Foreground scheduling hint only; GameStep always consumes the input tick. */
extern uint8_t game_cpu_defer;
/* Exposed separately for deterministic combat tests and future player two. */
void GameStep(uint16_t player,uint16_t opponent);
uint16_t GamePose(uint8_t fighter);
uint8_t GameSuperPause(void);
uint8_t GameShotHeight(uint8_t slot);
#if SFA2_ROLLBACK
void GameRollbackState(uint8_t slot,uint8_t restore);
void GameRollbackClearEvents(void);
void GameRollbackTransfer(uint16_t address,void *data,uint8_t bytes,uint8_t restore);
uint32_t GameNetworkState(uint8_t reset);
#endif
#endif
