#ifndef TI99_HARDWARE_INCLUDE_H
#define TI99_HARDWARE_INCLUDE_H

#include "base_types.h"

// The TI-99/4A's video chip (TMS9918A) is the one the SG-1000 and ColecoVision have, so
// this is laid out like SGlib: Graphics II mode with three pattern and colour tables, and
// 16x16 sprites.

#define VDP_READ_DATA_PORT      (*(volatile dl_u8*)0x8800)
#define VDP_STATUS_PORT         (*(volatile dl_u8*)0x8802)
#define VDP_WRITE_DATA_PORT     (*(volatile dl_u8*)0x8C00)
#define VDP_WRITE_ADDRESS_PORT  (*(volatile dl_u8*)0x8C02)
#define SOUND_CHIP_PORT         (*(volatile dl_u8*)0x8400)

#define VRAM_PATTERN_TABLE          0x0000
#define VRAM_NAME_TABLE             0x1800
#define VRAM_SPRITE_ATTRIBUTE_TABLE 0x1B00
#define VRAM_COLOR_TABLE            0x2000
#define VRAM_SPRITE_PATTERN_TABLE   0x3800
#define VRAM_SIZE                   0x4000

#define SCREEN_WIDTH_IN_TILES   32
#define SCREEN_HEIGHT_IN_TILES  24
#define SCREEN_TILE_COUNT       (SCREEN_WIDTH_IN_TILES * SCREEN_HEIGHT_IN_TILES)
#define TILES_PER_SCREEN_THIRD  256
#define BYTES_PER_TILE          8

#define COLOR_TRANSPARENT   0x00
#define COLOR_BLACK         0x01
#define COLOR_MEDIUM_GREEN  0x02
#define COLOR_LIGHT_GREEN   0x03
#define COLOR_DARK_BLUE     0x04
#define COLOR_LIGHT_BLUE    0x05
#define COLOR_DARK_RED      0x06
#define COLOR_CYAN          0x07
#define COLOR_MEDIUM_RED    0x08
#define COLOR_LIGHT_RED     0x09
#define COLOR_DARK_YELLOW   0x0A
#define COLOR_LIGHT_YELLOW  0x0B
#define COLOR_DARK_GREEN    0x0C
#define COLOR_MAGENTA       0x0D
#define COLOR_GRAY          0x0E
#define COLOR_WHITE         0x0F

// Sets up Graphics II mode with the display off, clears the video memory and hides the sprites.
void Vdp_Init(void);
void Vdp_DisplayOn(void);
void Vdp_SetBackdropColor(dl_u8 color);
void Vdp_WaitForVerticalBlank(void);
void Vdp_SetWriteAddress(dl_u16 vramAddress);
void Vdp_WriteBytes(const dl_u8* source, dl_u16 count);
void Vdp_FillBytes(dl_u16 vramAddress, dl_u8 value, dl_u16 count);

void Vdp_LoadTilePatterns(const dl_u8* source, dl_u16 firstTile, dl_u16 size);
void Vdp_LoadTileColors(const dl_u8* source, dl_u16 firstTile, dl_u16 size);
void Vdp_LoadSpritePatterns(const dl_u8* source, dl_u16 firstPattern, dl_u16 size);
void Vdp_LoadTileMap(dl_u8 x, dl_u8 y, const dl_u8* source, dl_u16 size);
void Vdp_SetTileAt(dl_u8 x, dl_u8 y, dl_u8 tile);

// Writes text (bytes up to an >FF end marker) to the name table, adding tileOffset to each
// byte to make it a tile number.
void Vdp_WriteText(const dl_u8* text, dl_u16 vramAddress, dl_u8 tileOffset);

// Sprites are gathered in RAM during the frame and copied to the video chip in the
// vertical blank. Sprites_Add is inline: it runs for every sprite of every frame, and a
// call costs as much as the work on this CPU.
#define MAXIMUM_SPRITES             32
#define BYTES_PER_SPRITE            4
#define SPRITE_LIST_END_MARKER      0xD0

// word aligned, so that whole sprites can be copied in as two words (Sprites_AddPrebuilt)
extern dl_u8 spriteTable[MAXIMUM_SPRITES * BYTES_PER_SPRITE] __attribute__((aligned(2)));
extern dl_u8* spriteWritePosition;

void Sprites_Begin(void);
void Sprites_End(void);

// Adds sprites already in the sprite table's form (y, x, pattern, colour; no y of >D0),
// from a word aligned list.
void Sprites_AddPrebuilt(const dl_u8* sprites, dl_u8 spriteCount);
void Sprites_CopyToVdp(void);

static inline void Sprites_Add(dl_u8 x, dl_u8 y, dl_u8 pattern, dl_u8 color)
{
    dl_u8* sprite = spriteWritePosition;

    // a y of >D0 would end the sprite list
    if (sprite == &spriteTable[MAXIMUM_SPRITES * BYTES_PER_SPRITE] || y == SPRITE_LIST_END_MARKER)
    {
        return;
    }

    sprite[0] = y;
    sprite[1] = x;
    sprite[2] = pattern;
    sprite[3] = color;
    spriteWritePosition = sprite + BYTES_PER_SPRITE;
}

// The cartridge bank shown at >6000 (see bank_header.asm).
void Cartridge_SelectBank(dl_u8 bankNumber);
dl_u8 Cartridge_CurrentBank(void);

#define JOYSTICK_FIRE   0x01
#define JOYSTICK_LEFT   0x02
#define JOYSTICK_RIGHT  0x04
#define JOYSTICK_DOWN   0x08
#define JOYSTICK_UP     0x10

// joystickNumber is 0 or 1; returns JOYSTICK_ bits for what is pressed
dl_u8 Joystick_Read(dl_u8 joystickNumber);

// Waits roughly loopCount * 9.3 microseconds (the loop runs from the memory expansion).
void Cpu_Wait(dl_u16 loopCount);

#endif
