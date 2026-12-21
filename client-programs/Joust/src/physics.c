#include "joust7800_flash.h"
#include "joust7800_game.h"
#include "joust7800_consts.h"
#include "joust7800_platform.h"
#include "joust7800_ram.h"
#include "joust7800_tables.h"

static u8 adc8(u8 a, u8 b, u8 *carry)
{
	u16 v = (u16)a + (u16)b + (u16)*carry;
	*carry = (v > 0xFFu) ? 1u : 0u;
	return (u8)v;
}

static void KillBird(u8 x);
static void RemovePterry(u8 x);


u8 GetPhysicsXVelocityLutIndex(u8 x_velocity)
{
	return (u8)(x_velocity + X_VEL_TO_LUT_INDEX_OFFSET);
}

u8 ClampPhysicsXVelocityLutIndex(u8 lut_index, u8 min_index, u8 max_index)
{
	if((lut_index & 0x80u) != 0u || lut_index < max_index){
		lut_index = max_index;
	}
	if(lut_index > min_index){
		lut_index = min_index;
	}
	return lut_index;
}

u8 GetPhysicsXVelocityFromLutIndex(u8 lut_index)
{
	return (u8)(lut_index - X_VEL_TO_LUT_INDEX_OFFSET);
}

bool ObjectXPastRightWrapEdge(u8 object_x, u8 right_edge)
{
	return object_x > right_edge;
}

bool ObjectXPastLeftWrapEdge(u8 object_x, u8 left_edge)
{
	return object_x < left_edge;
}

bool ObjectStateRemovedOnWrap(u8 state)
{
	return state == State_Hit || state == PterryState_Leaving;
}

bool ObjectSlotCanBeRemovedOnWrap(u8 object_index)
{
	return object_index < 0x0Du;
}

u8 GetWrappedXAfterRightExit(u8 left_edge)
{
	return left_edge;
}

u8 GetWrappedXAfterLeftExit(u8 right_edge)
{
	return right_edge;
}

bool ObjectUsesGravity(u8 bird_type, u8 in_air)
{
	return bird_type == 4u || in_air != 0u;
}

u16 ApplyGravityAndClampYVelocity(u8 y_velocity_lo, u8 y_velocity_hi, u8 weight, u8 max_fall_speed, u8 max_rise_speed_neg)
{
	u8 carry = 0u;
	u8 lo = adc8(y_velocity_lo, weight, &carry);
	u8 hi = adc8(y_velocity_hi, 0u, &carry);

	if((hi & 0x80u) == 0u){
		if(hi > max_fall_speed){
			lo = 0u;
			hi = max_fall_speed;
		}
	}else{
		if(hi < max_rise_speed_neg){
			lo = 0u;
			hi = max_rise_speed_neg;
		}
	}
	return (u16)(((u16)hi << 8u) | lo);
}

bool ObjectPastTopBoundary(u8 object_y)
{
	return object_y < TOP_SCREEN_Y_BOUNDARY;
}

bool YVelocityIsUpward(u8 y_velocity_hi)
{
	return (y_velocity_hi & 0x80u) != 0u;
}

u16 GetTopBoundaryBounceVelocity(u8 y_velocity_lo, u8 y_velocity_hi)
{
	/* The ROM negates each byte separately (CLC before both ADCs), then
	 * shifts the pair twice. A 16-bit negation changes the ceiling rebound
	 * whenever the fractional velocity is nonzero. */
	u16 v = (u16)(((u16)(u8)(0u-y_velocity_hi) << 8u) | (u8)(0u-y_velocity_lo));
	return (u16)(v >> 2u);
}

u8 GetTopBoundaryY(void)
{
	return TOP_SCREEN_Y_BOUNDARY;
}

