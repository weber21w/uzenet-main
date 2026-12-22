#include "joust7800_flash.h"
#include "joust7800_game.h"
#include "joust7800_consts.h"
#include "joust7800_platform.h"
#include "joust7800_ram.h"
#include "joust7800_tables.h"

#define PTERRY_SPAWN_Y_COORD_MASK 0x03u
#define PTERRY_SPAWN_XDIRVEL_MASK 0x01u
#define PTERRY_MIN_SPAWN_DIST_X 0x30u
#define PTERRY_MIN_SPAWN_DIST_Y 0x20u

const u8 PterrySpawnYCoordLUT[4] JOUST_FLASH = {0x94u, 0x52u, 0x52u, 0x15u};
const u8 PterrySpawnXCoordLUT[2] JOUST_FLASH = {0x15u, 0xBAu};
const u8 PterrySpawnDirectionLUT[2] JOUST_FLASH = {Direction_Right, Direction_Left};
const u8 PterrySpawnXVelocityLUT[2] JOUST_FLASH = {0x05u, 0xFBu};
const u8 PterryFrameIndexAdjustmentLUT[4] JOUST_FLASH = {0xFFu, 0x01u, 0x01u, 0xFFu};

u8 GetPterrySpawnYIndex(u8 random_value)
{
	return (u8)(random_value & PTERRY_SPAWN_Y_COORD_MASK);
}

u8 GetPterrySpawnXDirVelIndex(u8 random_value)
{
	return (u8)(random_value & PTERRY_SPAWN_XDIRVEL_MASK);
}

u8 GetPterrySpawnYCoord(u8 y_index)
{
	return JOUST_READ_BYTE(PterrySpawnYCoordLUT, y_index & PTERRY_SPAWN_Y_COORD_MASK);
}

u8 GetPterrySpawnXCoord(u8 x_index)
{
	return JOUST_READ_BYTE(PterrySpawnXCoordLUT, x_index & PTERRY_SPAWN_XDIRVEL_MASK);
}

u8 GetPterrySpawnDirection(u8 x_index)
{
	return JOUST_READ_BYTE(PterrySpawnDirectionLUT, x_index & PTERRY_SPAWN_XDIRVEL_MASK);
}

u8 GetPterrySpawnXVelocity(u8 x_index)
{
	return JOUST_READ_BYTE(PterrySpawnXVelocityLUT, x_index & PTERRY_SPAWN_XDIRVEL_MASK);
}

u8 GetPterryMinimumSpawnDistanceX(void)
{
	return PTERRY_MIN_SPAWN_DIST_X;
}

u8 GetPterryMinimumSpawnDistanceY(void)
{
	return PTERRY_MIN_SPAWN_DIST_Y;
}

static u8 abs_like_6502_pterry_spawn(u8 obj, u8 player, bool y_axis)
{
	u8 a = (u8)(obj - player);
	if((a & 0x80u) != 0u){
		return a;
	}
	a ^= 0xFFu;
	if(!y_axis){
		a = (u8)(a + 1u);
	}
	return a;
}

u8 GetPterrySpawnXProximityMetric(u8 pterry_x, u8 player_x)
{
	return abs_like_6502_pterry_spawn(pterry_x, player_x, false);
}

u8 GetPterrySpawnYProximityMetric(u8 pterry_y, u8 player_y)
{
	return abs_like_6502_pterry_spawn(pterry_y, player_y, true);
}

bool PterrySpawnTooCloseToPlayer(u8 pterry_x, u8 pterry_y, u8 player_x, u8 player_y)
{
	u8 dx = GetPterrySpawnXProximityMetric(pterry_x, player_x);
	if(dx < GetPterryMinimumSpawnDistanceX()){
		u8 dy = GetPterrySpawnYProximityMetric(pterry_y, player_y);
		return dy < GetPterryMinimumSpawnDistanceY();
	}
	return false;
}

bool PterryStateBlocksCountdownSpawn(u8 state)
{
	return state == State_Born2 || state == State_Invincible || state == State_Born1;
}

bool PterryCountdownDisabledForDifficulty(u8 difficulty)
{
	return difficulty == Difficulty_Beginner;
}

