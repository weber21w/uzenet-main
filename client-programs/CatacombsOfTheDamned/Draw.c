#include "Defines.h"
#include "Draw.h"
#include "Game.h"
#include "Particle.h"
#include "FixedMath.h"
#include "Map.h"
#include "Projectile.h"
#include "Screen.h"
#include "Enemy.h"
#include "Font.h"
#include "LUT.h"
#include "Pvs.h"
#include "Generated/SpriteData.inc"
#if WITH_VECTOR_TEXTURES
#include "Textures.h"
#endif

Camera Renderer_camera;
uint8_t Renderer_wBuffer[DISPLAY_WIDTH];
#ifndef WITH_CAMERA_TILT_BOB
#define WITH_CAMERA_TILT_BOB 1
#endif

#ifndef WITH_FAST_PROJECTION_LUT
#define WITH_FAST_PROJECTION_LUT 1
#endif
#ifndef EX_COMPACT_PROJECTION_LUT
#define EX_COMPACT_PROJECTION_LUT 0
#endif

#if WITH_FAST_PROJECTION_LUT
#if EX_COMPACT_PROJECTION_LUT
#include "Generated/ProjectionScaleLUTEx.inc"
#else
#include "Generated/ProjectionScaleLUT.inc"
#endif
#endif

#if WITH_CAMERA_TILT_BOB
static int8_t Renderer_horizonBuffer[DISPLAY_WIDTH];
#define RENDERER_HORIZON_AT(x) Renderer_horizonBuffer[(uint8_t)(x)]
#else
#define RENDERER_HORIZON_AT(x) ((int8_t)HORIZON)
#endif

uint8_t Renderer_globalRenderFrame = 0;
#if WITH_RENDER_OCCLUSION_EARLY_OUT
static uint8_t Renderer_numBufferSlicesFilled = 0;
#endif
static QueuedDrawable Renderer_queuedDrawables[MAX_QUEUED_DRAWABLES];
static uint8_t Renderer_numQueuedDrawables = 0;

const uint8_t scaleDrawWriteMasks[] PROGMEM ={
	(1),
	(1 << 1),
	(1 << 2),
	(1 << 3),
	(1 << 4),
	(1 << 5),
	(1 << 6),
	(1 << 7)
};

const uint16_t scaleDrawReadMasks[] PROGMEM ={
	(1),
	(1 << 1),
	(1 << 2),
	(1 << 3),
	(1 << 4),
	(1 << 5),
	(1 << 6),
	(1 << 7),
	(1 << 8),
	(1 << 9),
	(1 << 10),
	(1 << 11),
	(1 << 12),
	(1 << 13),
	(1 << 14),
	(1 << 15)
};

#if WITH_VECTOR_TEXTURES
static void Renderer_DrawWallLine(int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t clipLeft, uint8_t clipRight, uint8_t col){
	if(x1 > x2)
		return;
	
	if(y1 < 0){
		if(y2 < 0)
			return;
		
		if(y2 != y1)
			x1 += (0 - y1) * (x2 - x1) / (y2 - y1);
		y1 = 0;
	}
	if(y2 > DISPLAY_HEIGHT - 1){
		if(y1 > DISPLAY_HEIGHT - 1)
			return;
		
		if(y2 != y1)
			x2 += (((DISPLAY_HEIGHT - 1) - y2) * (x1 - x2)) / (y1 - y2);
		y2 = DISPLAY_HEIGHT - 1;
	}
	
	if(x1 < clipLeft){
		if(x2 != x1){
			y1 += ((clipLeft - x1) * (y2 - y1)) / (x2 - x1);
		}
		x1 = clipLeft;
	}

	int16_t dx = x2 - x1;
	int16_t yerror = dx / 2;
	int16_t y = y1;
	int16_t dy;
	int8_t ystep;

	if(y1 < y2){
		dy = y2 - y1;
		ystep = 1;
	}else{
		dy = y1 - y2;
		ystep = -1;
	}

	for(int x = x1; x <= x2 && x <= clipRight; x++){
		int8_t horizon = RENDERER_HORIZON_AT(x) - HORIZON;		

		int16_t firstY = y;
		int16_t lastY = y;

		if(dx == 0){
			// A single-column segment already is one inclusive vertical run.
			lastY = y2;
		}else{
			yerror -= dy;
	
			while(yerror < 0){
				y += ystep;
				
				yerror += dx;
	
				if(yerror < 0){
					lastY = y;
				}
	
				if(x == x2 && y == y2)
					break;
			}
		}
		// Preserve the Bresenham endpoints, but write each vertical run once.
		if(firstY > lastY){
			int16_t swap = firstY; firstY = lastY; lastY = swap;
		}
		firstY += horizon; lastY += horizon;
		if(lastY < 0 || firstY >= DISPLAY_HEIGHT) continue;
		if(firstY < 0) firstY = 0;
		if(lastY >= DISPLAY_HEIGHT) lastY = DISPLAY_HEIGHT - 1;
		if(firstY == lastY){
			Screen_PutPixelYClipped((uint8_t)x, firstY, col);
		}else{
			Screen_DrawVLine((uint8_t)x, (int8_t)firstY, (int8_t)lastY, col ? 0xff : 0);
		}
	}
}
#endif

