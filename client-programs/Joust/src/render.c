#include "joust7800_flash.h"
#include "joust7800_game.h"
#include "joust7800_consts.h"
#include "joust7800_ram.h"
#include "joust7800_tables.h"

#if JOUST_NATIVE_VIDEO
/* Keep gameplay palette/background shadows; native video owns its VRAM. */
void UpdateDLWithBackgroundSprites(void)
{
	for(u8 x = 0u; x < 33u; x++){
		u16 addr = (u16)(((u16)JOUST_READ_BYTE(GameDLStartLutHi, x) << 8u) | JOUST_READ_BYTE(GameDLStartLutLo, x));
		W8(addr, JOUST_READ_BYTE(BackgroundSpriteGfxLoLUT, x));
		W8(addr + 1u, JOUST_READ_BYTE(BackgroundSpritePaletteWidthLUT, x));
		W8(addr + 2u, JOUST_READ_BYTE(BackgroundSpriteGfxHiLUT, x));
		W8(addr + 3u, JOUST_READ_BYTE(BackgroundSpriteXCoordLUT, x));
	}
	for(u8 x = 0u; x < 10u; x++){
		W8(BirdObjectPaletteAndWidth + x, JOUST_READ_BYTE(BirdPaletteAndWidthLUT, x));
		W8(RiderObjectPaletteAndWidth + x, JOUST_READ_BYTE(RiderPaletteAndWidthLUT, x));
	}
	W8(RenderListCount, 0xFFu);
	W8(RenderListDirty, 0u);
}

void DisplayRoutineInit(void)
{
	W8(RenderListDirty, 1u);
}

void CommitRenderListToDisplayLists(void)
{
	if(R8(RenderListDirty) != 0u){
		ProcessScorePopups();
		W8(RenderListDirty, 0u);
	}
}
#else
static s16 g_render_index;

static void InitializeDisplayListPointers(void)
{
	for(u8 x = 0x17u; x != 0xFFu; x--){
		W8(DisplayListLo + x, JOUST_READ_BYTE(DisplayListLoLUT, x));
		W8(DisplayListHi + x, JOUST_READ_BYTE(DisplayListHiLUT, x));
		if(x == 0u){
			break;
		}
	}
}

static void WriteSpriteDLObject(u16 addr, u8 gfx_lo, u8 palette_width, u8 gfx_hi, u8 x_coord)
{
	W8(addr + 0u, gfx_lo);
	W8(addr + 1u, palette_width);
	W8(addr + 2u, gfx_hi);
	W8(addr + 3u, x_coord);
}

static void WriteCharDLObject(u16 addr, u8 str_lo, u8 str_hi, u8 palette_width, u8 x_coord)
{
	W8(addr + 0u, str_lo);
	W8(addr + 1u, 0x60u);
	W8(addr + 2u, str_hi);
	W8(addr + 3u, palette_width);
	W8(addr + 4u, x_coord);
}

void UpdateDLWithBackgroundSprites(void)
{
	for(u8 x = 0x20u; x != 0xFFu; x--){
		u16 addr = (u16)(((u16)JOUST_READ_BYTE(GameDLStartLutHi, x) << 8u) | JOUST_READ_BYTE(GameDLStartLutLo, x));
		WriteSpriteDLObject(addr,
			JOUST_READ_BYTE(BackgroundSpriteGfxLoLUT, x),
			JOUST_READ_BYTE(BackgroundSpritePaletteWidthLUT, x),
			JOUST_READ_BYTE(BackgroundSpriteGfxHiLUT, x),
			JOUST_READ_BYTE(BackgroundSpriteXCoordLUT, x));
		if(x == 0u){
			break;
		}
	}

	for(u8 x = 5u; x != 0xFFu; x--){
		u16 addr = (u16)(((u16)JOUST_READ_BYTE(HUDCharDLAddrHiLUT, x) << 8u) | JOUST_READ_BYTE(HUDCharDLAddrLoLUT, x));
		WriteCharDLObject(addr,
			JOUST_READ_BYTE(MsgAndHUDCharObjectStringLoLUT, x),
			JOUST_READ_BYTE(MsgAndHUDCharObjectStringHiLUT, x),
			JOUST_READ_BYTE(MsgAndHUDCharObjectPaletteAndWidthLUT, x),
			JOUST_READ_BYTE(MsgAndHUDCharObjectXLUT, x));
		if(x == 0u){
			break;
		}
	}

	for(u8 x = 9u; x != 0xFFu; x--){
		W8(BirdObjectPaletteAndWidth + x, JOUST_READ_BYTE(BirdPaletteAndWidthLUT, x));
		W8(RiderObjectPaletteAndWidth + x, JOUST_READ_BYTE(RiderPaletteAndWidthLUT, x));
		if(x == 0u){
			break;
		}
	}

	InitializeDisplayListPointers();
	for(u8 x = 0u; x < 0x18u; x++){
		u8 dst = (u8)(x * 3u);
		W8(FinalDLL_PointerStorage_Hi + dst, R8(DisplayListHi + x));
		W8(FinalDLL_PointerStorage_Lo + dst, R8(DisplayListLo + x));
	}
	W8(RenderListCount, 0xFFu);
	W8(RenderListDirty, 0u);
}

