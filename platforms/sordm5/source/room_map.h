// The current room's tile map, unpacked into RAM: the screen shows it, and the game's terrain
// collisions read the clean background through it (cleanBackground_read, declared in
// game_m5/game_data.h). See tools/make_m5_data.py.

#ifndef ROOM_MAP_INCLUDE_H
#define ROOM_MAP_INCLUDE_H

#include "base_types.h"
#include "graphics.h"

// the title screen's map, which the get ready screen uses too
#define TITLE_SCREEN_MAP_INDEX  10

extern dl_u8 roomMap[ROOM_MAP_SIZE];

// the background's tiles: 8 rows of a byte of the clean background each, unpacked at startup
extern dl_u8 backgroundTiles[BACKGROUND_TILES_SIZE];

// unpacks the background's tiles into backgroundTiles
void roomMap_unpackTiles(void);

// unpacks the sprite sheets into backgroundTiles, to load them before the tiles go there
void roomMap_unpackSpriteSheets(void);

// unpacks a room's map (a chamber's number, or TITLE_SCREEN_MAP_INDEX) into roomMap
void roomMap_unpack(dl_u8 mapIndex);

// the text the clean background has on top of the map: none in the chambers, the title
// screen's text on the title screen and the get ready text on the get ready screen
void roomMap_setText(const TextOverlay* texts, dl_u8 textCount);

#endif
