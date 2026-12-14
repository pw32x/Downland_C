#include "base_defines.h"
#include "game_data.h"
#include "terrain_tiles.h"

#ifdef CLEAN_BACKGROUND_FROM_TILES

// A framebuffer location is row * 32 + column. Its high byte is the tile row, and its low
// byte holds the row within the tile (top 3 bits) and the column (low 5 bits).
#define TILE_ROW_COUNT 24
#define COLUMN_MASK 0x1f
#define ROW_IN_TILE_SHIFT 5
#define LOCATION_TO_MAP_ROW_SHIFT 3 // location >> 3, without the column bits, is tile row * 32

// where each row of the terrain tiles starts. Picking a row from a table is quicker than
// working out its address.
static const dl_u8* const terrainTileRowStarts[TERRAIN_TILE_HEIGHT] =
{
	&terrainTileRows[0][0], &terrainTileRows[1][0], &terrainTileRows[2][0], &terrainTileRows[3][0],
	&terrainTileRows[4][0], &terrainTileRows[5][0], &terrainTileRows[6][0], &terrainTileRows[7][0],
};

static const TileMapEntry* currentTileMap;

void cleanBackground_setTileMap(const TileMapEntry* tileMap)
{
	currentTileMap = tileMap;
}

dl_u8 cleanBackground_read(dl_u16 framebufferLocation)
{
	dl_u8 lowByte = GET_LOW_BYTE(framebufferLocation);
	const TileMapEntry* tileMapRow;

	// below the screen is empty. The player can fall that far.
	if (GET_HIGH_BYTE(framebufferLocation) >= TILE_ROW_COUNT)
	{
		return 0;
	}

	tileMapRow = currentTileMap + ((framebufferLocation >> LOCATION_TO_MAP_ROW_SHIFT) & ~(dl_u16)COLUMN_MASK);

	// cast to dl_u8: there are fewer than 256 tiles, and the 16 bit entries' flags are never set
	return terrainTileRowStarts[lowByte >> ROW_IN_TILE_SHIFT][(dl_u8)tileMapRow[lowByte & COLUMN_MASK]];
}

#endif