#if WITH_IMAGE_TEXTURES
static void Renderer_DrawWallSegment(const uint16_t* texture, int16_t x1, int16_t w1, int16_t x2, int16_t w2, uint8_t u1clip, uint8_t u2clip, bool edgeLeft, bool edgeRight, bool shadeEdge)
#elif WITH_VECTOR_TEXTURES
static void Renderer_DrawWallSegment(const uint8_t* texture, int16_t x1, int16_t w1, int16_t x2, int16_t w2, uint8_t u1clip, uint8_t u2clip, bool edgeLeft, bool edgeRight, bool shadeEdge)
#else
static void Renderer_DrawWallSegment(int16_t x1, int16_t w1, int16_t x2, int16_t w2, bool edgeLeft, bool edgeRight, bool shadeEdge)
#endif
{
	if(x1 < 0){
#if WITH_TEXTURES
		u1clip += ((int32_t)(0 - x1) * (int32_t)(u2clip - u1clip)) / (x2 - x1);
#endif
		w1 += ((int32_t)(0 - x1) * (int32_t)(w2 - w1)) / (x2 - x1);
		x1 = 0;
		edgeLeft = false;
	}

	int16_t dx = x2 - x1;
	int16_t werror = dx / 2;
	int16_t w = w1;
	int16_t dw;
	int8_t wstep;
#if WITH_IMAGE_TEXTURES
	uint8_t du = u2clip - u1clip;
	int16_t uerror = werror;
	uint8_t u = u1clip;
#endif

	if(w1 < w2){
		dw = w2 - w1;
		wstep = 1;
	}else{
		dw = w1 - w2;
		wstep = -1;
	}

	const uint8_t edgeColour = COLOUR_BLACK;
	
	uint8_t segmentClipLeft = (uint8_t)x1;
	uint8_t segmentClipRight = x2 < DISPLAY_WIDTH ? (uint8_t)x2 : (DISPLAY_WIDTH - 1);

	for(uint8_t x = (uint8_t)x1; x <= segmentClipRight; x++){
		bool drawSlice = Renderer_wBuffer[x] < w;
		int8_t horizon = 0;

		if(drawSlice){
			bool shadeSlice = shadeEdge && (x & 1) == 0;
			uint8_t sliceMask = 0xff;
			horizon = RENDERER_HORIZON_AT((uint8_t)x);

			if((edgeLeft && x == x1) || (edgeRight && x == x2)){
				sliceMask = 0x00;
			}else if(shadeSlice){
				sliceMask = 0x55;
			}

#if WITH_IMAGE_TEXTURES
			uint8_t y1 = w > horizon ? 0 : horizon - w;
			uint8_t y2 = horizon + w > DISPLAY_HEIGHT ? DISPLAY_HEIGHT : horizon + w;

			DrawVLine(x, y1, y2, sliceMask);
			uint16_t textureData = pgm_read_word(&texture[u % 16]);
			const uint16_t wallSize = w * 2;
			uint16_t wallPos = y1 - (horizon - w);
				
			for(uint8_t y = y1; y < y2; y++){
				uint8_t v = (16 * wallPos) / wallSize;
				uint16_t mask = pgm_read_word(&scaleDrawReadMasks[v]);

				if((textureData & mask) == 0){
					Screen_PutPixel(x, y, 0);
				}

				wallPos++;
			}
#else
			int8_t extent = w > 64 ? 64 : w;
			Screen_DrawVLine(x, horizon - extent, horizon + extent, sliceMask);
			Screen_PutPixelYClipped((uint8_t)x, (int16_t)horizon + extent, edgeColour);
			Screen_PutPixelYClipped((uint8_t)x, (int16_t)horizon - extent, edgeColour);
#endif
			
#if WITH_RENDER_OCCLUSION_EARLY_OUT
			if(Renderer_wBuffer[x] == 0){
				Renderer_numBufferSlicesFilled++;
			}
#endif
			
			if(w > 255)
				Renderer_wBuffer[x] = 255;
			else
				Renderer_wBuffer[x] = (uint8_t)w;
		}else{
			if(x == segmentClipLeft){
				segmentClipLeft++;
			}else if(x < segmentClipRight){
				segmentClipRight = x;
				break;
			}
		}

		werror -= dw;

		while(werror < 0){
			w += wstep;
			werror += dx;

			if(drawSlice && werror < 0 && w <= DISPLAY_HEIGHT / 2){
				Screen_PutPixelYClipped((uint8_t)x, (int16_t)horizon + w - 1, edgeColour);
				Screen_PutPixelYClipped((uint8_t)x, (int16_t)horizon - w, edgeColour);
			}
		}
		
		#if WITH_IMAGE_TEXTURES
		uerror -= du;
		
		while(uerror < 0){
			u++;
			uerror += dx;
		}
		#endif
	}

	if(segmentClipLeft == segmentClipRight)
		return;

#if WITH_VECTOR_TEXTURES
	if(w1 < MIN_TEXTURE_DISTANCE || w2 < MIN_TEXTURE_DISTANCE || !texture)
		return;
	if(u1clip == u2clip)
		return;

	const uint8_t* texPtr = texture;
	uint8_t numLines = pgm_read_byte(texPtr++);
	while(numLines){
		numLines--;
		
		uint8_t u1 = pgm_read_byte(texPtr++);
		uint8_t v1 = pgm_read_byte(texPtr++);
		uint8_t u2 = pgm_read_byte(texPtr++);
		uint8_t v2 = pgm_read_byte(texPtr++);
		//	continue;
		
		if(u2 < u1clip || u1 > u2clip)
			continue;

		if(u1 < u1clip){
			if(u2 != u1)
				v1 += (u1clip - u1) * (v2 - v1) / (u2 - u1);
			u1 = u1clip;
		}
		if(u2 > u2clip){
			if(u2 != u1)
				v2 += (u2clip - u2) * (v1 - v2) / (u1 - u2);
			u2 = u2clip;
		}
		
		// An unclipped texture already uses the normalized 0..128 coordinates.
		if(u1clip != 0 || u2clip != 128){
			u1 = (128 * (u1 - u1clip)) / (u2clip - u1clip);
			u2 = (128 * (u2 - u1clip)) / (u2clip - u1clip);
		}

		int16_t outU1 = (((int32_t)u1 * dx) >> 7) + x1;
		int16_t outU2 = (((int32_t)u2 * dx) >> 7) + x1;

		int16_t interpw1 = ((u1 * (w2 - w1)) >> 7) + w1;
		int16_t interpw2 = ((u2 * (w2 - w1)) >> 7) + w1;

		int16_t outV1 = (interpw1 * v1) >> 6;
		int16_t outV2 = (interpw2 * v2) >> 6;

		//uint8_t horizon = RENDERER_HORIZON_AT(x)
		Renderer_DrawWallLine(outU1, HORIZON - interpw1 + outV1, outU2, HORIZON - interpw2 + outV2, segmentClipLeft, segmentClipRight, edgeColour);
	}
#endif
}

