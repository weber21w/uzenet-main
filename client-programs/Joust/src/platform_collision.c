#include "joust7800_flash.h"
#include "joust7800_game.h"
#include "joust7800_consts.h"
#include "joust7800_platform.h"
#include "joust7800_ram.h"
#include "joust7800_tables.h"

static bool neg8(u8 v)
{
	return (v & 0x80u) != 0u;
}

static u8 add1_after_bcs(u8 v)
{
	return (u8)(v + 1u);
}

static void finalize_no_hit(void)
{
	W8(Temp64, 0u);
}


u8 GetEggPlatformCollisionPoint(void)
{
	return 0x04u;
}

u8 GetBirdPlatformCollisionPoint(u8 skid_direction)
{
	return (skid_direction != 0u) ? 0x0Au : 0x00u;
}

u8 GetShallowPlatformCollisionPoint(u8 object_index)
{
	return (object_index == 1u) ? 0x08u : 0x02u;
}

u8 GetPterryPlatformCollisionPoint(void)
{
	return 0x06u;
}

u8 GetPlatformCollisionPointXOffset(u8 point)
{
	return JOUST_READ_BYTE(PlatformCollisionCheckPointXLUT, point);
}

u8 GetPlatformCollisionPointYOffset(u8 point)
{
	return JOUST_READ_BYTE(PlatformCollisionCheckPointYLUT, point);
}

u8 GetPlatformCollisionPointX(u8 point, u8 object_x)
{
	return (u8)(GetPlatformCollisionPointXOffset(point) + object_x);
}

u8 GetPlatformCollisionPointY(u8 point, u8 object_y)
{
	return (u8)(GetPlatformCollisionPointYOffset(point) + object_y);
}

u8 GetPlatformEdgeCheckX(u8 point, u8 object_x)
{
	return GetPlatformCollisionPointX(point, object_x);
}

u8 GetPlatformEdgeCheckY(u8 point, u8 object_y)
{
	return (u8)(GetPlatformCollisionPointY(point, object_y) + 1u);
}

bool MovingLeftForShallowBridgeCollision(u8 x_velocity)
{
	return (x_velocity & 0x80u) != 0u;
}

bool BirdShallowBridgeCollisionApplies(u8 object_x, u8 object_y, u8 x_velocity)
{
	return object_x >= 0xAAu && object_x != 0xAAu && object_x < 0xB0u &&
		object_y >= 0x62u && object_y < 0x66u &&
		MovingLeftForShallowBridgeCollision(x_velocity);
}

bool PterryShallowBridgeCollisionApplies(u8 object_x, u8 object_y, u8 x_velocity)
{
	return object_x >= 0xAAu && object_x < 0xADu &&
		object_y >= 0x62u && object_y < 0x67u &&
		MovingLeftForShallowBridgeCollision(x_velocity);
}

u8 GetShallowBridgeCollisionFlag(void)
{
	return 0x02u;
}

u8 GetShallowBridgeCollisionX(void)
{
	return 0xAAu;
}

u8 GetShallowBridgeCollisionY(void)
{
	return 0x73u;
}

bool PlatformEdgeXInBounds(u8 point_x, u8 object_x, u8 left_edge, u8 right_edge)
{
	return (u8)(point_x - 0x03u) >= left_edge && (u8)(right_edge - 0x03u) >= object_x;
}

u8 GetLavaBridgeEdgeCheckY(void)
{
	return 0xB0u;
}

u8 GetLavaBridgeRightEdge(u8 bridge_burning_width)
{
	return (u8)(0xE0u - bridge_burning_width);
}

