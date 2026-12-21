#include "Pvs.h"

#if WITH_SPI_PVS
#include "SpiStore.h"
#include "Draw.h"
#include "Sounds.h"

#if WITH_UZENET || EXTERNAL_MUSIC
#define PVS_SPI_PAGE             1U
#else
#define PVS_SPI_PAGE             0U
#endif
#define PVS_SOURCE_MIN_X         1U
#define PVS_SOURCE_MIN_Y         1U
#define PVS_SOURCE_WIDTH         (MAP_WIDTH - 2U)
#define PVS_SOURCE_HEIGHT        (MAP_HEIGHT - 2U)
#define PVS_SOURCE_COUNT         (PVS_SOURCE_WIDTH * PVS_SOURCE_HEIGHT)
#define PVS_DATA_ADDR            0x0000U
#define PVS_DIRECTION_BINS       4U
#define PVS_DIRECTION_MARGIN     4
#define PVS_RECORD_BYTES         (PVS_MASK_BYTES * PVS_DIRECTION_BINS)
#define PVS_WALL_MASK_BYTES      ((MAP_WIDTH * MAP_HEIGHT) / 8U)
#define PVS_WALL_MASK            Renderer_wBuffer
#define PVS_RECORD_BUFFER        (Renderer_wBuffer + PVS_WALL_MASK_BYTES)

#if PVS_WALL_MASK_BYTES != 96
#error PVS generator assumes the current 32x24 map
#endif
#if DISPLAY_WIDTH < (PVS_WALL_MASK_BYTES + PVS_MASK_BYTES)
#error Renderer work buffer is too small for PVS generation
#endif
#if (PVS_DATA_ADDR + (PVS_SOURCE_COUNT * PVS_RECORD_BYTES)) > 0xff00UL
#error PVS cache overlaps SpiStore detection address
#endif

uint8_t Pvs_mask[PVS_MASK_BYTES];
uint8_t Pvs_active;

static uint8_t Pvs_ready;
static uint8_t Pvs_sourceX = 0xff;
static uint8_t Pvs_sourceY = 0xff;
static uint8_t Pvs_directionBin = 0xff;

static inline uint8_t Pvs_RowBit(uint8_t x){
	return (uint8_t)(1U << (x & 7U));
}

static inline bool Pvs_RowTest(const uint8_t *row, uint8_t x){
	return (row[x >> 3] & Pvs_RowBit(x)) != 0;
}

static inline void Pvs_RowSet(uint8_t *row, uint8_t x){
	row[x >> 3] |= Pvs_RowBit(x);
}

static uint16_t Pvs_SourceIndex(uint8_t x, uint8_t y){
	return (uint16_t)(y - PVS_SOURCE_MIN_Y) * PVS_SOURCE_WIDTH +
		(uint16_t)(x - PVS_SOURCE_MIN_X);
}

static uint16_t Pvs_RecordAddress(uint16_t sourceIndex, uint8_t directionBin){
	return (uint16_t)(PVS_DATA_ADDR + (sourceIndex << 6) + (sourceIndex << 5) +
		((uint16_t)directionBin << 4) + ((uint16_t)directionBin << 3));
}

static void Pvs_BuildWallMask(const uint8_t *map){
	uint8_t y;

	for(y = 0; y < MAP_HEIGHT; y++){
		const uint8_t *src = map + ((uint16_t)y << 4);
		uint8_t *dst = PVS_WALL_MASK + ((uint8_t)y << 2);
		uint8_t byteIndex;

		for(byteIndex = 0; byteIndex < 4U; byteIndex++){
			uint8_t packed = 0;
			uint8_t cellPair;

			for(cellPair = 0; cellPair < 4U; cellPair++){
				uint8_t cells = src[((uint8_t)byteIndex << 2) + cellPair];
				uint8_t shift = (uint8_t)(cellPair << 1);

				if((cells & 0x0fU) >= CELL_FIRST_SOLID)
					packed |= (uint8_t)(1U << shift);
				if((cells >> 4) >= CELL_FIRST_SOLID)
					packed |= (uint8_t)(2U << shift);
			}
			dst[byteIndex] = packed;
		}
	}
}

