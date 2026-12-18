#include "Engine.h"
#include "Map.h"
#include "TileTypes.h"
#include "Sounds.h"
#include "WolfSpi.h"
#include "World.h"
#include "WolfPak.h"

#if WOLF3D_SEEN_WALL_BITSET && WOLF3D_SEEN_WALL_SPI && WOLF3D_SEEN_WALL_BYTES < 256 && !defined(WOLF3D_REFERENCE_SEEN_CACHE)
#define MAP_SEEN_BYTE_CACHE 1
/* 255 cannot name a byte in this bitmap. Writes remain write-through. */
static uint8_t Map_seenByteIndex = 255;
static uint8_t Map_seenByteValue;
#else
#define MAP_SEEN_BYTE_CACHE 0
#endif

const int8_t PushWallDirections[] PROGMEM =
{
	0, -1,		// North
	1, 0,		// East
	0, 1,		// South
	-1, 0		// West
};

static uint16_t Map_spiPairOffset(uint8_t orientation, int8_t x, int8_t z)
{
	if(orientation == MapRead_Horizontal)
	{
		return (uint16_t)(WOLF_SPI_LEVEL_HORIZ_ADDR + ((((uint16_t)(uint8_t)z * MAP_SIZE) + (uint8_t)x) * 2));
	}

	return (uint16_t)(WOLF_SPI_LEVEL_VERT_ADDR + ((((uint16_t)(uint8_t)x * MAP_SIZE) + (uint8_t)z) * 2));
}

static bool Map_loadCurrentLevelToSpi(Map* self)
{
	return WolfPak_loadLevelToSpi((uint8_t)self->currentLevel);
}

bool Map_isValid(Map* self, int8_t x, int8_t z){
	(void)self;
	return x >= 0 && z >= 0 && x < MAP_SIZE && z < MAP_SIZE;
}

void Map_init(Map* self){
	self->m_mapLoaded = Map_loadCurrentLevelToSpi(self);
	if(!self->m_mapLoaded)
	{
		WolfSpi_fillEx(WOLF_SPI_USER_SECTION_MAP_LEVEL_FILL, WOLF_SPI_BANK_LEVEL, WOLF_SPI_LEVEL_ADDR, MAP_OUT_OF_BOUNDS, WOLF_SPI_LEVEL_SIZE);
	}


#if WOLF3D_SEEN_WALL_BITSET
	Map_clearSeenWalls(self);
#endif
#if WOLF3D_FULL_MAP_RAM_CACHE
	Map_buildFullMapCache(self);
#endif
}
void Map_initStreaming(Map* self){
	self->m_mapLoaded = false;
	self->bufferX = 0;
	self->bufferZ = 0;
}
void Map_update(Map* self){
	Map_updateDoors(self);
}
bool Map_isDoor(Map* self, int8_t cellX, int8_t cellZ){
	return Map_tileIsDoor(Map_getTile(self, cellX, cellZ));
}
bool Map_isBlocked(Map* self, int8_t cellX, int8_t cellZ){
	uint8_t tile = Map_getTile(self, cellX, cellZ);

	if(tile == MAP_OUT_OF_BOUNDS)
		return true;

	// Check if self is a wall
	if(Map_tileIsWall(tile))
		return true;

	// Check if self is a blocking decoration
	if((tile >= Tile_FirstBlockingDecoration && tile <= Tile_LastBlockingDecoration))
		return true;

	// Check if the door is closed
	{
		Door door;
		if(World_getDoorAt(cellX, cellZ, &door) && (door.type == DoorType_SecretPushWall || door.open < 16))
		{
			return true;
		}
	}

	return false;
}
bool Map_isSolid(Map* self, int8_t cellX, int8_t cellZ){
	return Map_tileIsWall(Map_getTile(self, cellX, cellZ));
}
uint8_t Map_getTextureId(Map* self, int8_t cellX, int8_t cellZ){
	uint8_t tile = Map_getTile(self, cellX, cellZ);
	if(tile == MAP_OUT_OF_BOUNDS)
		return 0;
	return tile - 1;
}
uint8_t Map_getTile(Map* self, int8_t x, int8_t z){
	if(x < 0 || z < 0 || x >= MAP_SIZE || z >= MAP_SIZE)
	{
		return MAP_OUT_OF_BOUNDS;
	}

	if(x < self->bufferX || z < self->bufferZ || x >= self->bufferX + MAP_BUFFER_SIZE || z >= self->bufferZ + MAP_BUFFER_SIZE)
	{
		return Map_readRawTile(self, x, z);
	}

	return Map_getTileFast(self, x, z);
}
void Map_streamData(Map* self, uint8_t* buffer, uint8_t orientation, int8_t x, int8_t z, int8_t length){
	(void)self;
	if(x < 0 || z < 0 || x >= MAP_SIZE || z >= MAP_SIZE || length <= 0)
	{
		for(int8_t n = 0; n < length; n++)
		{
			buffer[n * 2] = MAP_OUT_OF_BOUNDS;
			buffer[n * 2 + 1] = 0;
		}
		return;
	}

	WolfSpi_readEx(WOLF_SPI_USER_SECTION_MAP_STREAM, WOLF_SPI_BANK_LEVEL, Map_spiPairOffset(orientation, x, z), buffer, (uint16_t)length * 2);
}