void UpdateAirborneObjectPhysics(u8 x)
{
	u8 type;

	if(R8Array(GameObjectState, x) == State_TrollHasBird){
		/* Falls into TrollHoldingTheBird in the original. */
		if(TrollHeldObjectReachedDeathY(R8Array(GameObjectYCoordHi, x))){
			if(x >= 2u){
				KillBird(x);
			}else{
				W8Array(GameObjectState, x, State_Dead);
				StartPlayerDeath(x);
			}
		}else{
			W8Array(GameObjectYCoordHi, x, (u8)(R8Array(GameObjectYCoordHi, x) + 1u));
		}
		return;
	}

	type = R8Array(ObjectBirdLevelAndType, x);
	W8(Temp60MinPhysicsXSpeedIndex, R8Array(BirdPhysicsIndexMinByType, type));
	W8(Temp61MaxPhysicsXSpeedIndex, R8Array(BirdPhysicsIndexMaxByType, type));
	W8(Temp64WeightFactor, JOUST_READ_BYTE(BirdWeightByTypeLUT, type));
	W8(Temp62MaxFallSpeed, JOUST_READ_BYTE(BirdMaxDownVelocityByTypeLUT, type));
	W8(Temp63MaxRiseSpeedNeg, JOUST_READ_BYTE(BirdMaxUpVelocityByTypeLUT, type));

	/* Same tail as UpdateAirborneXPositionAndVelocity. */
	u8 y = ClampPhysicsXVelocityLutIndex(
		GetPhysicsXVelocityLutIndex(R8Array(GameObjectXVelocity, x)),
		R8(Temp60MinPhysicsXSpeedIndex),
		R8(Temp61MaxPhysicsXSpeedIndex));
	W8Array(GameObjectXVelocity, x, GetPhysicsXVelocityFromLutIndex(y));

	u8 carry = 0u;
	W8Array(GameObjectXCoordLo, x, adc8(R8Array(GameObjectXCoordLo, x), JOUST_READ_BYTE(XPositionIncrementTableLoLUT, y), &carry));
	W8Array(GameObjectXCoordHi, x, adc8(R8Array(GameObjectXCoordHi, x), JOUST_READ_BYTE(XPositionIncrementTableHiLUT, y), &carry));

	u8 xpos = R8Array(GameObjectXCoordHi, x);
	if(ObjectXPastRightWrapEdge(xpos, JOUST_READ_BYTE(ObjectScreenWrapXRightEdgeLUT, x))){
		xpos = GetWrappedXAfterRightExit(JOUST_READ_BYTE(ObjectScreenWrapXLeftEdgeLUT, x));
		W8Array(GameObjectXCoordHi, x, xpos);
		if(ObjectSlotCanBeRemovedOnWrap(x) && ObjectStateRemovedOnWrap(R8Array(GameObjectState, x))){
			if(R8Array(GameObjectState, x) == State_Hit){
				KillBird(x);
			}else{
				RemovePterry(x);
			}
			return;
		}
	}else if(ObjectXPastLeftWrapEdge(xpos, JOUST_READ_BYTE(ObjectScreenWrapXLeftEdgeLUT, x))){
		xpos = GetWrappedXAfterLeftExit(JOUST_READ_BYTE(ObjectScreenWrapXRightEdgeLUT, x));
		W8Array(GameObjectXCoordHi, x, xpos);
		if(ObjectSlotCanBeRemovedOnWrap(x) && ObjectStateRemovedOnWrap(R8Array(GameObjectState, x))){
			if(R8Array(GameObjectState, x) == State_Hit){
				KillBird(x);
			}else{
				RemovePterry(x);
			}
			return;
		}
	}

	if(ObjectUsesGravity(R8Array(ObjectBirdLevelAndType, x), R8Array(GameObjectInAir, x))){
		u16 v = ApplyGravityAndClampYVelocity(
			R8Array(GameObjectYVelocityLo, x),
			R8Array(GameObjectYVelocityHi, x),
			R8(Temp64WeightFactor),
			R8(Temp62MaxFallSpeed),
			R8(Temp63MaxRiseSpeedNeg));
		W8Array(GameObjectYVelocityHi, x, (u8)(v >> 8u));
		W8Array(GameObjectYVelocityLo, x, (u8)v);
	}

	carry = 0u;
	W8Array(GameObjectYCoordLo, x, adc8(R8Array(GameObjectYVelocityLo, x), R8Array(GameObjectYCoordLo, x), &carry));
	W8Array(GameObjectYCoordHi, x, adc8(R8Array(GameObjectYCoordHi, x), R8Array(GameObjectYVelocityHi, x), &carry));

	if(ObjectPastTopBoundary(R8Array(GameObjectYCoordHi, x))){
		if(YVelocityIsUpward(R8Array(GameObjectYVelocityHi, x))){
			u16 v = GetTopBoundaryBounceVelocity(R8Array(GameObjectYVelocityLo, x), R8Array(GameObjectYVelocityHi, x));
			W8Array(GameObjectYVelocityHi, x, (u8)(v >> 8u));
			W8Array(GameObjectYVelocityLo, x, (u8)v);
		}
		W8Array(GameObjectYCoordHi, x, GetTopBoundaryY());
		return;
	}

	if(R8Array(GameObjectState, x) == State_TrollHasBird){
		UpdateAirborneObjectPhysics(x);
		return;
	}
	if(R8Array(GameObjectYCoordHi, x) >= JOUST_READ_BYTE(TrollGrabHeight, x)){
		if(x >= 0x0Du){
			W8Array(GameObjectState, x, State_Dead);
			W8(EggsPresentCount, (u8)(R8(EggsPresentCount) - 1u));
			if(R8(EggsPresentCount) == 0u && R8(EnemyBirdCount) == 0u){
				SetupNextLevel();
			}
		}else{
			W8Array(GameObjectState, x, State_TrollHasBird);
		}
	}
}