static void UpdateRenderList(u8 zone)
{
	u16 ptr;
	if(zone >= 0x16u){
		return;
	}
	g_render_index++;
	if(g_render_index > 0x54){
		g_render_index = 0x54;
		return;
	}

	W8(RenderListGfxDataLo + (u8)g_render_index, R8(Temp5E));
	W8(RenderListGfxDataHi + (u8)g_render_index, R8(Temp5F));
	W8(RenderListPaletteAndWidth + (u8)g_render_index, R8(Temp60PaletteAndWidth));
	W8(RenderListXCoord + (u8)g_render_index, R8(Temp61SpriteXCoord));

	ptr = (u16)(((u16)R8(DisplayListHi + zone) << 8u) | R8(DisplayListLo + zone));
	ptr = (u16)(ptr - 4u);
	W8(DisplayListLo + zone, (u8)ptr);
	W8(DisplayListHi + zone, (u8)(ptr >> 8u));
	W8(RenderListDLLo + (u8)g_render_index, (u8)ptr);
	W8(RenderListDLHi + (u8)g_render_index, (u8)(ptr >> 8u));
}

static void AddSpriteToRenderList(void)
{
	u8 saved_y = R8(Temp65);
	u8 y_offset = (u8)(R8(Temp63SpriteYCoord) & 0x07u);
	u8 zone;

	W8(Temp64, y_offset);
	W8(Temp5F, (u8)(R8(Temp5F) + y_offset));
	zone = (u8)(R8(Temp63SpriteYCoord) >> 3u);

	for(;;){
		u8 next_gfx_hi;
		UpdateRenderList(zone);
		next_gfx_hi = (u8)(R8(Temp5F) - 0x08u);
		if(next_gfx_hi < R8(Temp62)){
			break;
		}
		W8(Temp5F, next_gfx_hi);
		zone++;
	}
	W8(Temp65, saved_y);
}

static void PrepareTrollSpriteForRenderList(void)
{
	u8 y = (u8)(R8(TrollYCoord) - 0x10u);
	W8(Temp5E, R8(TrollGfxOffset));
	W8(Temp5F, 0xA8u);
	W8(Temp60PaletteAndWidth, 0x1Eu);
	W8(Temp61SpriteXCoord, (u8)(R8(TrollXCoord) - 0x20u));
	W8(Temp62, 0x9Au);
	if(R8(TrollTargetIndex) == 1u){
		y = (u8)(y - 2u);
	}
	W8(Temp63SpriteYCoord, y);
	AddSpriteToRenderList();
}

static void PrepareDissolvingPlatformParticleForRenderList(u8 y, u8 flag)
{
	W8(Temp5E, (u8)(((flag - 1u) << 2u) + 0x78u));
	W8(Temp5F, 0xA8u);
	W8(Temp60PaletteAndWidth, 0x1Cu);
	W8(Temp61SpriteXCoord, R8(PlatformDissolveAnimationXCoord0 + y));
	W8(Temp62, 0xA1u);
	W8(Temp63SpriteYCoord, (u8)(R8(PlatformDissolveAnimationYCoord0 + y) - 0x10u));
	AddSpriteToRenderList();
}

static void PreparePlayerExplosionSpriteForRenderList(u8 y)
{
	W8(Temp5E, (u8)(((R8(P0DeathState + y) - 1u) << 1u) + 0x70u));
	W8(Temp5F, 0xA8u);
	W8(Temp60PaletteAndWidth, 0x7Eu);
	W8(Temp61SpriteXCoord, (u8)(R8(PlayerExplosionXCoord + y) - 0x20u));
	W8(Temp62, 0xA2u);
	W8(Temp63SpriteYCoord, (u8)(R8(PlayerExplosionYCoord + y) - 0x10u));
	AddSpriteToRenderList();
}