uint8_t Map_readRawTile(Map* self, int8_t x, int8_t z){
	uint8_t pair[2];
	if(x < 0 || z < 0 || x >= MAP_SIZE || z >= MAP_SIZE)
	{
		return MAP_OUT_OF_BOUNDS;
	}
	Map_streamData(self, pair, MapRead_Horizontal, x, z, 1);
	return pair[0];
}


#if WOLF3D_SEEN_WALL_BITSET
static uint16_t Map_seenWallBitIndex(int8_t x, int8_t z)
{
	uint8_t sx = (uint8_t)x / WOLF3D_SEEN_WALL_GRANULARITY;
	uint8_t sz = (uint8_t)z / WOLF3D_SEEN_WALL_GRANULARITY;
	return (uint16_t)sz * WOLF3D_SEEN_WALL_DIM + sx;
}

#if WOLF3D_SEEN_WALL_SPI
static uint16_t Map_seenWallSpiAddr(uint16_t byteIndex)
{
	return (uint16_t)(WOLF_SPI_SEEN_WALL_ADDR + byteIndex);
}
#endif

void Map_clearSeenWalls(Map* self)
{
#if MAP_SEEN_BYTE_CACHE
    Map_seenByteIndex = 255;
#endif
#if WOLF3D_SEEN_WALL_SPI
	(void)self;
	WolfSpi_fillEx(WOLF_SPI_USER_SECTION_MAP_SEEN_CLEAR, WOLF_SPI_BANK_LEVEL, WOLF_SPI_SEEN_WALL_ADDR, 0, WOLF3D_SEEN_WALL_BYTES);
#else
	memset(self->m_seenWalls, 0, sizeof(self->m_seenWalls));
#endif
}

void Map_markSeenWall(Map* self, int8_t x, int8_t z)
{
	if(x < 0 || z < 0 || x >= MAP_SIZE || z >= MAP_SIZE)
	{
		return;
	}
	uint16_t bitIndex = Map_seenWallBitIndex(x, z);
	uint16_t byteIndex = bitIndex >> 3;
	uint8_t mask = (uint8_t)(1u << (bitIndex & 7));
#if WOLF3D_SEEN_WALL_SPI
	uint8_t value;
	(void)self;
#if MAP_SEEN_BYTE_CACHE
    if(Map_seenByteIndex == byteIndex)
        value = Map_seenByteValue;
    else
#endif
	WolfSpi_readEx(WOLF_SPI_USER_SECTION_MAP_SEEN_MARK_RD, WOLF_SPI_BANK_LEVEL, Map_seenWallSpiAddr(byteIndex), &value, 1);
	if((value & mask) == 0)
	{
		value |= mask;
		WolfSpi_writeEx(WOLF_SPI_USER_SECTION_MAP_SEEN_MARK_WR, WOLF_SPI_BANK_LEVEL, Map_seenWallSpiAddr(byteIndex), &value, 1);
	}
#if MAP_SEEN_BYTE_CACHE
    Map_seenByteIndex = (uint8_t)byteIndex;
    Map_seenByteValue = value;
#endif
#else
	self->m_seenWalls[byteIndex] |= mask;
#endif
}

