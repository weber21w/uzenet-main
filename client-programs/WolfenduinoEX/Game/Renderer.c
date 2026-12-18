#include "Engine.h"
#include "Projectile.h"
#include "Renderer.h"
#include "FixedMath.h"
#include "TileTypes.h"
#include "WolfSpi.h"
#include "WolfMusic.h"
#include "WolfProfile.h"
#include "WolfNetwork.h"
#include "UzeNet.h"
#if defined(__AVR__) && !defined(HOST_BUILD)
#include <spiram.h>
#endif
#include "../DataHeaders/Data_PlayerFrames.h"

#include "../DataHeaders/Data_Walls.h"
#if WOLF3D_FAST_UNPACKED_WALL_TEXTURES && WOLF3D_FAST_WALL_V_LOOKUP
#include "../DataHeaders/Data_WallLUT.h"
#endif
#include "../DataHeaders/Data_WeaponBlitFrames.h"
#include "../DataHeaders/Data_Decorations.h"
#include "../DataHeaders/Data_BlockingDecorations.h"
#include "../DataHeaders/Data_Items.h"
#include "../DataHeaders/Data_Font.h"

#define RENDER_SPRITE_SOURCE_FREE 0
#define RENDER_SPRITE_SOURCE_FLASH 1
#define RENDER_SPRITE_SOURCE_SPI 2
#define RENDER_SPRITE_PRIORITY_ACTOR 0x80

static void Renderer_getPlayerDirectionVector(const Player* player, int8_t* dx, int8_t* dz)
{
	switch((uint8_t)((player->direction + 16u) >> 5) & 7u)
	{
	case 0:
		*dx = 1;
		*dz = 0;
		break;
	case 1:
		*dx = 1;
		*dz = 1;
		break;
	case 2:
		*dx = 0;
		*dz = 1;
		break;
	case 3:
		*dx = -1;
		*dz = 1;
		break;
	case 4:
		*dx = -1;
		*dz = 0;
		break;
	case 5:
		*dx = -1;
		*dz = -1;
		break;
	case 6:
		*dx = 0;
		*dz = -1;
		break;
	case 7:
	default:
		*dx = 1;
		*dz = -1;
		break;
	}
}

static uint8_t Renderer_playerDirectionalFrame(const Player* player, const Player* viewer)
{
	int8_t fx;
	int8_t fz;
	int16_t vx;
	int16_t vz;
	int16_t dot;
	int16_t cross;
	int16_t absCross;

	Renderer_getPlayerDirectionVector(player, &fx, &fz);
	vx = (int16_t)(viewer->x - player->x);
	vz = (int16_t)(viewer->z - player->z);
	dot = (int16_t)((fx * vx) + (fz * vz));
	cross = (int16_t)((fx * vz) - (fz * vx));
	absCross = mabs(cross);

	if(dot > absCross)
	{
		return 0;
	}

	if((int16_t)(-dot) > absCross)
	{
		return 10;
	}

	if(cross >= 0)
	{
		return (uint8_t)(dot >= 0 ? 14 : 12);
	}

	return (uint8_t)(dot >= 0 ? 15 : 13);
}

#if defined(PLATFORM_UZEBOX_MODE23)
static inline uint8_t Renderer_physicalColour(uint8_t colour)
{
#if WOLF3D_MODE23_INVERT_OUTPUT
	return colour ? 0 : 1;
#else
	return colour ? 1 : 0;
#endif
}

static inline void Renderer_writePixelFast(uint8_t x, uint8_t y, uint8_t colour)
{
	uint8_t sx = (uint8_t)(x + WOLF3D_SBUFFER_X_OFFSET);
	uint8_t sy = (uint8_t)(y + WOLF3D_SBUFFER_Y_OFFSET);
	uint16_t index = (uint16_t)sx + (((uint16_t)sy >> 3) * WOLF3D_SBUFFER_WIDTH);
	uint8_t mask = (uint8_t)(1u << (sy & 7));

	if(Renderer_physicalColour(colour))
	{
		sBuffer[index] |= mask;
	}
	else
	{
		sBuffer[index] &= (uint8_t)~mask;
	}
}

static inline void Renderer_writePixelFastClipped(int16_t x, int16_t y, uint8_t colour)
{
	if(x >= 0 && x < DISPLAYWIDTH && y >= 0 && y < DISPLAYHEIGHT)
	{
		Renderer_writePixelFast((uint8_t)x, (uint8_t)y, colour);
	}
}

static inline void Renderer_writeColumnPixelPtrFast(uint8_t** dst, uint8_t* mask, uint8_t colour)
{
	if(Renderer_physicalColour(colour))
	{
		**dst |= *mask;
	}
	else
	{
		**dst &= (uint8_t)~(*mask);
	}

	*mask <<= 1;
	if(*mask == 0)
	{
		*mask = 1;
		*dst += WOLF3D_SBUFFER_WIDTH;
	}
}

#if WOLF3D_FAST_WALL_PAGE_BLIT
static inline void Renderer_mergePageByte(uint8_t* dst, uint8_t writeMask, uint8_t valueMask)
{
#if defined(__AVR__) && !defined(HOST_BUILD)
	/*
	 * AVR wall page commit:
	 *   dst = (dst & ~writeMask) | valueMask
	 *
	 * The C page builder already reduced up to 8 wall pixels into one
	 * writeMask/valueMask pair. This keeps the final read/modify/write
	 * sequence tight and avoids compiler-generated temporary spills in the
	 * hottest wall-strip path.
	 */
	uint8_t current = *dst;
	__asm__ __volatile__(
		"com %[writeMask]\n\t"
		"and %[current], %[writeMask]\n\t"
		"or %[current], %[valueMask]\n\t"
		: [current] "+r" (current), [writeMask] "+r" (writeMask)
		: [valueMask] "r" (valueMask)
	);
	*dst = current;
#else
	*dst = (uint8_t)((*dst & (uint8_t)~writeMask) | valueMask);
#endif
}
#endif
#else
static inline void Renderer_writePixelFast(uint8_t x, uint8_t y, uint8_t colour)
{
	drawPixel(x, y, colour);
}

static inline void Renderer_writePixelFastClipped(int16_t x, int16_t y, uint8_t colour)
{
	if(x >= 0 && x < DISPLAYWIDTH && y >= 0 && y < DISPLAYHEIGHT)
	{
		drawPixel((uint8_t)x, (uint8_t)y, colour);
	}
}
#endif

static inline void Renderer_fillRectFast(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t colour)
{
	for(uint8_t yy = 0; yy < h; yy++)
	{
		for(uint8_t xx = 0; xx < w; xx++)
		{
			Renderer_writePixelFastClipped((int16_t)x + xx, (int16_t)y + yy, colour);
		}
	}
}


static inline void Renderer_maskedPageWrite(uint8_t* dst, uint8_t mask, uint8_t colour)
{
#if defined(PLATFORM_UZEBOX_MODE23)
	uint8_t value = Renderer_physicalColour(colour) ? mask : 0;
	*dst = (uint8_t)((*dst & (uint8_t)~mask) | value);
#else
	(void)dst;
	(void)mask;
	(void)colour;
#endif
}

static inline void Renderer_fillRectPageFast(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t colour)
{
#if defined(PLATFORM_UZEBOX_MODE23) && WOLF3D_FAST_FULLSCREEN_MAP_DRAW
	uint8_t sx0;
	uint8_t sx1;
	uint8_t yEnd;

	if(w == 0 || h == 0 || x >= DISPLAYWIDTH || y >= DISPLAYHEIGHT)
	{
		return;
	}
	if((uint16_t)x + w > DISPLAYWIDTH)
	{
		w = (uint8_t)(DISPLAYWIDTH - x);
	}
	if((uint16_t)y + h > DISPLAYHEIGHT)
	{
		h = (uint8_t)(DISPLAYHEIGHT - y);
	}

	sx0 = (uint8_t)(x + WOLF3D_SBUFFER_X_OFFSET);
	sx1 = (uint8_t)(sx0 + w);
	y = (uint8_t)(y + WOLF3D_SBUFFER_Y_OFFSET);
	yEnd = (uint8_t)(y + h - 1);

	while(y <= yEnd)
	{
		uint8_t page = (uint8_t)(y >> 3);
		uint8_t firstBit = (uint8_t)(y & 7);
		uint8_t lastBit = 7;
		uint8_t pageLast = (uint8_t)((page << 3) + 7);
		uint8_t mask;
		uint8_t sx;

		if(pageLast > yEnd)
		{
			pageLast = yEnd;
			lastBit = (uint8_t)(yEnd & 7);
		}

		mask = (uint8_t)((uint8_t)(0xffu << firstBit) & (uint8_t)(0xffu >> (7u - lastBit)));
		for(sx = sx0; sx < sx1; sx++)
		{
			Renderer_maskedPageWrite(&sBuffer[(uint16_t)sx + ((uint16_t)page * WOLF3D_SBUFFER_WIDTH)], mask, colour);
		}
		y = (uint8_t)(pageLast + 1);
	}
#else
	Renderer_fillRectFast(x, y, w, h, colour);
#endif
}

static inline void Renderer_fillMapCellFast(uint8_t x, uint8_t y, uint8_t scale, uint8_t colour)
{
	Renderer_fillRectPageFast(x, y, scale, scale, colour);
}

static inline uint8_t Renderer_xorStippleColour(uint8_t x, uint8_t y)
{
	return ((x ^ y) & 1) ? 0 : 1;
}

static inline uint8_t Renderer_andStippleColour(uint8_t x, uint8_t y)
{
	return ((x & y) & 1) ? 1 : 0;
}

#if WOLF3D_FAST_WALL_COLOUR_LUT
/*
 * 32-byte SRAM lookup: index = side*16 + texel*4 + xParity*2 + yParity.
 * Values are already physical Mode 23 bits, so the wall-strip inner loop
 * does not call Renderer_physicalColour() for every texel.
 */
static const uint8_t Renderer_wallPhysicalColourLut[32] =
{
#if WOLF3D_MODE23_INVERT_OUTPUT
#if WOLF3D_WALL_GRAY_STIPPLE
	/* Horizontal wall sides, physical inverse of logical values. */
	1, 1, 1, 0,
	1, 1, 1, 1,
	0, 0, 0, 0,
	0, 1, 1, 0,
	/* Vertical wall sides. */
	0, 1, 1, 0,
	0, 1, 1, 1,
	0, 0, 0, 0,
	0, 0, 0, 1
#else
	1, 1, 1, 1,
	1, 1, 1, 1,
	0, 0, 0, 0,
	0, 0, 0, 0,
	1, 1, 1, 1,
	1, 1, 1, 1,
	0, 0, 0, 0,
	0, 0, 0, 0
#endif
#else
#if WOLF3D_WALL_GRAY_STIPPLE
	/* Horizontal wall sides, matching original WolfenduinoFX drawStrip(). */
	0, 0, 0, 1,
	0, 0, 0, 0,
	1, 1, 1, 1,
	1, 0, 0, 1,
	/* Vertical wall sides. */
	1, 0, 0, 1,
	1, 0, 0, 0,
	1, 1, 1, 1,
	1, 1, 1, 0
#else
	0, 0, 0, 0,
	0, 0, 0, 0,
	1, 1, 1, 1,
	1, 1, 1, 1,
	0, 0, 0, 0,
	0, 0, 0, 0,
	1, 1, 1, 1,
	1, 1, 1, 1
#endif
#endif
};
#endif

static inline uint8_t Renderer_wallTexPhysicalFast(uint8_t xParity, uint8_t yParity, uint8_t texData, uint8_t verticalWall)
{
#if WOLF3D_FAST_WALL_COLOUR_LUT
	return Renderer_wallPhysicalColourLut[((verticalWall & 1) << 4) | ((texData & 3) << 2) | (xParity << 1) | yParity];
#else
	return Renderer_physicalColour(Renderer_wallTexColourFast(xParity, yParity, texData, verticalWall));
#endif
}

static inline uint8_t Renderer_wallTexColourFast(uint8_t xParity, uint8_t yParity, uint8_t texData, uint8_t verticalWall)
{
#if WOLF3D_FAST_WALL_COLOUR_LUT
	return Renderer_physicalColour(Renderer_wallPhysicalColourLut[((verticalWall & 1) << 4) | ((texData & 3) << 2) | (xParity << 1) | yParity]);
#else
	switch(texData)
	{
	case 1:
#if WOLF3D_WALL_GRAY_STIPPLE && WOLF3D_WALL_SIDE_STIPPLE
		if(verticalWall)
		{
			return (xParity | yParity) ? 0 : 1;
		}
#endif
		return 0;
	case 2:
		return 1;
	case 0:
#if WOLF3D_WALL_GRAY_STIPPLE
#if WOLF3D_WALL_SIDE_STIPPLE
		return verticalWall ? ((xParity ^ yParity) ? 0 : 1) : ((xParity & yParity) ? 1 : 0);
#else
		return (xParity ^ yParity) ? 0 : 1;
#endif
#else
		return 0;
#endif
	default:
#if WOLF3D_WALL_GRAY_STIPPLE
#if WOLF3D_WALL_SIDE_STIPPLE
		return verticalWall ? ((xParity & yParity) ? 0 : 1) : ((xParity ^ yParity) ? 0 : 1);
#else
		return (xParity & yParity) ? 1 : 0;
#endif
#else
		return 1;
#endif
	}
#endif
}

static inline void Renderer_writeWallTexPixelFast(uint8_t x, uint8_t y, uint8_t texData, uint8_t verticalWall)
{
	Renderer_writePixelFast(x, y, Renderer_wallTexColourFast((uint8_t)(x & 1), (uint8_t)(y & 1), texData, verticalWall));
}

static inline void Renderer_writeSpriteTexPixelFast(uint8_t x, uint8_t y, uint8_t texData)
{
	switch(texData)
	{
	case 0:
		break;
	case 1:
		Renderer_writePixelFast(x, y, 0);
		break;
	case 2:
		Renderer_writePixelFast(x, y, 1);
		break;
	case 3:
#if WOLF3D_SPRITE_GRAY_STIPPLE
		Renderer_writePixelFast(x, y, Renderer_xorStippleColour(x, y));
#else
		Renderer_writePixelFast(x, y, 0);
#endif
		break;
	}
}

static inline void Renderer_writeWeaponTexPixelFast(int16_t x, int16_t y, uint8_t texData)
{
	if(x < 0 || x >= DISPLAYWIDTH || y < 0 || y >= DISPLAYHEIGHT || texData == 0)
	{
		return;
	}

	switch(texData)
	{
	case 1:
		Renderer_writePixelFast((uint8_t)x, (uint8_t)y, 0);
		break;
	case 2:
		Renderer_writePixelFast((uint8_t)x, (uint8_t)y, 1);
		break;
	case 3:
	default:
		/* Match the original Arduboy weapon path: gray weapon texels are transparent. */
		break;
	}
}

static inline uint8_t BitPairReader_readFast(BitPairReader* self);

static inline uint8_t Renderer_clampWallWidth(int16_t w)
{
	if(w <= 0)
	{
		return 0;
	}
	if(w >= 255)
	{
		return 255;
	}
	return (uint8_t)w;
}

static inline void Renderer_advanceSpriteV(int16_t w, uint8_t vstep, int16_t* verror, int8_t* v, BitPairReader* textureReader, uint8_t* texData)
{
	*verror -= vstep;
	while(*verror < 0)
	{
		*texData = BitPairReader_readFast(textureReader);
		*verror += w;
		(*v)++;
	}
}

