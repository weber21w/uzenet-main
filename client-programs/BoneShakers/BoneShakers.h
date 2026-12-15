#ifndef BONESHAKERS_H
#define BONESHAKERS_H

#include <uzebox.h>
#include <stdint.h>
#include <stdbool.h>
#include <avr/pgmspace.h>

#define DISPLAY_WIDTH			128
#define DISPLAY_HEIGHT			64
#define DISPLAY_STRIDE			(DISPLAY_WIDTH / 8)
#define DISPLAY_BUFFER_SIZE		(DISPLAY_STRIDE * DISPLAY_HEIGHT)

#define INPUT_LEFT				1
#define INPUT_RIGHT				2
#define INPUT_UP				4
#define INPUT_DOWN				8
#define INPUT_A					16
#define INPUT_B					32
#define INPUT_START				64
#define INPUT_SELECT			128

#define FIXED_SHIFT				8
#define FIXED_ONE				(1 << FIXED_SHIFT)
#define INT_TO_FIXED(x)			((x) * FIXED_ONE)
#define FIXED_TO_INT(x)			((x) >> FIXED_SHIFT)

#define FIXED_ANGLE_MAX			256
#define FIXED_ANGLE_WRAP(x)		((u8)((x) & 255))
#define FIXED_ANGLE_90			(FIXED_ANGLE_MAX / 4)

#define CAMERA_HEIGHT			(FIXED_ONE / 2)
#define MAP_WIDTH				16
#define MAP_HEIGHT				16
#define NUM_PLAYERS				4
#define TRACK_COUNT				8
#define TOTAL_LAPS				3
#define FINISH_LAP				(TOTAL_LAPS + 1)
#define START_X					3
#define START_Z					7
#define CAMERA_FOLLOW_DISTANCE	(FIXED_ONE / 2)
#define MAX_TURN_VELOCITY		3
#define PLAYER_SIZE				16

#define MAX_ROAD_SPEED			85
#define MAX_STEERING_SPEED		60
#define MAX_SIDE_SPEED			32
#define OFFROAD_THROTTLE_BRAKE	3
#define OFFROAD_COAST_BRAKE		2
#define ZIP_MAX_SPEED			110
#define ZIP_BOOST_TICKS		24
#define ZIP_ACCEL_STEP			3

#define DRAFT_MIN_SPEED          48
#define DRAFT_MIN_DISTANCE       (FIXED_ONE / 2)
#define DRAFT_MAX_DISTANCE       (FIXED_ONE * 3)
#define DRAFT_MAX_SIDE           (FIXED_ONE / 2)
#define DRAFT_HEADING_TOLERANCE  20
#define DRAFT_SPEED_BONUS        7

#define DRIVE_INPUT_THROTTLE      0x01
#define DRIVE_INPUT_POWERSLIDE    0x02
#define POWERSLIDE_ACTIVE_FLAG    0x80
#define POWERSLIDE_RIGHT_FLAG     0x40
#define POWERSLIDE_CHARGE_MASK    0x3f
#define POWERSLIDE_MIN_SPEED      44
#define POWERSLIDE_MAX_SPEED      78
#define POWERSLIDE_MAX_TURN       5
#define POWERSLIDE_SLIP_ANGLE     11
#define POWERSLIDE_MINI_CHARGE    18
#define POWERSLIDE_SUPER_CHARGE   40
#define POWERSLIDE_MINI_TICKS     10
#define POWERSLIDE_SUPER_TICKS    18

#define WEAPON_NONE             0
#define WEAPON_BONE_SHOT        1
#define WEAPON_SKULL_MINE       2
#define WEAPON_HEX              3
#define WEAPON_SHIELD           4
#define WEAPON_PICKUP_COUNT     4
#define WEAPON_PICKUP_RESPAWN   150
#define BATTLE_PICKUP_RESPAWN   120
#define BATTLE_PICKUP_WARNING_TICKS 30
#define WEAPON_SHOT_LIFE        42
#define WEAPON_SHOT_SPEED       180
#define WEAPON_MINE_LIFE        180
#define WEAPON_HIT_BONE_TICKS   18
#define WEAPON_HIT_MINE_TICKS   26
#define WEAPON_HEX_TICKS        45
#define WEAPON_HEX_MAX_SPEED    55
#define WEAPON_SHIELD_TICKS      60
#define WEAPON_STATUS_SHIELD_FLAG 0x80
#define WEAPON_STATUS_TIMER_MASK  0x7f
#define WEAPON_HIT_RECOVERY_TICKS 18
#define WEAPON_MINE_ARM_TICKS    12
#define WEAPON_HIT_RECOVERY_FLAG 0x80
#define WEAPON_HIT_TIMER_MASK    0x7f