bool Map_isWallSeen(Map* self, int8_t x, int8_t z)
{
	if(x < 0 || z < 0 || x >= MAP_SIZE || z >= MAP_SIZE)
	{
		return false;
	}
	uint16_t bitIndex = Map_seenWallBitIndex(x, z);
	uint16_t byteIndex = bitIndex >> 3;
	uint8_t mask = (uint8_t)(1u << (bitIndex & 7));
#if WOLF3D_SEEN_WALL_SPI
	uint8_t value;
	(void)self;
	WolfSpi_readEx(WOLF_SPI_USER_SECTION_MAP_SEEN_QUERY, WOLF_SPI_BANK_LEVEL, Map_seenWallSpiAddr(byteIndex), &value, 1);
	return (value & mask) != 0;
#else
	return (self->m_seenWalls[byteIndex] & mask) != 0;
#endif
}
#endif

#if WOLF3D_FULL_MAP_RAM_CACHE
void Map_buildFullMapCache(Map* self)
{
	for(uint8_t z = 0; z < MAP_SIZE; z++)
	{
		for(uint8_t x = 0; x < MAP_SIZE; x++)
		{
			uint8_t pair[2];
			Map_streamData(self, pair, MapRead_Horizontal, x, z, 1);
			self->m_fullMap[(uint16_t)z * MAP_SIZE + x] = pair[0];
		}
	}
}
#endif
uint8_t Map_streamIn(Map* self, uint8_t tile, uint8_t metadata, int8_t x, int8_t z){
	(void)self;
	(void)metadata;
	(void)x;
	(void)z;

	if(tile >= Tile_FirstItem && tile <= Tile_LastItem)
	{
		return Tile_Empty;
	}

	if(tile >= Tile_FirstActor && tile <= Tile_LastActor)
	{
		return Tile_Empty;
	}

	if(tile == Tile_SecretPushWall)
	{
		return Tile_Empty;
	}

	return tile;
}

