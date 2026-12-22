#include "joust7800_flash.h"
#include "joust7800_game.h"
#include "joust7800_config.h"
#include "joust7800_consts.h"
#include "joust7800_platform.h"
#include "joust7800_ram.h"
#include "joust7800_tables.h"

#include <string.h>

static u8 adc8(u8 a, u8 b, u8 *carry)
{
	u16 v = (u16)a + (u16)b + (u16)*carry;
	*carry = (v > 0xFFu) ? 1u : 0u;
	return (u8)v;
}

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_GAMEPLAY_REFERENCE)
extern void ClearSkidStateAndSound(u8 x);
extern void ProcessFootstepAnimation(u8 x);
extern void ProcessSkidDeceleration(u8 x);
#else
static void ClearSkidStateAndSound(u8 x)
{
	if(R8Array(GameObjectSkidDirection, x) == 0u){
		return;
	}
	W8Array(GameObjectYCoordHi, x, (u8)(R8Array(GameObjectYCoordHi, x) - 1u));
	W8Array(GameObjectSkidDirection, x, 0u);
	W8Array(GameObjectFootstepAnimIndex, x, 0u);
	SilenceSFXIfPlaying(SFX_Skid);
}
#endif

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
__attribute__((noinline)) bool ApplyBirdFlapPhysics(u8 x)
{
	u8 type;

	if(R8Array(GameObjectState, x) == State_TrollHasBird){
		return false;
	}

	type = R8Array(ObjectBirdLevelAndType, x);
	u16 velocity=((u16)R8Array(GameObjectYVelocityHi,x)<<8)|R8Array(GameObjectYVelocityLo,x);
	velocity-=((u16)JOUST_READ_BYTE(BirdFlapLiftFactorHiLUT,type)<<8)|JOUST_READ_BYTE(BirdFlapLiftFactorLoLUT,type);
	W8Array(GameObjectYVelocityLo,x,(u8)velocity);W8Array(GameObjectYVelocityHi,x,velocity>>8);
	if(R8Array(GameObjectInAir, x) == 0u){
		W8Array(GameObjectYCoordHi, x, (u8)(R8Array(GameObjectYCoordHi, x) - 1u));
	}
	W8Array(GameObjectAnimationFrame, x, 1u);
	W8Array(GameObjectInAir, x, 1u);
	W8Array(GameObjectPlatformSkipState, x, 0u);
	/* Player mounts also reach this path under autopilot after losing a
	 * rider. The ROM schedules their flap sound here, for every caller. */
	if(x<2u)ScheduleSFX(SFX_PlayerBirdFlap);
	return true;
}
#endif

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
static void ProcessFootstepAnimation(u8 x)
{
	u8 a;

	if(R8Array(GameObjectFootstepAnimTimer, x) != 0u){
		W8Array(GameObjectFootstepAnimTimer, x, (u8)(R8Array(GameObjectFootstepAnimTimer, x) - 1u));
		return;
	}

	a = R8Array(GameObjectXVelocity, x);
	if((a & 0x80u) == 0u){
		a = (u8)((a ^ 0xFFu) + 1u);
	}
	a = (u8)(a + 2u);
	if((a & 0x80u) == 0u){
		W8Array(GameObjectFootstepAnimTimer, x, a);
		W8Array(GameObjectFootstepAnimIndex, x, (u8)(R8Array(GameObjectFootstepAnimIndex, x) + 1u));
		if(R8Array(GameObjectFootstepAnimIndex, x) >= 4u){
			SilenceSFXIfPlaying(SFX_PlayerFootstep);
			ScheduleSFX(SFX_PlayerFootstep);
			W8Array(GameObjectFootstepAnimIndex, x, 0u);
		}
		return;
	}

	if(a == 0xFFu){
		W8Array(GameObjectFootstepAnimTimer, x, 0u);
		W8Array(GameObjectFootstepAnimIndex, x, (u8)(R8Array(GameObjectFootstepAnimIndex, x) + 1u));
		if(R8Array(GameObjectFootstepAnimIndex, x) == 2u){
			W8Array(GameObjectFootstepAnimIndex, x, (u8)(R8Array(GameObjectFootstepAnimIndex, x) + 1u));
		}
		if(R8Array(GameObjectFootstepAnimIndex, x) >= 4u){
			SilenceSFXIfPlaying(SFX_PlayerFootstep);
			ScheduleSFX(SFX_PlayerFootstep);
			W8Array(GameObjectFootstepAnimIndex, x, 0u);
		}
		return;
	}

	W8Array(GameObjectFootstepAnimTimer, x, 0u);
	W8Array(GameObjectFootstepAnimIndex, x, (u8)(R8Array(GameObjectFootstepAnimIndex, x) + 2u));
	if(R8Array(GameObjectFootstepAnimIndex, x) >= 4u){
		SilenceSFXIfPlaying(SFX_PlayerFootstep);
		ScheduleSFX(SFX_PlayerFootstep);
		W8Array(GameObjectFootstepAnimIndex, x, 0u);
	}
}

static void ProcessSkidDeceleration(u8 x)
{
	u8 xv;

	if(R8Array(GameObjectChargingTimer, x) != 0u){
		W8Array(GameObjectChargingTimer, x, (u8)(R8Array(GameObjectChargingTimer, x) - 1u));
		return;
	}

	xv = R8Array(GameObjectXVelocity, x);
	if((xv & 0x80u) != 0u){
		xv = (u8)(xv + 1u);
	}else{
		xv = (u8)(xv - 1u);
	}
	W8Array(GameObjectXVelocity, x, xv);
	if(xv == 0u){
		ClearSkidStateAndSound(x);
	}else{
		W8Array(GameObjectChargingTimer, x, 4u);
	}
}
#endif

bool ObjectIndexIsEnemyBirdSlot(u8 object_index)
{
	return object_index >= MinEnemyBirdObjectIndex;
}

