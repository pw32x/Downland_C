#ifndef COLLISION_INCLUDE_H
#define COLLISION_INCLUDE_H

#include "base_types.h"

// The terrain collision maps (see tools/make_vectrex_data.py): the chambers' maps, at the end of
// the cartridge (COLLISION_REGION_ADDRESS).

// Makes a screen's map the one the game reads (a game room number: chambers 0 to 9, the title
// screen or the get ready screen, which have none)
void collision_setScreen(dl_u8 roomNumber);

#endif