bool LavaBridgeEdgeXInBounds(u8 point_x, u8 object_x, u8 bridge_burning_width)
{
	u8 right = GetLavaBridgeRightEdge(bridge_burning_width);
	return right > object_x && point_x > bridge_burning_width;
}

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
u8 CheckPlatformCollisionWithPoint(u8 x, u8 point)
{
	u8 temp60;
	u8 d;
	u8 r;
	u8 overlap;
	u8 mask;

	W8(Temp5E, R8Array(GameObjectXCoordHi, x));
	W8(Temp5F, R8Array(GameObjectYCoordHi, x));
	W8(Temp62, GetPlatformCollisionPointX(point, R8(Temp5E)));
	W8(Temp61, GetPlatformCollisionPointY(point, R8(Temp5F)));
	mask = R8(PlatformPresentBitmask);

	for(s8 sy = 6; sy >= 0; sy--){
		u8 y = (u8)sy;
		bool present = (mask & 0x01u) != 0u;
		mask >>= 1u;
		if(!present){
			continue;
		}

		if(R8(Temp61) < JOUST_READ_BYTE(PlatformYTop, y)){
			finalize_no_hit();
			return 0u;
		}
		if(R8(Temp5F) >= JOUST_READ_BYTE(PlatformYBottom, y)){
			continue;
		}
		if(R8(Temp62) <= JOUST_READ_BYTE(PlatformXLeftEdge, y)){
			continue;
		}
		if(R8(Temp5E) >= JOUST_READ_BYTE(PlatformXRightEdge, y)){
			continue;
		}

		temp60 = (u8)((u8)(R8(Temp61) + 0x04u) >> 3u);

		r = (u8)(R8(Temp62) - JOUST_READ_BYTE(PlatformXLeftBounce, y));
		if(neg8(r)){
			overlap = 0x64u;
		}else{
			d = (u8)(r - temp60);
			if(r < temp60){
				continue;
			}
			overlap = add1_after_bcs(d);
			W8(TempCollisionOverlap, overlap);
			W8(Temp64, 0x01u);
			W8(Temp65, (u8)(R8(Temp5E) - overlap));
			W8(Temp66, R8(Temp5F));
		}

		r = (u8)(JOUST_READ_BYTE(PlatformXRightBounce, y) - R8(Temp5E));
		if(!neg8(r)){
			d = (u8)(r - temp60);
			if(r < temp60){
				continue;
			}
			d = add1_after_bcs(d);
			if(d < overlap){
				overlap = d;
				W8(TempCollisionOverlap, overlap);
				W8(Temp65, (u8)(R8(Temp5E) + overlap));
				W8(Temp66, R8(Temp5F));
				W8(Temp64, 0x08u);
			}else{
				W8(TempCollisionOverlap, overlap);
			}
		}else{
			W8(TempCollisionOverlap, overlap);
		}

		r = (u8)(R8(Temp5F) - JOUST_READ_BYTE(PlatformYBottomForBounceCheckLUT, y));
		if(!neg8(r)){
			temp60 = r;
			d = (u8)(((u8)(R8(Temp62) + 0x02u) >> 2u) - temp60);
			if(((u8)(R8(Temp62) + 0x02u) >> 2u) >= temp60){
				d = add1_after_bcs(d);
				if(d < R8(TempCollisionOverlap)){
					W8(TempCollisionOverlap, d);
					W8(Temp66, (u8)(R8(Temp5F) + d));
					W8(Temp65, R8(Temp5E));
					W8(Temp64, 0x02u);
				}
			}else{
				continue;
			}
		}

		temp60 = (u8)((u8)(R8(Temp5E) + 0x02u) >> 2u);
		r = (u8)(JOUST_READ_BYTE(PlatformYTopForBounceCheckLUT, y) - R8(Temp5F));
		if(!neg8(r)){
			d = (u8)(r - temp60);
			if(r >= temp60){
				d = add1_after_bcs(d);
				if(d < R8(TempCollisionOverlap)){
					W8(TempCollisionOverlap, d);
					W8(Temp66, (u8)(R8(Temp5F) + d));
					W8(Temp65, R8(Temp5E));
					W8(Temp64, 0x04u);
				}
			}else{
				continue;
			}
		}

		d = (u8)((u8)(R8(Temp61) - JOUST_READ_BYTE(PlatformYTop, y)) + 0x02u);
		if(d <= R8(TempCollisionOverlap)){
			if((u8)(R8(Temp62) - 0x03u) < JOUST_READ_BYTE(PlatformXLeftEdge, y)){
				continue;
			}
			if((u8)(JOUST_READ_BYTE(PlatformXRightEdge, y) - 0x03u) < R8(Temp5E)){
				continue;
			}
			W8(Temp64, 0xFFu);
			W8(Temp65, R8(Temp5E));
			W8(Temp66, (u8)(R8(Temp5F) - d + 1u));
		}
		return R8(Temp64);
	}

	d = (u8)(R8(Temp61) - 0xAFu);
	if(neg8(d)){
		finalize_no_hit();
		return 0u;
	}
	temp60 = d;
	overlap = (u8)(R8(Temp62) - R8(BridgeBurningWidth) + 1u);
	W8(TempCollisionOverlap, overlap);
	W8(Temp64, 0x01u);
	W8(Temp65, (u8)(R8(Temp5E) - overlap));
	W8(Temp66, R8(Temp5F));

	d = (u8)(0xE0u - R8(BridgeBurningWidth) - R8(Temp5E));
	if(d < R8(TempCollisionOverlap)){
		overlap = (u8)(d + 1u);
		W8(TempCollisionOverlap, overlap);
		W8(Temp64, 0x08u);
		W8(Temp65, (u8)(R8(Temp5E) + overlap));
		W8(Temp66, R8(Temp5F));
	}

	if(temp60 >= R8(TempCollisionOverlap)){
		return R8(Temp64);
	}
	if((u8)(R8(Temp62) - 0x03u) < R8(BridgeBurningWidth)){
		finalize_no_hit();
		return 0u;
	}
	if((u8)(0xE0u - R8(BridgeBurningWidth) - 0x03u) < R8(Temp5E)){
		finalize_no_hit();
		return 0u;
	}
	W8(Temp64, 0xFFu);
	W8(Temp65, R8(Temp5E));
	W8(Temp66, (u8)(R8(Temp5F) - temp60));
	return R8(Temp64);
}
#endif

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
u8 SelectEggCollisionPointAndCheck(u8 x)
{
	return CheckPlatformCollisionWithPoint(x, GetEggPlatformCollisionPoint());
}

