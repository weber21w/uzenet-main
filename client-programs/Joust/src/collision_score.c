#include "joust7800_flash.h"
#include "joust7800_game.h"
#include "joust7800_consts.h"
#include "joust7800_platform.h"
#include "joust7800_ram.h"
#include "joust7800_tables.h"

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
u8 AddScoreBcdByte(u8 a, u8 b, u8 carry_in, u8 *carry_out)
{
	u16 lo = (u16)(a & 0x0Fu) + (u16)(b & 0x0Fu) + (u16)(carry_in != 0u);
	u16 hi;
	if(lo > 9u){
		lo += 6u;
	}
	hi = (u16)(a & 0xF0u) + (u16)(b & 0xF0u) + lo;
	if(hi > 0x99u){
		hi += 0x60u;
		*carry_out = 1u;
	}else{
		*carry_out = 0u;
	}
	return (u8)hi;
}
#endif

u8 GetKilledEnemyScoreHi(u8 bird_type)
{
	switch(bird_type){
		case 0u:
			return 0x00u;
		case 1u:
			return 0x01u;
		case 2u:
			return 0x01u;
		default:
			return 0x00u;
	}
}

u8 GetKilledEnemyScoreLo(u8 bird_type)
{
	switch(bird_type){
		case 0u:
			return 0x50u;
		case 1u:
			return 0x00u;
		case 2u:
			return 0x50u;
		default:
			return 0x05u;
	}
}

u8 GetStandingRiderPickupScorePopupValue(void)
{
	return 0x04u;
}

u8 GetStandingRiderPickupScoreHi(void)
{
	return 0x00u;
}

u8 GetStandingRiderPickupScoreLo(void)
{
	return 0x50u;
}

u8 GetEggPickupScoreLevelIndex(u8 current_level)
{
	return (current_level > 3u) ? 3u : current_level;
}

u8 GetEggPickupScorePopupValue(u8 current_level)
{
	return current_level;
}

u8 GetNextEggPickupPointLevel(u8 current_level)
{
	return JOUST_READ_BYTE(NextEggPointLevelLUT, GetEggPickupScoreLevelIndex(current_level));
}

u8 GetEggPickupScoreHi(u8 current_level)
{
	return JOUST_READ_BYTE(EggPointLevelScoreHiLUT, GetEggPickupScoreLevelIndex(current_level));
}

u8 GetEggPickupScoreLo(u8 current_level)
{
	return JOUST_READ_BYTE(EggPointLevelScoreLoLUT, GetEggPickupScoreLevelIndex(current_level));
}

u8 GetPterryDefeatScoreHi(void)
{
	return 0x01u;
}

u8 GetPterryDefeatScoreLo(void)
{
	return 0x00u;
}

bool ObjectIndexIsPlayer(u8 object_index)
{
	return object_index < MinEnemyBirdObjectIndex;
}

bool ObjectsAtSameJoustHeight(u8 y0, u8 y1)
{
	return y0 == y1;
}

u8 GetHigherJoustObject(u8 x, u8 y, u8 x_y, u8 y_y)
{
	return (x_y >= y_y) ? y : x;
}

u8 GetLowerJoustObject(u8 x, u8 y, u8 x_y, u8 y_y)
{
	return (x_y >= y_y) ? x : y;
}

u8 GetPlayerVsPlayerJoustScoreHi(u8 gladiator_flag)
{
	return (gladiator_flag != 0u) ? 0x03u : 0x02u;
}

u8 GetPlayerVsPlayerJoustScoreLo(void)
{
	return 0x00u;
}

u8 GetGladiatorScorePopupValue(void)
{
	return 0x05u;
}

u8 GetPterryJoustBandBaseY(u8 pterry_y)
{
	return (u8)(pterry_y - 2u);
}

bool PlayerYWithinPterryJoustBand(u8 player_y, u8 pterry_y)
{
	u8 base = GetPterryJoustBandBaseY(pterry_y);
	return player_y == base || player_y == (u8)(base + 1u) || player_y == (u8)(base + 2u);
}

bool PlayerDirectionBeatsPterry(u8 player_direction, u8 pterry_direction)
{
	return player_direction != pterry_direction;
}

