#ifndef JOUST7800_RAM_H
#define JOUST7800_RAM_H

#include "joust7800_types.h"
#include "joust7800_config.h"

#define JOUST7800_ADDRESS_SPACE_SIZE 0x2800u
#if JOUST_COMPACT_RAM
#include "joust7800_ram_layout.h"
#define JOUST7800_RAM_SIZE JOUST_COMPACT_RAM_BYTES
u16 JoustRam_Translate(u16 addr);
#else
#define JOUST7800_RAM_SIZE 0x2800u
#endif

/* Room chunks include deterministic wire padding, never additional SRAM. */
#define JOUST_ROOM_STATE_BYTES ((JOUST7800_RAM_SIZE+18u)&~15u)
extern u8 ram[JOUST7800_RAM_SIZE];
#include "joust7800_packed_flags.h"
#if JOUST_PACKED_BIRD_FLAGS
u8 JoustReadPackedRam(u16 addr);
void JoustWritePackedRam(u16 addr,u8 value);
#endif

#if defined(__GNUC__) && JOUST_COMPACT_RAM
#define JOUST_RAM_INLINE static inline __attribute__((always_inline))
#else
#define JOUST_RAM_INLINE static inline
#endif

JOUST_RAM_INLINE u16 JoustRam_Index(u16 addr)
{
#if JOUST_COMPACT_RAM
	/* Fold literal 7800 addresses at compile time. Dynamic array indices still
	 * use the checked translator, without emitting a region search per access. */
#if defined(__GNUC__)
	if(__builtin_constant_p(addr)){
#define CONSTANT_REGION(base, length, offset) \
		if((u16)(addr - (base)) < (length)){ return (u16)((offset) + addr - (base)); }
		JOUST_COMPACT_RAM_REGIONS(CONSTANT_REGION)
#undef CONSTANT_REGION
	}
#endif
#if defined(JOUST_RAM_FAST_ACCESS)
	/* Inlining exposes the array base and bounded index to the compiler;
	 * most object-array accesses then become a single packed SRAM address. */
#define INLINE_REGION(base, length, offset) \
	if(((base) == 0x0040u || (base) == 0x014Au || (base) == 0x1FF2u || \
		((base) >= 0x2010u && (base) <= 0x2659u)) && \
		(u16)(addr - (base)) < (length)){ return (u16)((offset) + addr - (base)); }
	JOUST_COMPACT_RAM_REGIONS(INLINE_REGION)
#undef INLINE_REGION
#endif
	return JoustRam_Translate(addr);
#else
	return addr % JOUST7800_RAM_SIZE;
#endif
}

JOUST_RAM_INLINE u8 R8(u16 addr)
{
#if JOUST_PACKED_BIRD_FLAGS
 if(!__builtin_constant_p(addr))return JoustReadPackedRam(addr);
 u8 code=JoustPackedLocation(addr);
 if(code!=255)return JoustPackedReadCode(code);
#endif
	return ram[JoustRam_Index(addr)];
}

JOUST_RAM_INLINE void W8(u16 addr, u8 value)
{
#if JOUST_PACKED_BIRD_FLAGS
 if(!__builtin_constant_p(addr)){JoustWritePackedRam(addr,value);return;}
 u8 code=JoustPackedLocation(addr);
 if(code!=255){JoustPackedWriteCode(code,value);return;}
#endif
	ram[JoustRam_Index(addr)] = value;
}

#if defined(__GNUC__) && JOUST_COMPACT_RAM
static inline __attribute__((always_inline)) u8 *RP(u16 addr)
#else
static inline u8 *RP(u16 addr)
#endif
{
#if defined(__GNUC__) && JOUST_COMPACT_RAM
	if(__builtin_constant_p(addr)){
#define POINTER_REGION(base, length, offset) \
		if((u16)(addr-(base)) < (length))return &ram[(offset)+addr-(base)];
		JOUST_COMPACT_RAM_REGIONS(POINTER_REGION)
#undef POINTER_REGION
	}
#endif
	return &ram[JoustRam_Index(addr)];
}

#if defined(__GNUC__)
#define JOUST_ARRAY_INLINE static inline __attribute__((always_inline))
#else
#define JOUST_ARRAY_INLINE static inline
#endif

