#ifndef PHYSICS_UTILS_INCLUDE_H
#define PHYSICS_UTILS_INCLUDE_H

#include "base_types.h"

// what terrainTest and testTerrainCollision return: either of these, or both
#define VINE_FOUND 0x10
#define TERRAIN_FOUND 0x1

#define TOUCHES_VINE(v) (v & VINE_FOUND)
#define TOUCHES_TERRAIN(v) (v & TERRAIN_FOUND)

// Each background byte is four pixels of two bits: 01 is terrain and 11 is a vine. This sets a
// pixel's low bit if it's terrain, by comparing it with its high bit. The other bits of the
// result mean nothing, so mask it with LOW_BIT_OF_EACH_PIXEL.
#define FIND_TERRAIN_PIXELS(pixels) ((pixels) & (dl_u8)~((pixels) >> 1))
#define LOW_BIT_OF_EACH_PIXEL 0x55 // 01010101b

dl_u8 terrainTest(dl_u8 pixelData);

dl_u8 testTerrainCollision(dl_u16 x, 
						dl_u16 y, 
						dl_u16 yOffset, 
						const dl_u16* objectCollisionMasks);

#endif