bool PlayerWinsPterryJoust(u8 player_y, u8 pterry_y, u8 player_direction, u8 pterry_direction)
{
	return PlayerYWithinPterryJoustBand(player_y, pterry_y) &&
		PlayerDirectionBeatsPterry(player_direction, pterry_direction);
}

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
static void AwardBonusLife(u8 x)
{
	if(R8Array(P0Lives, x) != 0x7Fu){
		W8Array(P0Lives, x, (u8)(R8Array(P0Lives, x) + 1u));
		UpdatePlayerLivesDisplayed();
	}
	ScheduleSFX(SFX_FreeBird);
}

static void CheckForPlayerBonusLife(u8 x)
{
	u16 base = (x == 0u) ? P0ExtraLifeScore : P1ExtraLifeScore;
	u8 carry = 0u;
	W8(base + 1u, AddScoreBcdByte(R8(base + 1u), R8(Temp62ScoreAdd), carry, &carry));
	W8(base + 0u, AddScoreBcdByte(R8(base + 0u), R8(Temp61ScoreAdd), carry, &carry));
	if((R8(base) & 0x80u) != 0u){
		return;
	}
	W8(base, (u8)(R8(base) - 0x80u));
	AwardBonusLife(x);
}

void UpdatePlayerScoreAndBonus(u8 x)
{
	u16 score_base;
	u8 carry;

	if(joust_s8(R8Array(P0Lives, x)) < 0){
		UpdateScoreDisplay();
		return;
	}
	if(R8(DemoMode) != 0u){
		UpdateScoreDisplay();
		return;
	}

	/* Original code clears Temp60 before the 3-byte decimal add. */
	W8(Temp60ScoreAdd, 0u);
	score_base = (x == 0u) ? P0Score : P1Score;
	carry = 0u;
	W8(score_base + 2u, AddScoreBcdByte(R8(score_base + 2u), R8(Temp62ScoreAdd), carry, &carry));
	W8(score_base + 1u, AddScoreBcdByte(R8(score_base + 1u), R8(Temp61ScoreAdd), carry, &carry));
	W8(score_base + 0u, AddScoreBcdByte(R8(score_base + 0u), R8(Temp60ScoreAdd), carry, &carry));
	CheckForPlayerBonusLife(x);
	UpdateScoreDisplay();
}

void DeadPlayerChecks(u8 x)
{
	W8(LevelWasSurvived, 0u);
	W8Array(P0EggPointLevel, x, 0u);
	W8Array(P0Lives, x, (u8)(R8Array(P0Lives, x) - 1u));
	if(joust_s8(R8Array(P0Lives, x)) >= 0){
		return;
	}
	if((R8(P0Lives) ^ R8(P1Lives)) == 0u){
		if(R8(DemoMode) == 0u){
			W8(GameActiveFlag, 1u);
			DisplayGameMessage(0x0Bu);
		}
		return;
	}
	if(R8(DemoMode) == 0u){
		DisplayGameMessage((u8)(x + 0x08u));
		DisplayGameMessage(0x0Au);
	}
}

#endif

u8 GetObjectCollisionOffsetX(u8 object_index)
{
	return JOUST_READ_BYTE(ObjectOffsetXLUT, object_index);
}

u8 GetObjectCollisionOffsetY(u8 object_index)
{
	return JOUST_READ_BYTE(ObjectOffsetYLUT, object_index);
}

u8 GetObjectCollisionWidth(u8 object_index)
{
	return JOUST_READ_BYTE(ObjectCollisionWidthLUT, object_index);
}

u8 GetObjectCollisionHeight(u8 object_index)
{
	return JOUST_READ_BYTE(ObjectCollisionHeightLUT, object_index);
}

u8 GetObjectCollisionHeightForTarget(u8 object_index)
{
	return (object_index == PLAYER1_OBJECT_INDEX) ? PLAYER1_COLLISION_HEIGHT_SPECIAL : GetObjectCollisionHeight(object_index);
}

u8 GetObjectEffectiveCollisionX(u8 object_index, u8 object_x)
{
	return (u8)(object_x + GetObjectCollisionOffsetX(object_index));
}

u8 GetObjectEffectiveCollisionY(u8 object_index, u8 object_y)
{
	return (u8)(object_y + GetObjectCollisionOffsetY(object_index));
}

