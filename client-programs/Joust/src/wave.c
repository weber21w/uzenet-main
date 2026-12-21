#include "joust7800_flash.h"
#include "joust7800_game.h"
#include "joust7800_consts.h"
#include "joust7800_platform.h"
#include "joust7800_ram.h"
#include "joust7800_tables.h"

u8 AddOneBcdByte(u8 a)
{
	a = (u8)(a + 1u);
	if((a & 0x0Fu) >= 0x0Au){
		a = (u8)(a + 0x06u);
	}
	if((a & 0xF0u) >= 0xA0u){
		a = (u8)(a + 0x60u);
	}
	return a;
}

u8 GetNextLevelBcd(u8 level_bcd)
{
	if(level_bcd == 0u){
		return 0u;
	}
	return AddOneBcdByte(level_bcd);
}

u8 GetNextLevelValue(u8 level)
{
	level = (u8)(level + 1u);
	if((level & 0x80u) == 0u && level >= 0x28u){
		level = 0x20u;
	}
	return level;
}

u8 GetLevelIntroRoutineSlot(u8 level)
{
	if(level == 0x01u){
		return 0x0Au;
	}
	if(level == 0x02u){
		return 0x0Bu;
	}
	return 0xFFu;
}

u8 GetLevelIntroRoutineIndex(u8 level)
{
	if(level == 0x01u){
		return 0x0Cu;
	}
	if(level == 0x02u){
		return 0x0Eu;
	}
	return 0u;
}

u8 GetWaveTransitionRoutineIndex(u8 current_index)
{
	return (current_index == 0u) ? 0x10u : current_index;
}

u8 GetESSchedulerStartSlot(void)
{
	return 0x11u;
}

u8 GetCancelledESRoutineIndex(void)
{
	return 0u;
}

bool ESRoutineIndexIsDelayed(u8 index)
{
	return (index & 0x80u) != 0u;
}

u8 EncodeESNextRoutineDelayIndex(u8 active_index)
{
	return (u8)(active_index ^ 0xFFu);
}

u8 EncodeESThisRoutineDelayIndex(u8 active_index)
{
	return (u8)((u8)(active_index - 1u) ^ 0xFFu);
}

u8 DecodeESDelayedRoutineIndex(u8 delayed_index)
{
	return (u8)((delayed_index ^ 0xFFu) + 1u);
}

u8 StepESRoutineTimer(u8 timer)
{
	return (u8)(timer - 1u);
}

bool ESDelayTimerExpired(u8 stepped_timer)
{
	return stepped_timer == 0u;
}

static void CancelESRoutine(u8 slot)
{
	W8(ESRoutineIndex + slot, GetCancelledESRoutineIndex());
}

static void ScheduleNextESRoutine(u8 slot, u8 delay)
{
	W8(ESRoutineTimer + slot, delay);
	W8(ESRoutineIndex + slot, EncodeESNextRoutineDelayIndex(R8(ESRoutineIndex + slot)));
}

static void ScheduleThisRoutineAgainAfterDelay(u8 slot, u8 delay)
{
	W8(ESRoutineTimer + slot, delay);
	W8(ESRoutineIndex + slot, EncodeESThisRoutineDelayIndex(R8(ESRoutineIndex + slot)));
}

static u8 RolByte(u8 value, u8 *carry);

u8 DecodeEnemyWavePackedType(u8 packed, u8 slot)
{
	u8 shift;

	if(slot >= 4u){
		return 0xFFu;
	}
	shift = (u8)(6u - (slot << 1u));
	return (u8)((packed >> shift) & 0x03u);
}

u8 GetWaveTableIndex(u8 difficulty, u8 level)
{
	if(difficulty > Difficulty_Expert){
		difficulty = Difficulty_Expert;
	}
	if(level >= 40u){
		level = 39u;
	}
	return (u8)((difficulty << 2u) + level);
}

u8 GetEnemyWavePackedByte(u8 difficulty, u8 level, u8 bank)
{
	u8 index = GetWaveTableIndex(difficulty, level);
	return (bank == 0u) ? JOUST_READ_BYTE(EnemyWaveDataLUT_A, index) : JOUST_READ_BYTE(EnemyWaveDataLUT_B, index);
}

u8 GetEnemyTypeForWaveSlot(u8 difficulty, u8 level, u8 slot)
{
	u8 packed;

	if(slot >= 8u){
		return 0xFFu;
	}
	packed = GetEnemyWavePackedByte(difficulty, level, (slot >= 4u) ? 1u : 0u);
	return DecodeEnemyWavePackedType(packed, (u8)(slot & 0x03u));
}

u8 GetMaxActiveEnemyIndexForWave(u8 difficulty, u8 level)
{
	u8 y = 8u;

	while(y != 0u){
		y = (u8)(y - 1u);
		if(GetEnemyTypeForWaveSlot(difficulty, level, y) != 0x03u){
			return y;
		}
	}
	return 0u;
}

u8 GetPlatformsInLevel(u8 level)
{
	if(level >= 40u){
		level = 39u;
	}
	return JOUST_READ_BYTE(PlatformsInLevelLUT, level);
}

u8 BuildPlatformPresentBitmask(u8 platforms)
{
	u8 mask = 0u;
	u8 carry;

	carry = ((platforms & 0x08u) != 0u) ? 1u : 0u;
	mask = RolByte(mask, &carry);
	carry = 1u;
	mask = RolByte(mask, &carry);
	carry = 1u;
	mask = RolByte(mask, &carry);
	carry = 1u;
	mask = RolByte(mask, &carry);
	carry = ((platforms & 0x02u) != 0u) ? 1u : 0u;
	mask = RolByte(mask, &carry);
	carry = ((platforms & 0x01u) != 0u) ? 1u : 0u;
	mask = RolByte(mask, &carry);
	carry = ((platforms & 0x01u) != 0u) ? 1u : 0u;
	mask = RolByte(mask, &carry);
	return mask;
}