static inline int16_t Renderer_MulShift8(int16_t a, int16_t b){
	#if defined(__AVR__)
    // Only product bits 8..23 survive. Signed cross-products preserve the
    // arithmetic shift's rounding without producing/sign-extending 32 bits.
    int16_t result;
    __asm__ __volatile__(
        "mul %A1,%A2\n\t"
        "mov %A0,r1\n\t"
        "clr %B0\n\t"
        "mulsu %B1,%A2\n\t"
        "add %A0,r0\n\t"
        "adc %B0,r1\n\t"
        "mulsu %B2,%A1\n\t"
        "add %A0,r0\n\t"
        "adc %B0,r1\n\t"
        "muls %B1,%B2\n\t"
        "add %B0,r0\n\t"
        "clr r1\n\t"
        : "=&r" (result) : "a" (a), "a" (b) : "r0", "r1", "cc");
    return result;
#else
    return (int16_t)(((int32_t)a * (int32_t)b) >> 8);
#endif
}

static void Renderer_TransformToViewSpace(int16_t x, int16_t y, int16_t *outX, int16_t *outY){
	int16_t relX;
	int16_t relY;

	relX = x - Renderer_camera.x;
	relY = y - Renderer_camera.y;
	*outY = Renderer_MulShift8(Renderer_camera.rotCos, relX) - Renderer_MulShift8(Renderer_camera.rotSin, relY);
	*outX = Renderer_MulShift8(Renderer_camera.rotSin, relX) + Renderer_MulShift8(Renderer_camera.rotCos, relY);
}

static uint16_t Renderer_GetProjectionScale(int16_t viewZ){
	uint16_t z;

	if(viewZ < CLIP_PLANE)
		z = CLIP_PLANE;
	else
		z = (uint16_t)viewZ;

#if WITH_FAST_PROJECTION_LUT
	if(z < PROJECTION_SCALE_LUT_WIDE_SIZE)
		return pgm_read_word(&projectionScaleLUTWide[z]);
	if(z < PROJECTION_SCALE_LUT_SIZE)
		return pgm_read_byte(&projectionScaleLUTByte[z - PROJECTION_SCALE_LUT_WIDE_SIZE]);
	// Beyond the table, the rounded reciprocal is at most eight. Its exact
	// transition to k is z <= floor(2 * NEAR_PLANE * 256 / (2*k - 1)).
	// All thresholds and comparisons are unsigned, including the final 33280.
	static const uint16_t farLimits[8] PROGMEM = {
		NEAR_PLANE * 512UL / 15, NEAR_PLANE * 512UL / 13,
		NEAR_PLANE * 512UL / 11, NEAR_PLANE * 512UL / 9,
		NEAR_PLANE * 512UL / 7, NEAR_PLANE * 512UL / 5,
		NEAR_PLANE * 512UL / 3, NEAR_PLANE * 512UL
	};
	for(uint8_t i = 0; i < 8; ++i){
		if(z <= pgm_read_word(farLimits + i)) return 8 - i;
	}
	return 0;
#else
	// Even at INT16_MAX, the rounded numerator fits in an unsigned word.
	return ((uint16_t)(NEAR_PLANE * 256U) + (z >> 1)) / z;
#endif
}

static void Renderer_ProjectToScreen(int16_t viewX, int16_t viewZ, int16_t *outX, int16_t *outW){
	uint16_t scale;

	scale = Renderer_GetProjectionScale(viewZ);
	*outX = (int16_t)((DISPLAY_WIDTH / 2) + (int16_t)(((int32_t)viewX * scale) >> 8));
	*outW = (int16_t)((scale + 1) >> 1);
}

static void Renderer_TransformToScreenSpace(int16_t viewX, int16_t viewZ, int16_t *outX, int16_t *outW){
	Renderer_ProjectToScreen(viewX, viewZ, outX, outW);
}

#if WITH_IMAGE_TEXTURES
static void Renderer_DrawWallView(const uint16_t* texture, int16_t viewX1, int16_t viewZ1, int16_t viewX2, int16_t viewZ2, bool edgeLeft, bool edgeRight, bool shadeEdge)
#elif WITH_VECTOR_TEXTURES
static void Renderer_DrawWallView(const uint8_t* texture, int16_t viewX1, int16_t viewZ1, int16_t viewX2, int16_t viewZ2, bool edgeLeft, bool edgeRight, bool shadeEdge)
#else
static void Renderer_DrawWallView(int16_t viewX1, int16_t viewZ1, int16_t viewX2, int16_t viewZ2, bool edgeLeft, bool edgeRight, bool shadeEdge)
#endif
{
#if WITH_VECTOR_TEXTURES
	uint8_t u1 = 0, u2 = 128;
#elif WITH_IMAGE_TEXTURES
	uint8_t u1 = 0, u2 = 16;
#endif

	// Frustum cull
	if(viewX2 < 0 && -2 * viewZ2 > viewX2)
		return;
	if(viewX1 > 0 && 2 * viewZ1 < viewX1)
		return;

	// clip to the front pane
	if((viewZ1 < CLIP_PLANE) && (viewZ2 < CLIP_PLANE))
		return;

	if(viewZ1 < CLIP_PLANE){
#if WITH_TEXTURES
		u1 += (CLIP_PLANE - viewZ1) * (u2 - u1) / (viewZ2 - viewZ1);
#endif
		viewX1 += (CLIP_PLANE - viewZ1) * (viewX2 - viewX1) / (viewZ2 - viewZ1);
		viewZ1 = CLIP_PLANE;
		edgeLeft = false;
	}else if(viewZ2 < CLIP_PLANE){
#if WITH_TEXTURES
		u2 += (CLIP_PLANE - viewZ2) * (u1 - u2) / (viewZ1 - viewZ2);
#endif
		viewX2 += (CLIP_PLANE - viewZ2) * (viewX1 - viewX2) / (viewZ1 - viewZ2);
		viewZ2 = CLIP_PLANE;
		edgeRight = false;
	}

	int16_t sx1, sx2;
	int16_t w1, w2;

	Renderer_ProjectToScreen(viewX1, viewZ1, &sx1, &w1);
	Renderer_ProjectToScreen(viewX2, viewZ2, &sx2, &w2);
	sx2--;

	if(sx1 >= sx2 || sx2 <= 0 || sx1 >= DISPLAY_WIDTH)
		return;
#if WITH_TEXTURES
	Renderer_DrawWallSegment(texture, sx1, w1, sx2, w2, u1, u2, edgeLeft, edgeRight, shadeEdge);
#else
	Renderer_DrawWallSegment(sx1, w1, sx2, w2, edgeLeft, edgeRight, shadeEdge);
#endif
}