u8 GetObjectCollisionDeltaX(u8 x, u8 y)
{
	return joust_abs_u8_from_sub(
		GetObjectEffectiveCollisionX(y, R8Array(GameObjectXCoordHi, y)),
		GetObjectEffectiveCollisionX(x, R8Array(GameObjectXCoordHi, x)));
}

u8 GetObjectCollisionDeltaY(u8 x, u8 y)
{
	return joust_abs_u8_from_sub(
		GetObjectEffectiveCollisionY(y, R8Array(GameObjectYCoordHi, y)),
		GetObjectEffectiveCollisionY(x, R8Array(GameObjectYCoordHi, x)));
}

bool ObjectCollisionDeltaXHits(u8 dx, u8 target_object_index)
{
	return dx < GetObjectCollisionWidth(target_object_index);
}

bool ObjectCollisionDeltaYHits(u8 dy, u8 target_object_index)
{
	return dy < GetObjectCollisionHeightForTarget(target_object_index);
}

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
bool GameObjCollisionDetection(u8 x, u8 y)
{
	u8 dx = GetObjectCollisionDeltaX(x, y);
	W8(Temp66, dx);
	if(!ObjectCollisionDeltaXHits(dx, y)){
		return false;
	}

	{
		u8 dy = GetObjectCollisionDeltaY(x, y);
		W8(TempCollisionOverlap, dy);
		return ObjectCollisionDeltaYHits(dy, y);
	}
}
#endif


#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
static u8 adc8_binary(u8 a, u8 b, u8 *carry)
{
	u16 v = (u16)a + (u16)b + (u16)*carry;
	*carry = (v > 0xFFu) ? 1u : 0u;
	return (u8)v;
}
#endif

u8 AdjustBirdHorizontalBounceVelocity(u8 velocity)
{
	u8 adjusted;
	if(velocity == 0u){
		return 0u;
	}
	adjusted = (u8)(velocity ^ 0xFFu);
	if((adjusted & 0x80u) == 0u){
		return adjusted;
	}
	return (u8)(adjusted + 2u);
}

bool BirdBounceIsVertical(u8 collision_overlap)
{
	return collision_overlap >= 7u;
}

bool BirdSideBounceAirborneYOverlapTriggersVertical(u8 in_air, u8 collision_overlap)
{
	return in_air != 0u && collision_overlap >= 3u;
}

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_GAMEPLAY_REFERENCE)
extern void VerticalBirdBounce(u8 x,u8 y);
#else
static void RorMemory(u16 addr, u8 *carry)
{
	u8 old = R8(addr);
	u8 next = (u8)((old >> 1u) | (*carry << 7u));
	*carry = old & 1u;
	W8(addr, next);
}

