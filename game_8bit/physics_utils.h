#ifndef PHYSICS_UTILS_INCLUDE_H
#define PHYSICS_UTILS_INCLUDE_H

#include "base_types.h"

// what terrainTestResults and testTerrainCollision give: either of these, or both
#define VINE_FOUND 0x10
#define TERRAIN_FOUND 0x1

#define TOUCHES_VINE(v) (v & VINE_FOUND)
#define TOUCHES_TERRAIN(v) (v & TERRAIN_FOUND)

// for each background byte, whether it holds terrain or vine
extern const dl_u8 terrainTestResults[256];

dl_u8 testTerrainCollision(dl_u8 x, dl_u8 y, const dl_u16* objectCollisionMasks);

#endif