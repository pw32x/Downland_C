#ifndef COLLISION_ROWS_INCLUDE_H
#define COLLISION_ROWS_INCLUDE_H

#include "base_types.h"
#include "base_defines.h"
#include "pickup_types.h"

#define PLAYER_TESTED_ROWS	5
#define OBJECT_ROWS			10 // the pickups' height. the others end in blank rows

// why each row is split into a byte of high bits and a byte of low bits:
//
// a sprite row is 8 pixels at 2 bits per pixel, 16 bits in all. to test an object against
// the player, we shift the object's row over by how many pixels apart they are.
//
// example: a row of the ball, 3 pixels right of the player.
//
//   pixel:          0  1  2  3  4  5  6  7
//   2 bits a pixel: 00 00 11 01 01 10 00 00
//
// kept like that, moving it 3 pixels is a 6 bit shift of all 16 bits. an 8-bit cpu shifts
// 16 bits one bit at a time, with 2 instructions per bit: shift the first byte, then carry
// into the second. that's 12 shift instructions.
//
//   00 00 11 01 01 10 00 00 >> 6 = 00 00 00 00 00 11 01 01
//
// split, each pixel is 1 bit in each byte:
//
//   pixel:     01234567
//   high bits: 00100100
//   low bits:  00111000
//
// moving it 3 pixels is a 3 bit shift of each byte, 6 shift instructions. no carry between
// the bytes.
//
//   high bits: 00100100 >> 3 = 00000100
//   low bits:  00111000 >> 3 = 00000111
//
// put back together, pixels 5, 6 and 7 are 11, 01 and 01, the same as the 16 bit shift.
//
// so it's half the shifting. and a byte that's all 0 isn't shifted at all. most rows of
// the ball have no high bits, so they take 3 shift instructions instead of 12.

// the original game tests rows 1, 4, 7, 10 and 13 of the player against what's on screen.
// See Player_HasCollision in game/player.c
typedef struct
{
	// the bits inside the collision mask that the player's sprite leaves at 0. an object bit
	// on one of them is a hit
	dl_u8 highBits;
	dl_u8 lowBits;
	dl_u8 mask; // the player's collision mask, one bit per pixel
} PlayerCollisionRow;

// a row of an object's sprite. highBits | lowBits has a bit for each drawn pixel
typedef struct
{
	dl_u8 highBits;
	dl_u8 lowBits;
} ObjectCollisionRow;

extern const PlayerCollisionRow playerCollisionRows[PLAYER_SPRITE_COUNT][PLAYER_TESTED_ROWS];
extern const ObjectCollisionRow ballCollisionRows[BALL_SPRITE_COUNT][OBJECT_ROWS];
extern const ObjectCollisionRow birdCollisionRows[BIRD_SPRITE_COUNT][OBJECT_ROWS];
extern const ObjectCollisionRow dropCollisionRows[OBJECT_ROWS];
extern const ObjectCollisionRow pickupCollisionRows[PICKUP_TYPE_KEY + 1][OBJECT_ROWS];

#endif