static void VerticalBirdBounce(u8 x, u8 y)
{
	u8 carry = 1u;
	u8 a;

	a = (u8)(R8Array(GameObjectYVelocityLo, x) ^ 0xFFu);
	W8Array(GameObjectYVelocityLo, x, adc8_binary(a, 1u, &carry));
	a = (u8)(R8Array(GameObjectYVelocityLo, y) ^ 0xFFu);
	W8Array(GameObjectYVelocityLo, y, adc8_binary(a, 1u, &carry));
	a = (u8)(R8Array(GameObjectYVelocityHi, x) ^ 0xFFu);
	W8Array(GameObjectYVelocityHi, x, adc8_binary(a, 1u, &carry));
	a = (u8)(R8Array(GameObjectYVelocityHi, y) ^ 0xFFu);
	W8Array(GameObjectYVelocityHi, y, adc8_binary(a, 1u, &carry));

	/* Match the original ROL/ROR sequence rather than replacing it with plain signed division. */
	carry = (R8Array(GameObjectYVelocityHi, x) >> 7u) & 1u;
	RorMemory(GameObjectYVelocityHi + x, &carry);
	RorMemory(GameObjectYVelocityLo + x, &carry);

	carry = (R8Array(GameObjectYVelocityHi, y) >> 7u) & 1u;
	RorMemory(GameObjectYVelocityHi + y, &carry);
	RorMemory(GameObjectYVelocityLo + y, &carry);

	if(R8Array(GameObjectYCoordHi, x) < R8Array(GameObjectYCoordHi, y)){
		u8 vy = R8Array(GameObjectYVelocityHi, x);
		if((vy & 0x80u) == 0u || vy >= 0xFFu){
			W8Array(GameObjectYVelocityHi, x, 0xFFu);
		}
	}else{
		u8 vy = R8Array(GameObjectYVelocityHi, y);
		if((vy & 0x80u) == 0u || vy >= 0xFFu){
			W8Array(GameObjectYVelocityHi, y, 0xFFu);
		}
	}
}
#endif

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
static void BirdsHaveBounced(u8 x, u8 y)
{
	if(BirdBounceIsVertical(R8(TempCollisionOverlap))){
		VerticalBirdBounce(x, y);
		return;
	}

	if(R8Array(GameObjectXCoordHi, x) < R8Array(GameObjectXCoordHi, y)){
		W8Array(GameObjectDirection, y, Direction_Right);
		W8Array(GameObjectXCoordHi, y, (u8)(R8Array(GameObjectXCoordHi, y) + 1u));
		W8Array(GameObjectDirection, x, Direction_Left);
		W8Array(GameObjectXCoordHi, x, (u8)(R8Array(GameObjectXCoordHi, x) - 1u));
	}else{
		W8Array(GameObjectDirection, y, Direction_Left);
		W8Array(GameObjectXCoordHi, y, (u8)(R8Array(GameObjectXCoordHi, y) - 1u));
		W8Array(GameObjectDirection, x, Direction_Right);
		W8Array(GameObjectXCoordHi, x, (u8)(R8Array(GameObjectXCoordHi, x) + 1u));
	}

	W8Array(GameObjectXVelocity, x, AdjustBirdHorizontalBounceVelocity(R8Array(GameObjectXVelocity, x)));
	W8Array(GameObjectXVelocity, y, AdjustBirdHorizontalBounceVelocity(R8Array(GameObjectXVelocity, y)));

	if(BirdSideBounceAirborneYOverlapTriggersVertical(R8Array(GameObjectInAir, y), R8(TempCollisionOverlap))){
		VerticalBirdBounce(x, y);
	}
}

static void BirdsAtSameHeight(u8 x, u8 y)
{
	ScheduleSFX(SFX_BirdBirdBounce);
	BirdsHaveBounced(x, y);
}

void ConvertKilledBirdToEgg(u8 x)
{
	u8 y;
	u8 type;

	if(R8Array(GameObjectSkidDirection, x) != 0u){
		SilenceSFXIfPlaying(SFX_Skid);
	}
	ScheduleSFX(SFX_BirdExplosion);
	W8Array(GameObjectAlive, x, 0u);
	W8Array(GameObjectState, x, State_Hit);
	type = R8Array(ObjectBirdLevelAndType, x);
	W8Array(GameObjectTimerResetValue, x, JOUST_READ_BYTE(AITimerCloseDefensive_ByType, type));
	W8(EggsPresentCount, (u8)(R8(EggsPresentCount) + 1u));

	for(y = 0x0Du; y < 0x19u; y++){
		if(R8Array(GameObjectState, y) == State_Dead){
			break;
		}
	}
	if(y >= 0x19u){
		y = 0x18u;
	}

	W8Array(GameObjectState, y, EggState_Egg);
	W8Array(GameObjectInAir, y, 1u);
	W8Array(GameObjectDirection, y, 1u);
	W8Array(GameObjectXVelocity, y, R8Array(GameObjectXVelocity, x));
	W8Array(GameObjectYVelocityLo, y, R8Array(GameObjectYVelocityLo, x));
	W8Array(GameObjectYVelocityHi, y, R8Array(GameObjectYVelocityHi, x));
	W8Array(GameObjectYCoordLo, y, R8Array(GameObjectYCoordLo, x));
	W8Array(GameObjectYCoordHi, y, (u8)(R8Array(GameObjectYCoordHi, x) + 0x0Bu));
	W8Array(GameObjectXCoordLo, y, R8Array(GameObjectXCoordLo, x));
	W8Array(GameObjectXCoordHi, y, R8Array(GameObjectXCoordHi, x));
	if(type > 2u){
		type = 2u;
	}
	W8Array(ObjectBirdLevelAndType, y, JOUST_READ_BYTE(NextEnemyBirdLevel, type));
	W8Array(ObjectWiggleAnimation, y, 0u);
}