bool ObjectIndexIsPlayerBirdSlot(u8 object_index)
{
	return object_index < MinEnemyBirdObjectIndex;
}

bool SpawnControlFirePressed(u8 current_fire)
{
	return (current_fire & 0x80u) == 0u;
}

u8 NormalizeSpawnJoyForPlayer(u8 object_index, u8 swcha)
{
	return ObjectIndexIsPlayerBirdSlot(object_index) && object_index != 0u ? (u8)(swcha << 4u) : swcha;
}

bool SpawnControlJoyDirectionPressed(u8 normalized_joy)
{
	return (normalized_joy & 0xF0u) != 0xF0u;
}

bool SpawnControlForcesAirSteeringExit(u8 current_fire, u8 normalized_joy)
{
	return SpawnControlFirePressed(current_fire) || SpawnControlJoyDirectionPressed(normalized_joy);
}

bool EnemyBirdSpawnBlocked(u8 enemy_is_spawning, u8 pterry_state1, u8 pterry_state2, u8 pterry_state3)
{
	return enemy_is_spawning != 0u || (pterry_state1 | pterry_state2 | pterry_state3) != 0u;
}

bool PlayerLivesBlockSpawn(u8 lives)
{
	return joust_s8(lives) < 0;
}

bool SpawnPlatformSearchFailed(u8 platform)
{
	return (platform & 0x80u) != 0u;
}

u8 GetSpawnPlatformX(u8 platform)
{
	return JOUST_READ_BYTE(PlayerRespawnX, platform & 0x03u);
}

u8 GetSpawnPlatformY(u8 platform)
{
	return JOUST_READ_BYTE(PlayerRespawnY, platform & 0x03u);
}

u8 GetBirdSpawnSelectedState(void)
{
	return State_Invincible;
}

u8 GetBirdSpawnInitialHunterIndex(void)
{
	return 0u;
}

u8 GetBirdSpawnInitialVelocity(void)
{
	return 0u;
}

u8 GetBirdSpawnInitialInvulnerableValue(void)
{
	return 0u;
}

u8 GetBirdSpawnSfx(u8 object_index)
{
	return JOUST_READ_BYTE(BirdBornSFXType, object_index);
}

static bool PlayerSpawnControlForcesAirSteeringExit(u8 x)
{
	return SpawnControlForcesAirSteeringExit(R8Array(P0CurrentFire, x), NormalizeSpawnJoyForPlayer(x, R8(SWCHA)));
}

#ifndef JOUST_ASM_SPAWN_SHADOW
static void StoreSpawnPlatformGfxBytes(u8 platform, u8 platform_palette_width, u8 rider_byte)
{
	u16 addr = (u16)(((u16)JOUST_READ_BYTE(SpawnPlatformDLObjectHiLUT, platform & 0x03u) << 8u) | JOUST_READ_BYTE(SpawnPlatformDLObjectLoLUT, platform & 0x03u));
	W8(Temp5E, (u8)addr);
	W8(Temp5F, (u8)(addr >> 8u));
	W8(addr + 1u, platform_palette_width);
	W8(addr, rider_byte);
}
#endif

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_GAMEPLAY_REFERENCE)
extern bool BirdBorn1Processing(u8 x);
extern void BirdBorn2Processing(u8 x);
#else
static void FinalizeBirdSpawnAndSetState(u8 x)
{
	if(x < 2u){
		SilenceSFXIfPlaying(SFX_Invulnerable);
	}

	W8Array(GameObjectState, x, State_Normal);
	W8Array(P0FireDebounce, x, (u8)(R8Array(P0CurrentFire, x) ^ 0xFFu));
	W8Array(GameObjectYVelocityLo, x, 0u);
	W8Array(GameObjectYVelocityHi, x, 0u);
	SetPlayersSpawnPalette(x);
	W8(Temp60PaletteAndWidth, 0x5Cu);
	W8(Temp61, 0xBAu);
	W8(Temp62, JOUST_READ_BYTE(RiderPaletteAndWidthLUT, x));
	W8(Temp63, JOUST_READ_BYTE(BirdPaletteAndWidthLUT, x));
	UpdatePlatformDLWithSpawnedBirdGfx(x);
}

static void AdvanceSpawnAnimationState(u8 x, u8 y)
{
	if(y >= 60u){
		W8Array(BirdInvulnerable, x, 0u);
	}else{
		W8Array(BirdInvulnerable, x, JOUST_READ_BYTE(BirdSpawnInvulnAnimStateSequence_TypeB, y));
	}
	W8Array(GameObjectHunterIndex, x, (u8)(R8Array(GameObjectHunterIndex, x) + 1u));
}

static bool BirdBorn1Processing(u8 x)
{
	u8 invuln;
	u8 y;
	u8 state;

	invuln = (u8)(R8Array(BirdInvulnerable, x) - 1u);
	W8Array(BirdInvulnerable, x, invuln);
	if((invuln & 0x80u) == 0u){
		return false;
	}

	y = R8Array(GameObjectHunterIndex, x);
	state = (y < 60u) ? JOUST_READ_BYTE(BirdSpawnInvulnAnimStateSequence_TypeA, y) : 0x07u;
	if(state == 0u){
		W8Array(GameObjectYCoordHi, x, (u8)(R8Array(GameObjectYCoordHi, x) - 1u));
		AdvanceSpawnAnimationState(x, y);
		return false;
	}

	if(state == 1u){
		if(ObjectIndexIsEnemyBirdSlot(x)){
			W8(EnemyIsSpawning, 0u);
			FinalizeBirdSpawnAndSetState(x);
			return false;
		}
		ScheduleSFX(SFX_Invulnerable);
		AdvanceSpawnAnimationState(x, y);
		return false;
	}

	if(PlayerSpawnControlForcesAirSteeringExit(x)){
		FinalizeBirdSpawnAndSetState(x);
		return (x < 2u);
	}

	if(state>=2u && state<=6u){
		/* The five ROM branches share the same final display-list update. */
		u8 platform=0x9Cu,gfx=0xBAu;
		u8 rider=JOUST_READ_BYTE(RiderPaletteAndWidthLUT,x);
		if(state==3u)SetPlayerPaletteInRam(x);
		else if(state==5u)SetPlayersSpawnPalette(x);
		else SetPlayerSpawnInvulnerablePalette(x);
		if(state==2u)rider=0x7Eu;
		if(state==4u){platform=0x7Cu;gfx=JOUST_READ_BYTE(SpawnRiderPaletteAndWidthLUT,x);}
		if(state==6u)platform=0x5Cu;
		if(state==4u || state==6u)rider=JOUST_READ_BYTE(BirdPaletteAndWidthLUT,x);
		W8(Temp60PaletteAndWidth,platform);W8(Temp61,gfx);W8(Temp62,rider);
		W8(Temp63,JOUST_READ_BYTE(BirdPaletteAndWidthLUT,x));
		UpdatePlatformDLWithSpawnedBirdGfx(x);AdvanceSpawnAnimationState(x,y);
		return false;
	}
	FinalizeBirdSpawnAndSetState(x);
	return false;
}

