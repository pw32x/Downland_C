#ifndef DISPLAY_LIST_LAYOUT_INCLUDE_H
#define DISPLAY_LIST_LAYOUT_INCLUDE_H

// only #defines in here, because the assembly includes it too

#define VISIBLE_ZONE_COUNT              24
#define ZONE_HEIGHT                     8
#define SCREEN_HEIGHT                   (VISIBLE_ZONE_COUNT * ZONE_HEIGHT)

// blank zones, to cover all the lines MARIA shows: 25 lines above (16 + 9), and plenty below
#define TOP_BLANK_ZONE_COUNT            2
#define BOTTOM_BLANK_ZONE_COUNT         3
#define MAXIMUM_ZONE_HEIGHT             16
#define FIRST_TOP_BLANK_ZONE_HEIGHT     16
#define SECOND_TOP_BLANK_ZONE_HEIGHT    9
#define ZONE_COUNT                      (TOP_BLANK_ZONE_COUNT + VISIBLE_ZONE_COUNT + BOTTOM_BLANK_ZONE_COUNT)

// first byte of a display list list entry. the low bits are the zone's height - 1
#define DLL_ENTRY_SIZE                  3
#define DLL_DISPLAY_LIST_INTERRUPT      0x80
#define DLL_HOLEY_DMA_16_HIGH_ZONES     0x40
#define VISIBLE_ZONE_FLAGS_AND_HEIGHT   (DLL_HOLEY_DMA_16_HIGH_ZONES | (ZONE_HEIGHT - 1))

// a sound pulse starts at the last blank zone above the visible ones
#define PULSE_START_DLL_ENTRY           ((TOP_BLANK_ZONE_COUNT - 1) * DLL_ENTRY_SIZE)
#define PULSE_START_FLAGS_AND_HEIGHT    (SECOND_TOP_BLANK_ZONE_HEIGHT - 1)

// centres the game's 128 pixels in MARIA's 160
#define HORIZONTAL_OFFSET               16

// each visible zone's display list: character entries, sprite entries, then two end bytes
#define DISPLAY_LIST_SIZE               60
#define CHARACTER_ENTRY_SIZE            5
#define SPRITE_ENTRY_SIZE               4
#define DISPLAY_LIST_END_SIZE           2
#define LAST_SPRITE_ENTRY_START         (DISPLAY_LIST_SIZE - DISPLAY_LIST_END_SIZE - SPRITE_ENTRY_SIZE)

// an entry's width is negated, in the low five bits. A sprite's is in its second byte, and a
// second byte of 0 ends the display list.
#define DISPLAY_LIST_WIDTH_MASK         0x1F
#define DISPLAY_LIST_END_MARKER_OFFSET  1

// a character entry's second byte: write mode 1 (for 320C), five byte entry, characters.
// The write mode stays set for the sprite entries after it.
#define DISPLAY_LIST_CHARACTER_MODE     0xE0
#define MAXIMUM_ENTRY_WIDTH             32

// no horizontal position
#define NO_POSITION                     0xFF

// used as a zone's byte count in a background's entries: the next two bytes are the address the
// entries carry on from. A chamber's two players share most of their zones this way.
#define ZONE_ENTRIES_CONTINUE_AT        0xFF

#endif
