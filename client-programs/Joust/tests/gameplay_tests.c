#include "joust7800_consts.h"
#include "joust7800_game.h"
#include "joust7800_platform.h"
#include "joust7800_ram.h"
#include "joust7800_tables.h"
#include "joust7800_view.h"
#include "joust_uzebox_backend.h"
#include "joust_uzebox_assets.h"
#include "joust_uzebox_debug.h"
#include "joust_uzebox_input.h"
#include "joust_video_mode3like.h"
#include "joust_video_mode24_rle.h"
#include "videoMode24.h"
#include "joust_uzebox_asset_banks.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ASSERT_EQ_U8(name, actual, expected) do { \
	u8 assert_actual__ = (u8)(actual); \
	u8 assert_expected__ = (u8)(expected); \
	if(assert_actual__ != assert_expected__){ \
		fprintf(stderr, "%s:%d: %s expected %02X got %02X\n", __FILE__, __LINE__, (name), assert_expected__, assert_actual__); \
		exit(1); \
	} \
} while(0)


#define ASSERT_EQ_U16(name, actual, expected) do { \
	u16 assert_actual__ = (u16)(actual); \
	u16 assert_expected__ = (u16)(expected); \
	if(assert_actual__ != assert_expected__){ \
		fprintf(stderr, "%s:%d: %s expected %04X got %04X\n", __FILE__, __LINE__, (name), assert_expected__, assert_actual__); \
		exit(1); \
	} \
} while(0)

#define ASSERT_EQ_U32(name, actual, expected) do { \
	u32 assert_actual__ = (u32)(actual); \
	u32 assert_expected__ = (u32)(expected); \
	if(assert_actual__ != assert_expected__){ \
		fprintf(stderr, "%s:%d: %s expected %08lX got %08lX\n", __FILE__, __LINE__, (name), (unsigned long)assert_expected__, (unsigned long)assert_actual__); \
		exit(1); \
	} \
} while(0)

#define ASSERT_TRUE(name, expr) do { \
	if(!(expr)){ \
		fprintf(stderr, "%s:%d: %s failed\n", __FILE__, __LINE__, (name)); \
		exit(1); \
	} \
} while(0)

typedef struct GameplaySnapshot {
	u8 p0_state;
	u8 p0_x;
	u8 p0_y;
	u8 p0_xvel;
	u8 p0_yvel_hi;
	u8 p0_yvel_lo;
	u8 p0_lives;
	u8 p0_score0;
	u8 p0_score1;
	u8 p0_score2;
	u8 level_bcd;
	u8 enemy_count;
	u8 egg_count;
	u8 render_count;
	u8 timer_lo;
	u8 timer_hi;
} GameplaySnapshot;

static const InputState NeutralInput = {0xFFu, 0x80u, 0x80u, 0xFFu};

static GameplaySnapshot CaptureSnapshot(void)
{
	GameplaySnapshot s;
	s.p0_state = R8(GameObjectState + 0u);
	s.p0_x = R8(GameObjectXCoordHi + 0u);
	s.p0_y = R8(GameObjectYCoordHi + 0u);
	s.p0_xvel = R8(GameObjectXVelocity + 0u);
	s.p0_yvel_hi = R8(GameObjectYVelocityHi + 0u);
	s.p0_yvel_lo = R8(GameObjectYVelocityLo + 0u);
	s.p0_lives = R8(P0Lives);
	s.p0_score0 = R8(P0Score + 0u);
	s.p0_score1 = R8(P0Score + 1u);
	s.p0_score2 = R8(P0Score + 2u);
	s.level_bcd = R8(LevelBCD);
	s.enemy_count = R8(EnemyBirdCount);
	s.egg_count = R8(EggsPresentCount);
	s.render_count = R8(RenderListCount);
	s.timer_lo = R8(TimerLo);
	s.timer_hi = R8(TimerHi);
	return s;
}

static void ResetAndStartOnePlayer(void)
{
	Platform_SetInput(&NeutralInput);
	ColdInit();
	Platform_SetInput(&NeutralInput);
	StartNewGameFromMenu();
}

static void RunFrames(u8 count)
{
	for(u8 i = 0u; i < count; i++){
		Frame();
	}
}


static void ResetBareGameplayState(void)
{
	memset(ram, 0, JOUST7800_RAM_SIZE);
	Cpu_SetCarry(0u);
	Platform_SetInput(&NeutralInput);
	W8(SFXChannel0Index, SFX_ChannelAvailable);
	W8(SFXChannel1Index, SFX_ChannelAvailable);
	W8(BridgeLeftGfxByte2,0xFDu);
	W8(BridgeRightGfxByte2,0x82u);
	W8(P0CurrentFire, 0xFFu);
	W8(P1CurrentFire, 0xFFu);
	W8(SWCHA, 0xFFu);
	W8(SWCHB, 0xFFu);
	W8(DemoMode, 0u);
	W8(Difficulty, Difficulty_Intermediate);
	W8(PlayerCount, 0u);
	W8(P0Lives, 0x04u);
	W8(P1Lives, 0xFFu);
	W8(P0ExtraLifeScore, 0x80u);
	W8(P1ExtraLifeScore, 0x80u);
	W8(MaxEnemyBirdCount, 0x08u);
	W8(SpawnPlatformDissolved0, 1u);
	W8(SpawnPlatformDissolved1, 1u);
	W8(SpawnPlatformDissolved2, 1u);
	W8(SpawnPlatformDissolved3, 1u);
}

static void TestWaveAndEggWaveSetup(void)
{
	ResetBareGameplayState();
	W8(Level, 0x04u);
	W8(LevelBCD, 0x04u);
	W8(IsEggWave, 0u);
	W8(OldPlatformPresentBitmask, 0xFFu);
	SetupWaveForCurrentLevel();
	ASSERT_EQ_U8("egg-wave flag set", R8(IsEggWave), 1u);
	ASSERT_EQ_U8("egg-wave level backed up", R8(Level), 0x03u);
	ASSERT_EQ_U8("egg-wave max enemy count", R8(MaxEnemyBirdCount), MaxEnemyBirdCountLUT[1]);
	ASSERT_EQ_U8("egg-wave enemy type", R8(EggWaveEnemyType), EggWaveEnemyTypeLUT[1]);
	ASSERT_EQ_U8("egg-wave setup scheduled", R8(ESRoutineIndex + 0x11u), 0x14u);

	W8(IncrementingRandSeed, 0u);
	Cpu_SetCarry(0u);
	SetupEggWave();
	ASSERT_EQ_U8("egg-wave enemies inactive", R8(EnemyBirdCount), 0u);
	ASSERT_EQ_U8("egg-wave has twelve eggs", R8(EggsPresentCount), 0x0Cu);
	for(u8 i = 0u; i < 0x0Cu; i++){
		ASSERT_EQ_U8("egg-wave slot state", R8(GameObjectState + 0x0Du + i), EggState_Egg);
		ASSERT_EQ_U8("egg-wave slot not airborne", R8(GameObjectInAir + 0x0Du + i), 0u);
		ASSERT_EQ_U8("egg-wave slot type", R8(ObjectBirdLevelAndType + 0x0Du + i), R8(EggWaveEnemyType));
		ASSERT_TRUE("egg-wave timer initialized", R8(GameObjectCountdownLo + 0x0Du + i) != 0u || R8(GameObjectCountdownHi + 0x0Du + i) != 0u);
	}
	for(u8 i = 0u; i < 0x0Cu; i++){
		u8 same_y_count = 0u;
		for(u8 j = 0u; j < 0x0Cu; j++){
			if(R8(EggY + i) == R8(EggY + j)){
				same_y_count = (u8)(same_y_count + 1u);
				if(i != j){
					u8 dx = joust_abs_u8_from_sub(R8(EggX + i), R8(EggX + j));
					ASSERT_TRUE("same-platform eggs keep spacing", dx >= 5u);
				}
			}
		}
		ASSERT_TRUE("no platform gets six eggs", same_y_count <= 5u);
	}

	ResetBareGameplayState();
	W8(Level, 0x01u);
	W8(LevelBCD, 0x02u);
	W8(IsEggWave, 0u);
	W8(OldPlatformPresentBitmask, 0xFFu);
	SetupWaveForCurrentLevel();
	ASSERT_EQ_U8("normal wave stays non-egg", R8(IsEggWave), 0u);
	ASSERT_EQ_U8("single-player survival flag", R8(SurvivalWaveFlag), 1u);
	ASSERT_EQ_U8("single-player survived-state seed", R8(LevelWasSurvived), 1u);
	ASSERT_EQ_U8("normal wave max enemy count", R8(MaxEnemyBirdCount), 0x08u);
	ASSERT_EQ_U8("normal wave spawn scheduled", R8(ESRoutineIndex + 0x11u), 0x14u);
	ASSERT_EQ_U8("normal wave platform table", R8(PlatformsInLevel), PlatformsInLevelLUT[1]);
	ASSERT_TRUE("normal wave has active enemy entries", R8(MaxActiveEnemyIndex) < 8u);
}


static void ResetMessagePending(void)
{
	for(u8 i = 0u; i < 4u; i++){
		W8(MessageLine0Enable + i, 0xFFu);
		W8(MessageLine0Timer + i, 0xFFu);
	}
}


static void TestWaveDataSemanticHelpers(void)
{
	ResetBareGameplayState();
	ASSERT_EQ_U8("wave decode slot 0", DecodeEnemyWavePackedType(0x3Fu, 0u), 0x00u);
	ASSERT_EQ_U8("wave decode slot 1", DecodeEnemyWavePackedType(0x3Fu, 1u), 0x03u);
	ASSERT_EQ_U8("wave decode slot 2", DecodeEnemyWavePackedType(0x54u, 2u), 0x01u);
	ASSERT_EQ_U8("wave decode slot 3", DecodeEnemyWavePackedType(0x54u, 3u), 0x00u);
	ASSERT_EQ_U8("wave decode invalid slot", DecodeEnemyWavePackedType(0x54u, 4u), 0xFFu);

	ASSERT_EQ_U8("wave table index beginner level 0", GetWaveTableIndex(Difficulty_Beginner, 0u), 0u);
	ASSERT_EQ_U8("wave table index expert clamped level", GetWaveTableIndex(Difficulty_Expert, 0xFFu), 51u);
	ASSERT_EQ_U8("wave table index invalid difficulty clamps", GetWaveTableIndex(0xFFu, 0xFFu), 51u);
	ASSERT_EQ_U8("wave packed A beginner level 0", GetEnemyWavePackedByte(Difficulty_Beginner, 0u, 0u), 0x3Fu);
	ASSERT_EQ_U8("wave packed B beginner level 0", GetEnemyWavePackedByte(Difficulty_Beginner, 0u, 1u), 0xFFu);
	ASSERT_EQ_U8("wave packed nonzero bank selects B", GetEnemyWavePackedByte(Difficulty_Beginner, 0u, 0x80u), 0xFFu);

	ASSERT_EQ_U8("wave slot 0 beginner level 0", GetEnemyTypeForWaveSlot(Difficulty_Beginner, 0u, 0u), 0x00u);
	ASSERT_EQ_U8("wave slot 1 beginner level 0", GetEnemyTypeForWaveSlot(Difficulty_Beginner, 0u, 1u), 0x03u);
	ASSERT_EQ_U8("wave slot 7 beginner level 0", GetEnemyTypeForWaveSlot(Difficulty_Beginner, 0u, 7u), 0x03u);
	ASSERT_EQ_U8("wave invalid slot", GetEnemyTypeForWaveSlot(Difficulty_Beginner, 0u, 8u), 0xFFu);
	ASSERT_EQ_U8("wave max active beginner level 0", GetMaxActiveEnemyIndexForWave(Difficulty_Beginner, 0u), 0u);
	ASSERT_EQ_U8("wave max active beginner level 11", GetMaxActiveEnemyIndexForWave(Difficulty_Beginner, 11u), 5u);

	ASSERT_EQ_U8("platforms level 0", GetPlatformsInLevel(0u), 0x1Fu);
	ASSERT_EQ_U8("platforms level 39", GetPlatformsInLevel(39u), 0x05u);
	ASSERT_EQ_U8("platforms level clamp", GetPlatformsInLevel(0xFFu), 0x05u);
	ASSERT_EQ_U8("platform mask all", BuildPlatformPresentBitmask(0x1Fu), 0x7Fu);
	ASSERT_EQ_U8("platform mask middle", BuildPlatformPresentBitmask(0x0Cu), 0x78u);
	ASSERT_EQ_U8("platform mask bottom-only", BuildPlatformPresentBitmask(0x04u), 0x38u);
	ASSERT_EQ_U8("platform mask side-pair", BuildPlatformPresentBitmask(0x06u), 0x3Cu);

	ASSERT_EQ_U8("egg wave index level 4", GetEggWaveIndexForLevel(4u), 1u);
	ASSERT_EQ_U8("egg wave index clamps", GetEggWaveIndexForLevel(0xFFu), 9u);
	ASSERT_EQ_U8("egg wave max enemy count level 4", GetEggWaveMaxEnemyCount(4u), MaxEnemyBirdCountLUT[1]);
	ASSERT_EQ_U8("egg wave enemy type level 4", GetEggWaveEnemyType(4u), EggWaveEnemyTypeLUT[1]);
	ASSERT_EQ_U8("egg wave first slot", GetEggWaveFirstSlot(), 0x0Bu);
	ASSERT_EQ_U8("egg wave last slot", GetEggWaveLastSlot(), 0x00u);
	ASSERT_EQ_U8("egg wave initial platform", GetEggWaveInitialPlatformIndex(), 0x07u);
	ASSERT_EQ_U8("egg wave next platform decrements", GetNextEggWavePlatformIndex(7u), 6u);
	ASSERT_EQ_U8("egg wave next platform wraps", GetNextEggWavePlatformIndex(0u), 7u);
	ASSERT_EQ_U8("egg object index first", GetEggObjectIndexForEggSlot(0u), 0x0Du);
	ASSERT_EQ_U8("egg object index last", GetEggObjectIndexForEggSlot(0x0Bu), 0x18u);
	ASSERT_EQ_U8("egg wave max per platform", GetEggWaveMaxEggsPerPlatform(), 5u);
	ASSERT_EQ_U8("egg wave minimum spacing", GetEggWaveMinimumSamePlatformSpacing(), 5u);
	ASSERT_TRUE("egg random fits platform", EggWaveRandomFitsPlatform(0x58u, 7u));
	ASSERT_TRUE("egg random equal max rejected", !EggWaveRandomFitsPlatform(0x59u, 7u));
	ASSERT_TRUE("egg platform helper masks index", EggWaveRandomFitsPlatform(0x58u, 0x0Fu));
	ASSERT_EQ_U8("egg spawn x", GetEggWaveSpawnX(1u, 7u), 0x46u);
	ASSERT_EQ_U8("egg spawn y", GetEggWaveSpawnY(7u), 0xAAu);
	ASSERT_TRUE("egg same platform too close", EggWaveDistanceTooCloseOnSamePlatform(4u));
	ASSERT_TRUE("egg same platform spacing ok", !EggWaveDistanceTooCloseOnSamePlatform(5u));

	for(u8 slot = 0u; slot <= 0x0Bu; slot++){
		W8(EggY + slot, 0x40u);
		W8(EggX + slot, (u8)(0x20u + slot * 8u));
	}
	ASSERT_TRUE("egg candidate allows fifth on platform", EggWaveCandidateLocationIsValid(7u));
	W8(EggX + 8u, 0x5Bu);
	ASSERT_TRUE("egg candidate rejects close same-y spacing", !EggWaveCandidateLocationIsValid(7u));
	W8(EggX + 8u, 0x80u);
	ASSERT_TRUE("egg candidate rejects sixth on platform", !EggWaveCandidateLocationIsValid(6u));

	W8(Difficulty, Difficulty_Beginner);
	W8(Level, 11u);
	W8(IsEggWave, 0u);
	W8(OldPlatformPresentBitmask, 0xFFu);
	SetupWaveForCurrentLevel();
	for(u8 slot = 0u; slot < 8u; slot++){
		ASSERT_EQ_U8("wave setup enemy type mirrors semantic helper", R8(EnemyBirdTypesForLevel + slot), GetEnemyTypeForWaveSlot(Difficulty_Beginner, 11u, slot));
	}
	ASSERT_EQ_U8("wave setup max active mirrors semantic helper", R8(MaxActiveEnemyIndex), GetMaxActiveEnemyIndexForWave(Difficulty_Beginner, 11u));
	ASSERT_EQ_U8("wave setup platforms mirrors semantic helper", R8(PlatformsInLevel), GetPlatformsInLevel(11u));
	ASSERT_EQ_U8("wave setup platform mask mirrors semantic helper", R8(PlatformPresentBitmask), BuildPlatformPresentBitmask(GetPlatformsInLevel(11u)));
}

static void TestAIDataSemanticHelpers(void)
{
	ResetBareGameplayState();
	ASSERT_EQ_U8("spawn progression level cap", GetBirdSpawnProgressionLevelCap(), 0x40u);
	ASSERT_EQ_U8("spawn progression clamp low", ClampBirdSpawnProgressionLevel(0x20u), 0x20u);
	ASSERT_EQ_U8("spawn progression clamp high", ClampBirdSpawnProgressionLevel(0xFFu), 0x40u);
	ASSERT_EQ_U8("spawn turn timer valid type count", GetBirdSpawnTurnTimerValidTypeCount(), 0x03u);
	ASSERT_TRUE("spawn type 2 has difficulty timer", BirdSpawnTypeHasDifficultyTimer(2u));
	ASSERT_TRUE("spawn type 3 lacks difficulty timer", !BirdSpawnTypeHasDifficultyTimer(3u));
	ASSERT_EQ_U8("spawn turn bucket max", GetBirdSpawnTurnTimerBucketMax(), 0x03u);
	ASSERT_EQ_U8("spawn ai bucket max", GetBirdSpawnAITimerBucketMax(), 0x07u);
	ASSERT_EQ_U8("spawn timer invalid index", GetBirdSpawnTimerInvalidIndex(), 0xFFu);
	ASSERT_EQ_U8("spawn ai mode sentinel", GetBirdSpawnAIModeSentinel(), 0x7Fu);
	ASSERT_TRUE("spawn ai mode accepts valid inputs", BirdSpawnAIModeInputsAreValid(2u, Difficulty_Expert));
	ASSERT_TRUE("spawn ai mode rejects invalid type", !BirdSpawnAIModeInputsAreValid(3u, Difficulty_Beginner));
	ASSERT_TRUE("spawn ai mode rejects invalid difficulty", !BirdSpawnAIModeInputsAreValid(0u, 0x80u));
	ASSERT_EQ_U8("spawn timer index builder", BuildBirdSpawnDifficultyTimerIndex(2u, 3u), 0x0Bu);
	ASSERT_EQ_U8("spawn progression level 0 beginner", GetBirdSpawnProgressionValue(0u, Difficulty_Beginner), 0u);
	ASSERT_EQ_U8("spawn progression caps level", GetBirdSpawnProgressionValue(0xFFu, Difficulty_Expert), 0x23u);
	ASSERT_EQ_U8("spawn turn bucket low", GetBirdSpawnTurnTimerBucket(0u, Difficulty_Beginner), 0u);
	ASSERT_EQ_U8("spawn turn bucket clamps", GetBirdSpawnTurnTimerBucket(0x20u, Difficulty_Expert), 3u);
	ASSERT_EQ_U8("spawn turn timer index type 2", GetBirdSpawnTurnTimerIndex(2u, 0u, Difficulty_Beginner), 8u);
	ASSERT_EQ_U8("spawn turn timer invalid type", GetBirdSpawnTurnTimerIndex(3u, 0u, Difficulty_Beginner), GetBirdSpawnTimerInvalidIndex());
	ASSERT_EQ_U8("spawn ai bucket low", GetBirdSpawnAITimerBucket(0u, Difficulty_Beginner), 0u);
	ASSERT_EQ_U8("spawn ai bucket clamps", GetBirdSpawnAITimerBucket(0x20u, Difficulty_Expert), 7u);
	ASSERT_EQ_U8("spawn ai timer lo low", GetBirdSpawnAITimerLo(0u, Difficulty_Beginner), AITimerByBirdTypeAndDifficultyLoLUT[0]);
	ASSERT_EQ_U8("spawn ai timer hi low", GetBirdSpawnAITimerHi(0u, Difficulty_Beginner), AITimerByBirdTypeAndDifficultyHiLUT[0]);
	ASSERT_EQ_U8("spawn ai timer lo high", GetBirdSpawnAITimerLo(0x20u, Difficulty_Expert), AITimerByBirdTypeAndDifficultyLoLUT[7]);
	ASSERT_EQ_U8("spawn ai timer hi high", GetBirdSpawnAITimerHi(0x20u, Difficulty_Expert), AITimerByBirdTypeAndDifficultyHiLUT[7]);

	ASSERT_EQ_U8("spawn ai mode sentinel", GetBirdSpawnAIMode(0u, 0u, Difficulty_Beginner), GetBirdSpawnAIModeSentinel());
	ASSERT_EQ_U8("spawn ai mode active threshold", GetBirdSpawnAIMode(0u, 4u, Difficulty_Intermediate), 0x05u);
	ASSERT_EQ_U8("spawn ai mode expired threshold", GetBirdSpawnAIMode(0u, 6u, Difficulty_Intermediate), 0u);
	ASSERT_EQ_U8("spawn ai mode type 2 expired", GetBirdSpawnAIMode(2u, 2u, Difficulty_Expert), 0u);
	ASSERT_EQ_U8("spawn ai mode invalid type", GetBirdSpawnAIMode(3u, 0u, Difficulty_Beginner), GetBirdSpawnAIModeSentinel());
	ASSERT_EQ_U8("spawn ai mode invalid difficulty", GetBirdSpawnAIMode(0u, 0u, 0x80u), GetBirdSpawnAIModeSentinel());

	ASSERT_EQ_U8("ai action valid bird type count", GetAIActionValidBirdTypeCount(), 0x05u);
	ASSERT_EQ_U8("ai action invalid timer", GetAIActionInvalidTimer(), 0xFFu);
	ASSERT_TRUE("ai action type 4 valid", AIActionBirdTypeIsValid(4u));
	ASSERT_TRUE("ai action type 5 invalid", !AIActionBirdTypeIsValid(5u));
	ASSERT_TRUE("ai action mode zero passive", AIActionModeIsPassive(0u));
	ASSERT_TRUE("ai action mode nonzero aggressive", !AIActionModeIsPassive(1u));
	ASSERT_TRUE("ai close category is explicit", !AIActionCategoryFallsBackToDistantProfile(AIActionCat_CloseDefensive));
	ASSERT_TRUE("ai optimal category is explicit", !AIActionCategoryFallsBackToDistantProfile(AIActionCat_OptimalAttack));
	ASSERT_TRUE("ai moderate category is explicit", !AIActionCategoryFallsBackToDistantProfile(AIActionCat_ModerateEngage));
	ASSERT_TRUE("ai far category is explicit", !AIActionCategoryFallsBackToDistantProfile(AIActionCat_FarApproach));
	ASSERT_TRUE("ai distant hold uses fallback", AIActionCategoryFallsBackToDistantProfile(AIActionCat_DistantHold));
	ASSERT_TRUE("ai distant sentinel uses fallback", AIActionCategoryFallsBackToDistantProfile(AIActionCat_DistantFallback));

	ASSERT_EQ_U8("ai action close timer", GetAIActionTimerForCategory(AIActionCat_CloseDefensive, 0u, 1u), AITimerCloseDefensive_ByType[1]);
	ASSERT_EQ_U8("ai action optimal passive timer", GetAIActionTimerForCategory(AIActionCat_OptimalAttack, 0u, 2u), AITimerMixedEngageAttack_ByType[2]);
	ASSERT_EQ_U8("ai action optimal aggressive timer", GetAIActionTimerForCategory(AIActionCat_OptimalAttack, 1u, 2u), AITimerAttackAggressive_ByType[2]);
	ASSERT_EQ_U8("ai action moderate passive timer", GetAIActionTimerForCategory(AIActionCat_ModerateEngage, 0u, 1u), AITimerEngagePassive_ByType[1]);
	ASSERT_EQ_U8("ai action moderate aggressive timer", GetAIActionTimerForCategory(AIActionCat_ModerateEngage, 1u, 1u), AITimerMixedEngageAttack_ByType[1]);
	ASSERT_EQ_U8("ai action far passive timer", GetAIActionTimerForCategory(AIActionCat_FarApproach, 0u, 3u), AITimerApproachPassive_ByType[3]);
	ASSERT_EQ_U8("ai action far aggressive timer", GetAIActionTimerForCategory(AIActionCat_FarApproach, 1u, 3u), AITimerDistantPassive_Or_ApproachAggressive_ByType[3]);
	ASSERT_EQ_U8("ai action distant hold passive timer", GetAIActionTimerForCategory(AIActionCat_DistantHold, 0u, 2u), AITimerDistantPassive_Or_ApproachAggressive_ByType[2]);
	ASSERT_EQ_U8("ai action distant hold aggressive timer", GetAIActionTimerForCategory(AIActionCat_DistantHold, 1u, 2u), AITimerDistantAggressive_ByType[2]);
	ASSERT_EQ_U8("ai action distant sentinel passive timer", GetAIActionTimerForCategory(AIActionCat_DistantFallback, 0u, 2u), AITimerDistantPassive_Or_ApproachAggressive_ByType[2]);
	ASSERT_EQ_U8("ai action unknown category preserves fallback", GetAIActionTimerForCategory(0x80u, 1u, 2u), AITimerDistantAggressive_ByType[2]);
	ASSERT_EQ_U8("ai action valid type 4 table value", GetAIActionTimerForCategory(AIActionCat_OptimalAttack, 1u, 4u), AITimerAttackAggressive_ByType[4]);
	ASSERT_EQ_U8("ai action invalid type", GetAIActionTimerForCategory(AIActionCat_CloseDefensive, 0u, 5u), GetAIActionInvalidTimer());

	ASSERT_EQ_U8("bird altitude low band", GetBirdAltitudeLowBandY(), 0x94u);
	ASSERT_EQ_U8("bird altitude mid band", GetBirdAltitudeMidBandY(), 0x52u);
	ASSERT_EQ_U8("bird altitude high band", GetBirdAltitudeHighBandY(), 0x15u);
	ASSERT_EQ_U8("bird altitude snap threshold", GetBirdAltitudeBandSnapThreshold(), 0x02u);
	ASSERT_TRUE("bird altitude exact is near", BirdAltitudeIsNearBand(0x94u, GetBirdAltitudeLowBandY()));
	ASSERT_TRUE("bird altitude one below is near", BirdAltitudeIsNearBand(0x93u, GetBirdAltitudeLowBandY()));
	ASSERT_TRUE("bird altitude one above is near", BirdAltitudeIsNearBand(0x95u, GetBirdAltitudeLowBandY()));
	ASSERT_TRUE("bird altitude threshold is exclusive", !BirdAltitudeIsNearBand(0x96u, GetBirdAltitudeLowBandY()));

	ASSERT_EQ_U8("ai proximity egg rider first slot", GetAIProximityEggOrRiderFirstSlot(), 0x0Du);
	ASSERT_TRUE("ai proximity player uses object band", !AIProximityTargetUsesEggRiderBand(1u));
	ASSERT_TRUE("ai proximity pterry uses object band", !AIProximityTargetUsesEggRiderBand(0x0Cu));
	ASSERT_TRUE("ai proximity egg uses rider band", AIProximityTargetUsesEggRiderBand(0x0Du));
	ASSERT_TRUE("ai proximity last egg uses rider band", AIProximityTargetUsesEggRiderBand(0x18u));
	ASSERT_EQ_U8("ai proximity object top probe", GetAIProximityTopProbeSubtrahend(1u), 0x02u);
	ASSERT_EQ_U8("ai proximity egg top probe", GetAIProximityTopProbeSubtrahend(0x0Du), 0xF2u);
	ASSERT_EQ_U8("ai proximity object band height", GetAIProximityBandHeight(1u), 0x06u);
	ASSERT_EQ_U8("ai proximity egg band height", GetAIProximityBandHeight(0x0Du), 0x02u);
	ASSERT_EQ_U8("ai proximity above base", GetAIProximityTargetAboveBaseIndex(), 0x00u);
	ASSERT_EQ_U8("ai proximity level base", GetAIProximityTargetLevelBaseIndex(), 0x04u);
	ASSERT_EQ_U8("ai proximity below base", GetAIProximityTargetBelowBaseIndex(), 0x08u);
	ASSERT_EQ_U8("ai proximity zero velocity bias", GetAIProximityVelocityBias(0u), 0x01u);
	ASSERT_EQ_U8("ai proximity negative unit velocity bias", GetAIProximityVelocityBias(0xFFu), 0x01u);
	ASSERT_EQ_U8("ai proximity moving velocity bias", GetAIProximityVelocityBias(0x01u), 0x02u);
	ASSERT_EQ_U8("ai proximity build index", BuildAIProximityIndex(GetAIProximityTargetLevelBaseIndex(), 0x01u), 0x06u);

	ASSERT_EQ_U8("ai target invalid index", GetAITargetInvalidIndex(), 0xFFu);
	ASSERT_TRUE("ai seeker player slot zero", AISeekerIsPlayerObject(0u));
	ASSERT_TRUE("ai seeker player slot one", AISeekerIsPlayerObject(1u));
	ASSERT_TRUE("ai seeker enemy slot false", !AISeekerIsPlayerObject(2u));
	ASSERT_EQ_U8("player target scan starts at last nonplayer", GetAITargetScanStartIndex(0u), 0x18u);
	ASSERT_EQ_U8("player target scan stops at first enemy", GetAITargetScanStopIndex(0u), 0x02u);
	ASSERT_EQ_U8("enemy target scan starts at p1", GetAITargetScanStartIndex(2u), 0x01u);
	ASSERT_EQ_U8("enemy target scan stops at p0", GetAITargetScanStopIndex(2u), 0x00u);
	ASSERT_TRUE("ai target rejects dead", !AITargetStateIsValid(State_Dead));
	ASSERT_TRUE("ai target accepts born player", AITargetStateIsValid(State_Born1));
	ASSERT_TRUE("ai target accepts normal", AITargetStateIsValid(State_Normal));
	ASSERT_TRUE("ai target rejects hit", !AITargetStateIsValid(State_Hit));
	ASSERT_TRUE("ai target accepts pterry normal", AITargetStateIsValid(PterryState_Normal));
	ASSERT_TRUE("ai target rejects hunter seeking", !AITargetStateIsValid(State_BirdSeekingRider));

	ASSERT_TRUE("ai timer hi active zero", !AITimerHiIsExpired(0x00u));
	ASSERT_TRUE("ai timer hi active positive", !AITimerHiIsExpired(0x7Fu));
	ASSERT_TRUE("ai timer hi expired negative", AITimerHiIsExpired(0x80u));
	ASSERT_EQ_U8("ai timer lo step normal", StepAITimerLo(0x02u), 0x01u);
	ASSERT_EQ_U8("ai timer lo step borrow", StepAITimerLo(0x00u), 0xFFu);
	ASSERT_TRUE("ai timer lo borrow true", AITimerLoBorrowed(0xFFu));
	ASSERT_TRUE("ai timer lo borrow false", !AITimerLoBorrowed(0x00u));
	ASSERT_EQ_U8("ai timer hi unchanged without borrow", StepAITimerHiAfterLoStep(0x03u, 0x02u), 0x03u);
	ASSERT_EQ_U8("ai timer hi decrements on borrow", StepAITimerHiAfterLoStep(0x03u, 0xFFu), 0x02u);
	ASSERT_EQ_U8("ai timer hi not stepped when already expired", StepAITimerHiAfterLoStep(0x80u, 0xFFu), 0x80u);
	ASSERT_TRUE("ai timer active after step", !AITimerExpiredAfterStep(0x00u));
	ASSERT_TRUE("ai timer expired after step", AITimerExpiredAfterStep(0xFFu));

	ASSERT_TRUE("bird turn timer hi active zero", !BirdTurnTimerHiIsExpired(0x00u));
	ASSERT_TRUE("bird turn timer hi active positive", !BirdTurnTimerHiIsExpired(0x7Fu));
	ASSERT_TRUE("bird turn timer hi expired negative", BirdTurnTimerHiIsExpired(0x80u));
	ASSERT_EQ_U8("bird turn timer lo step normal", StepBirdTurnTimerLo(0x02u), 0x01u);
	ASSERT_EQ_U8("bird turn timer lo step borrow", StepBirdTurnTimerLo(0x00u), 0xFFu);
	ASSERT_TRUE("bird turn timer lo borrow true", BirdTurnTimerLoBorrowed(0xFFu));
	ASSERT_TRUE("bird turn timer lo borrow false", !BirdTurnTimerLoBorrowed(0x00u));
	ASSERT_EQ_U8("bird turn timer hi unchanged without borrow", StepBirdTurnTimerHiAfterLoStep(0x03u, 0x02u), 0x03u);
	ASSERT_EQ_U8("bird turn timer hi decrements on borrow", StepBirdTurnTimerHiAfterLoStep(0x03u, 0xFFu), 0x02u);
	ASSERT_EQ_U8("bird turn random low mask", GetBirdTurnRandomLowMask(), 0x0Fu);
	ASSERT_TRUE("bird turn active after step", !BirdTurnTimerExpiredAfterStep(0x00u));
	ASSERT_TRUE("bird turn expired after step", BirdTurnTimerExpiredAfterStep(0xFFu));
	ASSERT_EQ_U8("bird turn opposite left seed", BuildBirdTurnOppositeDirectionSeed(Direction_Left), 0x00u);
	ASSERT_EQ_U8("bird turn opposite right seed", BuildBirdTurnOppositeDirectionSeed(Direction_Right), 0xFEu);

	ASSERT_EQ_U8("lower arena event clear y", GetBirdLowerArenaEventTimerClearY(), 0xA2u);
	ASSERT_EQ_U8("lower arena soft guard y", GetBirdLowerArenaSoftDiveGuardY(), 0x92u);
	ASSERT_EQ_U8("lower arena hard guard y", GetBirdLowerArenaHardDiveGuardY(), 0x88u);
	ASSERT_EQ_U8("lower arena soft velocity threshold", GetBirdLowerArenaSoftDiveMinimumYVelocityHi(), 0x01u);
	ASSERT_EQ_U8("lower arena hard velocity threshold", GetBirdLowerArenaHardDiveMinimumYVelocityHi(), 0x02u);
	ASSERT_TRUE("lower arena clear below threshold false", !BirdLowerArenaClearsEventTimer(0xA1u));
	ASSERT_TRUE("lower arena clear threshold true", BirdLowerArenaClearsEventTimer(0xA2u));
	ASSERT_EQ_U8("lower arena no guard above normal area", GetBirdLowerArenaDiveGuardVelocityThreshold(0x87u), 0xFFu);
	ASSERT_EQ_U8("lower arena hard guard threshold", GetBirdLowerArenaDiveGuardVelocityThreshold(0x88u), 0x02u);
	ASSERT_EQ_U8("lower arena hard guard upper edge", GetBirdLowerArenaDiveGuardVelocityThreshold(0x91u), 0x02u);
	ASSERT_EQ_U8("lower arena soft guard threshold", GetBirdLowerArenaDiveGuardVelocityThreshold(0x92u), 0x01u);
	ASSERT_TRUE("positive y velocity meets equal threshold", BirdYVelocityHiMeetsPositiveThreshold(0x02u, 0x02u));
	ASSERT_TRUE("positive y velocity below threshold false", !BirdYVelocityHiMeetsPositiveThreshold(0x01u, 0x02u));
	ASSERT_TRUE("negative y velocity rejected", !BirdYVelocityHiMeetsPositiveThreshold(0xFFu, 0x01u));
	ASSERT_TRUE("lower arena hard guard forces timer", BirdLowerArenaForcesDistantAggressiveTimer(0x88u, 0x02u));
	ASSERT_TRUE("lower arena hard guard rejects slow dive", !BirdLowerArenaForcesDistantAggressiveTimer(0x88u, 0x01u));
	ASSERT_TRUE("lower arena soft guard forces timer", BirdLowerArenaForcesDistantAggressiveTimer(0x92u, 0x01u));
	ASSERT_TRUE("lower arena clear suppresses timer force", !BirdLowerArenaForcesDistantAggressiveTimer(0xA2u, 0x02u));

	ASSERT_EQ_U8("troll minimum grab base y", GetTrollMinimumGrabBaseY(), 0xAEu);
	ASSERT_EQ_U8("troll minimum target y offset", GetTrollMinimumTargetYOffset(), 0x18u);
	ASSERT_EQ_U8("troll pull base velocity", GetTrollPullBaseVelocity(), 0x0Au);
	ASSERT_EQ_U8("troll pull difficulty bonus count", GetTrollPullDifficultyBonusCount(), 0x02u);
	ASSERT_EQ_U8("troll pull level difficulty term", BuildTrollPullLevelDifficultyTerm(5u, Difficulty_Expert), 0x0Bu);
	ASSERT_EQ_U8("troll grab y level 0", GetTrollMinimumGrabYForLevel(0u), 0xAEu);
	ASSERT_EQ_U8("troll grab y level 2", GetTrollMinimumGrabYForLevel(2u), 0xACu);
	ASSERT_EQ_U8("troll target y level 0", GetTrollMinimumTargetYForLevel(0u), 0x96u);
	ASSERT_EQ_U8("troll target y level 2", GetTrollMinimumTargetYForLevel(2u), 0x94u);
	ASSERT_EQ_U8("troll pull velocity level 0 beginner", GetTrollPullingVelocityForLevelDifficulty(0u, Difficulty_Beginner), 0x0Au);
	ASSERT_EQ_U8("troll pull velocity level 5 expert", GetTrollPullingVelocityForLevelDifficulty(5u, Difficulty_Expert), 0x20u);
	ASSERT_TRUE("enemy ai target delay double-scales low velocity", EnemyAITargetDelayUsesDoubleScale(0x7Fu));
	ASSERT_TRUE("enemy ai target delay single-scales high velocity", !EnemyAITargetDelayUsesDoubleScale(0x80u));
	ASSERT_EQ_U8("enemy ai target delay scale low velocity", ScaleEnemyAITargetDelayValue(0x0Au), 0x28u);
	ASSERT_EQ_U8("enemy ai target delay scale high velocity", ScaleEnemyAITargetDelayValue(0xC0u), 0x80u);
	ASSERT_EQ_U8("enemy ai target delay invert", InvertEnemyAITargetDelayScale(0x28u), 0xD7u);
	ASSERT_EQ_U8("enemy ai target delay from pull velocity", GetEnemyAITargetDelayBaseForPullVelocity(0x20u), 0x7Fu);
	ASSERT_EQ_U8("enemy ai target delay high-boundary velocity", GetEnemyAITargetDelayBaseForPullVelocity(0x80u), 0xFFu);
	ASSERT_EQ_U8("enemy ai target delay level 0 beginner", GetEnemyAITargetDelayBaseForLevelDifficulty(0u, Difficulty_Beginner), 0xD7u);

	ASSERT_EQ_U8("physics valid type count", GetBirdPhysicsValidTypeCount(), 0x05u);
	ASSERT_EQ_U8("physics invalid index", GetBirdPhysicsInvalidIndex(), 0xFFu);
	ASSERT_EQ_U8("physics early level cutoff", GetBirdPhysicsEarlyLevelCutoff(), 0x02u);
	ASSERT_TRUE("physics type valid low", BirdPhysicsTypeIsValid(4u));
	ASSERT_TRUE("physics type invalid", !BirdPhysicsTypeIsValid(5u));
	ASSERT_TRUE("physics early level true", BirdPhysicsLevelUsesEarlyProfile(1u));
	ASSERT_TRUE("physics early level false", !BirdPhysicsLevelUsesEarlyProfile(2u));
	ASSERT_EQ_U8("physics early fast count", GetBirdPhysicsFastTypeCountForLevel(1u), 0x03u);
	ASSERT_EQ_U8("physics later fast count", GetBirdPhysicsFastTypeCountForLevel(2u), 0x04u);
	ASSERT_TRUE("physics early type 2 fast", BirdPhysicsTypeUsesFastProfile(1u, 2u));
	ASSERT_TRUE("physics early type 3 slow", !BirdPhysicsTypeUsesFastProfile(1u, 3u));
	ASSERT_TRUE("physics later type 3 fast", BirdPhysicsTypeUsesFastProfile(2u, 3u));
	ASSERT_TRUE("physics later type 4 slow", !BirdPhysicsTypeUsesFastProfile(2u, 4u));
	ASSERT_TRUE("physics beginner difficulty true", BirdPhysicsDifficultyUsesBeginnerProfile(Difficulty_Beginner));
	ASSERT_TRUE("physics beginner difficulty false", !BirdPhysicsDifficultyUsesBeginnerProfile(Difficulty_Expert));
	ASSERT_EQ_U8("physics max profile early beginner fast", GetBirdPhysicsIndexMaxForProfile(true, true, true), 0x03u);
	ASSERT_EQ_U8("physics max profile later advanced slow", GetBirdPhysicsIndexMaxForProfile(false, false, false), 0x00u);
	ASSERT_EQ_U8("physics min profile early beginner fast", GetBirdPhysicsIndexMinForProfile(true, true, true), 0x07u);
	ASSERT_EQ_U8("physics min profile later advanced slow", GetBirdPhysicsIndexMinForProfile(false, false, false), 0x0Au);

	ASSERT_EQ_U8("physics max early beginner type 0", GetBirdPhysicsIndexMaxForType(0u, Difficulty_Beginner, 0u), 0x03u);
	ASSERT_EQ_U8("physics min early beginner type 0", GetBirdPhysicsIndexMinForType(0u, Difficulty_Beginner, 0u), 0x07u);
	ASSERT_EQ_U8("physics max early beginner type 3", GetBirdPhysicsIndexMaxForType(0u, Difficulty_Beginner, 3u), 0x02u);
	ASSERT_EQ_U8("physics min early beginner type 3", GetBirdPhysicsIndexMinForType(0u, Difficulty_Beginner, 3u), 0x08u);
	ASSERT_EQ_U8("physics max early hard type 4", GetBirdPhysicsIndexMaxForType(0u, Difficulty_Expert, 4u), 0x01u);
	ASSERT_EQ_U8("physics min early hard type 4", GetBirdPhysicsIndexMinForType(0u, Difficulty_Expert, 4u), 0x09u);
	ASSERT_EQ_U8("physics max later beginner type 4", GetBirdPhysicsIndexMaxForType(2u, Difficulty_Beginner, 4u), 0x01u);
	ASSERT_EQ_U8("physics min later beginner type 4", GetBirdPhysicsIndexMinForType(2u, Difficulty_Beginner, 4u), 0x09u);
	ASSERT_EQ_U8("physics max later hard type 4", GetBirdPhysicsIndexMaxForType(2u, Difficulty_Expert, 4u), 0x00u);
	ASSERT_EQ_U8("physics min later hard type 4", GetBirdPhysicsIndexMinForType(2u, Difficulty_Expert, 4u), 0x0Au);
	ASSERT_EQ_U8("physics max invalid type", GetBirdPhysicsIndexMaxForType(0u, Difficulty_Beginner, 5u), 0xFFu);
	ASSERT_EQ_U8("physics min invalid type", GetBirdPhysicsIndexMinForType(0u, Difficulty_Beginner, 5u), 0xFFu);

	W8(Level, 2u);
	W8(Difficulty, Difficulty_Expert);
	W8(LevelWasSurvived, 1u);
	W8(PlayersWereATeam, 1u);
	W8(PlayerWasGladiator, 1u);
	W8(SurvivalWaveFlag, 1u);
	W8(TeamWaveFlag, 1u);
	W8(GladiatorWaveFlag, 1u);
	W8(PterryWave, 1u);
	UpdateAIParametersForLevel();
	ASSERT_EQ_U8("ai setup troll grab mirrors helper", R8(TrollMinimumGrabYCoord), GetTrollMinimumGrabYForLevel(2u));
	ASSERT_EQ_U8("ai setup troll target mirrors helper", R8(TrollMinimumTargetYCoord), GetTrollMinimumTargetYForLevel(2u));
	ASSERT_EQ_U8("ai setup pull mirrors helper", R8(TrollPullingVelocity), GetTrollPullingVelocityForLevelDifficulty(2u, Difficulty_Expert));
	ASSERT_EQ_U8("ai setup target delay mirrors helper", R8(EnemyAITargetDelayBase), GetEnemyAITargetDelayBaseForLevelDifficulty(2u, Difficulty_Expert));
	for(u8 type = 0u; type < GetBirdPhysicsValidTypeCount(); type++){
		ASSERT_EQ_U8("ai setup physics max mirrors helper", R8(BirdPhysicsIndexMaxByType + type), GetBirdPhysicsIndexMaxForType(2u, Difficulty_Expert, type));
		ASSERT_EQ_U8("ai setup physics min mirrors helper", R8(BirdPhysicsIndexMinByType + type), GetBirdPhysicsIndexMinForType(2u, Difficulty_Expert, type));
	}
	ASSERT_EQ_U8("ai setup clears survival seed", R8(LevelWasSurvived), 0u);
	ASSERT_EQ_U8("ai setup clears team seed", R8(PlayersWereATeam), 0u);
	ASSERT_EQ_U8("ai setup clears gladiator seed", R8(PlayerWasGladiator), 0u);
	ASSERT_EQ_U8("ai setup clears survival flag", R8(SurvivalWaveFlag), 0u);
	ASSERT_EQ_U8("ai setup clears team flag", R8(TeamWaveFlag), 0u);
	ASSERT_EQ_U8("ai setup clears gladiator flag", R8(GladiatorWaveFlag), 0u);
	ASSERT_EQ_U8("ai setup clears pterry flag", R8(PterryWave), 0u);

	ResetBareGameplayState();
	W8(Level, 6u);
	W8(Difficulty, Difficulty_Advanced);
	W8(ObjectBirdLevelAndType + 2u, 1u);
	W8(IncrementingRandSeed, 0u);
	Cpu_SetCarry(0u);
	SpawnNewBird(2u);
	ASSERT_EQ_U8("spawn ai mode mirrors helper", R8(GameObjectAIMode + 2u), GetBirdSpawnAIMode(1u, 6u, Difficulty_Advanced));
	ASSERT_EQ_U8("spawn progression temp mirrors helper", R8(Temp66), GetBirdSpawnProgressionValue(6u, Difficulty_Advanced));
	ASSERT_EQ_U8("spawn turn bucket temp mirrors helper", R8(TempCollisionOverlap), GetBirdSpawnTurnTimerBucket(6u, Difficulty_Advanced));
	ASSERT_EQ_U8("spawn turn index mirrors helper", R8(GameObjectTurnTimerIndex + 2u), GetBirdSpawnTurnTimerIndex(1u, 6u, Difficulty_Advanced));
	ASSERT_EQ_U8("spawn ai timer lo mirrors helper", R8(GameObjectAITimerLo + 2u), GetBirdSpawnAITimerLo(6u, Difficulty_Advanced));
	ASSERT_EQ_U8("spawn ai timer hi mirrors helper", R8(GameObjectAITimerHi + 2u), GetBirdSpawnAITimerHi(6u, Difficulty_Advanced));
}

static void TestEndOfWaveBonusMessagesAndScores(void)
{
	ASSERT_TRUE("gladiator failure helper true", GladiatorWavePlayerFailed(1u));
	ASSERT_TRUE("gladiator failure helper any nonzero", GladiatorWavePlayerFailed(0x80u));
	ASSERT_TRUE("gladiator failure helper false", !GladiatorWavePlayerFailed(0u));
	ASSERT_EQ_U8("gladiator success message helper", GetGladiatorWaveResultMessage(0u), 0x0Eu);
	ASSERT_EQ_U8("gladiator failure message helper", GetGladiatorWaveResultMessage(1u), 0x12u);
	ASSERT_TRUE("team bonus helper true", TeamWaveShouldAwardBonus(1u));
	ASSERT_TRUE("team bonus helper false", !TeamWaveShouldAwardBonus(0u));
	ASSERT_EQ_U8("team success message helper", GetTeamWaveResultMessage(1u), 0x0Du);
	ASSERT_EQ_U8("team failure message helper", GetTeamWaveResultMessage(0u), 0x11u);
	ASSERT_TRUE("survival bonus helper true", SurvivalWaveShouldAwardBonus(1u));
	ASSERT_TRUE("survival bonus helper false", !SurvivalWaveShouldAwardBonus(0u));
	ASSERT_EQ_U8("survival success message helper", GetSurvivalWaveResultMessage(1u), 0x0Cu);
	ASSERT_EQ_U8("survival failure message helper", GetSurvivalWaveResultMessage(0u), 0x10u);
	ASSERT_EQ_U8("points awarded message helper", GetEndOfWavePointsAwardedMessage(), 0x0Fu);
	ASSERT_EQ_U8("end wave bonus score hi", GetEndOfWaveBonusScoreHi(), 0x03u);
	ASSERT_EQ_U8("end wave bonus score lo", GetEndOfWaveBonusScoreLo(), 0x00u);
	ASSERT_EQ_U8("end wave bonus scheduler slot", GetEndOfWaveBonusSchedulerSlot(), 0x0Cu);
	ASSERT_EQ_U8("end wave bonus scheduler routine", GetEndOfWaveBonusSchedulerRoutineIndex(), 0x10u);

	ResetBareGameplayState();
	ResetMessagePending();
	W8(P1Lives, 0x04u);
	W8(TeamWaveFlag, 1u);
	W8(PlayersWereATeam, 1u);
	AwardEndOfWaveBonuses();
	ASSERT_EQ_U8("team bonus p0 score mid", R8(P0Score + 1u), 0x03u);
	ASSERT_EQ_U8("team bonus p1 score mid", R8(P1Score + 1u), 0x03u);
	ASSERT_EQ_U8("team bonus schedules display timer", R8(ESRoutineIndex + 0x0Cu), 0x10u);
	ASSERT_EQ_U8("team bonus message pending", R8(MessageLine0Enable + 1u), 0x0Du);
	ASSERT_EQ_U8("team points-awarded message pending", R8(MessageLine0Enable + 2u), 0x0Fu);

	ResetBareGameplayState();
	ResetMessagePending();
	W8(P1Lives, 0x04u);
	W8(TeamWaveFlag, 1u);
	W8(PlayersWereATeam, 0u);
	AwardEndOfWaveBonuses();
	ASSERT_EQ_U8("no-team p0 score unchanged", R8(P0Score + 1u), 0x00u);
	ASSERT_EQ_U8("no-team p1 score unchanged", R8(P1Score + 1u), 0x00u);
	ASSERT_EQ_U8("no-team does not schedule bonus timer", R8(ESRoutineIndex + 0x0Cu), 0x00u);
	ASSERT_EQ_U8("no-team message pending", R8(MessageLine0Enable + 1u), 0x11u);
	ASSERT_EQ_U8("no-team points-awarded message pending", R8(MessageLine0Enable + 2u), 0x0Fu);

	ResetBareGameplayState();
	ResetMessagePending();
	W8(SurvivalWaveFlag, 1u);
	W8(LevelWasSurvived, 1u);
	AwardEndOfWaveBonuses();
	ASSERT_EQ_U8("survival bonus p0 score mid", R8(P0Score + 1u), 0x03u);
	ASSERT_EQ_U8("survival bonus p1 score unchanged", R8(P1Score + 1u), 0x00u);
	ASSERT_EQ_U8("survival bonus schedules display timer", R8(ESRoutineIndex + 0x0Cu), 0x10u);
	ASSERT_EQ_U8("survival bonus message pending", R8(MessageLine0Enable + 1u), 0x0Cu);
	ASSERT_EQ_U8("survival points-awarded message pending", R8(MessageLine0Enable + 2u), 0x0Fu);

	ResetBareGameplayState();
	ResetMessagePending();
	W8(SurvivalWaveFlag, 1u);
	W8(LevelWasSurvived, 0u);
	AwardEndOfWaveBonuses();
	ASSERT_EQ_U8("no-survival p0 score unchanged", R8(P0Score + 1u), 0x00u);
	ASSERT_EQ_U8("no-survival does not schedule bonus timer", R8(ESRoutineIndex + 0x0Cu), 0x00u);
	ASSERT_EQ_U8("no-survival message pending", R8(MessageLine0Enable + 1u), 0x10u);
	ASSERT_EQ_U8("no-survival points-awarded message pending", R8(MessageLine0Enable + 2u), 0x0Fu);

	ResetBareGameplayState();
	ResetMessagePending();
	W8(GladiatorWaveFlag, 1u);
	W8(PlayerWasGladiator, 0u);
	AwardEndOfWaveBonuses();
	ASSERT_EQ_U8("gladiator success message pending", R8(MessageLine0Enable + 1u), 0x0Eu);
	ASSERT_EQ_U8("gladiator points-awarded message pending", R8(MessageLine0Enable + 2u), 0x0Fu);
	ASSERT_EQ_U8("gladiator flag cleared after success", R8(GladiatorWaveFlag), 0u);
	ASSERT_EQ_U8("player gladiator tracker cleared after success", R8(PlayerWasGladiator), 0u);

	ResetBareGameplayState();
	ResetMessagePending();
	W8(GladiatorWaveFlag, 1u);
	W8(PlayerWasGladiator, 1u);
	AwardEndOfWaveBonuses();
	ASSERT_EQ_U8("no-gladiator message pending", R8(MessageLine0Enable + 1u), 0x12u);
	ASSERT_EQ_U8("no-gladiator points-awarded message pending", R8(MessageLine0Enable + 2u), 0x0Fu);
	ASSERT_EQ_U8("gladiator flag cleared after failure", R8(GladiatorWaveFlag), 0u);
	ASSERT_EQ_U8("player gladiator tracker cleared after failure", R8(PlayerWasGladiator), 0u);
}

static void TestSetupNextLevelSchedulingAndRepeat(void)
{
	ASSERT_EQ_U8("bcd add 09 to 10", AddOneBcdByte(0x09u), 0x10u);
	ASSERT_EQ_U8("bcd add 19 to 20", AddOneBcdByte(0x19u), 0x20u);
	ASSERT_EQ_U8("bcd add 99 wraps", AddOneBcdByte(0x99u), 0x00u);
	ASSERT_EQ_U8("inactive level bcd stays zero", GetNextLevelBcd(0x00u), 0x00u);
	ASSERT_EQ_U8("active level bcd increments", GetNextLevelBcd(0x39u), 0x40u);
	ASSERT_EQ_U8("next level normal increment", GetNextLevelValue(0x05u), 0x06u);
	ASSERT_EQ_U8("next level repeat window", GetNextLevelValue(0x27u), 0x20u);
	ASSERT_EQ_U8("next level high-bit level does not repeat", GetNextLevelValue(0xFFu), 0x00u);
	ASSERT_EQ_U8("wave 1 intro slot", GetLevelIntroRoutineSlot(0x01u), 0x0Au);
	ASSERT_EQ_U8("wave 1 intro routine", GetLevelIntroRoutineIndex(0x01u), 0x0Cu);
	ASSERT_EQ_U8("wave 2 intro slot", GetLevelIntroRoutineSlot(0x02u), 0x0Bu);
	ASSERT_EQ_U8("wave 2 intro routine", GetLevelIntroRoutineIndex(0x02u), 0x0Eu);
	ASSERT_EQ_U8("no intro slot for later waves", GetLevelIntroRoutineSlot(0x03u), 0xFFu);
	ASSERT_EQ_U8("no intro routine for later waves", GetLevelIntroRoutineIndex(0x03u), 0x00u);
	ASSERT_EQ_U8("idle transition routine schedules timer", GetWaveTransitionRoutineIndex(0x00u), 0x10u);
	ASSERT_EQ_U8("active transition routine preserved", GetWaveTransitionRoutineIndex(0x44u), 0x44u);

	ResetBareGameplayState();
	W8(Level, 0x00u);
	W8(LevelBCD, 0x01u);
	SetupNextLevel();
	ASSERT_EQ_U8("next level increments to wave 1", R8(Level), 0x01u);
	ASSERT_EQ_U8("level bcd increments to 2", R8(LevelBCD), 0x02u);
	ASSERT_EQ_U8("wave 1 lava setup scheduled", R8(ESRoutineIndex + 0x0Au), 0x0Cu);
	ASSERT_EQ_U8("end-wave transition timer scheduled", R8(ESRoutineIndex + 0x0Cu), 0x10u);

	ResetBareGameplayState();
	W8(Level, 0x01u);
	W8(LevelBCD, 0x02u);
	SetupNextLevel();
	ASSERT_EQ_U8("next level increments to wave 2", R8(Level), 0x02u);
	ASSERT_EQ_U8("level bcd increments to 3", R8(LevelBCD), 0x03u);
	ASSERT_EQ_U8("wave 2 lava setup scheduled", R8(ESRoutineIndex + 0x0Bu), 0x0Eu);
	ASSERT_EQ_U8("end-wave transition timer scheduled for wave 2", R8(ESRoutineIndex + 0x0Cu), 0x10u);

	ResetBareGameplayState();
	W8(Level, 0x27u);
	W8(LevelBCD, 0x39u);
	SetupNextLevel();
	ASSERT_EQ_U8("levels repeat back to 0x20 after 0x27", R8(Level), 0x20u);
	ASSERT_EQ_U8("level bcd still increments at repeat boundary", R8(LevelBCD), 0x40u);
	ASSERT_EQ_U8("repeat boundary schedules transition timer", R8(ESRoutineIndex + 0x0Cu), 0x10u);

	ResetBareGameplayState();
	W8(Level, 0x05u);
	W8(LevelBCD, 0x00u);
	SetupNextLevel();
	ASSERT_EQ_U8("zero level bcd stays zero", R8(LevelBCD), 0x00u);

	ResetBareGameplayState();
	W8(Level, 0x05u);
	W8(LevelBCD, 0x06u);
	W8(ESRoutineIndex + 0x0Cu, 0x44u);
	SetupNextLevel();
	ASSERT_EQ_U8("existing transition routine preserved", R8(ESRoutineIndex + 0x0Cu), 0x44u);
}

static void TestESRoutineSchedulerSemanticHelpers(void)
{
	ASSERT_EQ_U8("scheduler starts at highest ES slot", GetESSchedulerStartSlot(), 0x11u);
	ASSERT_EQ_U8("cancelled ES routine index", GetCancelledESRoutineIndex(), 0x00u);
	ASSERT_TRUE("zero ES routine is not delayed", !ESRoutineIndexIsDelayed(0x00u));
	ASSERT_TRUE("low ES routine is active", !ESRoutineIndexIsDelayed(0x7Fu));
	ASSERT_TRUE("high-bit ES routine is delayed", ESRoutineIndexIsDelayed(0x80u));
	ASSERT_EQ_U8("next routine delay encode", EncodeESNextRoutineDelayIndex(0x10u), 0xEFu);
	ASSERT_EQ_U8("next routine delay decode", DecodeESDelayedRoutineIndex(0xEFu), 0x11u);
	ASSERT_EQ_U8("same routine delay encode", EncodeESThisRoutineDelayIndex(0x10u), 0xF0u);
	ASSERT_EQ_U8("same routine delay decode", DecodeESDelayedRoutineIndex(0xF0u), 0x10u);
	ASSERT_EQ_U8("timer step decrements", StepESRoutineTimer(0x02u), 0x01u);
	ASSERT_EQ_U8("timer step wraps", StepESRoutineTimer(0x00u), 0xFFu);
	ASSERT_TRUE("timer not expired at one", !ESDelayTimerExpired(0x01u));
	ASSERT_TRUE("timer expired at zero", ESDelayTimerExpired(0x00u));

	ResetBareGameplayState();
	W8(IncrementingRandSeed, 0x44u);
	W8(ESRoutineIndex + 3u, 0x10u);
	W8(ESRoutineTimer + 3u, 0xAAu);
	ESRoutineScheduler();
	ASSERT_EQ_U8("scheduler increments rand seed", R8(IncrementingRandSeed), 0x45u);
	ASSERT_EQ_U8("active routine scheduled next delay", R8(ESRoutineIndex + 3u), EncodeESNextRoutineDelayIndex(0x10u));
	ASSERT_EQ_U8("active routine scheduled delay timer", R8(ESRoutineTimer + 3u), 0x46u);

	ResetBareGameplayState();
	W8(ESRoutineIndex + 4u, EncodeESNextRoutineDelayIndex(0x22u));
	W8(ESRoutineTimer + 4u, 0x02u);
	ESRoutineScheduler();
	ASSERT_EQ_U8("delayed routine timer decremented", R8(ESRoutineTimer + 4u), 0x01u);
	ASSERT_EQ_U8("delayed routine still encoded", R8(ESRoutineIndex + 4u), EncodeESNextRoutineDelayIndex(0x22u));
	ESRoutineScheduler();
	ASSERT_EQ_U8("delayed routine timer reaches zero", R8(ESRoutineTimer + 4u), 0x00u);
	ASSERT_EQ_U8("delayed routine activates next index", R8(ESRoutineIndex + 4u), 0x23u);

	ResetBareGameplayState();
	W8(ESRoutineIndex + 2u, 0x4Fu);
	ESRoutineScheduler();
	ASSERT_EQ_U8("unknown active routine cancels", R8(ESRoutineIndex + 2u), GetCancelledESRoutineIndex());
}

static void TestPterryRespawnTimerSemantics(void)
{
	u8 random_lo;
	u8 random_hi;
	u8 carry_in;
	u8 expected_shifted_lo;
	u8 expected_shifted_hi;
	u16 expected_timer;

	ASSERT_EQ_U8("random timer loop counter beginner", GetRandomTimerDifficultyLoopCounter(Difficulty_Beginner), 3u);
	ASSERT_EQ_U8("random timer loop counter expert", GetRandomTimerDifficultyLoopCounter(Difficulty_Expert), 0u);
	ASSERT_EQ_U8("random timer add count beginner", GetRandomTimerDifficultyAddCount(Difficulty_Beginner), 4u);
	ASSERT_EQ_U8("random timer add count expert", GetRandomTimerDifficultyAddCount(Difficulty_Expert), 1u);
	ASSERT_EQ_U8("random timer level term wave 0", GetRandomTimerLevelTerm(0x00u), 0x27u);
	ASSERT_EQ_U8("random timer level term repeat boundary", GetRandomTimerLevelTerm(0x27u), 0x00u);
	ASSERT_EQ_U8("random timer level term wraps", GetRandomTimerLevelTerm(0x28u), 0xFFu);
	ASSERT_EQ_U8("random timer carry into rand early", GetRandomTimerCarryIntoRand(0x00u), 1u);
	ASSERT_EQ_U8("random timer carry into rand last early", GetRandomTimerCarryIntoRand(0x07u), 1u);
	ASSERT_EQ_U8("random timer carry into rand later", GetRandomTimerCarryIntoRand(0x08u), 0u);
	ASSERT_EQ_U8("random timer carry into rand boundary", GetRandomTimerCarryIntoRand(0x27u), 0u);

	ASSERT_EQ_U16("pterry timer build zero", BuildPterryRespawnTimerFromRandom(0x00u, 0x00u, 0u), 0x0080u);
	ASSERT_EQ_U16("pterry timer build low carry", BuildPterryRespawnTimerFromRandom(0x80u, 0x00u, 0u), 0x0180u);
	ASSERT_EQ_U16("pterry timer build high carry into bias", BuildPterryRespawnTimerFromRandom(0x00u, 0x80u, 0u), 0x0081u);
	ASSERT_EQ_U16("pterry timer build final carry", BuildPterryRespawnTimerFromRandom(0xFFu, 0xFFu, 1u), 0x0080u);
	ASSERT_EQ_U8("pterry timer final carry clear", GetPterryRespawnTimerFinalCarry(0x00u, 0x80u, 0u), 0u);
	ASSERT_EQ_U8("pterry timer final carry set", GetPterryRespawnTimerFinalCarry(0xFFu, 0xFFu, 1u), 1u);
	ASSERT_EQ_U16("pterry timer half normal", HalvePterryCountdownTimer(0xB0u, 0x01u), 0x00D8u);
	ASSERT_EQ_U16("pterry timer half odd", HalvePterryCountdownTimer(0x05u, 0x00u), 0x0002u);
	ASSERT_EQ_U16("pterry timer half high bit", HalvePterryCountdownTimer(0x01u, 0x80u), 0x4000u);
	ASSERT_EQ_U8("demo pterry timer lo", GetDemoPterryCountdownLo(), 0xB0u);
	ASSERT_EQ_U8("demo pterry timer hi", GetDemoPterryCountdownHi(), 0x01u);

	ResetBareGameplayState();
	W8(DemoMode, 1u);
	UpdatePterryRespawnTimer();
	ASSERT_EQ_U8("demo pterry countdown lo", R8(PterryCountdownLo), GetDemoPterryCountdownLo());
	ASSERT_EQ_U8("demo pterry countdown hi", R8(PterryCountdownHi), GetDemoPterryCountdownHi());

	ResetBareGameplayState();
	W8(Level, 0x06u);
	W8(Difficulty, Difficulty_Advanced);
	W8(IncrementingRandSeed, 0x42u);
	Cpu_SetCarry(1u);
	CalculateLevelDifficultyRandomTimer();
	random_lo = R8(Temp5E);
	random_hi = R8(Temp5F);
	carry_in = Cpu_GetCarry();
	expected_shifted_lo = (u8)((random_lo << 1u) | (u8)(carry_in != 0u));
	expected_shifted_hi = (u8)((random_hi << 1u) | (u8)((random_lo & 0x80u) != 0u));
	expected_timer = BuildPterryRespawnTimerFromRandom(random_lo, random_hi, carry_in);

	ResetBareGameplayState();
	W8(Level, 0x06u);
	W8(Difficulty, Difficulty_Advanced);
	W8(IncrementingRandSeed, 0x42u);
	Cpu_SetCarry(1u);
	UpdatePterryRespawnTimer();
	ASSERT_EQ_U8("pterry update shifted temp lo", R8(Temp5E), expected_shifted_lo);
	ASSERT_EQ_U8("pterry update shifted temp hi", R8(Temp5F), expected_shifted_hi);
	ASSERT_EQ_U8("pterry update countdown lo", R8(PterryCountdownLo), (u8)expected_timer);
	ASSERT_EQ_U8("pterry update countdown hi", R8(PterryCountdownHi), (u8)(expected_timer >> 8u));
	ASSERT_EQ_U8("pterry update final carry", Cpu_GetCarry(), GetPterryRespawnTimerFinalCarry(random_lo, random_hi, carry_in));
}

static void TestPterrySpawnCountdownSemanticHelpers(void)
{
	ASSERT_EQ_U8("pterry spawn y mask", GetPterrySpawnYIndex(0x07u), 0x03u);
	ASSERT_EQ_U8("pterry spawn x mask", GetPterrySpawnXDirVelIndex(0x06u), 0x00u);
	ASSERT_EQ_U8("pterry spawn y low", GetPterrySpawnYCoord(0u), 0x94u);
	ASSERT_EQ_U8("pterry spawn y mid wraps", GetPterrySpawnYCoord(5u), 0x52u);
	ASSERT_EQ_U8("pterry spawn x left", GetPterrySpawnXCoord(0u), 0x15u);
	ASSERT_EQ_U8("pterry spawn x right", GetPterrySpawnXCoord(1u), 0xBAu);
	ASSERT_EQ_U8("pterry spawn dir right", GetPterrySpawnDirection(0u), Direction_Right);
	ASSERT_EQ_U8("pterry spawn dir left", GetPterrySpawnDirection(1u), Direction_Left);
	ASSERT_EQ_U8("pterry spawn vel right", GetPterrySpawnXVelocity(0u), 0x05u);
	ASSERT_EQ_U8("pterry spawn vel left", GetPterrySpawnXVelocity(1u), 0xFBu);
	ASSERT_EQ_U8("pterry spawn min x", GetPterryMinimumSpawnDistanceX(), 0x30u);
	ASSERT_EQ_U8("pterry spawn min y", GetPterryMinimumSpawnDistanceY(), 0x20u);

	ASSERT_EQ_U8("pterry x metric equal", GetPterrySpawnXProximityMetric(0x52u, 0x52u), 0x00u);
	ASSERT_EQ_U8("pterry x metric positive original", GetPterrySpawnXProximityMetric(0x62u, 0x52u), 0xF0u);
	ASSERT_EQ_U8("pterry x metric negative original", GetPterrySpawnXProximityMetric(0x42u, 0x52u), 0xF0u);
	ASSERT_EQ_U8("pterry y metric equal original", GetPterrySpawnYProximityMetric(0x52u, 0x52u), 0xFFu);
	ASSERT_TRUE("pterry original y metric keeps equal spawn accepted",
		!PterrySpawnTooCloseToPlayer(0x52u, 0x52u, 0x52u, 0x52u));

	ASSERT_TRUE("born1 blocks pterry spawn", PterryStateBlocksCountdownSpawn(State_Born1));
	ASSERT_TRUE("born2 blocks pterry spawn", PterryStateBlocksCountdownSpawn(State_Born2));
	ASSERT_TRUE("invincible blocks pterry spawn", PterryStateBlocksCountdownSpawn(State_Invincible));
	ASSERT_TRUE("normal does not block pterry spawn", !PterryStateBlocksCountdownSpawn(State_Normal));
	ASSERT_TRUE("beginner disables pterry countdown", PterryCountdownDisabledForDifficulty(Difficulty_Beginner));
	ASSERT_TRUE("intermediate allows pterry countdown", !PterryCountdownDisabledForDifficulty(Difficulty_Intermediate));
	ASSERT_TRUE("three pterrys maxed", PterryAliveCountAtMax(3u));
	ASSERT_TRUE("two pterrys not maxed", !PterryAliveCountAtMax(2u));
	ASSERT_EQ_U8("pterry countdown lo step", StepPterryCountdownLo(0x00u), 0xFFu);
	ASSERT_TRUE("pterry countdown lo borrowed", PterryCountdownLoBorrowed(0xFFu));
	ASSERT_TRUE("pterry countdown lo not borrowed", !PterryCountdownLoBorrowed(0xFEu));
	ASSERT_EQ_U8("pterry countdown hi step", StepPterryCountdownHiOnBorrow(0x00u), 0xFFu);
	ASSERT_TRUE("pterry countdown hi expired", PterryCountdownExpired(0x80u));
	ASSERT_TRUE("pterry countdown hi active", !PterryCountdownExpired(0x7Fu));
	ASSERT_EQ_U8("first pterry slot", GetFirstPterryObjectSlot(), 0x0Au);
	ASSERT_EQ_U8("last pterry slot", GetLastPterryObjectSlot(), 0x0Cu);
	ASSERT_EQ_U8("pterry block scan start", GetPterrySpawnBlockScanStartSlot(), 0x09u);
	ASSERT_EQ_U8("pterry block scan end", GetPterrySpawnBlockScanEndSlot(), 0x02u);
	ASSERT_EQ_U8("pterry countdown blocked delay", GetPterryCountdownDelayWhenSpawnBlocked(0xFFu), 0x00u);

	ResetBareGameplayState();
	W8(Difficulty, Difficulty_Beginner);
	W8(PterryCountdownLo, 0x10u);
	RunPterryCountdown();
	ASSERT_EQ_U8("beginner countdown lo unchanged", R8(PterryCountdownLo), 0x10u);

	ResetBareGameplayState();
	W8(Difficulty, Difficulty_Advanced);
	W8(PterryAliveCount, 3u);
	W8(PterryCountdownLo, 0x10u);
	RunPterryCountdown();
	ASSERT_EQ_U8("max-alive countdown lo unchanged", R8(PterryCountdownLo), 0x10u);

	ResetBareGameplayState();
	W8(Difficulty, Difficulty_Advanced);
	W8(PterryCountdownLo, 0x00u);
	W8(PterryCountdownHi, 0x00u);
	W8(GameObjectState + GetPterrySpawnBlockScanStartSlot(), State_Born1);
	RunPterryCountdown();
	ASSERT_EQ_U8("blocked pterry spawn bumps lo", R8(PterryCountdownLo), 0x00u);
	ASSERT_EQ_U8("blocked pterry spawn leaves hi expired", R8(PterryCountdownHi), 0xFFu);

	ResetBareGameplayState();
	W8(Difficulty, Difficulty_Advanced);
	W8(PterryCountdownLo, 0x00u);
	W8(PterryCountdownHi, 0x00u);
	W8(GameObjectState + GetFirstPterryObjectSlot(), State_Dead);
	RunPterryCountdown();
	ASSERT_EQ_U8("expired countdown spawns pterry", R8(GameObjectState + GetFirstPterryObjectSlot()), PterryState_Normal);
	ASSERT_EQ_U8("expired countdown increments alive count", R8(PterryAliveCount), 1u);
}

static void TestSpawnSafetyScanOrderAndRejects(void)
{
	ResetBareGameplayState();
	SpawnPointSafetyCheck(0u);
	ASSERT_EQ_U8("player spawn starts at platform 0", R8(Temp60), 0u);
	SpawnPointSafetyCheck(2u);
	ASSERT_EQ_U8("enemy spawn starts at platform 3", R8(Temp60), 3u);

	ResetBareGameplayState();
	W8(SpawnPlatformDissolved0, 0u);
	SpawnPointSafetyCheck(0u);
	ASSERT_EQ_U8("player skips dissolved platform 0", R8(Temp60), 1u);
	ASSERT_EQ_U8("dissolved platform unsafe counter", R8(TempSpawnUnsafeCounter), 1u);

	ResetBareGameplayState();
	W8(GameObjectState + 9u, State_Normal);
	W8(GameObjectXCoordHi + 9u, PlayerRespawnX[0]);
	W8(GameObjectYCoordHi + 9u, PlayerRespawnY[0]);
	SpawnPointSafetyCheck(0u);
	ASSERT_EQ_U8("player skips occupied spawn 0", R8(Temp60), 1u);

	ResetBareGameplayState();
	W8(GameObjectState + 9u, State_Invincible);
	W8(GameObjectSpawnPlatformIndex + 9u, 0u);
	W8(GameObjectXCoordHi + 9u, 0xC0u);
	W8(GameObjectYCoordHi + 9u, 0x10u);
	SpawnPointSafetyCheck(0u);
	ASSERT_EQ_U8("player skips same-platform invincible spawn", R8(Temp60), 1u);
	ASSERT_EQ_U8("same-platform invincible counter", R8(TempSpawnUnsafeCounter), 1u);
}


static void TestBirdSpawnLifecycleSemanticHelpers(void)
{
	ASSERT_TRUE("player object 0 is player bird", ObjectIndexIsPlayerBirdSlot(0u));
	ASSERT_TRUE("player object 1 is player bird", ObjectIndexIsPlayerBirdSlot(1u));
	ASSERT_TRUE("enemy object 2 is enemy bird", ObjectIndexIsEnemyBirdSlot(2u));
	ASSERT_TRUE("enemy object 9 is enemy bird", ObjectIndexIsEnemyBirdSlot(9u));
	ASSERT_TRUE("object 1 is not enemy bird", !ObjectIndexIsEnemyBirdSlot(1u));

	ASSERT_TRUE("spawn fire active-low pressed", SpawnControlFirePressed(0x00u));
	ASSERT_TRUE("spawn fire released", !SpawnControlFirePressed(0x80u));
	ASSERT_EQ_U8("p0 spawn joy not shifted", NormalizeSpawnJoyForPlayer(0u, 0x7Fu), 0x7Fu);
	ASSERT_EQ_U8("p1 spawn joy shifted", NormalizeSpawnJoyForPlayer(1u, 0xF7u), 0x70u);
	ASSERT_TRUE("spawn joy right pressed", SpawnControlJoyDirectionPressed(0x7Fu));
	ASSERT_TRUE("spawn joy left pressed", SpawnControlJoyDirectionPressed(0xBFu));
	ASSERT_TRUE("spawn joy down pressed", SpawnControlJoyDirectionPressed(0xDFu));
	ASSERT_TRUE("spawn joy up pressed", SpawnControlJoyDirectionPressed(0xEFu));
	ASSERT_TRUE("spawn joy neutral", !SpawnControlJoyDirectionPressed(0xFFu));
	ASSERT_TRUE("spawn control fire exits", SpawnControlForcesAirSteeringExit(0x00u, 0xFFu));
	ASSERT_TRUE("spawn control joy exits", SpawnControlForcesAirSteeringExit(0x80u, 0x7Fu));
	ASSERT_TRUE("spawn control neutral waits", !SpawnControlForcesAirSteeringExit(0x80u, 0xFFu));

	ASSERT_TRUE("enemy spawn blocked by enemy flag", EnemyBirdSpawnBlocked(1u, 0u, 0u, 0u));
	ASSERT_TRUE("enemy spawn blocked by pterry 1", EnemyBirdSpawnBlocked(0u, 1u, 0u, 0u));
	ASSERT_TRUE("enemy spawn blocked by pterry 3", EnemyBirdSpawnBlocked(0u, 0u, 0u, 1u));
	ASSERT_TRUE("enemy spawn unblocked", !EnemyBirdSpawnBlocked(0u, 0u, 0u, 0u));
	ASSERT_TRUE("negative lives block spawn", PlayerLivesBlockSpawn(0xFFu));
	ASSERT_TRUE("zero lives still non-negative", !PlayerLivesBlockSpawn(0x00u));
	ASSERT_TRUE("positive lives allow spawn", !PlayerLivesBlockSpawn(0x04u));
	ASSERT_TRUE("failed platform search", SpawnPlatformSearchFailed(0x80u));
	ASSERT_TRUE("valid platform search", !SpawnPlatformSearchFailed(0x03u));

	ASSERT_EQ_U8("spawn platform x masks high bits", GetSpawnPlatformX(0x84u), PlayerRespawnX[0]);
	ASSERT_EQ_U8("spawn platform y masks high bits", GetSpawnPlatformY(0x85u), PlayerRespawnY[1]);
	ASSERT_EQ_U8("spawn selected state", GetBirdSpawnSelectedState(), State_Invincible);
	ASSERT_EQ_U8("spawn hunter index", GetBirdSpawnInitialHunterIndex(), 0u);
	ASSERT_EQ_U8("spawn velocity", GetBirdSpawnInitialVelocity(), 0u);
	ASSERT_EQ_U8("spawn invulnerable value", GetBirdSpawnInitialInvulnerableValue(), 0u);
	ASSERT_EQ_U8("player born sfx", GetBirdSpawnSfx(0u), SFX_PlayerBorn);
	ASSERT_EQ_U8("enemy born sfx", GetBirdSpawnSfx(2u), SFX_EnemyBirdBorn);

	ResetBareGameplayState();
	W8(GameObjectState + 2u, State_Born2);
	W8(EnemyIsSpawning, 1u);
	RunAllBirdsProcessing(2u);
	ASSERT_EQ_U8("enemy born2 waits while another enemy spawning", R8(GameObjectState + 2u), State_Born2);

	ResetBareGameplayState();
	W8(GameObjectState + 0u, State_Born2);
	W8(P0Lives, 0xFFu);
	RunAllBirdsProcessing(0u);
	ASSERT_EQ_U8("dead player life count blocks spawn", R8(GameObjectState + 0u), State_Born2);

	ResetBareGameplayState();
	W8(GameObjectState + 2u, State_Born2);
	RunAllBirdsProcessing(2u);
	ASSERT_EQ_U8("enemy born2 marks enemy spawning", R8(EnemyIsSpawning), 1u);
	ASSERT_EQ_U8("enemy born2 selected state", R8(GameObjectState + 2u), State_Invincible);
	ASSERT_EQ_U8("enemy born2 spawn platform", R8(GameObjectSpawnPlatformIndex + 2u), 3u);
	ASSERT_EQ_U8("enemy born2 spawn x", R8(GameObjectXCoordHi + 2u), PlayerRespawnX[3]);
	ASSERT_EQ_U8("enemy born2 spawn y", R8(GameObjectYCoordHi + 2u), PlayerRespawnY[3]);
	ASSERT_EQ_U8("enemy born2 hunter index", R8(GameObjectHunterIndex + 2u), 0u);
	ASSERT_EQ_U8("enemy born2 x velocity", R8(GameObjectXVelocity + 2u), 0u);
	ASSERT_EQ_U8("enemy born2 invulnerable", R8(BirdInvulnerable + 2u), 0u);
	ASSERT_EQ_U8("enemy born2 schedules born sfx", R8(SFXChannel1Index), Platform_EncodeNewSfxChannelIndex(SFX_EnemyBirdBorn));
}

static void TestSpawnSafetySemanticHelpers(void)
{
	ResetBareGameplayState();
	ASSERT_EQ_U8("p0 spawn search starts low", GetSpawnSearchStartPlatform(0u), 0u);
	ASSERT_EQ_U8("p1 spawn search starts low", GetSpawnSearchStartPlatform(1u), 0u);
	ASSERT_EQ_U8("enemy spawn search starts high", GetSpawnSearchStartPlatform(2u), 3u);
	ASSERT_EQ_U8("last enemy spawn search starts high", GetSpawnSearchStartPlatform(9u), 3u);
	ASSERT_EQ_U8("player spawn search advances upward", GetNextSpawnSearchPlatform(0u, 1u), 2u);
	ASSERT_EQ_U8("player spawn search stops after platform 3", GetNextSpawnSearchPlatform(0u, 3u), 0xFFu);
	ASSERT_EQ_U8("enemy spawn search advances downward", GetNextSpawnSearchPlatform(2u, 3u), 2u);
	ASSERT_EQ_U8("enemy spawn search stops before platform 0", GetNextSpawnSearchPlatform(2u, 0u), 0xFFu);

	ASSERT_TRUE("dead objects ignored for spawn", SpawnObjectStateIsIgnored(State_Dead));
	ASSERT_TRUE("hit objects ignored for spawn", SpawnObjectStateIsIgnored(State_Hit));
	ASSERT_TRUE("born1 objects ignored for spawn", SpawnObjectStateIsIgnored(State_Born1));
	ASSERT_TRUE("born2 objects ignored for spawn", SpawnObjectStateIsIgnored(State_Born2));
	ASSERT_TRUE("normal objects checked for spawn", !SpawnObjectStateIsIgnored(State_Normal));

	ASSERT_TRUE("spawn platform 0 available", IsSpawnPlatformAvailable(0u));
	W8(SpawnPlatformDissolved0, 0u);
	ASSERT_TRUE("spawn platform 0 unavailable when dissolved", !IsSpawnPlatformAvailable(0u));
	ASSERT_TRUE("out of range spawn platform unavailable", !IsSpawnPlatformAvailable(4u));

	ResetBareGameplayState();
	W8(GameObjectState + 9u, State_Dead);
	W8(GameObjectXCoordHi + 9u, PlayerRespawnX[0]);
	W8(GameObjectYCoordHi + 9u, PlayerRespawnY[0]);
	ASSERT_TRUE("dead object does not block spawn", !ObjectBlocksSpawnPlatform(9u, 0u));

	W8(GameObjectState + 9u, State_Normal);
	ASSERT_TRUE("normal object near spawn blocks", ObjectBlocksSpawnPlatform(9u, 0u));
	W8(GameObjectYCoordHi + 9u, (u8)(PlayerRespawnY[0] + 0x1Eu));
	ASSERT_TRUE("normal object at y threshold no longer blocks", !ObjectBlocksSpawnPlatform(9u, 0u));
	W8(GameObjectYCoordHi + 9u, PlayerRespawnY[0]);
	W8(GameObjectXCoordHi + 9u, (u8)(PlayerRespawnX[0] + 0x28u));
	ASSERT_TRUE("normal object at x threshold no longer blocks", !ObjectBlocksSpawnPlatform(9u, 0u));

	W8(GameObjectState + 9u, State_Invincible);
	W8(GameObjectSpawnPlatformIndex + 9u, 0u);
	W8(GameObjectXCoordHi + 9u, 0xC0u);
	W8(GameObjectYCoordHi + 9u, 0x10u);
	ASSERT_TRUE("same-platform invincible object blocks spawn", ObjectBlocksSpawnPlatform(9u, 0u));
	ASSERT_TRUE("different-platform invincible object does not block when far", !ObjectBlocksSpawnPlatform(9u, 1u));
	ASSERT_TRUE("out of range object cannot block spawn", !ObjectBlocksSpawnPlatform(10u, 0u));
}

static void TestEggLifecycleSemanticHelpers(void)
{
	ASSERT_TRUE("egg slip level 3", EggSlipCheckAppliesForLevel(0x03u));
	ASSERT_TRUE("egg slip not level 2", !EggSlipCheckAppliesForLevel(0x02u));
	ASSERT_TRUE("beginner eggs do not hatch", !EggHatchDifficultyAllowsHatching(Difficulty_Beginner));
	ASSERT_TRUE("intermediate eggs hatch", EggHatchDifficultyAllowsHatching(Difficulty_Intermediate));
	ASSERT_TRUE("capacity allows below max", EggHatchEnemyCapacityAllowsHatching(2u, 3u));
	ASSERT_TRUE("capacity blocks at max", !EggHatchEnemyCapacityAllowsHatching(3u, 3u));
	ASSERT_TRUE("capacity blocks above max", !EggHatchEnemyCapacityAllowsHatching(4u, 3u));

	ASSERT_EQ_U8("egg retry lo", GetEggHatchRetryCountdownLo(), 0x0Au);
	ASSERT_EQ_U8("egg retry hi", GetEggHatchRetryCountdownHi(), 0x00u);
	ASSERT_EQ_U8("egg hatch start lo", GetEggHatchStartCountdownLo(), 0x05u);
	ASSERT_EQ_U8("egg hatch start hi", GetEggHatchStartCountdownHi(), 0x0Au);
	ASSERT_EQ_U8("hatching step lo", GetEggHatchingStepCountdownLo(), 0x0Au);
	ASSERT_EQ_U8("rider-on-shell countdown", GetRiderOnShellCountdownLo(), 0x0Fu);
	ASSERT_TRUE("wiggle sfx on low bits", ShouldScheduleEggWiggleSfx(0x07u));
	ASSERT_TRUE("wiggle sfx skipped on zero", !ShouldScheduleEggWiggleSfx(0x00u));
	ASSERT_TRUE("wiggle sfx skipped on multiple of eight", !ShouldScheduleEggWiggleSfx(0x08u));

	ResetBareGameplayState();
	for(u8 i = MinEnemyBirdObjectIndex; i != MaxEnemyBirdSlots; i++){
		W8(GameObjectState + i, State_Normal);
	}
	W8(GameObjectState + 4u, State_Dead);
	ASSERT_EQ_U8("first dead hunter slot", FindDeadEnemyBirdSlot(), 4u);
	W8(GameObjectState + 4u, State_Normal);
	ASSERT_EQ_U8("no dead hunter slot returns sentinel", FindDeadEnemyBirdSlot(), MaxEnemyBirdSlots);

	ResetBareGameplayState();
	W8(GameObjectYCoordHi + 0x0Du, PlatformTopCoordinate[0]);
	W8(GameObjectXCoordHi + 0x0Du, (u8)(PlatformLeftsideCoordinate[0] + 1u));
	ASSERT_EQ_U8("hunter direction on rider platform", DetermineInitialHunterBirdDirection(0x0Du), Direction_Right);
	W8(GameObjectXCoordHi + 0x0Du, PlatformRightsideCoordinate[0]);
	ASSERT_EQ_U8("hunter direction at right edge", DetermineInitialHunterBirdDirection(0x0Du), Direction_Left);
	W8(GameObjectYCoordHi + 0x0Du, 0xEEu);
	ASSERT_EQ_U8("hunter direction off platform", DetermineInitialHunterBirdDirection(0x0Du), Direction_Left);

	ASSERT_EQ_U8("hunter right x velocity", GetHunterBirdXVelocityForDirection(Direction_Right), HunterBirdXVel_Right);
	ASSERT_EQ_U8("hunter left x velocity", GetHunterBirdXVelocityForDirection(Direction_Left), HunterBirdXVel_Left);
	ASSERT_EQ_U8("hunter right spawn x", GetHunterBirdSpawnXForDirection(Direction_Right), HunterBirdX_OffscreenLeft);
	ASSERT_EQ_U8("hunter left spawn x", GetHunterBirdSpawnXForDirection(Direction_Left), HunterBirdX_OffscreenRight);
	ASSERT_EQ_U8("hunter spawn y", GetHunterBirdSpawnY(0x50u), (u8)(0x50u - HunterBirdYOffsetAboveRider));
}

static void TestEggLifecycleAndHunterSpawn(void)
{
	u8 egg = 0x0Du;

	ResetBareGameplayState();
	W8(MaxEnemyBirdCount, 0x08u);
	W8(GameObjectState + egg, EggState_Egg);
	W8(GameObjectInAir + egg, 0u);
	W8(GameObjectCountdownLo + egg, 1u);
	W8(GameObjectCountdownHi + egg, 0u);
	RunEggObjectProcessing(egg);
	ASSERT_EQ_U8("egg countdown enters hatching", R8(GameObjectState + egg), EggState_Hatching);
	ASSERT_EQ_U8("egg hatch increments enemy count", R8(EnemyBirdCount), 1u);
	ASSERT_EQ_U8("egg hatch lo timer", R8(GameObjectCountdownLo + egg), 0x05u);
	ASSERT_EQ_U8("egg hatch hi timer", R8(GameObjectCountdownHi + egg), 0x0Au);

	W8(GameObjectState + egg, EggState_Hatching);
	W8(GameObjectCountdownLo + egg, 1u);
	W8(GameObjectCountdownHi + egg, 1u);
	RunEggObjectProcessing(egg);
	ASSERT_EQ_U8("hatching egg becomes rider-on-shell", R8(GameObjectState + egg), EggState_RiderOnShell);
	ASSERT_EQ_U8("rider-on-shell timer", R8(GameObjectCountdownLo + egg), 0x0Fu);

	W8(GameObjectState + 2u, State_Dead);
	W8(GameObjectState + egg, EggState_RiderOnShell);
	W8(GameObjectCountdownLo + egg, 1u);
	W8(ObjectBirdLevelAndType + egg, 1u);
	W8(GameObjectXCoordHi + egg, (u8)(PlatformLeftsideCoordinate[0] + 1u));
	W8(GameObjectYCoordHi + egg, PlatformTopCoordinate[0]);
	RunEggObjectProcessing(egg);
	ASSERT_EQ_U8("rider shell becomes standing rider", R8(GameObjectState + egg), EggState_StandingRider);
	ASSERT_EQ_U8("rider hunter link", R8(GameObjectHunterIndex + egg), 2u);
	ASSERT_EQ_U8("hunter prey link", R8(GameObjectPreyIndex + 2u), egg);
	ASSERT_EQ_U8("hunter state", R8(GameObjectState + 2u), State_BirdSeekingRider);
	ASSERT_EQ_U8("hunter type inherits rider", R8(ObjectBirdLevelAndType + 2u), 1u);
	ASSERT_EQ_U8("hunter direction from platform", R8(GameObjectDirection + 2u), Direction_Right);
	ASSERT_EQ_U8("hunter spawns left", R8(GameObjectXCoordHi + 2u), HunterBirdX_OffscreenLeft);
	ASSERT_EQ_U8("hunter y above rider", R8(GameObjectYCoordHi + 2u), (u8)(PlatformTopCoordinate[0] - HunterBirdYOffsetAboveRider));
}


static void TestJoustCollisionSemanticHelpers(void)
{
	ASSERT_TRUE("object 0 is player", ObjectIndexIsPlayer(0u));
	ASSERT_TRUE("object 1 is player", ObjectIndexIsPlayer(1u));
	ASSERT_TRUE("object 2 is enemy", !ObjectIndexIsPlayer(2u));
	ASSERT_TRUE("same joust height", ObjectsAtSameJoustHeight(0x50u, 0x50u));
	ASSERT_TRUE("different joust height", !ObjectsAtSameJoustHeight(0x50u, 0x51u));
	ASSERT_EQ_U8("higher lower-y object x", GetHigherJoustObject(4u, 5u, 0x40u, 0x50u), 4u);
	ASSERT_EQ_U8("higher lower-y object y", GetHigherJoustObject(4u, 5u, 0x60u, 0x50u), 5u);
	ASSERT_EQ_U8("higher equal-y follows original y winner", GetHigherJoustObject(4u, 5u, 0x50u, 0x50u), 5u);
	ASSERT_EQ_U8("lower lower-y object y", GetLowerJoustObject(4u, 5u, 0x40u, 0x50u), 5u);
	ASSERT_EQ_U8("lower lower-y object x", GetLowerJoustObject(4u, 5u, 0x60u, 0x50u), 4u);
	ASSERT_EQ_U8("lower equal-y follows original x loser", GetLowerJoustObject(4u, 5u, 0x50u, 0x50u), 4u);
	ASSERT_EQ_U8("standard pvp score hi", GetPlayerVsPlayerJoustScoreHi(0u), 0x02u);
	ASSERT_EQ_U8("gladiator pvp score hi", GetPlayerVsPlayerJoustScoreHi(1u), 0x03u);
	ASSERT_EQ_U8("pvp score lo", GetPlayerVsPlayerJoustScoreLo(), 0x00u);
	ASSERT_EQ_U8("gladiator popup value", GetGladiatorScorePopupValue(), 0x05u);

	ASSERT_EQ_U8("pterry band base", GetPterryJoustBandBaseY(0x52u), 0x50u);
	ASSERT_TRUE("pterry band base hit", PlayerYWithinPterryJoustBand(0x50u, 0x52u));
	ASSERT_TRUE("pterry band middle hit", PlayerYWithinPterryJoustBand(0x51u, 0x52u));
	ASSERT_TRUE("pterry band top hit", PlayerYWithinPterryJoustBand(0x52u, 0x52u));
	ASSERT_TRUE("pterry band miss below", !PlayerYWithinPterryJoustBand(0x4Fu, 0x52u));
	ASSERT_TRUE("pterry band miss above", !PlayerYWithinPterryJoustBand(0x53u, 0x52u));
	ASSERT_EQ_U8("pterry band base wraps", GetPterryJoustBandBaseY(0x01u), 0xFFu);
	ASSERT_TRUE("pterry wrapped band hit", PlayerYWithinPterryJoustBand(0x00u, 0x01u));
	ASSERT_TRUE("different direction beats pterry", PlayerDirectionBeatsPterry(Direction_Right, Direction_Left));
	ASSERT_TRUE("same direction loses to pterry", !PlayerDirectionBeatsPterry(Direction_Right, Direction_Right));
	ASSERT_TRUE("player wins pterry joust", PlayerWinsPterryJoust(0x51u, 0x52u, Direction_Right, Direction_Left));
	ASSERT_TRUE("player misses pterry joust y", !PlayerWinsPterryJoust(0x4Fu, 0x52u, Direction_Right, Direction_Left));
	ASSERT_TRUE("player loses pterry joust direction", !PlayerWinsPterryJoust(0x51u, 0x52u, Direction_Right, Direction_Right));

	ResetBareGameplayState();
	W8(GameObjectState + 0u, State_Normal);
	W8(GameObjectAlive + 0u, 1u);
	W8(GameObjectDirection + 0u, Direction_Right);
	W8(GameObjectXCoordHi + 0u, 0x50u);
	W8(GameObjectYCoordHi + 0u, 0x4Fu);
	W8(GameObjectState + 0x0Au, PterryState_Normal);
	W8(GameObjectDirection + 0x0Au, Direction_Left);
	W8(GameObjectXCoordHi + 0x0Au, 0x50u);
	W8(GameObjectYCoordHi + 0x0Au, 0x52u);
	HandlePlayerVsPterry(0u);
	ASSERT_EQ_U8("pterry y miss kills player", R8(GameObjectState + 0u), State_Hit);

	ResetBareGameplayState();
	W8(GameObjectState + 0u, State_Normal);
	W8(GameObjectAlive + 0u, 1u);
	W8(GameObjectDirection + 0u, Direction_Right);
	W8(GameObjectXCoordHi + 0u, 0x50u);
	W8(GameObjectYCoordHi + 0u, 0x51u);
	W8(GameObjectState + 0x0Au, PterryState_Normal);
	W8(GameObjectDirection + 0x0Au, Direction_Right);
	W8(GameObjectXCoordHi + 0x0Au, 0x50u);
	W8(GameObjectYCoordHi + 0x0Au, 0x52u);
	HandlePlayerVsPterry(0u);
	ASSERT_EQ_U8("pterry same direction kills player", R8(GameObjectState + 0u), State_Hit);
}


static void TestObjectCollisionAndBirdBounceSemanticHelpers(void)
{
	ASSERT_EQ_U8("player0 collision x offset", GetObjectCollisionOffsetX(0u), 0x04u);
	ASSERT_EQ_U8("player1 collision y offset", GetObjectCollisionOffsetY(1u), 0x06u);
	ASSERT_EQ_U8("pterry collision width", GetObjectCollisionWidth(0x0Au), 0x0Cu);
	ASSERT_EQ_U8("egg collision height", GetObjectCollisionHeight(0x0Du), 0x07u);
	ASSERT_EQ_U8("player1 collision height special", GetObjectCollisionHeightForTarget(PLAYER1_OBJECT_INDEX), PLAYER1_COLLISION_HEIGHT_SPECIAL);
	ASSERT_EQ_U8("object collision effective x wraps", GetObjectEffectiveCollisionX(0u, 0xFEu), 0x02u);
	ASSERT_EQ_U8("object collision effective y", GetObjectEffectiveCollisionY(1u, 0x10u), 0x16u);
	ASSERT_TRUE("collision dx just inside", ObjectCollisionDeltaXHits(0x06u, 0u));
	ASSERT_TRUE("collision dx at threshold misses", !ObjectCollisionDeltaXHits(0x07u, 0u));
	ASSERT_TRUE("collision dy just inside", ObjectCollisionDeltaYHits(0x08u, 0u));
	ASSERT_TRUE("collision dy at threshold misses", !ObjectCollisionDeltaYHits(0x09u, 0u));
	ASSERT_TRUE("vertical bounce threshold false", !BirdBounceIsVertical(6u));
	ASSERT_TRUE("vertical bounce threshold true", BirdBounceIsVertical(7u));
	ASSERT_TRUE("airborne side overlap too small", !BirdSideBounceAirborneYOverlapTriggersVertical(1u, 2u));
	ASSERT_TRUE("grounded side overlap ignored", !BirdSideBounceAirborneYOverlapTriggersVertical(0u, 7u));
	ASSERT_TRUE("airborne side overlap triggers", BirdSideBounceAirborneYOverlapTriggersVertical(1u, 3u));
	ASSERT_EQ_U8("zero horizontal bounce velocity", AdjustBirdHorizontalBounceVelocity(0u), 0u);
	ASSERT_EQ_U8("positive horizontal bounce velocity reverses", AdjustBirdHorizontalBounceVelocity(0x05u), 0xFCu);
	ASSERT_EQ_U8("negative horizontal bounce velocity reverses", AdjustBirdHorizontalBounceVelocity(0xFBu), 0x04u);

	ResetBareGameplayState();
	W8(GameObjectXCoordHi + 0u, 0x50u);
	W8(GameObjectYCoordHi + 0u, 0x50u);
	W8(GameObjectXCoordHi + 2u, 0x56u);
	W8(GameObjectYCoordHi + 2u, 0x58u);
	ASSERT_EQ_U8("collision helper dx", GetObjectCollisionDeltaX(0u, 2u), 6u);
	ASSERT_EQ_U8("collision helper dy", GetObjectCollisionDeltaY(0u, 2u), 8u);
	ASSERT_TRUE("object collision detected", GameObjCollisionDetection(0u, 2u));
	ASSERT_EQ_U8("collision temp dx", R8(Temp66), 6u);
	ASSERT_EQ_U8("collision temp dy", R8(TempCollisionOverlap), 8u);

	W8(GameObjectXCoordHi + 2u, 0x57u);
	W8(TempCollisionOverlap, 0xAAu);
	ASSERT_TRUE("object collision x threshold misses", !GameObjCollisionDetection(0u, 2u));
	ASSERT_EQ_U8("x miss preserves previous dy temp", R8(TempCollisionOverlap), 0xAAu);
}

static void TestPlayerDeathSemanticHelpers(void)
{
	ASSERT_EQ_U8("death score hi", GetPlayerDeathScoreHi(), 0x00u);
	ASSERT_EQ_U8("death score lo", GetPlayerDeathScoreLo(), 0x05u);
	ASSERT_TRUE("pterry countdown forced from zero", ShouldForcePterryCountdownAfterPlayerDeath(0u));
	ASSERT_TRUE("pterry countdown nonzero preserved", !ShouldForcePterryCountdownAfterPlayerDeath(1u));
	ASSERT_EQ_U8("dead player respawn state", GetPlayerDeathNextState(State_Dead), State_Born1);
	ASSERT_EQ_U8("living player hit state", GetPlayerDeathNextState(State_Normal), State_Hit);
	ASSERT_EQ_U8("death respawn countdown", GetPlayerDeathRespawnCountdown(), 0x1Eu);
	ASSERT_EQ_U8("dead branch explosion y", GetPlayerDeathExplosionY(State_Dead, 0x40u), 0x38u);
	ASSERT_EQ_U8("hit branch explosion y", GetPlayerDeathExplosionY(State_Normal, 0x40u), 0x40u);
	ASSERT_EQ_U8("player 0 death ES slot", GetPlayerDeathExplosionSchedulerSlot(0u), 5u);
	ASSERT_EQ_U8("player 1 death ES slot", GetPlayerDeathExplosionSchedulerSlot(1u), 6u);
	ASSERT_EQ_U8("death ES routine", GetPlayerDeathExplosionRoutineIndex(), 0x16u);
	ASSERT_EQ_U8("death timer reset type clamp", GetPlayerHitTimerResetValue(7u), AITimerCloseDefensive_ByType[3u]);
	ASSERT_TRUE("defeated pterry should leave", PterryShouldLeaveAfterPlayerDeath(PterryState_Normal, 1u));
	ASSERT_TRUE("dead pterry not leave", !PterryShouldLeaveAfterPlayerDeath(State_Dead, 1u));
	ASSERT_TRUE("defeated visual pterry not leave", !PterryShouldLeaveAfterPlayerDeath(PterryState_DefeatedVisual, 1u));
	ASSERT_TRUE("non-defeated pterry not leave", !PterryShouldLeaveAfterPlayerDeath(PterryState_Normal, 0u));
	ASSERT_EQ_U8("left pterry leave velocity", GetPterryLeavingVelocityForDirection(Direction_Left), 0xFBu);
	ASSERT_EQ_U8("right pterry leave velocity", GetPterryLeavingVelocityForDirection(Direction_Right), 0x05u);

	ResetBareGameplayState();
	W8(GameObjectState + 0u, State_Normal);
	W8(GameObjectAlive + 0u, 1u);
	W8(ObjectBirdLevelAndType + 0u, 2u);
	W8(GameObjectXCoordHi + 0u, 0x44u);
	W8(GameObjectYCoordHi + 0u, 0x55u);
	W8(GameObjectSkidDirection + 0u, 0u);
	W8(PterryCountdownHi, 0u);
	W8(GameObjectState + 0x0Au, PterryState_Normal);
	W8(PterryDefeatedFlag + 0x0Au, 1u);
	W8(GameObjectDirection + 0x0Au, Direction_Left);
	W8(GameObjectState + 0x0Bu, PterryState_DefeatedVisual);
	W8(PterryDefeatedFlag + 0x0Bu, 1u);
	W8(GameObjectState + 0x0Cu, State_Dead);
	W8(PterryDefeatedFlag + 0x0Cu, 1u);
	StartPlayerDeath(0u);
	ASSERT_EQ_U8("death forced pterry countdown", R8(PterryCountdownHi), 1u);
	ASSERT_EQ_U8("death score temp hi", R8(Temp61ScoreAdd), GetPlayerDeathScoreHi());
	ASSERT_EQ_U8("death score temp lo", R8(Temp62ScoreAdd), GetPlayerDeathScoreLo());
	ASSERT_EQ_U8("death score adds low", R8(P0Score + 2u), 0x05u);
	ASSERT_EQ_U8("normal death state hit", R8(GameObjectState + 0u), State_Hit);
	ASSERT_EQ_U8("normal death alive cleared", R8(GameObjectAlive + 0u), 0u);
	ASSERT_EQ_U8("normal death timer reset", R8(GameObjectTimerResetValue + 0u), AITimerCloseDefensive_ByType[2u]);
	ASSERT_EQ_U8("normal death explosion x", R8(PlayerExplosionXCoord + 0u), 0x44u);
	ASSERT_EQ_U8("normal death explosion y", R8(PlayerExplosionYCoord + 0u), 0x55u);
	ASSERT_EQ_U8("normal death ES routine", R8(ESRoutineIndex + 5u), GetPlayerDeathExplosionRoutineIndex());
	ASSERT_EQ_U8("normal death state byte reset", R8(P0DeathState), 0u);
	ASSERT_EQ_U8("defeated pterry leaves", R8(GameObjectState + 0x0Au), PterryState_Leaving);
	ASSERT_EQ_U8("defeated pterry left velocity", R8(GameObjectXVelocity + 0x0Au), 0xFBu);
	ASSERT_EQ_U8("defeated visual pterry unchanged", R8(GameObjectState + 0x0Bu), PterryState_DefeatedVisual);
	ASSERT_EQ_U8("dead pterry unchanged", R8(GameObjectState + 0x0Cu), State_Dead);

	ResetBareGameplayState();
	W8(GameObjectState + 0u, State_Dead);
	W8(GameObjectAlive + 0u, 1u);
	W8(GameObjectXCoordHi + 0u, 0x22u);
	W8(GameObjectYCoordHi + 0u, 0x40u);
	W8(PterryCountdownHi, 2u);
	StartPlayerDeath(0u);
	ASSERT_EQ_U8("dead branch preserves nonzero pterry countdown", R8(PterryCountdownHi), 2u);
	ASSERT_EQ_U8("dead branch respawn state", R8(GameObjectState + 0u), State_Born1);
	ASSERT_EQ_U8("dead branch countdown", R8(GameObjectCountdownLo + 0u), GetPlayerDeathRespawnCountdown());
	ASSERT_EQ_U8("dead branch explosion y offset", R8(PlayerExplosionYCoord + 0u), 0x38u);
	ASSERT_EQ_U8("dead branch explosion x", R8(PlayerExplosionXCoord + 0u), 0x22u);
}

static void TestBirdToBirdJoustOutcome(void)
{
	u8 egg = 0x0Du;

	ResetBareGameplayState();
	W8(GameObjectState + 0u, State_Normal);
	W8(GameObjectAlive + 0u, 1u);
	W8(ObjectBirdLevelAndType + 0u, 3u);
	W8(GameObjectXCoordHi + 0u, 0x60u);
	W8(GameObjectYCoordHi + 0u, 0x50u);
	W8(GameObjectState + 2u, State_Normal);
	W8(GameObjectAlive + 2u, 1u);
	W8(ObjectBirdLevelAndType + 2u, 0u);
	W8(GameObjectXCoordHi + 2u, 0x60u);
	W8(GameObjectYCoordHi + 2u, 0x54u);
	W8(GameObjectYVelocityHi + 2u, 0x00u);
	W8(GameObjectYVelocityLo + 2u, 0x20u);
	W8(EnemyBirdCount, 1u);
	ProcessBirdToBirdCollisionLoop(2u);
	ASSERT_EQ_U8("enemy loser becomes hit", R8(GameObjectState + 2u), State_Hit);
	ASSERT_EQ_U8("enemy loser no longer alive", R8(GameObjectAlive + 2u), 0u);
	ASSERT_EQ_U8("enemy creates an egg", R8(EggsPresentCount), 1u);
	ASSERT_EQ_U8("new egg slot state", R8(GameObjectState + egg), EggState_Egg);
	ASSERT_EQ_U8("new egg type advances", R8(ObjectBirdLevelAndType + egg), NextEnemyBirdLevel[0]);
	ASSERT_EQ_U8("new egg y offset", R8(GameObjectYCoordHi + egg), (u8)(0x54u + 0x0Bu));
	ASSERT_EQ_U8("bounder kill score low", R8(P0Score + 2u), 0x50u);

	ResetBareGameplayState();
	W8(GameObjectState + 0u, State_Normal);
	W8(GameObjectAlive + 0u, 1u);
	W8(ObjectBirdLevelAndType + 0u, 3u);
	W8(GameObjectXCoordHi + 0u, 0x60u);
	W8(GameObjectYCoordHi + 0u, 0x54u);
	W8(GameObjectState + 2u, State_Normal);
	W8(GameObjectAlive + 2u, 1u);
	W8(ObjectBirdLevelAndType + 2u, 0u);
	W8(GameObjectXCoordHi + 2u, 0x60u);
	W8(GameObjectYCoordHi + 2u, 0x50u);
	ProcessBirdToBirdCollisionLoop(2u);
	ASSERT_EQ_U8("player loser becomes hit", R8(GameObjectState + 0u), State_Hit);
	ASSERT_EQ_U8("player loser no longer alive", R8(GameObjectAlive + 0u), 0u);
	ASSERT_EQ_U8("player death decrements lives", R8(P0Lives), 0x03u);
	ASSERT_EQ_U8("player death explosion scheduled", R8(ESRoutineIndex + 5u), 0x16u);
}


static void TestBirdVerticalBounceExactShift(void)
{
	ResetBareGameplayState();
	W8(GameObjectState + 2u, State_Normal);
	W8(GameObjectAlive + 2u, 1u);
	W8(GameObjectInAir + 2u, 1u);
	W8(ObjectBirdLevelAndType + 2u, 0u);
	W8(GameObjectXCoordHi + 2u, 0x60u);
	W8(GameObjectYCoordHi + 2u, 0x50u);
	W8(GameObjectYVelocityHi + 2u, 0x02u);
	W8(GameObjectYVelocityLo + 2u, 0x34u);

	W8(GameObjectState + 3u, State_Normal);
	W8(GameObjectAlive + 3u, 1u);
	W8(GameObjectInAir + 3u, 1u);
	W8(ObjectBirdLevelAndType + 3u, 0u);
	W8(GameObjectXCoordHi + 3u, 0x60u);
	W8(GameObjectYCoordHi + 3u, 0x58u);
	W8(GameObjectYVelocityHi + 3u, 0xFDu);
	W8(GameObjectYVelocityLo + 3u, 0x12u);

	ProcessBirdToBirdCollisionLoop(3u);
	ASSERT_EQ_U8("vertical bounce obj x lo", R8(GameObjectYVelocityLo + 3u), 0xF7u);
	ASSERT_EQ_U8("vertical bounce obj x hi", R8(GameObjectYVelocityHi + 3u), 0x01u);
	ASSERT_EQ_U8("vertical bounce obj y lo", R8(GameObjectYVelocityLo + 2u), 0x66u);
	ASSERT_EQ_U8("vertical bounce obj y hi clamped", R8(GameObjectYVelocityHi + 2u), 0xFFu);
}

static void TestPterryDefeatAndVisualCleanup(void)
{
	ResetBareGameplayState();
	W8(GameObjectState + 0u, State_Normal);
	W8(GameObjectAlive + 0u, 1u);
	W8(GameObjectDirection + 0u, Direction_Right);
	W8(GameObjectXCoordHi + 0u, 0x50u);
	W8(GameObjectYCoordHi + 0u, 0x50u);
	W8(GameObjectState + 0x0Au, PterryState_Normal);
	W8(GameObjectDirection + 0x0Au, Direction_Left);
	W8(GameObjectXCoordHi + 0x0Au, 0x50u);
	W8(GameObjectYCoordHi + 0x0Au, 0x52u);
	W8(PterryAliveCount, 1u);
	HandlePlayerVsPterry(0u);
	ASSERT_EQ_U8("pterry enters defeated visual", R8(GameObjectState + 0x0Au), PterryState_DefeatedVisual);
	ASSERT_EQ_U8("pterry defeated score mid", R8(P0Score + 1u), 0x01u);
	ASSERT_EQ_U8("pterry defeated score low", R8(P0Score + 2u), 0x00u);
	ASSERT_EQ_U8("player bounces/reverses direction", R8(GameObjectDirection + 0u), Direction_Left);
	ASSERT_EQ_U8("pterry visual x timer", R8(GameObjectXCoordLo + 0x0Au), 0x0Au);
	ASSERT_EQ_U8("pterry visual y timer", R8(GameObjectYCoordLo + 0x0Au), 0x02u);

	W8(GameObjectXCoordLo + 0x0Au, 1u);
	W8(GameObjectYCoordLo + 0x0Au, 1u);
	RunPterryProcessing(0x0Au);
	ASSERT_EQ_U8("pterry visual cleanup kills object", R8(GameObjectState + 0x0Au), State_Dead);
	ASSERT_EQ_U8("pterry alive count decremented", R8(PterryAliveCount), 0u);
	ASSERT_EQ_U8("pterry defeated flag aliases aggression slot", R8(PterryDefeatedFlag + 0x0Au), 1u);
	ASSERT_EQ_U8("pterry score popup y source", R8(TempPterryCoordY), 0x52u);
	ASSERT_EQ_U8("pterry score popup x source", R8(TempPterryCoordX), 0x50u);
	ASSERT_EQ_U8("pterry score popup value", R8(TempPterryScoreValue), 3u);
}


static void TestPlayerVsPlayerTeamAndGladiatorPopupPlacement(void)
{
	ResetBareGameplayState();
	W8(P1Lives, 0x04u);
	W8(PlayersWereATeam, 1u);
	W8(PlayerWasGladiator, 1u);

	W8(GameObjectState + 0u, State_Normal);
	W8(GameObjectAlive + 0u, 1u);
	W8(ObjectBirdLevelAndType + 0u, 3u);
	W8(GameObjectXCoordHi + 0u, 0x40u);
	W8(GameObjectYCoordHi + 0u, 0x58u);

	W8(GameObjectState + 1u, State_Normal);
	W8(GameObjectAlive + 1u, 1u);
	W8(ObjectBirdLevelAndType + 1u, 3u);
	W8(GameObjectXCoordHi + 1u, 0x44u);
	W8(GameObjectYCoordHi + 1u, 0x50u);

	ProcessBirdToBirdCollisionLoop(1u);
	ASSERT_EQ_U8("player-v-player clears team flag", R8(PlayersWereATeam), 0u);
	ASSERT_EQ_U8("gladiator flag cleared after hit", R8(PlayerWasGladiator), 0u);
	ASSERT_EQ_U8("P1 gladiator score mid", R8(P1Score + 1u), 0x03u);
	ASSERT_EQ_U8("P1 gladiator score low", R8(P1Score + 2u), 0x00u);
	ASSERT_EQ_U8("P0 lost the joust", R8(GameObjectState + 0u), State_Hit);
	ASSERT_EQ_U8("gladiator popup active slot", R8(ScorePopup_ActiveTimerBase + 0x0Bu), 0x1Eu);
	ASSERT_EQ_U8("gladiator popup uses loop-Y/player0 zone", R8(ScorePopup_ZoneIndexBase + 0x0Bu), 0x09u);
	ASSERT_EQ_U8("gladiator popup uses loop-Y/player0 x", R8(ScorePopup_XCoordBase + 0x0Bu), 0x28u);
	ASSERT_EQ_U8("gladiator popup value index", R8(ScorePopup_CharDataLoBase + 0x0Bu), 0xC7u);

	ResetBareGameplayState();
	W8(P1Lives, 0x04u);
	W8(PlayersWereATeam, 1u);
	W8(PlayerWasGladiator, 0u);
	W8(GameObjectState + 0u, State_Normal);
	W8(GameObjectAlive + 0u, 1u);
	W8(ObjectBirdLevelAndType + 0u, 3u);
	W8(GameObjectXCoordHi + 0u, 0x50u);
	W8(GameObjectYCoordHi + 0u, 0x58u);
	W8(GameObjectState + 1u, State_Normal);
	W8(GameObjectAlive + 1u, 1u);
	W8(ObjectBirdLevelAndType + 1u, 3u);
	W8(GameObjectXCoordHi + 1u, 0x54u);
	W8(GameObjectYCoordHi + 1u, 0x50u);
	ProcessBirdToBirdCollisionLoop(1u);
	ASSERT_EQ_U8("standard PVP clears team flag", R8(PlayersWereATeam), 0u);
	ASSERT_EQ_U8("standard PVP awards 2000 mid", R8(P1Score + 1u), 0x02u);
	ASSERT_EQ_U8("standard PVP no popup", R8(ScorePopup_ActiveTimerBase + 0x0Bu), 0x00u);
}

static void TestTrollSemanticHelpers(void)
{
	ASSERT_EQ_U8("abs8 positive", Abs8AfterSub(0x02u), 0x02u);
	ASSERT_EQ_U8("abs8 negative", Abs8AfterSub(0xFEu), 0x02u);
	ASSERT_EQ_U8("troll target clamp normal", ClampTrollTargetIndex(4u), 4u);
	ASSERT_EQ_U8("troll target clamp overflow", ClampTrollTargetIndex(0xFEu), 9u);
	ASSERT_EQ_U8("troll search start", GetTrollTargetSearchStartIndex(), 9u);
	ASSERT_EQ_U8("troll jump start y", GetTrollJumpStartY(), 0xB6u);
	ASSERT_EQ_U8("troll retreat finished y", GetTrollRetreatFinishedY(), 0xB6u);
	ASSERT_EQ_U8("troll retreat hidden y", GetTrollRetreatHiddenY(), 0u);
	ASSERT_EQ_U8("troll held death y", GetTrollHeldObjectDeathY(), 0xBBu);
	ASSERT_TRUE("troll held death before threshold", !TrollHeldObjectReachedDeathY(0xBAu));
	ASSERT_TRUE("troll held death at threshold", TrollHeldObjectReachedDeathY(0xBBu));

	ASSERT_EQ_U8("troll grab y direct", GetTrollGrabY(0u, 0x90u), (u8)(0x90u + ObjectGrabYOffsetLUT[0u]));
	ASSERT_EQ_U8("troll grab y clamps index", GetTrollGrabY(0xFEu, 0x90u), (u8)(0x90u + ObjectGrabYOffsetLUT[9u]));
	ASSERT_EQ_U8("troll gfx delta close", GetTrollGfxFrameForDelta(0x02u), 0x06u);
	ASSERT_EQ_U8("troll gfx delta medium", GetTrollGfxFrameForDelta(0x05u), 0x04u);
	ASSERT_EQ_U8("troll gfx delta far", GetTrollGfxFrameForDelta(0x08u), 0x02u);
	ASSERT_EQ_U8("troll gfx delta default", GetTrollGfxFrameForDelta(0x09u), 0x00u);
	ASSERT_EQ_U8("troll gfx from target y", GetTrollGfxFrameForTargetY(0u, 0x90u, GetTrollGrabY(0u, 0x90u)), 0x06u);

	ASSERT_TRUE("troll state normal alive allowed", TrollObjectStateAllowsTarget(State_Normal, 1u));
	ASSERT_TRUE("troll dead state rejected", !TrollObjectStateAllowsTarget(State_Dead, 1u));
	ASSERT_TRUE("troll dead alive flag rejected", !TrollObjectStateAllowsTarget(State_Normal, 0u));
	ASSERT_TRUE("troll grab zone left edge", TrollXInGrabZone(0x32u));
	ASSERT_TRUE("troll grab zone middle blocked low", !TrollXInGrabZone(0x33u));
	ASSERT_TRUE("troll grab zone middle blocked high", !TrollXInGrabZone(0xA3u));
	ASSERT_TRUE("troll grab zone right edge", TrollXInGrabZone(0xA4u));
	ASSERT_TRUE("troll target candidate valid left", TrollTargetCandidateIsValid(State_Normal, 1u, 0x32u, 0x80u, 0x80u));
	ASSERT_TRUE("troll target candidate valid right", TrollTargetCandidateIsValid(State_Normal, 1u, 0xA4u, 0x80u, 0x80u));
	ASSERT_TRUE("troll target candidate too high", !TrollTargetCandidateIsValid(State_Normal, 1u, 0x32u, 0x7Fu, 0x80u));
	ASSERT_TRUE("troll target candidate middle x", !TrollTargetCandidateIsValid(State_Normal, 1u, 0x80u, 0x80u, 0x80u));

	ASSERT_TRUE("troll ai disabled before wave 3", !TrollAiEnabledForLevelDifficulty(0x02u, Difficulty_Intermediate));
	ASSERT_TRUE("troll ai disabled beginner", !TrollAiEnabledForLevelDifficulty(0x03u, Difficulty_Beginner));
	ASSERT_TRUE("troll ai enabled intermediate", TrollAiEnabledForLevelDifficulty(0x03u, Difficulty_Intermediate));
	ASSERT_TRUE("troll grab y before troll", !TrollGrabYReachesTroll(0x8Fu, 0x90u));
	ASSERT_TRUE("troll grab y reaches troll", TrollGrabYReachesTroll(0x90u, 0x90u));
	ASSERT_TRUE("troll grab y before minimum", !TrollGrabYReachesMinimum(0x8Fu, 0x90u));
	ASSERT_TRUE("troll grab y reaches minimum", TrollGrabYReachesMinimum(0x90u, 0x90u));
	ASSERT_EQ_U8("troll pull lo no carry", GetTrollPullVelocityLoAfterGrab(0x10u, 0x20u), 0x30u);
	ASSERT_EQ_U8("troll pull lo carry", GetTrollPullVelocityLoAfterGrab(0xF0u, 0x20u), 0x10u);
	ASSERT_EQ_U8("troll pull hi no carry", GetTrollPullVelocityHiAfterGrab(0x10u, 0x80u, 0x20u), 0x80u);
	ASSERT_EQ_U8("troll pull hi carry", GetTrollPullVelocityHiAfterGrab(0xF0u, 0x00u, 0x20u), 0x01u);
}

static void TestTrollTargetPullAndInvalidRetreat(void)
{
	ResetBareGameplayState();
	W8(Level, 0x03u);
	W8(Difficulty, Difficulty_Intermediate);
	W8(TrollMinimumTargetYCoord, 0x80u);
	W8(TrollMinimumGrabYCoord, 0x90u);
	W8(TrollPullingVelocity, 0x20u);

	W8(GameObjectState + 5u, State_Normal);
	W8(GameObjectAlive + 5u, 1u);
	W8(GameObjectXCoordHi + 5u, 0x20u);
	W8(GameObjectYCoordHi + 5u, 0xA0u);
	W8(GameObjectState + 9u, State_Normal);
	W8(GameObjectAlive + 9u, 1u);
	W8(GameObjectXCoordHi + 9u, 0xA8u);
	W8(GameObjectYCoordHi + 9u, 0xA0u);

	TrollAiLogic();
	ASSERT_EQ_U8("troll picks highest valid object", R8(TrollTargetIndex), 9u);
	ASSERT_EQ_U8("troll starts jumping", R8(TrollState), TrollState_Jumping);
	ASSERT_EQ_U8("troll locks target x", R8(TrollXCoord), 0xA8u);
	ASSERT_EQ_U8("troll starts at lava line", R8(TrollYCoord), 0xB6u);

	W8(TrollYCoord, 0xA0u);
	W8(GameObjectXVelocity + 9u, 0x03u);
	W8(GameObjectYVelocityLo + 9u, 0xF0u);
	W8(GameObjectYVelocityHi + 9u, 0x00u);
	TrollAiLogic();
	ASSERT_EQ_U8("troll grab y follows target", R8(TrollYCoord), 0xAAu);
	ASSERT_EQ_U8("troll zeroes grabbed x velocity", R8(GameObjectXVelocity + 9u), 0x00u);
	ASSERT_EQ_U8("troll pull lo wraps", R8(GameObjectYVelocityLo + 9u), 0x10u);
	ASSERT_EQ_U8("troll pull carry into hi", R8(GameObjectYVelocityHi + 9u), 0x01u);
	ASSERT_EQ_U8("troll holds target x", R8(GameObjectXCoordHi + 9u), R8(TrollXCoord));

	W8(GameObjectXCoordHi + 9u, 0x60u);
	TrollAiLogic();
	ASSERT_EQ_U8("troll retreats when target enters safe band", R8(TrollState), TrollState_Retreating);
}

static void TestTrollGrabAndDeathEdgeCases(void)
{
	ResetBareGameplayState();
	W8(GameObjectState + 0u, State_Normal);
	W8(GameObjectAlive + 0u, 1u);
	W8(ObjectBirdLevelAndType + 0u, 3u);
	W8(GameObjectYCoordHi + 0u, TrollGrabHeight[0u]);
	UpdateAirborneObjectPhysics(0u);
	ASSERT_EQ_U8("troll grab marks player held", R8(GameObjectState + 0u), State_TrollHasBird);

	W8(GameObjectState + 0u, State_TrollHasBird);
	W8(GameObjectYCoordHi + 0u, 0xBAu);
	UpdateAirborneObjectPhysics(0u);
	ASSERT_EQ_U8("held player pulled one pixel", R8(GameObjectYCoordHi + 0u), 0xBBu);
	ASSERT_EQ_U8("held player not killed until next frame", R8(GameObjectState + 0u), State_TrollHasBird);
	UpdateAirborneObjectPhysics(0u);
	ASSERT_EQ_U8("held player death uses dead-state respawn branch", R8(GameObjectState + 0u), State_Born1);
	ASSERT_EQ_U8("held player loses a life", R8(P0Lives), 0x03u);

	ResetBareGameplayState();
	W8(GameObjectState + 2u, State_TrollHasBird);
	W8(GameObjectAlive + 2u, 1u);
	W8(ObjectBirdLevelAndType + 2u, 0u);
	W8(GameObjectYCoordHi + 2u, 0xBBu);
	W8(EnemyBirdCount, 2u);
	W8(EggsPresentCount, 1u);
	UpdateAirborneObjectPhysics(2u);
	ASSERT_EQ_U8("held enemy killed at lava depth", R8(GameObjectState + 2u), State_Dead);
	ASSERT_EQ_U8("held enemy no longer alive", R8(GameObjectAlive + 2u), 0u);
	ASSERT_EQ_U8("held enemy decrements enemy count", R8(EnemyBirdCount), 1u);

	ResetBareGameplayState();
	W8(GameObjectState + 0x0Du, EggState_Egg);
	W8(GameObjectInAir + 0x0Du, 1u);
	W8(ObjectBirdLevelAndType + 0x0Du, 0u);
	W8(GameObjectYCoordHi + 0x0Du, TrollGrabHeight[0x0Du]);
	W8(EggsPresentCount, 2u);
	W8(EnemyBirdCount, 1u);
	UpdateAirborneObjectPhysics(0x0Du);
	ASSERT_EQ_U8("egg reaching troll grab height is removed", R8(GameObjectState + 0x0Du), State_Dead);
	ASSERT_EQ_U8("egg troll removal decrements egg count", R8(EggsPresentCount), 1u);
}



static void TestAirbornePhysicsSemanticHelpers(void)
{
	ASSERT_EQ_U8("physics x index zero velocity", GetPhysicsXVelocityLutIndex(0x00u), X_VEL_TO_LUT_INDEX_OFFSET);
	ASSERT_EQ_U8("physics x index negative velocity wraps", GetPhysicsXVelocityLutIndex(0xFBu), 0x00u);
	ASSERT_EQ_U8("physics x velocity from index", GetPhysicsXVelocityFromLutIndex(0x08u), 0x03u);
	ASSERT_EQ_U8("physics clamp negative index to max", ClampPhysicsXVelocityLutIndex(0xFFu, 0x07u, 0x03u), 0x03u);
	ASSERT_EQ_U8("physics clamp below max", ClampPhysicsXVelocityLutIndex(0x02u, 0x07u, 0x03u), 0x03u);
	ASSERT_EQ_U8("physics clamp above min", ClampPhysicsXVelocityLutIndex(0x09u, 0x07u, 0x03u), 0x07u);
	ASSERT_EQ_U8("physics clamp in range", ClampPhysicsXVelocityLutIndex(0x05u, 0x07u, 0x03u), 0x05u);

	ASSERT_TRUE("right wrap past edge", ObjectXPastRightWrapEdge(0x81u, 0x80u));
	ASSERT_TRUE("right wrap at edge false", !ObjectXPastRightWrapEdge(0x80u, 0x80u));
	ASSERT_TRUE("left wrap before edge", ObjectXPastLeftWrapEdge(0x0Fu, 0x10u));
	ASSERT_TRUE("left wrap at edge false", !ObjectXPastLeftWrapEdge(0x10u, 0x10u));
	ASSERT_TRUE("hit state removed on wrap", ObjectStateRemovedOnWrap(State_Hit));
	ASSERT_TRUE("leaving pterry removed on wrap", ObjectStateRemovedOnWrap(PterryState_Leaving));
	ASSERT_TRUE("normal state not removed on wrap", !ObjectStateRemovedOnWrap(State_Normal));
	ASSERT_TRUE("bird slot can remove on wrap", ObjectSlotCanBeRemovedOnWrap(0x0Cu));
	ASSERT_TRUE("egg slot cannot remove on wrap", !ObjectSlotCanBeRemovedOnWrap(0x0Du));
	ASSERT_EQ_U8("right exit wraps to left edge", GetWrappedXAfterRightExit(0x12u), 0x12u);
	ASSERT_EQ_U8("left exit wraps to right edge", GetWrappedXAfterLeftExit(0xB4u), 0xB4u);

	ASSERT_TRUE("airborne object uses gravity", ObjectUsesGravity(0u, 1u));
	ASSERT_TRUE("type four uses gravity grounded", ObjectUsesGravity(4u, 0u));
	ASSERT_TRUE("grounded non-type-four skips gravity", !ObjectUsesGravity(0u, 0u));
	ASSERT_EQ_U16("gravity adds low without clamp", ApplyGravityAndClampYVelocity(0x10u, 0x00u, 0x20u, 0x03u, 0xFDu), 0x0030u);
	ASSERT_EQ_U16("gravity carries to hi", ApplyGravityAndClampYVelocity(0xF0u, 0x00u, 0x20u, 0x03u, 0xFDu), 0x0110u);
	ASSERT_EQ_U16("gravity clamps fall speed", ApplyGravityAndClampYVelocity(0xF0u, 0x03u, 0x20u, 0x03u, 0xFDu), 0x0300u);
	ASSERT_EQ_U16("gravity clamps rise speed", ApplyGravityAndClampYVelocity(0xF0u, 0xFBu, 0x20u, 0x03u, 0xFDu), 0xFD00u);

	ASSERT_TRUE("top boundary below", ObjectPastTopBoundary((u8)(TOP_SCREEN_Y_BOUNDARY - 1u)));
	ASSERT_TRUE("top boundary equal false", !ObjectPastTopBoundary(TOP_SCREEN_Y_BOUNDARY));
	ASSERT_TRUE("upward velocity true", YVelocityIsUpward(0xFFu));
	ASSERT_TRUE("downward velocity false", !YVelocityIsUpward(0x01u));
	ASSERT_EQ_U16("top boundary bounce quarters upward", GetTopBoundaryBounceVelocity(0x00u, 0xFFu), 0x0040u);
	ASSERT_EQ_U16("top boundary bounce subpixel", GetTopBoundaryBounceVelocity(0x00u, 0xFEu), 0x0080u);
	ASSERT_EQ_U16("ROM ceiling bounce negates bytes independently", GetTopBoundaryBounceVelocity(0x80u, 0xFEu), 0x00A0u);
	ASSERT_EQ_U16("ROM ceiling bounce fractional borrow is not propagated", GetTopBoundaryBounceVelocity(0x01u, 0xFFu), 0x007Fu);
	ASSERT_EQ_U8("top boundary y", GetTopBoundaryY(), TOP_SCREEN_Y_BOUNDARY);
}

static void PreparePlayerAndEggForPickup(u8 player_x, u8 player_y, u8 egg_x, u8 egg_y, u8 egg_state)
{
	ResetBareGameplayState();
	W8(GameObjectState + 0u, State_Normal);
	W8(GameObjectAlive + 0u, 1u);
	W8(ObjectBirdLevelAndType + 0u, 3u);
	W8(GameObjectXCoordHi + 0u, player_x);
	W8(GameObjectYCoordHi + 0u, player_y);
	W8(GameObjectState + 0x0Du, egg_state);
	W8(GameObjectXCoordHi + 0x0Du, egg_x);
	W8(GameObjectYCoordHi + 0x0Du, egg_y);
	W8(EggsPresentCount, 1u);
	W8(P0EggPointLevel, 0u);
}

static void TestEggPickupWalkingShiftAndLastEggLevelAdvance(void)
{
	PreparePlayerAndEggForPickup(0x40u, 0x50u, 0x42u, 0x59u, EggState_Egg);
	W8(GameObjectInAir + 0u, 0u);
	W8(GameObjectDirection + 0x0Du, 0u);
	W8(Level, 0x01u);
	W8(LevelBCD, 0x01u);
	W8(EnemyBirdCount, 0u);
	CheckPlayerEggCollision(0u);

	ASSERT_EQ_U8("walking shifted egg pickup clears state", R8(GameObjectState + 0x0Du), EggState_None);
	ASSERT_EQ_U8("walking shifted egg pickup leaves shifted y", R8(GameObjectYCoordHi + 0x0Du), 0x54u);
	ASSERT_EQ_U8("last egg advances level", R8(Level), 0x02u);
	ASSERT_EQ_U8("last egg advances level bcd", R8(LevelBCD), 0x02u);
	ASSERT_EQ_U8("egg pickup score 250 mid", R8(P0Score + 1u), 0x00u);
	ASSERT_EQ_U8("egg pickup score 250 low", R8(P0Score + 2u), 0x25u);
	ASSERT_EQ_U8("egg point level advances", R8(P0EggPointLevel), 0x01u);
}

static void TestEggPickupHatchingAndRiderOnShellEnemyCount(void)
{
	PreparePlayerAndEggForPickup(0x40u, 0x50u, 0x42u, 0x50u, EggState_Hatching);
	W8(GameObjectInAir + 0u, 1u);
	W8(GameObjectDirection + 0x0Du, 0u);
	W8(EnemyBirdCount, 2u);
	W8(EggsPresentCount, 2u);
	CheckPlayerEggCollision(0u);
	ASSERT_EQ_U8("hatching pickup decrements enemy count", R8(EnemyBirdCount), 1u);
	ASSERT_EQ_U8("hatching pickup decrements egg count", R8(EggsPresentCount), 1u);
	ASSERT_EQ_U8("hatching pickup score", R8(P0Score + 2u), 0x25u);

	PreparePlayerAndEggForPickup(0x40u, 0x50u, 0x42u, 0x50u, EggState_RiderOnShell);
	W8(GameObjectInAir + 0u, 1u);
	W8(GameObjectDirection + 0x0Du, 0u);
	W8(EnemyBirdCount, 3u);
	W8(EggsPresentCount, 2u);
	CheckPlayerEggCollision(0u);
	ASSERT_EQ_U8("rider-on-shell pickup decrements enemy count", R8(EnemyBirdCount), 2u);
	ASSERT_EQ_U8("rider-on-shell pickup decrements egg count", R8(EggsPresentCount), 1u);
}

static void TestStandingRiderPickupKillsHunterAndScoresRiderBonus(void)
{
	PreparePlayerAndEggForPickup(0x40u, 0x50u, 0x3Du, 0x59u, EggState_StandingRider);
	W8(GameObjectInAir + 0u, 1u);
	W8(GameObjectDirection + 0x0Du, Direction_Right);
	W8(GameObjectHunterIndex + 0x0Du, 2u);
	W8(GameObjectState + 2u, State_BirdSeekingRider);
	W8(GameObjectTimerResetValue + 2u, 0x09u);
	W8(EnemyBirdCount, 1u);
	W8(EggsPresentCount, 1u);
	CheckPlayerEggCollision(0u);

	ASSERT_EQ_U8("standing rider pickup clears rider", R8(GameObjectState + 0x0Du), EggState_None);
	ASSERT_EQ_U8("standing rider pickup kills hunter", R8(GameObjectState + 2u), State_Hit);
	ASSERT_EQ_U8("standing rider hunter timer reset", R8(GameObjectTimerResetValue + 2u), 0x01u);
	ASSERT_EQ_U8("standing rider does not decrement enemy count", R8(EnemyBirdCount), 1u);
	ASSERT_EQ_U8("standing rider shifted y remains", R8(GameObjectYCoordHi + 0x0Du), 0x56u);
	ASSERT_EQ_U8("standing rider shifted x remains", R8(GameObjectXCoordHi + 0x0Du), 0x41u);
	ASSERT_EQ_U8("standing rider pickup score mid", R8(P0Score + 1u), 0x00u);
	ASSERT_EQ_U8("standing rider pickup score low", R8(P0Score + 2u), 0x75u);
	ASSERT_EQ_U8("standing rider first popup active", R8(ScorePopup_ActiveTimerBase + 0x0Au), 0x1Eu);
	ASSERT_EQ_U8("standing rider second popup active", R8(ScorePopup_ActiveTimerBase + 0x0Bu), 0x1Eu);
	ASSERT_EQ_U8("standing rider rider-bonus popup value", R8(ScorePopup_CharDataLoBase + 0x0Bu), 0xC3u);
	ASSERT_EQ_U8("standing rider egg popup value", R8(ScorePopup_CharDataLoBase + 0x0Au), 0xB3u);
}

static void TestStandingRiderPickupThirdAirborneProbe(void)
{
	PreparePlayerAndEggForPickup(0x40u, 0x50u, 0x3Du, 0x4Eu, EggState_StandingRider);
	W8(GameObjectInAir + 0u, 1u);
	W8(GameObjectDirection + 0x0Du, 0u);
	W8(GameObjectHunterIndex + 0x0Du, 2u);
	W8(GameObjectState + 2u, State_BirdSeekingRider);
	W8(EnemyBirdCount, 1u);
	W8(EggsPresentCount, 2u);
	CheckPlayerEggCollision(0u);

	ASSERT_EQ_U8("third airborne probe picks standing rider", R8(GameObjectState + 0x0Du), EggState_None);
	ASSERT_EQ_U8("third airborne probe restores y", R8(GameObjectYCoordHi + 0x0Du), 0x4Eu);
	ASSERT_EQ_U8("third airborne probe keeps shifted x", R8(GameObjectXCoordHi + 0x0Du), 0x41u);
	ASSERT_EQ_U8("third airborne probe hits hunter", R8(GameObjectState + 2u), State_Hit);
	ASSERT_EQ_U8("third airborne probe only egg score", R8(P0Score + 2u), 0x25u);
}

static void TestInitialGameplaySnapshot(void)
{
	GameplaySnapshot s;

	ResetAndStartOnePlayer();
	RunFrames(16u);
	s = CaptureSnapshot();

	ASSERT_EQ_U8("P0 state after neutral startup", s.p0_state, State_Normal);
	ASSERT_EQ_U8("P0 X after neutral startup", s.p0_x, 0x46u);
	ASSERT_EQ_U8("P0 Y after neutral startup", s.p0_y, 0xA0u);
	ASSERT_EQ_U8("P0 score high", s.p0_score0, 0x00u);
	ASSERT_EQ_U8("P0 score mid", s.p0_score1, 0x00u);
	ASSERT_EQ_U8("P0 score low", s.p0_score2, 0x00u);
	ASSERT_EQ_U8("P0 lives", s.p0_lives, 0x04u);
	ASSERT_EQ_U8("Level BCD", s.level_bcd, 0x01u);
	ASSERT_TRUE("Timer advanced during startup", s.timer_lo >= 16u);
}

static void TestRngSequenceAndCarry(void)
{
	/* Captured by executing ReturnRandInA in the byte-identical 6502 ROM. */
	static const u8 ExpectedValue[8] = {0x7Bu,0x7Du,0x32u,0x33u,0xF8u,0xF7u,0xE0u,0xE0u};
	static const u8 ExpectedCarry[8] = {1u,0u,1u,1u,0u,0u,0u,0u};

	ColdInit();
	W8(IncrementingRandSeed, 0u);
	Cpu_SetCarry(0u);
	for(u8 i = 0u; i < 8u; i++){
		u8 v = ReturnRandInA();
		ASSERT_EQ_U8("RNG value", v, ExpectedValue[i]);
		ASSERT_EQ_U8("RNG carry", Cpu_GetCarry(), ExpectedCarry[i]);
		ASSERT_EQ_U8("RNG seed", R8(IncrementingRandSeed), (u8)(i + 1u));
	}
}

static void TestRomEggWavePlacement(void)
{
	/* Captured from the assembled ROM's SetupEggWave, seed=0, carry=0. */
	static const u8 xs[12]={0x6Fu,0x7Bu,0x41u,0x55u,0x91u,0x5Du,0x23u,0x6Au,0x6Au,0x80u,0x9Eu,0x5Du};
	static const u8 ys[12]={0xAAu,0xAAu,0x6Au,0x3Au,0x62u,0x3Au,0x6Au,0x3Au,0x7Au,0xAAu,0x62u,0xAAu};
	ResetBareGameplayState();W8(Level,4u);W8(Difficulty,1u);W8(EggWaveEnemyType,1u);
	W8(IncrementingRandSeed,0u);Cpu_SetCarry(0u);SetupEggWave();
	for(u8 i=0;i<12u;i++){
		ASSERT_EQ_U8("ROM egg wave X",R8(EggX+i),xs[i]);
		ASSERT_EQ_U8("ROM egg wave Y",R8(EggY+i),ys[i]);
	}
	ASSERT_EQ_U8("ROM egg wave RNG consumption",R8(IncrementingRandSeed),189u);
}

static void TestFrontendMenuSemanticHelpers(void)
{
	ASSERT_EQ_U8("menu debounce reload", GetMenuDebounceReloadValue(), 0x20u);
	ASSERT_EQ_U8("menu reset timer target", GetMenuResetTimerTarget(0x00u), 0xFFu);
	ASSERT_EQ_U8("menu reset timer target normal", GetMenuResetTimerTarget(0x42u), 0x41u);

	ASSERT_TRUE("reset active low pressed", ConsoleSwitchPressed(0xFEu, SWCHB_Reset_Mask));
	ASSERT_TRUE("select active low pressed", ConsoleSwitchPressed(0xFDu, SWCHB_Select_Mask));
	ASSERT_TRUE("pause active low pressed", ConsoleSwitchPressed(0xF7u, SWCHB_Pause_Mask));
	ASSERT_TRUE("reset active high released", !ConsoleSwitchPressed(0xFFu, SWCHB_Reset_Mask));
	ASSERT_EQ_U8("reset pressed flag", ConsoleSwitchPressedFlag(0xFEu, SWCHB_Reset_Mask), 0x01u);
	ASSERT_EQ_U8("select pressed flag preserves mask", ConsoleSwitchPressedFlag(0xFDu, SWCHB_Select_Mask), 0x02u);
	ASSERT_EQ_U8("pause released flag", ConsoleSwitchPressedFlag(0xFFu, SWCHB_Pause_Mask), 0x00u);

	ASSERT_TRUE("menu fire active low", MenuFireStartsGame(0x7Fu));
	ASSERT_TRUE("menu fire released", !MenuFireStartsGame(0x80u));
	ASSERT_TRUE("menu neutral high nibble", MenuJoyIsNeutral(0xFFu));
	ASSERT_TRUE("menu non-neutral high nibble", !MenuJoyIsNeutral(0xEFu));
	ASSERT_TRUE("menu joy right", MenuJoyRightPressed(0x7Fu));
	ASSERT_TRUE("menu joy left", MenuJoyLeftPressed(0xBFu));
	ASSERT_TRUE("menu joy one-player", MenuJoyOnePlayerPressed(0xDFu));
	ASSERT_TRUE("menu joy two-player", MenuJoyTwoPlayersPressed(0xEFu));

	ASSERT_EQ_U8("menu difficulty 0 to 1", GetMenuDifficultyAfterSelect(0u), 1u);
	ASSERT_EQ_U8("menu difficulty 3 wraps", GetMenuDifficultyAfterSelect(3u), 0u);
	ASSERT_TRUE("menu difficulty 2 no player toggle", !MenuDifficultySelectTogglesPlayerCount(2u));
	ASSERT_TRUE("menu difficulty 3 toggles players", MenuDifficultySelectTogglesPlayerCount(3u));
	ASSERT_EQ_U8("menu 2p hidden for 1p", GetMenuTwoPlayerTextXCoordinate(0u), 160u);
	ASSERT_EQ_U8("menu 2p shown for 2p", GetMenuTwoPlayerTextXCoordinate(1u), 48u);
	ASSERT_EQ_U8("menu 1p shown for 1p", GetMenuOnePlayerTextXCoordinate(0u), 48u);
	ASSERT_EQ_U8("menu 1p hidden for 2p", GetMenuOnePlayerTextXCoordinate(1u), 160u);
	ASSERT_EQ_U8("menu difficulty x beginner", GetMenuDifficultyTextXCoordinate(0u), 0x00u);
	ASSERT_EQ_U8("menu difficulty x expert", GetMenuDifficultyTextXCoordinate(3u), 0x62u);
	ASSERT_EQ_U8("menu difficulty text masks difficulty", GetMenuDifficultyTextChar(4u, 7u), GetMenuDifficultyTextChar(0u, 7u));
	ASSERT_EQ_U8("menu difficulty text masks char index", GetMenuDifficultyTextChar(2u, 0x11u), GetMenuDifficultyTextChar(2u, 1u));

	ColdInit();
	W8(PlayerCount, 1u);
	W8(Difficulty, Difficulty_Advanced);
	SetupGameOptionsText();
	ASSERT_EQ_U8("setup menu 2p x mirrors helper", R8(MenuTwoPlayerTextXCoord), GetMenuTwoPlayerTextXCoordinate(1u));
	ASSERT_EQ_U8("setup menu 1p x mirrors helper", R8(MenuOnePlayerTextXCoord), GetMenuOnePlayerTextXCoordinate(1u));
	ASSERT_EQ_U8("setup menu difficulty x mirrors helper", R8(MenuDifficultyTextXCoord), GetMenuDifficultyTextXCoordinate(Difficulty_Advanced));
	ASSERT_EQ_U8("setup menu difficulty first char mirrors helper", R8(DifficultyLevelCharBuffer), GetMenuDifficultyTextChar(Difficulty_Advanced, 0u));
	ASSERT_EQ_U8("setup menu difficulty last char mirrors helper", R8(DifficultyLevelCharBuffer + 15u), GetMenuDifficultyTextChar(Difficulty_Advanced, 15u));
}

static void TestNmiFireLatchReleaseDelay(void)
{
	InputState input = NeutralInput;

	ColdInit();
	W8(P0LastFire, 0x80u);
	W8(P0CurrentFire, 0x80u);

	input.p0_fire = 0x00u;
	Platform_SetInput(&input);
	NmiProcessNormalGame();
	ASSERT_EQ_U8("fire press updates last", R8(P0LastFire), 0x00u);
	ASSERT_EQ_U8("fire press updates current", R8(P0CurrentFire), 0x00u);

	input.p0_fire = 0x80u;
	Platform_SetInput(&input);
	NmiProcessNormalGame();
	ASSERT_EQ_U8("fire release updates last first", R8(P0LastFire), 0x80u);
	ASSERT_EQ_U8("fire release current delayed", R8(P0CurrentFire), 0x00u);

	NmiProcessNormalGame();
	ASSERT_EQ_U8("fire release current catches up", R8(P0CurrentFire), 0x80u);
}

static void TestNmiInputAndTimerSemanticHelpers(void)
{
	InputState input = NeutralInput;

	ASSERT_EQ_U8("fire sample masks high bit released", Platform_GetFireSample(0xFFu), 0x80u);
	ASSERT_EQ_U8("fire sample masks high bit pressed", Platform_GetFireSample(0x7Fu), 0x00u);
	ASSERT_TRUE("fire sample changed", Platform_FireSampleChanged(0x00u, 0x80u));
	ASSERT_TRUE("fire sample unchanged", !Platform_FireSampleChanged(0x80u, 0x80u));
	ASSERT_TRUE("release transition delays current", Platform_FireReleaseTransitionDelaysCurrent(0x80u));
	ASSERT_TRUE("press transition does not delay current", !Platform_FireReleaseTransitionDelaysCurrent(0x00u));
	ASSERT_EQ_U8("fire last updates on press", Platform_GetFireLastAfterSample(0x00u, 0x80u), 0x00u);
	ASSERT_EQ_U8("fire last updates on release", Platform_GetFireLastAfterSample(0x80u, 0x00u), 0x80u);
	ASSERT_EQ_U8("fire current updates on press", Platform_GetFireCurrentAfterSample(0x00u, 0x80u, 0x80u), 0x00u);
	ASSERT_EQ_U8("fire current release is delayed", Platform_GetFireCurrentAfterSample(0x80u, 0x00u, 0x00u), 0x00u);
	ASSERT_EQ_U8("fire current catches up when unchanged", Platform_GetFireCurrentAfterSample(0x80u, 0x80u, 0x00u), 0x80u);
	ASSERT_EQ_U8("timer lo increments", Platform_StepFrameTimerLo(0x34u), 0x35u);
	ASSERT_EQ_U8("timer lo wraps", Platform_StepFrameTimerLo(0xFFu), 0x00u);
	ASSERT_EQ_U8("timer hi unchanged without wrap", Platform_StepFrameTimerHi(0x34u, 0x12u), 0x12u);
	ASSERT_EQ_U8("timer hi increments on wrap", Platform_StepFrameTimerHi(0xFFu, 0x12u), 0x13u);

	ColdInit();
	W8(TimerLo, 0xFEu);
	W8(TimerHi, 0x12u);
	input.swcha = 0xA5u;
	input.console_switches = 0xFCu;
	input.p0_fire = 0x00u;
	input.p1_fire = 0x80u;
	Platform_SetInput(&input);
	NmiProcessNormalGame();
	ASSERT_EQ_U8("nmi samples swcha", R8(SWCHA), 0xA5u);
	ASSERT_EQ_U8("nmi samples swchb", R8(SWCHB), 0xFCu);
	ASSERT_EQ_U8("nmi samples p0 fire", R8(INPT4), 0x00u);
	ASSERT_EQ_U8("nmi samples p1 fire", R8(INPT5), 0x80u);
	ASSERT_EQ_U8("nmi timer lo no wrap", R8(TimerLo), 0xFFu);
	ASSERT_EQ_U8("nmi timer hi no wrap", R8(TimerHi), 0x12u);
	NmiProcessNormalGame();
	ASSERT_EQ_U8("nmi timer lo wrap", R8(TimerLo), 0x00u);
	ASSERT_EQ_U8("nmi timer hi wrap", R8(TimerHi), 0x13u);
}

static void PreparePlayerForInputTest(u8 swcha)
{
	InputState input = NeutralInput;

	ColdInit();
	W8(GameActiveFlag, 0u);
	W8(DemoMode, 0u);
	W8(GameObjectState, State_Normal);
	W8(GameObjectAlive, 1u);
	W8(GameObjectInAir, 0u);
	W8(GameObjectYCoordHi, 0x80u);
	W8(P0CurrentFire, 0x80u);
	W8(P0FireDebounce, 0x80u);
	W8(P0JoyDelay, 0u);
	input.swcha = swcha;
	Platform_SetInput(&input);
	W8(SWCHA, swcha);
}

static void TestPlayerInputSemanticHelpers(void)
{
	ASSERT_EQ_U8("p0 joy normalize unchanged", NormalizePlayerJoy(0u, 0x7Fu), 0x7Fu);
	ASSERT_EQ_U8("p1 joy normalize shifts low nibble", NormalizePlayerJoy(1u, 0xF7u), 0x70u);
	ASSERT_TRUE("p0 right active low", PlayerJoyRightPressed(NormalizePlayerJoy(0u, 0x7Fu)));
	ASSERT_TRUE("p0 left active low", PlayerJoyLeftPressed(NormalizePlayerJoy(0u, 0xBFu)));
	ASSERT_TRUE("p1 right active low", PlayerJoyRightPressed(NormalizePlayerJoy(1u, 0xF7u)));
	ASSERT_TRUE("p1 left active low", PlayerJoyLeftPressed(NormalizePlayerJoy(1u, 0xFBu)));
	ASSERT_TRUE("neutral right not pressed", !PlayerJoyRightPressed(NormalizePlayerJoy(0u, 0xFFu)));
	ASSERT_TRUE("neutral left not pressed", !PlayerJoyLeftPressed(NormalizePlayerJoy(0u, 0xFFu)));
	ASSERT_TRUE("fire low sample pressed", PlayerFirePressed(0x00u));
	ASSERT_TRUE("fire high-bit clear sample pressed", PlayerFirePressed(0x7Fu));
	ASSERT_TRUE("fire high-bit set sample released", !PlayerFirePressed(0x80u));
	ASSERT_TRUE("fire sample changed", PlayerFireSampleChanged(0x00u, 0x80u));
	ASSERT_TRUE("fire sample unchanged", !PlayerFireSampleChanged(0x80u, 0x80u));
	ASSERT_EQ_U8("ground joy delay reload", GetPlayerJoyDelayReload(), 4u);
	ASSERT_TRUE("ground joy delay blocks nonzero", PlayerGroundJoyDelayBlocksInput(1u));
	ASSERT_TRUE("ground joy delay zero does not block", !PlayerGroundJoyDelayBlocksInput(0u));
}

static void TestSingleFlapMatchesRomAndDoesNotRepeat(void)
{
 PreparePlayerForInputTest(0xFFu);
 W8(GameObjectState,State_Normal);W8(ObjectBirdLevelAndType,3u);
 W8(GameObjectInAir,1u);W8(GameObjectYVelocityLo,0);W8(GameObjectYVelocityHi,0);
 InputState input={0xFFu,0u,0x80u,0xFFu};Platform_SetInput(&input);
 NmiProcessNormalGame();ProcessPlayerInput(0);
 ASSERT_EQ_U8("ROM player flap fractional velocity",R8(GameObjectYVelocityLo),0x24u);
 ASSERT_EQ_U8("ROM player flap signed velocity",R8(GameObjectYVelocityHi),0xFEu);
 for(u8 frame=0;frame<20;frame++){NmiProcessNormalGame();ProcessPlayerInput(0);}
 ASSERT_EQ_U8("held flap does not add lift",R8(GameObjectYVelocityLo),0x24u);
 ASSERT_EQ_U8("held flap retains signed velocity",R8(GameObjectYVelocityHi),0xFEu);
 ASSERT_EQ_U16("ROM gravity after one flap",ApplyGravityAndClampYVelocity(0x24u,0xFEu,0x26u,4u,0xFCu),0xFE4Au);
 input.p0_fire=0x80;Platform_SetInput(&input);NmiProcessNormalGame();NmiProcessNormalGame();ProcessPlayerInput(0);
 input.p0_fire=0;Platform_SetInput(&input);NmiProcessNormalGame();ProcessPlayerInput(0);
 ASSERT_EQ_U8("second press adds one impulse low",R8(GameObjectYVelocityLo),0x48u);
 ASSERT_EQ_U8("second press adds one impulse high",R8(GameObjectYVelocityHi),0xFCu);
 W8(GameObjectState,State_TrollHasBird);ASSERT_TRUE("troll blocks flap",!ApplyBirdFlapPhysics(0));
 ASSERT_EQ_U8("troll flap leaves velocity",R8(GameObjectYVelocityLo),0x48u);
}

static void TestSkidSameDirectionNoCancel(void)
{
	PreparePlayerForInputTest(0x7Fu); /* P0 right active-low. */
	W8(GameObjectXVelocity, 0xFDu);
	W8(GameObjectSkidDirection, Direction_Left);
	W8(GameObjectFootstepAnimIndex, SKID_ANIMATION_FRAME);
	ProcessPlayerInput(0u);
	ASSERT_EQ_U8("right input during left skid keeps x velocity", R8(GameObjectXVelocity), 0xFDu);
	ASSERT_EQ_U8("right input during left skid keeps skid", R8(GameObjectSkidDirection), Direction_Left);
	ASSERT_EQ_U8("right input during left skid keeps y", R8(GameObjectYCoordHi), 0x80u);

	PreparePlayerForInputTest(0xBFu); /* P0 left active-low. */
	W8(GameObjectXVelocity, 0x03u);
	W8(GameObjectSkidDirection, Direction_Right);
	W8(GameObjectFootstepAnimIndex, SKID_ANIMATION_FRAME);
	ProcessPlayerInput(0u);
	ASSERT_EQ_U8("left input during right skid keeps x velocity", R8(GameObjectXVelocity), 0x03u);
	ASSERT_EQ_U8("left input during right skid keeps skid", R8(GameObjectSkidDirection), Direction_Right);
	ASSERT_EQ_U8("left input during right skid keeps y", R8(GameObjectYCoordHi), 0x80u);
}

static void TestBirdPlatformSemanticHelpers(void)
{
	ASSERT_TRUE("landing collision top flag", BirdCollisionIsLanding(0x80u));
	ASSERT_TRUE("nonlanding collision no top flag", !BirdCollisionIsLanding(0x08u));
	ASSERT_TRUE("left side collision flag", BirdCollisionHitsLeftSide(0x01u));
	ASSERT_TRUE("right side collision flag", BirdCollisionHitsRightSide(0x08u));
	ASSERT_TRUE("vertical side collision flag bit 1", BirdCollisionHitsVerticalSide(0x02u));
	ASSERT_TRUE("vertical side collision flag bit 2", BirdCollisionHitsVerticalSide(0x04u));
	ASSERT_TRUE("side collision needs shallow check left", BirdCollisionNeedsShallowCheck(0x01u));
	ASSERT_TRUE("side collision needs shallow check right", BirdCollisionNeedsShallowCheck(0x08u));
	ASSERT_TRUE("top collision skips shallow check", !BirdCollisionNeedsShallowCheck(0x80u));
	ASSERT_TRUE("skip platform below threshold", BirdShouldSkipPlatformAfterSideCollision(0x91u));
	ASSERT_TRUE("no skip platform at threshold", !BirdShouldSkipPlatformAfterSideCollision(0x92u));
	ASSERT_EQ_U8("grounded edge reverse collision", GetGroundedBirdEdgeReverseCollision(), 0x08u);
	ASSERT_EQ_U8("bird landing frame", GetBirdLandingAnimationFrame(), 0x02u);
	ASSERT_EQ_U8("bird landing bounce lo", GetBirdPlatformBounceLandingVelocityLo(), 0x80u);
	ASSERT_EQ_U8("bird landing bounce hi", GetBirdPlatformBounceLandingVelocityHi(), 0xFFu);
	ASSERT_EQ_U8("bird vertical bounce lo", GetBirdPlatformBounceVerticalVelocityLo(), 0x50u);
	ASSERT_EQ_U8("bird vertical bounce hi", GetBirdPlatformBounceVerticalVelocityHi(), 0x00u);
	ASSERT_EQ_U8("hit bird timer bounder", GetHitBirdPlatformTimerResetValue(0u), AITimerDistantPassive_Or_ApproachAggressive_ByType[0]);
	ASSERT_EQ_U8("hit bird timer hunter", GetHitBirdPlatformTimerResetValue(1u), AITimerDistantPassive_Or_ApproachAggressive_ByType[1]);
	ASSERT_EQ_U8("hit bird timer shadow", GetHitBirdPlatformTimerResetValue(2u), AITimerDistantPassive_Or_ApproachAggressive_ByType[2]);
	ASSERT_EQ_U8("hit bird timer invalid", GetHitBirdPlatformTimerResetValue(0x80u), 0xFFu);
}


static void TestRomCeilingInteraction(void)
{
	ColdInit();W8(PlatformPresentBitmask,0x7Fu);
	W8(GameObjectState,State_Normal);W8(GameObjectInAir,1u);
	W8(GameObjectXCoordHi,0x60u);W8(GameObjectYCoordHi,0u);
	W8(GameObjectYVelocityHi,0xFEu);W8(GameObjectYVelocityLo,0u);
	ProcessBirdPlatformInteraction(0u);
	ASSERT_EQ_U8("ROM ceiling interaction complements high without carry",R8(GameObjectYVelocityHi),0x01u);
	ASSERT_EQ_U8("ROM ceiling interaction zero fraction",R8(GameObjectYVelocityLo),0u);
	W8(GameObjectYVelocityHi,0xFEu);W8(GameObjectYVelocityLo,0x80u);
	ProcessBirdPlatformInteraction(0u);
	ASSERT_EQ_U8("ROM ceiling interaction fractional high",R8(GameObjectYVelocityHi),0x01u);
	ASSERT_EQ_U8("ROM ceiling interaction fractional low",R8(GameObjectYVelocityLo),0x80u);
}

static void TestEggPhysicsCollisionSemanticHelpers(void)
{
	ASSERT_TRUE("egg landing collision flag", EggCollisionIsLanding(0x80u));
	ASSERT_TRUE("egg no landing collision flag", !EggCollisionIsLanding(0x08u));
	ASSERT_TRUE("egg left-side collision flag", EggCollisionHitsLeftSide(0x01u));
	ASSERT_TRUE("egg right-side collision flag", EggCollisionHitsRightSide(0x08u));
	ASSERT_TRUE("egg vertical-side collision flag bit 1", EggCollisionHitsVerticalSide(0x02u));
	ASSERT_TRUE("egg vertical-side collision flag bit 2", EggCollisionHitsVerticalSide(0x04u));
	ASSERT_TRUE("egg nonvertical-side collision flag", !EggCollisionHitsVerticalSide(0x09u));
	ASSERT_EQ_U8("egg landing velocity threshold", GetEggLandingVelocityThresholdLo(), 0x28u);
	ASSERT_TRUE("egg settled landing low threshold", EggLandingVelocityIsSettled(0u, 0u, 0x27u));
	ASSERT_TRUE("egg unsettled landing equal threshold", !EggLandingVelocityIsSettled(0u, 0u, 0x28u));
	ASSERT_TRUE("egg unsettled landing x velocity", !EggLandingVelocityIsSettled(0u, 1u, 0x20u));
	ASSERT_TRUE("egg unsettled landing y hi", !EggLandingVelocityIsSettled(1u, 0u, 0x20u));
	ASSERT_EQ_U16("egg top bounce halves downward", GetEggTopBounceVelocity(0x00u, 0x01u), 0xFF80u);
	ASSERT_EQ_U16("egg top bounce halves subpixel", GetEggTopBounceVelocity(0x80u, 0x00u), 0xFFC0u);
	ASSERT_TRUE("egg vertical side reverses upward", EggVerticalSideBounceReversesY(0xFFu));
	ASSERT_TRUE("egg vertical side downward unchanged flag", !EggVerticalSideBounceReversesY(0x01u));
	ASSERT_EQ_U16("egg vertical side negates upward", GetEggVerticalSideBounceVelocity(0x80u, 0xFFu), 0x0080u);
	ASSERT_EQ_U16("egg vertical side keeps downward", GetEggVerticalSideBounceVelocity(0x40u, 0x00u), 0x0040u);
	ASSERT_EQ_U8("egg x decel right", DecelerateEggXVelocityValue(0x03u), 0x02u);
	ASSERT_EQ_U8("egg x decel left", DecelerateEggXVelocityValue(0xFDu), 0xFEu);
	ASSERT_EQ_U8("egg x decel zero wraps", DecelerateEggXVelocityValue(0x00u), 0xFFu);
	ASSERT_EQ_U8("egg left-side reverses rightward", GetEggLeftSideBounceXVelocity(0x03u), 0xFDu);
	ASSERT_EQ_U8("egg left-side leaves leftward", GetEggLeftSideBounceXVelocity(0xFDu), 0xFDu);
	ASSERT_EQ_U8("egg right-side reverses leftward", GetEggRightSideBounceXVelocity(0xFDu), 0x03u);
	ASSERT_EQ_U8("egg right-side leaves rightward", GetEggRightSideBounceXVelocity(0x03u), 0x03u);
}

static void TestPlatformCollisionSelectionSemanticHelpers(void)
{
	ASSERT_EQ_U8("egg platform collision point", GetEggPlatformCollisionPoint(), 0x04u);
	ASSERT_EQ_U8("bird normal platform collision point", GetBirdPlatformCollisionPoint(0u), 0x00u);
	ASSERT_EQ_U8("bird skid platform collision point", GetBirdPlatformCollisionPoint(Direction_Left), 0x0Au);
	ASSERT_EQ_U8("shallow p0 collision point", GetShallowPlatformCollisionPoint(0u), 0x02u);
	ASSERT_EQ_U8("shallow p1 collision point", GetShallowPlatformCollisionPoint(1u), 0x08u);
	ASSERT_EQ_U8("pterry platform collision point", GetPterryPlatformCollisionPoint(), 0x06u);
	ASSERT_EQ_U8("collision point x offset", GetPlatformCollisionPointXOffset(0x04u), PlatformCollisionCheckPointXLUT[0x04u]);
	ASSERT_EQ_U8("collision point y offset", GetPlatformCollisionPointYOffset(0x04u), PlatformCollisionCheckPointYLUT[0x04u]);
	ASSERT_EQ_U8("collision point x", GetPlatformCollisionPointX(0x04u, 0x20u), (u8)(PlatformCollisionCheckPointXLUT[0x04u] + 0x20u));
	ASSERT_EQ_U8("collision point y", GetPlatformCollisionPointY(0x04u, 0x20u), (u8)(PlatformCollisionCheckPointYLUT[0x04u] + 0x20u));
	ASSERT_EQ_U8("edge check x", GetPlatformEdgeCheckX(0x04u, 0x20u), GetPlatformCollisionPointX(0x04u, 0x20u));
	ASSERT_EQ_U8("edge check y adds one", GetPlatformEdgeCheckY(0x04u, 0x20u), (u8)(GetPlatformCollisionPointY(0x04u, 0x20u) + 1u));

	ASSERT_TRUE("left velocity marks shallow bridge", MovingLeftForShallowBridgeCollision(0x80u));
	ASSERT_TRUE("right velocity not shallow bridge", !MovingLeftForShallowBridgeCollision(0x01u));
	ASSERT_TRUE("bird shallow bridge hit", BirdShallowBridgeCollisionApplies(0xABu, 0x62u, 0x80u));
	ASSERT_TRUE("bird shallow excludes aa", !BirdShallowBridgeCollisionApplies(0xAAu, 0x62u, 0x80u));
	ASSERT_TRUE("bird shallow excludes right edge", !BirdShallowBridgeCollisionApplies(0xB0u, 0x62u, 0x80u));
	ASSERT_TRUE("bird shallow excludes lower y edge", !BirdShallowBridgeCollisionApplies(0xABu, 0x66u, 0x80u));
	ASSERT_TRUE("bird shallow excludes right movement", !BirdShallowBridgeCollisionApplies(0xABu, 0x62u, 0x01u));
	ASSERT_TRUE("pterry shallow includes aa", PterryShallowBridgeCollisionApplies(0xAAu, 0x66u, 0x80u));
	ASSERT_TRUE("pterry shallow excludes ad", !PterryShallowBridgeCollisionApplies(0xADu, 0x66u, 0x80u));
	ASSERT_EQ_U8("shallow bridge flag", GetShallowBridgeCollisionFlag(), 0x02u);
	ASSERT_EQ_U8("shallow bridge x", GetShallowBridgeCollisionX(), 0xAAu);
	ASSERT_EQ_U8("shallow bridge y", GetShallowBridgeCollisionY(), 0x73u);

	ASSERT_TRUE("platform edge x in bounds", PlatformEdgeXInBounds(0x13u, 0x1Du, 0x10u, 0x20u));
	ASSERT_TRUE("platform edge x left out", !PlatformEdgeXInBounds(0x12u, 0x1Du, 0x10u, 0x20u));
	ASSERT_TRUE("platform edge x right out", !PlatformEdgeXInBounds(0x13u, 0x1Eu, 0x10u, 0x20u));
	ASSERT_EQ_U8("lava bridge edge y", GetLavaBridgeEdgeCheckY(), 0xB0u);
	ASSERT_EQ_U8("lava bridge right edge", GetLavaBridgeRightEdge(0x20u), 0xC0u);
	ASSERT_TRUE("lava bridge edge in bounds", LavaBridgeEdgeXInBounds(0x21u, 0xBFu, 0x20u));
	ASSERT_TRUE("lava bridge point blocked", !LavaBridgeEdgeXInBounds(0x20u, 0xBFu, 0x20u));
	ASSERT_TRUE("lava bridge object blocked", !LavaBridgeEdgeXInBounds(0x21u, 0xC0u, 0x20u));
}

static void TestPlatformEdgeCheckSideEffects(void)
{
	ResetBareGameplayState();
	W8(PlatformPresentBitmask, 0x40u);
	W8(GameObjectXCoordHi, 0x60u);
	W8(GameObjectYCoordHi, (u8)(PlatformYTop[0] - GetPlatformCollisionPointYOffset(GetEggPlatformCollisionPoint()) - 1u));
	PerformPlatformEdgeCheck(0u, GetEggPlatformCollisionPoint());
	ASSERT_EQ_U8("platform edge temp60 hit", R8(Temp60), 1u);
	ASSERT_EQ_U8("platform edge temp61 y", R8(Temp61), PlatformYTop[0]);
	ASSERT_EQ_U8("platform edge temp62 x", R8(Temp62), GetPlatformEdgeCheckX(GetEggPlatformCollisionPoint(), 0x60u));

	ResetBareGameplayState();
	W8(PlatformPresentBitmask, 0u);
	W8(BridgeBurningWidth, 0x20u);
	W8(GameObjectXCoordHi, 0x80u);
	W8(GameObjectYCoordHi, (u8)(GetLavaBridgeEdgeCheckY() - GetPlatformCollisionPointYOffset(GetEggPlatformCollisionPoint()) - 1u));
	PerformPlatformEdgeCheck(0u, GetEggPlatformCollisionPoint());
	ASSERT_EQ_U8("lava bridge edge temp60 hit", R8(Temp60), 1u);

	ResetBareGameplayState();
	W8(GameObjectXCoordHi, 0xABu);
	W8(GameObjectYCoordHi, 0x62u);
	W8(GameObjectXVelocity, 0x80u);
	ASSERT_EQ_U8("bird shallow bridge return", CheckForShallowPlatformCollision(0u), GetShallowBridgeCollisionFlag());
	ASSERT_EQ_U8("bird shallow bridge x side effect", R8(Temp65), GetShallowBridgeCollisionX());
	ASSERT_EQ_U8("bird shallow bridge y side effect", R8(Temp66), GetShallowBridgeCollisionY());

	ResetBareGameplayState();
	W8(GameObjectXCoordHi + 0x0Au, 0xAAu);
	W8(GameObjectYCoordHi + 0x0Au, 0x66u);
	W8(GameObjectXVelocity + 0x0Au, 0x80u);
	ASSERT_EQ_U8("pterry shallow bridge return", CheckPterryPlatformCollision(0x0Au), GetShallowBridgeCollisionFlag());
	ASSERT_EQ_U8("pterry shallow bridge x side effect", R8(Temp65), GetShallowBridgeCollisionX());
	ASSERT_EQ_U8("pterry shallow bridge y side effect", R8(Temp66), GetShallowBridgeCollisionY());
}

static void TestScoreBcdAndBonusBoundary(void)
{
	ColdInit();
	W8(DemoMode, 0u);
	W8(P0Lives, 0x04u);
	W8(P0ExtraLifeScore, 0x00u);
	W8(P0ExtraLifeScore + 1u, 0x01u);
	W8(P0Score, 0x00u);
	W8(P0Score + 1u, 0x79u);
	W8(P0Score + 2u, 0x50u);
	W8(Temp61ScoreAdd, 0x00u);
	W8(Temp62ScoreAdd, 0x50u);
	UpdatePlayerScoreAndBonus(0u);
	ASSERT_EQ_U8("BCD score high", R8(P0Score), 0x00u);
	ASSERT_EQ_U8("BCD score mid", R8(P0Score + 1u), 0x80u);
	ASSERT_EQ_U8("BCD score low", R8(P0Score + 2u), 0x00u);
	ASSERT_EQ_U8("bonus life awarded at threshold", R8(P0Lives), 0x05u);
}


static void TestScoreSemanticHelpers(void)
{
	u8 carry = 0u;
	ASSERT_EQ_U8("score bcd simple", AddScoreBcdByte(0x12u, 0x34u, 0u, &carry), 0x46u);
	ASSERT_EQ_U8("score bcd simple carry", carry, 0u);
	ASSERT_EQ_U8("score bcd low adjust", AddScoreBcdByte(0x09u, 0x01u, 0u, &carry), 0x10u);
	ASSERT_EQ_U8("score bcd low adjust carry", carry, 0u);
	ASSERT_EQ_U8("score bcd carry out", AddScoreBcdByte(0x99u, 0x01u, 0u, &carry), 0x00u);
	ASSERT_EQ_U8("score bcd carry set", carry, 1u);
	ASSERT_EQ_U8("score bcd carry in", AddScoreBcdByte(0x00u, 0x00u, 1u, &carry), 0x01u);
	ASSERT_EQ_U8("score bcd carry in clear", carry, 0u);

	ASSERT_EQ_U8("killed bounder score hi", GetKilledEnemyScoreHi(0u), 0x00u);
	ASSERT_EQ_U8("killed bounder score lo", GetKilledEnemyScoreLo(0u), 0x50u);
	ASSERT_EQ_U8("killed hunter score hi", GetKilledEnemyScoreHi(1u), 0x01u);
	ASSERT_EQ_U8("killed hunter score lo", GetKilledEnemyScoreLo(1u), 0x00u);
	ASSERT_EQ_U8("killed shadow score hi", GetKilledEnemyScoreHi(2u), 0x01u);
	ASSERT_EQ_U8("killed shadow score lo", GetKilledEnemyScoreLo(2u), 0x50u);
	ASSERT_EQ_U8("killed unknown score hi", GetKilledEnemyScoreHi(4u), 0x00u);
	ASSERT_EQ_U8("killed unknown score lo", GetKilledEnemyScoreLo(4u), 0x05u);

	ASSERT_EQ_U8("standing rider popup", GetStandingRiderPickupScorePopupValue(), 0x04u);
	ASSERT_EQ_U8("standing rider score hi", GetStandingRiderPickupScoreHi(), 0x00u);
	ASSERT_EQ_U8("standing rider score lo", GetStandingRiderPickupScoreLo(), 0x50u);
	ASSERT_EQ_U8("egg pickup level index 0", GetEggPickupScoreLevelIndex(0u), 0u);
	ASSERT_EQ_U8("egg pickup level index clamp", GetEggPickupScoreLevelIndex(0x80u), 3u);
	ASSERT_EQ_U8("egg pickup popup raw", GetEggPickupScorePopupValue(0x80u), 0x80u);
	ASSERT_EQ_U8("egg pickup next level", GetNextEggPickupPointLevel(1u), NextEggPointLevelLUT[1]);
	ASSERT_EQ_U8("egg pickup next level clamp", GetNextEggPickupPointLevel(0x80u), NextEggPointLevelLUT[3]);
	ASSERT_EQ_U8("egg pickup score hi level 2", GetEggPickupScoreHi(2u), EggPointLevelScoreHiLUT[2]);
	ASSERT_EQ_U8("egg pickup score lo level 2", GetEggPickupScoreLo(2u), EggPointLevelScoreLoLUT[2]);
	ASSERT_EQ_U8("egg pickup score hi clamp", GetEggPickupScoreHi(0x80u), EggPointLevelScoreHiLUT[3]);
	ASSERT_EQ_U8("egg pickup score lo clamp", GetEggPickupScoreLo(0x80u), EggPointLevelScoreLoLUT[3]);
	ASSERT_EQ_U8("pterry defeat score hi", GetPterryDefeatScoreHi(), 0x01u);
	ASSERT_EQ_U8("pterry defeat score lo", GetPterryDefeatScoreLo(), 0x00u);

	ResetBareGameplayState();
	W8(P0EggPointLevel, 0x80u);
	W8(GameObjectState, State_Normal);
	W8(GameObjectAlive, 1u);
	W8(GameObjectState + 0x0Du, EggState_Egg);
	W8(GameObjectDirection + 0x0Du, 0u);
	W8(GameObjectXCoordHi, 0x50u);
	W8(GameObjectYCoordHi, 0x50u);
	W8(GameObjectXCoordHi + 0x0Du, 0x50u);
	W8(GameObjectYCoordHi + 0x0Du, 0x50u);
	W8(EggsPresentCount, 1u);
	W8(EnemyBirdCount, 1u);
	CheckPlayerEggCollision(0u);
	ASSERT_EQ_U8("egg pickup score level clamps helper", R8(P0EggPointLevel), GetNextEggPickupPointLevel(0x80u));
	ASSERT_EQ_U8("egg pickup score hi side effect", R8(Temp61ScoreAdd), GetEggPickupScoreHi(0x80u));
	ASSERT_EQ_U8("egg pickup score lo side effect", R8(Temp62ScoreAdd), GetEggPickupScoreLo(0x80u));
}


static void PrepareHunterRecoveryState(u8 state)
{
	u8 hunter = 2u;
	u8 rider = 0x0Du;

	ResetBareGameplayState();
	W8(GameObjectState + hunter, state);
	W8(GameObjectAlive + hunter, 0u);
	W8(GameObjectPreyIndex + hunter, rider);
	W8(GameObjectHunterIndex + rider, hunter);
	W8(GameObjectState + rider, EggState_StandingRider);
	W8(EggsPresentCount, 1u);
	W8(ObjectBirdLevelAndType + hunter, 1u);
	W8(GameObjectDirection + hunter, Direction_Right);
	W8(GameObjectXCoordHi + hunter, 0x50u);
	W8(GameObjectYCoordHi + hunter, 0x50u);
	W8(GameObjectXCoordHi + rider, 0x54u);
	W8(GameObjectYCoordHi + rider, 0x58u);
	W8(GameObjectInAir + hunter, 1u);
	W8(GameObjectEventTimer1 + hunter, 1u);
	W8(GameObjectTimerResetValue + hunter, 0u);
	W8(GameObjectAnimationFrame + hunter, 1u);
	W8(GameObjectAITimerLo + hunter, 1u);
	W8(GameObjectAITimerHi + hunter, 1u);
}

static void TestHunterRecoveryHelperConstants(void)
{
	ASSERT_EQ_U8("hunter rider y offset", GetHunterRiderYOffset(), 0x06u);
	ASSERT_EQ_U8("hunter event timer reload", GetHunterSlideEventTimerReload(), 0x0Au);
	ASSERT_EQ_U8("hunter charge timer reload", GetHunterSlideChargeTimerReload(), 0x04u);
	ASSERT_EQ_U8("hunter close x threshold", GetHunterSlideCloseXThreshold(), 0x03u);
	ASSERT_TRUE("hunter vertical aligned exact", HunterIsVerticallyAlignedWithRider(0x52u, 0x58u));
	ASSERT_TRUE("hunter vertical aligned below", HunterIsVerticallyAlignedWithRider(0x51u, 0x58u));
	ASSERT_TRUE("hunter vertical aligned fails above", !HunterIsVerticallyAlignedWithRider(0x53u, 0x58u));
	ASSERT_TRUE("hunter close x left", HunterIsCloseEnoughToPrepareSlide(0x53u, 0x54u));
	ASSERT_TRUE("hunter close x right", HunterIsCloseEnoughToPrepareSlide(0x55u, 0x54u));
	ASSERT_TRUE("hunter close x threshold exclusive", !HunterIsCloseEnoughToPrepareSlide(0x51u, 0x54u));
	ASSERT_EQ_U8("hunter seeking upward yvel hi", GetHunterSeekingUpwardYVelocityHi(), 0xFFu);
	ASSERT_EQ_U8("hunter seeking upward yvel lo minimum", GetHunterSeekingUpwardYVelocityLoMinimum(), 0x80u);
	ASSERT_EQ_U8("hunter seeking downward yvel hi", GetHunterSeekingDownwardYVelocityHi(), 0x01u);
	ASSERT_TRUE("hunter seeking upward negative hi", HunterSeekingYVelocityIsUpward(0xFFu));
	ASSERT_TRUE("hunter seeking upward positive false", !HunterSeekingYVelocityIsUpward(0x01u));
	ASSERT_TRUE("hunter seeking upward lo clamp needed", HunterSeekingYVelocityLoNeedsUpwardClamp(0x20u));
	ASSERT_TRUE("hunter seeking upward lo clamp already high", !HunterSeekingYVelocityLoNeedsUpwardClamp(0x80u));
}

static void TestHunterSeekingRiderVelocityAndPrepareSlide(void)
{
	u8 hunter = 2u;
	u8 rider = 0x0Du;

	PrepareHunterRecoveryState(State_BirdSeekingRider);
	W8(GameObjectDirection + hunter, Direction_Left);
	W8(GameObjectXVelocity + hunter, 0u);
	W8(GameObjectYVelocityHi + hunter, 0x02u);
	W8(GameObjectYVelocityLo + hunter, 0x00u);
	W8(GameObjectXCoordHi + hunter, 0x53u);
	W8(GameObjectXCoordHi + rider, 0x54u);
	AutoPilotBirdLogic(hunter);
	ASSERT_EQ_U8("hunter seeking normalizes left velocity", R8(GameObjectXVelocity + hunter), 0xFEu);
	ASSERT_EQ_U8("hunter seeking clamps downward y velocity", R8(GameObjectYVelocityHi + hunter), 0x01u);
	ASSERT_EQ_U8("hunter seeking enters prepare-slide state", R8(GameObjectState + hunter), State_BirdPrepareSlideForRider);
	ASSERT_EQ_U8("hunter prepare-slide event timer is decremented by shared autopilot", R8(GameObjectEventTimer1 + hunter), (u8)(GetHunterSlideEventTimerReload() - 1u));

	PrepareHunterRecoveryState(State_BirdSeekingRider);
	W8(GameObjectDirection + hunter, Direction_Right);
	W8(GameObjectXVelocity + hunter, Direction_Right);
	W8(GameObjectYVelocityHi + hunter, 0xFFu);
	W8(GameObjectYVelocityLo + hunter, 0x20u);
	W8(GameObjectXCoordHi + hunter, 0x30u);
	W8(GameObjectXCoordHi + rider, 0x40u);
	AutoPilotBirdLogic(hunter);
	ASSERT_EQ_U8("hunter seeking keeps matching right velocity", R8(GameObjectXVelocity + hunter), Direction_Right);
	ASSERT_EQ_U8("hunter seeking clamps upward y velocity hi", R8(GameObjectYVelocityHi + hunter), 0xFFu);
	ASSERT_EQ_U8("hunter seeking clamps upward y velocity lo", R8(GameObjectYVelocityLo + hunter), 0x80u);
	ASSERT_EQ_U8("hunter seeking remains seeking when not close", R8(GameObjectState + hunter), State_BirdSeekingRider);
}

static void TestHunterPrepareSlideInitiateAndFail(void)
{
	u8 hunter = 2u;
	u8 rider = 0x0Du;

	PrepareHunterRecoveryState(State_BirdPrepareSlideForRider);
	W8(GameObjectInAir + hunter, 0u);
	W8(GameObjectXVelocity + hunter, Direction_Right);
	W8(GameObjectYCoordHi + hunter, 0x50u);
	W8(GameObjectYCoordHi + rider, 0x58u);
	AutoPilotBirdLogic(hunter);
	ASSERT_EQ_U8("hunter prepare-slide starts slide", R8(GameObjectState + hunter), State_BirdSlidingToRider);
	ASSERT_EQ_U8("hunter slide skid direction", R8(GameObjectSkidDirection + hunter), Direction_Right);
	ASSERT_EQ_U8("hunter slide y bumped down", R8(GameObjectYCoordHi + hunter), 0x51u);
	ASSERT_EQ_U8("hunter slide charge timer", R8(GameObjectChargingTimer + hunter), GetHunterSlideChargeTimerReload());
	ASSERT_EQ_U8("hunter slide event timer preserved by skid return", R8(GameObjectEventTimer1 + hunter), GetHunterSlideEventTimerReload());

	PrepareHunterRecoveryState(State_BirdPrepareSlideForRider);
	W8(GameObjectDirection + hunter, Direction_Right);
	W8(GameObjectYCoordHi + hunter, 0x60u);
	W8(GameObjectYCoordHi + rider, 0x58u);
	AutoPilotBirdLogic(hunter);
	ASSERT_EQ_U8("hunter prepare-slide fail returns to seeking", R8(GameObjectState + hunter), State_BirdSeekingRider);
	ASSERT_EQ_U8("hunter prepare-slide fail reverses direction", R8(GameObjectDirection + hunter), Direction_Left);
	ASSERT_EQ_U8("hunter prepare-slide fail clears event timer", R8(GameObjectEventTimer1 + hunter), 0x00u);
	ASSERT_EQ_U8("hunter prepare-slide fail clears timer reset", R8(GameObjectTimerResetValue + hunter), 0x00u);
}

static void TestHunterSlidingRetryFinalApproachAndPickup(void)
{
	u8 hunter = 2u;
	u8 rider = 0x0Du;

	PrepareHunterRecoveryState(State_BirdSlidingToRider);
	W8(GameObjectInAir + hunter, 0u);
	W8(GameObjectSkidDirection + hunter, Direction_Right);
	W8(GameObjectXVelocity + hunter, Direction_Right);
	W8(GameObjectXCoordHi + hunter, 0x50u);
	W8(GameObjectXCoordHi + rider, 0x54u);
	W8(GameObjectYCoordHi + hunter, 0x51u);
	W8(GameObjectYCoordHi + rider, 0x58u);
	AutoPilotBirdLogic(hunter);
	ASSERT_EQ_U8("hunter slide keeps state while skid active", R8(GameObjectState + hunter), State_BirdSlidingToRider);
	ASSERT_EQ_U8("hunter slide keeps event timer during skid return", R8(GameObjectEventTimer1 + hunter), GetHunterSlideEventTimerReload());

	PrepareHunterRecoveryState(State_BirdSlidingToRider);
	W8(GameObjectSkidDirection + hunter, 0u);
	W8(GameObjectDirection + hunter, Direction_Right);
	W8(GameObjectXCoordHi + hunter, 0x50u);
	W8(GameObjectXCoordHi + rider, 0x54u);
	W8(GameObjectYCoordHi + hunter, 0x51u);
	W8(GameObjectYCoordHi + rider, 0x58u);
	AutoPilotBirdLogic(hunter);
	ASSERT_EQ_U8("hunter slide without skid enters final approach", R8(GameObjectState + hunter), State_BirdFinalApproachToRider);
	ASSERT_EQ_U8("hunter final approach reverses direction", R8(GameObjectDirection + hunter), Direction_Left);
	ASSERT_EQ_U8("hunter final approach x velocity", R8(GameObjectXVelocity + hunter), Direction_Left);
	ASSERT_EQ_U8("hunter final approach event timer decremented", R8(GameObjectEventTimer1 + hunter), (u8)(GetHunterSlideEventTimerReload() - 1u));

	PrepareHunterRecoveryState(State_BirdSlidingToRider);
	W8(GameObjectSkidDirection + hunter, Direction_Right);
	W8(GameObjectXCoordHi + hunter, 0x54u);
	W8(GameObjectXCoordHi + rider, 0x54u);
	W8(GameObjectYCoordHi + hunter, 0x51u);
	W8(GameObjectYCoordHi + rider, 0x58u);
	AutoPilotBirdLogic(hunter);
	ASSERT_EQ_U8("hunter slide pickup prey cleared", R8(GameObjectPreyIndex + hunter), 0xFFu);
	ASSERT_EQ_U8("hunter slide pickup alive", R8(GameObjectAlive + hunter), 1u);
	ASSERT_EQ_U8("hunter slide pickup normal state", R8(GameObjectState + hunter), State_Normal);
	ASSERT_EQ_U8("hunter slide pickup rider removed", R8(GameObjectState + rider), State_Dead);
	ASSERT_EQ_U8("hunter slide pickup decrements eggs", R8(EggsPresentCount), 0u);
	ASSERT_EQ_U8("hunter slide pickup stops x velocity", R8(GameObjectXVelocity + hunter), 0u);
}

static void TestHunterFinalApproachAndVerticalFail(void)
{
	u8 hunter = 2u;
	u8 rider = 0x0Du;

	PrepareHunterRecoveryState(State_BirdFinalApproachToRider);
	W8(GameObjectDirection + hunter, Direction_Left);
	W8(GameObjectXCoordHi + hunter, 0x50u);
	W8(GameObjectXCoordHi + rider, 0x54u);
	W8(GameObjectYCoordHi + hunter, 0x51u);
	W8(GameObjectYCoordHi + rider, 0x58u);
	AutoPilotBirdLogic(hunter);
	ASSERT_EQ_U8("hunter final approach remains until x match", R8(GameObjectState + hunter), State_BirdFinalApproachToRider);
	ASSERT_EQ_U8("hunter final approach sets x velocity", R8(GameObjectXVelocity + hunter), Direction_Left);
	ASSERT_EQ_U8("hunter final approach event timer decremented", R8(GameObjectEventTimer1 + hunter), (u8)(GetHunterSlideEventTimerReload() - 1u));
	ASSERT_EQ_U8("hunter final approach rider still present", R8(GameObjectState + rider), EggState_StandingRider);

	PrepareHunterRecoveryState(State_BirdFinalApproachToRider);
	W8(GameObjectDirection + hunter, Direction_Left);
	W8(GameObjectXCoordHi + hunter, 0x54u);
	W8(GameObjectXCoordHi + rider, 0x54u);
	W8(GameObjectYCoordHi + hunter, 0x51u);
	W8(GameObjectYCoordHi + rider, 0x58u);
	AutoPilotBirdLogic(hunter);
	ASSERT_EQ_U8("hunter final pickup rider removed", R8(GameObjectState + rider), State_Dead);
	ASSERT_EQ_U8("hunter final pickup eggs decremented", R8(EggsPresentCount), 0u);
	ASSERT_EQ_U8("hunter final pickup normal state", R8(GameObjectState + hunter), State_Normal);

	PrepareHunterRecoveryState(State_BirdSlidingToRider);
	W8(GameObjectDirection + hunter, Direction_Right);
	W8(GameObjectYCoordHi + hunter, 0x60u);
	W8(GameObjectYCoordHi + rider, 0x58u);
	AutoPilotBirdLogic(hunter);
	ASSERT_EQ_U8("hunter slide vertical fail returns to seeking", R8(GameObjectState + hunter), State_BirdSeekingRider);
	ASSERT_EQ_U8("hunter slide vertical fail reverses direction", R8(GameObjectDirection + hunter), Direction_Left);
}


static u8 screen_x_from_7800_for_test(u8 x)
{
	return (x >= 0x20u) ? (u8)(x - 0x20u) : 0u;
}


static void TestMode13SpawnPresentationAndScorePopups(void)
{
	JoustViewFrame frame;

	ASSERT_EQ_U8("score popup 250 variant", JoustView_GetScorePopupVariant(0xB3u), 0u);
	ASSERT_EQ_U8("score popup 500 egg variant", JoustView_GetScorePopupVariant(0xB7u), 1u);
	ASSERT_EQ_U8("score popup 750 variant", JoustView_GetScorePopupVariant(0xBBu), 2u);
	ASSERT_EQ_U8("score popup 1000 variant", JoustView_GetScorePopupVariant(0xBFu), 3u);
	ASSERT_EQ_U8("score popup 500 rider variant", JoustView_GetScorePopupVariant(0xC3u), 4u);
	ASSERT_EQ_U8("score popup 3000 variant", JoustView_GetScorePopupVariant(0xC7u), 5u);
	ASSERT_EQ_U8("unknown score popup falls back", JoustView_GetScorePopupVariant(0x00u), 0u);

	ResetBareGameplayState();
	W8(GameObjectState + 2u, State_Born2);
	W8(GameObjectAlive + 2u, 1u);
	W8(ScorePopup_ActiveTimerBase, 1u);
	W8(ScorePopup_CharDataLoBase, 0xC7u);
	W8(ScorePopup_XCoordBase, 0x40u);
	W8(ScorePopup_ZoneIndexBase, 8u);
	JoustView_BuildMode3LikeFrame(&frame);
	ASSERT_EQ_U8("born2 bird is not emitted at unassigned origin", frame.summary.actor_sprites, 0u);
	ASSERT_EQ_U8("score popup emitted", frame.summary.hud_sprites, 1u);
	ASSERT_EQ_U8("score popup semantic tile", frame.sprites[0].tile_id, (u8)(0xA0u + 5u));
	ASSERT_EQ_U8("score popup width", frame.sprites[0].w, 16u);
}

static void TestPterryRomFrameSelection(void)
{
	JoustViewFrame frame;
	ResetBareGameplayState();
	W8(GameObjectState+10u,PterryState_Normal);
	W8(GameObjectXCoordHi+10u,0x60u);W8(GameObjectYCoordHi+10u,0x70u);
	for(u8 left=0;left<2u;left++)for(u8 anim=0;anim<6u;anim++){
		W8(GameObjectDirection+10u,left?Direction_Left:Direction_Right);
		W8(GameObjectAnimationFrame+10u,anim);
		JoustView_BuildMode3LikeFrame(&frame);
		ASSERT_EQ_U8("one pterry",frame.sprite_count,1u);
		ASSERT_EQ_U8("pterry uses directional ROM frame",frame.sprites[0].tile_id,0x60u+anim+left*6u);
		ASSERT_EQ_U8("pterry original width",frame.sprites[0].w,16u);
		ASSERT_EQ_U8("pterry original origin",frame.sprites[0].x,0x40u);
		ASSERT_EQ_U8("pterry exact directional asset needs no mirror",frame.sprites[0].flags&JoustViewSpriteFlag_FlipX,0u);
	}
}

static void TestMode3LikeViewBuildsTilesAndSprites(void)
{
	JoustViewFrame frame;

	ResetBareGameplayState();
	W8(PlatformPresentBitmask, 0x7Fu);
	for(u8 i = 0u; i < 4u; i++){
		W8(SpawnPlatformDissolved0 + i, 0u);
	}
	W8(GameObjectState + 0u, State_Normal);
	W8(GameObjectAlive + 0u, 1u);
	W8(GameObjectXCoordHi + 0u, 0x46u);
	W8(GameObjectYCoordHi + 0u, 0xA0u);
	W8(GameObjectDirection + 0u, Direction_Right);
	W8(GameObjectAnimationFrame + 0u, 2u);
	W8(GameObjectInAir, 1u);
	W8(BirdObjectPaletteAndWidth + 0u, 0x1Eu);
	W8(RiderObjectPaletteAndWidth + 0u, 0x5Eu);
	W8(HudDisplayStringBuffer, 0x01u);
	W8(HudDisplayStringBuffer + 20u, 0x16u);
	W8(GameObjectState + 0x0Du, EggState_Egg);
	W8(EggX + 0u, 0x60u);
	W8(EggY + 0u, 0x70u);

	JoustView_BuildMode3LikeFrame(&frame);
	ASSERT_EQ_U8("view width", frame.mode_width_pixels, 160u);
	ASSERT_EQ_U8("view columns", frame.tile_columns, 20u);
	ASSERT_EQ_U8("view rows", frame.tile_rows, 24u);
	ASSERT_EQ_U8("view compact score glyph", frame.tiles[21][6], (u8)(JOUST_VIEW_TILE_GLYPH_BASE + 0x01u));
	ASSERT_TRUE("view HUD left border retained", frame.tiles[21][3] == 72u);
	ASSERT_EQ_U8("view inline lives label", frame.tiles[21][12], JOUST_VIEW_TILE_GLYPH_BASE+0x22u);
	ASSERT_EQ_U8("view lava bottom row", frame.tiles[23][0], JoustViewTile_Lava);
	ASSERT_TRUE("view has solid platform tiles", frame.tiles[(PlatformYTop[5] - 16u) >> 3u][screen_x_from_7800_for_test(PlatformXLeftEdge[5]) >> 3u] >= JOUST_VIEW_TILE_ROM_BASE);
	ASSERT_TRUE("view has sprites", frame.sprite_count >= 3u);
	ASSERT_EQ_U8("view actor count", frame.summary.actor_sprites, 3u);
	ASSERT_EQ_U8("view effect count", frame.summary.effect_sprites, 0u);
	ASSERT_EQ_U8("view hud count", frame.summary.hud_sprites, 0u);
	ASSERT_EQ_U8("view first actor index", frame.summary.first_actor_index, 0u);
	ASSERT_EQ_U8("first sprite is highest bird", frame.sprites[0].type, JoustViewSprite_Bird);
	ASSERT_EQ_U8("p0 bird stable sprite id", frame.sprites[0].sprite_id, JoustViewSpriteId_Player0Bird);
	ASSERT_EQ_U8("p0 bird tile id", frame.sprites[0].tile_id, 0x22u);
	ASSERT_EQ_U8("p0 bird priority", frame.sprites[0].priority, JoustViewPriority_Actor);
	ASSERT_EQ_U8("p0 bird bbox x", frame.sprites[0].bbox_x, 2u);
	ASSERT_EQ_U8("p0 bird bbox y", frame.sprites[0].bbox_y, 3u);
	ASSERT_EQ_U8("p0 bird bbox w", frame.sprites[0].bbox_w, 12u);
	ASSERT_EQ_U8("p0 bird bbox h", frame.sprites[0].bbox_h, 10u);
	ASSERT_EQ_U8("p0 bird screen x", frame.sprites[0].x, 0x26u);
	ASSERT_EQ_U8("p0 bird screen y", frame.sprites[0].y, 0x90u);
	ASSERT_EQ_U8("p0 rider stable sprite id", frame.sprites[1].sprite_id, JoustViewSpriteId_Player0Rider);
	ASSERT_EQ_U8("p0 rider priority", frame.sprites[1].priority, JoustViewPriority_Rider);
	ASSERT_EQ_U8("egg stable sprite id", frame.sprites[2].sprite_id, JoustViewSpriteId_Egg);
	ASSERT_EQ_U8("egg priority", frame.sprites[2].priority, JoustViewPriority_ActorBack);
}

static void TestRomCollisionPointsAndRestingEggs(void)
{
	/* ROM labels point one byte apart into these six XY pairs. */
	static const u8 points[6][2]={{8,15},{8,10},{4,5},{16,9},{8,12},{8,14}};
	for(u8 i=0;i<6;i++){
		ASSERT_EQ_U8("ROM collision X byte offset",GetPlatformCollisionPointXOffset(i*2u),points[i][0]);
		ASSERT_EQ_U8("ROM collision Y byte offset",GetPlatformCollisionPointYOffset(i*2u),points[i][1]);
	}
	for(u8 platform=0;platform<7;platform++){
		JoustViewFrame frame;
		ResetBareGameplayState();
		W8(PlatformPresentBitmask,0x40u>>platform);
		W8(EggStateBase,EggState_Egg);
		W8(EggX,(PlatformXLeftEdge[platform]+PlatformXRightEdge[platform])/2u-2u);
		W8(EggY,PlatformYTop[platform]-5u);
		ASSERT_TRUE("egg hits ledge top",SelectEggCollisionPointAndCheck(13u)&0x80u);
		W8(EggY,R8(Temp66));
		JoustView_BuildMode3LikeFrame(&frame);
		ASSERT_EQ_U8("five visible egg rows end at platform surface",frame.sprites[0].y+5u,PlatformYTop[platform]-16u);
	}
}

static void TestRomMessageAlphabetAndRows(void)
{
	JoustViewFrame frame;
	ResetBareGameplayState();
	ResetMessagePending();
	DisplayGameMessage(0u);ManageMessageTimers();
	JoustView_BuildMode3LikeFrame(&frame);
	static const char wave[]="WAVE";
	for(u8 i=0;i<4;i++)ASSERT_EQ_U8("ROM WAVE decodes as English",frame.tiles[4][7u+i],JOUST_VIEW_TILE_GLYPH_BASE+0x17u+wave[i]-'A');
	static const u8 rows[4]={4,7,9,16};
	static const u16 buffers[4]={MessageLine0Buffer,MessageLine1Buffer,MessageLine2Buffer,MessageLine3Buffer};
	for(u8 i=0;i<4;i++){
		W8(MessageLine0Timer+i,1u);W8(buffers[i],0x29u);
	}
	JoustView_BuildMode3LikeFrame(&frame);
	for(u8 i=0;i<4;i++)ASSERT_EQ_U8("message uses original display-list zone",frame.tiles[rows[i]][2],JOUST_VIEW_TILE_GLYPH_BASE+0x17u+'W'-'A');
}

static void TestVisiblePlatformsMatchLandings(void)
{
	JoustViewFrame frame;
	for(u8 platform = 0u; platform < 7u; platform++){
		ResetBareGameplayState();
		W8(PlatformPresentBitmask, (u8)(0x40u >> platform));
		W8(GameObjectState, State_Normal);
		W8(GameObjectInAir, 1u);
		W8(GameObjectXCoordHi, (u8)((PlatformXLeftEdge[platform] + PlatformXRightEdge[platform]) / 2u - 4u));
		W8(GameObjectYCoordHi, (u8)(PlatformYTop[platform] - 15u));
		W8(GameObjectYVelocityHi, 1u);
		ProcessBirdPlatformInteraction(0u);
		ASSERT_EQ_U8("bird lands on each enabled platform", R8(GameObjectInAir), 0u);
		JoustView_BuildMode3LikeFrame(&frame);
		u8 row = (u8)((PlatformYTop[platform] - 16u) >> 3u);
		u8 column = (u8)(screen_x_from_7800_for_test(PlatformXLeftEdge[platform]) >> 3u);
		ASSERT_TRUE("collision mask selects the ROM ledge", frame.tiles[row][column]>=JOUST_VIEW_TILE_ROM_BASE && frame.tiles[row][column]<JOUST_VIEW_TILE_GLYPH_BASE);
		ASSERT_EQ_U8("landed bird feet touch visible ledge", frame.sprites[0].y + 16u, row * 8u);
		for(u8 y = 2u; y < 20u; y++){
			if(y == row || (platform==3u && y==row+1u))continue;
			for(u8 x = 0u; x < JOUST_VIEW_TILE_COLUMNS; x++){
				ASSERT_TRUE("disabled platforms are not drawn", frame.tiles[y][x]<JOUST_VIEW_TILE_ROM_BASE || frame.tiles[y][x]>=JOUST_VIEW_TILE_GLYPH_BASE);
			}
		}
	}
	ResetBareGameplayState();
	W8(BridgeBurningWidth, 0x20u);
	W8(GameObjectState, State_Normal);
	W8(GameObjectInAir, 1u);
	W8(GameObjectXCoordHi, 0x70u);
	W8(GameObjectYCoordHi, 0xA0u);
	ProcessBirdPlatformInteraction(0u);
	ASSERT_EQ_U8("bird lands on lava bridge", R8(GameObjectInAir), 0u);
	JoustView_BuildMode3LikeFrame(&frame);
	ASSERT_TRUE("ROM bridge uses its collision height",frame.tiles[20][8]>=JOUST_VIEW_TILE_ROM_BASE);
	ASSERT_EQ_U8("landed bird feet touch bridge", frame.sprites[0].y + 16u, 160u);
	W8(GameObjectFootstepAnimIndex, 4u);
	W8(GameObjectAnimationFrame, 0u);
	JoustView_BuildMode3LikeFrame(&frame);
	ASSERT_EQ_U8("walking art follows footstep animation", frame.sprites[0].tile_id, 0x27u);
}



static void TestHazardVisualsFollowGameplayState(void)
{
	JoustViewFrame frame;
	ResetBareGameplayState();
	W8(LeftLavaLevelWave2 + 1u, 0xFFu);
	W8(RightLavaLevelWave2 + 1u, 124u);
	for(u8 height = 0u; height < 8u; height++){
		W8(LeftLavaLevelWave2, 0xAFu - height);
		W8(RightLavaLevelWave2, 0xAFu - height);
		JoustView_BuildMode3LikeFrame(&frame);
		ASSERT_EQ_U8("left lava edge reveals original raster height", frame.tiles[22][0], JOUST_VIEW_TILE_LAVA_SURFACE_BASE + height);
		ASSERT_EQ_U8("right lava edge reveals original raster height", frame.tiles[22][19], JOUST_VIEW_TILE_LAVA_SURFACE_BASE + height);
	}
	W8(LeftLavaLevelWave2 + 1u, 160u);
	JoustView_BuildMode3LikeFrame(&frame);
	ASSERT_EQ_U8("disabled lava edge stays offscreen", frame.tiles[22][0], JoustViewTile_Empty);
	W8(BridgeBurningWidth, 0x28u);
	W8(LeftLavaLevelWave3, 0xACu);
	W8(RightLavaLevelWave3, 0xACu);
	W8(LeftLavaLevelWave3 + 1u, 0xFFu);
	W8(RightLavaLevelWave3 + 1u, 124u);
	JoustView_BuildMode3LikeFrame(&frame);
	ASSERT_EQ_U8("retreating bridge does not erase raised left lava", frame.tiles[21][0], JOUST_VIEW_TILE_LAVA_SURFACE_BASE + 3u);
	ASSERT_EQ_U8("retreating bridge does not erase raised right lava", frame.tiles[21][19], JOUST_VIEW_TILE_LAVA_SURFACE_BASE + 3u);
	W8(PlatformPresentBitmask, 0u);
	W8(ESRoutineIndex + 14u, 0x1Cu);
	u8 row = (PlatformYTop[4] - 16u) >> 3u;
	u8 col = screen_x_from_7800_for_test(PlatformXLeftEdge[4]) >> 3u;
	for(u8 phase = 0u; phase < 2u; phase++){
		W8(Platform4XCoordinate, phase);
		JoustView_BuildMode3LikeFrame(&frame);
		ASSERT_TRUE("ROM ledge remains visible during shake",frame.tiles[row][col]>=JOUST_VIEW_TILE_ROM_BASE && frame.tiles[row][col]<JOUST_VIEW_TILE_GLYPH_BASE);
	}
	W8(ESRoutineIndex + 14u, 0x24u);
	W8(PlatformDissolveAnimationFlag0, 1u);
	W8(PlatformDissolveAnimationXCoord0, 48u);
	W8(PlatformDissolveAnimationYCoord0, 80u);
	JoustView_BuildMode3LikeFrame(&frame);
	ASSERT_EQ_U8("collapsed platform disappears", frame.tiles[row][col], JoustViewTile_Empty);
	ASSERT_EQ_U8("collapse particles remain visible", frame.sprites[0].type, JoustViewSprite_PlatformDissolveParticle);
	ASSERT_EQ_U8("collapse particle x", frame.sprites[0].x, 48u);
	ASSERT_EQ_U8("collapse particle y", frame.sprites[0].y, 64u);

	ResetBareGameplayState();
	W8(BridgeBurningWidth, 0x20u);
	W8(ESRoutineIndex+7u,0x08u);
	W8(LeftTopFlameGfxLo + 3u, 0xFFu);
	W8(RightTopFlameGfxLo + 3u, 152u);
	for(u8 phase = 0u; phase < 14u; phase++){
		W8(LeftTopFlameGfxLo, 0x20u + phase * 2u);
		W8(RightTopFlameGfxLo, 0x20u + phase * 2u);
		JoustView_BuildMode3LikeFrame(&frame);
		ASSERT_EQ_U8("both burning bridge edges emit flames", frame.sprite_count, 2u);
		ASSERT_EQ_U8("flame uses original animation frame", frame.sprites[0].tile_id, JOUST_VIEW_SPRITE_FLAME_BASE + phase);
		ASSERT_EQ_U8("left flame retains ROM clipping coordinate", frame.sprites[0].x, 255u);
		ASSERT_EQ_U8("right flame stays at right edge", frame.sprites[1].x, 152u);
		ASSERT_EQ_U8("flame sits on bridge", frame.sprites[0].y, 160u);
	}
	W8(ESRoutineIndex+7u,0u);
	JoustView_BuildMode3LikeFrame(&frame);
	ASSERT_EQ_U8("completed bridge animation extinguishes fire",frame.sprite_count,0u);
	W8(ESRoutineIndex+7u,0xF7u);
	W8(BridgeBurningWidth, 0x1Du);
	JoustView_BuildMode3LikeFrame(&frame);
	ASSERT_EQ_U8("flames hidden until bridge burns", frame.sprite_count, 0u);
}

static void CapturePrioritySprite(void *context,const JoustViewSprite *sprite)
{
 JoustViewFrame *frame=context;
 frame->sprites[frame->sprite_count++]=*sprite;
}
static bool PriorityRoom(void *context){(void)context;return true;}
static void TestCompactHudAndPriority(void)
{
 JoustViewFrame frame;
 ResetBareGameplayState();W8(PlayerCount,1);W8(P0Lives,9);W8(P1Lives,127);
 W8(P0Score,0x12);W8(P0Score+1,0x34);W8(P0Score+2,0x56);
 W8(P1Score,0x65);W8(P1Score+1,0x43);W8(P1Score+2,0x21);UpdateScoreDisplay();
 for(u8 player=0;player<2;player++){
  W8(TimerLo,player*128u);JoustView_BuildMode3LikeFrame(&frame);
  ASSERT_EQ_U8("alternating player label",frame.tiles[21][5],JOUST_VIEW_TILE_GLYPH_BASE+player+2u);
  for(u8 col=0;col<6;col++)ASSERT_EQ_U8("six score digits retain the tens place",frame.tiles[21][6+col],JOUST_VIEW_TILE_GLYPH_BASE+RP(HudDisplayStringBuffer)[player*13+col]);
  ASSERT_EQ_U8("fixed score zero replaced by lives label",frame.tiles[21][12],JOUST_VIEW_TILE_GLYPH_BASE+0x22u);
  ASSERT_TRUE("score right border retained",frame.tiles[21][16]==76u);
 }
 ASSERT_EQ_U8("three digit lives hundreds",frame.tiles[21][13],JOUST_VIEW_TILE_GLYPH_BASE+2u);
 ASSERT_EQ_U8("three digit lives tens",frame.tiles[21][14],JOUST_VIEW_TILE_GLYPH_BASE+3u);
 ASSERT_EQ_U8("three digit lives ones",frame.tiles[21][15],JOUST_VIEW_TILE_GLYPH_BASE+8u);
 W8(PlayerCount,0);JoustView_BuildMode3LikeFrame(&frame);
 ASSERT_EQ_U8("single player never alternates",frame.tiles[21][5],JOUST_VIEW_TILE_GLYPH_BASE+2u);
 ASSERT_EQ_U8("single digit inline lives",frame.tiles[21][13],JOUST_VIEW_TILE_GLYPH_BASE+10u);
 W8(P0Lives,255);JoustView_BuildMode3LikeFrame(&frame);
 ASSERT_EQ_U8("game over lives show zero",frame.tiles[21][13],JOUST_VIEW_TILE_GLYPH_BASE+1u);
 memset(RP(P0Score),0,3);UpdateScoreDisplay();JoustView_BuildMode3LikeFrame(&frame);
 ASSERT_EQ_U8("zero score remains visible without fixed ones digit",frame.tiles[21][11],JOUST_VIEW_TILE_GLYPH_BASE+1u);

 ResetBareGameplayState();
 for(u8 bird=0;bird<4;bird++){
  W8(GameObjectState+bird,State_Normal);W8(GameObjectAlive+bird,bird!=3);
  W8(GameObjectXCoordHi+bird,64+bird*16);W8(GameObjectYCoordHi+bird,80);
 }
 W8(EggStateBase,EggState_Egg);W8(EggX,100);W8(EggY,100);
 W8(TrollState,1);W8(TrollXCoord,112);W8(TrollYCoord,168);W8(P0DeathState,1);
 W8(ScorePopup_ActiveTimerBase,5);W8(ScorePopup_XCoordBase,64);W8(ScorePopup_ZoneIndexBase,8);
 W8(BridgeBurningWidth,32);W8(ESRoutineIndex+7,8);
 W8(LeftTopFlameGfxLo,0x20);W8(RightTopFlameGfxLo,0x20);W8(RightTopFlameGfxLo+3,152);
 for(u8 rotation=0;rotation<4;rotation++){
  JoustView_ClearFrame(&frame);JoustView_VisitSpriteCommands(CapturePrioritySprite,&frame,rotation,PriorityRoom);
  bool low=false,fire=false;u8 occupied=0;
  for(u8 n=0;n<frame.sprite_count;n++){
   const JoustViewSprite *sprite=&frame.sprites[n];
   if(sprite->type==JoustViewSprite_Bird && sprite->object_index<3){ASSERT_TRUE("occupied birds precede low priority objects",!low);occupied++;}
   if(sprite->type==JoustViewSprite_Troll || sprite->type==JoustViewSprite_PlayerExplosion || sprite->type==JoustViewSprite_ScorePopup || (sprite->type==JoustViewSprite_Bird && sprite->object_index==3))low=true;
   if(sprite->type==JoustViewSprite_Flame)fire=true;
   else ASSERT_TRUE("fire is admitted last",!fire);
  }
  ASSERT_EQ_U8("all occupied birds retained",occupied,3);
  ASSERT_TRUE("priority fixture includes low effects and fire",low && fire);
 }
}

static void TestNativeGraphicalPhases(void)
{
 JoustViewFrame frame;
 ColdInit();StartNewGameFromMenu();
 memset(RP(GameObjectState),0,25);memset(RP(EggStateBase),0,12);
 W8(GameObjectState,State_Invincible);W8(GameObjectAlive,1);
 W8(GameObjectXCoordHi,64);W8(GameObjectYCoordHi,80);W8(GameObjectInAir,0);
 W8(GameObjectDirection,Direction_Right);W8(P5C1_Ram,0x0D);W8(P5C2_Ram,0x0D);
 JoustView_BuildMode3LikeFrame(&frame);
 bool foot=false,bird=false;
 for(u8 n=0;n<frame.sprite_count;n++){
  const JoustViewSprite *sprite=&frame.sprites[n];
  if(sprite->sprite_id==JoustViewSpriteId_Player0Bird){bird=true;ASSERT_EQ_U8("spawn uses standing body",sprite->tile_id,0x22);ASSERT_TRUE("spawn palette flash flag",sprite->flags&JoustViewSpriteFlag_PaletteFlash);}
  if(sprite->sprite_id==JoustViewSpriteId_SpawnFeet){foot=true;ASSERT_EQ_U8("spawn feet original anchor",sprite->y,75);ASSERT_EQ_U8("spawn feet right-facing offset",sprite->x,33);}
 }
 ASSERT_TRUE("protected spawn has body and ROM feet",bird && foot);
 for(u8 player=0;player<2;player++){
  W8(GameObjectState,State_Dead);W8(GameObjectState+player,State_Invincible);
  W8(GameObjectAlive+player,1);W8(GameObjectXCoordHi+player,0x1A);W8(GameObjectYCoordHi+player,80);
  static const u8 inks[4]={0x0D,0x1E,0xBC,0x1C};
  static const u8 tints[4]={0x40,0x80,0xC0,0};
  for(u8 phase=0;phase<4;phase++){
   W8(P5C1_Ram+player*3,0x0D);W8(P5C2_Ram+player*3,inks[phase]);
   JoustView_BuildMode3LikeFrame(&frame);
   bool seen=false;
   for(u8 n=0;n<frame.sprite_count;n++)if(frame.sprites[n].type==JoustViewSprite_Bird && frame.sprites[n].object_index==player){
    seen=true;ASSERT_EQ_U8("ROM left-edge X stays unsigned",frame.sprites[n].x,250);
    ASSERT_EQ_U8("protected spawn ink phase",frame.sprites[n].flags&JoustViewSpriteFlag_PaletteTintMask,tints[phase]);
   }
   ASSERT_TRUE("spawn bird found for each ink",seen);
  }
  W8(GameObjectState+player,State_Dead);
 }
 W8(GameObjectState+2,State_Invincible);W8(GameObjectAlive+2,1);
 JoustView_BuildMode3LikeFrame(&frame);bool white_enemy=false;
 for(u8 n=0;n<frame.sprite_count;n++)if(frame.sprites[n].type==JoustViewSprite_Bird && frame.sprites[n].object_index==2){
  white_enemy=true;ASSERT_EQ_U8("enemy spawn uses white MARIA palette",frame.sprites[n].flags&JoustViewSpriteFlag_PaletteTintMask,JoustViewSpriteFlag_PaletteFlash);
 }
 ASSERT_TRUE("enemy spawn body visible",white_enemy);W8(GameObjectState+2,State_Dead);
 W8(GameObjectState,State_Dead);
 for(u8 phase=1;phase<=4;phase++){
  W8(P0DeathState,phase);JoustView_BuildMode3LikeFrame(&frame);
  bool found=false;for(u8 n=0;n<frame.sprite_count;n++)if(frame.sprites[n].sprite_id==JoustViewSpriteId_PlayerExplosion){found=true;ASSERT_EQ_U8("explosion starts at ROM frame zero",frame.sprites[n].tile_id,0x80+phase-1);ASSERT_EQ_U8("explosion original width",frame.sprites[n].w,8);}
  ASSERT_TRUE("each death phase has art",found);
 }
 W8(P0DeathState,0);
 for(u8 phase=1;phase<=2;phase++){
  W8(PlatformDissolveAnimationFlag0,phase);JoustView_BuildMode3LikeFrame(&frame);
  bool found=false;for(u8 n=0;n<frame.sprite_count;n++)if(frame.sprites[n].sprite_id==JoustViewSpriteId_PlatformDissolveParticle){found=true;ASSERT_EQ_U8("dissolve starts at ROM frame zero",frame.sprites[n].tile_id,0x90+phase-1);ASSERT_EQ_U8("dissolve full width",frame.sprites[n].w,16);}
  ASSERT_TRUE("each dissolve phase has art",found);
 }
 W8(PlatformDissolveAnimationFlag0,0);W8(EggStateBase,EggState_RiderOnShell);W8(EggX,80);W8(EggY,80);
 JoustView_BuildMode3LikeFrame(&frame);bool shell=false;
 for(u8 n=0;n<frame.sprite_count;n++)if(frame.sprites[n].sprite_id==JoustViewSpriteId_EggShell)shell=true;
 ASSERT_TRUE("hatched rider retains broken shell",shell);
	for(u8 platform=0;platform<7;platform++){
	 W8(EggY,PlatformYTop[platform]-6u);
	 for(u8 state=EggState_RiderOnShell;state<=EggState_StandingRider;state++){
	  W8(EggStateBase,state);JoustView_BuildMode3LikeFrame(&frame);
	  bool rider=false;
	  for(u8 n=0;n<frame.sprite_count;n++){
	   if(frame.sprites[n].sprite_id==JoustViewSpriteId_EggRider || frame.sprites[n].sprite_id==JoustViewSpriteId_EggShell){
	    ASSERT_EQ_U8("hatched rider and shell use ROM display zone",frame.sprites[n].y,(u8)((R8(EggY)-12u)&0xF8u));
	    if(frame.sprites[n].sprite_id==JoustViewSpriteId_EggRider)rider=true;
	   }
	  }
	  ASSERT_TRUE("hatched rider visible on each ledge",rider);
	 }
	}
 W8(EggStateBase,EggState_None);W8(TrollState,1);W8(TrollXCoord,112);W8(TrollYCoord,168);
 for(u8 target=0;target<2;target++){
  W8(TrollTargetIndex,target);JoustView_BuildMode3LikeFrame(&frame);
  bool found=false;
  for(u8 n=0;n<frame.sprite_count;n++)if(frame.sprites[n].type==JoustViewSprite_Troll){
   found=true;ASSERT_EQ_U8("troll target-specific MARIA Y offset",frame.sprites[n].y,152-target*2);
  }
  ASSERT_TRUE("troll target offset rendered",found);
 }
}

static void TestUzeboxAssetManifestValidateAndMap(void)
{
	u8 tile_count = 0u;
	u8 sprite_count = 0u;
	const JoustUzeboxTileAsset *tile_assets = JoustUzebox_GetTileAssetTable(&tile_count);
	const JoustUzeboxSpriteAsset *sprite_assets = JoustUzebox_GetSpriteAssetTable(&sprite_count);
	const JoustUzeboxSpriteAsset *p0_bird;
	const JoustUzeboxSpriteAsset *pterry;

	ASSERT_TRUE("uzebox asset manifest validates", JoustUzebox_ValidateAssetManifest() != 0u);
	ASSERT_EQ_U8("uzebox tile asset count", tile_count, JOUST_UZEBOX_TILE_ASSET_COUNT);
	ASSERT_EQ_U8("uzebox sprite asset count", sprite_count, JOUST_UZEBOX_SPRITE_ASSET_COUNT);
	ASSERT_EQ_U8("uzebox first tile asset empty", tile_assets[0].view_tile_id, JoustViewTile_Empty);
	ASSERT_EQ_U8("uzebox first tile asset bank", tile_assets[0].tile_bank, JOUST_UZEBOX_ASSET_BANK_BG);
	ASSERT_EQ_U8("uzebox last sprite asset lava sparkle", sprite_assets[JOUST_UZEBOX_SPRITE_ASSET_COUNT - 1u].sprite_id, JoustViewSpriteId_LavaSparkle);

	p0_bird = JoustUzebox_FindSpriteAssetBySpriteId(JoustViewSpriteId_Player0Bird);
	pterry = JoustUzebox_FindSpriteAssetBySpriteId(JoustViewSpriteId_Pterry);
	ASSERT_TRUE("uzebox p0 bird asset exists", p0_bird != NULL);
	ASSERT_TRUE("uzebox pterry asset exists", pterry != NULL);
	ASSERT_EQ_U8("uzebox p0 bird cells wide", p0_bird->cell_columns, 2u);
	ASSERT_EQ_U8("uzebox p0 bird cells high", p0_bird->cell_rows, 2u);
	ASSERT_EQ_U8("uzebox p0 bird frame stride", p0_bird->frame_stride, 4u);
	ASSERT_EQ_U8("uzebox pterry cells wide", pterry->cell_columns, 2u);
	ASSERT_EQ_U8("uzebox pterry cells high", pterry->cell_rows, 2u);
	ASSERT_EQ_U8("uzebox pterry frame stride", pterry->frame_stride, 4u);
	{
		const JoustUzeboxSpriteAsset *popup = JoustUzebox_FindSpriteAssetBySpriteId(JoustViewSpriteId_ScorePopup);
		ASSERT_TRUE("uzebox score popup asset exists", popup != NULL);
		ASSERT_EQ_U8("uzebox score popup variant count", popup->view_tile_count, JOUST_VIEW_SCORE_POPUP_VARIANT_COUNT);
		ASSERT_EQ_U8("uzebox score popup frame stride", popup->frame_stride, 2u);
	}

	ASSERT_EQ_U8("uzebox p0 bird frame 2 tile", JoustUzebox_MapSpriteTile(JoustViewSpriteId_Player0Bird, 0x22u), 0x28u);
	ASSERT_EQ_U8("uzebox p0 bird bank", JoustUzebox_MapSpriteTileBank(JoustViewSpriteId_Player0Bird, 0x22u), JOUST_UZEBOX_ASSET_BANK_ACTORS);
	ASSERT_EQ_U8("uzebox rider ambiguous view tile resolved by sprite id", JoustUzebox_MapSpriteTile(JoustViewSpriteId_Player0Rider, 0x40u), 0x20u);
	ASSERT_EQ_U8("uzebox shadow bird same view tile resolved by sprite id", JoustUzebox_MapSpriteTile(JoustViewSpriteId_ShadowLordBird, 0x40u), 0xA0u);
	ASSERT_EQ_U8("uzebox egg tile mapping", JoustUzebox_MapSpriteTile(JoustViewSpriteId_Egg, 0x50u), 0x40u);
	ASSERT_EQ_U8("uzebox unknown sprite tile invalid", JoustUzebox_MapSpriteTile(0xEEu, 0x20u), JOUST_UZEBOX_INVALID_TILE);
}

static void TestUzeboxBackendMapsViewToTilemapAndSpriteCells(void)
{
	JoustViewFrame view;
	JoustUzeboxFrame out;

	JoustView_ClearFrame(&view);
	view.tiles[0][0] = JoustViewTile_HudText;
	view.tiles[5][4] = JoustViewTile_Platform;
	view.tiles[23][0] = JoustViewTile_Lava;
	view.sprite_count = 3u;
	view.sprites[0].type = JoustViewSprite_Bird;
	view.sprites[0].object_index = 0u;
	view.sprites[0].sprite_id = JoustViewSpriteId_Player0Bird;
	view.sprites[0].tile_id = 0x22u;
	view.sprites[0].x = 0x26u;
	view.sprites[0].y = 0x90u;
	view.sprites[0].w = 16u;
	view.sprites[0].h = 16u;
	view.sprites[0].priority = JoustViewPriority_Actor;
	view.sprites[0].flags = JoustViewSpriteFlag_Airborne;
	view.sprites[1].type = JoustViewSprite_Rider;
	view.sprites[1].object_index = 0u;
	view.sprites[1].sprite_id = JoustViewSpriteId_Player0Rider;
	view.sprites[1].tile_id = 0x40u;
	view.sprites[1].x = 0x27u;
	view.sprites[1].y = 0x91u;
	view.sprites[1].w = 8u;
	view.sprites[1].h = 8u;
	view.sprites[1].priority = JoustViewPriority_Rider;
	view.sprites[2].type = JoustViewSprite_Egg;
	view.sprites[2].object_index = 0x0Du;
	view.sprites[2].sprite_id = JoustViewSpriteId_Egg;
	view.sprites[2].tile_id = 0x50u;
	view.sprites[2].x = 0x40u;
	view.sprites[2].y = 0x60u;
	view.sprites[2].w = 8u;
	view.sprites[2].h = 8u;
	view.sprites[2].priority = JoustViewPriority_ActorBack;

	JoustUzebox_BuildFrameFromView(&view, &out);
	ASSERT_EQ_U8("uzebox hud tile", out.vram[0][0], JOUST_UZEBOX_TILE_HUD_TEXT);
	view.tiles[0][1] = (u8)(JOUST_VIEW_TILE_GLYPH_BASE + 0x01u);
	JoustUzebox_BuildFrameFromView(&view, &out);
	ASSERT_EQ_U8("uzebox glyph tile maps into BG bank glyph range", out.vram[0][1], (u8)(JOUST_UZEBOX_TILE_GLYPH_BASE + 0x01u));
	ASSERT_EQ_U8("uzebox platform tile", out.vram[5][4], JOUST_UZEBOX_TILE_PLATFORM);
	ASSERT_EQ_U8("uzebox lava tile", out.vram[23][0], JOUST_UZEBOX_TILE_LAVA);
	ASSERT_EQ_U8("uzebox source sprite count", out.view_sprite_count, 3u);
	ASSERT_EQ_U8("uzebox split sprite count", out.sprite_count, 6u);
	ASSERT_EQ_U8("uzebox no overflow", out.overflow_count, 0u);
	ASSERT_EQ_U8("uzebox first sprite priority sorted egg", out.sprites[0].source_sprite_id, JoustViewSpriteId_Egg);
	ASSERT_EQ_U8("uzebox egg tile remap", out.sprites[0].tile, JoustUzebox_MapSpriteTile(JoustViewSpriteId_Egg, 0x50u));
	ASSERT_EQ_U8("uzebox egg tile bank", out.sprites[0].tile_bank, JOUST_UZEBOX_ASSET_BANK_RIDERS_EGGS);
	ASSERT_EQ_U8("uzebox bird first cell id", out.sprites[1].source_sprite_id, JoustViewSpriteId_Player0Bird);
	ASSERT_EQ_U8("uzebox bird first cell x", out.sprites[1].x, 0x26u);
	ASSERT_EQ_U8("uzebox bird first cell y", out.sprites[1].y, 0x90u);
	ASSERT_EQ_U8("uzebox bird second cell secondary", out.sprites[2].flags & JOUST_UZEBOX_FLAG_SECONDARY_CELL, JOUST_UZEBOX_FLAG_SECONDARY_CELL);
	ASSERT_EQ_U8("uzebox bird airborne flag", out.sprites[1].flags & JOUST_UZEBOX_FLAG_AIRBORNE, JOUST_UZEBOX_FLAG_AIRBORNE);
	ASSERT_EQ_U8("uzebox highest priority", out.highest_priority, JoustViewPriority_Rider);
}

static void TestUzeboxBackendBuildsFromGameplayRam(void)
{
	JoustUzeboxFrame out;

	ResetBareGameplayState();
	W8(PlatformPresentBitmask, 0x7Fu);
	W8(GameObjectState + 0u, State_Normal);
	W8(GameObjectAlive + 0u, 1u);
	W8(GameObjectXCoordHi + 0u, 0x46u);
	W8(GameObjectYCoordHi + 0u, 0xA0u);
	W8(GameObjectDirection + 0u, Direction_Right);
	W8(GameObjectAnimationFrame + 0u, 2u);
	W8(BirdObjectPaletteAndWidth + 0u, 0x1Eu);
	W8(RiderObjectPaletteAndWidth + 0u, 0x5Eu);

	W8(HudDisplayStringBuffer, 0x01u);
	W8(GameObjectInAir, 1u);
	JoustUzebox_BuildFrame(&out);
	ASSERT_EQ_U8("uzebox ram build base hud glyph", out.vram[21][6], (u8)(JOUST_UZEBOX_TILE_GLYPH_BASE + 0x01u));
	ASSERT_TRUE("uzebox ram build has sprites", out.sprite_count >= 5u);
	ASSERT_EQ_U8("uzebox ram build source count", out.view_sprite_count, 2u);
	ASSERT_EQ_U8("uzebox ram build p0 source", out.sprites[0].source_sprite_id, JoustViewSpriteId_Player0Bird);
	ASSERT_EQ_U8("uzebox ram build p0 tile", out.sprites[0].tile, JoustUzebox_MapSpriteTile(JoustViewSpriteId_Player0Bird, 0x22u));
	ASSERT_EQ_U8("uzebox ram build p0 tile bank", out.sprites[0].tile_bank, JOUST_UZEBOX_ASSET_BANK_ACTORS);
}


static void TestUzeboxDebugPreviewRenderer(void)
{
	JoustUzeboxFrame out;
	static u8 rgb[JOUST_UZEBOX_DEBUG_RGB_SIZE];
	size_t inner_offset;
	const char *ascii_path = "generated/test_joust_uzebox_debug.txt";
	const char *ppm_path = "generated/test_joust_uzebox_debug.ppm";

	JoustUzebox_ClearFrame(&out);
	out.vram[0][0] = JOUST_UZEBOX_TILE_PLATFORM;
	out.vram[23][0] = JOUST_UZEBOX_TILE_LAVA;
	out.sprite_count = 1u;
	out.sprites[0].x = 8u;
	out.sprites[0].y = 8u;
	out.sprites[0].tile = JoustUzebox_MapSpriteTile(JoustViewSpriteId_Player0Bird, 0x20u);
	out.sprites[0].tile_bank = JOUST_UZEBOX_ASSET_BANK_ACTORS;
	out.sprites[0].source_sprite_id = JoustViewSpriteId_Player0Bird;
	out.sprites[0].priority = JoustViewPriority_Actor;

	memset(rgb, 0xAA, sizeof(rgb));
	JoustUzebox_DebugRenderRgb(&out, rgb, sizeof(rgb));
	{
		u8 platform_ci = JoustVideoMode3Like_ReadTilePixel(JOUST_UZEBOX_ASSET_BANK_BG, JOUST_UZEBOX_TILE_PLATFORM, 0u, 4u);
		u8 sprite_ci = JoustVideoMode3Like_ReadTilePixel(JOUST_UZEBOX_ASSET_BANK_ACTORS, out.sprites[0].tile, 1u, 1u);
		u8 platform_rgb332 = JoustUzeboxMode13Palette[platform_ci];
		u8 sprite_rgb332 = JoustUzeboxMode13Palette[sprite_ci];
		u8 platform_rgb[3] = {
			(u8)(((((platform_rgb332 >> 5u) & 7u) * 255u) + 3u) / 7u),
			(u8)(((((platform_rgb332 >> 2u) & 7u) * 255u) + 3u) / 7u),
			(u8)((((platform_rgb332 & 3u) * 255u) + 1u) / 3u)
		};
		u8 sprite_rgb[3] = {
			(u8)(((((sprite_rgb332 >> 5u) & 7u) * 255u) + 3u) / 7u),
			(u8)(((((sprite_rgb332 >> 2u) & 7u) * 255u) + 3u) / 7u),
			(u8)((((sprite_rgb332 & 3u) * 255u) + 1u) / 3u)
		};
		size_t platform_offset = (((size_t)4u * JOUST_UZEBOX_SCREEN_WIDTH_PIXELS) + 0u) * 3u;
		ASSERT_EQ_U8("debug ppm platform generated red", rgb[platform_offset + 0u], platform_rgb[0]);
		ASSERT_EQ_U8("debug ppm platform generated green", rgb[platform_offset + 1u], platform_rgb[1]);
		ASSERT_EQ_U8("debug ppm platform generated blue", rgb[platform_offset + 2u], platform_rgb[2]);
		inner_offset = (((size_t)9u * JOUST_UZEBOX_SCREEN_WIDTH_PIXELS) + 9u) * 3u;
		ASSERT_EQ_U8("debug ppm p0 generated red", rgb[inner_offset + 0u], sprite_rgb[0]);
		ASSERT_EQ_U8("debug ppm p0 generated green", rgb[inner_offset + 1u], sprite_rgb[1]);
		ASSERT_EQ_U8("debug ppm p0 generated blue", rgb[inner_offset + 2u], sprite_rgb[2]);
	}
	ASSERT_TRUE("debug ascii write", JoustUzebox_DebugWriteAscii(&out, ascii_path) == 0);
	ASSERT_TRUE("debug ppm write", JoustUzebox_DebugWritePpm(&out, ppm_path) == 0);
	(void)remove(ascii_path);
	(void)remove(ppm_path);
}


static void TestUzeboxInputMappingTo7800(void)
{
	UzeboxRawInput raw;
	InputState mapped;

	raw.p0_buttons = 0u;
	raw.p1_buttons = 0u;
	mapped = UzeboxInput_MapRawTo7800(&raw);
	ASSERT_EQ_U8("uzebox neutral swcha", mapped.swcha, 0xFFu);
	ASSERT_EQ_U8("uzebox neutral p0 fire", mapped.p0_fire, 0x80u);
	ASSERT_EQ_U8("uzebox neutral p1 fire", mapped.p1_fire, 0x80u);
	ASSERT_EQ_U8("uzebox neutral switches", mapped.console_switches, 0xFFu);

	raw.p0_buttons = JOUST_UZEBOX_BTN_RIGHT | JOUST_UZEBOX_BTN_A | JOUST_UZEBOX_BTN_START | JOUST_UZEBOX_BTN_SELECT;
	raw.p1_buttons = JOUST_UZEBOX_BTN_LEFT | JOUST_UZEBOX_BTN_B;
	mapped = UzeboxInput_MapRawTo7800(&raw);
	ASSERT_EQ_U8("uzebox p0 right maps high nibble", mapped.swcha & 0x80u, 0x00u);
	ASSERT_EQ_U8("uzebox p0 left remains released", mapped.swcha & 0x40u, 0x40u);
	ASSERT_EQ_U8("uzebox p1 left maps low nibble", mapped.swcha & 0x04u, 0x00u);
	ASSERT_EQ_U8("uzebox p0 fire active low", mapped.p0_fire, 0x00u);
	ASSERT_EQ_U8("uzebox p1 fire active low", mapped.p1_fire, 0x00u);
	ASSERT_EQ_U8("uzebox select active low", mapped.console_switches & 0x02u, 0x00u);
	ASSERT_EQ_U8("uzebox start maps pause active low", mapped.console_switches & 0x08u, 0x00u);
	ASSERT_EQ_U8("uzebox reset remains released", mapped.console_switches & 0x01u, 0x01u);

	raw.p0_buttons = JOUST_UZEBOX_BTN_RESET;
	raw.p1_buttons = 0u;
	mapped = UzeboxInput_MapRawTo7800(&raw);
	ASSERT_EQ_U8("uzebox reset active low", mapped.console_switches & 0x01u, 0x00u);

	raw.p0_buttons = 0u;
	raw.p1_buttons = JOUST_UZEBOX_BTN_RESET | JOUST_UZEBOX_BTN_SELECT | JOUST_UZEBOX_BTN_START;
	mapped = UzeboxInput_MapRawTo7800(&raw);
	ASSERT_EQ_U8("uzebox p1 reset maps shared console", mapped.console_switches & 0x01u, 0x00u);
	ASSERT_EQ_U8("uzebox p1 select maps shared console", mapped.console_switches & 0x02u, 0x00u);
	ASSERT_EQ_U8("uzebox p1 start maps shared pause", mapped.console_switches & 0x08u, 0x00u);
}

static void TestSfxSemanticTablesAndScheduler(void)
{
	ResetBareGameplayState();
	ASSERT_EQ_U8("sfx count", Platform_GetSfxCount(), SFX_COUNT);
	ASSERT_EQ_U8("flap sample duration", Platform_GetSfxSampleDuration(SFX_PlayerBirdFlap), 0x01u);
	ASSERT_EQ_U8("flap interrupt group", Platform_GetSfxInterruptGroup(SFX_PlayerBirdFlap), 0x02u);
	ASSERT_EQ_U8("flap step count", Platform_GetSfxStepCount(SFX_PlayerBirdFlap), 0x0Au);
	ASSERT_EQ_U8("flap first frequency", Platform_GetSfxFirstFrequency(SFX_PlayerBirdFlap), 0x18u);
	ASSERT_EQ_U8("invalid sfx duration", Platform_GetSfxSampleDuration(0x80u), 0u);
	ASSERT_EQ_U8("invalid channel index", Platform_GetSfxChannelIndex(2u), SFX_ChannelAvailable);
	ASSERT_EQ_U8("invalid channel timer", Platform_GetSfxVoiceTimer(2u), 0u);

	ASSERT_TRUE("valid sfx accepted", Platform_SfxIndexIsValid(SFX_PlayerBirdFlap));
	ASSERT_TRUE("invalid sfx rejected", !Platform_SfxIndexIsValid(SFX_COUNT));
	ASSERT_EQ_U8("clamp encoded valid", Platform_ClampSfxIndex((u8)(SFX_Skid | 0x80u)), SFX_Skid);
	ASSERT_EQ_U8("clamp invalid to zero", Platform_ClampSfxIndex(0xFEu), 0u);
	ASSERT_EQ_U8("encode new sfx", Platform_EncodeNewSfxChannelIndex(SFX_Skid), (u8)(SFX_Skid | 0x80u));
	ASSERT_EQ_U8("decode new sfx", Platform_DecodeSfxChannelIndex((u8)(SFX_Skid | 0x80u)), SFX_Skid);
	ASSERT_TRUE("available channel detected", Platform_SfxChannelIndexIsAvailable(SFX_ChannelAvailable));
	ASSERT_TRUE("new channel detected", Platform_SfxChannelIndexIsNew((u8)(SFX_Skid | 0x80u)));
	ASSERT_TRUE("old channel is not new", !Platform_SfxChannelIndexIsNew(SFX_Skid));
	ASSERT_TRUE("sfx allowed in active gameplay state", Platform_SfxSchedulingAllowed(0u, 0u));
	ASSERT_TRUE("sfx blocked by active flag", !Platform_SfxSchedulingAllowed(1u, 0u));
	ASSERT_TRUE("sfx blocked by demo", !Platform_SfxSchedulingAllowed(0u, 1u));
	ASSERT_TRUE("sfx service allowed outside demo", Platform_SfxServiceAllowed(0u));
	ASSERT_TRUE("sfx service blocked in demo", !Platform_SfxServiceAllowed(1u));
	ASSERT_EQ_U8("sfx initial cursor", Platform_GetSfxInitialCursor(), 0xFFu);
	ASSERT_EQ_U8("sfx timer step wraps", Platform_StepSfxVoiceTimer(0u), 0xFFu);
	ASSERT_EQ_U8("sfx timer step decrements", Platform_StepSfxVoiceTimer(2u), 1u);
	ASSERT_TRUE("sfx timer expired", Platform_SfxVoiceTimerExpired(0u));
	ASSERT_TRUE("sfx timer still active", !Platform_SfxVoiceTimerExpired(1u));
	ASSERT_EQ_U8("sfx next cursor from init", Platform_GetNextSfxCursor(0xFFu), 0u);
	ASSERT_TRUE("sfx cursor before end", !Platform_SfxCursorReachedEnd(SFX_Skid, 0u));
	ASSERT_TRUE("sfx cursor reached end", Platform_SfxCursorReachedEnd(SFX_Skid, Platform_GetSfxStepCount(SFX_Skid)));
	ASSERT_EQ_U8("sfx frequency cursor wrap", Platform_GetSfxFrequencyForCursor(SFX_PlayerBorn, 1u), 0u);
	ASSERT_EQ_U8("sfx control group", Platform_GetSfxControlForIndex(SFX_BirdExplosion), (u8)(0x04u | Platform_GetSfxInterruptGroup(SFX_BirdExplosion)));
	ASSERT_EQ_U8("sfx volume for first cursor", Platform_GetSfxVolumeForCursor(SFX_Skid, 0u), (u8)(Platform_GetSfxStepCount(SFX_Skid) & 0x0Fu));
	ASSERT_EQ_U8("select free channel 1 first", Platform_SelectSfxChannelForSchedule(SFX_PlayerFootstep, SFX_ChannelAvailable, SFX_ChannelAvailable), 1u);
	ASSERT_EQ_U8("select free channel 0 second", Platform_SelectSfxChannelForSchedule(SFX_PlayerFootstep, SFX_ChannelAvailable, SFX_Skid), 0u);
	ASSERT_EQ_U8("reject low priority sfx", Platform_SelectSfxChannelForSchedule(SFX_EggWigglingHatching, SFX_Skid, SFX_PlayerFootstep), SFX_ChannelAvailable);
	ASSERT_EQ_U8("replace channel 1 on high priority", Platform_SelectSfxChannelForSchedule(SFX_BirdExplosion, SFX_Skid, SFX_PlayerFootstep), 1u);
	ASSERT_EQ_U8("replace channel 0 on middle priority", Platform_SelectSfxChannelForSchedule(SFX_BirdBirdBounce, SFX_PlayerBirdFlap, SFX_PlayerBorn), 0u);
	ASSERT_EQ_U8("invalid sfx selects no channel", Platform_SelectSfxChannelForSchedule(SFX_COUNT, SFX_ChannelAvailable, SFX_ChannelAvailable), SFX_ChannelAvailable);

	ScheduleSFX(SFX_PlayerFootstep);
	ASSERT_EQ_U8("first sfx uses channel 1", Platform_GetSfxChannelIndex(1u), (u8)(SFX_PlayerFootstep | 0x80u));
	ASSERT_EQ_U8("channel 0 still free", Platform_GetSfxChannelIndex(0u), SFX_ChannelAvailable);

	ScheduleSFX(SFX_Skid);
	ASSERT_EQ_U8("second sfx uses channel 0", Platform_GetSfxChannelIndex(0u), (u8)(SFX_Skid | 0x80u));
	ASSERT_EQ_U8("low priority channel 1 unchanged", Platform_GetSfxChannelIndex(1u), (u8)(SFX_PlayerFootstep | 0x80u));

	ScheduleSFX(SFX_EggWigglingHatching);
	ASSERT_EQ_U8("low priority reject keeps channel 0", Platform_GetSfxChannelIndex(0u), (u8)(SFX_Skid | 0x80u));
	ASSERT_EQ_U8("low priority reject keeps channel 1", Platform_GetSfxChannelIndex(1u), (u8)(SFX_PlayerFootstep | 0x80u));

	ScheduleSFX(SFX_BirdExplosion);
	ASSERT_EQ_U8("higher priority replaces channel 1", Platform_GetSfxChannelIndex(1u), (u8)(SFX_BirdExplosion | 0x80u));
	ASSERT_EQ_U8("higher priority keeps channel 0", Platform_GetSfxChannelIndex(0u), (u8)(SFX_Skid | 0x80u));

	NmiProcessNormalGame();
	ASSERT_EQ_U8("channel 0 new flag clears", Platform_GetSfxChannelIndex(0u), SFX_Skid);
	ASSERT_EQ_U8("channel 1 new flag clears", Platform_GetSfxChannelIndex(1u), SFX_BirdExplosion);
	ASSERT_EQ_U8("channel 0 timer loaded", Platform_GetSfxVoiceTimer(0u), Platform_GetSfxSampleDuration(SFX_Skid));
	ASSERT_EQ_U8("channel 1 timer loaded", Platform_GetSfxVoiceTimer(1u), Platform_GetSfxSampleDuration(SFX_BirdExplosion));
	ASSERT_EQ_U8("channel 0 first frequency", R8(AUDF0), Platform_GetSfxFrequencyForCursor(SFX_Skid, 0u));
	ASSERT_EQ_U8("channel 1 first frequency", R8(AUDF1), Platform_GetSfxFrequencyForCursor(SFX_BirdExplosion, 0u));
	ASSERT_EQ_U8("channel 0 distortion group", R8(AUDC0), Platform_GetSfxControlForIndex(SFX_Skid));
	ASSERT_EQ_U8("channel 1 distortion group", R8(AUDC1), Platform_GetSfxControlForIndex(SFX_BirdExplosion));
	ASSERT_EQ_U8("channel 0 first volume", R8(AUDV0), Platform_GetSfxVolumeForCursor(SFX_Skid, 0u));
	ASSERT_EQ_U8("channel 1 first volume", R8(AUDV1), Platform_GetSfxVolumeForCursor(SFX_BirdExplosion, 0u));

	W8(DemoMode, 1u);
	W8(SFXChannel0Index, (u8)(SFX_PlayerBirdFlap | 0x80u));
	NmiProcessNormalGame();
	ASSERT_EQ_U8("demo service leaves queued sfx untouched", Platform_GetSfxChannelIndex(0u), (u8)(SFX_PlayerBirdFlap | 0x80u));
	W8(DemoMode, 0u);
	W8(SFXChannel0Index, (u8)(SFX_COUNT | 0x80u));
	NmiProcessNormalGame();
	ASSERT_EQ_U8("invalid queued sfx clears channel", Platform_GetSfxChannelIndex(0u), SFX_ChannelAvailable);

	MuteAudio();
	ASSERT_EQ_U8("mute clears channel 0", Platform_GetSfxChannelIndex(0u), SFX_ChannelAvailable);
	ASSERT_EQ_U8("mute clears channel 1", Platform_GetSfxChannelIndex(1u), SFX_ChannelAvailable);
	ASSERT_EQ_U8("mute clears audv0", R8(AUDV0), 0u);
	ASSERT_EQ_U8("mute clears audv1", R8(AUDV1), 0u);
}



static void TestVideoMode3LikeGeneratedTileFetch(void)
{
	JoustUzeboxSprite sprite;
	u8 p0;
	u8 p1;

	ASSERT_TRUE("mode3 bg bank has tiles", JoustVideoMode3Like_GetGeneratedTileCount(JOUST_UZEBOX_ASSET_BANK_BG) >= 9u);
	ASSERT_TRUE("mode3 actor bank has tiles", JoustVideoMode3Like_GetGeneratedTileCount(JOUST_UZEBOX_ASSET_BANK_ACTORS) > 0u);
	ASSERT_EQ_U8("mode3 empty tile pixel transparent", JoustVideoMode3Like_ReadTilePixel(JOUST_UZEBOX_ASSET_BANK_BG, 0u, 0u, 0u), 0u);
	ASSERT_TRUE("mode3 actor tile has data", JoustVideoMode3Like_ReadTilePackedByte(JOUST_UZEBOX_ASSET_BANK_ACTORS, 0u, 0u, 0u) != 0u || JoustVideoMode3Like_ReadTilePackedByte(JOUST_UZEBOX_ASSET_BANK_ACTORS, 0u, 1u, 0u) != 0u);

	memset(&sprite, 0, sizeof(sprite));
	sprite.tile_bank = JOUST_UZEBOX_ASSET_BANK_ACTORS;
	sprite.tile = 0u;
	p0 = JoustVideoMode3Like_ReadSpritePixel(&sprite, 1u, 0u);
	p1 = JoustVideoMode3Like_ReadTilePixel(JOUST_UZEBOX_ASSET_BANK_ACTORS, 0u, 1u, 0u);
	ASSERT_EQ_U8("mode3 sprite pixel reads tile data", p0, p1);
	sprite.flags = JOUST_UZEBOX_FLAG_FLIP_X;
	ASSERT_EQ_U8("mode3 flipped sprite pixel reads mirrored x", JoustVideoMode3Like_ReadSpritePixel(&sprite, 0u, 0u), JoustVideoMode3Like_ReadTilePixel(JOUST_UZEBOX_ASSET_BANK_ACTORS, 0u, 7u, 0u));
}

static void TestVideoMode3LikeRuntimeBuildsDefaultFrame(void)
{
	const JoustVideoMode3LikeStats *stats;

	ResetAndStartOnePlayer();
	JoustVideoMode3Like_Init();
	JoustVideoMode3Like_BuildAndPresent();
	stats = JoustVideoMode3Like_GetStats();
	ASSERT_EQ_U8("mode3 tile columns", stats->tile_columns, 20u);
	ASSERT_EQ_U8("mode3 tile rows", stats->tile_rows, 24u);
	ASSERT_EQ_U8("mode3 generated bank count", stats->generated_bank_count, JOUST_UZEBOX_ASSET_BANK_COUNT);
	ASSERT_TRUE("mode3 tile vram exists", JoustVideoMode3Like_GetTileVram() != NULL);
	ASSERT_TRUE("mode3 sprite list exists", JoustVideoMode3Like_GetSprites() != NULL);
	ASSERT_EQ_U8("mode3 sprite count mirrors stats", JoustVideoMode3Like_GetSpriteCount(), stats->sprite_count);
	ASSERT_TRUE("mode3 backend frame available", JoustVideoMode3Like_GetBackendFrame() != NULL);
}


static void TestVideoMode3LikeScanlineSpriteLists(void)
{
	const JoustVideoMode3LikeStats *stats;
	const JoustUzeboxSprite *sprites;
	const JoustVideoMode3LikeScanlineSprites *line;
	u8 scanline;
	u8 found = 0u;

	ResetAndStartOnePlayer();
	JoustVideoMode3Like_Init();
	JoustVideoMode3Like_BuildFrame();
	stats = JoustVideoMode3Like_GetStats();
	sprites = JoustVideoMode3Like_GetSprites();

	ASSERT_TRUE("mode3 scanline invalid returns null", JoustVideoMode3Like_GetScanlineSprites(255u) == NULL);
	ASSERT_EQ_U8("mode3 scanline limit", stats->max_scanline_sprites, JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE);
	ASSERT_TRUE("mode3 busiest count sane", stats->busiest_scanline_sprite_count <= JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE);
	ASSERT_TRUE("mode3 busiest scanline valid", stats->busiest_scanline < JOUST_VM3LIKE_SCANLINE_COUNT);

	for(scanline = 0u; scanline < JOUST_VM3LIKE_SCANLINE_COUNT; scanline++){
		u8 i;
		line = JoustVideoMode3Like_GetScanlineSprites(scanline);
		ASSERT_TRUE("mode3 scanline pointer valid", line != NULL);
		ASSERT_TRUE("mode3 scanline count capped", line->count <= JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE);
		if(line->count != 0u){
			found = 1u;
		}
		for(i = 0u; i < line->count; i++){
			u8 idx = line->sprite_index[i];
			ASSERT_TRUE("mode3 scanline sprite index in range", idx < stats->sprite_count);
			ASSERT_TRUE("mode3 scanline covers sprite y", scanline >= sprites[idx].y && scanline < (u8)(sprites[idx].y + JOUST_VM3LIKE_PIXELS_PER_TILE));
			if(i != 0u){
				const JoustUzeboxSprite *prev = &sprites[line->sprite_index[(u8)(i - 1u)]];
				const JoustUzeboxSprite *cur = &sprites[idx];
				ASSERT_TRUE("mode3 scanline priority sorted", prev->priority < cur->priority || (prev->priority == cur->priority && (prev->y < cur->y || (prev->y == cur->y && prev->x <= cur->x))));
			}
		}
	}
	ASSERT_EQ_U8("mode3 scanline found sprites", found, 1u);
	line = JoustVideoMode3Like_GetScanlineSprites(stats->busiest_scanline);
	ASSERT_TRUE("mode3 busiest line pointer", line != NULL);
	ASSERT_EQ_U8("mode3 busiest count mirrors list", stats->busiest_scanline_sprite_count, line->count);
}


static void TestVideoMode3LikeScanlineSpriteRows(void)
{
	JoustVideoMode3LikeScanlineSpriteRow rows[JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE];
	const JoustUzeboxSprite *sprites;
	const JoustVideoMode3LikeScanlineSprites *line;
	const JoustVideoMode3LikeScanlineSpriteRow *internal;
	u8 scanline;

	ResetAndStartOnePlayer();
	JoustVideoMode3Like_Init();
	JoustVideoMode3Like_BuildFrame();
	sprites = JoustVideoMode3Like_GetSprites();

	ASSERT_EQ_U8("mode3 invalid sprite rows", JoustVideoMode3Like_BuildScanlineSpriteRows(255u, rows, JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE), 0u);
	ASSERT_EQ_U8("mode3 null sprite rows", JoustVideoMode3Like_BuildScanlineSpriteRows(0u, NULL, JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE), 0u);
	ASSERT_EQ_U8("mode3 zero max sprite rows", JoustVideoMode3Like_BuildScanlineSpriteRows(0u, rows, 0u), 0u);

	for(scanline = 0u; scanline < JOUST_VM3LIKE_SCANLINE_COUNT; scanline++){
		u8 count;
		u8 expected_count = 0u;
		u8 i;

		memset(rows, 0xA5, sizeof(rows));
		count = JoustVideoMode3Like_BuildScanlineSpriteRows(scanline, rows, JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE);
		line = JoustVideoMode3Like_GetScanlineSprites(scanline);
		ASSERT_TRUE("mode3 sprite row source line", line != NULL);
		for(i = 0u; i < line->count; i++){
			const JoustUzeboxSprite *sprite = &sprites[line->sprite_index[i]];
			u8 pixel_count;

			if(scanline < sprite->y || scanline >= (u8)(sprite->y + JOUST_VM3LIKE_PIXELS_PER_TILE) || sprite->x >= JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT){
				continue;
			}
			pixel_count = JOUST_VM3LIKE_PIXELS_PER_TILE;
			if((u16)sprite->x + JOUST_VM3LIKE_PIXELS_PER_TILE > JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT){
				pixel_count = (u8)(JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT - sprite->x);
			}
			ASSERT_TRUE("mode3 sprite row count capacity", expected_count < count);
			ASSERT_EQ_U8("mode3 sprite row index", rows[expected_count].sprite_index, line->sprite_index[i]);
			ASSERT_EQ_U8("mode3 sprite row screen x", rows[expected_count].screen_x, sprite->x);
			ASSERT_EQ_U8("mode3 sprite row local x", rows[expected_count].local_x, 0u);
			ASSERT_EQ_U8("mode3 sprite row local y", rows[expected_count].local_y, (u8)(scanline - sprite->y));
			ASSERT_EQ_U8("mode3 sprite row pixel count", rows[expected_count].pixel_count, pixel_count);
			ASSERT_EQ_U8("mode3 sprite row tile", rows[expected_count].tile, sprite->tile);
			ASSERT_EQ_U8("mode3 sprite row bank", rows[expected_count].tile_bank, sprite->tile_bank);
			ASSERT_EQ_U8("mode3 sprite row flags", rows[expected_count].flags, sprite->flags);
			expected_count = (u8)(expected_count + 1u);
		}
		ASSERT_EQ_U8("mode3 sprite row count", count, expected_count);
	}

	scanline = JoustVideoMode3Like_GetStats()->busiest_scanline;
	internal = JoustVideoMode3Like_BuildScanlineSpriteRowsToInternalBuffer(scanline);
	ASSERT_TRUE("mode3 sprite row internal pointer", internal == JoustVideoMode3Like_GetScanlineSpriteRowBuffer());
	ASSERT_EQ_U8("mode3 sprite row internal count", JoustVideoMode3Like_GetScanlineSpriteRowCount(), JoustVideoMode3Like_BuildScanlineSpriteRows(scanline, rows, JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE));
	if(JoustVideoMode3Like_GetScanlineSpriteRowCount() != 0u){
		ASSERT_EQ_U8("mode3 sprite row internal first index", internal[0].sprite_index, rows[0].sprite_index);
		ASSERT_EQ_U8("mode3 sprite row internal first y", internal[0].local_y, rows[0].local_y);
	}

	internal = JoustVideoMode3Like_BuildScanlineSpriteRowsToInternalBuffer(255u);
	ASSERT_TRUE("mode3 invalid internal sprite rows pointer", internal == JoustVideoMode3Like_GetScanlineSpriteRowBuffer());
	ASSERT_EQ_U8("mode3 invalid internal sprite rows clears count", JoustVideoMode3Like_GetScanlineSpriteRowCount(), 0u);
}


static u8 ExpectedSpriteRowPixelForTest(const JoustVideoMode3LikeScanlineSpriteRow *row, u8 pixel_offset)
{
	u8 local_x;

	if(row == NULL || pixel_offset >= row->pixel_count){
		return 0u;
	}
	local_x = (u8)(row->local_x + pixel_offset);
	if((row->flags & JOUST_UZEBOX_FLAG_FLIP_X) != 0u){
		local_x = (u8)(7u - local_x);
	}
	return JoustVideoMode3Like_ReadTilePixel(row->tile_bank, row->tile, local_x, row->local_y);
}

static void TestVideoMode3LikeScanlineSpriteSpans(void)
{
	JoustVideoMode3LikeScanlineSpriteRow rows[JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE];
	JoustVideoMode3LikeScanlineSpriteSpan span;
	u8 packed[JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT];
	u8 expected[JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT];
	u8 scanline;
	u8 found = 0u;

	ResetAndStartOnePlayer();
	JoustVideoMode3Like_Init();
	JoustVideoMode3Like_BuildFrame();

	memset(&span, 0xA5, sizeof(span));
	ASSERT_EQ_U8("mode3 null sprite span row", JoustVideoMode3Like_BuildScanlineSpriteSpan(NULL, &span), 0u);
	ASSERT_EQ_U8("mode3 null sprite span out", JoustVideoMode3Like_BuildScanlineSpriteSpan(rows, NULL), 0u);

	for(scanline = 0u; scanline < JOUST_VM3LIKE_SCANLINE_COUNT; scanline++){
		u8 count = JoustVideoMode3Like_BuildScanlineSpriteRows(scanline, rows, JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE);
		u8 i;

		for(i = 0u; i < count; i++){
			u8 first_byte = (u8)(rows[i].screen_x >> 1u);
			u8 last_byte = (u8)(((u16)rows[i].screen_x + rows[i].pixel_count - 1u) >> 1u);
			u8 expected_byte_count = (u8)(last_byte - first_byte + 1u);
			u8 pixel_offset;
			u8 byte_offset;

			ASSERT_EQ_U8("mode3 sprite span builds", JoustVideoMode3Like_BuildScanlineSpriteSpan(&rows[i], &span), 1u);
			ASSERT_EQ_U8("mode3 sprite span screen byte", span.screen_byte, first_byte);
			ASSERT_EQ_U8("mode3 sprite span byte count", span.byte_count, expected_byte_count);
			ASSERT_TRUE("mode3 sprite span byte cap", span.byte_count <= JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES);

			for(byte_offset = 0u; byte_offset < span.byte_count; byte_offset++){
				ASSERT_TRUE("mode3 sprite span data masked", (span.data[byte_offset] & (u8)(~span.mask[byte_offset])) == 0u);
			}
			for(pixel_offset = 0u; pixel_offset < rows[i].pixel_count; pixel_offset++){
				u8 screen_x = (u8)(rows[i].screen_x + pixel_offset);
				u8 color = ExpectedSpriteRowPixelForTest(&rows[i], pixel_offset);
				u8 packed_offset = (u8)((u8)(screen_x >> 1u) - span.screen_byte);
				u8 nibble_mask;
				u8 nibble_data;

				ASSERT_TRUE("mode3 sprite span pixel byte in range", packed_offset < span.byte_count);
				if((screen_x & 1u) == 0u){
					nibble_mask = 0xF0u;
					nibble_data = (u8)((color & 0x0Fu) << 4u);
				}else{
					nibble_mask = 0x0Fu;
					nibble_data = (u8)(color & 0x0Fu);
				}
				ASSERT_EQ_U8("mode3 sprite span pixel mask", (u8)(span.mask[packed_offset] & nibble_mask), color != 0u ? nibble_mask : 0u);
				ASSERT_EQ_U8("mode3 sprite span pixel data", (u8)(span.data[packed_offset] & nibble_mask), color != 0u ? nibble_data : 0u);
			}

			memset(packed, 0xA5, sizeof(packed));
			memset(expected, 0xA5, sizeof(expected));
			for(byte_offset = 0u; byte_offset < span.byte_count; byte_offset++){
				u8 dst = (u8)(span.screen_byte + byte_offset);
				expected[dst] = (u8)((expected[dst] & (u8)(~span.mask[byte_offset])) | (span.data[byte_offset] & span.mask[byte_offset]));
			}
			JoustVideoMode3Like_ApplyScanlineSpriteSpan(&span, packed);
			for(byte_offset = 0u; byte_offset < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; byte_offset++){
				ASSERT_EQ_U8("mode3 sprite span apply", packed[byte_offset], expected[byte_offset]);
			}
			{
				u8 compact[JOUST_VM3LIKE_MAX_COMPACT_SPRITE_SPAN_BYTES];
				JoustVideoMode3LikeScanlineSpriteSpan decoded;
				u8 compact_applied[JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT];
				u8 wrote;
				wrote = JoustVideoMode3Like_WriteCompactSpriteSpan(&span, compact, sizeof(compact));
				ASSERT_EQ_U8("mode3 compact sprite span bytes", wrote, (u8)(JOUST_VM3LIKE_COMPACT_SPRITE_SPAN_HEADER_BYTES + ((u8)span.byte_count << 1u)));
				ASSERT_EQ_U8("mode3 compact sprite span too small", JoustVideoMode3Like_WriteCompactSpriteSpan(&span, compact, (u8)(wrote - 1u)), 0u);
				ASSERT_EQ_U8("mode3 compact sprite span apply too small", JoustVideoMode3Like_ApplyCompactSpriteSpan(compact, (u8)(wrote - 1u), packed), 0u);
				ASSERT_EQ_U8("mode3 compact sprite span decode bytes", JoustVideoMode3Like_ReadCompactSpriteSpan(compact, wrote, &decoded), wrote);
				ASSERT_EQ_U8("mode3 compact sprite span decode screen byte", decoded.screen_byte, span.screen_byte);
				ASSERT_EQ_U8("mode3 compact sprite span decode byte count", decoded.byte_count, span.byte_count);
				for(byte_offset = 0u; byte_offset < JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES; byte_offset++){
					ASSERT_EQ_U8("mode3 compact sprite span decode data", decoded.data[byte_offset], span.data[byte_offset]);
					ASSERT_EQ_U8("mode3 compact sprite span decode mask", decoded.mask[byte_offset], span.mask[byte_offset]);
				}
				memset(compact_applied, 0xA5, sizeof(compact_applied));
				ASSERT_EQ_U8("mode3 compact sprite span apply bytes", JoustVideoMode3Like_ApplyCompactSpriteSpan(compact, wrote, compact_applied), wrote);
				for(byte_offset = 0u; byte_offset < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; byte_offset++){
					ASSERT_EQ_U8("mode3 compact sprite span apply", compact_applied[byte_offset], expected[byte_offset]);
				}
			}
			found = 1u;
		}
	}
	ASSERT_EQ_U8("mode3 sprite span found rows", found, 1u);
}


static u8 SpanHasAnyMaskForTest(const JoustVideoMode3LikeScanlineSpriteSpan *span)
{
	u8 i;

	if(span == NULL){
		return 0u;
	}
	for(i = 0u; i < span->byte_count && i < JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES; i++){
		if(span->mask[i] != 0u){
			return 1u;
		}
	}
	return 0u;
}

static void TestVideoMode3LikeScanlineSpriteSpanLists(void)
{
	JoustVideoMode3LikeScanlineSpriteRow rows[JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE];
	JoustVideoMode3LikeScanlineSpriteSpan spans[JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE];
	JoustVideoMode3LikeScanlineSpriteSpan expected[JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE];
	const JoustVideoMode3LikeScanlineSpriteSpan *internal;
	u8 scanline;
	u8 found = 0u;

	ResetAndStartOnePlayer();
	JoustVideoMode3Like_Init();
	JoustVideoMode3Like_BuildFrame();

	ASSERT_EQ_U8("mode3 null sprite span list out", JoustVideoMode3Like_BuildScanlineSpriteSpans(0u, NULL, JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE), 0u);
	ASSERT_EQ_U8("mode3 zero sprite span list cap", JoustVideoMode3Like_BuildScanlineSpriteSpans(0u, spans, 0u), 0u);
	ASSERT_EQ_U8("mode3 invalid sprite span list", JoustVideoMode3Like_BuildScanlineSpriteSpans(255u, spans, JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE), 0u);

	for(scanline = 0u; scanline < JOUST_VM3LIKE_SCANLINE_COUNT; scanline++){
		u8 row_count = JoustVideoMode3Like_BuildScanlineSpriteRows(scanline, rows, JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE);
		u8 expected_count = 0u;
		u8 count;
		u8 i;

		memset(expected, 0, sizeof(expected));
		for(i = 0u; i < row_count && expected_count < JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE; i++){
			JoustVideoMode3LikeScanlineSpriteSpan span;

			ASSERT_EQ_U8("mode3 expected span builds", JoustVideoMode3Like_BuildScanlineSpriteSpan(&rows[i], &span), 1u);
			if(SpanHasAnyMaskForTest(&span) == 0u){
				continue;
			}
			expected[expected_count] = span;
			expected_count = (u8)(expected_count + 1u);
		}

		memset(spans, 0xA5, sizeof(spans));
		count = JoustVideoMode3Like_BuildScanlineSpriteSpans(scanline, spans, JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE);
		ASSERT_EQ_U8("mode3 sprite span list count", count, expected_count);
		for(i = 0u; i < count; i++){
			u8 byte_offset;

			ASSERT_EQ_U8("mode3 sprite span list screen byte", spans[i].screen_byte, expected[i].screen_byte);
			ASSERT_EQ_U8("mode3 sprite span list byte count", spans[i].byte_count, expected[i].byte_count);
			ASSERT_TRUE("mode3 sprite span list has mask", SpanHasAnyMaskForTest(&spans[i]) != 0u);
			for(byte_offset = 0u; byte_offset < JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES; byte_offset++){
				ASSERT_EQ_U8("mode3 sprite span list data", spans[i].data[byte_offset], expected[i].data[byte_offset]);
				ASSERT_EQ_U8("mode3 sprite span list mask", spans[i].mask[byte_offset], expected[i].mask[byte_offset]);
			}
		}

		internal = JoustVideoMode3Like_BuildScanlineSpriteSpansToInternalBuffer(scanline);
		ASSERT_TRUE("mode3 internal sprite span pointer", internal == JoustVideoMode3Like_GetScanlineSpriteSpanBuffer());
		ASSERT_EQ_U8("mode3 internal sprite span count", JoustVideoMode3Like_GetScanlineSpriteSpanCount(), expected_count);
		for(i = 0u; i < expected_count; i++){
			u8 byte_offset;

			ASSERT_EQ_U8("mode3 internal sprite span screen byte", internal[i].screen_byte, expected[i].screen_byte);
			ASSERT_EQ_U8("mode3 internal sprite span byte count", internal[i].byte_count, expected[i].byte_count);
			for(byte_offset = 0u; byte_offset < JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES; byte_offset++){
				ASSERT_EQ_U8("mode3 internal sprite span data", internal[i].data[byte_offset], expected[i].data[byte_offset]);
				ASSERT_EQ_U8("mode3 internal sprite span mask", internal[i].mask[byte_offset], expected[i].mask[byte_offset]);
			}
		}
		if(expected_count != 0u){
			found = 1u;
		}
	}

	internal = JoustVideoMode3Like_BuildScanlineSpriteSpansToInternalBuffer(255u);
	ASSERT_TRUE("mode3 invalid internal sprite span pointer", internal == JoustVideoMode3Like_GetScanlineSpriteSpanBuffer());
	ASSERT_EQ_U8("mode3 invalid internal sprite span clears count", JoustVideoMode3Like_GetScanlineSpriteSpanCount(), 0u);
	ASSERT_EQ_U8("mode3 sprite span list found commands", found, 1u);
}


static void TestVideoMode3LikeFrameSpriteSpanCommands(void)
{
	JoustVideoMode3LikeScanlineSpriteSpan expected[JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE];
	const JoustVideoMode3LikeScanlineSpriteSpan *frame_spans;
	const u8 *byte_stream;
	const JoustVideoMode3LikeScanlineSpanRange *range;
	const JoustVideoMode3LikeScanlineCompactSpanRange *byte_range;
	const JoustVideoMode3LikeScanlineCompactByteRange *hot_byte_range;
	u16 expected_total = 0u;
	u16 expected_byte_total = 0u;
	u16 rebuilt_count;
	u16 scanline;
	u8 found = 0u;

	ResetAndStartOnePlayer();
	JoustVideoMode3Like_Init();
	JoustVideoMode3Like_BuildFrame();

	ASSERT_TRUE("mode3 frame span buffer pointer", JoustVideoMode3Like_GetFrameSpriteSpanBuffer() != NULL);
	ASSERT_TRUE("mode3 frame compact span buffer pointer", JoustVideoMode3Like_GetFrameSpriteSpanByteStreamBuffer() != NULL);
	ASSERT_EQ_U16("mode3 frame span overflow clear", JoustVideoMode3Like_GetFrameSpriteSpanOverflowCount(), 0u);
	ASSERT_EQ_U16("mode3 frame compact span overflow clear", JoustVideoMode3Like_GetFrameSpriteSpanByteStreamOverflowCount(), 0u);
	ASSERT_TRUE("mode3 invalid frame span range absent", JoustVideoMode3Like_GetScanlineSpriteSpanRange(255u) == NULL);
	ASSERT_TRUE("mode3 invalid frame compact span range absent", JoustVideoMode3Like_GetScanlineSpriteSpanByteRange(255u) == NULL);
	ASSERT_TRUE("mode3 invalid frame compact byte range absent", JoustVideoMode3Like_GetScanlineSpriteCompactByteRange(255u) == NULL);

	frame_spans = JoustVideoMode3Like_GetFrameSpriteSpanBuffer();
	byte_stream = JoustVideoMode3Like_GetFrameSpriteSpanByteStreamBuffer();
	for(scanline = 0u; scanline < JOUST_VM3LIKE_SCANLINE_COUNT; scanline++){
		u8 count;
		u8 i;

		memset(expected, 0, sizeof(expected));
		count = JoustVideoMode3Like_BuildScanlineSpriteSpans((u8)scanline, expected, JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE);
		range = JoustVideoMode3Like_GetScanlineSpriteSpanRange((u8)scanline);
		byte_range = JoustVideoMode3Like_GetScanlineSpriteSpanByteRange((u8)scanline);
		hot_byte_range = JoustVideoMode3Like_GetScanlineSpriteCompactByteRange((u8)scanline);
		ASSERT_TRUE("mode3 frame span range pointer", range != NULL);
		ASSERT_TRUE("mode3 frame compact span range pointer", byte_range != NULL);
		ASSERT_TRUE("mode3 frame compact byte range pointer", hot_byte_range != NULL);
		ASSERT_EQ_U16("mode3 frame span range start", range->start, expected_total);
		ASSERT_EQ_U8("mode3 frame span range count", range->count, count);
		ASSERT_EQ_U8("mode3 frame span range overflow", range->overflow_count, 0u);
		ASSERT_EQ_U16("mode3 frame compact span range start", byte_range->start, expected_byte_total);
		ASSERT_EQ_U16("mode3 frame compact byte range start", hot_byte_range->start, expected_byte_total);
		ASSERT_EQ_U8("mode3 frame compact span range span count", byte_range->span_count, count);
		ASSERT_EQ_U8("mode3 frame compact span range overflow", byte_range->overflow_count, 0u);
		for(i = 0u; i < count; i++){
			u8 byte_offset;
			u8 compact[JOUST_VM3LIKE_MAX_COMPACT_SPRITE_SPAN_BYTES];
			JoustVideoMode3LikeScanlineSpriteSpan decoded;
			u8 wrote;
			const JoustVideoMode3LikeScanlineSpriteSpan *actual = &frame_spans[(u16)(range->start + i)];

			ASSERT_EQ_U8("mode3 frame span screen byte", actual->screen_byte, expected[i].screen_byte);
			ASSERT_EQ_U8("mode3 frame span byte count", actual->byte_count, expected[i].byte_count);
			for(byte_offset = 0u; byte_offset < JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES; byte_offset++){
				ASSERT_EQ_U8("mode3 frame span data", actual->data[byte_offset], expected[i].data[byte_offset]);
				ASSERT_EQ_U8("mode3 frame span mask", actual->mask[byte_offset], expected[i].mask[byte_offset]);
			}
			wrote = JoustVideoMode3Like_WriteCompactSpriteSpan(&expected[i], compact, sizeof(compact));
			ASSERT_TRUE("mode3 frame compact span write", wrote != 0u);
			ASSERT_EQ_U8("mode3 frame compact span decode", JoustVideoMode3Like_ReadCompactSpriteSpan(&byte_stream[expected_byte_total], wrote, &decoded), wrote);
			ASSERT_EQ_U8("mode3 frame compact span screen byte", decoded.screen_byte, expected[i].screen_byte);
			ASSERT_EQ_U8("mode3 frame compact span byte count", decoded.byte_count, expected[i].byte_count);
			for(byte_offset = 0u; byte_offset < wrote; byte_offset++){
				ASSERT_EQ_U8("mode3 frame compact span stream byte", byte_stream[(u16)(expected_byte_total + byte_offset)], compact[byte_offset]);
			}
			expected_byte_total = (u16)(expected_byte_total + wrote);
		}
		ASSERT_EQ_U16("mode3 frame compact span range bytes", byte_range->byte_count, (u16)(expected_byte_total - byte_range->start));
		ASSERT_EQ_U16("mode3 frame compact byte range bytes", hot_byte_range->byte_count, byte_range->byte_count);
		expected_total = (u16)(expected_total + count);
		if(count != 0u){
			found = 1u;
		}
	}
	ASSERT_EQ_U16("mode3 frame span total", JoustVideoMode3Like_GetFrameSpriteSpanCount(), expected_total);
	ASSERT_EQ_U16("mode3 frame compact span bytes", JoustVideoMode3Like_GetFrameSpriteSpanByteStreamBytesUsed(), expected_byte_total);
	ASSERT_EQ_U16("mode3 frame span stats count", JoustVideoMode3Like_GetStats()->frame_sprite_span_count, expected_total);
	ASSERT_EQ_U16("mode3 frame span stats overflow", JoustVideoMode3Like_GetStats()->frame_sprite_span_overflow_count, 0u);
	ASSERT_EQ_U16("mode3 frame compact span stats overflow", JoustVideoMode3Like_GetStats()->frame_sprite_span_byte_stream_overflow_count, 0u);
	ASSERT_EQ_U16("mode3 frame span stats range bytes", JoustVideoMode3Like_GetStats()->scanline_span_range_bytes, (u16)((u16)JOUST_VM3LIKE_SCANLINE_COUNT * JOUST_VM3LIKE_SCANLINE_SPAN_RANGE_BYTES));
	ASSERT_EQ_U16("mode3 frame compact span stats range bytes", JoustVideoMode3Like_GetStats()->scanline_compact_span_range_bytes, (u16)((u16)JOUST_VM3LIKE_SCANLINE_COUNT * JOUST_VM3LIKE_SCANLINE_COMPACT_SPAN_RANGE_BYTES));
	ASSERT_EQ_U16("mode3 frame compact byte stats range bytes", JoustVideoMode3Like_GetStats()->scanline_compact_byte_range_bytes, (u16)((u16)JOUST_VM3LIKE_SCANLINE_COUNT * JOUST_VM3LIKE_SCANLINE_COMPACT_BYTE_RANGE_BYTES));
	ASSERT_EQ_U32("mode3 frame span stats command bytes", JoustVideoMode3Like_GetStats()->frame_sprite_span_command_bytes, (u32)expected_total * (u32)JOUST_VM3LIKE_SPRITE_SPAN_COMMAND_BYTES);
	ASSERT_EQ_U32("mode3 frame compact span stats bytes", JoustVideoMode3Like_GetStats()->frame_sprite_span_compact_bytes, expected_byte_total);
	ASSERT_EQ_U32("mode3 frame span stats stream bytes", JoustVideoMode3Like_GetStats()->frame_span_stream_bytes, JoustVideoMode3Like_GetStats()->frame_sprite_span_command_bytes + JoustVideoMode3Like_GetStats()->scanline_span_range_bytes);
	ASSERT_EQ_U32("mode3 frame compact span stats stream bytes", JoustVideoMode3Like_GetStats()->frame_compact_span_stream_bytes, JoustVideoMode3Like_GetStats()->frame_sprite_span_compact_bytes + JoustVideoMode3Like_GetStats()->scanline_compact_span_range_bytes);
	ASSERT_EQ_U32("mode3 frame compact render stats stream bytes", JoustVideoMode3Like_GetStats()->frame_compact_render_stream_bytes, JoustVideoMode3Like_GetStats()->frame_sprite_span_compact_bytes + JoustVideoMode3Like_GetStats()->scanline_compact_byte_range_bytes);
	ASSERT_TRUE("mode3 frame span found commands", found != 0u);

	rebuilt_count = JoustVideoMode3Like_RebuildFrameSpriteSpanCommands();
	ASSERT_EQ_U16("mode3 frame span rebuild count", rebuilt_count, expected_total);
	ASSERT_EQ_U16("mode3 frame span rebuild public count", JoustVideoMode3Like_GetFrameSpriteSpanCount(), expected_total);
	ASSERT_EQ_U16("mode3 frame compact span rebuild bytes", JoustVideoMode3Like_RebuildFrameSpriteSpanByteStream(), expected_byte_total);
	ASSERT_EQ_U16("mode3 frame compact span rebuild public bytes", JoustVideoMode3Like_GetFrameSpriteSpanByteStreamBytesUsed(), expected_byte_total);
}


static u8 ExpectedMode3LikeScanlinePixel(u8 scanline, u8 x)
{
	const JoustVideoMode3LikeScanlineSprites *line = JoustVideoMode3Like_GetScanlineSprites(scanline);
	const JoustUzeboxSprite *sprites = JoustVideoMode3Like_GetSprites();
	u8 expected = JoustVideoMode3Like_ReadBackgroundPixel(x, scanline);
	u8 i;

	if(line == NULL){
		return 0u;
	}
	for(i = 0u; i < line->count; i++){
		const JoustUzeboxSprite *sprite = &sprites[line->sprite_index[i]];
		if(x >= sprite->x && x < (u8)(sprite->x + JOUST_VM3LIKE_PIXELS_PER_TILE)){
			u8 local_x = (u8)(x - sprite->x);
			u8 local_y = (u8)(scanline - sprite->y);
			u8 ci = JoustVideoMode3Like_ReadSpritePixel(sprite, local_x, local_y);
			if(ci != 0u){
				expected = ci;
			}
		}
	}
	return expected;
}

static void TestVideoMode3LikeScanlineRenderer(void)
{
	u8 pixels[JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT];
	const u8 *internal;
	u8 scanlines[4];
	u8 i;

	ResetAndStartOnePlayer();
	JoustVideoMode3Like_Init();
	JoustVideoMode3Like_BuildFrame();

	scanlines[0] = 0u;
	scanlines[1] = 32u;
	scanlines[2] = JoustVideoMode3Like_GetStats()->busiest_scanline;
	scanlines[3] = 191u;

	for(i = 0u; i < 4u; i++){
		u8 x;
		JoustVideoMode3Like_RenderScanline(scanlines[i], pixels);
		for(x = 0u; x < JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT; x++){
			ASSERT_EQ_U8("mode3 rendered scanline pixel", pixels[x], ExpectedMode3LikeScanlinePixel(scanlines[i], x));
		}
	}

	memset(pixels, 0xA5, sizeof(pixels));
	JoustVideoMode3Like_RenderScanline(255u, pixels);
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT; i++){
		ASSERT_EQ_U8("mode3 invalid scanline clears output", pixels[i], 0u);
	}

	internal = JoustVideoMode3Like_RenderScanlineToInternalBuffer(scanlines[2]);
	ASSERT_TRUE("mode3 internal scanline buffer pointer", internal == JoustVideoMode3Like_GetScanlinePixelBuffer());
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT; i++){
		ASSERT_EQ_U8("mode3 internal scanline pixel", internal[i], ExpectedMode3LikeScanlinePixel(scanlines[2], i));
	}
}

static void TestVideoMode3LikePackedScanlineRenderer(void)
{
	u8 pixels[JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT];
	u8 packed[JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT];
	u8 repacked[JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT];
	u8 direct[JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT];
	u8 span_rendered[JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT];
	u8 frame_span_rendered[JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT];
	u8 compact_span_rendered[JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT];
	u8 compact_byte_rendered[JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT];
	u8 compact_frame_span_rendered[JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT];
	u8 compact_stream[JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE * JOUST_VM3LIKE_MAX_COMPACT_SPRITE_SPAN_BYTES];
	JoustVideoMode3LikeScanlineSpriteSpan spans[JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE];
	const u8 *internal;
	u8 scanline;
	u16 compact_bytes;
	u8 span_count;
	u8 i;

	ResetAndStartOnePlayer();
	JoustVideoMode3Like_Init();
	JoustVideoMode3Like_BuildFrame();
	scanline = JoustVideoMode3Like_GetStats()->costliest_scanline;
	JoustVideoMode3Like_RenderScanline(scanline, pixels);

	memset(packed, 0xEE, sizeof(packed));
	JoustVideoMode3Like_PackPixels4bpp(pixels, packed);
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		u8 left = (u8)(packed[i] >> 4u);
		u8 right = (u8)(packed[i] & 0x0Fu);
		ASSERT_EQ_U8("mode3 packed left nibble", left, pixels[(u8)(i << 1u)]);
		ASSERT_EQ_U8("mode3 packed right nibble", right, pixels[(u8)((i << 1u) + 1u)]);
	}

	memset(repacked, 0xDD, sizeof(repacked));
	JoustVideoMode3Like_RenderScanlinePacked(scanline, repacked);
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		ASSERT_EQ_U8("mode3 packed scanline byte", repacked[i], packed[i]);
	}

	memset(direct, 0xCC, sizeof(direct));
	JoustVideoMode3Like_RenderScanlinePackedDirect(scanline, direct);
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		ASSERT_EQ_U8("mode3 direct packed scanline byte", direct[i], packed[i]);
	}

	memset(span_rendered, 0xBB, sizeof(span_rendered));
	span_count = JoustVideoMode3Like_BuildScanlineSpriteSpans(scanline, spans, JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE);
	JoustVideoMode3Like_RenderScanlinePackedFromSpans(scanline, spans, span_count, span_rendered);
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		ASSERT_EQ_U8("mode3 span-rendered packed scanline byte", span_rendered[i], packed[i]);
	}

	compact_bytes = 0u;
	for(i = 0u; i < span_count; i++){
		u8 wrote = JoustVideoMode3Like_WriteCompactSpriteSpan(&spans[i], &compact_stream[compact_bytes], JOUST_VM3LIKE_MAX_COMPACT_SPRITE_SPAN_BYTES);

		ASSERT_TRUE("mode3 packed scanline compact span writes", wrote != 0u);
		compact_bytes = (u16)(compact_bytes + wrote);
	}
	memset(compact_span_rendered, 0xB8, sizeof(compact_span_rendered));
	JoustVideoMode3Like_RenderScanlinePackedFromCompactSpans(scanline, compact_stream, compact_bytes, span_count, compact_span_rendered);
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		ASSERT_EQ_U8("mode3 compact-span-rendered packed scanline byte", compact_span_rendered[i], packed[i]);
	}

	memset(compact_byte_rendered, 0xB7, sizeof(compact_byte_rendered));
	JoustVideoMode3Like_RenderScanlinePackedFromCompactBytes(scanline, compact_stream, compact_bytes, compact_byte_rendered);
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		ASSERT_EQ_U8("mode3 compact-byte-rendered packed scanline byte", compact_byte_rendered[i], packed[i]);
	}

	memset(frame_span_rendered, 0xBA, sizeof(frame_span_rendered));
	JoustVideoMode3Like_RenderScanlinePackedFromFrameSpans(scanline, frame_span_rendered);
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		ASSERT_EQ_U8("mode3 frame-span-rendered packed scanline byte", frame_span_rendered[i], packed[i]);
	}

	memset(compact_frame_span_rendered, 0xB9, sizeof(compact_frame_span_rendered));
	JoustVideoMode3Like_RenderScanlinePackedFromCompactFrameSpans(scanline, compact_frame_span_rendered);
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		ASSERT_EQ_U8("mode3 compact-frame-span-rendered packed scanline byte", compact_frame_span_rendered[i], packed[i]);
	}

	memset(span_rendered, 0xAB, sizeof(span_rendered));
	JoustVideoMode3Like_RenderScanlinePackedFromSpans(255u, spans, span_count, span_rendered);
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		ASSERT_EQ_U8("mode3 invalid span-rendered byte clears", span_rendered[i], 0u);
	}

	memset(frame_span_rendered, 0xAD, sizeof(frame_span_rendered));
	JoustVideoMode3Like_RenderScanlinePackedFromFrameSpans(255u, frame_span_rendered);
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		ASSERT_EQ_U8("mode3 invalid frame-span-rendered byte clears", frame_span_rendered[i], 0u);
	}

	memset(compact_span_rendered, 0xAE, sizeof(compact_span_rendered));
	JoustVideoMode3Like_RenderScanlinePackedFromCompactSpans(255u, compact_stream, compact_bytes, span_count, compact_span_rendered);
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		ASSERT_EQ_U8("mode3 invalid compact-span-rendered byte clears", compact_span_rendered[i], 0u);
	}

	memset(compact_byte_rendered, 0xA7, sizeof(compact_byte_rendered));
	JoustVideoMode3Like_RenderScanlinePackedFromCompactBytes(255u, compact_stream, compact_bytes, compact_byte_rendered);
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		ASSERT_EQ_U8("mode3 invalid compact-byte-rendered byte clears", compact_byte_rendered[i], 0u);
	}

	memset(compact_frame_span_rendered, 0xAC, sizeof(compact_frame_span_rendered));
	JoustVideoMode3Like_RenderScanlinePackedFromCompactFrameSpans(255u, compact_frame_span_rendered);
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		ASSERT_EQ_U8("mode3 invalid compact-frame-span-rendered byte clears", compact_frame_span_rendered[i], 0u);
	}

	internal = JoustVideoMode3Like_RenderScanlinePackedDirectToInternalBuffer(scanline);
	ASSERT_TRUE("mode3 direct internal packed buffer pointer", internal == JoustVideoMode3Like_GetScanlinePackedBuffer());
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		ASSERT_EQ_U8("mode3 direct internal packed byte", internal[i], packed[i]);
	}

	internal = JoustVideoMode3Like_RenderScanlinePackedToInternalBuffer(scanline);
	ASSERT_TRUE("mode3 internal packed buffer pointer", internal == JoustVideoMode3Like_GetScanlinePackedBuffer());
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		ASSERT_EQ_U8("mode3 internal packed byte", internal[i], packed[i]);
	}

	memset(repacked, 0xDD, sizeof(repacked));
	JoustVideoMode3Like_RenderScanlinePacked(255u, repacked);
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		ASSERT_EQ_U8("mode3 invalid packed byte clears", repacked[i], 0u);
	}

	memset(direct, 0xCC, sizeof(direct));
	JoustVideoMode3Like_RenderScanlinePackedDirect(255u, direct);
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		ASSERT_EQ_U8("mode3 invalid direct packed byte clears", direct[i], 0u);
	}
}

static void TestVideoMode3LikeDirtyTileTracking(void)
{
	const JoustVideoMode3LikeDirtyRegion *region;
	const JoustVideoMode3LikeStats *stats;
	const u8 *dirty;
	u16 i;
	u16 count = 0u;

	ResetAndStartOnePlayer();
	JoustVideoMode3Like_Init();
	JoustVideoMode3Like_BuildFrame();
	region = JoustVideoMode3Like_GetDirtyRegion();
	stats = JoustVideoMode3Like_GetStats();
	dirty = JoustVideoMode3Like_GetDirtyTiles();
	ASSERT_TRUE("mode3 dirty pointer", dirty != NULL);
	ASSERT_EQ_U16("mode3 first frame all dirty region count", region->count, JOUST_VM3LIKE_TILE_COUNT);
	ASSERT_EQ_U16("mode3 first frame all dirty stats count", stats->dirty_tile_count, JOUST_VM3LIKE_TILE_COUNT);
	ASSERT_EQ_U8("mode3 first dirty min col", region->min_col, 0u);
	ASSERT_EQ_U8("mode3 first dirty min row", region->min_row, 0u);
	ASSERT_EQ_U8("mode3 first dirty max col", region->max_col, (u8)(JOUST_VM3LIKE_TILE_COLUMNS - 1u));
	ASSERT_EQ_U8("mode3 first dirty max row", region->max_row, (u8)(JOUST_VM3LIKE_TILE_ROWS - 1u));
	for(i = 0u; i < JOUST_VM3LIKE_TILE_COUNT; i++){
		count = (u16)(count + dirty[i]);
	}
	ASSERT_EQ_U16("mode3 first dirty flag count", count, JOUST_VM3LIKE_TILE_COUNT);

	JoustVideoMode3Like_BuildFrame();
	region = JoustVideoMode3Like_GetDirtyRegion();
	stats = JoustVideoMode3Like_GetStats();
	ASSERT_EQ_U16("mode3 unchanged frame no dirty region", region->count, 0u);
	ASSERT_EQ_U16("mode3 unchanged frame no dirty stats", stats->dirty_tile_count, 0u);

	JoustVideoMode3Like_MarkTileDirty(3u, 4u);
	JoustVideoMode3Like_MarkTileDirty(3u, 4u);
	JoustVideoMode3Like_MarkTileDirty(10u, 12u);
	region = JoustVideoMode3Like_GetDirtyRegion();
	stats = JoustVideoMode3Like_GetStats();
	ASSERT_EQ_U16("mode3 manual dirty dedupe count", region->count, 2u);
	ASSERT_EQ_U16("mode3 manual dirty stats count", stats->dirty_tile_count, 2u);
	ASSERT_EQ_U8("mode3 manual dirty min col", region->min_col, 3u);
	ASSERT_EQ_U8("mode3 manual dirty min row", region->min_row, 4u);
	ASSERT_EQ_U8("mode3 manual dirty max col", region->max_col, 10u);
	ASSERT_EQ_U8("mode3 manual dirty max row", region->max_row, 12u);
	ASSERT_EQ_U8("mode3 manual dirty tile set", JoustVideoMode3Like_IsTileDirty(3u, 4u), 1u);
	ASSERT_EQ_U8("mode3 manual dirty tile absent", JoustVideoMode3Like_IsTileDirty(4u, 4u), 0u);
	ASSERT_EQ_U8("mode3 dirty out of bounds", JoustVideoMode3Like_IsTileDirty(20u, 0u), 0u);

	JoustVideoMode3Like_ClearDirtyTiles();
	region = JoustVideoMode3Like_GetDirtyRegion();
	stats = JoustVideoMode3Like_GetStats();
	ASSERT_EQ_U16("mode3 dirty clear region", region->count, 0u);
	ASSERT_EQ_U16("mode3 dirty clear stats", stats->dirty_tile_count, 0u);
	ASSERT_EQ_U8("mode3 dirty clear tile", JoustVideoMode3Like_IsTileDirty(3u, 4u), 0u);
}


static void TestVideoMode3LikeVramUpdateCommands(void)
{
	const JoustVideoMode3LikeVramUpdateCommand *commands;
	const JoustVideoMode3LikeStats *stats;
	const u8 *tile_vram;
	u8 mirror[JOUST_VM3LIKE_TILE_COUNT];
	u16 i;

	ResetAndStartOnePlayer();
	JoustVideoMode3Like_Init();
	JoustVideoMode3Like_BuildFrame();
	commands = JoustVideoMode3Like_GetVramUpdateCommands();
	stats = JoustVideoMode3Like_GetStats();
	tile_vram = JoustVideoMode3Like_GetTileVram();
	ASSERT_TRUE("mode3 update command pointer", commands != NULL);
	ASSERT_EQ_U16("mode3 first frame update count", JoustVideoMode3Like_GetVramUpdateCount(), JOUST_VM3LIKE_TILE_COUNT);
	ASSERT_EQ_U16("mode3 first frame stats update count", stats->vram_update_count, JOUST_VM3LIKE_TILE_COUNT);
	ASSERT_EQ_U16("mode3 first frame update overflow", JoustVideoMode3Like_GetVramUpdateOverflowCount(), 0u);
	for(i = 0u; i < JOUST_VM3LIKE_TILE_COUNT; i++){
		ASSERT_EQ_U16("mode3 update command tile index", commands[i].tile_index, i);
		ASSERT_EQ_U8("mode3 update command tile id", commands[i].tile_id, tile_vram[i]);
	}

	memset(mirror, 0xEE, sizeof(mirror));
	JoustVideoMode3Like_ApplyVramUpdateCommands(mirror, JOUST_VM3LIKE_TILE_COUNT);
	for(i = 0u; i < JOUST_VM3LIKE_TILE_COUNT; i++){
		ASSERT_EQ_U8("mode3 update command apply full", mirror[i], tile_vram[i]);
	}

	JoustVideoMode3Like_BuildFrame();
	ASSERT_EQ_U16("mode3 unchanged update count", JoustVideoMode3Like_GetVramUpdateCount(), 0u);
	ASSERT_EQ_U16("mode3 unchanged update stats count", JoustVideoMode3Like_GetStats()->vram_update_count, 0u);

	JoustVideoMode3Like_MarkTileDirty(3u, 4u);
	JoustVideoMode3Like_MarkTileDirty(10u, 12u);
	commands = JoustVideoMode3Like_GetVramUpdateCommands();
	ASSERT_EQ_U16("mode3 manual update count", JoustVideoMode3Like_GetVramUpdateCount(), 2u);
	ASSERT_EQ_U16("mode3 manual update first index", commands[0].tile_index, (u16)((4u * JOUST_VM3LIKE_TILE_COLUMNS) + 3u));
	ASSERT_EQ_U16("mode3 manual update second index", commands[1].tile_index, (u16)((12u * JOUST_VM3LIKE_TILE_COLUMNS) + 10u));
	memset(mirror, 0xEE, sizeof(mirror));
	JoustVideoMode3Like_ApplyVramUpdateCommands(mirror, JOUST_VM3LIKE_TILE_COUNT);
	ASSERT_EQ_U8("mode3 manual update applied first", mirror[(4u * JOUST_VM3LIKE_TILE_COLUMNS) + 3u], tile_vram[(4u * JOUST_VM3LIKE_TILE_COLUMNS) + 3u]);
	ASSERT_EQ_U8("mode3 manual update applied second", mirror[(12u * JOUST_VM3LIKE_TILE_COLUMNS) + 10u], tile_vram[(12u * JOUST_VM3LIKE_TILE_COLUMNS) + 10u]);
	ASSERT_EQ_U8("mode3 manual update untouched", mirror[0], 0xEEu);

	JoustVideoMode3Like_RebuildVramUpdateCommands();
	ASSERT_EQ_U16("mode3 rebuild update count", JoustVideoMode3Like_GetVramUpdateCount(), 2u);
	JoustVideoMode3Like_ClearDirtyTiles();
	ASSERT_EQ_U16("mode3 clear update count", JoustVideoMode3Like_GetVramUpdateCount(), 0u);
}

static void TestVideoMode3LikeCostEstimate(void)
{
	const JoustVideoMode3LikeCostEstimate *cost;
	const JoustVideoMode3LikeStats *stats;
	const JoustUzeboxSprite *sprites;
	u32 refs = 0u;
	u32 tests = 0u;
	u32 opaque = 0u;
	u32 span_count = 0u;
	u32 span_patch_bytes = 0u;
	u32 span_command_bytes = 0u;
	u32 span_compact_bytes = 0u;
	u16 max_line_ops = 0u;
	u16 max_line_tests = 0u;
	u16 max_span_command_bytes = 0u;
	u16 max_span_compact_bytes = 0u;
	u8 max_span_count = 0u;
	u8 max_span_patch_bytes = 0u;
	u8 costliest_scanline = 0u;
	u8 busiest_span_scanline = 0u;
	u8 busiest_compact_span_scanline = 0u;
	u16 scanline;

	ResetAndStartOnePlayer();
	JoustVideoMode3Like_Init();
	JoustVideoMode3Like_BuildFrame();
	cost = JoustVideoMode3Like_GetCostEstimate();
	stats = JoustVideoMode3Like_GetStats();
	sprites = JoustVideoMode3Like_GetSprites();
	ASSERT_TRUE("mode3 cost pointer", cost != NULL);
	ASSERT_EQ_U32("mode3 cost background pixels", cost->background_pixels, (u32)JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT * (u32)JOUST_VM3LIKE_SCANLINE_COUNT);
	ASSERT_EQ_U16("mode3 cost packed scanline bytes", cost->packed_scanline_bytes, JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT);
	ASSERT_EQ_U32("mode3 cost packed frame bytes", cost->packed_frame_bytes, (u32)JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT * (u32)JOUST_VM3LIKE_SCANLINE_COUNT);
	ASSERT_EQ_U16("mode3 cost dirty first frame", cost->dirty_tile_count, JOUST_VM3LIKE_TILE_COUNT);
	ASSERT_EQ_U16("mode3 cost vram update first frame", cost->vram_update_count, JOUST_VM3LIKE_TILE_COUNT);
	ASSERT_EQ_U8("mode3 cost sprite count", cost->sprite_cell_count, stats->sprite_count);
	ASSERT_EQ_U8("mode3 cost busiest scanline", cost->busiest_scanline, stats->busiest_scanline);
	ASSERT_EQ_U8("mode3 cost busiest count", cost->busiest_scanline_sprite_count, stats->busiest_scanline_sprite_count);
	ASSERT_EQ_U8("mode3 cost scanline overflow", cost->scanline_overflow_count, stats->scanline_overflow_count);
	ASSERT_EQ_U16("mode3 cost frame span count", cost->frame_sprite_span_count, JoustVideoMode3Like_GetFrameSpriteSpanCount());
	ASSERT_EQ_U16("mode3 cost frame span overflow", cost->frame_sprite_span_overflow_count, JoustVideoMode3Like_GetFrameSpriteSpanOverflowCount());
	ASSERT_EQ_U16("mode3 cost frame compact span bytes", cost->frame_sprite_span_byte_stream_used, JoustVideoMode3Like_GetFrameSpriteSpanByteStreamBytesUsed());
	ASSERT_EQ_U16("mode3 cost frame compact span overflow", cost->frame_sprite_span_byte_stream_overflow_count, JoustVideoMode3Like_GetFrameSpriteSpanByteStreamOverflowCount());
	ASSERT_EQ_U16("mode3 cost range bytes", cost->scanline_span_range_bytes, (u16)((u16)JOUST_VM3LIKE_SCANLINE_COUNT * JOUST_VM3LIKE_SCANLINE_SPAN_RANGE_BYTES));
	ASSERT_EQ_U16("mode3 cost compact range bytes", cost->scanline_compact_span_range_bytes, (u16)((u16)JOUST_VM3LIKE_SCANLINE_COUNT * JOUST_VM3LIKE_SCANLINE_COMPACT_SPAN_RANGE_BYTES));
	ASSERT_EQ_U16("mode3 cost compact byte range bytes", cost->scanline_compact_byte_range_bytes, (u16)((u16)JOUST_VM3LIKE_SCANLINE_COUNT * JOUST_VM3LIKE_SCANLINE_COMPACT_BYTE_RANGE_BYTES));
	ASSERT_TRUE("mode3 cost invalid line absent", JoustVideoMode3Like_GetScanlineCost(255u) == NULL);

	for(scanline = 0u; scanline < JOUST_VM3LIKE_SCANLINE_COUNT; scanline++){
		const JoustVideoMode3LikeScanlineSprites *line = JoustVideoMode3Like_GetScanlineSprites((u8)scanline);
		const JoustVideoMode3LikeScanlineCost *line_cost = JoustVideoMode3Like_GetScanlineCost((u8)scanline);
		JoustVideoMode3LikeScanlineSpriteSpan spans[JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE];
		u16 line_tests = 0u;
		u16 line_opaque = 0u;
		u16 line_ops;
		u16 line_span_command_bytes;
		u16 line_span_compact_bytes = 0u;
		u8 line_span_count;
		u8 line_span_patch_bytes = 0u;
		u8 i;

		ASSERT_TRUE("mode3 cost line exists", line != NULL);
		ASSERT_TRUE("mode3 cost line cost exists", line_cost != NULL);
		refs += line->count;
		for(i = 0u; i < line->count; i++){
			const JoustUzeboxSprite *sprite = &sprites[line->sprite_index[i]];
			u8 local_y = (u8)(scanline - sprite->y);
			u8 local_x;

			for(local_x = 0u; local_x < JOUST_VM3LIKE_PIXELS_PER_TILE; local_x++){
				u16 screen_x = (u16)sprite->x + local_x;
				u8 color;

				if(screen_x >= JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT){
					continue;
				}
				line_tests = (u16)(line_tests + 1u);
				color = JoustVideoMode3Like_ReadSpritePixel(sprite, local_x, local_y);
				if(color != 0u){
					line_opaque = (u16)(line_opaque + 1u);
				}
			}
		}
		line_span_count = JoustVideoMode3Like_BuildScanlineSpriteSpans((u8)scanline, spans, JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE);
		for(i = 0u; i < line_span_count; i++){
			u8 compact[JOUST_VM3LIKE_MAX_COMPACT_SPRITE_SPAN_BYTES];
			u8 wrote;
			line_span_patch_bytes = (u8)(line_span_patch_bytes + spans[i].byte_count);
			wrote = JoustVideoMode3Like_WriteCompactSpriteSpan(&spans[i], compact, sizeof(compact));
			ASSERT_TRUE("mode3 line cost compact span writes", wrote != 0u);
			line_span_compact_bytes = (u16)(line_span_compact_bytes + wrote);
		}
		line_span_command_bytes = (u16)((u16)line_span_count * JOUST_VM3LIKE_SPRITE_SPAN_COMMAND_BYTES);
		tests += line_tests;
		opaque += line_opaque;
		span_count += line_span_count;
		span_patch_bytes += line_span_patch_bytes;
		span_command_bytes += line_span_command_bytes;
		span_compact_bytes += line_span_compact_bytes;
		line_ops = (u16)(JOUST_VM3LIKE_BACKGROUND_PIXELS_PER_SCANLINE + line_tests);
		ASSERT_EQ_U16("mode3 line cost background", line_cost->background_pixels, JOUST_VM3LIKE_BACKGROUND_PIXELS_PER_SCANLINE);
		ASSERT_EQ_U8("mode3 line cost refs", line_cost->sprite_scanline_refs, line->count);
		ASSERT_EQ_U8("mode3 line cost overflow", line_cost->sprite_overflow_count, line->overflow_count);
		ASSERT_EQ_U16("mode3 line cost tests", line_cost->sprite_pixel_tests, line_tests);
		ASSERT_EQ_U16("mode3 line cost opaque", line_cost->sprite_opaque_pixels, line_opaque);
		ASSERT_EQ_U8("mode3 line cost span count", line_cost->sprite_span_count, line_span_count);
		ASSERT_EQ_U8("mode3 line cost span patch bytes", line_cost->sprite_span_patch_bytes, line_span_patch_bytes);
		ASSERT_EQ_U16("mode3 line cost span command bytes", line_cost->sprite_span_command_bytes, line_span_command_bytes);
		ASSERT_EQ_U16("mode3 line cost span compact bytes", line_cost->sprite_span_compact_bytes, line_span_compact_bytes);
		ASSERT_EQ_U16("mode3 line cost ops", line_cost->estimated_pixel_ops, line_ops);
		if(line_span_count > max_span_count ||
			(line_span_count == max_span_count && line_span_patch_bytes > max_span_patch_bytes)){
			max_span_count = line_span_count;
			max_span_patch_bytes = line_span_patch_bytes;
			max_span_command_bytes = line_span_command_bytes;
			max_span_compact_bytes = line_span_compact_bytes;
			busiest_span_scanline = (u8)scanline;
		}
		if(line_span_compact_bytes > max_span_compact_bytes){
			max_span_compact_bytes = line_span_compact_bytes;
			busiest_compact_span_scanline = (u8)scanline;
		}
		if(line_ops > max_line_ops){
			max_line_ops = line_ops;
			max_line_tests = line_tests;
			costliest_scanline = (u8)scanline;
		}
	}
	ASSERT_EQ_U32("mode3 cost scanline refs", cost->sprite_scanline_refs, refs);
	ASSERT_EQ_U32("mode3 cost sprite pixel tests", cost->sprite_pixel_tests, tests);
	ASSERT_EQ_U32("mode3 cost opaque sprite pixels", cost->sprite_opaque_pixels, opaque);
	ASSERT_EQ_U32("mode3 cost sprite span count", cost->sprite_span_count, span_count);
	ASSERT_EQ_U32("mode3 cost sprite span patch bytes", cost->sprite_span_patch_bytes, span_patch_bytes);
	ASSERT_EQ_U32("mode3 cost sprite span command bytes", cost->sprite_span_command_bytes, span_command_bytes);
	ASSERT_EQ_U32("mode3 cost sprite span compact bytes", cost->sprite_span_compact_bytes, span_compact_bytes);
	ASSERT_EQ_U16("mode3 cost frame span count matches total", cost->frame_sprite_span_count, (u16)span_count);
	ASSERT_EQ_U32("mode3 cost frame span command bytes", cost->frame_sprite_span_command_bytes, span_command_bytes);
	ASSERT_EQ_U32("mode3 cost frame span compact bytes", cost->frame_sprite_span_compact_bytes, span_compact_bytes);
	ASSERT_EQ_U32("mode3 cost frame span stream bytes", cost->frame_span_stream_bytes, cost->frame_sprite_span_command_bytes + cost->scanline_span_range_bytes);
	ASSERT_EQ_U32("mode3 cost frame compact span stream bytes", cost->frame_compact_span_stream_bytes, cost->frame_sprite_span_compact_bytes + cost->scanline_compact_span_range_bytes);
	ASSERT_EQ_U32("mode3 cost frame compact render stream bytes", cost->frame_compact_render_stream_bytes, cost->frame_sprite_span_compact_bytes + cost->scanline_compact_byte_range_bytes);
	ASSERT_EQ_U32("mode3 cost total pixel ops", cost->estimated_pixel_ops, cost->background_pixels + cost->sprite_pixel_tests);
	ASSERT_EQ_U16("mode3 cost max line ops", cost->max_scanline_pixel_ops, max_line_ops);
	ASSERT_EQ_U16("mode3 cost max line tests", cost->max_scanline_sprite_pixel_tests, max_line_tests);
	ASSERT_EQ_U8("mode3 cost costliest line", cost->costliest_scanline, costliest_scanline);
	ASSERT_EQ_U8("mode3 cost max span count", cost->max_scanline_sprite_span_count, max_span_count);
	ASSERT_EQ_U8("mode3 cost max span patch bytes", cost->max_scanline_sprite_span_patch_bytes, max_span_patch_bytes);
	ASSERT_EQ_U16("mode3 cost max span command bytes", cost->max_scanline_sprite_span_command_bytes, max_span_command_bytes);
	ASSERT_EQ_U16("mode3 cost max span compact bytes", cost->max_scanline_sprite_span_compact_bytes, max_span_compact_bytes);
	ASSERT_EQ_U8("mode3 cost busiest span line", cost->busiest_span_scanline, busiest_span_scanline);
	ASSERT_EQ_U8("mode3 cost busiest compact span line", cost->busiest_compact_span_scanline, busiest_compact_span_scanline);
	ASSERT_EQ_U32("mode3 cost stats total ops", stats->estimated_pixel_ops, cost->estimated_pixel_ops);
	ASSERT_EQ_U32("mode3 cost stats sprite tests", stats->estimated_sprite_pixel_tests, cost->sprite_pixel_tests);
	ASSERT_EQ_U32("mode3 cost stats sprite span count", stats->sprite_span_count, cost->sprite_span_count);
	ASSERT_EQ_U32("mode3 cost stats sprite span patch bytes", stats->sprite_span_patch_bytes, cost->sprite_span_patch_bytes);
	ASSERT_EQ_U32("mode3 cost stats sprite span command bytes", stats->sprite_span_command_bytes, cost->sprite_span_command_bytes);
	ASSERT_EQ_U32("mode3 cost stats sprite span compact bytes", stats->sprite_span_compact_bytes, cost->sprite_span_compact_bytes);
	ASSERT_EQ_U16("mode3 cost stats frame span count", stats->frame_sprite_span_count, cost->frame_sprite_span_count);
	ASSERT_EQ_U16("mode3 cost stats frame span overflow", stats->frame_sprite_span_overflow_count, cost->frame_sprite_span_overflow_count);
	ASSERT_EQ_U16("mode3 cost stats frame compact span bytes", stats->frame_sprite_span_byte_stream_used, cost->frame_sprite_span_byte_stream_used);
	ASSERT_EQ_U16("mode3 cost stats frame compact span overflow", stats->frame_sprite_span_byte_stream_overflow_count, cost->frame_sprite_span_byte_stream_overflow_count);
	ASSERT_EQ_U16("mode3 cost stats range bytes", stats->scanline_span_range_bytes, cost->scanline_span_range_bytes);
	ASSERT_EQ_U16("mode3 cost stats compact range bytes", stats->scanline_compact_span_range_bytes, cost->scanline_compact_span_range_bytes);
	ASSERT_EQ_U16("mode3 cost stats compact byte range bytes", stats->scanline_compact_byte_range_bytes, cost->scanline_compact_byte_range_bytes);
	ASSERT_EQ_U32("mode3 cost stats frame span command bytes", stats->frame_sprite_span_command_bytes, cost->frame_sprite_span_command_bytes);
	ASSERT_EQ_U32("mode3 cost stats frame span compact bytes", stats->frame_sprite_span_compact_bytes, cost->frame_sprite_span_compact_bytes);
	ASSERT_EQ_U32("mode3 cost stats frame span stream bytes", stats->frame_span_stream_bytes, cost->frame_span_stream_bytes);
	ASSERT_EQ_U32("mode3 cost stats frame compact span stream bytes", stats->frame_compact_span_stream_bytes, cost->frame_compact_span_stream_bytes);
	ASSERT_EQ_U32("mode3 cost stats frame compact render stream bytes", stats->frame_compact_render_stream_bytes, cost->frame_compact_render_stream_bytes);
	ASSERT_EQ_U16("mode3 cost stats packed scanline bytes", stats->packed_scanline_bytes, cost->packed_scanline_bytes);
	ASSERT_EQ_U32("mode3 cost stats packed frame bytes", stats->packed_frame_bytes, cost->packed_frame_bytes);
	ASSERT_EQ_U16("mode3 cost stats max line ops", stats->max_scanline_pixel_ops, cost->max_scanline_pixel_ops);
	ASSERT_EQ_U16("mode3 cost stats max line tests", stats->max_scanline_sprite_pixel_tests, cost->max_scanline_sprite_pixel_tests);
	ASSERT_EQ_U8("mode3 cost stats costliest line", stats->costliest_scanline, cost->costliest_scanline);
	ASSERT_EQ_U8("mode3 cost stats max span count", stats->max_scanline_sprite_span_count, cost->max_scanline_sprite_span_count);
	ASSERT_EQ_U8("mode3 cost stats max span patch bytes", stats->max_scanline_sprite_span_patch_bytes, cost->max_scanline_sprite_span_patch_bytes);
	ASSERT_EQ_U16("mode3 cost stats max span command bytes", stats->max_scanline_sprite_span_command_bytes, cost->max_scanline_sprite_span_command_bytes);
	ASSERT_EQ_U16("mode3 cost stats max span compact bytes", stats->max_scanline_sprite_span_compact_bytes, cost->max_scanline_sprite_span_compact_bytes);
	ASSERT_EQ_U8("mode3 cost stats busiest span line", stats->busiest_span_scanline, cost->busiest_span_scanline);
	ASSERT_EQ_U8("mode3 cost stats busiest compact span line", stats->busiest_compact_span_scanline, cost->busiest_compact_span_scanline);
	ASSERT_TRUE("mode3 cost has sprite work", cost->sprite_pixel_tests != 0u);
	ASSERT_TRUE("mode3 cost has sprite span work", cost->sprite_span_count != 0u);

	JoustVideoMode3Like_BuildFrame();
	cost = JoustVideoMode3Like_GetCostEstimate();
	ASSERT_EQ_U16("mode3 cost dirty unchanged frame", cost->dirty_tile_count, 0u);
	ASSERT_EQ_U16("mode3 cost vram unchanged frame", cost->vram_update_count, 0u);
}

static void TestVideoMode24RleClearAndBuild(void)
{
	u8 buffer[8192u];
	const JoustVideoMode24RleStats *stats;

	memset(buffer, 0xCC, sizeof(buffer));
	JoustVideoMode24Rle_Init();
	JoustVideoMode24Rle_SetFrameBuffer(buffer, (u16)sizeof(buffer));
	JoustVideoMode24Rle_ClearFrameBuffer();
	stats = JoustVideoMode24Rle_GetStats();

	ASSERT_EQ_U8("mode24 clear overflow", stats->frame_overflow, 0u);
	ASSERT_TRUE("mode24 clear byte count", JoustVideoMode24Rle_GetRleBytesUsed() == 384u);
	ASSERT_EQ_U8("mode24 clear first color", buffer[0], 0u);
	ASSERT_EQ_U8("mode24 clear first len", buffer[1], 255u);
	ASSERT_EQ_U8("mode24 clear last color", buffer[382], 0u);
	ASSERT_EQ_U8("mode24 clear last len", buffer[383], 255u);

	ResetAndStartOnePlayer();
	JoustVideoMode24Rle_BuildAndPresent();
	stats = JoustVideoMode24Rle_GetStats();
	ASSERT_EQ_U8("mode24 build overflow", stats->frame_overflow, 0u);
	ASSERT_TRUE("mode24 build used bytes", stats->rle_bytes_used >= 384u);
	ASSERT_TRUE("mode24 build has buffer", JoustVideoMode24Rle_GetRleBuffer() == buffer);
	ASSERT_TRUE("mode24 present set vram pointer", vram == buffer);
	ASSERT_TRUE("mode24 backend dimensions", JoustVideoMode24Rle_GetBackendFrame()->sprite_count == stats->sprite_count);
}


static void TestHscSemanticHelpers(void)
{
	ASSERT_EQ_U8("hsc arg first", GetHscArgumentBlockByte(0u), 0x8Bu);
	ASSERT_EQ_U8("hsc arg last", GetHscArgumentBlockByte(14u), 0x04u);
	ASSERT_EQ_U8("hsc arg invalid", GetHscArgumentBlockByte(15u), 0x00u);
	ASSERT_EQ_U8("hsc logo first", GetHscLogoDisplayListByte(0u), 0xCDu);
	ASSERT_EQ_U8("hsc logo last", GetHscLogoDisplayListByte(39u), 0x00u);
	ASSERT_EQ_U8("hsc logo invalid", GetHscLogoDisplayListByte(40u), 0x00u);
	ASSERT_EQ_U8("hsc difficulty register", GetHscDifficultyRegisterValue(1u, 2u), 0x09u);
	ASSERT_EQ_U8("hsc difficulty register masks", GetHscDifficultyRegisterValue(3u, 7u), 0x0Du);
	ASSERT_EQ_U8("hsc difficulty text lo beginner", GetHscDifficultyTextPtrLo(0u), 0xC0u);
	ASSERT_EQ_U8("hsc difficulty text lo expert", GetHscDifficultyTextPtrLo(3u), 0xF7u);
	ASSERT_EQ_U8("hsc difficulty text lo masks", GetHscDifficultyTextPtrLo(7u), 0xF7u);
	ASSERT_EQ_U8("hsc difficulty text hi", GetHscDifficultyTextPtrHi(2u), 0xD9u);
	ASSERT_EQ_U8("hsc unavailable", GetHscUnavailableStatusValue(), 0x80u);
	ASSERT_EQ_U8("hsc display reset", GetHscStatusOrDisplayTimeResetValue(), 0x00u);
	ASSERT_EQ_U8("hsc current player masks", GetHscCurrentPlayerIndex(3u), 0x01u);
	ASSERT_TRUE("hsc score entry clear p0 two-player", HscScoreEntryClearsDisplayTime(1u, 0u));
	ASSERT_TRUE("hsc score entry not clear p1", !HscScoreEntryClearsDisplayTime(1u, 1u));
	ASSERT_TRUE("hsc score entry not clear one-player", !HscScoreEntryClearsDisplayTime(0u, 0u));
	ASSERT_EQ_U8("hsc score byte leading", GetHscScoreBufferByte(0u, 0x12u, 0x34u, 0x56u), 0x00u);
	ASSERT_EQ_U8("hsc score byte 1", GetHscScoreBufferByte(1u, 0x12u, 0x34u, 0x56u), 0x12u);
	ASSERT_EQ_U8("hsc score byte 2", GetHscScoreBufferByte(2u, 0x12u, 0x34u, 0x56u), 0x34u);
	ASSERT_EQ_U8("hsc score byte 3", GetHscScoreBufferByte(3u, 0x12u, 0x34u, 0x56u), 0x56u);
	ASSERT_EQ_U8("hsc score byte invalid", GetHscScoreBufferByte(4u, 0x12u, 0x34u, 0x56u), 0x00u);
}

static void TestHscInitAndScoreEntrySemantics(void)
{
	ResetBareGameplayState();
	Platform_SetHscPresent(false);
	ASSERT_TRUE("hsc absent init false", !InitForHsc());
	ASSERT_EQ_U8("hsc absent status", DoHscStatusCheck(), 0x80u);

	ResetBareGameplayState();
	Platform_SetHscPresent(true);
	W8(Temp62, 0x06u);
	W8(CurrentPlayer, 1u);
	W8(P1Score + 0u, 0x12u);
	W8(P1Score + 1u, 0x34u);
	W8(P1Score + 2u, 0x56u);
	W8(HscScoreBuffer, 0xCCu);
	ASSERT_TRUE("hsc present init true", InitForHsc());
	ASSERT_EQ_U8("hsc nmi mode", R8(NMIModeFlag), 0x01u);
	ASSERT_EQ_U8("hsc copied arg 0", R8(HscArgumentBlockRam + 0u), 0x8Bu);
	ASSERT_EQ_U8("hsc copied arg 14", R8(HscArgumentBlockRam + 14u), 0x04u);
	ASSERT_EQ_U8("hsc copied logo 0", R8(HscLogoDLRamBase + 0u), 0xCDu);
	ASSERT_EQ_U8("hsc copied logo 39", R8(HscLogoDLRamBase + 39u), 0x00u);
	ASSERT_EQ_U8("hsc difficulty register ram", R8(0x2502u), 0x09u);
	ASSERT_EQ_U8("hsc difficulty ptr lo", R8(HscDifficultyNamePtrLo), 0xE6u);
	ASSERT_EQ_U8("hsc difficulty ptr hi", R8(HscDifficultyNamePtrHi), 0xD9u);
	ASSERT_EQ_U8("hsc p1 leading clear", R8(HscScoreBuffer), 0x00u);
	ASSERT_EQ_U8("hsc p1 score 0", R8(HscScoreBuffer + 1u), 0x12u);
	ASSERT_EQ_U8("hsc p1 score 1", R8(HscScoreBuffer + 2u), 0x34u);
	ASSERT_EQ_U8("hsc p1 score 2", R8(HscScoreBuffer + 3u), 0x56u);

	ResetBareGameplayState();
	Platform_SetHscPresent(true);
	W8(Temp62, 0x03u);
	W8(CurrentPlayer, 0u);
	W8(P0Score + 0u, 0x98u);
	W8(P0Score + 1u, 0x76u);
	W8(P0Score + 2u, 0x54u);
	W8(HscScoreBuffer, 0xAAu);
	ASSERT_TRUE("hsc p0 init true", InitForHsc());
	ASSERT_EQ_U8("hsc p0 leading preserved", R8(HscScoreBuffer), 0xAAu);
	ASSERT_EQ_U8("hsc p0 score 0", R8(HscScoreBuffer + 1u), 0x98u);
	ASSERT_EQ_U8("hsc p0 score 1", R8(HscScoreBuffer + 2u), 0x76u);
	ASSERT_EQ_U8("hsc p0 score 2", R8(HscScoreBuffer + 3u), 0x54u);

	ResetBareGameplayState();
	Platform_SetHscPresent(true);
	W8(PlayerCount, 1u);
	W8(CurrentPlayer, 0u);
	W8(Difficulty, 2u);
	W8(HscStatusOrDisplayTime, 0x99u);
	DoHscScoreEntry();
	ASSERT_EQ_U8("hsc score entry clears display time", R8(HscStatusOrDisplayTime), 0x00u);
	ASSERT_EQ_U8("hsc restore charbase", R8(CHARBASE), 0xC8u);
	ASSERT_EQ_U8("hsc restore nmi flag", R8(NMIModeFlag), 0x00u);
	ASSERT_EQ_U8("hsc score entry platform called", Platform_GetLastHscStatus(), 0x00u);

	ResetBareGameplayState();
	Platform_SetHscPresent(true);
	W8(PlayerCount, 1u);
	W8(CurrentPlayer, 1u);
	W8(Difficulty, 2u);
	W8(HscStatusOrDisplayTime, 0x99u);
	DoHscScoreEntry();
	ASSERT_EQ_U8("hsc score entry p1 leaves hsc display byte", R8(HscStatusOrDisplayTime), 0x04u);
	Platform_SetHscPresent(false);
	(void)Platform_HscStatusCheck(NULL);
}

static void TestDefaultBuildSkipsHscPeripheralFlow(void)
{
	ResetAndStartOnePlayer();
	Platform_SetHscPresent(false);
	(void)DoHscStatusCheck();
	Platform_SetHscPresent(true);
	W8(GameActiveFlag, 1u);
	W8(GameEndDelayTimer, 1u);
	Frame();
	ASSERT_EQ_U8("default build did not call 7800 HSC", Platform_GetLastHscStatus(), 0x80u);
}

int main(void)
{
	TestInitialGameplaySnapshot();
	TestRngSequenceAndCarry();
	TestRomEggWavePlacement();
	TestNmiFireLatchReleaseDelay();
	TestNmiInputAndTimerSemanticHelpers();
	TestFrontendMenuSemanticHelpers();
	TestPlayerInputSemanticHelpers();
	TestSingleFlapMatchesRomAndDoesNotRepeat();
	TestSkidSameDirectionNoCancel();
	TestBirdPlatformSemanticHelpers();
	TestRomCeilingInteraction();
	TestEggPhysicsCollisionSemanticHelpers();
	TestPlatformCollisionSelectionSemanticHelpers();
	TestPlatformEdgeCheckSideEffects();
	TestScoreBcdAndBonusBoundary();
	TestScoreSemanticHelpers();
	TestWaveAndEggWaveSetup();
	TestWaveDataSemanticHelpers();
	TestAIDataSemanticHelpers();
	TestEndOfWaveBonusMessagesAndScores();
	TestSetupNextLevelSchedulingAndRepeat();
	TestESRoutineSchedulerSemanticHelpers();
	TestPterryRespawnTimerSemantics();
	TestPterrySpawnCountdownSemanticHelpers();
	TestBirdSpawnLifecycleSemanticHelpers();
	TestSpawnSafetyScanOrderAndRejects();
	TestSpawnSafetySemanticHelpers();
	TestEggLifecycleSemanticHelpers();
	TestEggLifecycleAndHunterSpawn();
	TestJoustCollisionSemanticHelpers();
	TestObjectCollisionAndBirdBounceSemanticHelpers();
	TestPlayerDeathSemanticHelpers();
	TestBirdToBirdJoustOutcome();
	TestBirdVerticalBounceExactShift();
	TestPterryDefeatAndVisualCleanup();
	TestPlayerVsPlayerTeamAndGladiatorPopupPlacement();
	TestTrollSemanticHelpers();
	TestTrollTargetPullAndInvalidRetreat();
	TestTrollGrabAndDeathEdgeCases();
	TestAirbornePhysicsSemanticHelpers();
	TestEggPickupWalkingShiftAndLastEggLevelAdvance();
	TestEggPickupHatchingAndRiderOnShellEnemyCount();
	TestStandingRiderPickupKillsHunterAndScoresRiderBonus();
	TestStandingRiderPickupThirdAirborneProbe();
	TestHunterRecoveryHelperConstants();
	TestHunterSeekingRiderVelocityAndPrepareSlide();
	TestHunterPrepareSlideInitiateAndFail();
	TestHunterSlidingRetryFinalApproachAndPickup();
	TestHunterFinalApproachAndVerticalFail();
	TestMode13SpawnPresentationAndScorePopups();
	TestMode3LikeViewBuildsTilesAndSprites();
	TestPterryRomFrameSelection();
	TestVisiblePlatformsMatchLandings();
	TestRomCollisionPointsAndRestingEggs();
	TestRomMessageAlphabetAndRows();
	TestHazardVisualsFollowGameplayState();
	TestNativeGraphicalPhases();
	TestCompactHudAndPriority();
	TestUzeboxAssetManifestValidateAndMap();
	TestUzeboxBackendMapsViewToTilemapAndSpriteCells();
	TestUzeboxBackendBuildsFromGameplayRam();
	TestUzeboxDebugPreviewRenderer();
	TestUzeboxInputMappingTo7800();
	TestSfxSemanticTablesAndScheduler();
	TestVideoMode3LikeGeneratedTileFetch();
	TestVideoMode3LikeRuntimeBuildsDefaultFrame();
	TestVideoMode3LikeScanlineSpriteLists();
	TestVideoMode3LikeScanlineSpriteRows();
	TestVideoMode3LikeScanlineSpriteSpans();
	TestVideoMode3LikeScanlineSpriteSpanLists();
	TestVideoMode3LikeFrameSpriteSpanCommands();
	TestVideoMode3LikeScanlineRenderer();
	TestVideoMode3LikePackedScanlineRenderer();
	TestVideoMode3LikeDirtyTileTracking();
	TestVideoMode3LikeVramUpdateCommands();
	TestVideoMode3LikeCostEstimate();
	TestVideoMode24RleClearAndBuild();
	TestHscSemanticHelpers();
	TestHscInitAndScoreEntrySemantics();
	TestDefaultBuildSkipsHscPeripheralFlow();
	puts("gameplay tests passed");
	return 0;
}