static void BirdBorn2Processing(u8 x)
{
	if(ObjectIndexIsEnemyBirdSlot(x)){
		if(EnemyBirdSpawnBlocked(R8(EnemyIsSpawning), R8(PterryState1), R8(PterryState2), R8(PterryState3))){
			return;
		}
	}else{
		if(PlayerLivesBlockSpawn(R8Array(P0Lives, x))){
			return;
		}
	}

	SpawnPointSafetyCheck(x);
	if(SpawnPlatformSearchFailed(R8(Temp60))){
		return;
	}

	if(ObjectIndexIsEnemyBirdSlot(x)){
		W8(EnemyIsSpawning, 1u);
	}

	W8Array(GameObjectAlive, x, 1u);
	W8Array(GameObjectSpawnPlatformIndex, x, R8(Temp60));
	W8Array(GameObjectXCoordHi, x, GetSpawnPlatformX(R8(Temp60)));
	W8Array(GameObjectYCoordHi, x, GetSpawnPlatformY(R8(Temp60)));
	W8Array(GameObjectState, x, GetBirdSpawnSelectedState());
	W8Array(GameObjectInAir, x, 0u);
	W8Array(GameObjectHunterIndex, x, GetBirdSpawnInitialHunterIndex());
	W8Array(GameObjectXVelocity, x, GetBirdSpawnInitialVelocity());
	W8Array(BirdInvulnerable, x, GetBirdSpawnInitialInvulnerableValue());
	ScheduleSFX(GetBirdSpawnSfx(x));
	SetPlayerPaletteInRam(x);
	W8(Temp60PaletteAndWidth, JOUST_READ_BYTE(SpawnPlatformPaletteAndWidthLUT, x));
	W8(Temp61, JOUST_READ_BYTE(SpawnRiderPaletteAndWidthLUT, x));
	W8(Temp62, JOUST_READ_BYTE(SpawnBirdPaletteAndWidthLUT, x));
	W8(Temp63, JOUST_READ_BYTE(SpawnBirdPaletteAndWidthLUT, x));
	UpdatePlatformDLWithSpawnedBirdGfx(x);
}

#endif

#if defined(__AVR__) && defined(JOUST_CARRY_IN_VIDEO_GAP)
/* Linker-reserved byte after the video prefetch guard. ColdInit initializes
 * it before gameplay; this avoids spending a second byte in permanent BSS. */
extern u8 CpuCarryFlag;
#elif defined(__AVR__) && defined(JOUST_NATIVE_VIDEO)
u8 CpuCarryFlag;
#else
static u8 CpuCarryFlag;
#endif

#ifndef JOUST_ASM_CORE_GLUE
u8 Cpu_GetCarry(void)
{
	return CpuCarryFlag;
}

void Cpu_SetCarry(u8 carry)
{
	CpuCarryFlag = (u8)(carry != 0u);
}
#endif

u8 Cpu_ADC(u8 a, u8 b)
{
	u16 sum = (u16)a + (u16)b + (u16)CpuCarryFlag;
	CpuCarryFlag = (u8)(sum > 0xFFu);
	return (u8)sum;
}

u8 Cpu_SBC(u8 a, u8 b)
{
	u16 result = (u16)a - (u16)b - (u16)(CpuCarryFlag ^ 1u);
	CpuCarryFlag = (u8)(result < 0x100u);
	return (u8)result;
}

u8 Cpu_ROL(u8 a)
{
	u8 result = (u8)((a << 1u) | CpuCarryFlag);
	CpuCarryFlag = (u8)((a & 0x80u) != 0u);
	return result;
}

#if !defined(__AVR__) || !defined(JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE) || defined(JOUST_C_RANDOM_REFERENCE)
u8 ReturnRandInAWithCarry(u8 carry_in)
{
	u8 seed = (u8)(R8(IncrementingRandSeed) + 1u);
	/* LDA #$B0 sets both the indirect pointer's high byte and the initial
	 * accumulator. The seed chooses the ROM address; it is not the sum. */
	u8 a = 0xB0u;
	u8 carry = (u8)(carry_in != 0u);

	W8(IncrementingRandSeed, seed);
	for(u8 y = 3u; y != 0xFFu; y--){
		/* (zp),Y crosses $B0FF into $B100; the address does not wrap. */
		u16 sum = (u16)a + JOUST_READ_BYTE(RandB0Page, (u16)seed + y) + carry;
		a = (u8)sum;
		carry = (u8)(sum >> 8u);
	}
	CpuCarryFlag = carry;
	W8(Temp68, a);
	return a;
}

u8 ReturnRandInA(void)
{
	return ReturnRandInAWithCarry(CpuCarryFlag);
}

#endif

