#include "physics_utils.h"
#include "base_defines.h"
#include "game_data.h"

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

dl_u8 testTerrainCollision(dl_u8 x, dl_u8 y, const dl_u16* objectCollisionMasks)
{
	// The sensor checks two bytes of the background, side by side, which is eight pixels.
	// The objects' sensors reach as far as five pixels to the right of x. If the two bytes
	// started at the byte that holds x, and x was the last pixel in that byte, the sensor
	// would run past the second byte. Starting at the byte that holds the pixel just to the
	// right of x keeps the whole sensor inside the two bytes.
	CleanBackgroundPosition background = CLEAN_BACKGROUND_POSITION(GET_FRAMEBUFFER_LOCATION((dl_u8)(x + 1), (dl_u16)y));

	// different masks for different x pixel positions
	dl_u16 objectCollisionMask = objectCollisionMasks[x & 0x3];

	return terrainTest(CLEAN_BACKGROUND_READ(background, 0) & GET_HIGH_BYTE(objectCollisionMask)) |
		   terrainTest(CLEAN_BACKGROUND_READ(background, 1) & GET_LOW_BYTE(objectCollisionMask));
}
