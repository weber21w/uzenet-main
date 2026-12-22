#include "joust7800_flash.h"
#include "joust7800_game.h"
#include "joust7800_consts.h"
#include "joust7800_ram.h"
#include "joust7800_tables.h"

static u8 abs_diff_u8(u8 a, u8 b)
{
	u8 v = (u8)(a - b);
	if((v & 0x80u) != 0u){
		v = (u8)((v ^ 0xFFu) + 1u);
	}
	return v;
}

#define HUNTER_RIDER_Y_OFFSET 0x06u
#define HUNTER_SLIDE_EVENT_TIMER_RELOAD 0x0Au
#define HUNTER_SLIDE_CHARGE_TIMER_RELOAD 0x04u
#define HUNTER_SLIDE_CLOSE_X_THRESHOLD 0x03u
#define HUNTER_SEEKING_UPWARD_YVEL_HI 0xFFu
#define HUNTER_SEEKING_UPWARD_YVEL_LO_MIN 0x80u
#define HUNTER_SEEKING_DOWNWARD_YVEL_HI 0x01u

#define BIRD_ALTITUDE_LOW_BAND_Y 0x94u
#define BIRD_ALTITUDE_MID_BAND_Y 0x52u
#define BIRD_ALTITUDE_HIGH_BAND_Y 0x15u
#define BIRD_ALTITUDE_BAND_SNAP_THRESHOLD 0x02u

#define AI_PROXIMITY_EGG_OR_RIDER_FIRST_SLOT 0x0Du
#define AI_PROXIMITY_EGG_RIDER_TOP_PROBE_SUBTRAHEND 0xF2u
#define AI_PROXIMITY_OBJECT_TOP_PROBE_SUBTRAHEND 0x02u
#define AI_PROXIMITY_EGG_RIDER_BAND_HEIGHT 0x02u
#define AI_PROXIMITY_OBJECT_BAND_HEIGHT 0x06u
#define AI_PROXIMITY_BASE_TARGET_ABOVE 0x00u
#define AI_PROXIMITY_BASE_TARGET_LEVEL 0x04u
#define AI_PROXIMITY_BASE_TARGET_BELOW 0x08u
#define AI_PROXIMITY_STATIONARY_VELOCITY_BIAS 0x01u
#define AI_PROXIMITY_MOVING_VELOCITY_BIAS 0x02u

#define AI_TARGET_INVALID_INDEX 0xFFu
#define AI_TARGET_FIRST_NONPLAYER_SLOT 0x18u
#define AI_TARGET_LAST_NONPLAYER_SLOT 0x02u
#define AI_TARGET_FIRST_PLAYER_SLOT 0x01u
#define AI_TARGET_LAST_PLAYER_SLOT 0x00u
#define AI_PLAYER_OBJECT_COUNT 0x02u
#define AI_TIMER_EXPIRED_HI_MASK 0x80u
#define AI_TIMER_LOW_BORROW_VALUE 0xFFu
#define BIRD_TURN_TIMER_EXPIRED_HI_MASK 0x80u
#define BIRD_TURN_TIMER_LOW_BORROW_VALUE 0xFFu
#define BIRD_TURN_RANDOM_LOW_MASK 0x0Fu


#define BIRD_LOWER_ARENA_EVENT_TIMER_CLEAR_Y 0xA2u
#define BIRD_LOWER_ARENA_SOFT_DIVE_GUARD_Y 0x92u
#define BIRD_LOWER_ARENA_HARD_DIVE_GUARD_Y 0x88u
#define BIRD_LOWER_ARENA_SOFT_DIVE_MIN_YVEL_HI 0x01u
#define BIRD_LOWER_ARENA_HARD_DIVE_MIN_YVEL_HI 0x02u
#define BIRD_LOWER_ARENA_NO_DIVE_GUARD 0xFFu

#define BIRD_SPAWN_PROGRESS_LEVEL_CAP 0x40u
#define BIRD_SPAWN_TIMER_BUCKET_SHIFT 0x02u
#define BIRD_SPAWN_TURN_TIMER_VALID_TYPE_COUNT 0x03u
#define BIRD_SPAWN_TURN_TIMER_BUCKET_MAX 0x03u
#define BIRD_SPAWN_AI_TIMER_BUCKET_MAX 0x07u
#define BIRD_SPAWN_TIMER_INVALID_INDEX 0xFFu
#define BIRD_SPAWN_AI_MODE_SENTINEL 0x7Fu

#define BIRD_PHYSICS_VALID_TYPE_COUNT 0x05u
#define BIRD_PHYSICS_INVALID_INDEX 0xFFu
#define BIRD_PHYSICS_EARLY_LEVEL_CUTOFF 0x02u
#define BIRD_PHYSICS_EARLY_FAST_TYPE_COUNT 0x03u
#define BIRD_PHYSICS_LATER_FAST_TYPE_COUNT 0x04u
#define BIRD_PHYSICS_MAX_EARLY_BEGINNER_FAST 0x03u
#define BIRD_PHYSICS_MAX_EARLY_BEGINNER_SLOW 0x02u
#define BIRD_PHYSICS_MAX_EARLY_ADVANCED_FAST 0x02u
#define BIRD_PHYSICS_MAX_EARLY_ADVANCED_SLOW 0x01u
#define BIRD_PHYSICS_MAX_LATER_BEGINNER_FAST 0x02u
#define BIRD_PHYSICS_MAX_LATER_BEGINNER_SLOW 0x01u
#define BIRD_PHYSICS_MAX_LATER_ADVANCED_FAST 0x01u
#define BIRD_PHYSICS_MAX_LATER_ADVANCED_SLOW 0x00u
#define BIRD_PHYSICS_MIN_EARLY_BEGINNER_FAST 0x07u
#define BIRD_PHYSICS_MIN_EARLY_BEGINNER_SLOW 0x08u
#define BIRD_PHYSICS_MIN_EARLY_ADVANCED_FAST 0x08u
#define BIRD_PHYSICS_MIN_EARLY_ADVANCED_SLOW 0x09u
#define BIRD_PHYSICS_MIN_LATER_BEGINNER_FAST 0x08u
#define BIRD_PHYSICS_MIN_LATER_BEGINNER_SLOW 0x09u
#define BIRD_PHYSICS_MIN_LATER_ADVANCED_FAST 0x09u
#define BIRD_PHYSICS_MIN_LATER_ADVANCED_SLOW 0x0Au