static inline uint8_t BitPairReader_readFast(BitPairReader* self)
{
	uint8_t result = (uint8_t)((self->m_lastRead >> self->m_readOffset) & 3);
	self->m_readOffset += 2;
	if(self->m_readOffset == 8)
	{
		self->m_ptr++;
		self->m_lastRead = pgm_read_byte(self->m_ptr);
		self->m_readOffset = 0;
	}
	return result;
}

#if defined(PLATFORM_UZEBOX_MODE23) && WOLF3D_FAST_WALL_PAGE_BLIT
static inline void Renderer_advanceWallSamplePacked(BitPairReader* textureReader, uint8_t* texData, int16_t* verror, int16_t w)
{
	*verror -= 15;
	while(*verror < 0)
	{
		*texData = BitPairReader_readFast(textureReader);
		*verror += w;
	}
}

static inline uint8_t Renderer_orPageBitIfPhysical(uint8_t valueMask, uint8_t bit, uint8_t physicalColour)
{
#if defined(__AVR__) && !defined(HOST_BUILD) && WOLF3D_FAST_WALL_ASM_PAGE_BUILDER
	/*
	 * Hot wall-page builder micro-op. Branches around the OR when the
	 * sampled physical colour is zero. This keeps the C code from emitting
	 * wider compare/temporary sequences inside the 8-pixel page loop.
	 */
	__asm__ __volatile__(
		"tst %[physical]\n\t"
		"breq 1f\n\t"
		"or %[value], %[bit]\n"
		"1:"
		: [value] "+r" (valueMask)
		: [physical] "r" (physicalColour), [bit] "r" (bit)
	);
	return valueMask;
#else
	return physicalColour ? (uint8_t)(valueMask | bit) : valueMask;
#endif
}

static inline uint8_t Renderer_buildWallPagePackedFast(
	BitPairReader* textureReader,
	uint8_t* texData,
	int16_t* verror,
	int16_t w,
	uint8_t xParity,
	uint8_t yParity,
	uint8_t verticalWall,
	uint8_t yy,
	uint8_t pageEnd,
	uint8_t firstBit)
{
	uint8_t valueMask = 0;
	uint8_t bit = (uint8_t)(1u << firstBit);

	for(;;)
	{
		uint8_t physicalColour = Renderer_wallTexPhysicalFast(xParity, yParity, *texData, verticalWall);
		valueMask = Renderer_orPageBitIfPhysical(valueMask, bit, physicalColour);

		if(yy == pageEnd)
		{
			break;
		}

		Renderer_advanceWallSamplePacked(textureReader, texData, verror, w);
		yy++;
		yParity ^= 1;
		bit <<= 1;
	}

	return valueMask;
}
#endif


typedef struct SpiBitPairReader
{
	uint8_t m_lastRead;
	uint8_t m_readOffset;
} SpiBitPairReader;

static inline uint16_t SpiBitPairReader_expectedBytes(uint16_t offset, uint8_t texelCount)
{
	uint8_t firstBit = (uint8_t)((offset & 3u) << 1);
	return (uint16_t)((firstBit + (((uint16_t)texelCount) << 1) + 7u) >> 3);
}

static inline void SpiBitPairReader_init(SpiBitPairReader* self, uint8_t bank, uint16_t baseAddr, uint16_t offset, uint8_t texelCount)
{
	uint16_t byteOffset = offset >> 2;
	self->m_readOffset = (uint8_t)((offset & 3u) << 1);
	WolfSpi_seqReadStartEx(WOLF_SPI_USER_SECTION_RENDER_SPRITE_SEQ, bank, (uint16_t)(baseAddr + byteOffset), SpiBitPairReader_expectedBytes(offset, texelCount));
	self->m_lastRead = WolfSpi_seqReadU8();
}

static inline uint8_t SpiBitPairReader_readFast(SpiBitPairReader* self)
{
	uint8_t result;

	if(self->m_readOffset == 8)
	{
		self->m_lastRead = WolfSpi_seqReadU8();
		self->m_readOffset = 0;
	}

	result = (uint8_t)((self->m_lastRead >> self->m_readOffset) & 3);
	self->m_readOffset += 2;
	return result;
}

static inline void SpiBitPairReader_end(SpiBitPairReader* self)
{
	(void)self;
	WolfSpi_seqReadEnd();
}

static inline void Renderer_advanceSpriteVSpi(int16_t w, uint8_t vstep, int16_t* verror, int8_t* v, SpiBitPairReader* textureReader, uint8_t* texData)
{
	*verror -= vstep;
	while(*verror < 0)
	{
		*texData = SpiBitPairReader_readFast(textureReader);
		*verror += w;
		(*v)++;
	}
}


#define RENDER_SPI_SPRITE_COLUMN_CACHE_HEIGHT 64

static void Renderer_loadSpiSpriteColumn(uint8_t bank, uint16_t spriteAddr, uint16_t bitOffset, uint8_t frameHeight, uint8_t* column)
{
	uint16_t byteOffset = bitOffset >> 2;
	uint8_t bit = (uint8_t)((bitOffset & 3u) << 1);
	uint8_t bytes = (uint8_t)SpiBitPairReader_expectedBytes(bitOffset, frameHeight);
	uint8_t packed[20];
	uint8_t packedIndex = 0;
	uint8_t packedByte;

	/*
	 * Pull the packed source column into a tiny RAM buffer, then close SPI RAM
	 * before unpacking texels.  The old seq-reader version kept chip-select
	 * active while doing the per-texel unpack loop; if VSync hit while an SFX
	 * patch was active, ProcessMusic() could also access SPI RAM.
	 */
	WolfSpi_readEx(WOLF_SPI_USER_SECTION_RENDER_SPRITE_COL, bank, (uint16_t)(spriteAddr + byteOffset), packed, bytes);
	packedByte = packed[0];

	for(uint8_t v = 0; v < frameHeight; v++)
	{
		if(bit == 8)
		{
			packedIndex++;
			packedByte = packed[packedIndex];
			bit = 0;
		}
		column[v] = (uint8_t)((packedByte >> bit) & 3u);
		bit = (uint8_t)(bit + 2u);
	}
}

static inline void Renderer_advanceSpriteVCache(int16_t w, uint8_t vstep, int16_t* verror, int8_t* v, const uint8_t* column, uint8_t frameHeight, uint8_t* texData)
{
	*verror -= vstep;
	while(*verror < 0)
	{
		(*v)++;
		if((uint8_t)*v < frameHeight)
		{
			*texData = column[(uint8_t)*v];
		}
		*verror += w;
	}
}

static inline void Renderer_advanceWallInterpolation(int16_t dx, int16_t dw, int16_t wstep, int16_t* w, int16_t* werror, int8_t du, int8_t ustep, int8_t* u, int16_t* uerror)
{
	*werror -= dw;
	*uerror -= du;

	if(dx > 0)
	{
		while(*werror < 0)
		{
			*w += wstep;
			*werror += dx;
		}
		while(*uerror < 0)
		{
			*u += ustep;
			*uerror += dx;
		}
	}
}

static inline void Renderer_storeWallColumn(Renderer* self, uint8_t x, uint8_t drawW, int8_t u, uint8_t textureId)
{
#if WOLF3D_RENDER_BATCHING
    /* Occluded projected walls still cost CPU time. Feed audio even when
     * the depth test rejects every column of a distant wall. */
    if((x & 7u) == 0) WolfMusic_serviceFrame();
#endif
	if(drawW == 0 || drawW <= self->wbuffer[x])
	{
		return;
	}

	self->wbuffer[x] = drawW;

#ifdef DEFER_RENDER
#if WOLF3D_RENDER_BATCHING
#if WOLF3D_RAM_WALL_DESCRIPTORS
    sBuffer[256 + x] = (uint8_t)u;
    sBuffer[384 + x] = textureId;
#else
    sBuffer[256 + (uint16_t)x*2] = (uint8_t)u;
    sBuffer[257 + (uint16_t)x*2] = textureId;
#endif
#else
    uint8_t descriptor[2] = {(uint8_t)u, textureId};
    WolfSpi_write(WOLF_SPI_BANK_LEVEL, WOLF_SPI_WALL_COLUMNS_ADDR + (uint16_t)x*2, descriptor, 2);
#endif
#if WOLF3D_FAST_DEFERRED_WALL_BOUNDS
	if(x < self->wallFirstX)
	{
		self->wallFirstX = x;
	}
	if(x > self->wallLastX)
	{
		self->wallLastX = x;
	}
#endif
#else
	Renderer_drawStrip(self, x, drawW, u, textureId);
#endif
}

static inline void Renderer_drawVisibleWallSide(Renderer* self, int8_t testX, int8_t testZ, int16_t x1, int16_t z1, int16_t x2, int16_t z2, uint8_t textureId)
{
#if WOLF3D_FAST_NEIGHBOR_TILE_READS
	uint8_t neighborTile = Map_getTile(&engine.map, testX, testZ);
	if(Map_tileIsDoor(neighborTile))
	{
		Renderer_drawWall(self, x1, z1, x2, z2, DOOR_FRAME_TEXTURE);
	}
	else if(!Map_tileIsWall(neighborTile))
	{
		Renderer_drawWall(self, x1, z1, x2, z2, textureId);
	}
#else
	if(Map_isDoor(&engine.map, testX, testZ))
	{
		Renderer_drawWall(self, x1, z1, x2, z2, DOOR_FRAME_TEXTURE);
	}
	else if(!Map_isSolid(&engine.map, testX, testZ))
	{
		Renderer_drawWall(self, x1, z1, x2, z2, textureId);
	}
#endif
}



void Renderer_init(Renderer* self){
	self->damageIndicator = 0;
	self->damageDirection = DamageDirection_None;
	self->hudHealthFlash = 0;
	self->hudAmmoFlash = 0;
	self->renderQueueHead = NULL_QUEUE_ITEM;
	Renderer_initWBuffer(self);
#ifdef DEFER_RENDER


#endif
	for(uint8_t n = 0; n < RENDER_QUEUE_CAPACITY; n++)
	{
		self->renderQueue[n].data = NULL;
		self->renderQueue[n].source = RENDER_SPRITE_SOURCE_FREE;
		self->renderQueue[n].next = NULL_QUEUE_ITEM;
	}
}
void Renderer_setDamageDirection(Renderer* self, uint8_t direction)
{
	self->damageDirection = direction;
}

static void Renderer_drawDamageMarker(uint8_t direction)
{
#if WOLF3D_DAMAGE_DIRECTION_INDICATOR
	uint8_t cx = DISPLAYWIDTH >> 1;
	uint8_t cy = DISPLAYHEIGHT >> 1;

	switch(direction)
	{
	case DamageDirection_Front:
		for(uint8_t n = 0; n < 7; n++)
		{
			Renderer_writePixelFast((uint8_t)(cx - 3 + n), (uint8_t)(2 + (n > 3 ? 6 - n : n)), 1);
		}
		break;
	case DamageDirection_Back:
		for(uint8_t n = 0; n < 7; n++)
		{
			Renderer_writePixelFast((uint8_t)(cx - 3 + n), (uint8_t)(DISPLAYHEIGHT - 3 - (n > 3 ? 6 - n : n)), 1);
		}
		break;
	case DamageDirection_Right:
		for(uint8_t n = 0; n < 7; n++)
		{
			Renderer_writePixelFast((uint8_t)(DISPLAYWIDTH - 3 - (n > 3 ? 6 - n : n)), (uint8_t)(cy - 3 + n), 1);
		}
		break;
	case DamageDirection_Left:
		for(uint8_t n = 0; n < 7; n++)
		{
			Renderer_writePixelFast((uint8_t)(2 + (n > 3 ? 6 - n : n)), (uint8_t)(cy - 3 + n), 1);
		}
		break;
	default:
		break;
	}
#else
	(void)direction;
#endif
}

void Renderer_drawDamage(Renderer* self){
	if(self->damageIndicator > 0)
	{
		self->damageIndicator --;
		for(uint8_t x = 0; x < DISPLAYWIDTH; x++)
		{
			Renderer_writePixelFast(x, 0, 1);
			Renderer_writePixelFast(x, DISPLAYHEIGHT - 1, 1);
		}
		drawVerticalSpan(0, 0, DISPLAYHEIGHT - 1, 1);
		drawVerticalSpan(DISPLAYWIDTH - 1, 0, DISPLAYHEIGHT - 1, 1);
		Renderer_drawDamageMarker(self->damageDirection);
	}
	else
	{
		self->damageDirection = DamageDirection_None;
	}
}
void Renderer_drawGlyphColour(Renderer* self, char glyph, uint8_t x, uint8_t y, uint8_t fg, uint8_t bg)
{
	const uint8_t* ptr = Data_font + glyph * FONT_GLYPH_BYTE_SIZE;

	uint8_t readMask = 1;
	uint8_t read = pgm_read_byte(ptr++);

	for(uint8_t i = 0; i < FONT_WIDTH; i++)
	{
		for(uint8_t j = 0; j < FONT_HEIGHT; j++)
		{
			uint8_t colour = (read & readMask) ? fg : bg;
			Renderer_writePixelFastClipped((int16_t)x + i, (int16_t)y + j, colour);
			readMask <<= 1;
			if(readMask == 0)
			{
				readMask = 1;
				read = pgm_read_byte(ptr++);
			}
		}
	}
	for(uint8_t j = 0; j < FONT_HEIGHT; j++)
	{
		Renderer_writePixelFastClipped((int16_t)x + FONT_WIDTH, (int16_t)y + j, bg);
	}
}

void Renderer_drawIntColour(Renderer* self, int8_t val, uint8_t x, uint8_t y, uint8_t fg, uint8_t bg)
{
	for(uint8_t i = 0; i < 3; i++)
	{
		uint8_t c = val % 10;
		if(val > 0 || i == 0)
		{
			Renderer_drawGlyphColour(self, c + '0' - FIRST_FONT_GLYPH, x, y, fg, bg);
		}
		else
		{
			Renderer_drawGlyphColour(self, ' ' - FIRST_FONT_GLYPH, x, y, fg, bg);
		}
		x -= FONT_WIDTH + 1;
		val = val / 10;
	}
}

/* The HUD occupies the top five bits of page 7. Other text keeps the general
 * clipped renderer, so this path needs no per-pixel clipping or variable shifts. */
static void Renderer_drawHudGlyph(Renderer* self, char glyph, uint8_t x, uint8_t fg, uint8_t bg)
{
#if defined(PLATFORM_UZEBOX_MODE23) && DISPLAYWIDTH == 128 && DISPLAYHEIGHT == 64 && WOLF3D_SBUFFER_WIDTH == 128 && WOLF3D_SBUFFER_X_OFFSET == 0 && WOLF3D_SBUFFER_Y_OFFSET == 0 && FONT_WIDTH == 3 && FONT_HEIGHT == 5 && FONT_GLYPH_BYTE_SIZE == 2 && !defined(WOLF3D_REFERENCE_HUD_FONT)
    (void)self;
    const uint8_t* ptr = Data_font + glyph*2;
    uint8_t low = pgm_read_byte(ptr), high = pgm_read_byte(ptr+1);
    uint8_t base = Renderer_physicalColour(bg) ? 0xf8 : 0;
    uint8_t ink = ((fg != 0) != (bg != 0)) ? 0xf8 : 0;
    uint8_t* dst = sBuffer + 896 + x;
    dst[0] = (dst[0] & 7) | (base ^ ((low << 3) & ink));
    dst[1] = (dst[1] & 7) | (base ^ (((low >> 2) | (high << 6)) & ink));
    dst[2] = (dst[2] & 7) | (base ^ ((high << 1) & ink));
    dst[3] = (dst[3] & 7) | base;
#else
    Renderer_drawGlyphColour(self, glyph, x, DISPLAYHEIGHT-FONT_HEIGHT, fg, bg);
#endif
}