JOUST_ARRAY_INLINE u16 JoustRam_ArrayIndex(u16 base,u16 slot)
{
#if JOUST_COMPACT_RAM
#if defined(__GNUC__)
	if(__builtin_constant_p(base)){
#define ARRAY_REGION(start, length, offset) \
		if((u16)(base-(start)) < (length) && slot < (length)-(u16)(base-(start))) \
			return (u16)((offset)+base-(start)+slot);
		JOUST_COMPACT_RAM_REGIONS(ARRAY_REGION)
#undef ARRAY_REGION
	}
#endif
	/* A sentinel index can reach another packed interval. Preserve its exact
	 * original address rather than indexing across a removed RAM gap. */
	return JoustRam_Translate((u16)(base+slot));
#else
	return (u16)(base+slot) % JOUST7800_RAM_SIZE;
#endif
}

JOUST_ARRAY_INLINE u8 R8Array(u16 base,u16 slot)
{
#if JOUST_PACKED_BIRD_FLAGS
#define PACKED_READ(baseaddr,count,code) if(base==baseaddr){if(slot<count)return JoustPackedReadField(slot,code==32?0:code==64?1:code==96?2:code==128?3:5,code>=128?3:1);return JoustReadPackedRam(base+slot);}
 PACKED_READ(0x00f3u,10,32) PACKED_READ(0x2272u,25,64)
 PACKED_READ(0x014au,10,96) PACKED_READ(0x233au,25,128)
 PACKED_READ(0x202eu,10,160)
#undef PACKED_READ
#define PACKED_DIRECT_READ(start,length,offset) if(__builtin_constant_p(base) && (u16)(base-start)<length && slot<length-(u16)(base-start))return ram[offset+base-start+slot];
 JOUST_COMPACT_RAM_REGIONS(PACKED_DIRECT_READ)
#undef PACKED_DIRECT_READ
 return JoustReadPackedRam(base+slot);
#else
 return ram[JoustRam_ArrayIndex(base,slot)];
#endif
}

JOUST_ARRAY_INLINE void W8Array(u16 base,u16 slot,u8 value)
{
#if JOUST_PACKED_BIRD_FLAGS
#define PACKED_WRITE(baseaddr,count,code) if(base==baseaddr){if(slot<count)JoustPackedWriteCode(code+slot,value);else JoustWritePackedRam(base+slot,value);return;}
 PACKED_WRITE(0x00f3u,10,32) PACKED_WRITE(0x2272u,25,64)
 PACKED_WRITE(0x014au,10,96) PACKED_WRITE(0x233au,25,128)
 PACKED_WRITE(0x202eu,10,160)
#undef PACKED_WRITE
#define PACKED_DIRECT_WRITE(start,length,offset) if(__builtin_constant_p(base) && (u16)(base-start)<length && slot<length-(u16)(base-start)){ram[offset+base-start+slot]=value;return;}
 JOUST_COMPACT_RAM_REGIONS(PACKED_DIRECT_WRITE)
#undef PACKED_DIRECT_WRITE
 JoustWritePackedRam(base+slot,value);
#else
 ram[JoustRam_ArrayIndex(base,slot)]=value;
#endif
}

/* Hardware register shadows used by the portable stub. */
/* Semantic object consumers have already bounded their slot to the appropriate
 * object class. Avoid the generic original-address alias lookup in hot views. */
JOUST_ARRAY_INLINE u8 JoustObjectFlag(u16 base,u8 slot){
#if JOUST_PACKED_BIRD_FLAGS
 if(base==0x00f3u)return JoustPackedReadField(slot,0,1);
 if(base==0x2272u)return JoustPackedReadField(slot,1,1);
 if(base==0x014au)return JoustPackedReadField(slot,2,1);
 if(base==0x233au)return JoustPackedReadField(slot,3,3);
 if(base==0x202eu)return JoustPackedReadField(slot,5,3);
#endif
 return R8Array(base,slot);
}

/* Hardware register shadows used by the portable stub. */
#define INPT4 0x000Cu
#define INPT5 0x000Du
#define AUDC0 0x0015u
#define AUDC1 0x0016u
#define AUDF0 0x0017u
#define AUDF1 0x0018u
#define AUDV0 0x0019u
#define AUDV1 0x001Au
#define SWCHA 0x0280u
#define SWCHB 0x0282u
#define CTRL 0x003Cu
#define CHARBASE 0x0034u