void Map_updateHorizontalSlice(Map* self, int8_t offsetZ){
	Map_streamData(self, self->m_streamBuffer, MapRead_Horizontal, self->bufferX, self->bufferZ + offsetZ, MAP_BUFFER_SIZE);

	int8_t targetZ	= (self->bufferZ + offsetZ) & 0xf;

	for(int8_t x = 0; x < MAP_BUFFER_SIZE; x++)
	{
		int8_t targetX = (self->bufferX + x) & 0xf;
		uint8_t read = Map_streamIn(self, self->m_streamBuffer[x * 2], self->m_streamBuffer[x * 2 + 1], self->bufferX + x, self->bufferZ + offsetZ);

		WolfSpi_write(WOLF_SPI_BANK_LEVEL, WOLF_SPI_MAP_WINDOW_ADDR + targetZ * MAP_BUFFER_SIZE + targetX, &read, 1);
	}
}
void Map_updateVerticalSlice(Map* self, int8_t offsetX){
	Map_streamData(self, self->m_streamBuffer, MapRead_Vertical, self->bufferX + offsetX, self->bufferZ, MAP_BUFFER_SIZE);

	int8_t targetX = (self->bufferX + offsetX) & 0xf;

	for(int8_t z = 0; z < MAP_BUFFER_SIZE; z++)
	{
		int8_t targetZ = (self->bufferZ + z) & 0xf;
		uint8_t read = Map_streamIn(self, self->m_streamBuffer[z * 2], self->m_streamBuffer[z * 2 + 1], self->bufferX + offsetX, self->bufferZ + z);

		WolfSpi_write(WOLF_SPI_BANK_LEVEL, WOLF_SPI_MAP_WINDOW_ADDR + targetZ * MAP_BUFFER_SIZE + targetX, &read, 1);
	}
}
void Map_updateEntireBuffer(Map* self){
	for(int8_t n = 0; n < MAP_BUFFER_SIZE; n++)
	{
		Map_updateHorizontalSlice(self, n);
	}
}
void Map_updateBufferPosition(Map* self, int8_t newX, int8_t newZ){
	if(newX < 0)
		newX = 0;
	if(newZ < 0)
		newZ = 0;
	if(newX > MAP_SIZE - MAP_BUFFER_SIZE)
		newX = MAP_SIZE - MAP_BUFFER_SIZE;
	if(newZ > MAP_SIZE - MAP_BUFFER_SIZE)
		newZ = MAP_SIZE - MAP_BUFFER_SIZE;
	
	if(engine.gameState == GameState_Loading || newX <= self->bufferX - MAP_BUFFER_SIZE || newX >= self->bufferX + MAP_BUFFER_SIZE
	|| newZ <= self->bufferZ - MAP_BUFFER_SIZE || newZ >= self->bufferZ + MAP_BUFFER_SIZE)
	{
		self->bufferX = newX;
		self->bufferZ = newZ;
		WARNING("Updating entire buffer at %d %d\n", self->bufferX, self->bufferZ);
		Map_updateEntireBuffer(self);
		return;
	}

	if(self->bufferX == newX && self->bufferZ == newZ)
		return;

	while(self->bufferX < newX)
	{
		self->bufferX ++;
		Map_updateVerticalSlice(self, MAP_BUFFER_SIZE - 1);
	}
	while(self->bufferX > newX)
	{
		self->bufferX --;
		Map_updateVerticalSlice(self, 0);
	}
	while(self->bufferZ < newZ)
	{
		self->bufferZ ++;
		Map_updateHorizontalSlice(self, MAP_BUFFER_SIZE - 1);
	}
	while(self->bufferZ > newZ)
	{
		self->bufferZ --;
		Map_updateHorizontalSlice(self, 0);
	}
}
void Map_updateDoors(Map* self){
	(void)self;
	World_updateDoors(&engine.world);
}

void Map_streamInDoor(Map* self, uint8_t type, uint8_t metadata, int8_t x, int8_t z){
	(void)self;
	World_createDoor(type, metadata, x, z);
}

void Map_openDoorsAtForPlayer(Map* self, int8_t x, int8_t z, int8_t direction, const Player* player){
	(void)self;
	if(direction != Direction_None)
	{
		if(Map_getTile(&engine.map, x, z) == Tile_ExitSwitchWall)
		{
			Platform_playSound(Sound_LevelDone);
			Platform_stopMusic();
			engine.exitTile = Map_getTile(&engine.map, WORLD_TO_CELL(player->x), WORLD_TO_CELL(player->z));
			engine.gameState = GameState_FinishedLevel;
			return;
		}
	}

	World_openDoorAtForPlayer(x, z, direction, player);
}

void Map_openDoorsAt(Map* self, int8_t x, int8_t z, int8_t direction){
	Map_openDoorsAtForPlayer(self, x, z, direction, Engine_playerForNetworkSlot(0));
}

void Door_update(Door* self){
	switch(self->state)
	{
	case DoorState_PushNorth:
	case DoorState_PushEast:
	case DoorState_PushSouth:
	case DoorState_PushWest:
		self->open++;
		if(self->open == CELL_SIZE)
		{
			self->open = 0;
			int8_t offX = pgm_read_byte(&PushWallDirections[(self->state - DoorState_FirstPushWallState) * 2]);
			int8_t offZ = pgm_read_byte(&PushWallDirections[(self->state - DoorState_FirstPushWallState) * 2 + 1]);

			self->x += offX;
			self->z += offZ;
			if(!Map_isValid(&engine.map, self->x + offX, self->z + offZ) || Map_isBlocked(&engine.map, self->x + offX, self->z + offZ))
			{
				self->state = DoorState_Idle;
			}
		}
		break;
	case DoorState_Opening:
		if(self->open < DOOR_MAX_OPEN)
		{
			self->open ++;
		}
		else self->state = DoorState_Closing;
		break;
	case DoorState_Closing:
		if(self->open > 0)
		{
			self->open --;
			if(self->open == 16)
			{
				Platform_playSoundCell(Sound_CloseDoor, self->x, self->z);
			}
		}
		else self->state = DoorState_Idle;
		break;
	}
}