static void Renderer_drawHudInt(Renderer* self, int8_t val, uint8_t x, uint8_t fg, uint8_t bg)
{
    for(uint8_t i = 0; i < 3; i++)
    {
        uint8_t c = val % 10;
        Renderer_drawHudGlyph(self, (val > 0 || i == 0) ? c+'0'-FIRST_FONT_GLYPH : ' '-FIRST_FONT_GLYPH, x, fg, bg);
        x -= FONT_WIDTH+1;
        val /= 10;
    }
}

static void Renderer_getHudHealthColours(Renderer* self, uint8_t* fg, uint8_t* bg)
{
	*fg = WOLF3D_FONT_FOREGROUND_COLOUR;
	*bg = WOLF3D_FONT_BACKGROUND_COLOUR;

	if(self->hudHealthFlash > 0)
	{
		if(self->hudHealthFlash & 2)
		{
			*fg = WOLF3D_FONT_BACKGROUND_COLOUR;
			*bg = WOLF3D_FONT_FOREGROUND_COLOUR;
		}
		self->hudHealthFlash--;
	}
}

static void Renderer_getHudAmmoColours(Renderer* self, uint8_t* fg, uint8_t* bg)
{
	*fg = WOLF3D_FONT_FOREGROUND_COLOUR;
	*bg = WOLF3D_FONT_BACKGROUND_COLOUR;

	if(self->hudAmmoFlash > 0)
	{
		if(self->hudAmmoFlash & 2)
		{
			*fg = WOLF3D_FONT_BACKGROUND_COLOUR;
			*bg = WOLF3D_FONT_FOREGROUND_COLOUR;
		}
		self->hudAmmoFlash--;
	}
}

void Renderer_drawHudHealth(Renderer* self)
{
	uint8_t healthFg;
	uint8_t healthBg;

	Renderer_getHudHealthColours(self, &healthFg, &healthBg);
	Renderer_drawHudGlyph(self, '+' - FIRST_FONT_GLYPH, 0, healthFg, healthBg);
	Renderer_drawHudInt(self, engine.player.hp, (FONT_WIDTH + 1) * 3, healthFg, healthBg);
}

static void Renderer_xorSightPixel(uint8_t x, uint8_t y)
{
    uint8_t sx = x + WOLF3D_SBUFFER_X_OFFSET;
    uint8_t sy = y + WOLF3D_SBUFFER_Y_OFFSET;
    sBuffer[(uint16_t)sx + ((uint16_t)(sy >> 3) * WOLF3D_SBUFFER_WIDTH)] ^=
        (uint8_t)(1u << (sy & 7));
}

void Renderer_drawHud(Renderer* self){
    /* Alternate rendered views, even while network simulation is waiting.
     * Only the nine cross pixels are inverted; there is no glyph background. */
    static uint8_t sightPhase;
    sightPhase ^= 1;
    if(sightPhase){
        for(int8_t offset = -2; offset <= 2; offset++){
            Renderer_xorSightPixel(HALF_DISPLAYWIDTH + offset, HALF_DISPLAYHEIGHT);
            if(offset)
                Renderer_xorSightPixel(HALF_DISPLAYWIDTH, HALF_DISPLAYHEIGHT + offset);
        }
    }
	uint8_t ammoFg;
	uint8_t ammoBg;

	Renderer_drawHudHealth(self);
	Renderer_getHudAmmoColours(self, &ammoFg, &ammoBg);
	Renderer_drawHudGlyph(self, '*' - FIRST_FONT_GLYPH, DISPLAYWIDTH - (FONT_WIDTH + 1) * 4, ammoFg, ammoBg);
	Renderer_drawHudInt(self, engine.player.weapon.ammo, DISPLAYWIDTH - (FONT_WIDTH + 1), ammoFg, ammoBg);
}

#if WOLF3D_MAP_PLAYER_ARROW
static void Renderer_drawLineClipped(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t colour)
{
	int16_t dx = mabs(x1 - x0);
	int16_t sx = x0 < x1 ? 1 : -1;
	int16_t dy = -mabs(y1 - y0);
	int16_t sy = y0 < y1 ? 1 : -1;
	int16_t err = dx + dy;

	for(;;)
	{
		Renderer_writePixelFastClipped(x0, y0, colour);
		if(x0 == x1 && y0 == y1)
		{
			break;
		}
		int16_t e2 = err << 1;
		if(e2 >= dy)
		{
			err += dy;
			x0 += sx;
		}
		if(e2 <= dx)
		{
			err += dx;
			y0 += sy;
		}
	}
}

static void Renderer_drawMapPlayerArrow(int16_t centerX, int16_t centerY, uint8_t scale)
{
	int16_t dirX = FixedMath_Cos(engine.player.direction);
	int16_t dirY = FixedMath_Sin(engine.player.direction);
	int16_t len = WOLF3D_MAP_ARROW_LEN_BASE + ((int16_t)scale * WOLF3D_MAP_ARROW_LEN_SCALE);
	int16_t wing = (int16_t)scale / WOLF3D_MAP_ARROW_WING_DIV;

	if(wing < WOLF3D_MAP_ARROW_WING_MIN)
	{
		wing = WOLF3D_MAP_ARROW_WING_MIN;
	}
	if(len > WOLF3D_MAP_ARROW_LEN_MAX)
	{
		len = WOLF3D_MAP_ARROW_LEN_MAX;
	}

	int16_t tipX = centerX + ((dirX * len) >> FIXED_SHIFT);
	int16_t tipY = centerY + ((dirY * len) >> FIXED_SHIFT);
	int16_t tailX = centerX - ((dirX * (len >> 1)) >> FIXED_SHIFT);
	int16_t tailY = centerY - ((dirY * (len >> 1)) >> FIXED_SHIFT);
	int16_t leftX = tailX + ((-dirY * wing) >> FIXED_SHIFT);
	int16_t leftY = tailY + (( dirX * wing) >> FIXED_SHIFT);
	int16_t rightX = tailX - ((-dirY * wing) >> FIXED_SHIFT);
	int16_t rightY = tailY - (( dirX * wing) >> FIXED_SHIFT);

	Renderer_drawLineClipped(tipX, tipY, leftX, leftY, WOLF3D_FONT_FOREGROUND_COLOUR);
	Renderer_drawLineClipped(tipX, tipY, rightX, rightY, WOLF3D_FONT_FOREGROUND_COLOUR);
}
#endif
void Renderer_drawMap(Renderer* self){
	(void)self;
	uint8_t scale = engine.mapZoom;
	uint8_t visibleX;
	uint8_t visibleZ;
	uint8_t mapX;
	uint8_t mapY;
	int8_t playerCellX = WORLD_TO_CELL(engine.player.x);
	int8_t playerCellZ = WORLD_TO_CELL(engine.player.z);
	int8_t startX;
	int8_t startZ;

	if(scale < WOLF3D_MAP_MIN_SCALE)
	{
		scale = WOLF3D_MAP_MIN_SCALE;
	}
	if(scale > WOLF3D_MAP_MAX_SCALE)
	{
		scale = WOLF3D_MAP_MAX_SCALE;
	}

#if WOLF3D_MAP_DEDICATED_SCREEN
	visibleX = DISPLAYWIDTH / scale;
	visibleZ = DISPLAYHEIGHT / scale;
	if(visibleX > MAP_SIZE)
	{
		visibleX = MAP_SIZE;
	}
	if(visibleZ > MAP_SIZE)
	{
		visibleZ = MAP_SIZE;
	}
	startX = playerCellX - (int8_t)(visibleX / 2);
	startZ = playerCellZ - (int8_t)(visibleZ / 2);
	if(startX < 0)
	{
		startX = 0;
	}
	if(startZ < 0)
	{
		startZ = 0;
	}
	if(startX > MAP_SIZE - visibleX)
	{
		startX = MAP_SIZE - visibleX;
	}
	if(startZ > MAP_SIZE - visibleZ)
	{
		startZ = MAP_SIZE - visibleZ;
	}
	mapX = (uint8_t)((DISPLAYWIDTH - (visibleX * scale)) / 2);
	mapY = (uint8_t)((DISPLAYHEIGHT - (visibleZ * scale)) / 2);
#else
	visibleX = MAP_BUFFER_SIZE;
	visibleZ = MAP_BUFFER_SIZE;
	startX = engine.map.bufferX;
	startZ = engine.map.bufferZ;
	mapX = WOLF3D_MAP_X;
	mapY = WOLF3D_MAP_Y;
#endif

	#if !WOLF3D_MAP_DEDICATED_SCREEN
	Renderer_fillRectFast(mapX, mapY, (uint8_t)(visibleX * scale), (uint8_t)(visibleZ * scale), WOLF3D_FONT_BACKGROUND_COLOUR);
#endif

	for(uint8_t z = 0; z < visibleZ; z++)
	{
		for(uint8_t x = 0; x < visibleX; x++)
		{
			int8_t cellX = startX + x;
			int8_t cellZ = startZ + z;
#if WOLF3D_MAP_DEDICATED_SCREEN
			uint8_t tile = Map_readRawTile(&engine.map, cellX, cellZ);
#else
			uint8_t tile = Map_getTile(&engine.map, cellX, cellZ);
#endif
#if WOLF3D_SEEN_WALL_BITSET && WOLF3D_MAP_ONLY_SEEN_WALLS
			if(!Map_isWallSeen(&engine.map, cellX, cellZ))
			{
				tile = Tile_Empty;
			}
			else if((tile >= Tile_FirstActor && tile <= Tile_LastActor) || (tile >= Tile_FirstItem && tile <= Tile_LastItem))
			{
				tile = Tile_Empty;
			}
#endif
			uint8_t colour = WOLF3D_FONT_BACKGROUND_COLOUR;

			if(tile >= Tile_FirstWall && tile <= Tile_LastWall)
			{
				colour = WOLF3D_FONT_FOREGROUND_COLOUR;
			}
			else if(tile >= Tile_FirstDoor && tile <= Tile_LastDoor)
			{
				colour = ((x ^ z) & 1) ? WOLF3D_FONT_FOREGROUND_COLOUR : WOLF3D_FONT_BACKGROUND_COLOUR;
			}
			else if(tile == Tile_SecretPushWall || (tile >= Tile_FirstBlockingDecoration && tile <= Tile_LastBlockingDecoration))
			{
				colour = ((x ^ z) & 1) ? WOLF3D_FONT_FOREGROUND_COLOUR : WOLF3D_FONT_BACKGROUND_COLOUR;
			}
			else if((tile >= Tile_FirstActor && tile <= Tile_LastActor) || (tile >= Tile_FirstItem && tile <= Tile_LastItem))
			{
				colour = ((x + z) & 1) ? WOLF3D_FONT_FOREGROUND_COLOUR : WOLF3D_FONT_BACKGROUND_COLOUR;
			}

			if(scale == 1)
			{
				Renderer_writePixelFast((uint8_t)(mapX + x), (uint8_t)(mapY + z), colour);
			}
			else
			{
				if(colour != WOLF3D_FONT_BACKGROUND_COLOUR)
				{
					Renderer_fillMapCellFast((uint8_t)(mapX + (x * scale)), (uint8_t)(mapY + (z * scale)), scale, colour);
				}
			}
		}
	}

	for(uint8_t id = 0; id < WORLD_MAX_DOORS; id++)
	{
		Door door;
		World_readDoor(id, &door);
		if(door.type != DoorType_None && door.x >= startX && door.z >= startZ && door.x < startX + visibleX && door.z < startZ + visibleZ)
		{
#if WOLF3D_SEEN_WALL_BITSET && WOLF3D_MAP_ONLY_SEEN_WALLS
			if(!Map_isWallSeen(&engine.map, door.x, door.z))
			{
				continue;
			}
#endif
			uint8_t x = (uint8_t)(door.x - startX);
			uint8_t z = (uint8_t)(door.z - startZ);
			uint8_t colour = ((x ^ z) & 1) ? WOLF3D_FONT_FOREGROUND_COLOUR : WOLF3D_FONT_BACKGROUND_COLOUR;
			if(scale == 1)
			{
				Renderer_writePixelFast((uint8_t)(mapX + x), (uint8_t)(mapY + z), colour);
			}
			else
			{
				if(colour != WOLF3D_FONT_BACKGROUND_COLOUR)
				{
					Renderer_fillMapCellFast((uint8_t)(mapX + (x * scale)), (uint8_t)(mapY + (z * scale)), scale, colour);
				}
			}
		}
	}

#if WOLF3D_MAP_SHOW_ACTORS
	for(uint8_t id = 0; id < WORLD_MAX_ACTORS; id++)
	{
		Actor actor;
		World_readActor(id, &actor);
		if(actor.type != ActorType_Empty && actor.hp > 0)
		{
			int8_t cellX = WORLD_TO_CELL(actor.x);
			int8_t cellZ = WORLD_TO_CELL(actor.z);
			if(cellX >= startX && cellZ >= startZ && cellX < startX + visibleX && cellZ < startZ + visibleZ)
			{
				uint8_t x = (uint8_t)(cellX - startX);
				uint8_t z = (uint8_t)(cellZ - startZ);
				if(scale == 1)
				{
					Renderer_writePixelFast((uint8_t)(mapX + x), (uint8_t)(mapY + z), WOLF3D_FONT_FOREGROUND_COLOUR);
				}
				else
				{
					Renderer_fillMapCellFast((uint8_t)(mapX + (x * scale)), (uint8_t)(mapY + (z * scale)), scale, WOLF3D_FONT_FOREGROUND_COLOUR);
					Renderer_writePixelFastClipped((int16_t)(mapX + (x * scale)) + 1, (int16_t)(mapY + (z * scale)) + 1, WOLF3D_FONT_BACKGROUND_COLOUR);
				}
			}
		}
	}
#endif

	if(playerCellX >= startX && playerCellZ >= startZ && playerCellX < startX + visibleX && playerCellZ < startZ + visibleZ)
	{
		int16_t localWorldX = engine.player.x - CELL_TO_WORLD(startX);
		int16_t localWorldZ = engine.player.z - CELL_TO_WORLD(startZ);
		int16_t screenX = (int16_t)mapX + ((localWorldX * scale) >> CELL_SIZE_SHIFT);
		int16_t screenY = (int16_t)mapY + ((localWorldZ * scale) >> CELL_SIZE_SHIFT);

#if WOLF3D_MAP_PLAYER_ARROW
		Renderer_drawMapPlayerArrow(screenX, screenY, scale);
#else
		Renderer_writePixelFastClipped(screenX, screenY, WOLF3D_FONT_FOREGROUND_COLOUR);
#endif
	}
}
static inline void Renderer_maskedWeaponPageWrite(uint8_t* dst, uint8_t mask, uint8_t logicalValue)
{
	if(mask == 0)
	{
		return;
	}

#if WOLF3D_MODE23_INVERT_OUTPUT
	logicalValue = (uint8_t)~logicalValue;
#endif
	logicalValue &= mask;

#if defined(__AVR__) && !defined(HOST_BUILD)
	{
		uint8_t current = *dst;
		__asm__ __volatile__(
			"com %[mask]\n\t"
			"and %[current], %[mask]\n\t"
			"or %[current], %[logicalValue]\n\t"
			: [current] "+r" (current), [mask] "+r" (mask)
			: [logicalValue] "r" (logicalValue)
		);
		*dst = current;
	}
#else
	*dst = (uint8_t)((*dst & (uint8_t)~mask) | logicalValue);
#endif
}