static void Renderer_DrawCell(uint8_t x, uint8_t y, int16_t viewX, int16_t viewZ){
	CellType cellType = Map_GetCell(x, y);

	switch(cellType){
	case CELL_TORCH:
	{
		const uint16_t* torchSpriteData = Game_globalTickFrame & 4 ? torchSpriteData1 : torchSpriteData2;
		const uint8_t torchScale = 75;

		uint8_t solidMask = Map_GetSolidNeighborMask(x, y);
		if(solidMask & MAP_SOLID_LEFT){
			Renderer_DrawObject(torchSpriteData, WORLD_FROM_CELL(x) + CELL_SIZE / 7, WORLD_CELL_CENTER(y), torchScale, ANCHOR_CENTER, false);
		}else if(solidMask & MAP_SOLID_RIGHT){
			Renderer_DrawObject(torchSpriteData, WORLD_FROM_CELL(x) + 6 * CELL_SIZE / 7, WORLD_CELL_CENTER(y), torchScale, ANCHOR_CENTER, false);
		}else if(solidMask & MAP_SOLID_UP){
			Renderer_DrawObject(torchSpriteData, WORLD_CELL_CENTER(x), WORLD_FROM_CELL(y) + CELL_SIZE / 7, torchScale, ANCHOR_CENTER, false);
		}else if(solidMask & MAP_SOLID_DOWN){
			Renderer_DrawObject(torchSpriteData, WORLD_CELL_CENTER(x), WORLD_FROM_CELL(y) + 6 * CELL_SIZE / 7, torchScale, ANCHOR_CENTER, false);
		}
	}
	return;
	case CELL_ENTRANCE:
		Renderer_DrawObject(entranceSpriteData, WORLD_CELL_CENTER(x), WORLD_CELL_CENTER(y), 96, ANCHOR_CEILING, false);
		return;
	case CELL_EXIT:
		Renderer_DrawObject(exitSpriteData, WORLD_CELL_CENTER(x), WORLD_CELL_CENTER(y), 96, ANCHOR_FLOOR, false);
		return;
	case CELL_URN:
		Renderer_DrawObject(urnSpriteData, WORLD_CELL_CENTER(x), WORLD_CELL_CENTER(y), 80, ANCHOR_FLOOR, false);
		return;
	case CELL_POTION:
		Renderer_DrawObject(potionSpriteData, WORLD_CELL_CENTER(x), WORLD_CELL_CENTER(y), 64, ANCHOR_FLOOR, false);
		return;
	case CELL_SCROLL:
		Renderer_DrawObject(scrollSpriteData, WORLD_CELL_CENTER(x), WORLD_CELL_CENTER(y), 64, ANCHOR_FLOOR, false);
		return;
	case CELL_COINS:
		Renderer_DrawObject(coinsSpriteData, WORLD_CELL_CENTER(x), WORLD_CELL_CENTER(y), 64, ANCHOR_FLOOR, false);
		return;
	case CELL_CROWN:
		Renderer_DrawObject(crownSpriteData, WORLD_CELL_CENTER(x), WORLD_CELL_CENTER(y), 64, ANCHOR_FLOOR, false);
		return;
	case CELL_SIGN:
		Renderer_DrawObject(signSpriteData, WORLD_CELL_CENTER(x), WORLD_CELL_CENTER(y), 80, ANCHOR_FLOOR, false);
		return;
	case CELL_CHEST:
		Renderer_DrawObject(chestSpriteData, WORLD_CELL_CENTER(x), WORLD_CELL_CENTER(y), 75, ANCHOR_FLOOR, false);
		return;
	case CELL_CHEST_OPENED:
		Renderer_DrawObject(chestOpenSpriteData, WORLD_CELL_CENTER(x), WORLD_CELL_CENTER(y), 75, ANCHOR_FLOOR, false);
		return;
	default:
		break;
	}

#if WITH_RENDER_OCCLUSION_EARLY_OUT
	if(Renderer_numBufferSlicesFilled >= DISPLAY_WIDTH){
		return;
	}
#endif

	if(cellType < CELL_FIRST_SOLID){
		return;
	}
	
	int16_t x1 = WORLD_FROM_CELL(x);
	int16_t y1 = WORLD_FROM_CELL(y);
	int16_t x2 = x1 + CELL_SIZE;
	int16_t y2 = y1 + CELL_SIZE;

	uint8_t solidMask = Map_GetSolidNeighborMask(x, y);
	bool blockedLeft = (solidMask & MAP_SOLID_LEFT) != 0;
	bool blockedRight = (solidMask & MAP_SOLID_RIGHT) != 0;
	bool blockedUp = (solidMask & MAP_SOLID_UP) != 0;
	bool blockedDown = (solidMask & MAP_SOLID_DOWN) != 0;

#if WITH_IMAGE_TEXTURES
	const uint16_t* texture = wallTextureData + (16 * (cellType - 1));
#elif WITH_VECTOR_TEXTURES
	const uint8_t* texture = vectorTexture0; // (const uint8_t*) pgm_read_ptr(&textures[(uint8_t)cellType - (uint8_t)CELL_FIRST_SOLID]);
#endif

	const bool drawLeft = !blockedLeft && Renderer_camera.x < x1;
	const bool drawDown = !blockedDown && Renderer_camera.y > y2;
	const bool drawRight = !blockedRight && Renderer_camera.x > x2;
	const bool drawUp = !blockedUp && Renderer_camera.y < y1;

	if(drawLeft || drawDown || drawRight || drawUp){
		// viewX/viewZ are the cell's top-left corner. Renderer_DrawCells advances
		// them across the grid with exact one-cell rotation-basis additions, so
		// solid cells no longer perform four fixed-point multiplications here.

		if(drawLeft){
#if WITH_TEXTURES
			Renderer_DrawWallView(texture,
				viewX, viewZ,
				viewX + Renderer_camera.rotCos,
				viewZ - Renderer_camera.rotSin,
				!blockedUp && Renderer_camera.y > y1,
				!blockedDown && Renderer_camera.y < y2, true);
#else
			Renderer_DrawWallView(
				viewX, viewZ,
				viewX + Renderer_camera.rotCos,
				viewZ - Renderer_camera.rotSin,
				!blockedUp && Renderer_camera.y > y1,
				!blockedDown && Renderer_camera.y < y2, true);
#endif
		}

		if(drawDown){
#if WITH_TEXTURES
			Renderer_DrawWallView(texture,
				viewX + Renderer_camera.rotCos,
				viewZ - Renderer_camera.rotSin,
				viewX + Renderer_camera.rotCos + Renderer_camera.rotSin,
				viewZ - Renderer_camera.rotSin + Renderer_camera.rotCos,
				!blockedLeft && Renderer_camera.x > x1,
				!blockedRight && Renderer_camera.x < x2, false);
#else
			Renderer_DrawWallView(
				viewX + Renderer_camera.rotCos,
				viewZ - Renderer_camera.rotSin,
				viewX + Renderer_camera.rotCos + Renderer_camera.rotSin,
				viewZ - Renderer_camera.rotSin + Renderer_camera.rotCos,
				!blockedLeft && Renderer_camera.x > x1,
				!blockedRight && Renderer_camera.x < x2, false);
#endif
		}

		if(drawRight){
#if WITH_TEXTURES
			Renderer_DrawWallView(texture,
				viewX + Renderer_camera.rotCos + Renderer_camera.rotSin,
				viewZ - Renderer_camera.rotSin + Renderer_camera.rotCos,
				viewX + Renderer_camera.rotSin,
				viewZ + Renderer_camera.rotCos,
				!blockedDown && Renderer_camera.y < y2,
				!blockedUp && Renderer_camera.y > y1, true);
#else
			Renderer_DrawWallView(
				viewX + Renderer_camera.rotCos + Renderer_camera.rotSin,
				viewZ - Renderer_camera.rotSin + Renderer_camera.rotCos,
				viewX + Renderer_camera.rotSin,
				viewZ + Renderer_camera.rotCos,
				!blockedDown && Renderer_camera.y < y2,
				!blockedUp && Renderer_camera.y > y1, true);
#endif
		}

		if(drawUp){
#if WITH_TEXTURES
			Renderer_DrawWallView(texture,
				viewX + Renderer_camera.rotSin,
				viewZ + Renderer_camera.rotCos,
				viewX, viewZ,
				!blockedRight && Renderer_camera.x < x2,
				!blockedLeft && Renderer_camera.x > x1, false);
#else
			Renderer_DrawWallView(
				viewX + Renderer_camera.rotSin,
				viewZ + Renderer_camera.rotCos,
				viewX, viewZ,
				!blockedRight && Renderer_camera.x < x2,
				!blockedLeft && Renderer_camera.x > x1, false);
#endif
		}
	}

}