static uint8_t Pvs_CompressRow(const uint8_t *row){
	uint8_t packed = 0;
	uint8_t i;

	for(i = 0; i < 4U; i++){
		uint8_t b = row[i];
		if(b & 0x0fU)
			packed |= (uint8_t)(1U << (i << 1));
		if(b & 0xf0U)
			packed |= (uint8_t)(2U << (i << 1));
	}
	return packed;
}

static void Pvs_FillRows(uint8_t sourceX, uint8_t sourceY, int8_t yStep,
	const uint8_t *sourceOpen){
	uint8_t prevOpen[4];
	int8_t y = (int8_t)sourceY + yStep;
	bool verticalOpen;

	memcpy(prevOpen, sourceOpen, sizeof(prevOpen));
	verticalOpen = Pvs_RowTest(prevOpen, sourceX);

	while(y >= 0 && y < MAP_HEIGHT){
		uint8_t uy = (uint8_t)y;
		const uint8_t *walls = PVS_WALL_MASK + ((uint8_t)uy << 2);
		uint8_t reach[4] = {0, 0, 0, 0};
		bool sourceOpenNow;
		bool horizontalOpen;
		int8_t x;
		uint8_t i;

		if(verticalOpen)
			Pvs_RowSet(reach, sourceX);
		sourceOpenNow = verticalOpen && !Pvs_RowTest(walls, sourceX);

		horizontalOpen = sourceOpenNow;
		for(x = (int8_t)sourceX + 1; x < MAP_WIDTH; x++){
			uint8_t ux = (uint8_t)x;
			bool reachable = horizontalOpen || Pvs_RowTest(prevOpen, ux) ||
				Pvs_RowTest(prevOpen, (uint8_t)(ux - 1U));

			if(reachable)
				Pvs_RowSet(reach, ux);
			horizontalOpen = reachable && !Pvs_RowTest(walls, ux);
		}

		horizontalOpen = sourceOpenNow;
		for(x = (int8_t)sourceX - 1; x >= 0; x--){
			uint8_t ux = (uint8_t)x;
			bool reachable = horizontalOpen || Pvs_RowTest(prevOpen, ux) ||
				Pvs_RowTest(prevOpen, (uint8_t)(ux + 1U));

			if(reachable)
				Pvs_RowSet(reach, ux);
			horizontalOpen = reachable && !Pvs_RowTest(walls, ux);
		}

		Pvs_mask[uy] = Pvs_CompressRow(reach);
		for(i = 0; i < 4U; i++)
			prevOpen[i] = reach[i] & (uint8_t)~walls[i];
		verticalOpen = sourceOpenNow;
		y += yStep;
	}
}

static void Pvs_Generate(uint8_t sourceX, uint8_t sourceY){
	const uint8_t *walls = PVS_WALL_MASK + ((uint8_t)sourceY << 2);
	uint8_t reach[4] = {0, 0, 0, 0};
	uint8_t sourceOpen[4];
	bool open;
	int8_t x;
	uint8_t i;

	Pvs_RowSet(reach, sourceX);

	open = !Pvs_RowTest(walls, sourceX);
	for(x = (int8_t)sourceX + 1; x < MAP_WIDTH && open; x++){
		uint8_t ux = (uint8_t)x;
		Pvs_RowSet(reach, ux);
		open = !Pvs_RowTest(walls, ux);
	}

	open = !Pvs_RowTest(walls, sourceX);
	for(x = (int8_t)sourceX - 1; x >= 0 && open; x--){
		uint8_t ux = (uint8_t)x;
		Pvs_RowSet(reach, ux);
		open = !Pvs_RowTest(walls, ux);
	}

	Pvs_mask[sourceY] = Pvs_CompressRow(reach);
	for(i = 0; i < 4U; i++)
		sourceOpen[i] = reach[i] & (uint8_t)~walls[i];

	Pvs_FillRows(sourceX, sourceY, 1, sourceOpen);
	Pvs_FillRows(sourceX, sourceY, -1, sourceOpen);
}