static void StoreEggCollisionCoords(u8 x)
{
	W8Array(GameObjectXCoordHi, x, R8(Temp65));
	W8Array(GameObjectYCoordHi, x, R8(Temp66));
}

bool EggCollisionIsLanding(u8 collision)
{
	return (collision & 0x80u) != 0u;
}

bool EggCollisionHitsLeftSide(u8 collision)
{
	return (collision & 0x01u) != 0u;
}

bool EggCollisionHitsRightSide(u8 collision)
{
	return (collision & 0x08u) != 0u;
}

bool EggCollisionHitsVerticalSide(u8 collision)
{
	return (collision & 0x06u) != 0u;
}

u8 GetEggLandingVelocityThresholdLo(void)
{
	return 0x28u;
}

bool EggLandingVelocityIsSettled(u8 y_velocity_hi, u8 x_velocity, u8 y_velocity_lo)
{
	return y_velocity_hi == 0u && x_velocity == 0u && y_velocity_lo < GetEggLandingVelocityThresholdLo();
}

u16 GetEggTopBounceVelocity(u8 y_velocity_lo, u8 y_velocity_hi)
{
	u16 v = (u16)(((u16)y_velocity_hi << 8u) | y_velocity_lo);
	s16 sv = (s16)v;
	return (u16)(s16)(-sv / 2);
}

bool EggVerticalSideBounceReversesY(u8 y_velocity_hi)
{
	return (y_velocity_hi & 0x80u) != 0u;
}

u16 GetEggVerticalSideBounceVelocity(u8 y_velocity_lo, u8 y_velocity_hi)
{
	u16 v = (u16)(((u16)y_velocity_hi << 8u) | y_velocity_lo);
	if(EggVerticalSideBounceReversesY(y_velocity_hi)){
		v = (u16)(0u - v);
	}
	return v;
}

u8 DecelerateEggXVelocityValue(u8 x_velocity)
{
	return ((x_velocity & 0x80u) != 0u) ? (u8)(x_velocity + 1u) : (u8)(x_velocity - 1u);
}

u8 GetEggLeftSideBounceXVelocity(u8 x_velocity)
{
	return ((x_velocity & 0x80u) == 0u) ? (u8)(0u - x_velocity) : x_velocity;
}