u8 GetEggWaveIndexForLevel(u8 level)
{
	u8 egg_index = (u8)(level >> 2u);
	if(egg_index >= 10u){
		egg_index = 9u;
	}
	return egg_index;
}

u8 GetEggWaveMaxEnemyCount(u8 level)
{
	return JOUST_READ_BYTE(MaxEnemyBirdCountLUT, GetEggWaveIndexForLevel(level));
}

u8 GetEggWaveEnemyType(u8 level)
{
	return JOUST_READ_BYTE(EggWaveEnemyTypeLUT, GetEggWaveIndexForLevel(level));
}

u8 GetEggWaveFirstSlot(void)
{
	return 0x0Bu;
}

u8 GetEggWaveLastSlot(void)
{
	return 0x00u;
}

u8 GetEggWaveInitialPlatformIndex(void)
{
	return 0x07u;
}

u8 GetNextEggWavePlatformIndex(u8 platform_index)
{
	return (platform_index == 0u) ? 0x07u : (u8)(platform_index - 1u);
}

u8 GetEggObjectIndexForEggSlot(u8 egg_slot)
{
	return (u8)(0x0Du + egg_slot);
}

u8 GetEggWaveMaxEggsPerPlatform(void)
{
	return 0x05u;
}

u8 GetEggWaveMinimumSamePlatformSpacing(void)
{
	return 0x05u;
}

bool EggWaveRandomFitsPlatform(u8 random_value, u8 platform_index)
{
	platform_index &= 0x07u;
	return random_value < JOUST_READ_BYTE(NewEggXMaximum, platform_index);
}

u8 GetEggWaveSpawnX(u8 random_value, u8 platform_index)
{
	platform_index &= 0x07u;
	return (u8)(random_value + JOUST_READ_BYTE(NewEggXOffset, platform_index));
}

u8 GetEggWaveSpawnY(u8 platform_index)
{
	platform_index &= 0x07u;
	return JOUST_READ_BYTE(NewEggYCoordinate, platform_index);
}

bool EggWaveDistanceTooCloseOnSamePlatform(u8 dx)
{
	return dx < GetEggWaveMinimumSamePlatformSpacing();
}

static void PopulateEnemyTypesForWave(u8 packed, u8 *y)
{
	for(u8 i = 0u; i < 4u; i++){
		W8(EnemyBirdTypesForLevel + *y, DecodeEnemyWavePackedType(packed, i));
		*y = (u8)(*y + 1u);
	}
}

static u8 RolByte(u8 value, u8 *carry)
{
	u8 new_carry = (u8)((value & 0x80u) != 0u);
	value = (u8)((value << 1u) | *carry);
	*carry = new_carry;
	return value;
}

static void SetupPlatformsForWave(void)
{
	u8 mask = 0u;
	u8 platforms = R8(PlatformsInLevel);

	mask = BuildPlatformPresentBitmask(platforms);
	W8(SpawnPlatformDissolved3, (u8)(platforms & 0x02u));
	W8(PlatformPresentBitmask, mask);

	if((mask & 0x40u) != 0u){
		if((R8(OldPlatformPresentBitmask) & 0x40u) == 0u){
			W8(0x1D45u, 0xC0u);
			W8(Platform0XCoordinate, 0x37u);
			W8(Platform0PaletteWidth, 0x17u);
			W8(Platform0GfxLo, 0x17u);
		}
	}else if((R8(OldPlatformPresentBitmask) & 0x40u) != 0u){
		ScheduleSFX(SFX_PlatformDissolve);
		W8(ESRoutineIndex + 0x10u, 0x3Eu);
	}

	if((mask & 0x04u) != 0u){
		if((R8(OldPlatformPresentBitmask) & 0x04u) == 0u){
			W8(0x1A6Fu, 0xA8u);
			W8(Platform4XCoordinate, 0x2Eu);
			W8(Platform4PaletteWidth, 0x14u);
			W8(Platform4GfxLo, 0xAAu);
		}
	}else if((R8(OldPlatformPresentBitmask) & 0x04u) != 0u){
		ScheduleSFX(SFX_PlatformDissolve);
		W8(ESRoutineIndex + 0x0Eu, 0x1Cu);
	}

	if((mask & 0x02u) != 0u){
		if((R8(OldPlatformPresentBitmask) & 0x02u) == 0u){
			W8(0x1A15u, 0xA0u);
			W8(Platform5XCoordinate, 0x00u);
			W8(Platform56PaletteWidth, 0x1Bu);
			W8(Platform56GfxLo, 0xFBu);
		}
	}else if((R8(OldPlatformPresentBitmask) & 0x02u) != 0u){
		ScheduleSFX(SFX_PlatformDissolve);
		W8(ESRoutineIndex + 0x0Fu, 0x2Du);
	}

	W8(OldPlatformPresentBitmask, R8(PlatformPresentBitmask));
}

