#pragma once
#include <stdint.h>
/* Native actor state is ordinary SRAM in direct builds; all allocated RAM tiles
 * remain available to the compositor. */
extern uint8_t arcade_game_state[54];
enum { G_X,G_Y,G_DIR,G_PREVIOUS,G_CLOCK,G_FLAGS,G_ANIM,G_ROUND,G_DUG,
       G_SCORE_LO,G_SCORE_HI,G_QUAD_LO,G_QUAD_HI,G_TIME_0,G_TIME_1,G_TIME_2,G_TIME_3,
       G_SOUND_EVENTS,G_ROCK_KILLS,G_PAUSED,G_LOGIC_TICKS_LO,G_LOGIC_TICKS_HI,G_CRUSH_DELAY,G_CRUSHING,G_STATUS,
       G_RANDOM_LO,G_RANDOM_HI,G_ENEMY_PHASE,G_ENEMY_SPEED,G_ENEMY_SPEEDS,
       G_ESCAPE=35,G_ENEMY_TURBO,G_ENEMY_TURNS,G_ENEMY_ANIM=45,G_DIFFICULTY=53 };
/* Compact native actor subset. Direction/target X and candidate/target Y
 * share bytes exactly as in the arcade actor structure. */
enum { E_STATE,E_FLAGS,E_CONTROL,E_X,E_Y,E_RANGE,E_CLOCK,E_TIMER,E_SPRITE,E_DIR,E_TARGET_Y,E_SIZE };
extern uint8_t arcade_enemies[8*E_SIZE];
/* Range occupies spare control bits; the former range byte stores flags2. */
static inline uint8_t ArcadeEnemyRange(const uint8_t*e){return e[E_CONTROL]&3u;}
static inline void ArcadeEnemySetRange(uint8_t*e,uint8_t range){e[E_CONTROL]=(e[E_CONTROL]&252u)|(range&3u);}
static inline uint8_t ArcadeEnemyControl(const uint8_t*e){return e[E_CONTROL]&248u;}
#define E_FLAGS2 E_RANGE
extern uint8_t arcade_inflate[8];
enum { H_TETHER=2,H_PUMP_POSE=4,H_AUTO=8,H_POP=16 };
#define H_TIMER G_LOGIC_TICKS_LO
#define H_CANCEL G_LOGIC_TICKS_HI
#define H_COUNTER G_CRUSH_DELAY
static inline uint8_t ArcadeHook(void){return arcade_game_state[G_ROCK_KILLS]>>4;}
static inline uint8_t ArcadeShotDirection(void){return arcade_game_state[G_CRUSHING]>>5;}
static inline uint8_t ArcadeCombatFlags(void){return arcade_game_state[G_CRUSHING]&30u;}
uint8_t ArcadeEnemyNative(const uint8_t*e,uint8_t field);
void ArcadeCombatInit(void);
void ArcadeCombatPlayer(uint8_t direction,uint8_t held);
void ArcadeHarpoonFrame(uint8_t buttons);
void ArcadeHarpoonReset(void);
void ArcadeHarpoonClearCable(void);
uint8_t ArcadeHarpoonCoordinate(uint8_t segment,uint8_t vertical);
uint8_t ArcadeHarpoonDirt(void);
uint8_t ArcadeHarpoonHit(uint8_t x,uint8_t y,uint8_t mx,uint8_t my,uint8_t dir,uint8_t large);
void ArcadePumpAdvance(void);
/* Shared native score words: prefix X/Y, trailing X/Y, prefix code. */
extern uint8_t arcade_popup[5];
/* Separate native rock score words: prefix X/Y and code; tail is X+16. */
extern uint8_t arcade_rock_popup[3];
void ArcadePopupClear(void);
void ArcadeEnemyInflationSprite(uint8_t slot);
void ArcadeEnemyDeflate(uint8_t slot);
uint8_t ArcadeDifficultyStep(void);
void ArcadeAddScore(uint16_t units);
void ArcadeRockAward(uint8_t count);
uint32_t ArcadeScore(void);
/* Death phase, native $861C timer, reserve lives and native $864A hit cause.
 * Cause bit 7 is reserved for isolated emulator regressions. */