#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_GAMEPLAY_REFERENCE)
void ColdInit(void)
{
	memset(ram, 0, JOUST7800_RAM_SIZE);
	CpuCarryFlag = 0u;
	W8(SFXChannel0Index, SFX_ChannelAvailable);
	W8(SFXChannel1Index, SFX_ChannelAvailable);
	W8(P0CurrentFire, 0xFFu);
	W8(P1CurrentFire, 0xFFu);
	W8(SWCHA, 0xFFu);
	W8(SWCHB, 0xFFu);
	W8(PlayerCount, 0u);
	W8(Difficulty, Difficulty_Intermediate);
	W8(MaxEnemyBirdCount, 4u);
	W8(PlatformPresentBitmask, 0x7Fu);
	W8(SpawnPlatformDissolved0, 1u);
	W8(SpawnPlatformDissolved1, 1u);
	W8(SpawnPlatformDissolved2, 1u);
	W8(SpawnPlatformDissolved3, 1u);
	ClearHudDisplayStringBuffer();
	UpdateDLWithBackgroundSprites();
	UpdateAIParametersForLevel();
	InitPlayerLivesAndBonus();
	UpdateScoreDisplay();
	UpdatePlayerLivesDisplayed();
	AttractModeMain();
}

void InitializeNewGame(void)
{
	for(u8 n=0;n<0x25u;n++)W8(GameObjectState+n,0);
	memset(RP(ESRoutineIndex), 0, 0x24u);
	W8(Level, 0u);
	W8(LevelBCD, 1u);
	W8(GameActiveFlag, 0u);
	W8(EggsPresentCount, 0u);
	W8(EnemyBirdCount, 0u);
	W8(PterryAliveCount, 0u);
	W8(GameEndDelayTimer, 0xFFu);
	W8(BridgeBurningWidth, 0x10u);
	W8(ESRoutineIndex + 0x09u, 0x0Au);
	W8(OldPlatformPresentBitmask, 0xFFu);
	W8(IsEggWave, 1u);
	W8(PterryCountdownHi, 1u);
	W8(SpawnPlatformDissolved0, 1u);
	W8(SpawnPlatformDissolved1, 1u);
	W8(SpawnPlatformDissolved2, 1u);
	W8(SpawnPlatformDissolved3, 1u);
	ClearHudDisplayStringBuffer();
	UpdateDLWithBackgroundSprites();
	InitPlayerLivesAndBonus();
	UpdateScoreDisplay();
	UpdatePlayerLivesDisplayed();

	for(u8 x = R8(PlayerCount); ; x--){
		W8Array(ObjectBirdLevelAndType, x, (R8(DemoMode) != 0u) ? 1u : 3u);
		SpawnNewBird(x);
		W8Array(GameObjectXCoordHi, x, (x == 0u) ? 0x46u : 0x78u);
		W8Array(GameObjectYCoordHi, x, 0xA0u);
		W8Array(GameObjectState, x, State_Normal);
		W8Array(P0FireDebounce, x, 0u);
		if(x == 0u){
			break;
		}
	}
	DisplayLevelStartMsg();
}

void InitPlayerLivesAndBonus(void)
{
	W8(P1Lives, 0xFFu);
	W8(P0Lives, 0x04u);
	if(R8(PlayerCount) != 0u){
		W8(P1Lives, 0x04u);
	}
	W8(P0ExtraLifeScore, 0x80u);
	W8(P0ExtraLifeScore + 1u, 0x00u);
	W8(P1ExtraLifeScore, 0x80u);
	W8(P1ExtraLifeScore + 1u, 0x00u);
}

#endif

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_GAMEPLAY_REFERENCE) && !JOUST_USE_7800_HSC
extern bool ProcessGameEndingDelay(void);
#else
static bool ProcessGameEndingDelay(void)
{
	if(R8(GameActiveFlag) == 0u){
		return true;
	}

	if((R8(GameEndDelayTimer) & 0x80u) != 0u){
		W8(GameEndDelayTimer, 0x40u);
	}
	W8(GameEndDelayTimer, (u8)(R8(GameEndDelayTimer) - 1u));
	if(R8(GameEndDelayTimer) != 0u){
		return true;
	}

	MuteAudio();
#if JOUST_USE_7800_HSC
	W8(CurrentPlayer, 0u);
	DoHscScoreEntry();
	if(R8(PlayerCount) != 0u){
		W8(CurrentPlayer, 1u);
		DoHscScoreEntry();
	}
	W8(Temp62, R8(Difficulty));
	DoHscAttractMode();
#endif
	StartGameInDemoMode();
	return false;
}

#endif

#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_FRAME_REFERENCE)
void Frame(void)
{
	NmiProcessNormalGame();
	if(!FrontendFrameGate()){
		return;
	}
	if(!ProcessGameEndingDelay()){
		return;
	}
	UpdateAllGameObjects();
	ESRoutineScheduler();
	ManageMessageTimers();
	DisplayRoutineInit();
	CommitRenderListToDisplayLists();
}
#endif

#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_GAMEPLAY_REFERENCE)
void UpdateAllGameObjects(void)
{
	if((R8(P0SkidDirection) | R8(P1SkidDirection)) == 0u){
		SilenceSFXIfPlaying(SFX_Skid);
	}

	RunPterryCountdown();
	for(u8 x = 0x18u; x >= 0x0Du; x--){
		RunEggObjectProcessing(x);
		if(x == 0x0Du){
			break;
		}
	}
	for(u8 x = 0x0Cu; x >= 0x0Au; x--){
		RunPterryProcessing(x);
		if(x == 0x0Au){
			break;
		}
	}
	for(u8 x = 0x09u; x != 0xFFu; x--){
		RunAllBirdsProcessing(x);
	}
	TrollAiLogic();
}

#endif

