#include "joust7800_flash.h"
#include "joust7800_game.h"
#include "joust7800_consts.h"
#include "joust7800_platform.h"
#include "joust7800_ram.h"
#include "joust7800_tables.h"

bool EggSlipCheckAppliesForLevel(u8 level_bcd)
{
	return level_bcd == 0x03u;
}

bool EggHatchDifficultyAllowsHatching(u8 difficulty)
{
	return difficulty != Difficulty_Beginner;
}

bool EggHatchEnemyCapacityAllowsHatching(u8 enemy_count, u8 max_enemy_count)
{
	return enemy_count < max_enemy_count;
}

u8 GetEggHatchRetryCountdownLo(void)
{
	return 0x0Au;
}

u8 GetEggHatchRetryCountdownHi(void)
{
	return 0x00u;
}

u8 GetEggHatchStartCountdownLo(void)
{
	return 0x05u;
}

u8 GetEggHatchStartCountdownHi(void)
{
	return 0x0Au;
}

u8 GetEggHatchingStepCountdownLo(void)
{
	return 0x0Au;
}

u8 GetRiderOnShellCountdownLo(void)
{
	return 0x0Fu;
}

bool ShouldScheduleEggWiggleSfx(u8 countdown_hi)
{
	return (countdown_hi & 0x07u) != 0u;
}

u8 FindDeadEnemyBirdSlot(void)
{
	u8 y;

	for(y = MinEnemyBirdObjectIndex; y != MaxEnemyBirdSlots; y++){
		if(R8Array(GameObjectState, y) == State_Dead){
			break;
		}
	}
	return y;
}

u8 DetermineInitialHunterBirdDirection(u8 x)
{
	for(s8 y = 6; y >= 0; y--){
		if(R8Array(GameObjectYCoordHi, x) != JOUST_READ_BYTE(PlatformTopCoordinate, (u8)y)){
			continue;
		}
		if(R8Array(GameObjectXCoordHi, x) < JOUST_READ_BYTE(PlatformLeftsideCoordinate, (u8)y)){
			continue;
		}
		if(R8Array(GameObjectXCoordHi, x) >= JOUST_READ_BYTE(PlatformRightsideCoordinate, (u8)y)){
			continue;
		}
		return Direction_Right;
	}
	return Direction_Left;
}

u8 GetHunterBirdXVelocityForDirection(u8 direction)
{
	return ((direction & 0x80u) != 0u) ? HunterBirdXVel_Left : HunterBirdXVel_Right;
}

u8 GetHunterBirdSpawnXForDirection(u8 direction)
{
	return ((direction & 0x80u) != 0u) ? HunterBirdX_OffscreenRight : HunterBirdX_OffscreenLeft;
}

u8 GetHunterBirdSpawnY(u8 rider_y)
{
	return (u8)(rider_y - HunterBirdYOffsetAboveRider);
}

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
void EggIsRiderNoShell(u8 x)
{
	u8 y;
	u8 direction;

	W8Array(GameObjectState, x, EggState_StandingRider);
	y = FindDeadEnemyBirdSlot();

	W8Array(ObjectBirdLevelAndType, y, R8Array(ObjectBirdLevelAndType, x));
	W8Array(GameObjectHunterIndex, x, y);
	W8Array(GameObjectPreyIndex, y, x);

	direction = DetermineInitialHunterBirdDirection(x);
	W8Array(GameObjectDirection, y, direction);
	W8Array(GameObjectXVelocity, y, GetHunterBirdXVelocityForDirection(direction));
	W8Array(GameObjectXCoordHi, y, GetHunterBirdSpawnXForDirection(direction));

	W8Array(GameObjectYCoordHi, y, GetHunterBirdSpawnY(R8Array(GameObjectYCoordHi, x)));
	W8Array(GameObjectInAir, y, 1u);
	W8Array(GameObjectAIMode, y, 1u);
	W8Array(GameObjectChargingTimer, y, 0u);
	W8Array(GameObjectFootstepAnimTimer, y, 0u);
	W8Array(GameObjectFootstepAnimIndex, y, 0u);
	W8Array(GameObjectYVelocityLo, y, 0u);
	W8Array(GameObjectYVelocityHi, y, 0u);
	W8Array(GameObjectPlatformSkipState, y, 0u);
	W8Array(GameObjectSkidDirection, y, 0u);
	W8Array(GameObjectAnimationFrame, y, 0u);
	W8Array(GameObjectAlive, y, 0u);
	W8Array(GameObjectAITargetDelayTimer, x, 0u);
	W8Array(GameObjectTimerResetValue, y, 1u);
	W8Array(GameObjectEventTimer1, y, 1u);
	W8Array(GameObjectState, y, State_BirdSeekingRider);
}
#endif