#define ZIP_NONE				0
#define ZIP_VERTICAL			1
#define ZIP_HORIZONTAL			2
#define ZIP_DIAG_BACK			3
#define ZIP_DIAG_FORWARD		4

#define TEXTURE_SIZE_BYTES		256
#define BACKGROUND_SIZE			64
#define MAX_PROGRESS_VALUE		61

#define BATTLE_START_BALLOONS    3
#define BATTLE_POP_TICKS          12
#define BATTLE_BUMP_MIN_IMPACT    20
#define BATTLE_BUMP_MAX_IMPACT    40
#define BATTLE_TIME_LIMIT_TICKS   (180U * 30U)
#define BATTLE_HAZARD_COUNT        4
#define BATTLE_HAZARD_CYCLE_MASK   0x7f
#define BATTLE_HAZARD_ACTIVE_TICKS 32
#define BATTLE_HAZARD_WARNING_TICKS 16
#define BATTLE_HAZARD_HIT_TICKS    10
#define BATTLE_HAZARD_MAX_SPEED     24
#define BATTLE_COMBO_WINDOW_TICKS    90
#define BATTLE_COMBO_TIMER_MASK      0x00ffU
#define BATTLE_COMBO_CURRENT_SHIFT   8
#define BATTLE_COMBO_CURRENT_MASK    0x0f00U
#define BATTLE_COMBO_BEST_SHIFT      12
#define BATTLE_COMBO_BEST_MASK       0xf000U
#define BATTLE_BLOCK_BURST_FLAG      0x80
#define BATTLE_BURST_TIMER_MASK      0x7f

#define BATTLE_ARENA_CRANIUM     0
#define BATTLE_ARENA_CLAVICLE    1
#define BATTLE_ARENA_RADIUS      2
#define BATTLE_ARENA_MANDIBLE    3
#define BATTLE_ARENA_STERNUM     4
#define BATTLE_ARENA_SCAPULA     5
#define BATTLE_ARENA_FEMUR       6
#define BATTLE_ARENA_TIBIA       7
#define BATTLE_ARENA_COUNT       8

/* Racer-name rendering is intentionally character-based. The normal build
 * keeps fallback names in flash and consumes no name buffer SRAM. A future
 * UzeNet build can define BONESHAKERS_UZENET_NAMES and provide these two
 * functions; the provider may read room names directly from SPI RAM. */
#define RACER_NAME_MAX_CHARS      12
#ifdef BONESHAKERS_UZENET_NAMES
bool BoneShakersUzeNetRoomNameAvailable(u8 racer);
char BoneShakersUzeNetRoomNameChar(u8 racer,u8 index);
#endif

typedef enum
{
	MESSAGE_NONE = 0,
	MESSAGE_READY,
	MESSAGE_SET,
	MESSAGE_GO,
	MESSAGE_LAP2,
	MESSAGE_LAP3,
	MESSAGE_WRONG_WAY,
	MESSAGE_FIRST_PLACE,
	MESSAGE_SECOND_PLACE,
	MESSAGE_THIRD_PLACE,
	MESSAGE_FOURTH_PLACE,
	MESSAGE_HIT,
	MESSAGE_HEXED,
	MESSAGE_GOTCHA,
	MESSAGE_SHIELD,
	MESSAGE_BLOCKED,
	MESSAGE_FINISH,
	MESSAGE_OUT,
	MESSAGE_TRAP,
	MESSAGE_REVENGE
} MessageType;

typedef enum
{
	GAMESTATE_TITLE = 0,
	GAMESTATE_MULTIPLAYER,
	GAMESTATE_ONLINE_CONNECT,
	GAMESTATE_TRACK_SELECT,
	GAMESTATE_LINK_CONNECT,
	GAMESTATE_PRE_RACE,
	GAMESTATE_BEGIN,
	GAMESTATE_PLAY,
	GAMESTATE_FINISHED,
	GAMESTATE_RACE_RESULTS,
	GAMESTATE_RACE_STATS,
	GAMESTATE_BATTLE_RESULTS,
	GAMESTATE_BATTLE_STATS,
	GAMESTATE_GP_STANDINGS,
	GAMESTATE_GP_COMPLETE,
	GAMESTATE_LINK_LOST
} GameState;

typedef struct
{
	s16 x;
	s16 z;
	s16 oldX;
	s16 oldZ;
	u8 angle;
	s8 steering;
	s8 turnVelocity;
	s8 speed;
	s8 acceleration;
	s16 drawX;
	s16 drawY;
	u8 frame;
	u8 zipBoost;
	u8 powerSlide;
	u8 weapon;
	u8 weaponFireHeld;
	u8 weaponFireRequest;
	u8 hitTimer;
	u8 hexTimer;
	u8 lap;
	u8 lapProgress;
	u8 rank;
	s8 endingRank;
	u16 finishTime;
} Player;

void BoneShakersInit(void);
void BoneShakersTick(void);

#endif
