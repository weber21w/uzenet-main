#include "joust7800_flash.h"
#ifndef JOUST7800_TABLES_H
#define JOUST7800_TABLES_H

#include "joust7800_types.h"

extern const u8 PlatformTopCoordinate[7] JOUST_FLASH;
extern const u8 PlatformLeftsideCoordinate[7] JOUST_FLASH;
extern const u8 PlatformRightsideCoordinate[7] JOUST_FLASH;
extern const u8 PlatformCollisionCheckPointXLUT[11] JOUST_FLASH;
extern const u8 PlatformCollisionCheckPointYLUT[11] JOUST_FLASH;
extern const u8 PlatformXLeftEdge[7] JOUST_FLASH;
extern const u8 PlatformXRightEdge[7] JOUST_FLASH;
extern const u8 PlatformYTop[7] JOUST_FLASH;
extern const u8 PlatformYBottom[7] JOUST_FLASH;
extern const u8 PlatformXLeftBounce[7] JOUST_FLASH;
extern const u8 PlatformYBottomForBounceCheckLUT[7] JOUST_FLASH;
extern const u8 PlatformYTopForBounceCheckLUT[7] JOUST_FLASH;
extern const u8 PlatformXRightBounce[7] JOUST_FLASH;
extern const u8 XPositionIncrementTableLoLUT[11] JOUST_FLASH;
extern const u8 XPositionIncrementTableHiLUT[11] JOUST_FLASH;
extern const u8 ObjectScreenWrapXRightEdgeLUT[25] JOUST_FLASH;
extern const u8 ObjectScreenWrapXLeftEdgeLUT[25] JOUST_FLASH;
extern const u8 BirdWeightByTypeLUT[5] JOUST_FLASH;
extern const u8 BirdFlapLiftFactorLoLUT[5] JOUST_FLASH;
extern const u8 BirdFlapLiftFactorHiLUT[5] JOUST_FLASH;
extern const u8 BirdMaxDownVelocityByTypeLUT[5] JOUST_FLASH;
extern const u8 BirdMaxUpVelocityByTypeLUT[5] JOUST_FLASH;
extern const u8 ObjectOffsetXLUT[25] JOUST_FLASH;
extern const u8 ObjectOffsetYLUT[25] JOUST_FLASH;
extern const u8 ObjectCollisionWidthLUT[25] JOUST_FLASH;
extern const u8 ObjectCollisionHeightLUT[25] JOUST_FLASH;
extern const u8 TrollGrabHeight[25] JOUST_FLASH;
extern const u8 ObjectGrabYOffsetLUT[10] JOUST_FLASH;
extern const u8 InitialBirdDirection[11] JOUST_FLASH;
extern const u8 PlayerRespawnY[4] JOUST_FLASH;
extern const u8 PlayerRespawnX[4] JOUST_FLASH;
extern const u8 AITimerByBirdTypeAndDifficultyLoLUT[8] JOUST_FLASH;
extern const u8 AITimerByBirdTypeAndDifficultyHiLUT[8] JOUST_FLASH;
extern const u8 AIModeByBirdTypeAndDifficultyLUT[12] JOUST_FLASH;
extern const u8 TurnCheckTimerValuesLoLUT[12] JOUST_FLASH;
extern const u8 TurnCheckTimerValuesHiLUT[12] JOUST_FLASH;
extern const u8 AITimerDistantAggressive_ByType[5] JOUST_FLASH;
extern const u8 AITimerDistantPassive_Or_ApproachAggressive_ByType[5] JOUST_FLASH;
extern const u8 AITimerApproachPassive_ByType[5] JOUST_FLASH;
extern const u8 AITimerCloseDefensive_ByType[5] JOUST_FLASH;
extern const u8 AITimerEngagePassive_ByType[5] JOUST_FLASH;
extern const u8 AITimerMixedEngageAttack_ByType[5] JOUST_FLASH;
extern const u8 AITimerAttackAggressive_ByType[5] JOUST_FLASH;
extern const u8 BirdAIActionCategoryByProximityLUT[11] JOUST_FLASH;
extern const u8 NextEnemyBirdLevel[3] JOUST_FLASH;
extern const u8 NextEggPointLevelLUT[4] JOUST_FLASH;
extern const u8 EggPointLevelScoreHiLUT[4] JOUST_FLASH;
extern const u8 EggPointLevelScoreLoLUT[4] JOUST_FLASH;
extern const u8 BirdBornSFXType[10] JOUST_FLASH;
extern const u8 BirdSpawnInvulnAnimStateSequence_TypeA[60] JOUST_FLASH;
extern const u8 BirdSpawnInvulnAnimStateSequence_TypeB[60] JOUST_FLASH;
extern const u8 BirdPaletteAndWidthLUT[10] JOUST_FLASH;
extern const u8 RiderPaletteAndWidthLUT[10] JOUST_FLASH;
extern const u8 SpawnRiderPaletteAndWidthLUT[10] JOUST_FLASH;
extern const u8 SpawnPlatformPaletteAndWidthLUT[10] JOUST_FLASH;
extern const u8 SpawnBirdPaletteAndWidthLUT[10] JOUST_FLASH;
extern const u8 SpawnPlatformDLObjectLoLUT[4] JOUST_FLASH;
extern const u8 SpawnPlatformDLObjectHiLUT[4] JOUST_FLASH;