void SetupWaveForCurrentLevel(void)
{
	u8 level;
	u8 phase;
	u8 y;
	u8 table_index;

	W8(LevelWasSurvived, 0u);
	W8(PlayersWereATeam, 0u);
	W8(PlayerWasGladiator, 0u);
	W8(SurvivalWaveFlag, 0u);
	W8(TeamWaveFlag, 0u);
	W8(GladiatorWaveFlag, 0u);
	W8(PterryWave, 0u);

	level = R8(Level);
	if((level & 0x03u) == 0u && R8(IsEggWave) == 0u){
		W8(IsEggWave, 1u);
		DisplayGameMessage(0x03u);
		W8(PlatformsInLevel, 0x0Fu);
		W8(MaxEnemyBirdCount, GetEggWaveMaxEnemyCount(level));
		W8(EggWaveEnemyType, GetEggWaveEnemyType(level));
		W8(Level, (u8)(level - 1u));
		W8(ESRoutineIndex + 0x11u, 0x14u);
		W8(PlatformPresentBitmask, 0u);
		SetupPlatformsForWave();
		return;
	}

	W8(IsEggWave, 0u);
	phase = level;
	if(level >= 4u){
		phase &= 0x03u;
		if(phase == 0x02u && R8(Difficulty) != Difficulty_Beginner){
			W8(PterryWave, 1u);
			DisplayGameMessage(0x05u);
			goto message_done;
		}
	}

	if(joust_s8(R8(P0Lives)) >= 0 && joust_s8(R8(P1Lives)) >= 0){
		if(phase == 0x01u){
			W8(PlayersWereATeam, 1u);
			W8(TeamWaveFlag, 1u);
			DisplayGameMessage(0x07u);
			goto message_done;
		}
		if(phase == 0x03u){
			W8(PlayerWasGladiator, 1u);
			W8(GladiatorWaveFlag, 1u);
			DisplayGameMessage(0x04u);
			goto message_done;
		}
	}else if(phase == 0x01u){
		W8(LevelWasSurvived, 1u);
		W8(SurvivalWaveFlag, 1u);
		DisplayGameMessage(0x06u);
	}

message_done:
	W8(MaxEnemyBirdCount, 0x08u);
	level = R8(Level);
	if(level >= 40u){
		level = 39u;
	}
	W8(PlatformsInLevel, GetPlatformsInLevel(level));
	y = 0u;
	table_index = GetWaveTableIndex(R8(Difficulty), level);
	PopulateEnemyTypesForWave(JOUST_READ_BYTE(EnemyWaveDataLUT_A, table_index), &y);
	PopulateEnemyTypesForWave(JOUST_READ_BYTE(EnemyWaveDataLUT_B, table_index), &y);
	for(;;){
		y = (u8)(y - 1u);
		if(R8(EnemyBirdTypesForLevel + y) != 0x03u){
			break;
		}
	}
	W8(MaxActiveEnemyIndex, y);
	W8(ESRoutineIndex + 0x11u, 0x14u);
	W8(PlatformPresentBitmask, 0u);
	SetupPlatformsForWave();
}

void SetAnyPterrysToLeaving(void)
{
	W8(PterryCountdownHi, 0x0Cu);
	for(u8 y = 0x0Cu; y >= 0x0Au; y--){
		u8 state = R8(GameObjectState + y);
		if(state != State_Dead && state != PterryState_DefeatedVisual){
			W8(GameObjectState + y, PterryState_Leaving);
		}
		if(y == 0x0Au){
			break;
		}
	}
}


bool GladiatorWavePlayerFailed(u8 player_was_gladiator)
{
	return player_was_gladiator != 0u;
}

u8 GetGladiatorWaveResultMessage(u8 player_was_gladiator)
{
	return GladiatorWavePlayerFailed(player_was_gladiator) ? 0x12u : 0x0Eu;
}

bool TeamWaveShouldAwardBonus(u8 players_were_team)
{
	return players_were_team != 0u;
}

u8 GetTeamWaveResultMessage(u8 players_were_team)
{
	return TeamWaveShouldAwardBonus(players_were_team) ? 0x0Du : 0x11u;
}

bool SurvivalWaveShouldAwardBonus(u8 level_was_survived)
{
	return level_was_survived != 0u;
}

u8 GetSurvivalWaveResultMessage(u8 level_was_survived)
{
	return SurvivalWaveShouldAwardBonus(level_was_survived) ? 0x0Cu : 0x10u;
}

u8 GetEndOfWavePointsAwardedMessage(void)
{
	return 0x0Fu;
}

u8 GetEndOfWaveBonusScoreHi(void)
{
	return 0x03u;
}

u8 GetEndOfWaveBonusScoreLo(void)
{
	return 0x00u;
}

u8 GetEndOfWaveBonusSchedulerSlot(void)
{
	return 0x0Cu;
}

u8 GetEndOfWaveBonusSchedulerRoutineIndex(void)
{
	return 0x10u;
}

static void ScheduleEndOfWaveBonusScoreDisplay(void)
{
	W8(ESRoutineIndex + GetEndOfWaveBonusSchedulerSlot(), GetEndOfWaveBonusSchedulerRoutineIndex());
}

static void LoadEndOfWaveBonusScore(void)
{
	W8(Temp61ScoreAdd, GetEndOfWaveBonusScoreHi());
	W8(Temp62ScoreAdd, GetEndOfWaveBonusScoreLo());
}

void AwardEndOfWaveBonuses(void)
{
	if(R8(GladiatorWaveFlag) != 0u){
		DisplayGameMessage(GetGladiatorWaveResultMessage(R8(PlayerWasGladiator)));
		W8(PlayerWasGladiator, 0u);
		W8(GladiatorWaveFlag, 0u);
		DisplayGameMessage(GetEndOfWavePointsAwardedMessage());
		return;
	}
	if(R8(TeamWaveFlag) != 0u){
		if(TeamWaveShouldAwardBonus(R8(PlayersWereATeam))){
			ScheduleEndOfWaveBonusScoreDisplay();
			LoadEndOfWaveBonusScore();
			UpdatePlayerScoreAndBonus(0u);
			UpdatePlayerScoreAndBonus(1u);
		}
		DisplayGameMessage(GetTeamWaveResultMessage(R8(PlayersWereATeam)));
		DisplayGameMessage(GetEndOfWavePointsAwardedMessage());
		return;
	}
	if(R8(SurvivalWaveFlag) != 0u){
		if(SurvivalWaveShouldAwardBonus(R8(LevelWasSurvived))){
			ScheduleEndOfWaveBonusScoreDisplay();
			LoadEndOfWaveBonusScore();
			UpdatePlayerScoreAndBonus(0u);
		}
		DisplayGameMessage(GetSurvivalWaveResultMessage(R8(LevelWasSurvived)));
		DisplayGameMessage(GetEndOfWavePointsAwardedMessage());
	}
}