u8 GetEggRightSideBounceXVelocity(u8 x_velocity)
{
	return ((x_velocity & 0x80u) != 0u) ? (u8)(0u - x_velocity) : x_velocity;
}

static void DecelerateEggXVelocity(u8 x)
{
	W8Array(GameObjectXVelocity, x, DecelerateEggXVelocityValue(R8Array(GameObjectXVelocity, x)));
}

void UpdateEggPhysicsAndPlatformInteraction(u8 x)
{
	u8 y = ClampPhysicsXVelocityLutIndex(
		GetPhysicsXVelocityLutIndex(R8Array(GameObjectXVelocity, x)),
		R8(Temp60MinPhysicsXSpeedIndex),
		R8(Temp61MaxPhysicsXSpeedIndex));
	u8 carry;
	u8 collision;

	W8Array(GameObjectXVelocity, x, GetPhysicsXVelocityFromLutIndex(y));

	carry = 0u;
	W8Array(GameObjectXCoordLo, x, adc8(R8Array(GameObjectXCoordLo, x), JOUST_READ_BYTE(XPositionIncrementTableLoLUT, y), &carry));
	W8Array(GameObjectXCoordHi, x, adc8(R8Array(GameObjectXCoordHi, x), JOUST_READ_BYTE(XPositionIncrementTableHiLUT, y), &carry));

	if(ObjectXPastRightWrapEdge(R8Array(GameObjectXCoordHi, x), JOUST_READ_BYTE(ObjectScreenWrapXRightEdgeLUT, x))){
		W8Array(GameObjectXCoordHi, x, GetWrappedXAfterRightExit(JOUST_READ_BYTE(ObjectScreenWrapXLeftEdgeLUT, x)));
	}else if(ObjectXPastLeftWrapEdge(R8Array(GameObjectXCoordHi, x), JOUST_READ_BYTE(ObjectScreenWrapXLeftEdgeLUT, x))){
		W8Array(GameObjectXCoordHi, x, GetWrappedXAfterLeftExit(JOUST_READ_BYTE(ObjectScreenWrapXRightEdgeLUT, x)));
	}

	{
		u16 v = ApplyGravityAndClampYVelocity(
			R8Array(GameObjectYVelocityLo, x),
			R8Array(GameObjectYVelocityHi, x),
			R8(Temp64WeightFactor),
			R8(Temp62MaxFallSpeed),
			R8(Temp63MaxRiseSpeedNeg));
		W8Array(GameObjectYVelocityHi, x, (u8)(v >> 8u));
		W8Array(GameObjectYVelocityLo, x, (u8)v);
	}

	carry = 0u;
	W8Array(GameObjectYCoordLo, x, adc8(R8Array(GameObjectYVelocityLo, x), R8Array(GameObjectYCoordLo, x), &carry));
	W8Array(GameObjectYCoordHi, x, adc8(R8Array(GameObjectYCoordHi, x), R8Array(GameObjectYVelocityHi, x), &carry));

	collision = SelectEggCollisionPointAndCheck(x);
	if(collision == 0u){
		return;
	}
	W8Array(GameObjectDirection, x, 0u);

	if(EggCollisionIsLanding(collision)){
		if(EggLandingVelocityIsSettled(R8Array(GameObjectYVelocityHi, x), R8Array(GameObjectXVelocity, x), R8Array(GameObjectYVelocityLo, x))){
			W8Array(GameObjectDirection, x, 0u);
			W8Array(ObjectWiggleAnimation, x, 0u);
			W8Array(GameObjectInAir, x, 0u);
			W8Array(GameObjectYVelocityLo, x, 0u);
			CalculateLevelDifficultyRandomTimer();
			W8Array(GameObjectCountdownLo, x, R8(Temp5E));
			W8Array(GameObjectCountdownHi, x, R8(Temp5F));
			StoreEggCollisionCoords(x);
			return;
		}
		{
			u16 v = GetEggTopBounceVelocity(R8Array(GameObjectYVelocityLo, x), R8Array(GameObjectYVelocityHi, x));
			W8Array(GameObjectYVelocityHi, x, (u8)(v >> 8u));
			W8Array(GameObjectYVelocityLo, x, (u8)v);
		}
		if(R8Array(GameObjectXVelocity, x) != 0u){
			DecelerateEggXVelocity(x);
			StoreEggCollisionCoords(x);
		}
		return;
	}

	if(EggCollisionHitsLeftSide(collision)){
		W8Array(GameObjectXVelocity, x, GetEggLeftSideBounceXVelocity(R8Array(GameObjectXVelocity, x)));
		StoreEggCollisionCoords(x);
		return;
	}
	if(EggCollisionHitsVerticalSide(collision)){
		u16 v = GetEggVerticalSideBounceVelocity(R8Array(GameObjectYVelocityLo, x), R8Array(GameObjectYVelocityHi, x));
		W8Array(GameObjectYVelocityHi, x, (u8)(v >> 8u));
		W8Array(GameObjectYVelocityLo, x, (u8)v);
		DecelerateEggXVelocity(x);
		StoreEggCollisionCoords(x);
		return;
	}
	if(EggCollisionHitsRightSide(collision)){
		W8Array(GameObjectXVelocity, x, GetEggRightSideBounceXVelocity(R8Array(GameObjectXVelocity, x)));
		StoreEggCollisionCoords(x);
	}
}