static void AwardKilledEnemyScoreToPlayer(u8 player, u8 killed_bird)
{
	u8 type = R8Array(ObjectBirdLevelAndType, killed_bird);
	W8(Temp61ScoreAdd, GetKilledEnemyScoreHi(type));
	W8(Temp62ScoreAdd, GetKilledEnemyScoreLo(type));
	UpdatePlayerScoreAndBonus(player);
}

static void HandlePlayerAndBirdCollision(u8 x, u8 y)
{
	u8 original_x = x;
	u8 original_y = y;
	u8 loser;
	u8 winner;

	if(ObjectsAtSameJoustHeight(R8Array(GameObjectYCoordHi, x), R8Array(GameObjectYCoordHi, y))){
		BirdsAtSameHeight(original_x, original_y);
		return;
	}

	ScheduleSFX(SFX_BirdExplosion);

	if(ObjectIndexIsPlayer(x) && ObjectIndexIsPlayer(y)){
		W8(PlayersWereATeam, 0u);
		W8(Temp61ScoreAdd, GetPlayerVsPlayerJoustScoreHi(R8(PlayerWasGladiator)));
		W8(Temp62ScoreAdd, GetPlayerVsPlayerJoustScoreLo());
		winner = GetHigherJoustObject(x, y, R8Array(GameObjectYCoordHi, x), R8Array(GameObjectYCoordHi, y));
		UpdatePlayerScoreAndBonus(winner);
		if(R8(PlayerWasGladiator) != 0u){
			W8(PlayerWasGladiator, 0u);
			/*
			 * The original routine always uses the loop's Y object for the
			 * gladiator score-popup coordinates after scoring the winner. In
			 * the player-vs-player collision loop Y is the lower-index player,
			 * so this intentionally is not always the winner.
			 */
			W8(Temp5E, (u8)(R8Array(GameObjectYCoordHi, y) + 4u));
			W8(Temp5F, (u8)(R8Array(GameObjectXCoordHi, y) + 0x0Eu));
			W8(Temp60ScoreAdd, GetGladiatorScorePopupValue());
			CreateScorePopupAtObjectLocation();
		}
	}

	loser = GetLowerJoustObject(x, y, R8Array(GameObjectYCoordHi, x), R8Array(GameObjectYCoordHi, y));
	winner = GetHigherJoustObject(x, y, R8Array(GameObjectYCoordHi, x), R8Array(GameObjectYCoordHi, y));

	if(ObjectIndexIsPlayer(loser)){
		StartPlayerDeath(loser);
		BirdsHaveBounced(original_x, original_y);
		return;
	}

	ConvertKilledBirdToEgg(loser);
	if(ObjectIndexIsPlayer(winner)){
		AwardKilledEnemyScoreToPlayer(winner, loser);
	}
	BirdsHaveBounced(original_x, original_y);
}
#endif

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
void ProcessBirdToBirdCollisionLoop(u8 x)
{
	if(x == 0u){
		return;
	}

	for(s8 sy = (s8)x - 1; sy >= 0; sy--){
		u8 y = (u8)sy;
		u8 state = R8Array(GameObjectState, y);
		if(state == State_Dead || state == State_Born1 || state == State_Invincible || state == State_Born2){
			continue;
		}
		if(R8Array(GameObjectAlive, y) == 0u){
			continue;
		}
		if(!GameObjCollisionDetection(x, y)){
			continue;
		}

		if(ObjectIndexIsPlayer(x) || ObjectIndexIsPlayer(y)){
			HandlePlayerAndBirdCollision(x, y);
		}else{
			BirdsAtSameHeight(x, y);
		}
		return;
	}
}
#endif

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
void CheckPlayerEggCollision(u8 x)
{
	for(u8 y = 0x0Du; y < 0x19u; y++){
		u8 state = R8Array(GameObjectState, y);
		u8 saved_y;
		u8 saved_x;
		bool picked = false;

		if(state == EggState_None){
			continue;
		}
		if(GameObjCollisionDetection(x, y)){
			picked = true;
		}else if(R8Array(GameObjectInAir, x) == 0u){
			saved_y = R8Array(GameObjectYCoordHi, y);
			W8Array(GameObjectYCoordHi, y, (u8)(saved_y - 5u));
			if(GameObjCollisionDetection(x, y)){
				picked = true;
			}else{
				W8Array(GameObjectYCoordHi, y, saved_y);
			}
		}else if(state == EggState_StandingRider){
			saved_y = R8Array(GameObjectYCoordHi, y);
			W8Array(GameObjectYCoordHi, y, (u8)(saved_y - 3u));
			if(GameObjCollisionDetection(x, y)){
				picked = true;
			}else{
				saved_x = R8Array(GameObjectXCoordHi, y);
				W8Array(GameObjectXCoordHi, y, (u8)(saved_x + 4u));
				if(GameObjCollisionDetection(x, y)){
					picked = true;
				}else{
					W8Array(GameObjectYCoordHi, y, saved_y);
					if(GameObjCollisionDetection(x, y)){
						picked = true;
					}else{
						W8Array(GameObjectXCoordHi, y, saved_x);
					}
				}
			}
		}

		if(!picked){
			continue;
		}

		ScheduleSFX(SFX_PickupEgg);
		state = R8Array(GameObjectState, y);
		if(state == EggState_RiderOnShell || state == EggState_Hatching){
			W8(EnemyBirdCount, (u8)(R8(EnemyBirdCount) - 1u));
		}
		if(state == EggState_StandingRider){
			u8 hunter = R8Array(GameObjectHunterIndex, y);
			W8Array(GameObjectState, hunter, State_Hit);
			W8Array(GameObjectTimerResetValue, hunter, 1u);
		}
		W8Array(GameObjectState, y, EggState_None);
		W8(EggsPresentCount, (u8)(R8(EggsPresentCount) - 1u));
		if(R8(EggsPresentCount) == 0u && R8(EnemyBirdCount) == 0u){
			SetupNextLevel();
		}

		if(R8Array(GameObjectDirection, y) != 0u){
			W8(Temp5E, (u8)(R8Array(GameObjectYCoordHi, y) - 8u));
			W8(Temp5F, R8Array(GameObjectXCoordHi, y));
			W8(Temp60ScoreAdd, GetStandingRiderPickupScorePopupValue());
			CreateScorePopupAtObjectLocation();
			W8(Temp61ScoreAdd, GetStandingRiderPickupScoreHi());
			W8(Temp62ScoreAdd, GetStandingRiderPickupScoreLo());
			UpdatePlayerScoreAndBonus(x);
		}

		{
			u8 level = R8Array(P0EggPointLevel, x);
			W8(Temp5E, R8Array(GameObjectYCoordHi, y));
			W8(Temp5F, R8Array(GameObjectXCoordHi, y));
			W8(Temp60ScoreAdd, GetEggPickupScorePopupValue(level));
			CreateScorePopupAtObjectLocation();
			W8Array(P0EggPointLevel, x, GetNextEggPickupPointLevel(level));
			W8(Temp61ScoreAdd, GetEggPickupScoreHi(level));
			W8(Temp62ScoreAdd, GetEggPickupScoreLo(level));
			UpdatePlayerScoreAndBonus(x);
		}
		return;
	}
}