void RunGroundedEggObjectProcessing(u8 x);
#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
void RunEggObjectProcessing(u8 x)
{
	u8 state = R8Array(GameObjectState, x);
	if(state == EggState_None){
		return;
	}

	if(R8Array(GameObjectInAir, x) != 0u){
		W8(Temp64WeightFactor, EGG_WEIGHT_FACTOR);
		W8(Temp63MaxRiseSpeedNeg, EGG_MAX_RISE_SPEED_NEG);
		W8(Temp62MaxFallSpeed, EGG_MAX_FALL_SPEED);
		W8(Temp61MaxPhysicsXSpeedIndex, EGG_X_SPEED_LUT_MAX_CLAMP_INDEX);
		W8(Temp60MinPhysicsXSpeedIndex, EGG_X_SPEED_LUT_MIN_CLAMP_INDEX);
		UpdateEggPhysicsAndPlatformInteraction(x);
		return;
	}

	if(EggSlipCheckAppliesForLevel(R8(LevelBCD))){
		CheckIfEggSlippingOffPlatform(x);
		if(R8(Temp60) == 0u){
			W8Array(GameObjectInAir, x, 1u);
			return;
		}
	}

	RunGroundedEggObjectProcessing(x);
}
#endif

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
void RunGroundedEggObjectProcessing(u8 x)
{
	u8 state = R8Array(GameObjectState, x);
	if(state == EggState_StandingRider){
		return;
	}
	if(state == EggState_Hatching){
		u8 lo = (u8)(R8Array(GameObjectCountdownLo, x) - 1u);
		W8Array(GameObjectCountdownLo, x, lo);
		if(lo != 0u){
			return;
		}
		if(ShouldScheduleEggWiggleSfx(R8Array(GameObjectCountdownHi, x))){
			ScheduleSFX(SFX_EggWigglingHatching);
		}
		W8Array(GameObjectCountdownHi, x, (u8)(R8Array(GameObjectCountdownHi, x) - 1u));
		if(R8Array(GameObjectCountdownHi, x) == 0u){
			W8Array(GameObjectState, x, EggState_RiderOnShell);
			W8Array(GameObjectCountdownLo, x, GetRiderOnShellCountdownLo());
			return;
		}
		W8Array(ObjectWiggleAnimation, x, (u8)(R8Array(ObjectWiggleAnimation, x) ^ 1u));
		W8Array(GameObjectCountdownLo, x, GetEggHatchingStepCountdownLo());
		return;
	}
	if(state == EggState_RiderOnShell){
		W8Array(GameObjectCountdownLo, x, (u8)(R8Array(GameObjectCountdownLo, x) - 1u));
		if(R8Array(GameObjectCountdownLo, x) == 0u){
			EggIsRiderNoShell(x);
		}
		return;
	}

	W8Array(GameObjectCountdownLo, x, (u8)(R8Array(GameObjectCountdownLo, x) - 1u));
	if(R8Array(GameObjectCountdownLo, x) != 0u){
		return;
	}
	W8Array(GameObjectCountdownHi, x, (u8)(R8Array(GameObjectCountdownHi, x) - 1u));
	if(R8Array(GameObjectCountdownHi, x) != 0u && (R8Array(GameObjectCountdownHi, x) & 0x80u) == 0u){
		return;
	}

	if(!EggHatchDifficultyAllowsHatching(R8(Difficulty))){
		return;
	}
	if(!EggHatchEnemyCapacityAllowsHatching(R8(EnemyBirdCount), R8(MaxEnemyBirdCount))){
		W8Array(GameObjectCountdownLo, x, GetEggHatchRetryCountdownLo());
		W8Array(GameObjectCountdownHi, x, GetEggHatchRetryCountdownHi());
		return;
	}
	W8(EnemyBirdCount, (u8)(R8(EnemyBirdCount) + 1u));
	W8Array(GameObjectState, x, EggState_Hatching);
	W8Array(GameObjectCountdownLo, x, GetEggHatchStartCountdownLo());
	W8Array(GameObjectCountdownHi, x, GetEggHatchStartCountdownHi());
	ScheduleSFX(SFX_EggWigglingHatching);
}
#endif