void DisplayLevelStartMsg(void)
{
	UpdateAIParametersForLevel();
	SetupWaveForCurrentLevel();
	UpdateScoreDisplay();
	UpdatePlayerLivesDisplayed();
	SetAnyPterrysToLeaving();
	DisplayGameMessage(0x00u);
}

void SetupNextLevel(void)
{
	u8 level;
	u8 intro_slot;
	u8 intro_index;

	if(R8(GameActiveFlag) != 0u){
		return;
	}
	SetAnyPterrysToLeaving();
	AwardEndOfWaveBonuses();
	level = GetNextLevelValue(R8(Level));
	W8(Level, level);
	W8(LevelBCD, GetNextLevelBcd(R8(LevelBCD)));
	intro_slot = GetLevelIntroRoutineSlot(level);
	intro_index = GetLevelIntroRoutineIndex(level);
	if(intro_slot != 0xFFu){
		W8(ESRoutineIndex + intro_slot, intro_index);
	}
	W8(ESRoutineIndex + 0x0Cu, GetWaveTransitionRoutineIndex(R8(ESRoutineIndex + 0x0Cu)));
}

void InitializeWave(void)
{
	W8(P0EggPointLevel, 0u);
	W8(P1EggPointLevel, 0u);
	UpdatePterryRespawnTimer();
	for(u8 x = 0u; x < 4u; x++){
		/* The ROM's STA loop consumes A returned by the timer routine. */
		W8(UnusedPlayerStateArray + x, R8(PterryCountdownHi));
		W8(TempSpawnUnsafeCounter + x, R8(PterryCountdownHi));
	}
	for(u8 x = 0u; x < 3u; x++){
		W8(PterryAgressionFlag + x, 1u);
	}
	if(R8(IsEggWave) != 0u){
		return;
	}

	W8(EggsPresentCount, 0u);
	W8(EnemyBirdCount, (u8)(R8(MaxActiveEnemyIndex) + 1u));
	for(u8 wave_index = R8(MaxActiveEnemyIndex); ; wave_index--){
		u8 object_index = (u8)(wave_index + 2u);
		W8(ObjectBirdLevelAndType + object_index, R8(EnemyBirdTypesForLevel + wave_index));
		SpawnNewBird(object_index);
		if(wave_index == 0u){
			break;
		}
	}
	if(R8(PterryWave) != 0u){
		W8(PterryCountdownLo, 0x05u);
		W8(PterryCountdownHi, 0x00u);
		W8(PterryAgressionFlag + 0u, 0x02u);
		if(R8(Level) >= 0x0Fu){
			W8(PterryAgressionFlag + 1u, 0x02u);
		}
	}
}

bool EggWaveCandidateLocationIsValid(u8 egg_slot)
{
	u8 same_y_budget = GetEggWaveMaxEggsPerPlatform();

	/*
	 * The 6502 loop checks already-placed eggs from slot $0B down to
	 * slot egg_slot+1.  It stops as soon as DEX makes X equal to the current
	 * slot, so the current candidate is not compared against itself.
	 */
	for(u8 x = GetEggWaveFirstSlot(); x != egg_slot; x--){
		if(R8(EggY + egg_slot) == R8(EggY + x)){
			same_y_budget = (u8)(same_y_budget - 1u);
			if(same_y_budget == 0u){
				Cpu_SetCarry(1u); /* CMP EggY equal; DEC preserves carry. */
				return false;
			}
		}
	}

	for(u8 x = GetEggWaveFirstSlot(); x != egg_slot; x--){
		if(R8(EggY + egg_slot) == R8(EggY + x)){
			u8 distance = joust_abs_u8_from_sub(R8(EggX + egg_slot), R8(EggX + x));
			if(EggWaveDistanceTooCloseOnSamePlatform(distance)){
				Cpu_SetCarry(0u); /* CMP #5 / BCC retries with carry clear. */
				return false;
			}
		}
	}
	Cpu_SetCarry(1u); /* Final CPY Temp66 is equal. */
	return true;
}

void SetupEggWave(void)
{
	u8 platform_index = GetEggWaveInitialPlatformIndex();

	W8(EnemyBirdCount, 0u);
	W8(EggsPresentCount, 0x0Cu);
	u8 random = ReturnRandInA();
	u8 y = GetEggWaveFirstSlot();
	for(;;){
		u8 object_index;
	egg_candidate:
			if(EggWaveRandomFitsPlatform(random, platform_index)){
				W8(EggX + y, GetEggWaveSpawnX(random, platform_index));
				W8(EggY + y, GetEggWaveSpawnY(platform_index));
				if(y == GetEggWaveFirstSlot() || EggWaveCandidateLocationIsValid(y)){
					goto egg_placed;
				}
			}else Cpu_SetCarry(1u); /* Rejected range CMP leaves carry set. */
	egg_retry:
			random = ReturnRandInA();
			platform_index = GetNextEggWavePlatformIndex(platform_index);
			goto egg_candidate;
	egg_placed:
		object_index = GetEggObjectIndexForEggSlot(y);
		W8(EggLevelAndType + y, R8(EggWaveEnemyType));
		W8(EggStateBase + y, EggState_Egg);
		CalculateLevelDifficultyRandomTimer();
		W8(GameObjectCountdownLo + object_index, R8(Temp5E));
		W8(GameObjectCountdownHi + object_index, R8(Temp5F));
		W8(GameObjectDirection + object_index, 0u);
		W8(ObjectWiggleAnimation + object_index, 0u);
		W8(GameObjectInAir + object_index, 0u);
		W8(GameObjectXVelocity + object_index, 0u);
		W8(GameObjectYVelocityLo + object_index, 0u);
		W8(GameObjectYVelocityHi + object_index, 0u);
		if(y == GetEggWaveLastSlot()){
			break;
		}
		/* Every subsequent egg enters GetNewEggPositionLoop, which rolls
		 * the platform selector before testing its first candidate. */
		y--;
		goto egg_retry;
	}
}