void HandlePlayerVsPterry(u8 x)
{
	for(u8 y = 0x0Cu; y >= 0x0Au; y--){
		u8 state = R8Array(GameObjectState, y);
		if(state != State_Dead && state != PterryState_DefeatedVisual && GameObjCollisionDetection(x, y)){
			if(!PlayerWinsPterryJoust(
				R8Array(GameObjectYCoordHi, x),
				R8Array(GameObjectYCoordHi, y),
				R8Array(GameObjectDirection, x),
				R8Array(GameObjectDirection, y))){
				StartPlayerDeath(x);
				return;
			}
			W8Array(GameObjectDirection, x, (u8)((R8Array(GameObjectDirection, x) ^ 0xFFu) + 1u));
			W8Array(GameObjectXVelocity, x, 0u);
			W8Array(GameObjectXVelocity, y, 0u);
			ScheduleSFX(SFX_PterryDefeated);
			W8Array(GameObjectState, y, PterryState_DefeatedVisual);
			W8Array(GameObjectYCoordLo, y, 2u);
			W8Array(GameObjectXCoordLo, y, 0x0Au);
			W8Array(GameObjectAnimationFrame, y, 3u);
			W8(Temp61ScoreAdd, GetPterryDefeatScoreHi());
			W8(Temp62ScoreAdd, GetPterryDefeatScoreLo());
			UpdatePlayerScoreAndBonus(x);
			return;
		}
		if(y == 0x0Au){
			break;
		}
	}
}
#endif