/* Zero-page and gameplay RAM labels from joust7800-disassembly.txt. */
#define P0Score 0x0040u
#define P0ExtraLifeScore 0x0043u
#define P1Score 0x0045u
#define P1ExtraLifeScore 0x0048u
#define PlayerCount 0x004Au
#define DemoMode 0x004Bu
#define Difficulty 0x004Cu
#define TimerHi 0x004Du
#define TimerLo 0x004Eu
#define IncrementingRandSeed 0x004Fu
#define P0LastFire 0x0050u
#define P1LastFire 0x0051u
#define P0CurrentFire 0x0052u
#define P1CurrentFire 0x0053u
#define MenuJoyDebounceTimer 0x0054u
#define MenuSelectDebounceTimer 0x0055u
#define MenuResetTimer 0x0056u
#define PrevPausedState 0x0057u
#define PrevResetState 0x0058u
#define PrevSelectState 0x0059u
#define Temp5E 0x005Eu
#define TempPterryCoordY 0x005Eu
#define TempSavedYForHunterBirdSpawn 0x005Eu
#define Temp5F 0x005Fu
#define TempPterryCoordX 0x005Fu
#define Temp60 0x0060u
#define Temp60ScoreAdd 0x0060u
#define Temp60PaletteAndWidth 0x0060u
#define TempPterryScoreValue 0x0060u
#define Temp60MinPhysicsXSpeedIndex 0x0060u
#define Temp61 0x0061u
#define Temp61ScoreAdd 0x0061u
#define Temp61SpriteXCoord 0x0061u
#define Temp61MaxPhysicsXSpeedIndex 0x0061u
#define Temp62 0x0062u
#define Temp62ScoreAdd 0x0062u
#define Temp62MaxFallSpeed 0x0062u
#define Temp63 0x0063u
#define Temp63MaxRiseSpeedNeg 0x0063u
#define Temp63SpriteYCoord 0x0063u
#define Temp64 0x0064u
#define Temp64WeightFactor 0x0064u
#define Temp64SpriteYOffset 0x0064u
#define Temp65 0x0065u
#define Temp66 0x0066u
#define TempCollisionOverlap 0x0067u
#define Temp68 0x0068u
#define Temp69 0x0069u
#define Temp6ASFXIndex 0x006Au
#define SFXChannel0Index 0x006Bu
#define SFXChannel1Index 0x006Cu
#define BridgeBurningWidth 0x006Du
#define ESTemp6E 0x006Eu
#define ESTemp6ELavaRiseCounter 0x006Eu