void Renderer_drawWeapon(Renderer* self){
	/* Hide the HUD weapon during the death turn/look-at-killer sequence.
	 * The camera is still rendering the world while hp == 0 before GameState_Dead,
	 * but the weapon should no longer be visible.
	 */
	if(engine.player.hp == 0)
	{
		return;
	}

	uint8_t frameIndex = engine.player.weapon.frame;
	const WeaponBlitFrame* frame = &Data_pistolWeaponBlit_frames[frameIndex > 3 ? 3 : frameIndex];
	uint16_t spriteAddr = WOLF_SPI_WEAPON_PISTOL_ADDR;

	switch(engine.player.weapon.type)
	{
	case WeaponType_Knife:
		frame = &Data_knifeWeaponBlit_frames[frameIndex > 3 ? 3 : frameIndex];
		spriteAddr = WOLF_SPI_WEAPON_KNIFE_ADDR;
		break;
	case WeaponType_MachineGun:
		frame = &Data_machinegunWeaponBlit_frames[frameIndex > 3 ? 3 : frameIndex];
		spriteAddr = WOLF_SPI_WEAPON_MACHINEGUN_ADDR;
		break;
	case WeaponType_ChainGun:
		frame = &Data_chaingunWeaponBlit_frames[frameIndex > 3 ? 3 : frameIndex];
		spriteAddr = WOLF_SPI_WEAPON_CHAINGUN_ADDR;
		break;
#if WOLF3D_ENABLE_PLAYER_ADVANCED_WEAPONS
	case WeaponType_RocketLauncher:
		frame = &Data_rocketWeaponBlit_frames[frameIndex > 3 ? 3 : frameIndex];
		spriteAddr = WOLF_SPI_WEAPON_ROCKET_ADDR;
		break;
	case WeaponType_Flamethrower:
		frame = &Data_flamethrowerWeaponBlit_frames[frameIndex > 3 ? 3 : frameIndex];
		spriteAddr = WOLF_SPI_WEAPON_FLAME_ADDR;
		break;
#endif
	case WeaponType_Pistol:
	default:
		break;
	}

	uint16_t offset = pgm_read_word(&frame->offset);
	uint8_t x = (uint8_t)(pgm_read_byte(&frame->x) + WOLF3D_SBUFFER_X_OFFSET);
	uint8_t page = (uint8_t)(pgm_read_byte(&frame->page) + (WOLF3D_SBUFFER_Y_OFFSET >> 3));
	uint8_t width = pgm_read_byte(&frame->width);
	uint8_t pageCount = pgm_read_byte(&frame->pageCount);

	uint16_t src = (uint16_t)(spriteAddr + offset);
    uint8_t pageBytes[16];
    for(uint8_t p = 0; p < pageCount; p++)
    {
        uint8_t* dst = &sBuffer[((uint16_t)(page + p) * WOLF3D_SBUFFER_WIDTH) + x];
        for(uint8_t col = 0; col < width;)
        {
            uint8_t count = width - col;
            if(count > sizeof(pageBytes)/2) count = sizeof(pageBytes)/2;
            WolfSpi_readEx(WOLF_SPI_USER_SECTION_RENDER_WEAPON_PAGE, WOLF_SPI_BANK_RESOURCE, src, pageBytes, count*2u);
            src += count*2u;
            for(uint8_t i=0; i<count; i++)
                Renderer_maskedWeaponPageWrite(&dst[col+i], pageBytes[2*i], pageBytes[2*i+1]);
            col += count;
        }
    }
}

static void Renderer_updateViewFromPlayer(Renderer* self, bool predict)
{
	Player view = engine.player;
	if(predict && WolfNetwork_getMode()==WolfNetworkMode_UzeNet)
		UzeNet_PredictView(&view);
	self->view.x = view.x;
	self->view.z = view.z;
	self->view.rotCos = FixedMath_Cos(-view.direction);
	self->view.rotSin = FixedMath_Sin(-view.direction);
	self->view.clipCos = FixedMath_Cos(-view.direction + DEGREES_90 / 2);
	self->view.clipSin = FixedMath_Sin(-view.direction + DEGREES_90 / 2);
	self->view.cellX = WORLD_TO_CELL(view.x);
	self->view.cellZ = WORLD_TO_CELL(view.z);
}

#if WOLF3D_SEEN_WALL_BITSET
void Renderer_updateSeenWalls(Renderer* self)
{
	Renderer_updateViewFromPlayer(self, false);
	for(int8_t z = engine.map.bufferZ; z < engine.map.bufferZ + MAP_BUFFER_SIZE; z++)
	{
		for(int8_t x = engine.map.bufferX; x < engine.map.bufferX + MAP_BUFFER_SIZE; x++)
		{
			uint8_t tile = Map_getTileFast(&engine.map, x, z);
			if(tile == 0)
			{
				continue;
			}
			if(Renderer_isFrustrumClipped(self, x, z))
			{
				continue;
			}
			if((tile >= Tile_FirstWall && tile <= Tile_LastWall)
			|| (tile >= Tile_FirstDoor && tile <= Tile_LastDoor)
			|| tile == Tile_SecretPushWall
			|| (tile >= Tile_FirstBlockingDecoration && tile <= Tile_LastBlockingDecoration))
			{
				Map_markSeenWall(&engine.map, x, z);
			}
		}
	}
}
#endif

void Renderer_drawFrame(Renderer* self){
#if WOLF3D_RENDER_BATCHING
    Map_beginRenderSnapshot();
#endif
	self->renderQueueHead = NULL_QUEUE_ITEM;
	for(int8_t n = 0; n < RENDER_QUEUE_CAPACITY; n++)
	{
		self->renderQueue[n].data = NULL;
		self->renderQueue[n].source = RENDER_SPRITE_SOURCE_FREE;
	}

	Renderer_updateViewFromPlayer(self, true);
	Renderer_initWBuffer(self);

#if !defined(DEFER_RENDER)
	Renderer_drawFloorAndCeiling(self);
#endif

	Renderer_drawBufferedCells(self);
	Renderer_drawDoors(self);
#if WOLF3D_RENDER_BATCHING
#if !WOLF3D_RAM_WALL_DESCRIPTORS
    /* Projection is finished. Commit before any pixel rasterization reuses
     * sBuffer. Columns with zero depth are ignored, so need no initialization. */
    for(uint16_t offset = 0; offset < DISPLAYWIDTH*2; offset += 64)
        WolfSpi_write(WOLF_SPI_BANK_LEVEL, WOLF_SPI_WALL_COLUMNS_ADDR + offset,
                      sBuffer + 256 + offset, 64);
#endif
    Map_endRenderSnapshot();
#endif

	for(uint8_t n = 0; n < engine.world.renderActorCount; n++)
	{
		Actor actor;
		World_readActor(engine.world.renderActorIds[n], &actor);
		if(actor.type != ActorType_Empty && !actor.flags.frozen)
		{
			Actor_draw(&actor);
		}
	}

	for(uint8_t n = 0; n < engine.world.activeItemCount; n++)
	{
		Item item;
		World_readItem(engine.world.activeItemIds[n], &item);
		if(item.type != 0)
		{
			int16_t x = CELL_TO_WORLD(item.x) + CELL_SIZE / 2, z = CELL_TO_WORLD(item.z) + CELL_SIZE / 2;
			Renderer_queueSpriteSpiScaled(self, &Data_itemSprites_frames[(item.type - Tile_FirstItem)], WOLF_SPI_BANK_RESOURCE, WOLF_SPI_ITEMS_ADDR, x, z, CELL_SIZE);
		}
	}

	if(engine.playerCount > 1 && engine.remotePlayerActive && engine.remotePlayer.hp > 0)
	{
		uint8_t playerFrame = Renderer_playerDirectionalFrame(&engine.remotePlayer, &engine.player);
		Renderer_queueActorSpriteSpiScaled(self, &Data_playerSprite_frames[playerFrame], WOLF_SPI_BANK_RESOURCE, WOLF_SPI_PLAYER_SPRITE_ADDR, engine.remotePlayer.x, engine.remotePlayer.z, CELL_SIZE, true);
	}
#if WOLF3D_ENABLE_PROJECTILES
	Projectile_drawAll(self);
#endif
	
#if 0
	int fill1 = 0;
	int fill2 = 0;
	for(int i = engine.map.bufferX; i < engine.map.bufferX + MAP_BUFFER_SIZE; i++)
	{
		for(int j = engine.map.bufferZ; j < engine.map.bufferZ + MAP_BUFFER_SIZE; j++)
		{
			uint8_t tile = Map_getTile(&engine.map, i, j);
			uint8_t colour = 1;

			if(!((self->view.clipCos * (i - self->view.cellX) - self->view.clipSin * (j - self->view.cellZ)) <= 0))
				fill1 ++;
			if(!Renderer_isFrustrumClipped(self, i, j))
				fill2 ++;
			if(tile >= Tile_FirstWall && tile <= Tile_LastWall)
			{
				colour = 0;
				if((self->view.clipCos * (i - self->view.cellX) - self->view.clipSin * (j - self->view.cellZ)) <= 0)
					colour = 1;
				colour = Renderer_isFrustrumClipped(self, i, j) ? 1 : 0;
			}
			drawPixel(i - engine.map.bufferX, j - engine.map.bufferZ, colour);
		}
	}
	WARNING("Old: %d\tNew: %d\t Diff=%f\n", fill1, fill2, (float)fill2 / (float)fill1);
	drawPixel(self->view.cellX - engine.map.bufferX, self->view.cellZ - engine.map.bufferZ, 0);

#endif

#if !defined(DEFER_RENDER)
	for(uint8_t item = self->renderQueueHead; item != NULL_QUEUE_ITEM; item = self->renderQueue[item].next)
	{
		Renderer_drawQueuedSprite(self, item);
	}

	Renderer_drawWeapon(self);
	Renderer_drawDamage(self);

	if(engine.mapVisible)
	{
		Renderer_drawMap(self);
		Renderer_drawHudHealth(self);
	}
	else
	{
		Renderer_drawHud(self);
	}
	//Renderer_drawString(self, PSTR("*99"), DISPLAYWIDTH - (FONT_WIDTH + 1) * 3, DISPLAYHEIGHT - FONT_HEIGHT);
	/*int y = 4;
	Renderer_drawString(self, PSTR("* CAN I PLAY, DADDY?"), 0, y); y += FONT_HEIGHT + 1;
	Renderer_drawString(self, PSTR("  DON'T HURT ME!"), 0, y); y += FONT_HEIGHT + 1;
	Renderer_drawString(self, PSTR("  BRING 'EM ON!"), 0, y); y += FONT_HEIGHT + 1;
	Renderer_drawString(self, PSTR("  I AM DEATH"), 0, y); y += FONT_HEIGHT + 1;
	Renderer_drawString(self, PSTR("       INCARNATE!"), 0, y); y += FONT_HEIGHT + 1;*/
#endif
}

#ifdef DEFER_RENDER
void Renderer_drawDeferredFrame(Renderer* self){
#if WOLF3D_MAP_DEDICATED_SCREEN
	if(engine.mapVisible)
	{
		return;
	}
#endif
	/*
	 * Restore the original Arduboy-style background pass for deferred rendering.
	 * The previous Uzebox path only cleared the open space above/below wall
	 * strips, which made both ceiling and floor flat black.  The original
	 * renderer draws a clear ceiling and a checker/stippled floor first, then
	 * draws wall strips on top.
	 */
	Platform_fillDeferredBackground();
    WOLF_PROFILE_MARK(background_end);

#if WOLF3D_RAM_WALL_DESCRIPTORS
    /* Both descriptor planes share their x coordinate with the pixels that
     * overwrite them. Read first, restore background, then draw only this x. */
    for(uint8_t x = 0; x < DISPLAYWIDTH; x++)
    {
        if((x & 7u) == 0) WolfMusic_serviceFrame();
        uint8_t u = sBuffer[256 + x], texture = sBuffer[384 + x];
        uint8_t background = Platform_ceilingPageByte(x);
        sBuffer[256 + x] = background;
        sBuffer[384 + x] = background;
        if(self->wbuffer[x])
            Renderer_drawStrip(self, x, self->wbuffer[x], u, texture);
    }
#elif WOLF3D_RENDER_BATCHING
    uint8_t descriptors[16];
#if WOLF3D_FAST_DEFERRED_WALL_BOUNDS
    uint8_t first = self->wallFirstX, last = self->wallLastX;
#else
    uint8_t first = 0, last = DISPLAYWIDTH-1;
#endif
    for(uint8_t x = first; x < DISPLAYWIDTH && x <= last; )
    {
        uint8_t count = last - x + 1;
        if(count > 8) count = 8;
        WolfSpi_read(WOLF_SPI_BANK_LEVEL, WOLF_SPI_WALL_COLUMNS_ADDR + (uint16_t)x*2,
                     descriptors, (uint16_t)count*2);
        for(uint8_t i = 0; i < count; i++, x++)
            if(self->wbuffer[x])
                Renderer_drawStrip(self, x, self->wbuffer[x], descriptors[i*2], descriptors[i*2+1]);
    }
#else
#if WOLF3D_FAST_DEFERRED_WALL_BOUNDS
	if(self->wallFirstX < DISPLAYWIDTH)
	{
		for(uint8_t x = self->wallFirstX; x <= self->wallLastX; x++)
		{
			if(self->wbuffer[x] != 0)
			{
				uint8_t descriptor[2];
				WolfSpi_read(WOLF_SPI_BANK_LEVEL, WOLF_SPI_WALL_COLUMNS_ADDR + (uint16_t)x*2, descriptor, 2);
				Renderer_drawStrip(self, x, self->wbuffer[x], descriptor[0], descriptor[1]);
			}
		}
	}
#else
	for(uint8_t x = 0; x < DISPLAYWIDTH; x++)
	{
		if(self->wbuffer[x] != 0)
		{
			uint8_t descriptor[2];
				WolfSpi_read(WOLF_SPI_BANK_LEVEL, WOLF_SPI_WALL_COLUMNS_ADDR + (uint16_t)x*2, descriptor, 2);
				Renderer_drawStrip(self, x, self->wbuffer[x], descriptor[0], descriptor[1]);
		}
	}
#endif

#endif

    WOLF_PROFILE_MARK(walls_end);
	for(uint8_t item = self->renderQueueHead; item != NULL_QUEUE_ITEM; item = self->renderQueue[item].next)
	{
		Renderer_drawQueuedSprite(self, item);
	}

    WOLF_PROFILE_MARK(sprites_end);
	Renderer_drawWeapon(self);
    WOLF_PROFILE_MARK(weapon_end);
	Renderer_drawDamage(self);
	if(engine.mapVisible)
	{
		Renderer_drawMap(self);
		Renderer_drawHudHealth(self);
	}
	else
	{
		Renderer_drawHud(self);
	}
}
#endif
/* Keep the bit selector in flash; visibility tests run for every candidate
 * cell, including empty cells that never reach the frustum or wall code. */
