#ifndef SPRITES_INCLUDE_H
#define SPRITES_INCLUDE_H

// sprites are ORed into the screen, like the original
//
// two lists. the moving sprites save what's under them and put it back when erased,
// so they don't wipe the doors and pickups. the doors and pickups are erased by
// copying the clean background back. only one list can save, there's one save buffer
//
// also included by sprites.s

// shared by all the lists
#define SPRITE_ENTRY_COUNT              40

// SpriteList's layout, for the assembly
#define SPRITE_LIST_FIRST_OFFSET        0
#define SPRITE_LIST_END_OFFSET          1
#define SPRITE_LIST_NEXT_OFFSET         2
#define SPRITE_LIST_SAVES_OFFSET        3

#define SPRITE_MAXIMUM_WIDTH            3

// a copy of each frame for each of the 4 pixel positions in a byte
#define SPRITE_SHIFT_COUNT              4
#define SPRITE_SHIFT_MASK               (SPRITE_SHIFT_COUNT - 1)

// game_8bit's Drop, for Sprites_DrawDrops
#define SPRITE_DROP_COUNT               10
#define SPRITE_DROP_SIZE                7
#define SPRITE_DROP_WIGGLE_TIMER_OFFSET 0
#define SPRITE_DROP_Y_HIGH_OFFSET       4
#define SPRITE_DROP_X_OFFSET            5

#ifndef __ASSEMBLER__

#include <stddef.h>

#include "base_types.h"

// the list's sprites are entries first to next. it can fill up to end
typedef struct
{
    dl_u8 first;
    dl_u8 end;
    dl_u8 next;
    dl_u8 savesUnder;
} SpriteList;

static_assert(offsetof(SpriteList, first) == SPRITE_LIST_FIRST_OFFSET, "SpriteList layout");
static_assert(offsetof(SpriteList, end) == SPRITE_LIST_END_OFFSET, "SpriteList layout");
static_assert(offsetof(SpriteList, next) == SPRITE_LIST_NEXT_OFFSET, "SpriteList layout");
static_assert(offsetof(SpriteList, savesUnder) == SPRITE_LIST_SAVES_OFFSET, "SpriteList layout");

#define SPRITE_LIST(firstEntry, capacity, savesUnder) { (firstEntry), (firstEntry) + (capacity), (firstEntry), (savesUnder) }

// in sprites.s
extern dl_u8 spriteSaveNext;

// x 0-127, y 0-191. graphics are already shifted for x, up to 16 rows.
// cut short at the bottom of the screen. skipped if the list or save buffer is full
void Sprites_Draw(SpriteList* list, dl_u8 x, dl_u8 y, const dl_u8* graphics, dl_u8 widthInBytes, dl_u8 rows);

// the wiggling and falling drops with y in firstRow to endRow. up to 10 a frame,
// so this skips the calls from C
void Sprites_DrawDrops(SpriteList* list, dl_u8 firstRow, dl_u8 endRow);

// last drawn first, then empties the list
void Sprites_Erase(SpriteList* list);

// straight copy, no list. for blank parts of the screen
void Sprites_Copy(dl_u8 x, dl_u8 y, const dl_u8* graphics, dl_u8 widthInBytes, dl_u8 rows);

// copies the clean background back over what Sprites_Copy drew
void Sprites_Restore(dl_u8 x, dl_u8 y, dl_u8 widthInBytes, dl_u8 rows);

// empties the list without touching the screen, for when the whole screen was redrawn
static inline void Sprites_Forget(SpriteList* list)
{
    list->next = list->first;

    if (list->savesUnder)
    {
        spriteSaveNext = 0;
    }
}

static inline const dl_u8* Sprites_ShiftedFrame(const dl_u8* const* copies, dl_u8 frame, dl_u8 x)
{
    return copies[(frame * SPRITE_SHIFT_COUNT) + (x & SPRITE_SHIFT_MASK)];
}

static inline dl_u8 Sprites_ShiftedWidth(const dl_u8* shiftWidths, dl_u8 x)
{
    return shiftWidths[x & SPRITE_SHIFT_MASK];
}

#endif

#endif