u8 SelectCollisionPointsAndCheckPlatform(u8 x)
{
	return CheckPlatformCollisionWithPoint(x, GetBirdPlatformCollisionPoint(R8Array(GameObjectSkidDirection, x)));
}

u8 CheckForShallowPlatformCollision(u8 x)
{
	u8 xh = R8Array(GameObjectXCoordHi, x);
	u8 yh = R8Array(GameObjectYCoordHi, x);

	if(BirdShallowBridgeCollisionApplies(xh, yh, R8Array(GameObjectXVelocity, x))){
		W8(Temp65, GetShallowBridgeCollisionX());
		W8(Temp66, GetShallowBridgeCollisionY());
		return GetShallowBridgeCollisionFlag();
	}
	return CheckPlatformCollisionWithPoint(x, GetShallowPlatformCollisionPoint(x));
}

u8 CheckPterryPlatformCollision(u8 x)
{
	u8 xh = R8Array(GameObjectXCoordHi, x);
	u8 yh = R8Array(GameObjectYCoordHi, x);

	if(PterryShallowBridgeCollisionApplies(xh, yh, R8Array(GameObjectXVelocity, x))){
		W8(Temp65, GetShallowBridgeCollisionX());
		W8(Temp66, GetShallowBridgeCollisionY());
		return GetShallowBridgeCollisionFlag();
	}
	return CheckPlatformCollisionWithPoint(x, GetPterryPlatformCollisionPoint());
}

void PerformPlatformEdgeCheck(u8 x, u8 point)
{
	u8 mask;

	W8(Temp5E, R8Array(GameObjectXCoordHi, x));
	W8(Temp5F, R8Array(GameObjectYCoordHi, x));
	W8(Temp60, 0u);
	W8(Temp61, GetPlatformEdgeCheckY(point, R8(Temp5F)));
	W8(Temp62, GetPlatformEdgeCheckX(point, R8(Temp5E)));
	mask = R8(PlatformPresentBitmask);

	for(s8 sy = 6; sy >= 0; sy--){
		u8 y = (u8)sy;
		bool present = (mask & 0x01u) != 0u;
		mask >>= 1u;
		if(!present){
			continue;
		}
		if(R8(Temp61) == JOUST_READ_BYTE(PlatformYTop, y)){
			if(!PlatformEdgeXInBounds(R8(Temp62), R8(Temp5E), JOUST_READ_BYTE(PlatformXLeftEdge, y), JOUST_READ_BYTE(PlatformXRightEdge, y))){
				continue;
			}
			W8(Temp60, 1u);
			return;
		}
		if(R8(Temp61) < JOUST_READ_BYTE(PlatformYTop, y)){
			return;
		}
	}

	if(R8(Temp61) != GetLavaBridgeEdgeCheckY()){
		return;
	}
	if(!LavaBridgeEdgeXInBounds(R8(Temp62), R8(Temp5E), R8(BridgeBurningWidth))){
		return;
	}
	W8(Temp60, 1u);
}

void CheckIfEggSlippingOffPlatform(u8 x)
{
	PerformPlatformEdgeCheck(x, GetEggPlatformCollisionPoint());
}

void CheckIfBirdNearPlatformEdge(u8 x)
{
	PerformPlatformEdgeCheck(x, GetBirdPlatformCollisionPoint(R8Array(GameObjectSkidDirection, x)));
}
#endif