static uint8_t Pvs_ClipBuckets(int8_t threshold, bool left){
	uint8_t bucket;

	if(left){
		if(threshold < 0)
			return 0;
		if(threshold >= (MAP_WIDTH - 1))
			return 0xffU;
		bucket = (uint8_t)threshold >> PVS_X_BUCKET_SHIFT;
		return (uint8_t)((1U << (bucket + 1U)) - 1U);
	}

	if(threshold <= 0)
		return 0xffU;
	if(threshold > (MAP_WIDTH - 1))
		return 0;
	bucket = (uint8_t)threshold >> PVS_X_BUCKET_SHIFT;
	return (uint8_t)(0xffU << bucket);
}

static void Pvs_BuildDirectionalRecord(uint8_t sourceX, uint8_t sourceY,
	uint8_t directionBin){
	const bool left = directionBin == 1U || directionBin == 2U;
	const bool positiveSlope = (directionBin & 1U) != 0;
	int8_t threshold = (int8_t)sourceX +
		(positiveSlope ? -(int8_t)sourceY : (int8_t)sourceY) +
		(left ? PVS_DIRECTION_MARGIN : -PVS_DIRECTION_MARGIN);
	uint8_t y;

	for(y = 0; y < MAP_HEIGHT; y++){
		PVS_RECORD_BUFFER[y] = Pvs_mask[y] & Pvs_ClipBuckets(threshold, left);
		threshold += positiveSlope ? 1 : -1;
	}
}

void Pvs_BeginLevel(void){
	uint16_t recordAddress = PVS_DATA_ADDR;
	uint8_t y;

	Pvs_active = 0;
	Pvs_sourceX = 0xff;
	Pvs_sourceY = 0xff;
	Pvs_directionBin = 0xff;
	Pvs_ready = SpiStore_GetPageCount() > PVS_SPI_PAGE;

	if(!Pvs_ready)
		return;

	Pvs_BuildWallMask(Map_GetPackedData());
	for(y = PVS_SOURCE_MIN_Y; y < MAP_HEIGHT - 1U; y++){
		const uint8_t *walls = PVS_WALL_MASK + ((uint8_t)y << 2);
		uint8_t x;

		for(x = PVS_SOURCE_MIN_X; x < MAP_WIDTH - 1U; x++){
			if(!Pvs_RowTest(walls, x)){
				uint8_t directionBin;

				Pvs_Generate(x, y);
				SpiStore_SeqWriteStart(PVS_SPI_PAGE, recordAddress);
				for(directionBin = 0; directionBin < PVS_DIRECTION_BINS; directionBin++){
					Pvs_BuildDirectionalRecord(x, y, directionBin);
					SpiStore_SeqWrite(PVS_RECORD_BUFFER, PVS_MASK_BYTES);
				}
				SpiStore_SeqWriteEnd();
				// PVS generation is the longest blocking part of a floor load.
				// Refill streamed music only after closing the PVS SPI transaction.
				Sounds_PumpStream();
			}
			recordAddress = (uint16_t)(recordAddress + PVS_RECORD_BYTES);
		}
	}

	Pvs_active = 0;
	Pvs_sourceX = 0xff;
	Pvs_sourceY = 0xff;
	Pvs_directionBin = 0xff;
}

void Pvs_Prepare(uint8_t sourceX, uint8_t sourceY, uint8_t angle){
	uint16_t sourceIndex;
	uint8_t directionBin = angle >> 6;

	if(!Pvs_ready ||
		sourceX < PVS_SOURCE_MIN_X || sourceX >= MAP_WIDTH - 1U ||
		sourceY < PVS_SOURCE_MIN_Y || sourceY >= MAP_HEIGHT - 1U ||
		Map_IsSolid(sourceX, sourceY)){
		Pvs_active = 0;
		return;
	}

	if(Pvs_active && sourceX == Pvs_sourceX && sourceY == Pvs_sourceY &&
		directionBin == Pvs_directionBin)
		return;

	sourceIndex = Pvs_SourceIndex(sourceX, sourceY);
	SpiStore_Read(PVS_SPI_PAGE, Pvs_RecordAddress(sourceIndex, directionBin),
		Pvs_mask, sizeof(Pvs_mask));

	Pvs_sourceX = sourceX;
	Pvs_sourceY = sourceY;
	Pvs_directionBin = directionBin;
	Pvs_active = 1;
}
#endif