static void PreparePterrySpriteForRenderList(u8 y)
{
	u8 obj = (u8)(0x0Au + y);
	u8 frame = R8(GameObjectAnimationFrame + obj);
	u8 base = ((R8(GameObjectDirection + obj) & 0x80u) != 0u) ? 0x2Cu : 0x44u;
	W8(Temp5E, (u8)(base + (frame << 2u)));
	W8(Temp5F, 0xA8u);
	W8(Temp60PaletteAndWidth, JOUST_READ_BYTE(PterrySpritePaletteAndWidthLUT, frame % 6u));
	W8(Temp61SpriteXCoord, (u8)(R8(GameObjectXCoordHi + obj) - 0x20u));
	W8(Temp62, 0x9Au);
	W8(Temp63SpriteYCoord, (u8)(R8(GameObjectYCoordHi + obj) - 0x10u));
	AddSpriteToRenderList();
}

static void PrepareEggSpriteForRenderList(u8 y)
{
	u8 obj = (u8)(0x0Du + y);
	W8(Temp5E, (u8)(R8(ObjectWiggleAnimation + obj) + 0x80u));
	W8(Temp61SpriteXCoord, (u8)(R8(EggX + y) - 0x20u));
	W8(Temp60PaletteAndWidth, 0x9Fu);
	W8(Temp5F, 0xA8u);
	W8(Temp62, 0xA4u);
	W8(Temp63SpriteYCoord, (u8)(R8(EggY + y) - 0x0Fu));
	AddSpriteToRenderList();
}

static void PrepareRiderSpriteForRenderList(u8 y)
{
	u8 state = R8(EggStateBase + y);
	if(state == EggState_RiderOnShell){
		u8 zone;
		W8(Temp5E, 0xCBu);
		W8(Temp5F, 0xC0u);
		W8(Temp60PaletteAndWidth, 0x9Eu);
		W8(Temp61SpriteXCoord, (u8)(R8(EggX + y) - 0x21u));
		zone = (u8)((R8(EggY + y) - 0x0Cu) >> 3u);
		UpdateRenderList(zone);
	}

	W8(Temp5E, (u8)((R8(EggLevelAndType + y) << 1u) + 0x58u));
	W8(Temp5F, 0xC0u);
	W8(Temp60PaletteAndWidth, 0x5Eu);
	W8(Temp61SpriteXCoord, (u8)(R8(EggX + y) - 0x20u));
	UpdateRenderList((u8)((R8(EggY + y) - 0x0Cu) >> 3u));
}

static void PrepareRiderOnBirdSpriteForRenderList(u8 y)
{
	u8 base;
	u8 final_offset;
	W8(Temp60PaletteAndWidth, R8(RiderObjectPaletteAndWidth + y));
	base = ((R8(GameObjectDirection + y) & 0x80u) != 0u) ? 0x5Cu : 0x5Eu;
	if(y < 2u){
		final_offset = y;
	}else{
		final_offset = (u8)(R8(ObjectBirdLevelAndType + y) + 0x02u);
	}
	W8(Temp5E, (u8)(base + (final_offset << 2u)));
	W8(Temp5F, 0xA8u);
	W8(Temp61SpriteXCoord, (u8)(R8(GameObjectXCoordHi + y) + R8(GameObjectDirection + y) - 0x20u));
	W8(Temp62, 0xA1u);
	W8(Temp63SpriteYCoord, (u8)(R8(GameObjectYCoordHi + y) - 0x0Fu));
	AddSpriteToRenderList();
}

static void PrepareOnPlatformBirdSprite(u8 y)
{
	u8 zone;
	if(R8(GameObjectState + y) == State_Invincible){
		u8 gfx = JOUST_READ_BYTE(BirdSpawnGfxOffsetLUT, y);
		u8 temp66;
		W8(Temp60PaletteAndWidth, R8(BirdObjectPaletteAndWidth + y));
		if((R8(GameObjectDirection + y) & 0x80u) == 0u){
			gfx = (u8)(gfx + 0x02u);
		}
		W8(Temp5E, gfx);
		temp66 = (u8)(R8(GameObjectYCoordHi + y) - 0x05u);
		W8(Temp5F, (u8)(0xA8u + (temp66 & 0x07u)));
		zone = (u8)(temp66 >> 3u);
	}else{
		u8 frame = (u8)(R8(GameObjectFootstepAnimIndex + y) << 1u);
		W8(Temp60PaletteAndWidth, 0x1Eu);
		W8(Temp5F, 0xABu);
		if((R8(GameObjectDirection + y) & 0x80u) == 0u){
			frame = (u8)(frame + 0x0Au);
		}
		W8(Temp5E, (u8)(0xC4u + frame + JOUST_READ_BYTE(BirdWalkCycleGfxOffsetLUT, y)));
		zone = (u8)((R8(GameObjectYCoordHi + y) - 0x07u) >> 3u);
	}

	W8(Temp61SpriteXCoord, (u8)(R8(GameObjectXCoordHi + y) + (((R8(GameObjectDirection + y) & 0x80u) == 0u) ? 1u : 0u) - 0x20u));
	UpdateRenderList(zone);
}