#if WOLF3D_RENDER_BATCHING && !defined(WOLF3D_REFERENCE_VISIBILITY_BITS)
static const uint8_t Renderer_visibilityBits[8] PROGMEM = {1,2,4,8,16,32,64,128};
#endif
static uint8_t Renderer_potentiallyVisible(int8_t x, int8_t z)
{
#if WOLF3D_RENDER_BATCHING
#if !defined(WOLF3D_REFERENCE_VISIBILITY_BITS)
    uint16_t row;
#if defined(__AVR__) && !defined(HOST_BUILD)
    uint8_t stride = 8;
    __asm__(
        "mul %[z], %[stride]\n\t"
        "mov %A[row], r0\n\t"
        "mov %B[row], r1\n\t"
        "clr __zero_reg__\n\t"
        : [row] "=&r" (row)
        : [z] "r" ((uint8_t)z), [stride] "r" (stride)
        : "r0", "r1", "cc"
    );
#else
    row = (uint16_t)(uint8_t)z * 8;
#endif
    return sBuffer[512 + row + ((uint8_t)x>>3)]
        & pgm_read_byte(Renderer_visibilityBits + (x&7));
#else
    return sBuffer[512 + (uint16_t)(uint8_t)z*8 + ((uint8_t)x>>3)] & (1u << (x&7));
#endif
#else
    return 1;
#endif
}
static void Renderer_drawTileCell(Renderer* self, int8_t cellX, int8_t cellZ, uint8_t tile);
void Renderer_drawBufferedCells(Renderer* self){
	int8_t xd, zd;
	int8_t x1, z1, x2, z2;

	if(self->view.rotCos > 0)
	{
		x1 = engine.map.bufferX;
		x2 = x1 + MAP_BUFFER_SIZE;
		xd = 1;
	}
	else
	{
		x2 = engine.map.bufferX - 1;
		x1 = x2 + MAP_BUFFER_SIZE;
		xd = -1;
	}
	if(self->view.rotSin < 0)
	{
		z1 = engine.map.bufferZ;
		z2 = z1 + MAP_BUFFER_SIZE;
		zd = 1;
	}
	else
	{
		z2 = engine.map.bufferZ - 1;
		z1 = z2 + MAP_BUFFER_SIZE;
		zd = -1;
	}

	if(mabs(self->view.rotCos) < mabs(self->view.rotSin))
	{
		for(int8_t z = z1; z != z2; z += zd)
		{
#if WOLF3D_RENDER_BATCHING
            WolfMusic_serviceFrame();
#endif
			for(int8_t x = x1; x != x2; x+= xd)
			{
				Renderer_drawCell(self, x, z);
			}
		}
	}
	else
	{
		for(int8_t x = x1; x != x2; x+= xd)
		{
#if WOLF3D_RENDER_BATCHING
            WolfMusic_serviceFrame();
#endif
			for(int8_t z = z1; z != z2; z += zd)
			{
				Renderer_drawCell(self, x, z);
			}
		}
	}
#if WOLF3D_RENDER_BATCHING
    /* Extend the cached 16x16 window to 24x24. PVS bits occupy the remaining
     * draw-buffer scratch; far tile chunks reuse the idle map stream buffer. */
    int8_t left = max(0, engine.map.bufferX - 4);
    int8_t right = min(MAP_SIZE, engine.map.bufferX + MAP_BUFFER_SIZE + 4);
    int8_t top = max(0, engine.map.bufferZ - 4);
    int8_t bottom = min(MAP_SIZE, engine.map.bufferZ + MAP_BUFFER_SIZE + 4);
    uint8_t minimumWall = 255;
    for(uint8_t x = 0; x < DISPLAYWIDTH; ++x)
        if(self->wbuffer[x] < minimumWall) minimumWall = self->wbuffer[x];
    /* A far cell cannot beat the nearest-pass depth at ANY column once its
     * closest corner is behind this plane. Two cell widths conservatively
     * cover both rotated corner offsets and integer projection rounding. */
    int16_t farDepth = minimumWall ?
        (FixedMath_height(minimumWall) + CELL_SIZE*2)*4 : 32767;
    for(int8_t z = top; z < bottom; ++z)
    {
        WolfMusic_serviceFrame();
        int8_t loaded = -1;
        uint8_t* row = engine.map.m_streamBuffer;
        int16_t depth = ((int32_t)self->view.rotCos * (CELL_TO_WORLD(left)-self->view.x)
            - (int32_t)self->view.rotSin * (CELL_TO_WORLD(z)-self->view.z)) / 32;
        for(int8_t x = left; x < right; ++x)
        {
            int16_t cellDepth = depth;
            depth += self->view.rotCos;
            if(cellDepth > farDepth) continue;
            if(x >= engine.map.bufferX && x < engine.map.bufferX + MAP_BUFFER_SIZE
                && z >= engine.map.bufferZ && z < engine.map.bufferZ + MAP_BUFFER_SIZE) continue;
            if(!Renderer_potentiallyVisible(x, z)) continue;
            if(loaded < 0 || x >= loaded + 16)
            {
                loaded = x;
                Map_streamData(&engine.map, row, MapRead_Horizontal, x, z, min(16, right-x));
            }
            Renderer_drawTileCell(self, x, z, row[(uint8_t)(x-loaded)*2]);
        }
    }
#endif

}
void Renderer_initWBuffer(Renderer* self){
	memset(self->wbuffer, 0, sizeof(self->wbuffer));
#ifdef DEFER_RENDER
#if WOLF3D_FAST_DEFERRED_WALL_BOUNDS
	self->wallFirstX = DISPLAYWIDTH;
	self->wallLastX = 0;
#endif
#endif
}

#if defined(PLATFORM_GAMEBUINO)
extern uint8_t _displayBuffer[];
void Renderer_drawFloorAndCeiling(Renderer* self){
	memset(_displayBuffer, 0x00, 3*84);
	for (int y=3, ofs=3*84; y<6; y++)
	{
		for (int8_t x=0; x<84; x+=2)
		{
			_displayBuffer[ofs++] = 0x55;
			_displayBuffer[ofs++] = 0x00;
		}
	}
}
#else
void Renderer_drawFloorAndCeiling(Renderer* self){
	(void)self;

#if defined(PLATFORM_UZEBOX_MODE23)
	Platform_fillOriginalArduboyBackground();
#else
	for(uint8_t x = 0; x < DISPLAYWIDTH; x++)
	{
		for(uint8_t y = 0; y < DISPLAYHEIGHT; y++)
		{
			if(y < HALF_DISPLAYHEIGHT || ((x & y) & 1) == 0)
			{
				clearPixel(x, y);
			}
			else
			{
				setPixel(x, y);
			}
		}
	}
#endif
}
#endif

#if defined(PLATFORM_GAMEBUINO)
extern Gamebuino gb;
#endif
void Renderer_drawCell(Renderer* self, int8_t cellX, int8_t cellZ){
    if(Renderer_potentiallyVisible(cellX, cellZ))
        Renderer_drawTileCell(self, cellX, cellZ, Map_getTileFast(&engine.map, cellX, cellZ));
}
static void Renderer_drawTileCell(Renderer* self, int8_t cellX, int8_t cellZ, uint8_t tile){
#if defined(PLATFORM_GAMEBUINO)
	// HACK: Keep calling update so that sound doesn't slow down. Ugh..
	;
#endif
	/* Most streamed cells are empty.  Read the 16x16 RAM tile cache first so
	 * empty cells avoid the two fixed-point frustum multiplies. */
	if(tile == 0)
		return;

#if WOLF3D_FAST_TILE_FIRST_RENDER
	if(Renderer_isFrustrumClipped(self, cellX, cellZ))
		return;
#else
	if(Renderer_isFrustrumClipped(self, cellX, cellZ))
		return;
#endif

#if WOLF3D_SEEN_WALL_BITSET
	if((tile >= Tile_FirstWall && tile <= Tile_LastWall)
	|| (tile >= Tile_FirstDoor && tile <= Tile_LastDoor)
	|| tile == Tile_SecretPushWall
	|| (tile >= Tile_FirstBlockingDecoration && tile <= Tile_LastBlockingDecoration))
	{
		Map_markSeenWall(&engine.map, cellX, cellZ);
	}
#endif

	int16_t worldX = CELL_TO_WORLD(cellX);
	int16_t worldZ = CELL_TO_WORLD(cellZ);
	
	if(tile >= Tile_FirstDecoration && tile <= Tile_LastDecoration)
	{
		Renderer_queueSpriteSpiScaled(self, &Data_decorations_frames[tile - Tile_FirstDecoration], WOLF_SPI_BANK_RESOURCE, WOLF_SPI_DECORATIONS_ADDR, worldX + CELL_SIZE / 2, worldZ + CELL_SIZE / 2, CELL_SIZE);
		return;
	}
	if(tile >= Tile_FirstBlockingDecoration && tile <= Tile_LastBlockingDecoration)
	{
		Renderer_queueSpriteSpiScaled(self, &Data_blockingDecorations_frames[tile - Tile_FirstBlockingDecoration], WOLF_SPI_BANK_RESOURCE, WOLF_SPI_BLOCKING_ADDR, worldX + CELL_SIZE / 2, worldZ + CELL_SIZE / 2, CELL_SIZE);
		return;
	}

	if(tile >= Tile_FirstWall && tile <= Tile_LastWall)
	{
		uint8_t textureId = tile - Tile_FirstWall; //Map_getTextureId(&engine.map, cellX, cellZ);

		if (self->view.z < worldZ)
		{
			if (self->view.x > worldX)
			{
				// north west quadrant
				if (self->view.z < worldZ)
				{
					Renderer_drawVisibleWallSide(self, cellX, cellZ - 1, worldX, worldZ, worldX + CELL_SIZE, worldZ, textureId);  // south wall
				}
				if (self->view.x > worldX + CELL_SIZE)
				{
					Renderer_drawVisibleWallSide(self, cellX + 1, cellZ, worldX + CELL_SIZE, worldZ, worldX + CELL_SIZE, worldZ + CELL_SIZE, textureId);  // east wall
				}
			}
			else
			{
				// north east quadrant
				if (self->view.z < worldZ)
				{
					Renderer_drawVisibleWallSide(self, cellX, cellZ - 1, worldX, worldZ, worldX + CELL_SIZE, worldZ, textureId);  // south wall
				}
				if (self->view.x < worldX)
				{
					Renderer_drawVisibleWallSide(self, cellX - 1, cellZ, worldX, worldZ + CELL_SIZE, worldX, worldZ, textureId);  // west wall
				}
			}
		}
		else
		{
			if (self->view.x > worldX)
			{
				// south west quadrant
				if (self->view.z > worldZ + CELL_SIZE)
				{
					Renderer_drawVisibleWallSide(self, cellX, cellZ + 1, worldX + CELL_SIZE, worldZ + CELL_SIZE, worldX, worldZ + CELL_SIZE, textureId);  // north wall
				}
				if (self->view.x > worldX + CELL_SIZE)
				{
					Renderer_drawVisibleWallSide(self, cellX + 1, cellZ, worldX + CELL_SIZE, worldZ, worldX + CELL_SIZE, worldZ + CELL_SIZE, textureId);  // east wall
				}
			}
			else
			{
				// south east quadrant
				if (self->view.z > worldZ + CELL_SIZE)
				{
					Renderer_drawVisibleWallSide(self, cellX, cellZ + 1, worldX + CELL_SIZE, worldZ + CELL_SIZE, worldX, worldZ + CELL_SIZE, textureId);  // north wall
				}
				if (self->view.x < worldX)
				{
					Renderer_drawVisibleWallSide(self, cellX - 1, cellZ, worldX, worldZ + CELL_SIZE, worldX, worldZ, textureId);  // west wall
				}
			}
		}
	}
}

#define FORCE_WALL_STRIP_EDGES WOLF3D_FORCE_WALL_STRIP_EDGES

#if WOLF3D_FAST_UNPACKED_WALL_TEXTURES && WOLF3D_FAST_WALL_V_LOOKUP
void Renderer_drawStrip(Renderer* self, int16_t x, int16_t w, int8_t u, uint8_t textureId)
{
	(void)self;

	if(w <= 0 || x < 0 || x >= DISPLAYWIDTH)
	{
		return;
	}
	uint8_t verticalWall = (uint8_t)((textureId & WOLF3D_WALL_VERTICAL_FLAG) != 0);
	textureId &= WOLF3D_WALL_TEXTURE_MASK;
	if(w > 255)
	{
		w = 255;
	}
	if(textureId >= DATA_WALL_TEXTURE_COUNT)
	{
		textureId = 0;
	}
	if(u < 0)
	{
		u = 0;
	}
	else if(u >= TEXTURE_SIZE)
	{
		u = TEXTURE_SIZE - 1;
	}

	int16_t halfW = w >> 1;
	int16_t y1 = HALF_DISPLAYHEIGHT - halfW;
	int16_t y2 = HALF_DISPLAYHEIGHT + halfW;
	int16_t yEnd;

#if FORCE_WALL_STRIP_EDGES
	yEnd = y2 - 1;
#else
	yEnd = y2;
#endif

	if(yEnd >= 0 && y1 < DISPLAYHEIGHT)
	{
		if(y1 < 0)
		{
			y1 = 0;
		}
		if(yEnd >= DISPLAYHEIGHT)
		{
			yEnd = DISPLAYHEIGHT - 1;
		}

		const uint8_t* vRow = Data_wallVLookup + (((uint16_t)(uint8_t)w) << 6);
		const uint8_t* texColumn = Data_wallTextureTexels + (((uint16_t)textureId) << 8) + (((uint16_t)(uint8_t)u) << 4);

#if defined(PLATFORM_UZEBOX_MODE23) && WOLF3D_FAST_WALL_PAGE_BLIT
		{
			uint8_t sx = (uint8_t)((uint8_t)x + WOLF3D_SBUFFER_X_OFFSET);
			uint8_t xParity = (uint8_t)x & 1;
			uint8_t yy = (uint8_t)y1;
			uint8_t yyEnd = (uint8_t)yEnd;

			while(yy <= yyEnd)
			{
				uint8_t sy = (uint8_t)(yy + WOLF3D_SBUFFER_Y_OFFSET);
				uint8_t page = (uint8_t)(sy >> 3);
				uint8_t writeMask = 0;
				uint8_t valueMask = 0;
				uint8_t pageEnd = (uint8_t)((((uint16_t)page << 3) + 7u) - WOLF3D_SBUFFER_Y_OFFSET);

				if(pageEnd > yyEnd)
				{
					pageEnd = yyEnd;
				}

				for(;;)
				{
					uint8_t bit = (uint8_t)(1u << (((uint8_t)(yy + WOLF3D_SBUFFER_Y_OFFSET)) & 7));
					uint8_t v = pgm_read_byte(vRow + yy);
					uint8_t texData = pgm_read_byte(texColumn + v);
					uint8_t physicalColour = Renderer_wallTexPhysicalFast(xParity, (uint8_t)(yy & 1), texData, verticalWall);

					writeMask |= bit;
					if(physicalColour)
					{
						valueMask |= bit;
					}

					if(yy == pageEnd)
					{
						break;
					}
					yy++;
				}

				Renderer_mergePageByte(&sBuffer[(uint16_t)sx + ((uint16_t)page * WOLF3D_SBUFFER_WIDTH)], writeMask, valueMask);
				if(yy == yyEnd)
				{
					break;
				}
				yy++;
			}
		}
#elif defined(PLATFORM_UZEBOX_MODE23) && WOLF3D_FAST_COLUMN_PIXEL_WRITER
		{
			uint8_t sx = (uint8_t)((uint8_t)x + WOLF3D_SBUFFER_X_OFFSET);
			uint8_t sy = (uint8_t)((uint8_t)y1 + WOLF3D_SBUFFER_Y_OFFSET);
			uint8_t* dst = &sBuffer[(uint16_t)sx + (((uint16_t)sy >> 3) * WOLF3D_SBUFFER_WIDTH)];
			uint8_t mask = (uint8_t)(1u << (sy & 7));
			uint8_t xParity = (uint8_t)x & 1;
			uint8_t yParity = (uint8_t)y1 & 1;

			uint8_t yy = (uint8_t)y1;
			uint8_t yyEnd = (uint8_t)yEnd;
			for(;;)
			{
				uint8_t v = pgm_read_byte(vRow + yy);
				uint8_t texData = pgm_read_byte(texColumn + v);
				uint8_t colour = Renderer_wallTexColourFast(xParity, yParity, texData, verticalWall);

				Renderer_writeColumnPixelPtrFast(&dst, &mask, colour);
				if(yy == yyEnd)
				{
					break;
				}
				yy++;
				yParity ^= 1;
			}
		}
#else
		uint8_t yy = (uint8_t)y1;
		uint8_t yyEnd = (uint8_t)yEnd;
		for(;;)
		{
			uint8_t v = pgm_read_byte(vRow + yy);
			uint8_t texData = pgm_read_byte(texColumn + v);
			Renderer_writeWallTexPixelFast((uint8_t)x, yy, texData, verticalWall);
			if(yy == yyEnd)
			{
				break;
			}
			yy++;
		}
#endif
	}

#if FORCE_WALL_STRIP_EDGES
	if(y2 >= 0 && y2 < DISPLAYHEIGHT)
	{
		Renderer_writePixelFast((uint8_t)x, (uint8_t)y2, 1);
	}
#endif
}
#elif defined(PLATFORM_UZEBOX_MODE23) && WOLF3D_FAST_PACKED_WALL_SPANS
#if WOLF3D_FAST_WALL_COLOUR_LUT && !defined(WOLF3D_REFERENCE_WALL_PATTERNS)
#include "WallPatterns.h"
#endif
#if defined(__AVR__) && !defined(HOST_BUILD) && WOLF3D_FAST_WALL_COLOUR_LUT && !defined(WOLF3D_REFERENCE_WALL_PATTERNS) && !defined(WOLF3D_REFERENCE_C_WALL_STRIP) && WOLF3D_SBUFFER_WIDTH == 128 && DISPLAYHEIGHT < 256
#define WOLF3D_ASM_PACKED_WALLS 1
void WolfWall_drawPacked(uint8_t* dst, const uint8_t* source, const uint8_t* patterns,
                        uint8_t width, uint8_t shift, uint8_t count, int16_t error);