bool PterryAliveCountAtMax(u8 alive_count)
{
	return alive_count == 3u;
}

u8 StepPterryCountdownLo(u8 lo)
{
	return (u8)(lo - 1u);
}

bool PterryCountdownLoBorrowed(u8 stepped_lo)
{
	return stepped_lo == 0xFFu;
}

u8 StepPterryCountdownHiOnBorrow(u8 hi)
{
	return (u8)(hi - 1u);
}

bool PterryCountdownExpired(u8 hi)
{
	return (hi & 0x80u) != 0u;
}

u8 GetFirstPterryObjectSlot(void)
{
	return 0x0Au;
}

u8 GetLastPterryObjectSlot(void)
{
	return 0x0Cu;
}

u8 GetPterrySpawnBlockScanStartSlot(void)
{
	return 0x09u;
}

u8 GetPterrySpawnBlockScanEndSlot(void)
{
	return 0x02u;
}

u8 GetPterryCountdownDelayWhenSpawnBlocked(u8 lo)
{
	return (u8)(lo + 1u);
}

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_GAMEPLAY_REFERENCE)
extern u8 AdjustBirdYBasedOnAltitude(u8 x);
extern void PterryFindBestTarget(u8 x);
#define FindBestTargetForGameObject PterryFindBestTarget
#else
static u8 abs_diff_u8(u8 a, u8 b)
{
	u8 v = (u8)(a - b);
	if((v & 0x80u) != 0u){
		v = (u8)((v ^ 0xFFu) + 1u);
	}
	return v;
}

static u8 AdjustBirdYBasedOnAltitude(u8 x)
{
	u8 type = R8Array(ObjectBirdLevelAndType, x);
	u8 y = R8Array(GameObjectYCoordHi, x);
	u8 dist_low = abs_diff_u8(y, 0x94u);
	u8 dist_mid = abs_diff_u8(y, 0x52u);
	u8 dist_high = abs_diff_u8(y, 0x15u);

	if(dist_low < 2u || dist_mid < 2u || dist_high < 2u){
		return JOUST_READ_BYTE(AITimerCloseDefensive_ByType, type);
	}
	if(dist_high < dist_mid && dist_high < dist_low){
		return (y >= 0x15u) ? JOUST_READ_BYTE(AITimerApproachPassive_ByType, type) : JOUST_READ_BYTE(AITimerEngagePassive_ByType, type);
	}
	if(dist_mid < dist_low){
		return (y >= 0x52u) ? JOUST_READ_BYTE(AITimerApproachPassive_ByType, type) : JOUST_READ_BYTE(AITimerEngagePassive_ByType, type);
	}
	return (y < 0x94u) ? JOUST_READ_BYTE(AITimerEngagePassive_ByType, type) : JOUST_READ_BYTE(AITimerApproachPassive_ByType, type);
}

static void CalculateProximityMetric(u8 x, u8 y)
{
	u8 xdist = abs_diff_u8(R8Array(GameObjectXCoordHi, x), R8Array(GameObjectXCoordHi, y));
	u8 ydist = abs_diff_u8(R8Array(GameObjectYCoordHi, x), R8Array(GameObjectYCoordHi, y));
	W8(Temp5F, (u8)(xdist >> 2u));
	W8(Temp5E, (u8)(ydist + R8(Temp5F)));
}