static void PrepareBirdSpriteForRenderList(u8 y)
{
	u8 base = ((R8(GameObjectDirection + y) & 0x80u) != 0u) ? 0x00u : 0x06u;
	u8 gfx_offset;
	W8(Temp60PaletteAndWidth, R8(BirdObjectPaletteAndWidth + y));
	if(R8(GameObjectInAir + y) == 0u){
		gfx_offset = 0x04u;
	}else{
		gfx_offset = (u8)(R8(GameObjectAnimationFrame + y) << 1u);
	}
	W8(Temp5E, (u8)(base + gfx_offset + JOUST_READ_BYTE(BirdGfxAnimationOffsetLUT, y)));
	W8(Temp5F, 0xA8u);
	W8(Temp61SpriteXCoord, (u8)(R8(GameObjectXCoordHi + y) - 0x20u));
	W8(Temp62, 0x9Cu);
	W8(Temp63SpriteYCoord, (R8(GameObjectYCoordHi + y) - 0x10u) >= 0xF0u ? 0u : (u8)(R8(GameObjectYCoordHi + y) - 0x10u));
	AddSpriteToRenderList();
}

void DisplayRoutineInit(void)
{
	InitializeDisplayListPointers();
	g_render_index = -1;

	for(u8 y = 9u; y != 0xFFu; y--){
		u8 state = R8(GameObjectState + y);
		if(state != State_Dead && state != State_Born1){
			PrepareBirdSpriteForRenderList(y);
			if(R8(GameObjectInAir + y) == 0u){
				PrepareOnPlatformBirdSprite(y);
			}
			if(R8(GameObjectAlive + y) != 0u){
				PrepareRiderOnBirdSpriteForRenderList(y);
			}
		}
		if(y == 0u){
			break;
		}
	}

	for(u8 y = 2u; y != 0xFFu; y--){
		if(R8(PterryState1 + y) != State_Dead){
			PreparePterrySpriteForRenderList(y);
		}
		if(y == 0u){
			break;
		}
	}

	for(u8 y = 0x0Bu; y != 0xFFu; y--){
		u8 state = R8(EggStateBase + y);
		if(state != EggState_None){
			if(state == EggState_RiderOnShell || state == EggState_StandingRider){
				PrepareRiderSpriteForRenderList(y);
			}else{
				PrepareEggSpriteForRenderList(y);
			}
		}
		if(y == 0u){
			break;
		}
	}

	for(u8 y = 1u; y != 0xFFu; y--){
		if(R8(P0DeathState + y) != 0u){
			PreparePlayerExplosionSpriteForRenderList(y);
		}
		if(y == 0u){
			break;
		}
	}

	for(u8 y = 5u; y != 0xFFu; y--){
		u8 flag = R8(PlatformDissolveAnimationFlag0 + y);
		if(flag != 0u){
			PrepareDissolvingPlatformParticleForRenderList(y, flag);
		}
		if(y == 0u){
			break;
		}
	}

	if(R8(TrollState) != 0u){
		PrepareTrollSpriteForRenderList();
	}

	W8(RenderListCount, (u8)g_render_index);
	W8(RenderListDirty, 1u);
}

void CommitRenderListToDisplayLists(void)
{
	s8 x;
	if(R8(RenderListDirty) == 0u){
		return;
	}

	x = (s8)R8(RenderListCount);
	while(x >= 0){
		u16 addr = (u16)(((u16)R8(RenderListDLHi + (u8)x) << 8u) | R8(RenderListDLLo + (u8)x));
		W8(addr + 0u, R8(RenderListGfxDataLo + (u8)x));
		W8(addr + 1u, R8(RenderListPaletteAndWidth + (u8)x));
		W8(addr + 2u, R8(RenderListGfxDataHi + (u8)x));
		W8(addr + 3u, R8(RenderListXCoord + (u8)x));
		x--;
	}

	ProcessScorePopups();
	for(u8 zone = 0x17u; zone != 0xFFu; zone--){
		u8 dst = (u8)(zone * 3u);
		W8(FinalDLL_PointerStorage_Hi + dst, R8(DisplayListHi + zone));
		W8(FinalDLL_PointerStorage_Lo + dst, R8(DisplayListLo + zone));
		if(zone == 0u){
			break;
		}
	}
	W8(RenderListDirty, 0u);
}

#endif
