#include "joust7800_flash.h"
#include "joust7800_game.h"
#include "joust7800_consts.h"
#include "joust7800_platform.h"
#include "joust7800_ram.h"
#include "joust7800_tables.h"

u8 Abs8AfterSub(u8 a)
{
	if((a & 0x80u) == 0u){
		return a;
	}
	return (u8)((a ^ 0xFFu) + 1u);
}

u8 ClampTrollTargetIndex(u8 object_index)
{
	return (object_index < 10u) ? object_index : 9u;
}

u8 GetTrollTargetSearchStartIndex(void)
{
	return 9u;
}

u8 GetTrollJumpStartY(void)
{
	return 0xB6u;
}

u8 GetTrollRetreatFinishedY(void)
{
	return 0xB6u;
}

u8 GetTrollRetreatHiddenY(void)
{
	return 0u;
}

u8 GetTrollHeldObjectDeathY(void)
{
	return 0xBBu;
}

bool TrollHeldObjectReachedDeathY(u8 object_y)
{
	return object_y >= GetTrollHeldObjectDeathY();
}

u8 GetTrollGrabY(u8 object_index, u8 object_y)
{
	return (u8)(object_y + JOUST_READ_BYTE(ObjectGrabYOffsetLUT, ClampTrollTargetIndex(object_index)));
}

u8 GetTrollGfxFrameForDelta(u8 delta)
{
	if(delta < 0x03u){
		return 0x06u;
	}
	if(delta < 0x06u){
		return 0x04u;
	}
	if(delta < 0x09u){
		return 0x02u;
	}
	return 0x00u;
}

u8 GetTrollGfxFrameForTargetY(u8 object_index, u8 object_y, u8 troll_y)
{
	u8 grab_y = GetTrollGrabY(object_index, object_y);
	return GetTrollGfxFrameForDelta(Abs8AfterSub((u8)(grab_y - troll_y)));
}

bool TrollObjectStateAllowsTarget(u8 state, u8 alive)
{
	return state == State_Normal && alive != 0u;
}

bool TrollXInGrabZone(u8 object_x)
{
	return object_x < 0x33u || object_x >= 0xA4u;
}

bool TrollTargetCandidateIsValid(u8 state, u8 alive, u8 object_x, u8 object_y, u8 min_target_y)
{
	if(!TrollObjectStateAllowsTarget(state, alive)){
		return false;
	}
	if(object_y < min_target_y){
		return false;
	}
	return TrollXInGrabZone(object_x);
}

bool TrollAiEnabledForLevelDifficulty(u8 level, u8 difficulty)
{
	return level >= 0x03u && difficulty != Difficulty_Beginner;
}

bool TrollGrabYReachesTroll(u8 grab_y, u8 troll_y)
{
	return grab_y >= troll_y;
}

bool TrollGrabYReachesMinimum(u8 grab_y, u8 minimum_grab_y)
{
	return grab_y >= minimum_grab_y;
}

u8 GetTrollPullVelocityLoAfterGrab(u8 y_velocity_lo, u8 pulling_velocity)
{
	return (u8)((u16)y_velocity_lo + pulling_velocity);
}

u8 GetTrollPullVelocityHiAfterGrab(u8 y_velocity_lo, u8 y_velocity_hi, u8 pulling_velocity)
{
	u16 vy = (u16)y_velocity_lo + pulling_velocity;
	return (u8)(y_velocity_hi + (u8)(vy >> 8u));
}

static void SetTrollGrabGfxFrame(u8 x)
{
	x = ClampTrollTargetIndex(x);
	W8(TrollGfxOffset, GetTrollGfxFrameForTargetY(x, R8Array(GameObjectYCoordHi, x), R8(TrollYCoord)));
}

static void Troll_StartJump(u8 x)
{
	W8(TrollXCoord, R8Array(GameObjectXCoordHi, x));
	W8(TrollState, TrollState_Jumping);
	ScheduleSFX(SFX_TrollJumping);
	SetTrollGrabGfxFrame(x);
}

static bool TrollTargetIsValid(u8 x)
{
	return TrollTargetCandidateIsValid(
		R8Array(GameObjectState, x),
		R8Array(GameObjectAlive, x),
		R8Array(GameObjectXCoordHi, x),
		R8Array(GameObjectYCoordHi, x),
		R8(TrollMinimumTargetYCoord));
}