#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_GAMEPLAY_REFERENCE)
void SpawnNewBird(u8 x)
{
	u8 type;
	u8 y;
	u8 a;
	u8 carry;

	W8Array(GameObjectDirection, x, JOUST_READ_BYTE(InitialBirdDirection, x));
	W8Array(GameObjectChargingTimer, x, 0u);
	W8Array(GameObjectFootstepAnimTimer, x, 0u);
	W8Array(GameObjectFootstepAnimIndex, x, 0u);
	W8Array(GameObjectYVelocityLo, x, 0u);
	W8Array(GameObjectYVelocityHi, x, 0u);
	W8Array(GameObjectYCoordLo, x, 0u);
	W8Array(GameObjectXCoordLo, x, 0u);
	W8Array(GameObjectXVelocity, x, 0u);
	W8Array(GameObjectInAir, x, 0u);
	W8Array(GameObjectPlatformSkipState, x, 0u);
	W8Array(GameObjectSkidDirection, x, 0u);
	W8Array(GameObjectXCoordHi, x, 0u);
	W8Array(GameObjectYCoordHi, x, 0u);
	W8Array(GameObjectAITargetDelayTimer, x, 0u);
	W8Array(GameObjectAnimationFrame, x, 2u);

	type = R8Array(ObjectBirdLevelAndType, x);
	W8Array(GameObjectAIMode, x, GetBirdSpawnAIMode(type, R8(Level), R8(Difficulty)));
	W8Array(GameObjectAlive, x, 1u);
	W8Array(GameObjectTimerResetValue, x, 3u);
	W8Array(GameObjectEventTimer1, x, 3u);
	W8Array(GameObjectState, x, State_Born1);
	W8Array(GameObjectCountdownLo, x, 0x1Eu);

	a = GetBirdSpawnProgressionValue(R8(Level), R8(Difficulty));
	W8(Temp66, a);
	W8(TempCollisionOverlap, GetBirdSpawnTurnTimerBucket(R8(Level), R8(Difficulty)));
	y = GetBirdSpawnTurnTimerIndex(type, R8(Level), R8(Difficulty));
	W8Array(GameObjectTurnTimerIndex, x, y);
	/* Player mounts have no enemy turn-timer index (0xff). Their input
	 * logic does not use this timer; initialize it without reading past ROM. */
	if(y == 0xFFu){ y = 0u; }
	a = ReturnRandInAWithCarry(0u);
	a &= 0x7Fu;
	carry = 0u;
	W8Array(GameObjectTurnCheckTimerLo, x, adc8(a, JOUST_READ_BYTE(TurnCheckTimerValuesLoLUT, y), &carry));
	W8Array(GameObjectTurnCheckTimerHi, x, adc8(JOUST_READ_BYTE(TurnCheckTimerValuesHiLUT, y), 0u, &carry));

	W8Array(GameObjectAITimerLo, x, GetBirdSpawnAITimerLo(R8(Level), R8(Difficulty)));
	W8Array(GameObjectAITimerHi, x, GetBirdSpawnAITimerHi(R8(Level), R8(Difficulty)));
}


#endif

#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_GAMEPLAY_REFERENCE)
static void PlayerHitLogic(u8 x)
{
	if(joust_s8(R8Array(P0Lives, x)) < 0 && R8Array(GameObjectState, x) != State_Hit){
		W8Array(GameObjectState, x, State_Dead);
		return;
	}

	if(R8Array(GameObjectAlive, x) == 0u){
		AutoPilotBirdLogic(x);
		return;
	}

	CheckPlayerEggCollision(x);
	if(R8(DemoMode) != 0u){
		AutoPilotBirdLogic(x);
		return;
	}

	ProcessPlayerInput(x);
}

void RunAllBirdsProcessing(u8 x)
{
	u8 state = R8Array(GameObjectState, x);
	if(state == State_Dead){
		return;
	}
	if(state == State_Born1){
		u8 c = (u8)(R8Array(GameObjectCountdownLo, x) - 1u);
		W8Array(GameObjectCountdownLo, x, c);
		if((c & 0x80u) != 0u){
			W8Array(GameObjectState, x, State_Born2);
		}
		return;
	}
	if(state == State_Invincible){
		if(!BirdBorn1Processing(x)){
			return;
		}
		state = R8Array(GameObjectState, x);
	}
	if(state == State_Born2){
		BirdBorn2Processing(x);
		return;
	}

	if(x < 2u){
		PlayerHitLogic(x);
		if(R8Array(GameObjectAlive, x) != 0u){
			HandlePlayerVsPterry(x);
		}
	}else{
		AutoPilotBirdLogic(x);
	}

	if(R8Array(GameObjectAlive, x) != 0u){
		ProcessBirdToBirdCollisionLoop(x);
	}

	ProcessBirdPlatformInteraction(x);
	UpdateAirborneObjectPhysics(x);
	if(R8Array(GameObjectInAir, x) != 0u){
		return;
	}
	if(R8Array(GameObjectSkidDirection, x) != 0u){
		ProcessSkidDeceleration(x);
	}else if(R8Array(GameObjectXVelocity, x) != 0u){
		ProcessFootstepAnimation(x);
	}else{
		W8Array(GameObjectFootstepAnimIndex, x, 0u);
	}
}

#endif

u8 NormalizePlayerJoy(u8 object_index, u8 swcha)
{
	if(object_index != 0u){
		return (u8)(swcha << 4u);
	}
	return swcha;
}

bool PlayerJoyRightPressed(u8 normalized_joy)
{
	return (normalized_joy & 0x80u) == 0u;
}

bool PlayerJoyLeftPressed(u8 normalized_joy)
{
	/* Second ASL carry in the original, i.e. the normalized bit 6. */
	return (normalized_joy & 0x40u) == 0u;
}

bool PlayerFireSampleChanged(u8 current_fire, u8 debounced_fire)
{
	return current_fire != debounced_fire;
}

bool PlayerFirePressed(u8 current_fire)
{
	return (current_fire & 0x80u) == 0u;
}

u8 GetPlayerJoyDelayReload(void)
{
	return 4u;
}