#define TitleColorIndex 0x0070u
#define TitleColorChangeCountdown 0x0071u
#define ColorCycleIndex 0x0072u
#define ColorChangeTimer 0x0073u
#define EasterEggJoyDownCount 0x0079u
#define EasterEggJoyLeftCount 0x007Au
#define LeftFlameAnimationIndex 0x0070u
#define RightFlameAnimationIndex 0x0071u
#define EggsPresentCount 0x0072u
#define EnemyBirdCount 0x0073u
#define TrollState 0x0074u
#define TrollXCoord 0x0075u
#define TrollYCoord 0x0076u
#define TrollTargetIndex 0x0077u
#define TrollGfxOffset 0x0078u
#define PterryCountdownLo 0x0079u
#define PterryCountdownHi 0x007Au
#define PterryAliveCount 0x007Bu
#define EnemyAITargetDelayBase 0x007Cu
#define TrollPullingVelocity 0x007Du
#define TrollMinimumGrabYCoord 0x007Eu
#define TrollMinimumTargetYCoord 0x007Fu
#define BirdPhysicsIndexMinByType 0x0080u
#define BirdPhysicsIndexMaxByType 0x0085u
#define P0EggPointLevel 0x008Au
#define P1EggPointLevel 0x008Bu
#define P0Lives 0x008Cu
#define P1Lives 0x008Du
#define GamePacingTimer 0x008Eu
#define DemoTimer 0x008Fu
#define GameEndDelayTimer 0x0090u
#define EnemyIsSpawning 0x0091u
#define PlatformPresentBitmask 0x0092u
#define Level 0x0093u
#define LevelBCD 0x0094u
#define GameActiveFlag 0x0095u
#define RenderListCount 0x0096u
#define RenderListDirty 0x0097u
#define LevelWasSurvived 0x0098u
#define PlayersWereATeam 0x0099u
#define PlayerWasGladiator 0x009Au
#define PterryWave 0x009Bu
#define IsEggWave 0x009Cu
#define PlatformsInLevel 0x009Du
#define OldPlatformPresentBitmask 0x009Eu
#define MaxActiveEnemyIndex 0x009Fu
#define SpawnPlatformDissolved0 0x00A0u
#define SpawnPlatformDissolved1 0x00A1u
#define SpawnPlatformDissolved2 0x00A2u
#define SpawnPlatformDissolved3 0x00A3u
#define MaxEnemyBirdCount 0x00A4u
#define EggWaveEnemyType 0x00A5u
#define P0DeathState 0x00A6u
#define P1DeathState 0x00A7u
#define PlayerExplosionXCoord 0x00A8u
#define PlayerExplosionYCoord 0x00AAu
#define ESRoutineIndex 0x00ACu
#define ESRoutineTimer 0x00BEu
#define GameObjectState 0x00D0u
#define PterryState1 0x00DAu
#define PterryState2 0x00DBu
#define PterryState3 0x00DCu
#define EggStateBase 0x00DDu
#define GameObjectAIMode 0x00E9u
#define GameObjectAlive 0x00F3u
#define NMIModeFlag 0x00FDu
#define GameObjectPlatformSkipState 0x014Au
#define GameObjectXCoordHi 0x0154u
#define EggX 0x0161u
#define GameObjectYCoordHi 0x016Du
#define EggY 0x017Au
#define BirdObjectPaletteAndWidth 0x0186u
#define PaletteInRam 0x0190u
#define P4C1_Ram 0x019Cu
#define P4C2_Ram 0x019Du
#define P4C3_Ram 0x019Eu
#define P5C1_Ram 0x019Fu
#define P5C2_Ram 0x01A0u
#define P5C3_Ram 0x01A1u
#define P6C1_Ram 0x01A2u
#define P6C2_Ram 0x01A3u
#define P6C3_Ram 0x01A4u
#define Platform56GfxLo 0x1A13u
#define Platform56PaletteWidth 0x1A14u
#define Platform5XCoordinate 0x1A16u
#define Platform6XCoordinate 0x1A1Au
#define Platform4GfxLo 0x1A6Du
#define Platform4PaletteWidth 0x1A6Eu
#define Platform4XCoordinate 0x1A70u
#define SpawnPoint4XCoordinate 0x1A74u
#define Platform0GfxLo 0x1D43u
#define Platform0PaletteWidth 0x1D44u
#define Platform0XCoordinate 0x1D46u
#define BridgeRightGfxByte1 0x1F4Fu
#define LeftTopFlameGfxLo 0x1F50u
#define BridgeLeftGfxByte1 0x1F53u
#define BridgeRightGfxByte2 0x1F57u
#define BridgeLeftGfxByte2 0x1F5Bu
#define BridgeRightGfxByte3 0x1FA5u
#define BridgeLeftGfxByte3 0x1FA9u
#define RightTopFlameGfxLo 0x1F4Cu
#define RightBottomFlameGfxLo 0x1FA2u
#define LeftBottomFlameGfxLo 0x1FA6u
#define RightLavaLevelWave3 0x1FACu
#define LeftLavaLevelWave3 0x1FB0u
#define RightLavaLevelWave2 0x1FC7u
#define LeftLavaLevelWave2 0x1FC3u
#define RightLavaLevelWave1 0x1FDDu
#define LeftLavaLevelWave1 0x1FD9u
#define UnusedPlayerStateArray 0x210Cu
#define TempSpawnUnsafeCounter 0x2110u
#define GameObjectFootstepAnimIndex 0x1FF2u
#define GameObjectFootstepAnimTimer 0x1FFCu
#define GameObjectAITargetDelayTimer 0x2010u
#define GameObjectSpawnPlatformIndex 0x201Au
#define BirdInvulnerable 0x2024u
#define GameObjectSkidDirection 0x202Eu
#define P0SkidDirection 0x202Eu
#define P1SkidDirection 0x202Fu
#define MessageLine0Enable 0x2038u
#define MessageLine1Enable 0x2039u
#define MessageLine2Enable 0x203Au
#define MessageLine3Enable 0x203Bu

#define SFXVoiceTimerBase 0x2100u
#define SFXPitchCursorBase 0x2102u
#define SFXDistortionCursorBase 0x2104u
#define SFXVolumeCursorBase 0x2106u
#define MessageLine0Timer 0x2108u
#define MessageLine1Timer 0x2109u
#define MessageLine2Timer 0x210Au
#define MessageLine3Timer 0x210Bu
#define P0JoyDelay 0x2114u
#define P1JoyDelay 0x2115u
#define P0FireDebounce 0x2116u
#define P1FireDebounce 0x2117u

