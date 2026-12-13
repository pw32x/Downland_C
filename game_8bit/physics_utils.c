#include "physics_utils.h"
#include "base_defines.h"
#include "game_data.h"

const dl_u8 collisionCheckXOffsets[4] = { 0, 0, 0, 1 };

// like FIND_TERRAIN_PIXELS, but for vines
#define FIND_VINE_PIXELS(pixels) ((pixels) & ((pixels) >> 1))

// Says whether any of a background byte's four pixels are terrain or vine.
// converted from TerrainCollisionTest in the disassembly
dl_u8 terrainTest(dl_u8 pixelData)
{
	dl_u8 result = 0;

	if (FIND_VINE_PIXELS(pixelData) & LOW_BIT_OF_EACH_PIXEL)
	{
		result = VINE_FOUND;
	}

	if (FIND_TERRAIN_PIXELS(pixelData) & LOW_BIT_OF_EACH_PIXEL)
	{
		result |= TERRAIN_FOUND;
	}

	return result;
}

dl_u8 testTerrainCollision(dl_u16 x, 
						dl_u16 y, 
						dl_u16 yOffset, 
						const dl_u16* objectCollisionMasks)
{
	dl_u8 pixelX = GET_HIGH_BYTE(x);
	dl_u8 tableIndex = pixelX & 0x3;
	dl_u8 collectionCheckXOffset = collisionCheckXOffsets[tableIndex]; // offset the x byte position depending on x pixel position
	dl_u16 objectCollisionMask = objectCollisionMasks[tableIndex]; // different masks for different x pixel positions

	dl_u8 sensorX = pixelX + collectionCheckXOffset;
	dl_u8 sensorY = GET_HIGH_BYTE(y) + yOffset;

	dl_u16 framebufferPosition = GET_FRAMEBUFFER_LOCATION(sensorX, sensorY);

	dl_u8 firstResult = terrainTest(gameData_cleanBackground[framebufferPosition] & GET_HIGH_BYTE(objectCollisionMask));
	dl_u8 secondResult = terrainTest(gameData_cleanBackground[framebufferPosition + 1] & GET_LOW_BYTE(objectCollisionMask));

	return firstResult | secondResult;
}