#else
#define WOLF3D_ASM_PACKED_WALLS 0
#endif
/* One alternating physical byte per texel run. The normal packed-wall path
 * selects the finished pattern directly from its compact table. */
#if !WOLF3D_ASM_PACKED_WALLS
static uint8_t Renderer_wallPattern(uint8_t texel, uint8_t xParity, uint8_t side)
{
#if WOLF3D_FAST_WALL_COLOUR_LUT && !defined(WOLF3D_REFERENCE_WALL_PATTERNS)
    return Renderer_wallPatternLut[(side << 3) | (texel << 1) | xParity];
#else
    uint8_t even = Renderer_wallTexPhysicalFast(xParity, 0, texel, side);
    uint8_t odd = Renderer_wallTexPhysicalFast(xParity, 1, texel, side);
#if WOLF3D_SBUFFER_Y_OFFSET & 1
    return (even ? 0xaa : 0) | (odd ? 0x55 : 0);
#else
    return (even ? 0x55 : 0) | (odd ? 0xaa : 0);
#endif
#endif
}
#endif

#if defined(__AVR__) && !defined(HOST_BUILD) && !defined(WOLF3D_REFERENCE_INLINE_STRIP) && (!WOLF3D_ASM_PACKED_WALLS || defined(WOLF3D_ISOLATE_WALL_STRIP))
/* The C raster loop needs isolated register lifetimes. The assembly worker
 * already provides that boundary, so let LTO inline its small setup wrapper. */
__attribute__((noinline))
#endif
void Renderer_drawStrip(Renderer* self, int16_t x, int16_t w, int8_t u, uint8_t textureId)
{
    (void)self;
    if(w <= 0 || x < 0 || x >= DISPLAYWIDTH) return;
    uint8_t side = (textureId & WOLF3D_WALL_VERTICAL_FLAG) != 0;
    textureId &= WOLF3D_WALL_TEXTURE_MASK;
    int16_t half = w >> 1;
    int16_t first = HALF_DISPLAYHEIGHT - half;
    int16_t bottom = HALF_DISPLAYHEIGHT + half;
    int16_t last = bottom - (FORCE_WALL_STRIP_EDGES ? 1 : 0);
    int16_t error = half;
    const uint8_t *source = Data_wallTextures + u*TEXTURE_STRIDE + textureId*(TEXTURE_STRIDE*TEXTURE_SIZE);
#if !WOLF3D_ASM_PACKED_WALLS
    uint8_t packed = pgm_read_byte(source++);
    uint8_t texel = packed & 3;
    packed >>= 2;
    uint8_t left = 3;
#endif
    if(first < 0)
    {
        /* Skip the hidden rows in one subtraction. Texture advances remain
         * exactly the original integer error-accumulator sequence. */
        error += first * 15;
        first = 0;
#if !WOLF3D_ASM_PACKED_WALLS
        while(error < 0)
        {
            if(!left) { packed = pgm_read_byte(source++); left = 4; }
            texel = packed & 3; packed >>= 2; --left;
            error += w;
        }
#endif
    }
    if(last >= DISPLAYHEIGHT) last = DISPLAYHEIGHT-1;
    if(first <= last)
    {
#if WOLF3D_ASM_PACKED_WALLS
        uint8_t sy = first + WOLF3D_SBUFFER_Y_OFFSET;
        WolfWall_drawPacked(sBuffer + x + WOLF3D_SBUFFER_X_OFFSET + (uint16_t)(sy >> 3)*WOLF3D_SBUFFER_WIDTH,
                            source, Renderer_wallPatternLut + (side << 3) + (x & 1),
                            (uint8_t)w, sy & 7, (uint8_t)(last-first+1), error);
#else
        static const uint8_t lowMask[9] = {0,1,3,7,15,31,63,127,255};
        uint8_t sy = first + WOLF3D_SBUFFER_Y_OFFSET;
        uint8_t shift = sy & 7;
        uint8_t mask = 0, value = 0;
        uint8_t *dst = sBuffer + x + WOLF3D_SBUFFER_X_OFFSET + (uint16_t)(sy >> 3)*WOLF3D_SBUFFER_WIDTH;
        uint8_t remaining = last-first+1;
        while(remaining)
        {
            uint8_t pattern = Renderer_wallPattern(texel, x & 1, side);
            /* Exact floor(error/15) for error in [0,254], with an 8x8
             * multiply instead of AVR's software division. Heights in the
             * depth buffer are clamped to 255 before reaching this path. */
            uint8_t run = (((uint16_t)(uint8_t)error * 137u) >> 11) + 1;
            if(run > remaining) run = remaining;
            remaining -= run;
            error -= (int16_t)run * 15;
            while(run)
            {
                uint8_t count = 8-shift;
                if(count > run) count = run;
                uint8_t bits = lowMask[count] << shift;
                mask |= bits;
                value |= pattern & bits;
                shift += count;
                run -= count;
                if(shift == 8 || (!run && !remaining))
                {
                    Renderer_mergePageByte(dst, mask, value);
                    if(!remaining && !run) break;
                    dst += WOLF3D_SBUFFER_WIDTH;
                    mask = value = shift = 0;
                }
            }
            if(!remaining) break;
            do {
                if(!left) { packed = pgm_read_byte(source++); left = 4; }
                texel = packed & 3; packed >>= 2; --left;
                error += w;
            } while(error < 0);
        }
#endif
    }
#if FORCE_WALL_STRIP_EDGES
    if(bottom >= 0 && bottom < DISPLAYHEIGHT) Renderer_writePixelFast(x, bottom, 1);
#endif
}
#else
void Renderer_drawStrip(Renderer* self, int16_t x, int16_t w, int8_t u, uint8_t textureId)
{
	(void)self;

	if(w <= 0 || x < 0 || x >= DISPLAYWIDTH)
	{
		return;
	}
	uint8_t verticalWall = (uint8_t)((textureId & WOLF3D_WALL_VERTICAL_FLAG) != 0);
	textureId &= WOLF3D_WALL_TEXTURE_MASK;

	int16_t halfW = w >> 1;
	int16_t y1 = HALF_DISPLAYHEIGHT - halfW;
	int16_t y2 = HALF_DISPLAYHEIGHT + halfW;
	int16_t yEnd;
	int16_t verror = halfW;

#if FORCE_WALL_STRIP_EDGES
	yEnd = y2 - 1;
#else
	yEnd = y2;
#endif

	BitPairReader textureReader;
	BitPairReader_init(&textureReader, Data_wallTextures + u * TEXTURE_STRIDE + textureId * (TEXTURE_STRIDE * TEXTURE_SIZE), 0);
	uint8_t texData = BitPairReader_readFast(&textureReader);

#if WOLF3D_FAST_CLIPPED_WALL_STRIPS
	if(yEnd >= 0 && y1 < DISPLAYHEIGHT)
	{
		if(y1 < 0)
		{
			for(int16_t y = y1; y < 0; y++)
			{
				verror -= 15;
				while(verror < 0)
				{
					texData = BitPairReader_readFast(&textureReader);
					verror += w;
				}
			}
			y1 = 0;
		}

		if(yEnd >= DISPLAYHEIGHT)
		{
			yEnd = DISPLAYHEIGHT - 1;
		}

#if defined(PLATFORM_UZEBOX_MODE23) && WOLF3D_FAST_WALL_PAGE_BLIT
		{
			uint8_t sx = (uint8_t)((uint8_t)x + WOLF3D_SBUFFER_X_OFFSET);
			uint8_t xParity = (uint8_t)x & 1;
			uint8_t yy = (uint8_t)y1;
			uint8_t yyEnd = (uint8_t)yEnd;

			while(yy <= yyEnd)
			{
				uint8_t sy = (uint8_t)(yy + WOLF3D_SBUFFER_Y_OFFSET);
				uint8_t page = (uint8_t)(sy >> 3);
				uint8_t firstBit = (uint8_t)(sy & 7);
				uint8_t pageEnd = (uint8_t)((((uint16_t)page << 3) + 7u) - WOLF3D_SBUFFER_Y_OFFSET);
				uint8_t lastBit;
				uint8_t writeMask;
				uint8_t valueMask;

				if(pageEnd > yyEnd)
				{
					pageEnd = yyEnd;
				}

				lastBit = (uint8_t)((pageEnd + WOLF3D_SBUFFER_Y_OFFSET) & 7);
				writeMask = (uint8_t)((uint8_t)(0xffu << firstBit) & (uint8_t)(0xffu >> (7u - lastBit)));
				valueMask = Renderer_buildWallPagePackedFast(
					&textureReader,
					&texData,
					&verror,
					w,
					xParity,
					(uint8_t)(yy & 1),
					verticalWall,
					yy,
					pageEnd,
					firstBit
				);

				Renderer_mergePageByte(&sBuffer[(uint16_t)sx + ((uint16_t)page * WOLF3D_SBUFFER_WIDTH)], writeMask, valueMask);
				if(pageEnd == yyEnd)
				{
					break;
				}

				Renderer_advanceWallSamplePacked(&textureReader, &texData, &verror, w);
				yy = (uint8_t)(pageEnd + 1u);
			}
		}
#elif defined(PLATFORM_UZEBOX_MODE23) && WOLF3D_FAST_COLUMN_PIXEL_WRITER
		{
			uint8_t sx = (uint8_t)((uint8_t)x + WOLF3D_SBUFFER_X_OFFSET);
			uint8_t sy = (uint8_t)((uint8_t)y1 + WOLF3D_SBUFFER_Y_OFFSET);
			uint8_t* dst = &sBuffer[(uint16_t)sx + (((uint16_t)sy >> 3) * WOLF3D_SBUFFER_WIDTH)];
			uint8_t mask = (uint8_t)(1u << (sy & 7));
			uint8_t xParity = (uint8_t)x & 1;
			uint8_t yParity = (uint8_t)y1 & 1;

			for(int16_t y = y1; y <= yEnd; y++)
			{
				uint8_t colour = Renderer_wallTexColourFast(xParity, yParity, texData, verticalWall);

				Renderer_writeColumnPixelPtrFast(&dst, &mask, colour);
				yParity ^= 1;

				verror -= 15;
				while(verror < 0)
				{
					texData = BitPairReader_readFast(&textureReader);
					verror += w;
				}
			}
		}
#else
		for(int16_t y = y1; y <= yEnd; y++)
		{
			Renderer_writeWallTexPixelFast((uint8_t)x, (uint8_t)y, texData, verticalWall);

			verror -= 15;
			while(verror < 0)
			{
				texData = BitPairReader_readFast(&textureReader);
				verror += w;
			}
		}
#endif
	}
#else
	for(int16_t y = y1; y <= yEnd; y++)
	{
		if(y >= 0 && y < DISPLAYHEIGHT)
		{
			Renderer_writeWallTexPixelFast((uint8_t)x, (uint8_t)y, texData, verticalWall);
		}

		verror -= 15;
		while(verror < 0)
		{
			texData = BitPairReader_readFast(&textureReader);
			verror += w;
		}
	}
#endif

#if FORCE_WALL_STRIP_EDGES
	if(y2 >= 0 && y2 < DISPLAYHEIGHT)
	{
		Renderer_writePixelFast((uint8_t)x, (uint8_t)y2, 1);
	}
#endif
}

#endif