bool Map_isClearLine(Map* self, int16_t x1, int16_t z1, int16_t x2, int16_t z2)
/*{
	int cellX = x1 / CELL_SIZE;
	int cellZ = z1 / CELL_SIZE;
	int targetCellX = x2 / CELL_SIZE;
	int targetCellZ = z2 / CELL_SIZE;
	int16_t x = x1;
	int16_t z = z1;
	int16_t dx = x2 - x1;
	int16_t dz = z2 - z1;
	int16_t tx, tz;

	while(1)
	{
		if(cellX == targetCellX && cellZ == targetCellZ)
			return true;

		if(dx < 0)
		{
			tx = (x - cellX * CELL_SIZE) / -dx;
		}
		else if(dx > 0)
		{
			tx = ((cellX + 1) * CELL_SIZE - x) / dx;
		}
		else tx = 0;

		if(dz < 0)
		{
			tz = (z - cellZ * CELL_SIZE) / -dz;
		}
		else if(dz > 0)
		{
			tz = ((cellZ + 1) * CELL_SIZE - z) / dz;
		}
		else tz = 0;

	}

	return true;
}
*/
{
/*    int         x1,y1,xt1,yt1,x2,y2,xt2,yt2;
    int         x,y;
    int         xdist,ydist,xstep,ystep;
    int         partial,delta;
    int32_t     ltemp;
    int         xfrac,yfrac,deltafrac;
    unsigned    value,intercept;
	*/
	int cellX1 = WORLD_TO_CELL(x1);
	int cellX2 = WORLD_TO_CELL(x2);
	int cellZ1 = WORLD_TO_CELL(z1);
	int cellZ2 = WORLD_TO_CELL(z2);

    int xdist = mabs(cellX2 - cellX1);

	int partial, delta;
	int deltafrac;
	int xfrac, zfrac;
	int xstep, zstep;
	int32_t ltemp;
	int x, z;

    if (xdist > 0)
    {
        if (cellX2 > cellX1)
        {
            partial = (CELL_TO_WORLD(cellX1 + 1) - x1);
            xstep = 1;
        }
        else
        {
            partial = (x1 - CELL_TO_WORLD(cellX1));
            xstep = -1;
        }

        deltafrac = mabs(x2 - x1);
        delta = z2 - z1;
        ltemp = ((int32_t)delta * CELL_SIZE) / deltafrac;
        if (ltemp > 0x7fffl)
            zstep = 0x7fff;
        else if (ltemp < -0x7fffl)
            zstep = -0x7fff;
        else
            zstep = ltemp;
        zfrac = z1 + (((int32_t)zstep*partial) / CELL_SIZE);

        x = cellX1 + xstep;
        cellX2 += xstep;
        do
        {
            z = WORLD_TO_CELL(zfrac);
            zfrac += zstep;

            int8_t checkX = x;
            int8_t checkZ = z;
            x += xstep;

            if (Map_isBlocked(self, checkX, checkZ))
                return false;

            //
            // see if the door is open enough
            //
            /*value &= ~0x80;
            intercept = yfrac-ystep/2;

            if (intercept>doorposition[value])
                return false;*/

        } while (x != cellX2);
    }

    int zdist = mabs(cellZ2 - cellZ1);

    if (zdist > 0)
    {
        if (cellZ2 > cellZ1)
        {
            partial = (CELL_TO_WORLD(cellZ1 + 1) - z1);
            zstep = 1;
        }
        else
        {
            partial = (z1 - CELL_TO_WORLD(cellZ1));
            zstep = -1;
        }

        deltafrac = mabs(z2 - z1);
        delta = x2 - x1;
        ltemp = ((int32_t)delta * CELL_SIZE)/deltafrac;
        if (ltemp > 0x7fffl)
            xstep = 0x7fff;
        else if (ltemp < -0x7fffl)
            xstep = -0x7fff;
        else
            xstep = ltemp;
        xfrac = x1 + (((int32_t)xstep*partial) / CELL_SIZE);

        z = cellZ1 + zstep;
        cellZ2 += zstep;
        do
        {
            x = WORLD_TO_CELL(xfrac);
            xfrac += xstep;

            int8_t checkX = x;
            int8_t checkZ = z;
            z += zstep;

            if (Map_isBlocked(self, checkX, checkZ))
                return false;

            //
            // see if the door is open enough
            //
            /*value &= ~0x80;
            intercept = xfrac-xstep/2;

            if (intercept>doorposition[value])
                return false;*/
        } while (z != cellZ2);
    }

    return true;
}
bool Map_placeItem(Map* self, uint8_t type, int8_t x, int8_t z, uint8_t spawnId){
	(void)self;
	return World_createItem(type, x, z, spawnId);
}