static void RemovePterry(u8 x)
{
	u16 timer;

	W8Array(GameObjectState, x, State_Dead);
	if(R8(PterryAliveCount) != 0u){
		W8(PterryAliveCount, (u8)(R8(PterryAliveCount) - 1u));
	}
	UpdatePterryRespawnTimer();
	timer = HalvePterryCountdownTimer(R8(PterryCountdownLo), R8(PterryCountdownHi));
	W8(PterryCountdownLo, (u8)timer);
	W8(PterryCountdownHi, (u8)(timer >> 8u));
}

static void KillBird(u8 x)
{
	W8Array(GameObjectState, x, State_Dead);
	W8Array(GameObjectAlive, x, 0u);
	if(x < 2u){
		if(joust_s8(R8Array(P0Lives, x)) >= 0){
			SpawnNewBird(x);
		}else{
			W8Array(GameObjectState, x, State_Dead);
		}
		return;
	}
	W8(EnemyBirdCount, (u8)(R8(EnemyBirdCount) - 1u));
	if(R8(EnemyBirdCount) == 0u && R8(EggsPresentCount) == 0u){
		SetupNextLevel();
	}
}

u8 GetRandomTimerDifficultyLoopCounter(u8 difficulty)
{
	return (u8)(DifficultyLoopCounterBase - difficulty);
}

u8 GetRandomTimerDifficultyAddCount(u8 difficulty)
{
	return (u8)(GetRandomTimerDifficultyLoopCounter(difficulty) + 1u);
}

u8 GetRandomTimerLevelTerm(u8 level)
{
	return (u8)(TimerLevelCalcBaseValue - level);
}

u8 GetRandomTimerCarryIntoRand(u8 level)
{
	return (u8)((GetRandomTimerLevelTerm(level) & 0x20u) != 0u);
}

u16 BuildPterryRespawnTimerFromRandom(u8 random_lo, u8 random_hi, u8 carry_in)
{
	u8 carry = (u8)(carry_in != 0u);
	u8 shifted_lo = (u8)((random_lo << 1u) | carry);
	u8 shifted_hi;
	u16 sum;

	carry = (u8)((random_lo & 0x80u) != 0u);
	shifted_hi = (u8)((random_hi << 1u) | carry);
	carry = (u8)((random_hi & 0x80u) != 0u);
	sum = (u16)shifted_lo + 0x80u + carry;
	shifted_lo = (u8)sum;
	carry = (u8)(sum >> 8u);
	sum = (u16)shifted_hi + carry;
	return (u16)(((u16)((u8)sum) << 8u) | shifted_lo);
}

