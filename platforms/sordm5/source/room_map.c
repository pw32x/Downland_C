// The current room's tile map: see room_map.h.

#include "room_map.h"
#include "packed_sprites.h"

#include "base_defines.h"
#include "game_data.h"

// the LZ scheme of tools/make_m5_data.py: its control bytes
#define NEW_TILES_CONTROL       0x40
#define COPY_CONTROL            0x80
#define SHORTEST_COPY           3

// a packed room map: its first new tile, its count of tiles that aren't blank, its bitmap of
// them, then its LZ stream
#define MAP_FIRST_NEW_TILE      0
#define MAP_TILE_COUNT          1
#define MAP_BITMAP              3
#define MAP_STREAM              (MAP_BITMAP + ROOM_MAP_BITMAP_SIZE)
#define FIRST_BITMAP_BIT        0x80
#define BLANK_TILE              0

#define FRAMEBUFFER_PITCH_SHIFT 5
#define FRAMEBUFFER_COLUMN_MASK 0x1F
#define TILE_ROW_MASK           0x07
#define TILE_ROWS_SHIFT         3
#define MAP_ROW_SHIFT           2       // (a pixel row with its low 3 bits clear) << 2 = its tile row * 32

// the game draws text bytes with the CRT effect mask (draw_utils.c)
#define TEXT_MASK               0x55

dl_u8 roomMap[ROOM_MAP_SIZE];
dl_u8 backgroundTiles[BACKGROUND_TILES_SIZE];

static const TextOverlay* currentTexts;
static dl_u8 currentTextCount;

// Unpacks size bytes of the LZ scheme into destination. A run of new tiles starts at
// nextNewTile, which moves on past each new tile the unpacked bytes give.
static void unpack(const dl_u8* packed, dl_u8* destination, dl_u16 size, dl_u8 nextNewTile)
{
    dl_u8* end = destination + size;
    const dl_u8* copySource;
    dl_u8 control;
    dl_u8 count;
    dl_u8 value;

    while (destination != end)
    {
        control = *packed;
        packed++;

        if (control < NEW_TILES_CONTROL)
        {
            count = control + 1;
            while (count)
            {
                value = *packed;
                packed++;
                if (value == nextNewTile)
                {
                    nextNewTile++;
                }
                *destination = value;
                destination++;
                count--;
            }
        }
        else if (control < COPY_CONTROL)
        {
            count = control - NEW_TILES_CONTROL + 1;
            while (count)
            {
                *destination = nextNewTile;
                nextNewTile++;
                destination++;
                count--;
            }
        }
        else
        {
            count = control - COPY_CONTROL + SHORTEST_COPY;
            copySource = destination - (*packed + 1);
            packed++;
            while (count)
            {
                *destination = *copySource;
                destination++;
                copySource++;
                count--;
            }
        }
    }
}

void roomMap_unpackTiles(void)
{
    unpack(packedBackgroundTiles, backgroundTiles, BACKGROUND_TILES_SIZE, 0);
}

_Static_assert(SPRITE_SHEETS_SIZE <= BACKGROUND_TILES_SIZE, "the sprite sheets don't fit in backgroundTiles");

void roomMap_unpackSpriteSheets(void)
{
    unpack(packedSpriteSheets, backgroundTiles, SPRITE_SHEETS_SIZE, 0);
}

void roomMap_unpack(dl_u8 mapIndex)
{
    const dl_u8* packed = roomMaps[mapIndex];
    dl_u16 tileCount = packed[MAP_TILE_COUNT] | ((dl_u16)packed[MAP_TILE_COUNT + 1] << 8);
    const dl_u8* bitmapRunner = packed + MAP_BITMAP;
    const dl_u8* tileRunner = roomMap + ROOM_MAP_SIZE - tileCount;
    dl_u8* destination = roomMap;
    dl_u8 bitmapByte = 0;
    dl_u8 bit = 0;

    // the tiles that aren't blank go at the end of the map, to spread out from there: each is
    // read before the map's tiles reach where it was
    unpack(packed + MAP_STREAM, roomMap + ROOM_MAP_SIZE - tileCount, tileCount, packed[MAP_FIRST_NEW_TILE]);

    while (destination != roomMap + ROOM_MAP_SIZE)
    {
        if (!bit)
        {
            bitmapByte = *bitmapRunner;
            bitmapRunner++;
            bit = FIRST_BITMAP_BIT;
        }

        if (bitmapByte & bit)
        {
            *destination = *tileRunner;
            tileRunner++;
        }
        else
        {
            *destination = BLANK_TILE;
        }

        destination++;
        bit >>= 1;
    }
}

void roomMap_setText(const TextOverlay* texts, dl_u8 textCount)
{
    currentTexts = texts;
    currentTextCount = textCount;
}

// The byte of the clean background at a framebuffer location (32 bytes a row): the text's, where
// the game draws text over the background, otherwise the byte of the tile the map has there.
dl_u8 cleanBackground_read(dl_u16 framebufferLocation)
{
    dl_u8 row;
    dl_u8 column;
    dl_u8 tile;
    const TextOverlay* textRunner;
    dl_u8 textLoop;
    dl_u8 rowInText;
    dl_u8 characterInText;

    if (framebufferLocation >= FRAMEBUFFER_SIZE_IN_BYTES)
    {
        return 0;
    }

    row = (dl_u8)(framebufferLocation >> FRAMEBUFFER_PITCH_SHIFT);
    column = (dl_u8)framebufferLocation & FRAMEBUFFER_COLUMN_MASK;

    textRunner = currentTexts;
    for (textLoop = 0; textLoop < currentTextCount; textLoop++)
    {
        // rows and columns before the text wrap round to large numbers
        rowInText = row - textRunner->firstRow;
        characterInText = column - textRunner->firstColumn;
        if (rowInText < FONT_CHARACTER_HEIGHT && characterInText < textRunner->length)
        {
            return characterFont[textRunner->text[characterInText] * FONT_CHARACTER_HEIGHT + rowInText] & TEXT_MASK;
        }
        textRunner++;
    }

    tile = roomMap[((dl_u16)(row & ~TILE_ROW_MASK) << MAP_ROW_SHIFT) | column];
    return backgroundTiles[((dl_u16)tile << TILE_ROWS_SHIFT) | (row & TILE_ROW_MASK)];
}