/* The draw buffer is idle during deferred scene setup. Its first 256 bytes
 * hold a fresh toroidal map window; the next 256 hold wall descriptors
 * (one plane per descriptor byte in the RAM-only path);
 * the remaining 512 reserve global row slots for the source region's
 * conservative visibility mask. Only the rows visited this draw are fetched.
 * The display ISR scans the separate front_buffer. Never retain this snapshot
 * across updates or level loads. Only the descriptor planes survive the
 * partial background fill, until each raster column consumes them. */
#if WOLF3D_RENDER_BATCHING
static uint8_t Map_renderSnapshotActive;
#endif
void Map_beginRenderSnapshot(void)
{
#if MAP_SEEN_BYTE_CACHE
    /* Start each draw from the current SPI bitmap, including debug fixtures. */
    Map_seenByteIndex = 255;
#endif
#if WOLF3D_RENDER_BATCHING
    for(uint16_t offset = 0; offset < 256; offset += 64)
        WolfSpi_read(WOLF_SPI_BANK_LEVEL, WOLF_SPI_MAP_WINDOW_ADDR + offset, sBuffer + offset, 64);
    uint16_t region = (WORLD_TO_CELL(engine.player.z) >> 1)*32
                    + (WORLD_TO_CELL(engine.player.x) >> 1);
    uint8_t bank = WOLF_SPI_PVS_BANK + (region >> 7);
    uint16_t base = (uint16_t)(region & 127)*512;
#if !defined(WOLF3D_REFERENCE_MAP_ACCESS)
    /* Only these rows are visited by the near window and its four-cell
     * border. Preserve global row offsets so the existing PVS lookup is exact. */
    uint16_t offset = (uint16_t)max(0, engine.map.bufferZ - 4)*8;
    uint16_t end = (uint16_t)min(MAP_SIZE, engine.map.bufferZ + MAP_BUFFER_SIZE + 4)*8;
    while(offset < end)
    {
        uint8_t count = (uint8_t)min(64, end-offset);
        WolfSpi_read(bank, base + offset, sBuffer + 512 + offset, count);
        offset += count;
    }
#else
    for(uint16_t offset = 0; offset < 512; offset += 64)
        WolfSpi_read(bank, base + offset, sBuffer + 512 + offset, 64);
#endif
    Map_renderSnapshotActive = 1;
#endif
}
void Map_endRenderSnapshot(void)
{
#if WOLF3D_RENDER_BATCHING
    Map_renderSnapshotActive = 0;
#endif
}

uint8_t Map_getTileFast(Map* self, int8_t cellX, int8_t cellZ)
{
    uint8_t tile;
    (void)self;
#if !defined(WOLF3D_REFERENCE_MAP_ACCESS)
    /* Toroidal 16x16 window: the low nibbles form one byte-sized index. */
    uint8_t offset = (uint8_t)(((uint8_t)cellZ << 4) | ((uint8_t)cellX & 15));
#else
    uint16_t offset = (cellZ & 15)*16 + (cellX & 15);
#endif
#if WOLF3D_RENDER_BATCHING
    if(Map_renderSnapshotActive)
        return sBuffer[offset];
#endif
    WolfSpi_read(WOLF_SPI_BANK_LEVEL, WOLF_SPI_MAP_WINDOW_ADDR + offset, &tile, 1);
    return tile;
}