static void Renderer_DrawCells(){
	const int8_t MAP_BUFFER_WIDTH = RENDER_CELL_WINDOW_W;
	const int8_t MAP_BUFFER_HEIGHT = RENDER_CELL_WINDOW_H;
	int16_t cosAngle = Renderer_camera.rotCos;
	int16_t sinAngle = -Renderer_camera.rotSin;
	int8_t bufferX = (int8_t)((Renderer_camera.x + cosAngle * 7) >> 8) - MAP_BUFFER_WIDTH / 2;
	int8_t bufferY = (int8_t)((Renderer_camera.y + sinAngle * 7) >> 8) - MAP_BUFFER_HEIGHT / 2;
	int8_t xd, yd;
	int8_t x1, y1, x2, y2;
	int16_t xStepA, xStepB, yStepA, yStepB;
	int16_t startA, startB;
	int16_t startViewX, startViewZ;
	int16_t xViewStepX, xViewStepZ;
	int16_t yViewStepX, yViewStepZ;

	if(bufferX < 0)
		bufferX = 0;
	if(bufferY < 0)
		bufferY = 0;
	if(bufferX > MAP_WIDTH - MAP_BUFFER_WIDTH)
		bufferX = MAP_WIDTH - MAP_BUFFER_WIDTH;
	if(bufferY > MAP_HEIGHT - MAP_BUFFER_HEIGHT)
		bufferY = MAP_HEIGHT - MAP_BUFFER_HEIGHT;

	if(Renderer_camera.rotCos > 0){
		x1 = bufferX;
		x2 = x1 + MAP_BUFFER_WIDTH;
		xd = 1;
	}else{
		x2 = bufferX - 1;
		x1 = x2 + MAP_BUFFER_WIDTH;
		xd = -1;
	}
	if(Renderer_camera.rotSin < 0){
		y1 = bufferY;
		y2 = y1 + MAP_BUFFER_HEIGHT;
		yd = 1;
	}else{
		y2 = bufferY - 1;
		y1 = y2 + MAP_BUFFER_HEIGHT;
		yd = -1;
	}

	// Frustum planes are affine over the map grid. Compute them once at the
	// first cell, then advance with additions instead of evaluating four signed products
	// for every one of the 225 candidate cells.
	xStepA = xd > 0 ? Renderer_camera.clipCos : -Renderer_camera.clipCos;
	xStepB = xd > 0 ? Renderer_camera.clipSin : -Renderer_camera.clipSin;
	yStepA = yd > 0 ? -Renderer_camera.clipSin : Renderer_camera.clipSin;
	yStepB = yd > 0 ? Renderer_camera.clipCos : -Renderer_camera.clipCos;
	startA = Renderer_camera.clipCos * (x1 - Renderer_camera.cellX) -
		Renderer_camera.clipSin * (y1 - Renderer_camera.cellY);
	startB = Renderer_camera.clipSin * (x1 - Renderer_camera.cellX) +
		Renderer_camera.clipCos * (y1 - Renderer_camera.cellY);

	// The top-left view coordinate is also affine over the cell grid. One
	// initial transform plus basis-vector additions exactly matches an
	// independent fixed-point transform because CELL_SIZE is 256.
	Renderer_TransformToViewSpace(WORLD_FROM_CELL(x1), WORLD_FROM_CELL(y1),
		&startViewX, &startViewZ);
	xViewStepX = xd > 0 ? Renderer_camera.rotSin : -Renderer_camera.rotSin;
	xViewStepZ = xd > 0 ? Renderer_camera.rotCos : -Renderer_camera.rotCos;
	yViewStepX = yd > 0 ? Renderer_camera.rotCos : -Renderer_camera.rotCos;
	yViewStepZ = yd > 0 ? -Renderer_camera.rotSin : Renderer_camera.rotSin;

	if(ABS(Renderer_camera.rotCos) < ABS(Renderer_camera.rotSin)){
		int16_t rowA = startA;
		int16_t rowB = startB;
		int16_t rowViewX = startViewX;
		int16_t rowViewZ = startViewZ;
		for(int8_t y = y1; y != y2; y += yd){
			int16_t clipA = rowA;
			int16_t clipB = rowB;
			int16_t viewX = rowViewX;
			int16_t viewZ = rowViewZ;
			for(int8_t x = x1; x != x2; x += xd){
				if(clipA < -512 || clipB < -512 || !Pvs_TestCell((uint8_t)x, (uint8_t)y)){
				}else{
					Renderer_DrawCell((uint8_t)x, (uint8_t)y, viewX, viewZ);
				}
#if WITH_RENDER_OCCLUSION_EARLY_OUT
				if(Renderer_numBufferSlicesFilled >= DISPLAY_WIDTH)
					return;
#endif
				clipA += xStepA;
				clipB += xStepB;
				viewX += xViewStepX;
				viewZ += xViewStepZ;
			}
			rowA += yStepA;
			rowB += yStepB;
			rowViewX += yViewStepX;
			rowViewZ += yViewStepZ;
		}
	}else{
		int16_t columnA = startA;
		int16_t columnB = startB;
		int16_t columnViewX = startViewX;
		int16_t columnViewZ = startViewZ;
		for(int8_t x = x1; x != x2; x += xd){
			int16_t clipA = columnA;
			int16_t clipB = columnB;
			int16_t viewX = columnViewX;
			int16_t viewZ = columnViewZ;
			for(int8_t y = y1; y != y2; y += yd){
				if(clipA < -512 || clipB < -512 || !Pvs_TestCell((uint8_t)x, (uint8_t)y)){
				}else{
					Renderer_DrawCell((uint8_t)x, (uint8_t)y, viewX, viewZ);
				}
#if WITH_RENDER_OCCLUSION_EARLY_OUT
				if(Renderer_numBufferSlicesFilled >= DISPLAY_WIDTH)
					return;
#endif
				clipA += yStepA;
				clipB += yStepB;
				viewX += yViewStepX;
				viewZ += yViewStepZ;
			}
			columnA += xStepA;
			columnB += xStepB;
			columnViewX += xViewStepX;
			columnViewZ += xViewStepZ;
		}
	}
}