extern uint8_t arcade_life[4];
enum { L_PHASE,L_TIMER,L_RESERVES,L_CAUSE };
enum { LIFE_ACTIVE,LIFE_POST,LIFE_RESTAGE,LIFE_SPAWN,LIFE_READY_SETUP,LIFE_READY,LIFE_GAME_OVER,LIFE_FINISHED };
void ArcadeLifeInit(void);
void ArcadePlayerContact(void);
void ArcadePlayerFireHit(uint8_t x,uint8_t y);
uint8_t ArcadeLifeFrame(uint8_t gameover_sound_busy);
uint8_t ArcadeGameOverTextVisible(void);
void ArcadeLifeSound(uint8_t id);
void ArcadeLifeScoreChanged(void);
void ArcadeLifeLivesChanged(void);
extern uint8_t arcade_progress[4];
enum { P_FLAGS,P_ESCAPE_TIMER,P_CLOCK_LO,P_CLOCK_HI };
enum { P_BONUS_FIRST=1,P_BONUS_SECOND=2,P_DIRT_HALF=4,P_EXIT_REQUEST=8,P_EXIT_OPEN=16,P_ROUND_WAIT=32,P_ROUND_LOAD=64,P_ISOLATED=128 };
void ArcadeProgressInit(void);
void ArcadeProgressRespawn(void);
void ArcadeBonusFrame(void);
void ArcadeDirtScore(void);
void ArcadeRoundTimers(void);
void ArcadeEscapeFrame(void);
uint8_t ArcadeRoundClear(uint8_t bonus_sound_busy);
uint8_t ArcadeRoundWait(uint8_t clear_sound_busy);
void ArcadeLoadNextRound(void);
extern uint8_t arcade_fruit[5];
enum { F_DROPS,F_CLOCK_LO,F_CLOCK_HI,F_REMAIN,F_STATE };
enum { F_ROCK=1,F_AWARD=2,F_MONSTER_POPUP=4,F_POPUP=64,F_VISIBLE=128 };
void ArcadeFruitInit(void);
void ArcadeFruitFrame(void);
void ArcadeFruitScore(void);
uint8_t ArcadeFruitIndex(void);
uint16_t ArcadeFruitValue(void);
extern uint8_t arcade_intro;
void ArcadeIntroStart(void);
void ArcadeHudInit(void);
void ArcadeHudRound(void);
void ArcadeBoot(void);
enum { FRONT_CONTINUE=4,FRONT_BOOT=8,FRONT_ENTRANCE=16,FRONT_TUTORIAL=32,FRONT_DEMO=64,FRONT_TITLE=128 };
extern uint8_t arcade_demo[3];
uint32_t ArcadeHighScore(void);
void ArcadeTitleInit(void);
uint8_t ArcadeTitleTick(void);
void ArcadeContinueInit(void);
uint8_t ArcadeContinueTick(void);
void ArcadeDemoInit(uint8_t alternate);
uint8_t ArcadeDemoStep(void);
uint8_t ArcadeDemoCommand(void);
uint8_t ArcadeDemoFinished(void);
void ArcadeTutorialInit(void);
uint8_t ArcadeTutorialStep(void);
void ArcadeEntranceInit(void);
uint8_t ArcadeEntranceStep(void);
enum { SOUND_SHOT=8,SOUND_PUMP=16,SOUND_POP=32 };
/* Six scheduled rock slots (native slots 1..6), three bytes each.
 * Low Y bits store the sprite code; status bit 5 stores the hit latch. */
extern uint8_t arcade_rocks[18];
enum { ROCK_SOUND_CRUSH=1,ROCK_SOUND_IMPACT=2,ROCK_SOUND_FALL=4 };
void ArcadeRocksInit(void);
void ArcadeRocksFrame(void);
void ArcadeRockStep(uint8_t slot);
uint8_t ArcadeRockX(uint8_t slot);
uint8_t ArcadeRockY(uint8_t slot);
uint8_t ArcadeRockFlags(uint8_t slot);
uint8_t ArcadeRockHit(uint8_t slot);
uint8_t ArcadeRockTimer(uint8_t slot);
uint8_t ArcadeRockSprite(uint8_t slot);
void ArcadeRockSet(uint8_t slot,uint8_t y,uint8_t flags,uint8_t hit,uint8_t timer,uint8_t sprite);
void ArcadeEnemiesInit(void);
void ArcadeEnemyDifficulty(uint8_t difficulty);
void ArcadeEnemyStep(uint8_t slot);
void ArcadeEnemyUpdate(uint8_t slot);
void ArcadeEnemiesFrame(void);
uint8_t ArcadeEnemyWalkable(uint8_t x,uint8_t y,uint8_t direction);
uint8_t ArcadeEnemyFireLength(uint8_t slot);
void ArcadeEnemyFireTick(uint8_t *enemy);
uint8_t ArcadeReadTile(uint16_t address);
void ArcadeWriteTile(uint16_t address,uint8_t code);
uint16_t ArcadeScreenCell(uint16_t address);
uint8_t ArcadeRoundIndex(uint8_t round);
uint8_t ArcadeSpawn(uint8_t rock,uint8_t slot);
void ArcadeInitStage(uint8_t round);
void ArcadePlayerFrame(uint8_t requested);
void ArcadePlayerMoveTwo(void);
uint8_t ArcadeTurnAllowed(uint8_t direction,uint8_t x,uint8_t y);
void ArcadeCarveFront(const uint16_t quad[4],uint8_t direction);
void ArcadeCarveBack(const uint16_t quad[4],uint8_t direction,uint8_t previous,uint8_t reverse);
void ArcadePlayerTerrain(void);
uint8_t ArcadeGameTicks(void);
