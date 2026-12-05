// The terrain collision maps.
//
// The game reads its clean background (32 bytes x 192 rows) through cleanBackground_read
// and cleanBackground_testTerrainAt. Here it is kept as tiles: the part the levels
// use (COLLISION_ROWS rows from COLLISION_FIRST_ROW, COLLISION_COLUMNS bytes from
// COLLISION_FIRST_COLUMN) is cut into tiles of 8 rows of 1 byte; a screen's map gives a tile
// number for each. Anything outside that part reads as empty.
//
// Only the chambers have maps: on the title screen and the get ready screen nothing tests the
// terrain but the drops' rope test when they spawn, which finds nothing there either (no ropes),
// and how far the drops fall comes from the fall table. Their backgrounds read as empty.

#include "collision.h"

#include "base_defines.h"
#include "game_data.h"
#include "collision_maps.h"
#include "drop_falls.h"
#include "physics_utils.h"

#define BACKGROUND_PITCH_SHIFT      5
#define BACKGROUND_COLUMN_MASK      0x1f
#define PIXELS_PER_BYTE_SHIFT       2       // the game's x is in pixels of 2 bits, 4 to a byte
#define TILE_ROW_SHIFT              3
#define TILE_ROW_MASK               7

#define COLLISION_REGION            ((const dl_u8*)COLLISION_REGION_ADDRESS)
#define TILES                       COLLISION_REGION    // the tiles start the region

static const dl_u8* currentMap;
static const dl_u8* const* currentDropFalls;

void collision_setScreen(dl_u8 roomNumber)
{
    dl_u8 screen = roomNumber == GET_READY_ROOM_INDEX ? COLLISION_SCREEN_GET_READY : roomNumber;
    dl_u8 slot = collisionMapSlots[screen];

    currentDropFalls = dropFallTables[screen];
    if (slot == COLLISION_NO_MAP)
    {
        currentMap = NULL;
        return;
    }
    currentMap = COLLISION_REGION + COLLISION_MAPS_OFFSET + (dl_u16)slot * COLLISION_MAP_BYTES;
}

dl_u8 dropFalls_lookup(dl_u8 spawnAreaIndex, dl_u8 pointIndex)
{
    return currentDropFalls[spawnAreaIndex][pointIndex];
}

__attribute__((noinline)) dl_u8 cleanBackground_read(dl_u16 position)
{
    // rows and columns before the kept part wrap round to large numbers
    dl_u8 row = (dl_u8)((dl_u8)(position >> BACKGROUND_PITCH_SHIFT) - COLLISION_FIRST_ROW);
    dl_u8 column = (dl_u8)((dl_u8)(position & BACKGROUND_COLUMN_MASK) - COLLISION_FIRST_COLUMN);
    dl_u8 value = 0;

    if (row < COLLISION_ROWS && column < COLLISION_COLUMNS && currentMap != NULL)
    {
        dl_u8 tile = currentMap[(dl_u16)(row >> TILE_ROW_SHIFT) * COLLISION_COLUMNS + column];
        value = TILES[((dl_u16)tile << TILE_ROW_SHIFT) + (row & TILE_ROW_MASK)];
    }

    return value;
}

__attribute__((noinline)) dl_u8 cleanBackground_testTerrainAt(dl_u8 x, dl_u8 y, dl_u8 firstMask, dl_u8 secondMask)
{
    // GET_FRAMEBUFFER_LOCATION(x, y) is the byte (x >> 2) of row y, where a byte past the end
    // of the row is on the next one; its row and column, kept to 8 bits as cleanBackground_read
    // keeps them
    dl_u8 byteX = (dl_u8)(x >> PIXELS_PER_BYTE_SHIFT);
    dl_u8 row = (dl_u8)(y + (dl_u8)(byteX >> BACKGROUND_PITCH_SHIFT) - COLLISION_FIRST_ROW);
    dl_u8 column = (dl_u8)((dl_u8)(byteX & BACKGROUND_COLUMN_MASK) - COLLISION_FIRST_COLUMN);
    dl_u8 result = 0;

    if (row < COLLISION_ROWS && currentMap != NULL)
    {
        // both bytes are on the same row of tiles (the byte after the end of a screen row is the
        // first of the next, outside the kept part, which reads as empty like the end of a row)
        const dl_u8* mapRow = currentMap + (dl_u16)(row >> TILE_ROW_SHIFT) * COLLISION_COLUMNS;
        const dl_u8* tileRow = TILES + (row & TILE_ROW_MASK);

        if (column < COLLISION_COLUMNS)
        {
            result = terrainTestResults[tileRow[(dl_u16)mapRow[column] << TILE_ROW_SHIFT] & firstMask];
        }
        column++;
        if (column < COLLISION_COLUMNS)
        {
            result = (dl_u8)(result | terrainTestResults[tileRow[(dl_u16)mapRow[column] << TILE_ROW_SHIFT] & secondMask]);
        }
    }

    return result;
}