static void FindBestTargetForGameObject(u8 x)
{
	u8 y = (x < 2u) ? 0x18u : 0x01u;
	u8 stop = (x < 2u) ? 0x02u : 0x00u;
	u8 best = 0xFFu;

	W8(Temp61, 0xFFu);
	W8Array(GameObjectPreyIndex, x, 0xFFu);
	for(;;){
		u8 state = R8Array(GameObjectState, y);
		bool valid = false;
		if(state != State_Dead){
			if(state <= State_Normal){
				valid = true;
			}else if(state < State_BirdSeekingRider && state >= PterryState_Normal){
				valid = true;
			}
		}
		if(valid){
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
extern void SetPterryInitialSpawnParameters(u8 x);
#else
static void SetPterryInitialSpawnParameters(u8 x)
{
	for(u8 attempts = 0u; attempts < 0xFFu; attempts++){
		u8 y_index = GetPterrySpawnYIndex(ReturnRandInA());
		u8 x_index = GetPterrySpawnXDirVelIndex(ReturnRandInA());
		u8 player = R8(PlayerCount);
		bool too_close = false;

		W8Array(GameObjectYCoordHi, x, GetPterrySpawnYCoord(y_index));
		W8Array(GameObjectXCoordHi, x, GetPterrySpawnXCoord(x_index));
		W8Array(GameObjectDirection, x, GetPterrySpawnDirection(x_index));
		W8Array(GameObjectXVelocity, x, GetPterrySpawnXVelocity(x_index));
		W8Array(GameObjectXCoordLo, x, 0u);
		W8Array(GameObjectYCoordLo, x, 0u);
		W8Array(GameObjectAnimationDelay, x, 0u);
		W8Array(PterryDefeatedFlag, x, 0u);

		for(;;){
			if(PterrySpawnTooCloseToPlayer(
				R8Array(GameObjectXCoordHi, x),
				R8Array(GameObjectYCoordHi, x),
				R8Array(GameObjectXCoordHi, player),
				R8Array(GameObjectYCoordHi, player))){
				too_close = true;
				break;
			}
			if(player == 0u){
				break;
			}
			player--;
		}
		if(!too_close){
			return;
		}
	}
}

#endif

#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_GAMEPLAY_REFERENCE)
static void DividePterryCountdownByTwo(void)
{
	u16 timer = HalvePterryCountdownTimer(R8(PterryCountdownLo), R8(PterryCountdownHi));
	W8(PterryCountdownLo, (u8)timer);
	W8(PterryCountdownHi, (u8)(timer >> 8u));
}

static void InitializeNewPterryObject(u8 x)
{
	W8Array(GameObjectState, x, PterryState_Normal);
	W8Array(ObjectBirdLevelAndType, x, 4u);
	W8Array(GameObjectYVelocityHi, x, 0u);
	W8Array(GameObjectYVelocityLo, x, 0u);
	W8Array(GameObjectAnimationCounter, x, 3u);
	W8Array(GameObjectAnimationFrame, x, 2u);
	W8Array(GameObjectChargingTimer, x, 0xFAu);
	W8Array(GameObjectAITimerLo, x, 2u);
	SetPterryInitialSpawnParameters(x);

	if(x == 0x0Au && R8(PterryAgressionFlag) == 2u && R8(PterryAgressionFlag + 1u) == 2u){
		W8(PterryCountdownHi, 0u);
		W8(PterryCountdownLo, 0x14u);
		return;
	}

	UpdatePterryRespawnTimer();
	DividePterryCountdownByTwo();
}

static void SpawnPterryFromCountdown(void)
{
	for(u8 x = GetPterrySpawnBlockScanStartSlot(); x >= GetPterrySpawnBlockScanEndSlot(); x--){
		u8 state = R8Array(GameObjectState, x);
		if(PterryStateBlocksCountdownSpawn(state)){
			W8(PterryCountdownLo, GetPterryCountdownDelayWhenSpawnBlocked(R8(PterryCountdownLo)));
			return;
		}
		if(x == GetPterrySpawnBlockScanEndSlot()){
			break;
		}
	}

	ScheduleSFX(SFX_PterryArrival);
	W8(PterryAliveCount, (u8)(R8(PterryAliveCount) + 1u));
	for(u8 x = GetFirstPterryObjectSlot(); x <= GetLastPterryObjectSlot(); x++){
		if(R8Array(GameObjectState, x) == State_Dead){
			InitializeNewPterryObject(x);
			return;
		}
	}
}

void RunPterryCountdown(void)
{
	u8 lo;
	u8 hi;

	if(PterryCountdownDisabledForDifficulty(R8(Difficulty))){
		return;
	}
	if(PterryAliveCountAtMax(R8(PterryAliveCount))){
		return;
	}

	lo = StepPterryCountdownLo(R8(PterryCountdownLo));
	W8(PterryCountdownLo, lo);
	hi = R8(PterryCountdownHi);
	if(PterryCountdownExpired(hi)){
		SpawnPterryFromCountdown();
		return;
	}
	if(PterryCountdownLoBorrowed(lo)){
		hi = StepPterryCountdownHiOnBorrow(hi);
		W8(PterryCountdownHi, hi);
	}
	if(PterryCountdownExpired(hi)){
		SpawnPterryFromCountdown();
	}
}

#endif

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_GAMEPLAY_REFERENCE)
extern void SetPterryNormalVelocity(u8 x);
extern void SetPterryVelocityForChargingScreen(u8 x);
extern void UpdatePterryTargetingAndVerticalVelocity(u8 x, u8 vy_hi);
extern void ProcessPterryAIAndAnimation(u8 x);
#else
static void SetPterryNormalVelocity(u8 x)
{
	W8Array(GameObjectXVelocity, x, ((R8Array(GameObjectDirection, x) & 0x80u) != 0u) ? 0xFDu : 0x03u);
}

static void SetPterryVelocityForChargingScreen(u8 x)
{
	W8Array(GameObjectXVelocity, x, ((R8Array(GameObjectDirection, x) & 0x80u) != 0u) ? 0xFBu : 0x05u);
}

static void UpdatePterryTargetingAndVerticalVelocity(u8 x, u8 vy_hi)
{
	W8Array(GameObjectYVelocityHi, x, vy_hi);
	if(R8Array(GameObjectAnimationDelay, x) != 0u){
		W8Array(GameObjectAnimationDelay, x, (u8)(R8Array(GameObjectAnimationDelay, x) - 1u));
		return;
	}

	u8 y = R8Array(GameObjectAnimationCounter, x) & 0x03u;
	W8Array(GameObjectAnimationFrame, x, (u8)(R8Array(GameObjectAnimationFrame, x) + JOUST_READ_BYTE(PterryFrameIndexAdjustmentLUT, y)));
	W8Array(GameObjectAnimationCounter, x, (u8)(R8Array(GameObjectAnimationCounter, x) - 1u));
	if((R8Array(GameObjectAnimationCounter, x) & 0x80u) != 0u){
		W8Array(GameObjectAnimationCounter, x, 3u);
	}
	W8Array(GameObjectAnimationDelay, x, 4u);
}

static void ProcessPterryAIAndAnimation(u8 x)
{
	u8 prey;
	u8 target_y;

	if(R8Array(GameObjectAITimerLo, x) != 0u){
		W8Array(GameObjectAITimerLo, x, (u8)(R8Array(GameObjectAITimerLo, x) - 1u));
		UpdatePterryTargetingAndVerticalVelocity(x, 0u);
		return;
	}

	W8Array(GameObjectAITimerLo, x, 2u);
	FindBestTargetForGameObject(x);
	prey = R8Array(GameObjectPreyIndex, x);
	if((prey & 0x80u) != 0u){
		UpdatePterryTargetingAndVerticalVelocity(x, AdjustBirdYBasedOnAltitude(x));
		return;
	}

	target_y = (u8)(R8Array(GameObjectYCoordHi, prey) + 2u);
	if(target_y >= R8Array(GameObjectYCoordHi, x)){
		UpdatePterryTargetingAndVerticalVelocity(x, 1u);
		return;
	}
	target_y = (u8)(target_y + 1u);
	if(target_y < R8Array(GameObjectYCoordHi, x)){
		UpdatePterryTargetingAndVerticalVelocity(x, 0xFFu);
		return;
	}
	UpdatePterryTargetingAndVerticalVelocity(x, 0u);
}

#endif

#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_GAMEPLAY_REFERENCE)
static bool ProcessPterryPlatformCollision(u8 x)
{
	u8 collision = CheckPterryPlatformCollision(x);

	if(collision == 0u){
		return false;
	}

	if((collision & 0x80u) != 0u){
		/* BMI path: bottom-platform hit, then finalize bounce. */
		W8Array(GameObjectYCoordHi, x, (u8)(R8Array(GameObjectYCoordHi, x) + 2u));
	}else if((collision & 0x01u) != 0u){
		/* First LSR carry: hit right side, face left and reverse X. */
		W8Array(GameObjectDirection, x, Direction_Left);
		W8Array(GameObjectXVelocity, x, (u8)(0u - R8Array(GameObjectXVelocity, x)));
	}else if((collision & 0x06u) != 0u){
		/* Second/third LSR carries: top or shallow-platform hit. */
		W8Array(GameObjectYCoordHi, x, (u8)(R8Array(GameObjectYCoordHi, x) - 2u));
	}else if((collision & 0x08u) != 0u){
		/* Fourth LSR carry: hit left side, face right and reverse X. */
		W8Array(GameObjectDirection, x, Direction_Right);
		W8Array(GameObjectXVelocity, x, (u8)(0u - R8Array(GameObjectXVelocity, x)));
	}else{
		return false;
	}

	ScheduleSFX(SFX_BirdPlatformBounce);
	W8Array(GameObjectXCoordHi, x, R8(Temp65));
	W8Array(GameObjectYCoordHi, x, R8(Temp66));
	return true;
}

static void RunPterryDefeatedVisual(u8 x)
{
	W8Array(GameObjectXCoordLo, x, (u8)(R8Array(GameObjectXCoordLo, x) - 1u));
	if(R8Array(GameObjectXCoordLo, x) != 0u){
		return;
	}
	W8Array(GameObjectAnimationFrame, x, (u8)(R8Array(GameObjectAnimationFrame, x) + 1u));
	W8Array(GameObjectYCoordLo, x, (u8)(R8Array(GameObjectYCoordLo, x) - 1u));
	if(R8Array(GameObjectYCoordLo, x) != 0u){
		W8Array(GameObjectXCoordLo, x, 0x0Au);
		return;
	}

	W8Array(GameObjectState, x, State_Dead);
	W8(PterryAliveCount, (u8)(R8(PterryAliveCount) - 1u));
	W8Array(PterryDefeatedFlag, x, 1u);
	W8(TempPterryCoordY, R8Array(GameObjectYCoordHi, x));
	W8(TempPterryCoordX, R8Array(GameObjectXCoordHi, x));
	W8(TempPterryScoreValue, 3u);
	CreateScorePopupAtObjectLocation();
}

void RunPterryProcessing(u8 x)
{
	u8 state = R8Array(GameObjectState, x);

	if(state == State_Dead){
		return;
	}
	if(state == PterryState_DefeatedVisual){
		RunPterryDefeatedVisual(x);
		Video_AddSpriteStub(x);
		return;
	}

	(void)ProcessPterryPlatformCollision(x);
	UpdateAirborneObjectPhysics(x);

	state = R8Array(GameObjectState, x);
	if(state == PterryState_Leaving){
		SetPterryVelocityForChargingScreen(x);
		UpdatePterryTargetingAndVerticalVelocity(x, AdjustBirdYBasedOnAltitude(x));
		Video_AddSpriteStub(x);
		return;
	}
	if(state == PterryState_Normal){
		if(R8Array(GameObjectChargingTimer, x) == 0u){
			ScheduleSFX(SFX_PterryCharging);
			W8Array(GameObjectState, x, PterryState_Charging);
			W8Array(GameObjectAnimationFrame, x, 2u);
			W8Array(GameObjectAnimationCounter, x, 3u);
			W8Array(GameObjectYVelocityHi, x, 0u);
			W8Array(GameObjectYVelocityLo, x, 0u);
			W8Array(GameObjectChargingTimer, x, 0x5Au);
			SetPterryVelocityForChargingScreen(x);
			Video_AddSpriteStub(x);
			return;
		}
		W8Array(GameObjectChargingTimer, x, (u8)(R8Array(GameObjectChargingTimer, x) - 1u));
		ProcessPterryAIAndAnimation(x);
		Video_AddSpriteStub(x);
		return;
	}

	if(R8Array(GameObjectChargingTimer, x) == 0u){
		W8Array(GameObjectState, x, PterryState_Normal);
		W8Array(GameObjectChargingTimer, x, 0xFAu);
		SetPterryNormalVelocity(x);
	}else{
		W8Array(GameObjectChargingTimer, x, (u8)(R8Array(GameObjectChargingTimer, x) - 1u));
	}
	Video_AddSpriteStub(x);
}

#endif