#define AI_ACTION_VALID_BIRD_TYPE_COUNT 0x05u
#define AI_ACTION_INVALID_TIMER 0xFFu
#define AI_ACTION_PASSIVE_MODE 0x00u

#define TROLL_MINIMUM_GRAB_BASE_Y 0xAEu
#define TROLL_MINIMUM_TARGET_Y_OFFSET 0x18u
#define TROLL_PULL_BASE_VELOCITY 0x0Au
#define TROLL_PULL_DIFFICULTY_BONUS_COUNT 0x02u
#define TROLL_PULL_LEVEL_DIFFICULTY_SHIFT 0x01u
#define ENEMY_AI_TARGET_DELAY_SIGN_MASK 0x80u
#define ENEMY_AI_TARGET_DELAY_INVERT_MASK 0xFFu

u8 GetHunterRiderYOffset(void)
{
	return HUNTER_RIDER_Y_OFFSET;
}

u8 GetHunterSlideEventTimerReload(void)
{
	return HUNTER_SLIDE_EVENT_TIMER_RELOAD;
}

u8 GetHunterSlideChargeTimerReload(void)
{
	return HUNTER_SLIDE_CHARGE_TIMER_RELOAD;
}

u8 GetHunterSlideCloseXThreshold(void)
{
	return HUNTER_SLIDE_CLOSE_X_THRESHOLD;
}

bool HunterIsVerticallyAlignedWithRider(u8 hunter_y, u8 rider_y)
{
	return (u8)(rider_y - HUNTER_RIDER_Y_OFFSET) >= hunter_y;
}

bool HunterIsCloseEnoughToPrepareSlide(u8 hunter_x, u8 rider_x)
{
	return abs_diff_u8(rider_x, hunter_x) < HUNTER_SLIDE_CLOSE_X_THRESHOLD;
}

u8 GetHunterSeekingUpwardYVelocityHi(void)
{
	return HUNTER_SEEKING_UPWARD_YVEL_HI;
}

u8 GetHunterSeekingUpwardYVelocityLoMinimum(void)
{
	return HUNTER_SEEKING_UPWARD_YVEL_LO_MIN;
}

u8 GetHunterSeekingDownwardYVelocityHi(void)
{
	return HUNTER_SEEKING_DOWNWARD_YVEL_HI;
}

bool HunterSeekingYVelocityIsUpward(u8 y_velocity_hi)
{
	return (y_velocity_hi & 0x80u) != 0u;
}

bool HunterSeekingYVelocityLoNeedsUpwardClamp(u8 y_velocity_lo)
{
	return (y_velocity_lo & 0x80u) == 0u;
}

u8 GetBirdAltitudeLowBandY(void)
{
	return BIRD_ALTITUDE_LOW_BAND_Y;
}

u8 GetBirdAltitudeMidBandY(void)
{
	return BIRD_ALTITUDE_MID_BAND_Y;
}

u8 GetBirdAltitudeHighBandY(void)
{
	return BIRD_ALTITUDE_HIGH_BAND_Y;
}

u8 GetBirdAltitudeBandSnapThreshold(void)
{
	return BIRD_ALTITUDE_BAND_SNAP_THRESHOLD;
}

bool BirdAltitudeIsNearBand(u8 bird_y, u8 band_y)
{
	return abs_diff_u8(bird_y, band_y) < BIRD_ALTITUDE_BAND_SNAP_THRESHOLD;
}


bool AIProximityTargetUsesEggRiderBand(u8 target_index)
{
	return target_index >= AI_PROXIMITY_EGG_OR_RIDER_FIRST_SLOT;
}

u8 GetAIProximityEggOrRiderFirstSlot(void)
{
	return AI_PROXIMITY_EGG_OR_RIDER_FIRST_SLOT;
}

u8 GetAIProximityTopProbeSubtrahend(u8 target_index)
{
	return AIProximityTargetUsesEggRiderBand(target_index) ?
		AI_PROXIMITY_EGG_RIDER_TOP_PROBE_SUBTRAHEND :
		AI_PROXIMITY_OBJECT_TOP_PROBE_SUBTRAHEND;
}

u8 GetAIProximityBandHeight(u8 target_index)
{
	return AIProximityTargetUsesEggRiderBand(target_index) ?
		AI_PROXIMITY_EGG_RIDER_BAND_HEIGHT :
		AI_PROXIMITY_OBJECT_BAND_HEIGHT;
}

u8 GetAIProximityTargetAboveBaseIndex(void)
{
	return AI_PROXIMITY_BASE_TARGET_ABOVE;
}

u8 GetAIProximityTargetLevelBaseIndex(void)
{
	return AI_PROXIMITY_BASE_TARGET_LEVEL;
}

u8 GetAIProximityTargetBelowBaseIndex(void)
{
	return AI_PROXIMITY_BASE_TARGET_BELOW;
}

u8 GetAIProximityVelocityBias(u8 y_velocity_hi)
{
	return (y_velocity_hi == 0u || y_velocity_hi == 0xFFu) ?
		AI_PROXIMITY_STATIONARY_VELOCITY_BIAS :
		AI_PROXIMITY_MOVING_VELOCITY_BIAS;
}

u8 BuildAIProximityIndex(u8 base_index, u8 y_velocity_hi)
{
	return (u8)(base_index + GetAIProximityVelocityBias(y_velocity_hi));
}




u8 GetAITargetInvalidIndex(void)
{
	return AI_TARGET_INVALID_INDEX;
}

bool AISeekerIsPlayerObject(u8 seeker_index)
{
	return seeker_index < AI_PLAYER_OBJECT_COUNT;
}

u8 GetAITargetScanStartIndex(u8 seeker_index)
{
	return AISeekerIsPlayerObject(seeker_index) ?
		AI_TARGET_FIRST_NONPLAYER_SLOT :
		AI_TARGET_FIRST_PLAYER_SLOT;
}

u8 GetAITargetScanStopIndex(u8 seeker_index)
{
	return AISeekerIsPlayerObject(seeker_index) ?
		AI_TARGET_LAST_NONPLAYER_SLOT :
		AI_TARGET_LAST_PLAYER_SLOT;
}

bool AITargetStateIsValid(u8 state)
{
	if(state == State_Dead){
		return false;
	}
	return state <= State_Normal ||
		(state >= PterryState_Normal && state < State_BirdSeekingRider);
}