#ifdef PERSPECTIVE_CORRECT_TEXTURE_MAPPING
// draws one side of a cell
void Renderer_drawWall_impl(Renderer* self, int16_t _x1, int16_t _z1, int16_t _x2, int16_t _z2, uint8_t textureId, int8_t _u1, int8_t _u2){
	// find position of wall edges relative to eye

	int16_t z2 = (int16_t)(FixedMath_mulShift7(self->view.rotCos, (int16_t)(_x1-self->view.x)) - FixedMath_mulShift7(self->view.rotSin, (int16_t)(_z1-self->view.z)));
	int16_t x2 = (int16_t)(FixedMath_mulShift7(self->view.rotSin, (int16_t)(_x1-self->view.x)) + FixedMath_mulShift7(self->view.rotCos, (int16_t)(_z1-self->view.z)));
	int16_t z1 = (int16_t)(FixedMath_mulShift7(self->view.rotCos, (int16_t)(_x2-self->view.x)) - FixedMath_mulShift7(self->view.rotSin, (int16_t)(_z2-self->view.z)));
	int16_t x1 = (int16_t)(FixedMath_mulShift7(self->view.rotSin, (int16_t)(_x2-self->view.x)) + FixedMath_mulShift7(self->view.rotCos, (int16_t)(_z2-self->view.z)));

	// clip to the front pane
	if ((z1<CLIP_PLANE) && (z2<CLIP_PLANE))
		return;
	if (z1 < CLIP_PLANE)
	{
		x1 += (CLIP_PLANE-z1) * (x2-x1) / (z2-z1);
		z1 = CLIP_PLANE;
	}
	else if (z2 < CLIP_PLANE)
	{
		x2 += (CLIP_PLANE-z2) * (x1-x2) / (z1-z2);
		z2 = CLIP_PLANE;
	}

	// apply perspective projection
	int16_t vx1 = (int16_t)(FixedMath_project(x1, z1));  
	int16_t vx2 = (int16_t)(FixedMath_project(x2, z2)); 

	// transform the end points into screen space
	int16_t sx1 = (int16_t)((DISPLAYWIDTH / 2) + vx1);
	int16_t sx2 = (int16_t)((DISPLAYWIDTH / 2) + vx2) - 1;

	// clamp to the visible portion of the screen
	int16_t firstx = max(sx1, 0);
	int16_t lastx = min(sx2, DISPLAYWIDTH-1);
	if (lastx < firstx)
		return;

	int16_t w1 = FixedMath_height(z1);
	int16_t w2 = FixedMath_height(z2);
#if WOLF3D_RENDER_BATCHING
    /* Interpolated heights cannot exceed either endpoint. Reject only when
     * every covered column already has an equal or nearer wall. */
    uint8_t nearest = Renderer_clampWallWidth(max(w1,w2));
    int16_t probe = firstx;
    while(probe <= lastx && self->wbuffer[probe] >= nearest) ++probe;
    if(probe > lastx) { WolfMusic_serviceFrame(); return; }
#endif
	int16_t dx = sx2 - sx1;
	int16_t werror = dx >> 1;
	int16_t uerror = werror;
	int16_t w = w1;
	int16_t du, ustep;
	int16_t dw, wstep;

	int16_t u1 = _u1 * w1;
	int16_t u2 = _u2 * w2;
	int16_t u = _u1;
	int16_t z = z1;
	int8_t dz, zstep;
	int16_t zerror = werror;
	if(z1 < z2)
	{
		dz = z2 - z1;
		zstep = 1;
	}
	else
	{
		dz = z1 - z2;
		zstep = -1;
	}

	if(w1 < w2)
	{
		dw = w2 - w1;
		wstep = 1;
	}
	else
	{
		dw = w1 - w2;
		wstep = -1;
	}

	if(u1 < u2)
	{
		du = u2 - u1;
		ustep = 1;
	}
	else
	{
		du = u1 - u2;
		ustep = -1;
	}


#if WOLF3D_WALL_SIDE_STIPPLE
	uint8_t storedTextureId = textureId;
	if(_x1 == _x2)
	{
		storedTextureId |= WOLF3D_WALL_VERTICAL_FLAG;
	}
#else
	uint8_t storedTextureId = textureId;
#endif

	for(int x = sx1; x < firstx; x++)
	{
		Renderer_advanceWallInterpolation(dx, dw, wstep, &w, &werror, du, ustep, &u, &uerror);
	}

	for(int x = firstx; x <= lastx; x++)
	{
		uint8_t drawW = Renderer_clampWallWidth(w);
		Renderer_storeWallColumn(self, (uint8_t)x, drawW, u, storedTextureId);

		Renderer_advanceWallInterpolation(dx, dw, wstep, &w, &werror, du, ustep, &u, &uerror);
	}
}
#else
// draws one side of a cell
void Renderer_drawWall_impl(Renderer* self, int16_t _x1, int16_t _z1, int16_t _x2, int16_t _z2, uint8_t textureId, int8_t _u1, int8_t _u2){
	// find position of wall edges relative to eye

	int16_t z2 = (int16_t)(FixedMath_mulShift7(self->view.rotCos, (int16_t)(_x1-self->view.x)) - FixedMath_mulShift7(self->view.rotSin, (int16_t)(_z1-self->view.z)));
	int16_t x2 = (int16_t)(FixedMath_mulShift7(self->view.rotSin, (int16_t)(_x1-self->view.x)) + FixedMath_mulShift7(self->view.rotCos, (int16_t)(_z1-self->view.z)));
	int16_t z1 = (int16_t)(FixedMath_mulShift7(self->view.rotCos, (int16_t)(_x2-self->view.x)) - FixedMath_mulShift7(self->view.rotSin, (int16_t)(_z2-self->view.z)));
	int16_t x1 = (int16_t)(FixedMath_mulShift7(self->view.rotSin, (int16_t)(_x2-self->view.x)) + FixedMath_mulShift7(self->view.rotCos, (int16_t)(_z2-self->view.z)));

	// clip to the front pane
	if ((z1<CLIP_PLANE) && (z2<CLIP_PLANE))
		return;
	if (z1 < CLIP_PLANE)
	{
		x1 += (CLIP_PLANE-z1) * (x2-x1) / (z2-z1);
		z1 = CLIP_PLANE;
	}
	else if (z2 < CLIP_PLANE)
	{
		x2 += (CLIP_PLANE-z2) * (x1-x2) / (z1-z2);
		z2 = CLIP_PLANE;
	}

	// apply perspective projection
	int16_t vx1 = (int16_t)(FixedMath_project(x1, z1));  
	int16_t vx2 = (int16_t)(FixedMath_project(x2, z2)); 

	// transform the end points into screen space
	int16_t sx1 = (int16_t)((DISPLAYWIDTH / 2) + vx1);
	int16_t sx2 = (int16_t)((DISPLAYWIDTH / 2) + vx2) - 1;

	// clamp to the visible portion of the screen
	int16_t firstx = max(sx1, 0);
	int16_t lastx = min(sx2, DISPLAYWIDTH-1);
	if (lastx < firstx)
		return;

	int16_t w1 = FixedMath_height(z1);
	int16_t w2 = FixedMath_height(z2);
#if WOLF3D_RENDER_BATCHING
    /* Interpolated heights cannot exceed either endpoint. Reject only when
     * every covered column already has an equal or nearer wall. */
    uint8_t nearest = Renderer_clampWallWidth(max(w1,w2));
    int16_t probe = firstx;
    while(probe <= lastx && self->wbuffer[probe] >= nearest) ++probe;
    if(probe > lastx) { WolfMusic_serviceFrame(); return; }
#endif
	int16_t dx = sx2 - sx1;
	int16_t werror = dx >> 1;
	int16_t uerror = werror;
	int16_t w = w1;
	int8_t u = _u1;
	int8_t du, ustep;
	int16_t dw, wstep;

	if(w1 < w2)
	{
		dw = w2 - w1;
		wstep = 1;
	}
	else
	{
		dw = w1 - w2;
		wstep = -1;
	}

	if(_u1 < _u2)
	{
		du = _u2 - _u1;
		ustep = 1;
	}
	else
	{
		du = _u1 - _u2;
		ustep = -1;
	}


#if WOLF3D_WALL_SIDE_STIPPLE
	uint8_t storedTextureId = textureId;
	if(_x1 == _x2)
	{
		storedTextureId |= WOLF3D_WALL_VERTICAL_FLAG;
	}
#else
	uint8_t storedTextureId = textureId;
#endif

	for(int x = sx1; x < firstx; x++)
	{
		Renderer_advanceWallInterpolation(dx, dw, wstep, &w, &werror, du, ustep, &u, &uerror);
	}

	for(int x = firstx; x <= lastx; x++)
	{
		uint8_t drawW = Renderer_clampWallWidth(w);
		Renderer_storeWallColumn(self, (uint8_t)x, drawW, u, storedTextureId);

		Renderer_advanceWallInterpolation(dx, dw, wstep, &w, &werror, du, ustep, &u, &uerror);
	}
}
#endif
void Renderer_drawDoors(Renderer* self){
	for(uint8_t n = 0; n < engine.world.activeDoorCount; n++)
	{
		Door doorData;
		Door* door = &doorData;
		World_readDoor(engine.world.activeDoorIds[n], door);
		uint8_t textureId = door->texture;

		if(door->type == DoorType_None)
		{
			continue;
		}

		if(door->x < engine.map.bufferX - 4 || door->z < engine.map.bufferZ - 4
		|| door->x >= engine.map.bufferX + MAP_BUFFER_SIZE + 4
		|| door->z >= engine.map.bufferZ + MAP_BUFFER_SIZE + 4)
		{
			continue;
		}
#if WOLF3D_SEEN_WALL_BITSET
		if(!Renderer_isFrustrumClipped(self, door->x, door->z))
		{
			Map_markSeenWall(&engine.map, door->x, door->z);
		}
#endif
		
		if(door->type == DoorType_SecretPushWall)
		{
			int16_t doorX = CELL_TO_WORLD(door->x);
			int16_t doorZ = CELL_TO_WORLD(door->z);

			switch(door->state)
			{
			case DoorState_PushNorth:
				doorZ -= door->open;
				break;
			case DoorState_PushEast:
				doorX += door->open;
				break;
			case DoorState_PushSouth:
				doorZ += door->open;
				break;
			case DoorState_PushWest:
				doorX -= door->open;
				break;
			}

			if(self->view.x < doorX)
			{
				Renderer_drawWall(self, doorX, doorZ + CELL_SIZE, doorX, doorZ, door->texture, 0, 15);
			}
			else if(self->view.x > doorX)
			{
				Renderer_drawWall(self, doorX + CELL_SIZE, doorZ, doorX + CELL_SIZE, doorZ + CELL_SIZE, door->texture, 0, 15);
			}
			if(self->view.z > doorZ + CELL_SIZE)
			{
				Renderer_drawWall(self, doorX + CELL_SIZE, doorZ + CELL_SIZE, doorX, doorZ + CELL_SIZE, door->texture, 0, 15);
			}
			else if(self->view.z < doorZ)
			{
				Renderer_drawWall(self, doorX, doorZ, doorX + CELL_SIZE, doorZ, door->texture, 0, 15);
			}
		}
		else
		{
			int offset = door->open;
			if(offset >= 16)
			{
				continue;
			}

			int16_t worldX = CELL_TO_WORLD(door->x);
			int16_t worldZ = CELL_TO_WORLD(door->z);

			if((door->type & 0x1) == 0)
			{
				worldX += CELL_SIZE / 2;
				if(self->view.x < worldX)
				{
					Renderer_drawWall(self, worldX, worldZ + CELL_SIZE, 
						worldX, worldZ + offset * 2, textureId, 0, 15 - offset);
				}
				else
				{
					Renderer_drawWall(self, worldX, worldZ + offset * 2, 
						worldX, worldZ + CELL_SIZE, textureId, 15 - offset, 0);
				}
			}
			else
			{
				worldZ += CELL_SIZE / 2;
				if(self->view.z > worldZ)
				{
					Renderer_drawWall(self, worldX + CELL_SIZE, worldZ, 
						worldX + offset * 2, worldZ, textureId, 0, 15 - offset);
				}
				else
				{
					Renderer_drawWall(self, worldX + offset * 2, worldZ, 
						worldX + CELL_SIZE, worldZ, textureId, 15 - offset, 0);
				}
			}
		}
	}
}
static void Renderer_queueSpriteCommon(Renderer* self, const SpriteFrame* frame, const uint8_t* spriteData, uint8_t source, uint8_t spiBank, uint16_t spiAddr, int16_t _x, int16_t _z, uint8_t scaleDiv, uint8_t scaleDivY)
{
#if 1
	int cellX = WORLD_TO_CELL(_x);
	int cellZ = WORLD_TO_CELL(_z);

	if(Renderer_isFrustrumClipped(self, cellX, cellZ))
		return;

	int16_t zt = (int16_t)(FixedMath_mulShift7(self->view.rotCos, (int16_t)(_x-self->view.x)) - FixedMath_mulShift7(self->view.rotSin, (int16_t)(_z-self->view.z)));
	int16_t xt = (int16_t)(FixedMath_mulShift7(self->view.rotSin, (int16_t)(_x-self->view.x)) + FixedMath_mulShift7(self->view.rotCos, (int16_t)(_z-self->view.z)));

	if(zt < SPRITE_CLIP_PLANE)
		return;

	int32_t vx32 = FixedMath_project(xt, zt);

	if(vx32 <= -DISPLAYWIDTH || vx32 >= DISPLAYWIDTH)
		return;

	int16_t w = FixedMath_height(zt);
	int16_t x = (int16_t)(vx32 + HALF_DISPLAYWIDTH);

	if(w <= 0)
		return;
	if(w > 255)
		w = 255;

	if((x + w) < 0 || (x - w) >= DISPLAYWIDTH)
		return;

	uint8_t newItem = NULL_QUEUE_ITEM;
	for(int n = 0; n < RENDER_QUEUE_CAPACITY; n++)
	{
		if(self->renderQueue[n].source == RENDER_SPRITE_SOURCE_FREE)
		{
			newItem = n;
			break;
		}
	}

	if(newItem == NULL_QUEUE_ITEM)
	{
		/* Prefer the farthest ordinary sprite as the eviction candidate.
		 * Living actors cannot lose a slot to scenery, items or corpses.
		 * The linked list itself stays sorted by depth for correct overlap. */
		uint8_t previous = NULL_QUEUE_ITEM;
		uint8_t victim = self->renderQueueHead;
		while(victim != NULL_QUEUE_ITEM &&
			(self->renderQueue[victim].source & RENDER_SPRITE_PRIORITY_ACTOR))
		{
			previous = victim;
			victim = self->renderQueue[victim].next;
		}
		if(victim == NULL_QUEUE_ITEM)
		{
			if(!(source & RENDER_SPRITE_PRIORITY_ACTOR))
				return;
			victim = self->renderQueueHead;
			previous = NULL_QUEUE_ITEM;
		}
		if(!((source ^ self->renderQueue[victim].source) & RENDER_SPRITE_PRIORITY_ACTOR) &&
			w <= self->renderQueue[victim].w)
			return;

		newItem = victim;
		if(previous == NULL_QUEUE_ITEM)
			self->renderQueueHead = self->renderQueue[victim].next;
		else
			self->renderQueue[previous].next = self->renderQueue[victim].next;
	}

	self->renderQueue[newItem].x = x;
	self->renderQueue[newItem].w = w;
	self->renderQueue[newItem].frame = frame;
	self->renderQueue[newItem].data = spriteData;
	self->renderQueue[newItem].source = source;
	self->renderQueue[newItem].spiBank = spiBank;
	self->renderQueue[newItem].spiAddr = spiAddr;
	self->renderQueue[newItem].scaleDiv = scaleDiv ? scaleDiv : CELL_SIZE;
	self->renderQueue[newItem].scaleDivY = scaleDivY ? scaleDivY : (scaleDiv ? scaleDiv : CELL_SIZE);

	if(self->renderQueueHead == NULL_QUEUE_ITEM)
	{
		self->renderQueueHead = newItem;
		self->renderQueue[newItem].next = NULL_QUEUE_ITEM;
		return;
	}
	else
	{
		if(w < self->renderQueue[self->renderQueueHead].w)
		{
			self->renderQueue[newItem].next = self->renderQueueHead;
			self->renderQueueHead = newItem;
		}
		else
		{
			for(uint8_t item = self->renderQueueHead; item != NULL_QUEUE_ITEM; item = self->renderQueue[item].next)
			{
				if(self->renderQueue[item].next == NULL_QUEUE_ITEM)
				{
					self->renderQueue[item].next = newItem;
					self->renderQueue[newItem].next = NULL_QUEUE_ITEM;
					break;
				}
				else if(w < self->renderQueue[self->renderQueue[item].next].w)
				{
					self->renderQueue[newItem].next = self->renderQueue[item].next;
					self->renderQueue[item].next = newItem;
					break;
				}
			}
		}
	}
#endif
}

