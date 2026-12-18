#ifndef ROOM_BACKGROUNDS_INCLUDE_H
#define ROOM_BACKGROUNDS_INCLUDE_H

#include "base_types.h"
#include "base_defines.h"

// the display lists are, for each zone, a byte count then that many bytes of five byte entries,
// for characters or graphics.
// Player two's can carry on in player one's (see ZONE_ENTRIES_CONTINUE_AT).
typedef struct
{
	const dl_u8* collisionTileMap; // 32 x 24 terrain tiles
	const dl_u8* playerOneDisplayLists;
	const dl_u8* playerTwoDisplayLists;
} RoomBackground;

// in room_data.c, made by make_atari7800_data.py
extern const RoomBackground roomBackgrounds[NUM_ROOMS_PLUS_TITLESCREN];
extern const RoomBackground getReadyBackground;

#endif