bool AITimerHiIsExpired(u8 timer_hi)
{
	return (timer_hi & AI_TIMER_EXPIRED_HI_MASK) != 0u;
}

u8 StepAITimerLo(u8 timer_lo)
{
	return (u8)(timer_lo - 1u);
}

bool AITimerLoBorrowed(u8 stepped_timer_lo)
{
	return stepped_timer_lo == AI_TIMER_LOW_BORROW_VALUE;
}

u8 StepAITimerHiAfterLoStep(u8 timer_hi, u8 stepped_timer_lo)
{
	if(!AITimerHiIsExpired(timer_hi) && AITimerLoBorrowed(stepped_timer_lo)){
		return (u8)(timer_hi - 1u);
	}
	return timer_hi;
}

bool AITimerExpiredAfterStep(u8 stepped_timer_hi)
{
	return AITimerHiIsExpired(stepped_timer_hi);
}


bool BirdTurnTimerHiIsExpired(u8 timer_hi)
{
	return (timer_hi & BIRD_TURN_TIMER_EXPIRED_HI_MASK) != 0u;
}

u8 StepBirdTurnTimerLo(u8 timer_lo)
{
	return (u8)(timer_lo - 1u);
}

bool BirdTurnTimerLoBorrowed(u8 stepped_timer_lo)
{
	return stepped_timer_lo == BIRD_TURN_TIMER_LOW_BORROW_VALUE;
}

u8 StepBirdTurnTimerHiAfterLoStep(u8 timer_hi, u8 stepped_timer_lo)
{
	if(BirdTurnTimerLoBorrowed(stepped_timer_lo)){
		return (u8)(timer_hi - 1u);
	}
	return timer_hi;
}

bool BirdTurnTimerExpiredAfterStep(u8 stepped_timer_hi)
{
	return BirdTurnTimerHiIsExpired(stepped_timer_hi);
}

u8 GetBirdTurnRandomLowMask(void)
{
	return BIRD_TURN_RANDOM_LOW_MASK;
}

u8 BuildBirdTurnOppositeDirectionSeed(u8 direction)
{
	return (u8)(direction ^ 0xFFu);
}

u8 GetBirdLowerArenaEventTimerClearY(void)
{
	return BIRD_LOWER_ARENA_EVENT_TIMER_CLEAR_Y;
}

u8 GetBirdLowerArenaSoftDiveGuardY(void)
{
	return BIRD_LOWER_ARENA_SOFT_DIVE_GUARD_Y;
}

u8 GetBirdLowerArenaHardDiveGuardY(void)
{
	return BIRD_LOWER_ARENA_HARD_DIVE_GUARD_Y;
}

u8 GetBirdLowerArenaSoftDiveMinimumYVelocityHi(void)
{
	return BIRD_LOWER_ARENA_SOFT_DIVE_MIN_YVEL_HI;
}

u8 GetBirdLowerArenaHardDiveMinimumYVelocityHi(void)
{
	return BIRD_LOWER_ARENA_HARD_DIVE_MIN_YVEL_HI;
}

bool BirdLowerArenaClearsEventTimer(u8 bird_y)
{
	return bird_y >= BIRD_LOWER_ARENA_EVENT_TIMER_CLEAR_Y;
}

u8 GetBirdLowerArenaDiveGuardVelocityThreshold(u8 bird_y)
{
	if(bird_y >= BIRD_LOWER_ARENA_SOFT_DIVE_GUARD_Y){
		return BIRD_LOWER_ARENA_SOFT_DIVE_MIN_YVEL_HI;
	}
	if(bird_y >= BIRD_LOWER_ARENA_HARD_DIVE_GUARD_Y){
		return BIRD_LOWER_ARENA_HARD_DIVE_MIN_YVEL_HI;
	}
	return BIRD_LOWER_ARENA_NO_DIVE_GUARD;
}

bool BirdYVelocityHiMeetsPositiveThreshold(u8 y_velocity_hi, u8 threshold)
{
	return (y_velocity_hi & 0x80u) == 0u && y_velocity_hi >= threshold;
}

bool BirdLowerArenaForcesDistantAggressiveTimer(u8 bird_y, u8 y_velocity_hi)
{
	u8 threshold;

	if(BirdLowerArenaClearsEventTimer(bird_y)){
		return false;
	}
	threshold = GetBirdLowerArenaDiveGuardVelocityThreshold(bird_y);
	if(threshold == BIRD_LOWER_ARENA_NO_DIVE_GUARD){
		return false;
	}
	return BirdYVelocityHiMeetsPositiveThreshold(y_velocity_hi, threshold);
}

u8 GetBirdSpawnProgressionLevelCap(void)
{
	return BIRD_SPAWN_PROGRESS_LEVEL_CAP;
}

u8 ClampBirdSpawnProgressionLevel(u8 level)
{
	return (level >= BIRD_SPAWN_PROGRESS_LEVEL_CAP) ? BIRD_SPAWN_PROGRESS_LEVEL_CAP : level;
}

u8 GetBirdSpawnTurnTimerValidTypeCount(void)
{
	return BIRD_SPAWN_TURN_TIMER_VALID_TYPE_COUNT;
}

bool BirdSpawnTypeHasDifficultyTimer(u8 bird_type)
{
	return bird_type < BIRD_SPAWN_TURN_TIMER_VALID_TYPE_COUNT;
}

u8 GetBirdSpawnTurnTimerBucketMax(void)
{
	return BIRD_SPAWN_TURN_TIMER_BUCKET_MAX;
}

u8 GetBirdSpawnAITimerBucketMax(void)
{
	return BIRD_SPAWN_AI_TIMER_BUCKET_MAX;
}

u8 GetBirdSpawnTimerInvalidIndex(void)
{
	return BIRD_SPAWN_TIMER_INVALID_INDEX;
}

u8 GetBirdSpawnAIModeSentinel(void)
{
	return BIRD_SPAWN_AI_MODE_SENTINEL;
}

bool BirdSpawnAIModeInputsAreValid(u8 bird_type, u8 difficulty)
{
	return BirdSpawnTypeHasDifficultyTimer(bird_type) && difficulty <= Difficulty_Expert;
}