extern const u8 BirdWalkCycleGfxOffsetLUT[10] JOUST_FLASH;
extern const u8 BirdSpawnGfxOffsetLUT[10] JOUST_FLASH;
extern const u8 BirdGfxAnimationOffsetLUT[10] JOUST_FLASH;
extern const u8 PterrySpritePaletteAndWidthLUT[6] JOUST_FLASH;
extern const u8 DisplayListLoLUT[24] JOUST_FLASH;
extern const u8 DisplayListHiLUT[24] JOUST_FLASH;
extern const u8 GameDLStartLutLo[33] JOUST_FLASH;
extern const u8 GameDLStartLutHi[33] JOUST_FLASH;
extern const u8 BackgroundSpriteGfxLoLUT[33] JOUST_FLASH;
extern const u8 BackgroundSpriteGfxHiLUT[33] JOUST_FLASH;
extern const u8 BackgroundSpritePaletteWidthLUT[33] JOUST_FLASH;
extern const u8 BackgroundSpriteXCoordLUT[33] JOUST_FLASH;
extern const u8 HUDCharDLAddrLoLUT[6] JOUST_FLASH;
extern const u8 HUDCharDLAddrHiLUT[6] JOUST_FLASH;
extern const u8 MsgAndHUDCharObjectStringLoLUT[6] JOUST_FLASH;
extern const u8 MsgAndHUDCharObjectStringHiLUT[6] JOUST_FLASH;
extern const u8 MsgAndHUDCharObjectPaletteAndWidthLUT[6] JOUST_FLASH;
extern const u8 MsgAndHUDCharObjectXLUT[6] JOUST_FLASH;
extern const u8 MaxEnemyBirdCountLUT[10] JOUST_FLASH;
extern const u8 EggWaveEnemyTypeLUT[10] JOUST_FLASH;
extern const u8 PlatformsInLevelLUT[40] JOUST_FLASH;
extern const u8 EnemyWaveDataLUT_A[52] JOUST_FLASH;
extern const u8 EnemyWaveDataLUT_B[52] JOUST_FLASH;
extern const u8 NewEggXMaximum[8] JOUST_FLASH;
extern const u8 NewEggXOffset[8] JOUST_FLASH;
extern const u8 NewEggYCoordinate[8] JOUST_FLASH;
extern const u8 ES_LavaSparkleAnimationPtrLoLUT[5] JOUST_FLASH;
extern const u8 ES_LavaSparkleAnimationPtrHiLUT[5] JOUST_FLASH;
extern const u8 TopFlameAnimationGfxLoLUT[22] JOUST_FLASH;
extern const u8 BottomFlameAnimationGfxLoLUT[22] JOUST_FLASH;
extern const u8 RandB0Page[259] JOUST_FLASH;

#endif