#include "SpriteOutline.inc"

static void DrawScaledNoOutline(const uint16_t* data, int8_t x, int8_t y, uint8_t halfSize, uint8_t inverseCameraDistance, uint8_t shiftAmount, bool invert){
	uint8_t size = 2 * halfSize;
	const uint8_t* lut = scaleLUT + (((halfSize - 1) >> shiftAmount) * ((halfSize - 1) >> shiftAmount));
	uint8_t i0 = x < 0 ? (uint8_t)-x : 0;
	uint8_t i1 = x + size > DISPLAY_WIDTH ? (uint8_t)(DISPLAY_WIDTH - x) : size;
	uint8_t j0 = y < 0 ? (uint8_t)-y : 0;
	uint8_t j1 = y + size > DISPLAY_HEIGHT ? (uint8_t)(DISPLAY_HEIGHT - y) : size;
	int8_t outX = x >= 0 ? x : 0;
	uint16_t invertMask = invert ? 0xffff : 0;

	for(uint8_t i = i0; i < i1; i++){
		const bool isVisible = Renderer_wBuffer[(uint8_t)outX] < inverseCameraDistance;

		if(isVisible){
			const uint8_t u = pgm_read_byte(&lut[i >> shiftAmount]);
			int8_t outY = y >= 0 ? y : 0;
			uint8_t bufferPos = (uint8_t)(outY & 7);
			uint8_t* screenBuffer = Screen_GetBuffer() + (uint8_t)outX + ((outY & 0x38) << 4);
			uint8_t localBuffer = *screenBuffer;
			uint8_t writeMask = pgm_read_byte(&scaleDrawWriteMasks[bufferPos]);
			uint16_t transparencyColumn = pgm_read_word(&data[u * 2]);
			uint16_t colourColumn = pgm_read_word(&data[u * 2 + 1]) ^ invertMask;

			if(transparencyColumn == 0){
				outX++;
				continue;
			}

			for(uint8_t j = j0; j < j1; j++){
				uint8_t v = pgm_read_byte(&lut[j >> shiftAmount]);
				uint16_t mask = pgm_read_word(&scaleDrawReadMasks[v]);

				if((transparencyColumn & mask) != 0){
					if((colourColumn & mask) != 0)
						localBuffer |= writeMask;
					else
						localBuffer &= (uint8_t)~writeMask;
				}

				outY++;
				bufferPos++;
				writeMask <<= 1;

				if(bufferPos == 8){
					bufferPos = 0;
					writeMask = 1;
					*screenBuffer = localBuffer;
					if(outY < DISPLAY_HEIGHT)
						screenBuffer += 128;
					localBuffer = *screenBuffer;
				}
			}

			*screenBuffer = localBuffer;
		}

		outX++;
	}
}