u8 BuildBirdSpawnDifficultyTimerIndex(u8 bird_type, u8 bucket)
{
	return (u8)((bird_type << BIRD_SPAWN_TIMER_BUCKET_SHIFT) + bucket);
}

#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_GAMEPLAY_REFERENCE)
u8 GetBirdSpawnProgressionValue(u8 level, u8 difficulty)
{
	return (u8)((ClampBirdSpawnProgressionLevel(level) >> 1u) + difficulty);
}

u8 GetBirdSpawnTurnTimerBucket(u8 level, u8 difficulty)
{
	u8 a = GetBirdSpawnProgressionValue(level, difficulty);
	return (a >= (u8)(BIRD_SPAWN_TURN_TIMER_BUCKET_MAX + 1u)) ? BIRD_SPAWN_TURN_TIMER_BUCKET_MAX : a;
}

u8 GetBirdSpawnTurnTimerIndex(u8 bird_type, u8 level, u8 difficulty)
{
	if(!BirdSpawnTypeHasDifficultyTimer(bird_type)){
		return BIRD_SPAWN_TIMER_INVALID_INDEX;
	}
	return BuildBirdSpawnDifficultyTimerIndex(bird_type, GetBirdSpawnTurnTimerBucket(level, difficulty));
}

u8 GetBirdSpawnAITimerBucket(u8 level, u8 difficulty)
{
	u8 a = GetBirdSpawnProgressionValue(level, difficulty);
	return (a >= (u8)(BIRD_SPAWN_AI_TIMER_BUCKET_MAX + 1u)) ? BIRD_SPAWN_AI_TIMER_BUCKET_MAX : a;
}

u8 GetBirdSpawnAITimerLo(u8 level, u8 difficulty)
{
	return JOUST_READ_BYTE(AITimerByBirdTypeAndDifficultyLoLUT, GetBirdSpawnAITimerBucket(level, difficulty));
}

u8 GetBirdSpawnAITimerHi(u8 level, u8 difficulty)
{
	return JOUST_READ_BYTE(AITimerByBirdTypeAndDifficultyHiLUT, GetBirdSpawnAITimerBucket(level, difficulty));
}

u8 GetBirdSpawnAIMode(u8 bird_type, u8 level, u8 difficulty)
{
	u8 index;
	u8 mode;

	if(!BirdSpawnAIModeInputsAreValid(bird_type, difficulty)){
		return BIRD_SPAWN_AI_MODE_SENTINEL;
	}
	index = BuildBirdSpawnDifficultyTimerIndex(bird_type, difficulty);
	mode = JOUST_READ_BYTE(AIModeByBirdTypeAndDifficultyLUT, index);
	if(mode < level){
		mode = 0u;
	}
	return mode;
}

#endif

u8 GetAIActionValidBirdTypeCount(void)
{
	return AI_ACTION_VALID_BIRD_TYPE_COUNT;
}

u8 GetAIActionInvalidTimer(void)
{
	return AI_ACTION_INVALID_TIMER;
}

bool AIActionBirdTypeIsValid(u8 bird_type)
{
	return bird_type < AI_ACTION_VALID_BIRD_TYPE_COUNT;
}

bool AIActionModeIsPassive(u8 ai_mode)
{
	return ai_mode == AI_ACTION_PASSIVE_MODE;
}

bool AIActionCategoryFallsBackToDistantProfile(u8 action_category)
{
	return action_category != AIActionCat_CloseDefensive &&
		action_category != AIActionCat_OptimalAttack &&
		action_category != AIActionCat_ModerateEngage &&
		action_category != AIActionCat_FarApproach;
}

#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_GAMEPLAY_REFERENCE)
u8 GetAIActionTimerForCategory(u8 action_category, u8 ai_mode, u8 bird_type)
{
	bool passive_mode;

	if(!AIActionBirdTypeIsValid(bird_type)){
		return AI_ACTION_INVALID_TIMER;
	}
	passive_mode = AIActionModeIsPassive(ai_mode);
	if(AIActionCategoryFallsBackToDistantProfile(action_category)){
		return passive_mode ? JOUST_READ_BYTE(AITimerDistantPassive_Or_ApproachAggressive_ByType, bird_type) : JOUST_READ_BYTE(AITimerDistantAggressive_ByType, bird_type);
	}
	if(action_category == AIActionCat_CloseDefensive){
		return JOUST_READ_BYTE(AITimerCloseDefensive_ByType, bird_type);
	}
	if(action_category == AIActionCat_OptimalAttack){
		return passive_mode ? JOUST_READ_BYTE(AITimerMixedEngageAttack_ByType, bird_type) : JOUST_READ_BYTE(AITimerAttackAggressive_ByType, bird_type);
	}
	if(action_category == AIActionCat_ModerateEngage){
		return passive_mode ? JOUST_READ_BYTE(AITimerEngagePassive_ByType, bird_type) : JOUST_READ_BYTE(AITimerMixedEngageAttack_ByType, bird_type);
	}
	return passive_mode ? JOUST_READ_BYTE(AITimerApproachPassive_ByType, bird_type) : JOUST_READ_BYTE(AITimerDistantPassive_Or_ApproachAggressive_ByType, bird_type);
}

#endif

u8 GetTrollMinimumGrabBaseY(void)
{
	return TROLL_MINIMUM_GRAB_BASE_Y;
}

u8 GetTrollMinimumTargetYOffset(void)
{
	return TROLL_MINIMUM_TARGET_Y_OFFSET;
}

u8 GetTrollPullBaseVelocity(void)
{
	return TROLL_PULL_BASE_VELOCITY;
}

u8 GetTrollPullDifficultyBonusCount(void)
{
	return TROLL_PULL_DIFFICULTY_BONUS_COUNT;
}

u8 BuildTrollPullLevelDifficultyTerm(u8 level, u8 difficulty)
{
	u8 term = level;
	for(u8 i = 0u; i < TROLL_PULL_DIFFICULTY_BONUS_COUNT; i++){
		term = (u8)(term + difficulty);
	}
	return term;
}

u8 GetTrollMinimumGrabYForLevel(u8 level)
{
	return (u8)(TROLL_MINIMUM_GRAB_BASE_Y - level);
}

u8 GetTrollMinimumTargetYForLevel(u8 level)
{
	return (u8)(GetTrollMinimumGrabYForLevel(level) - TROLL_MINIMUM_TARGET_Y_OFFSET);
}