void Renderer_queueSprite(Renderer* self, const SpriteFrame* frame, const uint8_t* spriteData, int16_t _x, int16_t _z)
{
	Renderer_queueSpriteScaled(self, frame, spriteData, _x, _z, CELL_SIZE);
}

void Renderer_queueSpriteScaled(Renderer* self, const SpriteFrame* frame, const uint8_t* spriteData, int16_t _x, int16_t _z, uint8_t scaleDiv)
{
	Renderer_queueSpriteScaledXY(self, frame, spriteData, _x, _z, scaleDiv, scaleDiv);
}

void Renderer_queueSpriteScaledXY(Renderer* self, const SpriteFrame* frame, const uint8_t* spriteData, int16_t _x, int16_t _z, uint8_t scaleDiv, uint8_t scaleDivY)
{
	Renderer_queueSpriteCommon(self, frame, spriteData, RENDER_SPRITE_SOURCE_FLASH, 0, 0, _x, _z, scaleDiv, scaleDivY);
}

void Renderer_queueSpriteSpiScaled(Renderer* self, const SpriteFrame* frame, uint8_t bank, uint16_t addr, int16_t _x, int16_t _z, uint8_t scaleDiv)
{
	Renderer_queueSpriteCommon(self, frame, NULL, RENDER_SPRITE_SOURCE_SPI, bank, addr, _x, _z, scaleDiv, scaleDiv);
}
/* Reuse the source byte for priority; no larger queue entries or extra RAM. */
void Renderer_queueActorSpriteSpiScaled(Renderer* self, const SpriteFrame* frame, uint8_t bank, uint16_t addr, int16_t x, int16_t z, uint8_t scaleDiv, bool living)
{
	Renderer_queueSpriteCommon(self, frame, NULL,
		RENDER_SPRITE_SOURCE_SPI | (living ? RENDER_SPRITE_PRIORITY_ACTOR : 0),
		bank, addr, x, z, scaleDiv, scaleDiv);
}

static void Renderer_drawQueuedSpriteSpi(Renderer* self, uint8_t id)
{
	if(id >= RENDER_QUEUE_CAPACITY || (self->renderQueue[id].source & ~RENDER_SPRITE_PRIORITY_ACTOR) != RENDER_SPRITE_SOURCE_SPI || self->renderQueue[id].frame == NULL)
		return;

	uint8_t frameWidth = pgm_read_byte(&self->renderQueue[id].frame->width);
	uint8_t frameHeight = pgm_read_byte(&self->renderQueue[id].frame->height);
	if(frameWidth == 0 || frameHeight == 0 || self->renderQueue[id].w == 0)
		return;

	uint8_t scaleDiv = self->renderQueue[id].scaleDiv;
	uint8_t scaleDivY = self->renderQueue[id].scaleDivY;
	if(scaleDiv == 0)
	{
		scaleDiv = CELL_SIZE;
	}
	if(scaleDivY == 0)
	{
		scaleDivY = scaleDiv;
	}

	int16_t halfW = self->renderQueue[id].w >> 1;
	int16_t y2 = (HALF_DISPLAYHEIGHT) + halfW;
	int16_t y1 = y2 - (self->renderQueue[id].w * frameHeight) / scaleDivY;

	if(y2 < 0 || y1 >= DISPLAYHEIGHT)
		return;

	int16_t w = self->renderQueue[id].w;
	uint8_t vstep = (uint8_t)(scaleDivY - 1);

	int16_t dx = (w * frameWidth) / scaleDiv;
	if(dx <= 0)
		return;

	int16_t sx1 = self->renderQueue[id].x - halfW + (w * pgm_read_byte(&self->renderQueue[id].frame->xOffset)) / scaleDiv;
	int16_t sx2 = sx1 + dx;
	int16_t firstx = max(sx1, 0);
	int16_t lastx = min(sx2, DISPLAYWIDTH - 1);
	int16_t uerror = dx;
	int8_t u = 0;
	int8_t du = frameWidth, ustep = 1;
	uint8_t columnCache[RENDER_SPI_SPRITE_COLUMN_CACHE_HEIGHT];
	uint8_t cachedU = 0xffu;
	uint8_t useColumnCache = (uint8_t)(frameHeight <= RENDER_SPI_SPRITE_COLUMN_CACHE_HEIGHT);

	if(lastx < firstx)
		return;

#if WOLF3D_FAST_CLIPPED_SPRITES
	for(int16_t x = sx1; x < firstx; x++)
	{
		uerror -= du;
		while(u < frameWidth - 1 && uerror < 0)
		{
			u += ustep;
			uerror += dx;
		}
	}

	for(int16_t x = firstx; x <= lastx; x++)
#else
	for(int16_t x = sx1; x <= sx2; x++)
#endif
	{
#if WOLF3D_FAST_CLIPPED_SPRITES
		if(w > self->wbuffer[x])
#else
		if (x >= 0 && x < DISPLAYWIDTH && w > self->wbuffer[x])
#endif
		{
			int16_t verror = halfW;
			int8_t v = 0;
			int16_t yStart = y2;
			uint8_t texData;

			if(useColumnCache)
			{
				if(cachedU != (uint8_t)u)
				{
					Renderer_loadSpiSpriteColumn(self->renderQueue[id].spiBank, self->renderQueue[id].spiAddr, pgm_read_word(&self->renderQueue[id].frame->offset) + frameHeight * (uint8_t)u, frameHeight, columnCache);
					cachedU = (uint8_t)u;
				}
				texData = columnCache[0];

#if WOLF3D_FAST_CLIPPED_SPRITES
				if(yStart >= DISPLAYHEIGHT)
				{
					for(int16_t y = yStart; y >= DISPLAYHEIGHT && v < frameHeight; y--)
					{
						Renderer_advanceSpriteVCache(w, vstep, &verror, &v, columnCache, frameHeight, &texData);
					}
					yStart = DISPLAYHEIGHT - 1;
				}

				for(int16_t y = yStart; y >= y1 && y >= 0 && v < frameHeight; y--)
				{
					if(texData != 0)
					{
						Renderer_writeSpriteTexPixelFast((uint8_t)x, (uint8_t)y, texData);
					}
					Renderer_advanceSpriteVCache(w, vstep, &verror, &v, columnCache, frameHeight, &texData);
				}
#else
				for(int16_t y = y2; y >= y1 && y >= 0 && v < frameHeight; y--)
				{
					if(y < DISPLAYHEIGHT && texData != 0)
					{
						Renderer_writeSpriteTexPixelFast((uint8_t)x, (uint8_t)y, texData);
					}
					Renderer_advanceSpriteVCache(w, vstep, &verror, &v, columnCache, frameHeight, &texData);
				}
#endif
			}
			else
			{
				SpiBitPairReader textureReader;
				SpiBitPairReader_init(&textureReader, self->renderQueue[id].spiBank, self->renderQueue[id].spiAddr, pgm_read_word(&self->renderQueue[id].frame->offset) + frameHeight * (uint8_t)u, (uint8_t)(frameHeight + 1u));
				texData = SpiBitPairReader_readFast(&textureReader);

#if WOLF3D_FAST_CLIPPED_SPRITES
				if(yStart >= DISPLAYHEIGHT)
				{
					for(int16_t y = yStart; y >= DISPLAYHEIGHT && v < frameHeight; y--)
					{
						Renderer_advanceSpriteVSpi(w, vstep, &verror, &v, &textureReader, &texData);
					}
					yStart = DISPLAYHEIGHT - 1;
				}

				for(int16_t y = yStart; y >= y1 && y >= 0 && v < frameHeight; y--)
				{
					if(texData != 0)
					{
						Renderer_writeSpriteTexPixelFast((uint8_t)x, (uint8_t)y, texData);
					}
					Renderer_advanceSpriteVSpi(w, vstep, &verror, &v, &textureReader, &texData);
				}
#else
				for(int16_t y = y2; y >= y1 && y >= 0 && v < frameHeight; y--)
				{
					if(y < DISPLAYHEIGHT && texData != 0)
					{
						Renderer_writeSpriteTexPixelFast((uint8_t)x, (uint8_t)y, texData);
					}
					Renderer_advanceSpriteVSpi(w, vstep, &verror, &v, &textureReader, &texData);
				}
#endif
				SpiBitPairReader_end(&textureReader);
			}
		}

		uerror -= du;

		if(dx > 0)
		{
			while(u < frameWidth - 1 && uerror < 0)
			{
				u += ustep;
				uerror += dx;
			}
		}
	}
}

void Renderer_drawQueuedSprite(Renderer* self, uint8_t id)
{
	Renderer_drawQueuedSpriteSpi(self, id);
}

void Renderer_drawGlyph(Renderer* self, char glyph, uint8_t x, uint8_t y){
	Renderer_drawGlyphColour(self, glyph, x, y, WOLF3D_FONT_FOREGROUND_COLOUR, WOLF3D_FONT_BACKGROUND_COLOUR);
}
void Renderer_drawGlyphScaled(Renderer* self, char glyph, uint8_t x, uint8_t y, uint8_t scale, uint8_t fg, uint8_t bg){
	const uint8_t* ptr;
	uint8_t readMask;
	uint8_t read;

	if(scale == 0)
	{
		scale = 1;
	}
	if(glyph < 0)
	{
		return;
	}

	ptr = Data_font + ((uint8_t)glyph * FONT_GLYPH_BYTE_SIZE);
	readMask = 1;
	read = pgm_read_byte(ptr++);

	for(uint8_t i = 0; i < FONT_WIDTH; i++)
	{
		for(uint8_t j = 0; j < FONT_HEIGHT; j++)
		{
			uint8_t colour = (read & readMask) ? fg : bg;
			uint8_t px = (uint8_t)(x + (i * scale));
			uint8_t py = (uint8_t)(y + (j * scale));

			for(uint8_t sy = 0; sy < scale; sy++)
			{
				for(uint8_t sx = 0; sx < scale; sx++)
				{
					Renderer_writePixelFastClipped((int16_t)px + sx, (int16_t)py + sy, colour);
				}
			}

			readMask <<= 1;
			if(readMask == 0)
			{
				readMask = 1;
				read = pgm_read_byte(ptr++);
			}
		}
	}

	for(uint8_t sx = 0; sx < scale; sx++)
	{
		for(uint8_t j = 0; j < (FONT_HEIGHT * scale); j++)
		{
			Renderer_writePixelFastClipped((int16_t)x + (FONT_WIDTH * scale) + sx, (int16_t)y + j, bg);
		}
	}
}
void Renderer_drawStringScaled(Renderer* self, const char* str, uint8_t x, uint8_t y, uint8_t scale, uint8_t fg, uint8_t bg){
	const char* ptr = str;
	char current = 0;
	uint8_t startX = x;
	uint8_t advance;
	uint8_t lineAdvance;

	if(scale == 0)
	{
		scale = 1;
	}
	advance = (uint8_t)((FONT_WIDTH + 1) * scale);
	lineAdvance = (uint8_t)((FONT_HEIGHT + 1) * scale);

	while(1)
	{
		current = pgm_read_byte(ptr++);
		if(current == 0)
		{
			break;
		}
		if(current == '\n')
		{
			x = startX;
			y = (uint8_t)(y + lineAdvance);
			continue;
		}
		if(current >= FIRST_FONT_GLYPH && current <= LAST_FONT_GLYPH)
		{
			Renderer_drawGlyphScaled(self, current - FIRST_FONT_GLYPH, x, y, scale, fg, bg);
		}
		x = (uint8_t)(x + advance);
	}
}
void Renderer_drawStringColour(Renderer* self, const char* str, uint8_t x, uint8_t y, uint8_t fg, uint8_t bg){
	const char* ptr = str;
	char current = 0;
	uint8_t startX = x;

	do
	{
		current = pgm_read_byte(ptr);
		ptr++;

		if(current >= FIRST_FONT_GLYPH && current <= LAST_FONT_GLYPH)
		{
			Renderer_drawGlyphColour(self, current - FIRST_FONT_GLYPH, x, y, fg, bg);
		}

		x += FONT_WIDTH + 1;

		if(current == '\n')
		{
			x = startX;
			y += FONT_HEIGHT + 1;
		}
	} while(current);
}

void Renderer_drawString(Renderer* self, const char* str, uint8_t x, uint8_t y){
	Renderer_drawStringColour(self, str, x, y, WOLF3D_FONT_FOREGROUND_COLOUR, WOLF3D_FONT_BACKGROUND_COLOUR);
}
void Renderer_drawLongColour(Renderer* self, uint32_t val, uint8_t x, uint8_t y, uint8_t fg, uint8_t bg)
{
	uint8_t wrote = 0;

	for(uint8_t i = 0; i < 8; i++)
	{
		uint8_t c = (uint8_t)(val % 10);
		if(val > 0 || i == 0 || wrote)
		{
			Renderer_drawGlyphColour(self, (char)(c + '0' - FIRST_FONT_GLYPH), x, y, fg, bg);
			wrote = 1;
		}
		else
		{
			Renderer_drawGlyphColour(self, ' ' - FIRST_FONT_GLYPH, x, y, fg, bg);
		}
		if(x >= FONT_WIDTH + 1)
		{
			x -= FONT_WIDTH + 1;
		}
		val /= 10;
	}
}

void Renderer_drawLong(Renderer* self, uint32_t val, uint8_t x, uint8_t y)
{
	Renderer_drawLongColour(self, val, x, y, WOLF3D_FONT_FOREGROUND_COLOUR, WOLF3D_FONT_BACKGROUND_COLOUR);
}

void Renderer_drawInt(Renderer* self, int8_t val, uint8_t x, uint8_t y){
	Renderer_drawIntColour(self, val, x, y, WOLF3D_FONT_FOREGROUND_COLOUR, WOLF3D_FONT_BACKGROUND_COLOUR);
}

bool Renderer_isFrustrumClipped(Renderer* self, int16_t x, int16_t z)
{
	if((self->view.clipCos * (x - self->view.cellX) - self->view.clipSin * (z - self->view.cellZ)) < -FIXED_ONE)
		return true;
	if((self->view.clipSin * (x - self->view.cellX) + self->view.clipCos * (z - self->view.cellZ)) < -FIXED_ONE)
		return true;
	return false;
}

void BitPairReader_init(BitPairReader* self, const uint8_t* ptr, uint16_t offset)
{
	uint16_t byteOffset = offset >> 2;
	self->m_readOffset = (uint8_t)((offset - (byteOffset << 2)) << 1);
	self->m_ptr = ptr + byteOffset;
	self->m_lastRead = pgm_read_byte(self->m_ptr);
}

uint8_t BitPairReader_read(BitPairReader* self)
{
	return BitPairReader_readFast(self);
}