static void StartLavaRiseRoutine(u8 slot, u8 rise_count)
{
	W8(ESTemp6ELavaRiseCounter, rise_count);
	ScheduleNextESRoutine(slot, 0x0Fu);
}

static void RaiseLavaAgainOrFinish(u8 slot, u16 left_level_addr, u16 right_level_addr, u8 done_slot_a, u8 done_slot_b)
{
	W8(left_level_addr, (u8)(R8(left_level_addr) - 1u));
	W8(right_level_addr, (u8)(R8(right_level_addr) - 1u));
	W8(ESTemp6ELavaRiseCounter, (u8)(R8(ESTemp6ELavaRiseCounter) - 1u));
	if((R8(ESTemp6ELavaRiseCounter) & 0x80u) == 0u){
		ScheduleThisRoutineAgainAfterDelay(slot, 0x0Fu);
		return;
	}
	W8(ESRoutineIndex + done_slot_a, 0x01u);
	if(done_slot_b != 0xFFu){
		W8(ESRoutineIndex + done_slot_b, 0x01u);
	}
	CancelESRoutine(slot);
}

static u16 ESLavaSparklePtr(u8 slot)
{
	if(slot >= 5u){
		slot = 4u;
	}
	return (u16)(((u16)JOUST_READ_BYTE(ES_LavaSparkleAnimationPtrHiLUT, slot) << 8u) | JOUST_READ_BYTE(ES_LavaSparkleAnimationPtrLoLUT, slot));
}

static u8 ClampRandomLavaSparkleValue(u8 a)
{
	for(;;){
		if(a < 0x20u){
			return a;
		}
		if(a < 0x79u){
			/* CMP #$79 leaves carry clear, so SBC #$3B subtracts $3C. */
			a = (u8)(a - 0x3Cu);
			continue;
		}
		if(a < 0x99u){
			return a;
		}
		/* CMP #$99 leaves carry set, so SBC #$3B subtracts $3B. */
		a = (u8)(a - 0x3Bu);
	}
}

static void ESSetPointedValueFromRandom(u8 slot)
{
	u16 ptr = ESLavaSparklePtr(slot);
	/* Scheduler dispatch ASL clears carry for these low routine indices. */
	u8 a = ClampRandomLavaSparkleValue(ReturnRandInAWithCarry(0u));
	W8(ptr + 3u, a);
	ScheduleNextESRoutine(slot, 0x08u);
}

static void ESAdvanceLavaSparkleFrame(u8 slot)
{
	u16 ptr = ESLavaSparklePtr(slot);
	W8(ptr + 0u, (u8)(R8(ptr + 0u) + 1u));
	ScheduleNextESRoutine(slot, 0x06u);
}

static void ESReverseLavaSparkleFrame(u8 slot)
{
	u16 ptr = ESLavaSparklePtr(slot);
	W8(ptr + 0u, (u8)(R8(ptr + 0u) - 1u));
	if(slot == 0u){
		W8(ptr + 3u, 0xB0u);
	}
	ScheduleNextESRoutine(slot, 0x05u);
}

static void ESSetRandomLavaSparkleFrameAndCancel(u8 slot)
{
	u16 ptr = ESLavaSparklePtr(slot);
	W8(ptr + 3u, 0xB0u);
	W8(ESRoutineIndex + slot, 0u);
	ScheduleNextESRoutine(slot, (u8)(ReturnRandInAWithCarry(0u) & 0x1Fu));
}

static void ESDoFlameAnimation(u8 slot)
{
	u8 y = R8(LeftFlameAnimationIndex);
	if(y >= 22u){
		y = 21u;
	}
	W8(LeftTopFlameGfxLo, JOUST_READ_BYTE(TopFlameAnimationGfxLoLUT, y));
	W8(LeftBottomFlameGfxLo, JOUST_READ_BYTE(BottomFlameAnimationGfxLoLUT, y));

	y = R8(RightFlameAnimationIndex);
	if(y >= 22u){
		y = 21u;
	}
	W8(RightTopFlameGfxLo, JOUST_READ_BYTE(TopFlameAnimationGfxLoLUT, y));
	W8(RightBottomFlameGfxLo, JOUST_READ_BYTE(BottomFlameAnimationGfxLoLUT, y));

	W8(LeftFlameAnimationIndex, (u8)(R8(LeftFlameAnimationIndex) - 1u));
	if((R8(LeftFlameAnimationIndex) & 0x80u) != 0u){
		W8(LeftFlameAnimationIndex, 0x15u);
	}
	W8(RightFlameAnimationIndex, (u8)(R8(RightFlameAnimationIndex) - 1u));
	if((R8(RightFlameAnimationIndex) & 0x80u) != 0u){
		W8(RightFlameAnimationIndex, 0x15u);
	}
	ScheduleThisRoutineAgainAfterDelay(slot, 0x01u);
}