u8 GetTrollPullingVelocityForLevelDifficulty(u8 level, u8 difficulty)
{
	return (u8)((BuildTrollPullLevelDifficultyTerm(level, difficulty) << TROLL_PULL_LEVEL_DIFFICULTY_SHIFT) + TROLL_PULL_BASE_VELOCITY);
}

bool EnemyAITargetDelayUsesDoubleScale(u8 pulling_velocity)
{
	return (pulling_velocity & ENEMY_AI_TARGET_DELAY_SIGN_MASK) == 0u;
}

u8 ScaleEnemyAITargetDelayValue(u8 pulling_velocity)
{
	u8 scaled = (u8)(pulling_velocity << 1u);
	if(EnemyAITargetDelayUsesDoubleScale(pulling_velocity)){
		scaled = (u8)(scaled << 1u);
	}
	return scaled;
}

u8 InvertEnemyAITargetDelayScale(u8 scaled_delay_value)
{
	return (u8)(scaled_delay_value ^ ENEMY_AI_TARGET_DELAY_INVERT_MASK);
}

u8 GetEnemyAITargetDelayBaseForPullVelocity(u8 pulling_velocity)
{
	return InvertEnemyAITargetDelayScale(ScaleEnemyAITargetDelayValue(pulling_velocity));
}

u8 GetEnemyAITargetDelayBaseForLevelDifficulty(u8 level, u8 difficulty)
{
	return GetEnemyAITargetDelayBaseForPullVelocity(GetTrollPullingVelocityForLevelDifficulty(level, difficulty));
}

u8 GetBirdPhysicsValidTypeCount(void)
{
	return BIRD_PHYSICS_VALID_TYPE_COUNT;
}

u8 GetBirdPhysicsInvalidIndex(void)
{
	return BIRD_PHYSICS_INVALID_INDEX;
}

u8 GetBirdPhysicsEarlyLevelCutoff(void)
{
	return BIRD_PHYSICS_EARLY_LEVEL_CUTOFF;
}

bool BirdPhysicsTypeIsValid(u8 bird_type)
{
	return bird_type < BIRD_PHYSICS_VALID_TYPE_COUNT;
}

bool BirdPhysicsLevelUsesEarlyProfile(u8 level)
{
	return level < BIRD_PHYSICS_EARLY_LEVEL_CUTOFF;
}

u8 GetBirdPhysicsFastTypeCountForLevel(u8 level)
{
	return BirdPhysicsLevelUsesEarlyProfile(level) ?
		BIRD_PHYSICS_EARLY_FAST_TYPE_COUNT :
		BIRD_PHYSICS_LATER_FAST_TYPE_COUNT;
}

bool BirdPhysicsTypeUsesFastProfile(u8 level, u8 bird_type)
{
	return bird_type < GetBirdPhysicsFastTypeCountForLevel(level);
}

bool BirdPhysicsDifficultyUsesBeginnerProfile(u8 difficulty)
{
	return difficulty == Difficulty_Beginner;
}

u8 GetBirdPhysicsIndexMaxForProfile(bool early_profile, bool beginner_profile, bool fast_profile)
{
	if(early_profile){
		if(beginner_profile){
			return fast_profile ? BIRD_PHYSICS_MAX_EARLY_BEGINNER_FAST : BIRD_PHYSICS_MAX_EARLY_BEGINNER_SLOW;
		}
		return fast_profile ? BIRD_PHYSICS_MAX_EARLY_ADVANCED_FAST : BIRD_PHYSICS_MAX_EARLY_ADVANCED_SLOW;
	}
	if(beginner_profile){
		return fast_profile ? BIRD_PHYSICS_MAX_LATER_BEGINNER_FAST : BIRD_PHYSICS_MAX_LATER_BEGINNER_SLOW;
	}
	return fast_profile ? BIRD_PHYSICS_MAX_LATER_ADVANCED_FAST : BIRD_PHYSICS_MAX_LATER_ADVANCED_SLOW;
}

u8 GetBirdPhysicsIndexMinForProfile(bool early_profile, bool beginner_profile, bool fast_profile)
{
	if(early_profile){
		if(beginner_profile){
			return fast_profile ? BIRD_PHYSICS_MIN_EARLY_BEGINNER_FAST : BIRD_PHYSICS_MIN_EARLY_BEGINNER_SLOW;
		}
		return fast_profile ? BIRD_PHYSICS_MIN_EARLY_ADVANCED_FAST : BIRD_PHYSICS_MIN_EARLY_ADVANCED_SLOW;
	}
	if(beginner_profile){
		return fast_profile ? BIRD_PHYSICS_MIN_LATER_BEGINNER_FAST : BIRD_PHYSICS_MIN_LATER_BEGINNER_SLOW;
	}
	return fast_profile ? BIRD_PHYSICS_MIN_LATER_ADVANCED_FAST : BIRD_PHYSICS_MIN_LATER_ADVANCED_SLOW;
}

u8 GetBirdPhysicsIndexMaxForType(u8 level, u8 difficulty, u8 bird_type)
{
	if(!BirdPhysicsTypeIsValid(bird_type)){
		return BIRD_PHYSICS_INVALID_INDEX;
	}
	return GetBirdPhysicsIndexMaxForProfile(
		BirdPhysicsLevelUsesEarlyProfile(level),
		BirdPhysicsDifficultyUsesBeginnerProfile(difficulty),
		BirdPhysicsTypeUsesFastProfile(level, bird_type));
}

u8 GetBirdPhysicsIndexMinForType(u8 level, u8 difficulty, u8 bird_type)
{
	if(!BirdPhysicsTypeIsValid(bird_type)){
		return BIRD_PHYSICS_INVALID_INDEX;
	}
	return GetBirdPhysicsIndexMinForProfile(
		BirdPhysicsLevelUsesEarlyProfile(level),
		BirdPhysicsDifficultyUsesBeginnerProfile(difficulty),
		BirdPhysicsTypeUsesFastProfile(level, bird_type));
}

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_GAMEPLAY_REFERENCE)
extern void BirdFlapOrAction(u8 x);
#else
static void BirdFlapOrAction(u8 x)
{
	if(R8Array(GameObjectState, x) == State_TrollHasBird){
		return;
	}
	W8Array(GameObjectXVelocity, x, (u8)(R8Array(GameObjectXVelocity, x) + R8Array(GameObjectDirection, x)));
	ApplyBirdFlapPhysics(x);
}