void Renderer_DrawScaled(const uint16_t* data, int8_t x, int8_t y, uint8_t halfSize, uint8_t inverseCameraDistance, bool invert){
	if(halfSize > MAX_SPRITE_SIZE * 2){
		return;
	}else if(halfSize > MAX_SPRITE_SIZE){
#if WITH_SPRITE_OUTLINES
		if(halfSize >= SPRITE_OUTLINE_MIN_HALFSIZE)
			DrawScaledOutline(data, x, y, halfSize, inverseCameraDistance, 2, invert);
		else
#endif
			DrawScaledNoOutline(data, x, y, halfSize, inverseCameraDistance, 2, invert);
	}else if(halfSize * 2 > MAX_SPRITE_SIZE){
#if WITH_SPRITE_OUTLINES
		if(halfSize >= SPRITE_OUTLINE_MIN_HALFSIZE)
			DrawScaledOutline(data, x, y, halfSize, inverseCameraDistance, 1, invert);
		else
#endif
			DrawScaledNoOutline(data, x, y, halfSize, inverseCameraDistance, 1, invert);
	}else if(halfSize > 2){
#if WITH_SPRITE_OUTLINES
		if(halfSize >= SPRITE_OUTLINE_MIN_HALFSIZE)
			DrawScaledOutline(data, x, y, halfSize, inverseCameraDistance, 0, invert);
		else
#endif
			DrawScaledNoOutline(data, x, y, halfSize, inverseCameraDistance, 0, invert);
	}else if(halfSize == 2){
		if(x >= 0 && Renderer_wBuffer[(uint8_t)x] < inverseCameraDistance)
		{
			Screen_PutPixelYClipped((uint8_t)x, y, COLOUR_BLACK);
			Screen_PutPixelYClipped((uint8_t)x, (int16_t)y + 1, COLOUR_BLACK);
		}
		if(x + 1 >= 0 && x + 1 < DISPLAY_WIDTH && Renderer_wBuffer[(uint8_t)(x + 1)] < inverseCameraDistance)
		{
			Screen_PutPixelYClipped((uint8_t)(x + 1), y, COLOUR_BLACK);
			Screen_PutPixelYClipped((uint8_t)(x + 1), (int16_t)y + 1, COLOUR_BLACK);
		}
	}else{
		if(x >= 0 && Renderer_wBuffer[(uint8_t)x] < inverseCameraDistance)
			Screen_PutPixelYClipped((uint8_t)x, y, COLOUR_BLACK);
	}
}

QueuedDrawable *Renderer_CreateQueuedDrawable(uint8_t inverseCameraDistance){
	uint8_t insertionPoint = MAX_QUEUED_DRAWABLES;
	
	for(uint8_t n = 0; n < Renderer_numQueuedDrawables; n++){
		if(inverseCameraDistance < Renderer_queuedDrawables[n].inverseCameraDistance){
			if(Renderer_numQueuedDrawables < MAX_QUEUED_DRAWABLES){
				insertionPoint = n;
				Renderer_numQueuedDrawables++;
				
				for(uint8_t i = Renderer_numQueuedDrawables - 1; i > n; i--){
					Renderer_queuedDrawables[i] = Renderer_queuedDrawables[i - 1];
				}
			}else{
				if(n == 0){
					// List is full and this is smaller than the first element so just cull
					return NULL;
				}
				
				// Drop the smallest element to make a space
				for(uint8_t i = 0; i < n - 1; i++){
					Renderer_queuedDrawables[i] = Renderer_queuedDrawables[i + 1];
				}
				
				insertionPoint = n - 1;
			}
			
			break;
		}
	}
	
	if(insertionPoint == MAX_QUEUED_DRAWABLES){
		if(Renderer_numQueuedDrawables < MAX_QUEUED_DRAWABLES){
			insertionPoint = Renderer_numQueuedDrawables;
			Renderer_numQueuedDrawables++;
		}else if(inverseCameraDistance > Renderer_queuedDrawables[Renderer_numQueuedDrawables - 1].inverseCameraDistance){
			// Drop the smallest element to make a space
			for(uint8_t i = 0; i < Renderer_numQueuedDrawables - 1; i++){
				Renderer_queuedDrawables[i] = Renderer_queuedDrawables[i + 1];
			}
			insertionPoint = Renderer_numQueuedDrawables - 1;
		}else{
			return NULL;
		}
	}
	
	return &Renderer_queuedDrawables[insertionPoint];
}

static void Renderer_QueueSprite(const uint16_t* data, int16_t x, int16_t y, uint8_t halfSize, uint8_t inverseCameraDistance, bool invert){
	uint8_t size;
	QueuedDrawable* drawable;

	if(halfSize == 0)
		return;

	size = (uint8_t)(halfSize << 1);
	if(x <= -(int16_t)size)
		return;
	if(x >= DISPLAY_WIDTH)
		return;
	if(y <= -(int16_t)size)
		return;
	if(y >= DISPLAY_HEIGHT)
		return;

	drawable = Renderer_CreateQueuedDrawable(inverseCameraDistance);
	
	if(drawable != NULL){
		drawable->flags = QUEUED_DRAWABLE_MAKE_FLAGS(DRAWABLE_SPRITE, invert);
		drawable->spriteData = data;
		drawable->x = (int8_t)x;
		drawable->y = (int8_t)y;
		drawable->halfSize = halfSize;
		drawable->inverseCameraDistance = inverseCameraDistance;
	}
}

static void Renderer_RenderQueuedDrawables(){
	for(uint8_t n = 0; n < Renderer_numQueuedDrawables; n++){
		QueuedDrawable *drawable = &Renderer_queuedDrawables[n];
		
		if(QUEUED_DRAWABLE_GET_TYPE(drawable) == DRAWABLE_SPRITE){
			Renderer_DrawScaled(drawable->spriteData, drawable->x, drawable->y, drawable->halfSize, drawable->inverseCameraDistance, QUEUED_DRAWABLE_GET_INVERT(drawable));
		}else{
			ParticleSystem_Draw(drawable->particleSystem, drawable->x, drawable->inverseCameraDistance);
		}
	}
}

int8_t Renderer_GetHorizon(int16_t x){
	if(x < 0)
		x = 0;
	if(x >= DISPLAY_WIDTH)
		x = DISPLAY_WIDTH - 1;
	return RENDERER_HORIZON_AT(x);
}

bool Renderer_TransformAndCull(int16_t worldX, int16_t worldY, int16_t *outScreenX, int16_t *outScreenW){
	int16_t relX, relZ;

	if(!Pvs_TestCell(CELL_FROM_WORLD(worldX), CELL_FROM_WORLD(worldY)))
		return false;

	Renderer_TransformToViewSpace(worldX, worldY, &relX, &relZ);

	// Frustum cull
	if(relZ < CLIP_PLANE)
		return false;

	if(relX < 0 && -2 * relZ > relX)
		return false;
	if(relX > 0 && 2 * relZ < relX)
		return false;

	Renderer_TransformToScreenSpace(relX, relZ, outScreenX, outScreenW);
	
	return true;
}