static void ESPlatform4ShakeLeft(u8 slot)
{
	W8(Platform4XCoordinate, (u8)(R8(Platform4XCoordinate) - 1u));
	W8(SpawnPoint4XCoordinate, (u8)(R8(SpawnPoint4XCoordinate) - 1u));
	ScheduleNextESRoutine(slot, 0x04u);
}

static void ESPlatform4ShakeRight(u8 slot)
{
	W8(Platform4XCoordinate, (u8)(R8(Platform4XCoordinate) + 1u));
	W8(SpawnPoint4XCoordinate, (u8)(R8(SpawnPoint4XCoordinate) + 1u));
	ScheduleNextESRoutine(slot, 0x04u);
}

static void ESStartPlatform4DissolveVisuals(u8 slot)
{
	W8(Platform4PaletteWidth, 0u);
	W8(Platform4GfxLo, 0u);
	W8(PlatformDissolveAnimationFlag0, 1u);
	W8(PlatformDissolveAnimationFlag0 + 1u, 1u);
	W8(PlatformDissolveAnimationXCoord0, 0x32u);
	W8(PlatformDissolveAnimationXCoord0 + 1u, 0x3Eu);
	W8(PlatformDissolveAnimationYCoord0, 0x41u);
	W8(PlatformDissolveAnimationYCoord0 + 1u, 0x41u);
	ScheduleNextESRoutine(slot, 0x02u);
}

static void ESUpdatePlatform4DissolveParticles(u8 slot)
{
	W8(PlatformDissolveAnimationXCoord0, (u8)(R8(PlatformDissolveAnimationXCoord0) + 1u));
	W8(PlatformDissolveAnimationXCoord0 + 1u, (u8)(R8(PlatformDissolveAnimationXCoord0 + 1u) - 1u));
	W8(PlatformDissolveAnimationYCoord0, (u8)(R8(PlatformDissolveAnimationYCoord0) + 1u));
	W8(PlatformDissolveAnimationYCoord0 + 1u, (u8)(R8(PlatformDissolveAnimationYCoord0 + 1u) + 1u));
	ScheduleNextESRoutine(slot, 0x02u);
}

static void ESAdvancePlatform4DissolveFrame(u8 slot)
{
	W8(PlatformDissolveAnimationFlag0, (u8)(R8(PlatformDissolveAnimationFlag0) + 1u));
	W8(PlatformDissolveAnimationFlag0 + 1u, (u8)(R8(PlatformDissolveAnimationFlag0 + 1u) + 1u));
	ScheduleNextESRoutine(slot, 0x02u);
}

static void ESPlatforms56ShakeLeft(u8 slot)
{
	W8(Platform5XCoordinate, (u8)(R8(Platform5XCoordinate) - 1u));
	W8(Platform6XCoordinate, (u8)(R8(Platform6XCoordinate) + 1u));
	ScheduleNextESRoutine(slot, 0x04u);
}

static void ESPlatforms56ShakeRight(u8 slot)
{
	W8(Platform5XCoordinate, (u8)(R8(Platform5XCoordinate) + 1u));
	W8(Platform6XCoordinate, (u8)(R8(Platform6XCoordinate) - 1u));
	ScheduleNextESRoutine(slot, 0x04u);
}

static void ESStartPlatforms56DissolveVisuals(u8 slot)
{
	W8(Platform56PaletteWidth, 0u);
	W8(Platform56GfxLo, 0u);
	W8(PlatformDissolveAnimationFlag0 + 2u, 1u);
	W8(PlatformDissolveAnimationFlag0 + 3u, 1u);
	W8(PlatformDissolveAnimationXCoord0 + 2u, 0x90u);
	W8(PlatformDissolveAnimationXCoord0 + 3u, 0x02u);
	W8(PlatformDissolveAnimationYCoord0 + 2u, 0x39u);
	W8(PlatformDissolveAnimationYCoord0 + 3u, 0x39u);
	ScheduleNextESRoutine(slot, 0x02u);
}

static void ESUpdatePlatforms56DissolveParticles(u8 slot)
{
	W8(PlatformDissolveAnimationXCoord0 + 2u, (u8)(R8(PlatformDissolveAnimationXCoord0 + 2u) + 1u));
	W8(PlatformDissolveAnimationXCoord0 + 3u, (u8)(R8(PlatformDissolveAnimationXCoord0 + 3u) - 1u));
	W8(PlatformDissolveAnimationYCoord0 + 2u, (u8)(R8(PlatformDissolveAnimationYCoord0 + 2u) + 1u));
	W8(PlatformDissolveAnimationYCoord0 + 3u, (u8)(R8(PlatformDissolveAnimationYCoord0 + 3u) + 1u));
	ScheduleNextESRoutine(slot, 0x02u);
}

static void ESAdvancePlatforms56DissolveFrame(u8 slot)
{
	W8(PlatformDissolveAnimationFlag0 + 2u, (u8)(R8(PlatformDissolveAnimationFlag0 + 2u) + 1u));
	W8(PlatformDissolveAnimationFlag0 + 3u, (u8)(R8(PlatformDissolveAnimationFlag0 + 3u) + 1u));
	ScheduleNextESRoutine(slot, 0x02u);
}

static void ESPlatform0ShakeLeft(u8 slot)
{
	W8(Platform0XCoordinate, (u8)(R8(Platform0XCoordinate) - 1u));
	ScheduleNextESRoutine(slot, 0x04u);
}

static void ESPlatform0ShakeRight(u8 slot)
{
	W8(Platform0XCoordinate, (u8)(R8(Platform0XCoordinate) + 1u));
	ScheduleNextESRoutine(slot, 0x04u);
}