#endif

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_GAMEPLAY_REFERENCE)
extern void SetBirdRandomTurnTimers(u8 x, u8 a);
extern void DecrementAndProcessBirdTurnTimer(u8 x);
extern u8 AdjustBirdYBasedOnAltitude(u8 x);
extern void AdjustBirdYBasedOnAltitudeAndResetEventTimer(u8 x);
#else
static void SetBirdRandomTurnTimers(u8 x, u8 a)
{
	u8 y;
	u16 v;

	v = (u16)a + 1u;
	a = (u8)v;
	W8Array(GameObjectDirection, x, a);
	y = R8Array(GameObjectTurnTimerIndex, x);
	v = (u16)(ReturnRandInAWithCarry((u8)(v >> 8u)) & GetBirdTurnRandomLowMask());
	Cpu_SetCarry(0u);
	W8Array(GameObjectTurnCheckTimerLo, x, Cpu_ADC((u8)v, JOUST_READ_BYTE(TurnCheckTimerValuesLoLUT, y)));
	/* This routine does not propagate the low-byte carry into the high byte. */
	W8Array(GameObjectTurnCheckTimerHi, x, JOUST_READ_BYTE(TurnCheckTimerValuesHiLUT, y));
}

static void DecrementAndProcessBirdTurnTimer(u8 x)
{
	u8 lo;
	u8 hi;

	lo = StepBirdTurnTimerLo(R8Array(GameObjectTurnCheckTimerLo, x));
	W8Array(GameObjectTurnCheckTimerLo, x, lo);
	hi = R8Array(GameObjectTurnCheckTimerHi, x);
	if(BirdTurnTimerHiIsExpired(hi)){
		SetBirdRandomTurnTimers(x, BuildBirdTurnOppositeDirectionSeed(R8Array(GameObjectDirection, x)));
		return;
	}
	hi = StepBirdTurnTimerHiAfterLoStep(hi, lo);
	W8Array(GameObjectTurnCheckTimerHi, x, hi);
	if(BirdTurnTimerExpiredAfterStep(hi)){
		SetBirdRandomTurnTimers(x, BuildBirdTurnOppositeDirectionSeed(R8Array(GameObjectDirection, x)));
	}
}

static u8 AdjustBirdYBasedOnAltitude(u8 x)
{
	u8 type;
	u8 dist_low;
	u8 dist_mid;
	u8 dist_high;
	u8 y;

	type = R8Array(ObjectBirdLevelAndType, x);
	y = R8Array(GameObjectYCoordHi, x);
	dist_low = abs_diff_u8(y, BIRD_ALTITUDE_LOW_BAND_Y);
	if(BirdAltitudeIsNearBand(y, BIRD_ALTITUDE_LOW_BAND_Y)){
		return JOUST_READ_BYTE(AITimerCloseDefensive_ByType, type);
	}
	dist_mid = abs_diff_u8(y, BIRD_ALTITUDE_MID_BAND_Y);
	if(BirdAltitudeIsNearBand(y, BIRD_ALTITUDE_MID_BAND_Y)){
		return JOUST_READ_BYTE(AITimerCloseDefensive_ByType, type);
	}
	dist_high = abs_diff_u8(y, BIRD_ALTITUDE_HIGH_BAND_Y);
	if(BirdAltitudeIsNearBand(y, BIRD_ALTITUDE_HIGH_BAND_Y)){
		return JOUST_READ_BYTE(AITimerCloseDefensive_ByType, type);
	}
	if(dist_high < dist_mid){
		if(dist_high < dist_low){
			if(y >= BIRD_ALTITUDE_HIGH_BAND_Y){
				return JOUST_READ_BYTE(AITimerApproachPassive_ByType, type);
			}
			return JOUST_READ_BYTE(AITimerEngagePassive_ByType, type);
		}
	}
	if(dist_mid < dist_low){
		if(y >= BIRD_ALTITUDE_MID_BAND_Y){
			return JOUST_READ_BYTE(AITimerApproachPassive_ByType, type);
		}
		return JOUST_READ_BYTE(AITimerEngagePassive_ByType, type);
	}
	if(y < BIRD_ALTITUDE_LOW_BAND_Y){
		return JOUST_READ_BYTE(AITimerEngagePassive_ByType, type);
	}
	return JOUST_READ_BYTE(AITimerApproachPassive_ByType, type);
}

static void AdjustBirdYBasedOnAltitudeAndResetEventTimer(u8 x)
{
	W8Array(GameObjectTimerResetValue, x, AdjustBirdYBasedOnAltitude(x));
}

#endif

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_GAMEPLAY_REFERENCE)
extern void FindBestTargetForGameObject(u8 x);
#else
static void CalculateProximityMetric(u8 x, u8 y)
{
	u8 xdist;
	u8 ydist;

	W8(Temp60, 0u);
	xdist = abs_diff_u8(R8Array(GameObjectXCoordHi, x), R8Array(GameObjectXCoordHi, y));
	xdist >>= 2u;
	ydist = abs_diff_u8(R8Array(GameObjectYCoordHi, x), R8Array(GameObjectYCoordHi, y));
	W8(Temp5F, xdist);
	W8(Temp5E, (u8)(ydist + xdist));
}

static void FindBestTargetForGameObject(u8 x)
{
	u8 y;
	u8 stop;
	u8 best;

	stop = GetAITargetScanStopIndex(x);
	y = GetAITargetScanStartIndex(x);
	best = AI_TARGET_INVALID_INDEX;
	W8(Temp61, best);
	W8Array(GameObjectPreyIndex, x, AI_TARGET_INVALID_INDEX);
	for(;;){
		u8 state = R8Array(GameObjectState, y);
		if(AITargetStateIsValid(state)){
			CalculateProximityMetric(x, y);
			if(R8(Temp5E) < best){
				best = R8(Temp5E);
				W8(Temp61, best);
				W8Array(GameObjectPreyIndex, x, y);
			}
		}
		if(y == stop){
			break;
		}
		y = (u8)(y - 1u);
	}
}