bool PlayerGroundJoyDelayBlocksInput(u8 joy_delay)
{
	return joy_delay != 0u;
}

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
static void HandlePlayerJoyRight_PlatformOrAir(u8 x)
{
	if(R8Array(GameObjectInAir, x) != 0u){
		W8Array(GameObjectDirection, x, Direction_Right);
		if(R8(Temp5E) != 0u){
			W8Array(GameObjectXVelocity, x, (u8)(R8Array(GameObjectXVelocity, x) + 1u));
		}
		return;
	}

	if((R8Array(GameObjectXVelocity, x) & 0x80u) != 0u){
		if(R8Array(GameObjectXVelocity, x) < SKID_VELOCITY_THRESHOLD_LEFT){
			if(R8Array(GameObjectSkidDirection, x) != 0u){
				return;
			}
			W8Array(GameObjectYCoordHi, x, (u8)(R8Array(GameObjectYCoordHi, x) + 1u));
			W8Array(GameObjectSkidDirection, x, Direction_Left);
			W8Array(GameObjectFootstepAnimIndex, x, SKID_ANIMATION_FRAME);
			ScheduleSFX(SFX_Skid);
			return;
		}
	}else if(R8Array(GameObjectXVelocity, x) == 0u && (R8Array(GameObjectDirection, x) & 0x80u) != 0u){
		W8Array(GameObjectDirection, x, Direction_Right);
		return;
	}

	if(R8Array(GameObjectSkidDirection, x) == 0u){
		W8Array(GameObjectXVelocity, x, (u8)(R8Array(GameObjectXVelocity, x) + 1u));
	}else if((R8Array(GameObjectSkidDirection, x) & 0x80u) == 0u){
		ClearSkidStateAndSound(x);
		W8Array(GameObjectXVelocity, x, (u8)(R8Array(GameObjectXVelocity, x) + 1u));
	}
}

static void HandlePlayerJoyLeft_PlatformOrAir(u8 x)
{
	if(R8Array(GameObjectInAir, x) != 0u){
		W8Array(GameObjectDirection, x, Direction_Left);
		if(R8(Temp5E) != 0u){
			W8Array(GameObjectXVelocity, x, (u8)(R8Array(GameObjectXVelocity, x) - 1u));
		}
		return;
	}

	if((R8Array(GameObjectXVelocity, x) & 0x80u) == 0u && R8Array(GameObjectXVelocity, x) != 0u){
		if(R8Array(GameObjectXVelocity, x) >= SKID_VELOCITY_THRESHOLD_RIGHT){
			if(R8Array(GameObjectSkidDirection, x) != 0u){
				return;
			}
			W8Array(GameObjectYCoordHi, x, (u8)(R8Array(GameObjectYCoordHi, x) + 1u));
			W8Array(GameObjectSkidDirection, x, Direction_Right);
			W8Array(GameObjectFootstepAnimIndex, x, SKID_ANIMATION_FRAME);
			ScheduleSFX(SFX_Skid);
			return;
		}
	}else if(R8Array(GameObjectXVelocity, x) == 0u && (R8Array(GameObjectDirection, x) & 0x80u) == 0u){
		W8Array(GameObjectDirection, x, Direction_Left);
		return;
	}

	if(R8Array(GameObjectSkidDirection, x) == 0u){
		W8Array(GameObjectXVelocity, x, (u8)(R8Array(GameObjectXVelocity, x) - 1u));
	}else if((R8Array(GameObjectSkidDirection, x) & 0x80u) != 0u){
		ClearSkidStateAndSound(x);
		W8Array(GameObjectXVelocity, x, (u8)(R8Array(GameObjectXVelocity, x) - 1u));
	}
}

void ProcessPlayerInput(u8 x)
{
	u8 current_fire;
	u8 joy;

	W8(Temp5E, 0u);
	current_fire = R8Array(P0CurrentFire, x);
	W8(Temp5F, current_fire);
	if(PlayerFireSampleChanged(current_fire, R8Array(P0FireDebounce, x))){
		W8Array(P0FireDebounce, x, current_fire);
		if(PlayerFirePressed(current_fire)){
			W8(Temp5E, 1u);
			ApplyBirdFlapPhysics(x);
			if(R8Array(GameObjectSkidDirection, x) != 0u){
				ClearSkidStateAndSound(x);
			}
		}else{
			W8Array(GameObjectAnimationFrame, x, 0u);
		}
	}

	if(R8Array(GameObjectInAir, x) == 0u){
		if(PlayerGroundJoyDelayBlocksInput(R8Array(P0JoyDelay, x))){
			W8Array(P0JoyDelay, x, (u8)(R8Array(P0JoyDelay, x) - 1u));
			return;
		}
		W8Array(P0JoyDelay, x, GetPlayerJoyDelayReload());
	}

	joy = NormalizePlayerJoy(x, R8(SWCHA));
	if(PlayerJoyRightPressed(joy)){
		HandlePlayerJoyRight_PlatformOrAir(x);
		return;
	}
	if(PlayerJoyLeftPressed(joy)){
		HandlePlayerJoyLeft_PlatformOrAir(x);
	}
}
#endif


#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
static void ReverseBirdHorizontalState(u8 x)
{
	W8Array(GameObjectXVelocity, x, (u8)(0u - R8Array(GameObjectXVelocity, x)));
	W8Array(GameObjectDirection, x, (u8)(0u - R8Array(GameObjectDirection, x)));
	W8Array(GameObjectSkidDirection, x, (u8)(0u - R8Array(GameObjectSkidDirection, x)));
}

static void StoreCollisionCorrectedCoords(u8 x)
{
	W8Array(GameObjectXCoordHi, x, R8(Temp65));
	W8Array(GameObjectYCoordHi, x, R8(Temp66));
}
#endif

bool BirdCollisionIsLanding(u8 collision)
{
	return (collision & 0x80u) != 0u;
}

