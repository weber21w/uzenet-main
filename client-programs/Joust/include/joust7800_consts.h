#ifndef JOUST7800_CONSTS_H
#define JOUST7800_CONSTS_H

#include "joust7800_types.h"

#define Difficulty_Beginner 0x00u
#define Difficulty_Intermediate 0x01u
#define Difficulty_Advanced 0x02u
#define Difficulty_Expert 0x03u

#define PLAYER1_OBJECT_INDEX 0x01u
#define PLAYER1_COLLISION_HEIGHT_SPECIAL 0x0Bu

#define State_Dead 0x00u
#define State_Born1 0x03u
#define State_Normal 0x04u
#define State_Hit 0x05u
#define State_Invincible 0x06u
#define State_Born2 0x07u
#define State_TrollHasBird 0x08u
#define State_BirdSeekingRider 0x14u
#define State_BirdPrepareSlideForRider 0x15u
#define State_BirdSlidingToRider 0x16u
#define State_BirdFinalApproachToRider 0x17u

#define TrollState_Hiding 0x00u
#define TrollState_Holding 0x01u
#define TrollState_Retreating 0x02u
#define TrollState_Jumping 0xFFu

#define PterryState_Normal 0x0Au
#define PterryState_Charging 0x0Bu
#define PterryState_Leaving 0x0Cu
#define PterryState_DefeatedVisual 0x0Du

#define EggState_None 0x00u
#define EggState_Egg 0x01u
#define EggState_Hatching 0x02u
#define EggState_RiderOnShell 0x03u
#define EggState_StandingRider 0x04u

#define EGG_WEIGHT_FACTOR 0x04u
#define EGG_MAX_RISE_SPEED_NEG 0xFFu
#define EGG_MAX_FALL_SPEED 0x01u
#define EGG_X_SPEED_LUT_MAX_CLAMP_INDEX 0x02u
#define EGG_X_SPEED_LUT_MIN_CLAMP_INDEX 0x08u

#define MinEnemyBirdObjectIndex 0x02u
#define MaxEnemyBirdSlots 0x0Au

#define Direction_Right 0x01u
#define Direction_Left 0xFFu
#define TOP_SCREEN_Y_BOUNDARY 0x10u
#define X_VEL_TO_LUT_INDEX_OFFSET 0x05u

#define SKID_VELOCITY_THRESHOLD_RIGHT 0x03u
#define SKID_VELOCITY_THRESHOLD_LEFT 0xFEu
#define SKID_ANIMATION_FRAME 0x04u

#define SFX_CoinDrop 0x00u
#define SFX_FreeBird 0x01u
#define SFX_PickupEgg 0x02u
#define SFX_GameStart 0x03u
#define SFX_BirdPlatformBounce 0x04u
#define SFX_BirdBirdBounce 0x05u
#define SFX_PlayerFootstep 0x06u
#define SFX_PterryDefeated 0x07u
#define SFX_PterryCharging 0x08u
/* Audio-only cue; ScheduleSFX normalizes this to charging in gameplay RAM. */
#define SFX_PterryArrival 0x88u
#define SFX_PlayerBorn 0x09u
#define SFX_Invulnerable 0x0Au
#define SFX_EggWigglingHatching 0x0Bu
#define SFX_EnemyBirdBorn 0x0Cu
#define SFX_TrollJumping 0x0Du
#define SFX_PlatformDissolve 0x0Eu
#define SFX_Skid 0x0Fu
#define SFX_BirdExplosion 0x10u
#define SFX_CheepCheep 0x11u
#define SFX_PlayerBirdFlap 0x12u
#define SFX_ChannelAvailable 0xFFu
#define SFX_COUNT 19u

#define HunterBirdXVel_Right 0x02u
#define HunterBirdXVel_Left 0xFDu
#define HunterBirdX_OffscreenLeft 0x1Au
#define HunterBirdX_OffscreenRight 0xBEu
#define HunterBirdYOffsetAboveRider 0x0Fu

#define AIActionCat_CloseDefensive 0x00u
#define AIActionCat_OptimalAttack 0x01u
#define AIActionCat_ModerateEngage 0x02u
#define AIActionCat_FarApproach 0x03u
#define AIActionCat_DistantHold 0x04u
#define AIActionCat_DistantFallback 0xFFu


#define SWCHB_Reset_Mask 0x01u
#define SWCHB_Select_Mask 0x02u
#define SWCHB_Pause_Mask 0x08u

#define CTRL_DMA_ON_160AB 0x40u
#define CTRL_DMA_OFF 0x60u
#define CTRL_DMA_ON_320AC 0x4Bu

#define InitialTimerHiByteValue 0x00u
#define DifficultyLoopCounterBase 0x03u
#define TimerLevelCalcBaseValue 0x27u
#define RandomTimerLoopAddend 0x40u

#endif