u8 GetPterryRespawnTimerFinalCarry(u8 random_lo, u8 random_hi, u8 carry_in)
{
	u8 carry = (u8)(carry_in != 0u);
	u8 shifted_lo = (u8)((random_lo << 1u) | carry);
	u8 shifted_hi;
	u16 sum;

	carry = (u8)((random_lo & 0x80u) != 0u);
	shifted_hi = (u8)((random_hi << 1u) | carry);
	carry = (u8)((random_hi & 0x80u) != 0u);
	sum = (u16)shifted_lo + 0x80u + carry;
	carry = (u8)(sum >> 8u);
	sum = (u16)shifted_hi + carry;
	return (u8)(sum >> 8u);
}

u16 HalvePterryCountdownTimer(u8 lo, u8 hi)
{
	return (u16)((((u16)hi << 8u) | lo) >> 1u);
}

u8 GetDemoPterryCountdownLo(void)
{
	return 0xB0u;
}

u8 GetDemoPterryCountdownHi(void)
{
	return 0x01u;
}

void CalculateLevelDifficultyRandomTimer(void)
{
	u8 hi = InitialTimerHiByteValue;
	u8 loops = GetRandomTimerDifficultyLoopCounter(R8(Difficulty));
	u8 carry_into_rand;
	u8 lo;

	/*
	 * Original 6502 path:
	 *   LDA #$27 / SEC / SBC Level / ASL / ASL / ASL
	 * The carry from the third ASL is both added to Temp5F and then
	 * preserved into ReturnRandInA. ReturnRandInA also returns with carry
	 * from its final ADC, and the first ADC #$40 in the difficulty loop
	 * consumes that carry. DEX/BPL do not disturb carry, so each loop
	 * iteration chains the previous ADC carry into the next one.
	 */
	carry_into_rand = GetRandomTimerCarryIntoRand(R8(Level));
	if(carry_into_rand != 0u){
		hi = (u8)(hi + 1u);
	}

	lo = ReturnRandInAWithCarry(carry_into_rand);
	for(;;){
		lo = Cpu_ADC(lo, RandomTimerLoopAddend);
		if(Cpu_GetCarry() != 0u){
			hi = (u8)(hi + 1u);
		}
		loops = (u8)(loops - 1u);
		if((loops & 0x80u) != 0u){
			break;
		}
	}
	W8(Temp5E, lo);
	W8(Temp5F, hi);
}

void UpdatePterryRespawnTimer(void)
{
	u8 random_lo;
	u8 random_hi;
	u8 carry_in;
	u8 shifted_lo;
	u8 shifted_hi;
	u16 timer;

	if(R8(DemoMode) != 0u){
		W8(PterryCountdownLo, GetDemoPterryCountdownLo());
		W8(PterryCountdownHi, GetDemoPterryCountdownHi());
		return;
	}
	CalculateLevelDifficultyRandomTimer();

	/*
	 * Original uses ROL Temp5E / ROL Temp5F, not a clean 16-bit shift.
	 * The incoming carry is whatever CalculateLevelDifficultyRandomTimer left
	 * after its final ADC #$40, then the ROL/ADC chain continues into the
	 * final +$80 countdown bias.
	 */
	random_lo = R8(Temp5E);
	random_hi = R8(Temp5F);
	carry_in = Cpu_GetCarry();
	timer = BuildPterryRespawnTimerFromRandom(random_lo, random_hi, carry_in);
	shifted_lo = (u8)((random_lo << 1u) | (u8)(carry_in != 0u));
	shifted_hi = (u8)((random_hi << 1u) | (u8)((random_lo & 0x80u) != 0u));
	W8(Temp5E, shifted_lo);
	W8(Temp5F, shifted_hi);
	W8(PterryCountdownLo, (u8)timer);
	W8(PterryCountdownHi, (u8)(timer >> 8u));
	Cpu_SetCarry(GetPterryRespawnTimerFinalCarry(random_lo, random_hi, carry_in));
}