bool BirdCollisionHitsLeftSide(u8 collision)
{
	return (collision & 0x01u) != 0u;
}

bool BirdCollisionHitsRightSide(u8 collision)
{
	return (collision & 0x08u) != 0u;
}

bool BirdCollisionHitsVerticalSide(u8 collision)
{
	return (collision & 0x06u) != 0u;
}

bool BirdCollisionNeedsShallowCheck(u8 collision)
{
	return BirdCollisionHitsLeftSide(collision) || BirdCollisionHitsRightSide(collision);
}

bool BirdShouldSkipPlatformAfterSideCollision(u8 object_y)
{
	return object_y < 0x92u;
}

u8 GetGroundedBirdEdgeReverseCollision(void)
{
	return 0x08u;
}

u8 GetBirdLandingAnimationFrame(void)
{
	return 0x02u;
}

u8 GetBirdPlatformBounceLandingVelocityLo(void)
{
	return 0x80u;
}

u8 GetBirdPlatformBounceLandingVelocityHi(void)
{
	return 0xFFu;
}

u8 GetBirdPlatformBounceVerticalVelocityLo(void)
{
	return 0x50u;
}

u8 GetBirdPlatformBounceVerticalVelocityHi(void)
{
	return 0x00u;
}

u8 GetHitBirdPlatformTimerResetValue(u8 bird_type)
{
	if(bird_type >= 5u){
		return 0xFFu;
	}
	return JOUST_READ_BYTE(AITimerDistantPassive_Or_ApproachAggressive_ByType, bird_type);
}

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
static void ProcessBirdPlatformBounce(u8 x, u8 collision)
{
	u8 a;
	u8 type;

	if(BirdCollisionIsLanding(collision)){
		ScheduleSFX(SFX_BirdPlatformBounce);
		W8Array(GameObjectYVelocityLo, x, GetBirdPlatformBounceLandingVelocityLo());
		W8Array(GameObjectYVelocityHi, x, GetBirdPlatformBounceLandingVelocityHi());
		StoreCollisionCorrectedCoords(x);
		return;
	}

	ScheduleSFX(SFX_BirdPlatformBounce);
	if(BirdCollisionHitsLeftSide(collision)){
		a = R8Array(GameObjectXVelocity, x);
		if(a == 0u || (a & 0x80u) != 0u){
			StoreCollisionCorrectedCoords(x);
			return;
		}
		a = (u8)(0u - a);
		a = (u8)((a >> 1u) | 0x80u);
		W8Array(GameObjectXVelocity, x, a);
	}else if(BirdCollisionHitsVerticalSide(collision)){
		W8Array(GameObjectYVelocityLo, x, GetBirdPlatformBounceVerticalVelocityLo());
		W8Array(GameObjectYVelocityHi, x, GetBirdPlatformBounceVerticalVelocityHi());
		StoreCollisionCorrectedCoords(x);
		return;
	}else{
		a = R8Array(GameObjectXVelocity, x);
		if((a & 0x80u) == 0u){
			StoreCollisionCorrectedCoords(x);
			return;
		}
		a = (u8)(0u - a);
		a >>= 1u;
		W8Array(GameObjectXVelocity, x, a);
	}

	if(R8Array(GameObjectState, x) == State_Hit){
		type = R8Array(ObjectBirdLevelAndType, x);
		W8Array(GameObjectTimerResetValue, x, GetHitBirdPlatformTimerResetValue(type));
		W8Array(GameObjectEventTimer1, x, GetHitBirdPlatformTimerResetValue(type));
	}
}

void ProcessBirdPlatformInteraction(u8 x)
{
	u8 collision;

	if(R8Array(GameObjectInAir, x) == 0u){
		CheckIfBirdNearPlatformEdge(x);
		if(R8(Temp60) == 0u){
			if(R8Array(GameObjectSkidDirection, x) != 0u){
				ClearSkidStateAndSound(x);
			}
		}else{
			collision = SelectCollisionPointsAndCheckPlatform(x);
			if(collision == GetGroundedBirdEdgeReverseCollision()){
				W8Array(GameObjectXCoordHi, x, (u8)(R8Array(GameObjectXCoordHi, x) + 1u));
				ScheduleSFX(SFX_BirdPlatformBounce);
				ReverseBirdHorizontalState(x);
			}
			return;
		}
	}

	if(R8Array(GameObjectInAir, x) != 0u){
		collision = SelectCollisionPointsAndCheckPlatform(x);
		if(collision == 0u){
			W8Array(GameObjectPlatformSkipState, x, 0u);
		}else if(BirdCollisionIsLanding(collision)){
			if(R8Array(GameObjectPlatformSkipState, x) == 0u){
				W8Array(GameObjectAnimationFrame, x, GetBirdLandingAnimationFrame());
				W8Array(GameObjectInAir, x, 0u);
				W8Array(GameObjectYVelocityHi, x, 0u);
				W8Array(GameObjectYVelocityLo, x, 0u);
				if(R8Array(GameObjectXVelocity, x) != 0u){
					if((R8Array(GameObjectXVelocity, x) & 0x80u) != 0u){
						W8Array(GameObjectDirection, x, Direction_Left);
					}else{
						W8Array(GameObjectDirection, x, Direction_Right);
					}
				}
				StoreCollisionCorrectedCoords(x);
				return;
			}
		}else if(BirdCollisionNeedsShallowCheck(collision)){
			u8 shallow = CheckForShallowPlatformCollision(x);
			if(shallow != 0u){
				ProcessBirdPlatformBounce(x, shallow);
				return;
			}
			if(BirdShouldSkipPlatformAfterSideCollision(R8Array(GameObjectYCoordHi, x))){
				W8Array(GameObjectPlatformSkipState, x, 1u);
			}
		}else{
			/* fall through to unsupported check */
		}
	}

	W8Array(GameObjectInAir, x, 1u);
	if(R8Array(GameObjectYCoordHi, x) < TOP_SCREEN_Y_BOUNDARY){
		if((R8Array(GameObjectYVelocityHi, x) & 0x80u) != 0u){
			/* CMP boundary leaves carry clear. ROM complements Hi, then
			 * increments only the complemented Lo; it does not carry into Hi. */
			W8Array(GameObjectYVelocityHi, x, (u8)~R8Array(GameObjectYVelocityHi, x));
			W8Array(GameObjectYVelocityLo, x, (u8)(0u-R8Array(GameObjectYVelocityLo, x)));
		}
		return;
	}

	collision = CheckForShallowPlatformCollision(x);
	if(collision != 0u){
		ProcessBirdPlatformBounce(x, collision);
	}
}
#endif

