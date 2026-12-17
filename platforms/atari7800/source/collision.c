#include "collision.h"

#include "base_defines.h"
#include "game_data.h"
#include "physics_utils.h"
#include "terrain_tiles.h"

// a framebuffer location is row * 32 + column. The high byte is the tile row. The low byte is
// the row within the tile (top 3 bits) and the column (low 5 bits).
#define TILE_ROW_COUNT                  24
#define COLUMN_MASK                     0x1f
#define ROW_IN_TILE_SHIFT               5
#define LOCATION_TO_MAP_ROW_SHIFT       3   // location >> 3, without the column bits, is tile row * 32

// in room_data.c
extern const dl_u8* const collisionTileRowStarts[TERRAIN_TILE_HEIGHT];

// terrain_test.s reads this too
const dl_u8* collisionTileMap;

void collision_setTileMap(const dl_u8* tileMap)
{
	collisionTileMap = tileMap;
}

dl_u8 cleanBackground_read(dl_u16 framebufferLocation)
{
	dl_u8 lowByte = GET_LOW_BYTE(framebufferLocation);
	const dl_u8* tileMapRow;

	// below the screen is empty. The player can fall that far.
	if (GET_HIGH_BYTE(framebufferLocation) >= TILE_ROW_COUNT)
	{
		return 0;
	}

	tileMapRow = collisionTileMap + ((framebufferLocation >> LOCATION_TO_MAP_ROW_SHIFT) & ~(dl_u16)COLUMN_MASK);

	return collisionTileRowStarts[lowByte >> ROW_IN_TILE_SHIFT][tileMapRow[lowByte & COLUMN_MASK]];
}

// terrain_test.s jumps here at the right edge, where the second byte is on the next line
dl_u8 testTerrainAcrossLines(dl_u8 x, dl_u8 y, dl_u8 firstMask, dl_u8 secondMask)
{
	dl_u16 location = GET_FRAMEBUFFER_LOCATION(x, (dl_u16)y);

	return terrainTestResults[cleanBackground_read(location) & firstMask] |
		   terrainTestResults[cleanBackground_read(location + 1) & secondMask];
}