u8 GetPlayerDeathScoreHi(void)
{
	return 0x00u;
}

u8 GetPlayerDeathScoreLo(void)
{
	return 0x05u;
}

bool ShouldForcePterryCountdownAfterPlayerDeath(u8 pterry_countdown_hi)
{
	return pterry_countdown_hi == 0u;
}

u8 GetPlayerDeathNextState(u8 previous_state)
{
	return (previous_state == State_Dead) ? State_Born1 : State_Hit;
}

u8 GetPlayerDeathRespawnCountdown(void)
{
	return 0x1Eu;
}

u8 GetPlayerDeathExplosionY(u8 previous_state, u8 object_y)
{
	if(previous_state == State_Dead){
		return (u8)(object_y - 8u);
	}
	return object_y;
}

u8 GetPlayerDeathExplosionSchedulerSlot(u8 player_index)
{
	return (u8)(5u + player_index);
}

u8 GetPlayerDeathExplosionRoutineIndex(void)
{
	return 0x16u;
}

u8 GetPlayerHitTimerResetValue(u8 bird_type)
{
	return JOUST_READ_BYTE(AITimerCloseDefensive_ByType, bird_type & 0x03u);
}

bool PterryShouldLeaveAfterPlayerDeath(u8 state, u8 defeated_flag)
{
	return state != State_Dead &&
		state != PterryState_DefeatedVisual &&
		defeated_flag == 1u;
}

u8 GetPterryLeavingVelocityForDirection(u8 direction)
{
	return ((direction & 0x80u) != 0u) ? 0xFBu : 0x05u;
}

void StartPlayerDeath(u8 x)
{
	u8 previous_state;
	u8 type;

	if(ShouldForcePterryCountdownAfterPlayerDeath(R8(PterryCountdownHi))){
		W8(PterryCountdownHi, 1u);
	}
	W8(LevelWasSurvived, 0u);
	W8(Temp61ScoreAdd, GetPlayerDeathScoreHi());
	W8(Temp62ScoreAdd, GetPlayerDeathScoreLo());
	UpdatePlayerScoreAndBonus(x);

	if(R8Array(GameObjectSkidDirection, x) != 0u){
		SilenceSFXIfPlaying(SFX_Skid);
	}
	ScheduleSFX(SFX_BirdExplosion);
	DeadPlayerChecks(x);

	previous_state = R8Array(GameObjectState, x);
	W8Array(GameObjectState, x, GetPlayerDeathNextState(previous_state));
	W8Array(PlayerExplosionYCoord, x, GetPlayerDeathExplosionY(previous_state, R8Array(GameObjectYCoordHi, x)));
	if(previous_state == State_Dead){
		W8Array(GameObjectCountdownLo, x, GetPlayerDeathRespawnCountdown());
	}else{
		type = R8Array(ObjectBirdLevelAndType, x);
		W8Array(GameObjectTimerResetValue, x, GetPlayerHitTimerResetValue(type));
		W8Array(GameObjectAlive, x, 0u);
	}
	W8Array(PlayerExplosionXCoord, x, R8Array(GameObjectXCoordHi, x));
	W8(ESRoutineIndex + GetPlayerDeathExplosionSchedulerSlot(x), GetPlayerDeathExplosionRoutineIndex());
	W8Array(P0DeathState, x, 0u);

	for(u8 y = 0x0Au; y < 0x0Du; y++){
		if(PterryShouldLeaveAfterPlayerDeath(R8Array(GameObjectState, y), R8Array(PterryDefeatedFlag, y))){
			W8Array(GameObjectState, y, PterryState_Leaving);
			W8Array(GameObjectXVelocity, y, GetPterryLeavingVelocityForDirection(R8Array(GameObjectDirection, y)));
		}
	}
}