#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_GAMEPLAY_REFERENCE)
u8 GetSpawnSearchStartPlatform(u8 object_index)
{
	return (object_index < 2u) ? 0u : 3u;
}

u8 GetNextSpawnSearchPlatform(u8 object_index, u8 platform)
{
	if(object_index < 2u){
		platform = (u8)(platform + 1u);
		return (platform < 4u) ? platform : 0xFFu;
	}
	if(platform != 0u){
		return (u8)(platform - 1u);
	}
	return 0xFFu;
}

bool SpawnObjectStateIsIgnored(u8 state)
{
	return state == State_Dead || state == State_Hit || state == State_Born1 || state == State_Born2;
}

bool IsSpawnPlatformAvailable(u8 platform)
{
	if(platform >= 4u){
		return false;
	}
	return R8Array(SpawnPlatformDissolved0, platform) != 0u;
}

bool ObjectBlocksSpawnPlatform(u8 object_index, u8 platform)
{
	u8 state;
	u8 dy;
	u8 dx;

	if(object_index >= 10u || platform >= 4u){
		return false;
	}

	state = R8Array(GameObjectState, object_index);
	if(SpawnObjectStateIsIgnored(state)){
		return false;
	}

	if(state == State_Invincible && R8Array(GameObjectSpawnPlatformIndex, object_index) == platform){
		return true;
	}

	dy = joust_abs_u8_from_sub(R8Array(GameObjectYCoordHi, object_index), JOUST_READ_BYTE(PlayerRespawnY, platform));
	if(dy >= 0x1Eu){
		return false;
	}
	dx = joust_abs_u8_from_sub(R8Array(GameObjectXCoordHi, object_index), JOUST_READ_BYTE(PlayerRespawnX, platform));
	return dx < 0x28u;
}

void SpawnPointSafetyCheck(u8 x)
{
	u8 platform = GetSpawnSearchStartPlatform(x);

	for(;;){
		if(!IsSpawnPlatformAvailable(platform)){
			W8Array(TempSpawnUnsafeCounter, platform, (u8)(R8Array(TempSpawnUnsafeCounter, platform) + 1u));
		}else{
			W8Array(TempSpawnUnsafeCounter, platform, 0u);
			for(u8 y = 9u; ; y--){
				if(ObjectBlocksSpawnPlatform(y, platform)){
					if(R8Array(GameObjectState, y) == State_Invincible && R8Array(GameObjectSpawnPlatformIndex, y) == platform){
						W8Array(TempSpawnUnsafeCounter, platform, (u8)(R8Array(TempSpawnUnsafeCounter, platform) + 1u));
					}
					break;
				}
				if(y == 0u){
					W8(Temp60, platform);
					return;
				}
			}
		}

		platform = GetNextSpawnSearchPlatform(x, platform);
		if(platform != 0xFFu){
			continue;
		}
		W8(Temp60, 0xFFu);
		return;
	}
}

#endif

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO)
void SetPlayersSpawnPalette(u8 x)
{
	if(x == 0u){
		W8(P5C1_Ram, 0x15u);
		W8(P5C2_Ram, 0xA9u);
		W8(P5C3_Ram, 0x85u);
	}else if(x == 1u){
		W8(P6C1_Ram, 0x0Du);
		W8(P6C2_Ram, 0x1Cu);
		W8(P6C3_Ram, 0x44u);
	}else{
		W8(P4C1_Ram, 0x39u);
		W8(P4C3_Ram, 0x33u);
	}
}

void SetPlayerPaletteInRam(u8 x)
{
	if(x == 0u){
		W8(P5C1_Ram, 0x1Eu);
		W8(P5C2_Ram, 0x1Eu);
		W8(P5C3_Ram, 0x1Eu);
		UpdatePlayerLivesDisplayed();
	}else if(x == 1u){
		W8(P6C1_Ram, 0xBCu);
		W8(P6C2_Ram, 0xBCu);
		W8(P6C3_Ram, 0xBCu);
		UpdatePlayerLivesDisplayed();
	}else{
		W8(P4C1_Ram, 0x0Du);
		W8(P4C3_Ram, 0x0Du);
	}
}

void SetPlayerSpawnInvulnerablePalette(u8 x)
{
	if(x == 0u){
		W8(P5C1_Ram, 0x0Du);
		W8(P5C2_Ram, 0x0Du);
		W8(P5C3_Ram, 0x0Du);
	}else if(x == 1u){
		W8(P6C1_Ram, 0x0Du);
		W8(P6C2_Ram, 0x0Du);
		W8(P6C3_Ram, 0x0Du);
	}
}

#endif

#ifndef JOUST_ASM_SPAWN_SHADOW
void UpdatePlatformDLWithSpawnedBirdGfx(u8 x)
{
	u8 platform = R8Array(GameObjectSpawnPlatformIndex, x) & 0x03u;
	StoreSpawnPlatformGfxBytes(platform, R8(Temp60PaletteAndWidth), R8(Temp61));
	W8Array(RiderObjectPaletteAndWidth, x, R8(Temp62));
	W8Array(BirdObjectPaletteAndWidth, x, R8(Temp63));
	W8(RenderListDirty, 1u);
}
#endif