static void TrollTargetInvalid(u8 x)
{
	W8(TrollState, TrollState_Retreating);
	SetTrollGrabGfxFrame(x);
}

static void TrollGrabbedTheBird(u8 x, u8 grab_y)
{
	u8 ylo = R8Array(GameObjectYVelocityLo, x);
	u8 yhi = R8Array(GameObjectYVelocityHi, x);
	u8 pulling_velocity = R8(TrollPullingVelocity);

	W8(TrollYCoord, grab_y);
	W8Array(GameObjectXVelocity, x, 0u);
	W8Array(GameObjectYVelocityLo, x, GetTrollPullVelocityLoAfterGrab(ylo, pulling_velocity));
	W8Array(GameObjectYVelocityHi, x, GetTrollPullVelocityHiAfterGrab(ylo, yhi, pulling_velocity));
	W8Array(GameObjectXCoordHi, x, R8(TrollXCoord));
	SetTrollGrabGfxFrame(x);
}

static void TrollInAirProcessing(void)
{
	u8 x = R8(TrollTargetIndex);
	u8 grab_y;

	if(x >= 10u || !TrollTargetIsValid(x)){
		TrollTargetInvalid(ClampTrollTargetIndex(x));
		return;
	}
	W8(TrollXCoord, R8Array(GameObjectXCoordHi, x));
	grab_y = GetTrollGrabY(x, R8Array(GameObjectYCoordHi, x));
	if(TrollGrabYReachesTroll(grab_y, R8(TrollYCoord))){
		if(TrollGrabYReachesMinimum(grab_y, R8(TrollMinimumGrabYCoord))){
			TrollGrabbedTheBird(x, grab_y);
		}else{
			Troll_StartJump(x);
		}
		return;
	}
	if(TrollGrabYReachesMinimum(R8(TrollYCoord), R8(TrollMinimumGrabYCoord))){
		W8(TrollYCoord, (u8)(R8(TrollYCoord) - 1u));
	}
	SetTrollGrabGfxFrame(x);
}

static void TrollHoldingBirdUpdateState(void)
{
	u8 x = R8(TrollTargetIndex);
	u8 grab_y;

	if(x >= 10u){
		TrollTargetInvalid(ClampTrollTargetIndex(x));
		return;
	}
	if(R8Array(GameObjectState, x) != State_Normal && R8Array(GameObjectAlive, x) == 0u){
		TrollTargetInvalid(x);
		return;
	}
	grab_y = GetTrollGrabY(x, R8Array(GameObjectYCoordHi, x));
	if(TrollGrabYReachesMinimum(grab_y, R8(TrollMinimumGrabYCoord))){
		TrollGrabbedTheBird(x, grab_y);
	}else{
		Troll_StartJump(x);
	}
}

static void TrollIsRetreating(void)
{
	W8(TrollYCoord, (u8)(R8(TrollYCoord) + 1u));
	if(R8(TrollYCoord) >= GetTrollRetreatFinishedY()){
		W8(TrollState, TrollState_Hiding);
		W8(TrollYCoord, GetTrollRetreatHiddenY());
	}
	W8(TrollGfxOffset, 0u);
}

static void SearchForTrollTarget(void)
{
	for(u8 x = GetTrollTargetSearchStartIndex(); ; x--){
		if(TrollTargetIsValid(x)){
			W8(TrollTargetIndex, x);
			W8(TrollYCoord, GetTrollJumpStartY());
			Troll_StartJump(x);
			return;
		}
		if(x == 0u){
			break;
		}
	}
}

void TrollAiLogic(void)
{
	u8 state;

	if(!TrollAiEnabledForLevelDifficulty(R8(Level), R8(Difficulty))){
		return;
	}
	state = R8(TrollState);
	if(state == TrollState_Hiding){
		SearchForTrollTarget();
		return;
	}
	if((state & 0x80u) != 0u){
		TrollInAirProcessing();
		return;
	}
	if(state == TrollState_Holding){
		TrollHoldingBirdUpdateState();
		return;
	}
	TrollIsRetreating();
}