void Renderer_DrawObject(const uint16_t* spriteData, int16_t x, int16_t y, uint8_t scale, AnchorType anchor, bool invert){
	int16_t screenX, screenW;

	if(Renderer_TransformAndCull(x, y, &screenX, &screenW)){
		// Bias sorting toward objects closer to the camera.
		uint8_t inverseCameraDistance = (uint8_t)(screenW + 1);
		int16_t spriteSize = (screenW * scale) / 128;
		int8_t outY = Renderer_GetHorizon(screenX);

		switch(anchor){
		case ANCHOR_FLOOR:
			outY += screenW - 2 * spriteSize;
			break;
		case ANCHOR_CENTER:
			outY -= spriteSize;
			break;
		case ANCHOR_BELOW_CENTER:
			break;
		case ANCHOR_CEILING:
			outY -= screenW;
			break;
		}
		
		Renderer_QueueSprite(spriteData, screenX - spriteSize, outY, (uint8_t)spriteSize, inverseCameraDistance, invert);
	}
}

static void Renderer_DrawWeapon(){
	int x = DISPLAY_WIDTH / 2 + 22 + Renderer_camera.tilt / 4;
	int y = DISPLAY_HEIGHT - 21 - Renderer_camera.bob;
	uint8_t reloadTime = Game_GetLocalPlayer()->reloadTime;
	
	if(reloadTime > 0){
		Screen_DrawSprite(x - reloadTime / 3 - 1, y - reloadTime / 3 - 1, handSpriteData2, 0);
	}else{
		Screen_DrawSprite(x + 2, y + 2, handSpriteData1, 0);
	}
	
}

static void Renderer_DrawBackground(){
	Screen_FillBackgroundStipple();
}

static void Renderer_DrawBar(uint8_t* screenPtr, const uint8_t* iconData, uint8_t amount, uint8_t max){
	const uint8_t iconWidth = 8;
	const uint8_t barWidth = 32;
	const uint8_t unfilledBar = 0xfe;
	const uint8_t filledBar = 0xc6;
	
	uint8_t fillAmount = (amount * barWidth) / max;
	uint8_t x = 0;

	while(x < iconWidth){
		screenPtr[x] = pgm_read_byte(&iconData[x]);
		x++;
	}

	while(fillAmount--){
		screenPtr[x++] = filledBar;
	}

	while(x < barWidth + iconWidth){
		screenPtr[x++] = unfilledBar;
	}

	screenPtr[x++] = unfilledBar;
	screenPtr[x] = 0;
}

static void Renderer_DrawDamageIndicator(){
	uint8_t* upper = Screen_GetBuffer();
	uint8_t* lower = upper + DISPLAY_WIDTH * 7;

	for(int x = 1; x < DISPLAY_WIDTH - 1; x++){
		upper[x] &= 0xfe;
		lower[x] &= 0x7f;
	}

	uint8_t* ptr = Screen_GetBuffer();
	for(int y = 0; y < DISPLAY_HEIGHT / 8; y++){
		*ptr = 0;
		ptr += (DISPLAY_WIDTH - 1);
		*ptr = 0;
		ptr++;
	}
}

static void Renderer_DrawHUD(){
	uint8_t* screenBuffer = Screen_GetBuffer();

	Renderer_DrawBar(screenBuffer + DISPLAY_WIDTH * 7, heartSpriteData, Game_GetLocalPlayer()->hp, PLAYER_MAX_HP);
	Renderer_DrawBar(screenBuffer + DISPLAY_WIDTH * 6, manaSpriteData, Game_GetLocalPlayer()->mana, PLAYER_MAX_MANA);

	if(Game_GetLocalPlayer()->damageTime > 0)
		Renderer_DrawDamageIndicator();

	if(Game_displayMessage)
		Font_PrintString(Game_displayMessage, 0, 0, COLOUR_BLACK);

}

void Renderer_Render(){
	Renderer_globalRenderFrame++;
	Renderer_DrawBackground();

#if WITH_RENDER_OCCLUSION_EARLY_OUT
	Renderer_numBufferSlicesFilled = 0;
#endif
	Renderer_numQueuedDrawables = 0;
	
	memset(Renderer_wBuffer, 0, DISPLAY_WIDTH);
#if WITH_CAMERA_TILT_BOB
	{
		int16_t tiltProduct = (int16_t)(DISPLAY_WIDTH / 2) * Renderer_camera.tilt;
		int16_t tiltStep = Renderer_camera.tilt;
		int8_t base = (int8_t)(HORIZON + Renderer_camera.bob);
		int8_t *dst = Renderer_horizonBuffer;
		uint8_t groups = DISPLAY_WIDTH / 4;
		do{
			*dst++ = (int8_t)(base + (tiltProduct >> 8));
			tiltProduct -= tiltStep;
			*dst++ = (int8_t)(base + (tiltProduct >> 8));
			tiltProduct -= tiltStep;
			*dst++ = (int8_t)(base + (tiltProduct >> 8));
			tiltProduct -= tiltStep;
			*dst++ = (int8_t)(base + (tiltProduct >> 8));
			tiltProduct -= tiltStep;
		}while(--groups);
	}
#endif
	Renderer_camera.cellX = CELL_FROM_WORLD(Renderer_camera.x);
	Renderer_camera.cellY = CELL_FROM_WORLD(Renderer_camera.y);
	Pvs_Prepare(Renderer_camera.cellX, Renderer_camera.cellY, Renderer_camera.angle);

	Renderer_camera.rotCos = FixedCos(-Renderer_camera.angle);
	Renderer_camera.rotSin = FixedSin(-Renderer_camera.angle);
	Renderer_camera.clipCos = FixedCos(-Renderer_camera.angle + CLIP_ANGLE);
	Renderer_camera.clipSin = FixedSin(-Renderer_camera.angle + CLIP_ANGLE);
	Renderer_DrawCells();
	if(Game_IsMultiplayer() && Game_PlayerIsActive(Game_localPlayerId ^ 1)){
		Player *remotePlayer = Game_GetRemotePlayer();
		uint8_t angleDiff = Renderer_camera.angle - remotePlayer->angle;
		int offset;

		if(angleDiff > 128)
			angleDiff = 255 - angleDiff;
		offset = angleDiff >= 64 ? 0 : 32;
		Renderer_DrawObject(playerSpriteData + offset, remotePlayer->entity.x, remotePlayer->entity.y, 96, ANCHOR_FLOOR, false);
	}
	EnemyManager_Draw();
	ProjectileManager_Draw();
	ParticleSystemManager_Draw();
	Renderer_RenderQueuedDrawables();
	Renderer_DrawWeapon();
	Renderer_DrawHUD();

	//Map::DrawMinimap();
}