#endif
#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_GAMEPLAY_REFERENCE)
extern u8 CalculateProximityCategoryIndexForAI(u8 x);
#else
static u8 CalculateProximityCategoryIndexForAI(u8 x)
{
	u8 y = R8Array(GameObjectPreyIndex, x);
	u8 top_probe_y;
	u8 base;

	top_probe_y = (u8)(R8Array(GameObjectYCoordHi, x) - GetAIProximityTopProbeSubtrahend(y));
	if(top_probe_y < R8Array(GameObjectYCoordHi, y)){
		base = GetAIProximityTargetBelowBaseIndex();
	}else{
		u8 lower_probe_y = (u8)(top_probe_y - GetAIProximityBandHeight(y));
		if(lower_probe_y >= R8Array(GameObjectYCoordHi, y)){
			base = GetAIProximityTargetAboveBaseIndex();
		}else{
			base = GetAIProximityTargetLevelBaseIndex();
		}
	}
	W8(Temp5E, base);
	return BuildAIProximityIndex(base, R8Array(GameObjectYVelocityHi, x));
}

#endif

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_GAMEPLAY_REFERENCE)
extern u8 DetermineAIActionBasedOnProximity(u8 x);
extern void BirdAI_ReTargetOrYAdjust(u8 x);
#else
static u8 DetermineAIActionBasedOnProximity(u8 x)
{
	u8 index;
	u8 action;
	u8 timer;

	index = CalculateProximityCategoryIndexForAI(x);
	action = JOUST_READ_BYTE(BirdAIActionCategoryByProximityLUT, index);
	timer = GetAIActionTimerForCategory(action, R8Array(GameObjectAIMode, x), R8Array(ObjectBirdLevelAndType, x));
	W8Array(GameObjectTimerResetValue, x, timer);
	return action;
}

static void BirdAI_ReTargetOrYAdjust(u8 x)
{
	if((R8Array(GameObjectPreyIndex, x) & 0x80u) != 0u){
		FindBestTargetForGameObject(x);
		if((R8Array(GameObjectPreyIndex, x) & 0x80u) != 0u){
			AdjustBirdYBasedOnAltitudeAndResetEventTimer(x);
			return;
		}
	}else{
		if(R8Array(GameObjectAITargetDelayTimer, x) == 0u){
			W8Array(GameObjectAITargetDelayTimer, x, R8(EnemyAITargetDelayBase));
			FindBestTargetForGameObject(x);
		}else{
			W8Array(GameObjectAITargetDelayTimer, x, (u8)(R8Array(GameObjectAITargetDelayTimer, x) - 1u));
		}
	}
	DecrementAndProcessBirdTurnTimer(x);
	DetermineAIActionBasedOnProximity(x);
}

#endif

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_GAMEPLAY_REFERENCE)
extern void HunterBirdRepositionAfterSlideFail(u8 x);
extern void ClampHunterSeekingVerticalVelocity(u8 x);
extern void HunterBirdReachedRider(u8 x, u8 y);
extern void EnemyBirdIsSeekingRider(u8 x, u8 state);
#else
static void HunterBirdRepositionAfterSlideFail(u8 x)
{
	W8Array(GameObjectDirection, x, (u8)((R8Array(GameObjectDirection, x) ^ 0xFFu) + 1u));
	W8Array(GameObjectTimerResetValue, x, 0u);
	W8Array(GameObjectEventTimer1, x, 0u);
	W8Array(GameObjectState, x, State_BirdSeekingRider);
}

static void ClampHunterSeekingVerticalVelocity(u8 x)
{
	u8 y_velocity_hi = R8Array(GameObjectYVelocityHi, x);

	if(y_velocity_hi == 0u){
		return;
	}
	if(HunterSeekingYVelocityIsUpward(y_velocity_hi)){
		W8Array(GameObjectYVelocityHi, x, HUNTER_SEEKING_UPWARD_YVEL_HI);
		if(HunterSeekingYVelocityLoNeedsUpwardClamp(R8Array(GameObjectYVelocityLo, x))){
			W8Array(GameObjectYVelocityLo, x, HUNTER_SEEKING_UPWARD_YVEL_LO_MIN);
		}
	}else{
		W8Array(GameObjectYVelocityHi, x, HUNTER_SEEKING_DOWNWARD_YVEL_HI);
	}
}

static void HunterBirdReachedRider(u8 x, u8 y)
{
	W8Array(GameObjectPreyIndex, x, 0xFFu);
	W8Array(GameObjectAlive, x, 1u);
	W8Array(GameObjectState, x, State_Normal);
	W8Array(GameObjectEventTimer1, x, HUNTER_SLIDE_EVENT_TIMER_RELOAD);
	W8Array(GameObjectTimerResetValue, x, HUNTER_SLIDE_CHARGE_TIMER_RELOAD);
	W8Array(GameObjectXVelocity, x, 0u);
	W8Array(GameObjectAITimerLo, x, 0u);
	W8Array(GameObjectAITimerHi, x, 0u);
	W8Array(GameObjectState, y, State_Dead);
	W8(EggsPresentCount, (u8)(R8(EggsPresentCount) - 1u));
}