#define TitleBorderStr0 0x2200u
#define TitleBorderStr1 0x2201u
#define TitleBorderStr2 0x2202u
#define TitleBorderStr3 0x2203u
#define TitleBorderStr4 0x2204u
#define TitleBorderStr5 0x2205u
#define TitleCopyrightCharBuffer 0x2244u
#define TitleScreenLogoCharBuffer 0x2260u
#define EasterEggXCoordinate1 0x1D96u
#define EasterEggXCoordinate2 0x1DF0u
#define EasterEggXCoordinate3 0x1E4Bu
#define MenuTwoPlayerTextXCoord 0x1EA5u
#define MenuDifficultyTextXCoord 0x1EFFu
#define MenuOnePlayerTextXCoord 0x1F59u
#define ObjectWiggleAnimation 0x220Eu
#define GameObjectXCoordLo 0x2227u
#define GameObjectYCoordLo 0x2240u
#define ObjectBirdLevelAndType 0x2259u
#define EggLevelAndType 0x2266u
#define GameObjectInAir 0x2272u
#define GameObjectYVelocityLo 0x228Bu
#define GameObjectYVelocityHi 0x22A4u
#define GameObjectXVelocity 0x22BDu
#define GameObjectHunterIndex 0x22D6u
#define GameObjectCountdownHi 0x2308u
#define GameObjectCountdownLo 0x2321u
#define GameObjectDirection 0x233Au
#define GameObjectAnimationFrame 0x2360u
#define GameObjectPreyIndex 0x237Au
#define GameObjectTimerResetValue 0x2387u
#define GameObjectEventTimer1 0x2394u
#define GameObjectAnimationCounter 0x23A1u
#define GameObjectAnimationDelay 0x23AEu
#define GameObjectChargingTimer 0x23BBu
#define PterryDefeatedFlag 0x23C8u
#define EnemyBirdTypesForLevel 0x23C8u
#define PterryAgressionFlag 0x23D2u
#define GameObjectTurnCheckTimerLo 0x23DAu
#define GameObjectTurnCheckTimerHi 0x23E4u
#define GameObjectTurnTimerIndex 0x23EEu
#define GameObjectAITimerHi 0x23F8u
#define GameObjectAITimerLo 0x2402u
#define PlatformDissolveAnimationFlag0 0x240Fu
#define PlatformDissolveAnimationXCoord0 0x2415u
#define PlatformDissolveAnimationYCoord0 0x241Bu
#define RiderObjectPaletteAndWidth 0x2421u
#define DisplayListLo 0x242Bu
#define DisplayListHi 0x2443u
#define RenderListDLLo 0x245Bu
#define RenderListDLHi 0x24B0u
#define RenderListGfxDataLo 0x2505u
#define RenderListGfxDataHi 0x255Au
#define RenderListPaletteAndWidth 0x25AFu
#define RenderListXCoord 0x2604u
#define HudDisplayStringBuffer 0x2659u
#define MessageLine0Buffer 0x2671u
#define MessageLine1Buffer 0x2685u
#define MenuLine1CharBuffer 0x2685u
#define MessageLine2Buffer 0x2699u
#define MenuLine2CharBuffer 0x2699u
#define MessageLine3Buffer 0x26ADu
#define DifficultyLevelCharBuffer 0x26ADu
#define HudWaveNumberDigit1 0x267Cu
#define HudWaveNumberDigit2 0x267Du
#define SurvivalWaveFlag 0x26C1u
#define TeamWaveFlag 0x26C2u
#define GladiatorWaveFlag 0x26C3u
#define ScorePopup_ActiveTimerBase 0x26C4u
#define ScorePopup_XCoordBase 0x26D0u
#define ScorePopup_ZoneIndexBase 0x26DCu
#define ScorePopup_CharDataLoBase 0x26E8u
#define FinalDLL_PointerStorage_Hi 0x275Eu
#define FinalDLL_PointerStorage_Lo 0x275Fu
#define CurrentPlayer 0x27AEu
#define HscScoreBuffer 0x27AFu

#define HscLogoDLRamBase 0x18B4u
#define HscArgumentBlockRam 0x2500u
#define HscDifficultyNamePtrLo 0x2506u
#define HscDifficultyNamePtrHi 0x2507u
#define HscStatusOrDisplayTime 0x250Eu
#define DisplayEasterEggFlag 0x27CEu

#endif