static void ESStartPlatform0DissolveVisuals(u8 slot)
{
	W8(Platform0PaletteWidth, 0u);
	W8(Platform0GfxLo, 0u);
	W8(PlatformDissolveAnimationFlag0 + 4u, 1u);
	W8(PlatformDissolveAnimationFlag0 + 5u, 1u);
	W8(PlatformDissolveAnimationXCoord0 + 4u, 0x39u);
	W8(PlatformDissolveAnimationXCoord0 + 5u, 0x45u);
	W8(PlatformDissolveAnimationYCoord0 + 4u, 0x81u);
	W8(PlatformDissolveAnimationYCoord0 + 5u, 0x81u);
	ScheduleNextESRoutine(slot, 0x02u);
}

static void ESUpdatePlatform0DissolveParticles(u8 slot)
{
	W8(PlatformDissolveAnimationXCoord0 + 4u, (u8)(R8(PlatformDissolveAnimationXCoord0 + 4u) + 1u));
	W8(PlatformDissolveAnimationXCoord0 + 5u, (u8)(R8(PlatformDissolveAnimationXCoord0 + 5u) - 1u));
	W8(PlatformDissolveAnimationYCoord0 + 4u, (u8)(R8(PlatformDissolveAnimationYCoord0 + 4u) + 1u));
	W8(PlatformDissolveAnimationYCoord0 + 5u, (u8)(R8(PlatformDissolveAnimationYCoord0 + 5u) + 1u));
	ScheduleNextESRoutine(slot, 0x02u);
}

static void ESAdvancePlatform0DissolveFrame(u8 slot)
{
	W8(PlatformDissolveAnimationFlag0 + 4u, (u8)(R8(PlatformDissolveAnimationFlag0 + 4u) + 1u));
	W8(PlatformDissolveAnimationFlag0 + 5u, (u8)(R8(PlatformDissolveAnimationFlag0 + 5u) + 1u));
	ScheduleNextESRoutine(slot, 0x02u);
}

static void ESDissolvingPlatformAnimationCleanup(u8 slot)
{
	for(u8 y = 0u; y < 6u; y++){
		W8(PlatformDissolveAnimationFlag0 + y, 0u);
	}
	CancelESRoutine(slot);
}