static void EnemyBirdIsSeekingRider(u8 x, u8 state)
{
	u8 y = R8Array(GameObjectPreyIndex, x);

	if(state == State_BirdSeekingRider){
		if(R8Array(GameObjectDirection, x) != R8Array(GameObjectXVelocity, x)){
			W8Array(GameObjectXVelocity, x, (u8)(R8Array(GameObjectDirection, x) << 1u));
		}
		DetermineAIActionBasedOnProximity(x);
		ClampHunterSeekingVerticalVelocity(x);
		if((u8)(R8Array(GameObjectYCoordHi, x) + HUNTER_RIDER_Y_OFFSET) >= R8Array(GameObjectYCoordHi, y)){
			W8Array(GameObjectYCoordHi, x, (u8)(R8Array(GameObjectYCoordHi, x) - 1u));
		}
		if(HunterIsCloseEnoughToPrepareSlide(R8Array(GameObjectXCoordHi, x), R8Array(GameObjectXCoordHi, y))){
			W8Array(GameObjectState, x, State_BirdPrepareSlideForRider);
			W8Array(GameObjectEventTimer1, x, HUNTER_SLIDE_EVENT_TIMER_RELOAD);
		}
		return;
	}

	if(state == State_BirdPrepareSlideForRider){
		if(HunterIsVerticallyAlignedWithRider(R8Array(GameObjectYCoordHi, x), R8Array(GameObjectYCoordHi, y))){
			W8Array(GameObjectEventTimer1, x, HUNTER_SLIDE_EVENT_TIMER_RELOAD);
			if(R8Array(GameObjectInAir, x) == 0u){
				W8Array(GameObjectState, x, State_BirdSlidingToRider);
				W8Array(GameObjectSkidDirection, x, R8Array(GameObjectDirection, x));
				W8Array(GameObjectYCoordHi, x, (u8)(R8Array(GameObjectYCoordHi, x) + 1u));
				W8Array(GameObjectChargingTimer, x, HUNTER_SLIDE_CHARGE_TIMER_RELOAD);
			}
			return;
		}
		HunterBirdRepositionAfterSlideFail(x);
		return;
	}

	if(state == State_BirdSlidingToRider){
		if(!HunterIsVerticallyAlignedWithRider(R8Array(GameObjectYCoordHi, x), R8Array(GameObjectYCoordHi, y))){
			HunterBirdRepositionAfterSlideFail(x);
			return;
		}
		W8Array(GameObjectEventTimer1, x, HUNTER_SLIDE_EVENT_TIMER_RELOAD);
		if(R8Array(GameObjectXCoordHi, y) == R8Array(GameObjectXCoordHi, x)){
			HunterBirdReachedRider(x, y);
			return;
		}
		if(R8Array(GameObjectSkidDirection, x) == 0u){
			W8Array(GameObjectDirection, x, (u8)((R8Array(GameObjectDirection, x) ^ 0xFFu) + 1u));
			W8Array(GameObjectXVelocity, x, R8Array(GameObjectDirection, x));
			W8Array(GameObjectState, x, State_BirdFinalApproachToRider);
		}
		return;
	}

	if(!HunterIsVerticallyAlignedWithRider(R8Array(GameObjectYCoordHi, x), R8Array(GameObjectYCoordHi, y))){
		HunterBirdRepositionAfterSlideFail(x);
		return;
	}
	W8Array(GameObjectEventTimer1, x, HUNTER_SLIDE_EVENT_TIMER_RELOAD);
	W8Array(GameObjectXVelocity, x, R8Array(GameObjectDirection, x));
	if(R8Array(GameObjectXCoordHi, y) == R8Array(GameObjectXCoordHi, x)){
		HunterBirdReachedRider(x, y);
	}
}

#endif

#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_GAMEPLAY_REFERENCE)
void AutoPilotBirdLogic(u8 x)
{
	u8 state;
	u8 y;
	u8 hi;
	u8 lo;

	state = R8Array(GameObjectState, x);
	if(state >= State_BirdSeekingRider){
		EnemyBirdIsSeekingRider(x, state);
	}

	if(R8Array(GameObjectInAir, x) == 0u){
		if(R8Array(GameObjectXVelocity, x) == 0u){
			W8Array(GameObjectXVelocity, x, (u8)(R8Array(GameObjectXVelocity, x) + R8Array(GameObjectDirection, x)));
		}else if(R8Array(GameObjectSkidDirection, x) != 0u){
			return;
		}
	}

	y = R8Array(GameObjectYCoordHi, x);
	if(BirdLowerArenaClearsEventTimer(y)){
		W8Array(GameObjectEventTimer1, x, 0u);
	}else if(BirdLowerArenaForcesDistantAggressiveTimer(y, R8Array(GameObjectYVelocityHi, x))){
		W8Array(GameObjectTimerResetValue, x, JOUST_READ_BYTE(AITimerDistantAggressive_ByType, R8Array(ObjectBirdLevelAndType, x)));
	}

	if(R8Array(GameObjectEventTimer1, x) != 0u){
		W8Array(GameObjectEventTimer1, x, (u8)(R8Array(GameObjectEventTimer1, x) - 1u));
	}else{
		u8 frame = R8Array(GameObjectAnimationFrame, x);
		if(frame == 0u || frame == 2u){
			W8Array(GameObjectEventTimer1, x, R8Array(GameObjectTimerResetValue, x));
			BirdFlapOrAction(x);
		}else{
			W8Array(GameObjectAnimationFrame, x, 0u);
			W8Array(GameObjectEventTimer1, x, R8Array(GameObjectTimerResetValue, x));
		}
	}

	state = R8Array(GameObjectState, x);
	if(state >= State_BirdSeekingRider){
		return;
	}

	lo = StepAITimerLo(R8Array(GameObjectAITimerLo, x));
	W8Array(GameObjectAITimerLo, x, lo);
	hi = StepAITimerHiAfterLoStep(R8Array(GameObjectAITimerHi, x), lo);
	if(!AITimerHiIsExpired(R8Array(GameObjectAITimerHi, x))){
		W8Array(GameObjectAITimerHi, x, hi);
	}
	if(!AITimerExpiredAfterStep(hi)){
		AdjustBirdYBasedOnAltitudeAndResetEventTimer(x);
		return;
	}
	if(R8Array(GameObjectAlive, x) != 0u){
		BirdAI_ReTargetOrYAdjust(x);
	}else{
		AdjustBirdYBasedOnAltitudeAndResetEventTimer(x);
	}
}

void UpdateAIParametersForLevel(void)
{
	W8(TrollMinimumGrabYCoord, GetTrollMinimumGrabYForLevel(R8(Level)));
	W8(TrollMinimumTargetYCoord, GetTrollMinimumTargetYForLevel(R8(Level)));
	W8(TrollPullingVelocity, GetTrollPullingVelocityForLevelDifficulty(R8(Level), R8(Difficulty)));
	W8(EnemyAITargetDelayBase, GetEnemyAITargetDelayBaseForLevelDifficulty(R8(Level), R8(Difficulty)));

	for(u8 type = 0u; type < GetBirdPhysicsValidTypeCount(); type++){
		W8Array(BirdPhysicsIndexMaxByType, type, GetBirdPhysicsIndexMaxForType(R8(Level), R8(Difficulty), type));
		W8Array(BirdPhysicsIndexMinByType, type, GetBirdPhysicsIndexMinForType(R8(Level), R8(Difficulty), type));
	}

	W8(LevelWasSurvived, 0u);
	W8(PlayersWereATeam, 0u);
	W8(PlayerWasGladiator, 0u);
	W8(SurvivalWaveFlag, 0u);
	W8(TeamWaveFlag, 0u);
	W8(GladiatorWaveFlag, 0u);
	W8(PterryWave, 0u);
}


#endif