static void RunActiveESRoutine(u8 slot, u8 index)
{
	switch(index){
		case 0x01u:
			ESSetPointedValueFromRandom(slot);
			break;
		case 0x02u:
			ESAdvanceLavaSparkleFrame(slot);
			break;
		case 0x03u:
			ESReverseLavaSparkleFrame(slot);
			break;
		case 0x04u:
			ESSetRandomLavaSparkleFrameAndCancel(slot);
			break;
		case 0x05u:
			W8(LeftFlameAnimationIndex, 0x15u);
			W8(RightFlameAnimationIndex, 0x06u);
			ScheduleNextESRoutine(slot, 0x01u);
			break;
		case 0x06u:
			ESDoFlameAnimation(slot);
			break;
		case 0x07u:
			W8(BridgeBurningWidth, 0x1Eu);
			W8(ESRoutineIndex + 0x08u, 0x05u);
			W8(ESTemp6E, 0x1Eu);
			ScheduleNextESRoutine(slot, 0x14u);
			break;
		case 0x08u:
			W8(BridgeBurningWidth, (u8)(R8(BridgeBurningWidth) + 1u));
			W8(ESTemp6E, (u8)(R8(ESTemp6E) - 1u));
			if((R8(ESTemp6E) & 0x80u) != 0u){
				W8(ESTemp6E, 0x10u);
				ScheduleNextESRoutine(slot, 0x0Fu);
			}else{
				W8(BridgeLeftGfxByte1, (u8)(R8(BridgeLeftGfxByte1) + 1u));
				W8(BridgeLeftGfxByte3, (u8)(R8(BridgeLeftGfxByte3) + 1u));
				W8(BridgeLeftGfxByte2, (u8)(R8(BridgeLeftGfxByte2) + 1u));
				W8(BridgeRightGfxByte1, (u8)(R8(BridgeRightGfxByte1) - 1u));
				W8(BridgeRightGfxByte3, (u8)(R8(BridgeRightGfxByte3) - 1u));
				W8(BridgeRightGfxByte2, (u8)(R8(BridgeRightGfxByte2) - 1u));
				ScheduleThisRoutineAgainAfterDelay(slot, 0x0Fu);
			}
			break;
		case 0x09u:
			W8(ESTemp6E, (u8)(R8(ESTemp6E) - 1u));
			if((R8(ESTemp6E) & 0x80u) != 0u){
				CancelESRoutine(slot);
			}else{
				W8(BridgeLeftGfxByte1, (u8)(R8(BridgeLeftGfxByte1) - 1u));
				W8(BridgeLeftGfxByte3, (u8)(R8(BridgeLeftGfxByte3) - 1u));
				W8(BridgeRightGfxByte1, (u8)(R8(BridgeRightGfxByte1) + 1u));
				W8(BridgeRightGfxByte3, (u8)(R8(BridgeRightGfxByte3) + 1u));
				ScheduleThisRoutineAgainAfterDelay(slot, 0x0Fu);
			}
			break;
		case 0x0Au:
			StartLavaRiseRoutine(slot, 0x06u);
			break;
		case 0x0Bu:
			RaiseLavaAgainOrFinish(slot, LeftLavaLevelWave1, RightLavaLevelWave1, 0x03u, 0x04u);
			break;
		case 0x0Cu:
			W8(LeftLavaLevelWave2 + 1u, 0xFFu);
			W8(RightLavaLevelWave2 + 1u, 0x7Cu);
			StartLavaRiseRoutine(slot, 0x06u);
			break;
		case 0x0Du:
			RaiseLavaAgainOrFinish(slot, LeftLavaLevelWave2, RightLavaLevelWave2, 0x01u, 0x02u);
			break;
		case 0x0Eu:
			W8(LeftLavaLevelWave3 + 1u, 0xFFu);
			W8(RightLavaLevelWave3 + 1u, 0x7Cu);
			StartLavaRiseRoutine(slot, 0x02u);
			break;
		case 0x0Fu:
			RaiseLavaAgainOrFinish(slot, LeftLavaLevelWave3, RightLavaLevelWave3, 0x00u, 0xFFu);
			if(R8(ESRoutineIndex + slot) == 0u){
				W8(ESRoutineIndex + 0x07u, 0x07u);
			}
			break;
		case 0x10u:
			ScheduleNextESRoutine(slot, 0x46u);
			break;
		case 0x11u:
			if((R8(PterryState1) | R8(PterryState2) | R8(PterryState3)) != 0u){
				SetAnyPterrysToLeaving();
				ScheduleThisRoutineAgainAfterDelay(slot, 0x05u);
			}else{
				DisplayLevelStartMsg();
				CancelESRoutine(slot);
			}
			break;
		case 0x12u:
			ScheduleNextESRoutine(slot, 0x1Eu);
			break;
		case 0x13u:
			DisplayGameMessage(0x02u);
			CancelESRoutine(slot);
			break;
		case 0x14u:
			ScheduleNextESRoutine(slot, 0x50u);
			break;
		case 0x15u:
			InitializeWave();
			if(R8(IsEggWave) != 0u){
				SetupEggWave();
			}
			CancelESRoutine(slot);
			break;
		case 0x16u: case 0x17u: case 0x18u: case 0x19u:
			/* Original jump table labels these as unused bottom-platform dissolve
			 * entries, but StartPlayerDeath schedules them in slots 5/6.
			 * SpawnPlatformDissolved1 + slot aliases P0DeathState/P1DeathState.
			 */
			W8(SpawnPlatformDissolved1 + slot, (u8)(R8(SpawnPlatformDissolved1 + slot) + 1u));
			ScheduleNextESRoutine(slot, 0x04u);
			break;
		case 0x1Au:
			ScheduleNextESRoutine(slot, 0x04u);
			break;
		case 0x1Bu:
			W8(SpawnPlatformDissolved1 + slot, 0u);
			CancelESRoutine(slot);
			break;
		case 0x1Cu: case 0x1Eu: case 0x20u: case 0x22u:
			ESPlatform4ShakeLeft(slot);
			break;
		case 0x1Du: case 0x1Fu: case 0x21u: case 0x23u:
			ESPlatform4ShakeRight(slot);
			break;
		case 0x24u:
			ESStartPlatform4DissolveVisuals(slot);
			break;
		case 0x25u: case 0x26u: case 0x27u: case 0x29u: case 0x2Au: case 0x2Bu:
			ESUpdatePlatform4DissolveParticles(slot);
			break;
		case 0x28u:
			ESAdvancePlatform4DissolveFrame(slot);
			break;
		case 0x2Cu:
			ESDissolvingPlatformAnimationCleanup(slot);
			break;
		case 0x2Du: case 0x2Fu: case 0x31u: case 0x33u:
			ESPlatforms56ShakeLeft(slot);
			break;
		case 0x2Eu: case 0x30u: case 0x32u: case 0x34u:
			ESPlatforms56ShakeRight(slot);
			break;
		case 0x35u:
			ESStartPlatforms56DissolveVisuals(slot);
			break;
		case 0x36u: case 0x37u: case 0x38u: case 0x3Au: case 0x3Bu: case 0x3Cu:
			ESUpdatePlatforms56DissolveParticles(slot);
			break;
		case 0x39u:
			ESAdvancePlatforms56DissolveFrame(slot);
			break;
		case 0x3Du:
			ESDissolvingPlatformAnimationCleanup(slot);
			break;
		case 0x3Eu: case 0x40u: case 0x42u: case 0x44u:
			ESPlatform0ShakeLeft(slot);
			break;
		case 0x3Fu: case 0x41u: case 0x43u: case 0x45u:
			ESPlatform0ShakeRight(slot);
			break;
		case 0x46u:
			ESStartPlatform0DissolveVisuals(slot);
			break;
		case 0x47u: case 0x48u: case 0x49u: case 0x4Bu: case 0x4Cu: case 0x4Du:
			ESUpdatePlatform0DissolveParticles(slot);
			break;
		case 0x4Au:
			ESAdvancePlatform0DissolveFrame(slot);
			break;
		case 0x4Eu:
			ESDissolvingPlatformAnimationCleanup(slot);
			break;
		default:
			CancelESRoutine(slot);
			break;
	}
}

void ESRoutineScheduler(void)
{
	W8(IncrementingRandSeed, (u8)(R8(IncrementingRandSeed) + 1u));
	for(u8 slot = GetESSchedulerStartSlot(); ; slot--){
		u8 index = R8(ESRoutineIndex + slot);
		if(index != GetCancelledESRoutineIndex()){
			if(ESRoutineIndexIsDelayed(index)){
				u8 timer = StepESRoutineTimer(R8(ESRoutineTimer + slot));
				W8(ESRoutineTimer + slot, timer);
				if(ESDelayTimerExpired(timer)){
					W8(ESRoutineIndex + slot, DecodeESDelayedRoutineIndex(index));
				}
			}else{
				RunActiveESRoutine(slot, index);
			}
		}
		if(slot == 0u){
			break;
		}
	}
}
