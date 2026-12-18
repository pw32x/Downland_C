// The Sord M5's hardware, as Downland uses it: the TMS9918 video chip (the same chip as the
// SG-1000's and the MSX's), the sprites, the controls and the frame interrupt.
//
// The video chip's frame interrupt (through the CTC, see crt0_m5.s) marks the start of each
// frame and plays the sound. The BIOS is never used after startup.

#ifndef M5_HARDWARE_INCLUDE_H
#define M5_HARDWARE_INCLUDE_H

#include "base_types.h"

// The video memory layout: the usual one for the video chip's Graphics II mode
//
//   $0000 pattern table, three thirds of $800 bytes (one for each third of the screen)
//   $1800 name table, a tile number for each of the 32 x 24 tiles on the screen
//   $1B00 sprite attribute table, 32 sprites of 4 bytes
//   $2000 colour table, three thirds of $800 bytes
//   $3800 sprite pattern table
#define PATTERN_TABLE_ADDRESS           0x0000
#define TABLE_THIRD_SIZE                0x0800
#define TABLE_THIRD_COUNT               3
#define NAME_TABLE_ADDRESS              0x1800
#define SPRITE_ATTRIBUTE_TABLE_ADDRESS  0x1B00
#define COLOUR_TABLE_ADDRESS            0x2000
#define SPRITE_PATTERN_TABLE_ADDRESS    0x3800
#define VIDEO_MEMORY_SIZE               0x4000

#define TILE_BYTES                      8
#define SPRITE_PATTERN_BYTES            8       // a 16 x 16 sprite uses four patterns
#define SCREEN_WIDTH_IN_TILES           32

// the video chip's colours
#define COLOUR_TRANSPARENT              0x00
#define COLOUR_BLACK                    0x01
#define COLOUR_MEDIUM_GREEN             0x02
#define COLOUR_LIGHT_GREEN              0x03
#define COLOUR_DARK_BLUE                0x04
#define COLOUR_LIGHT_BLUE               0x05
#define COLOUR_DARK_RED                 0x06
#define COLOUR_CYAN                     0x07
#define COLOUR_MEDIUM_RED               0x08
#define COLOUR_LIGHT_RED                0x09
#define COLOUR_DARK_YELLOW              0x0A
#define COLOUR_LIGHT_YELLOW             0x0B
#define COLOUR_DARK_GREEN               0x0C
#define COLOUR_MAGENTA                  0x0D
#define COLOUR_GRAY                     0x0E
#define COLOUR_WHITE                    0x0F

// the video chip
void video_initialise(void);
void video_turnDisplayOn(void);
void video_setWriteAddress(dl_u16 address);
void video_writeByte(dl_u8 value);
// copies to video memory, slowly enough for the video chip while the screen is being drawn
void video_copy(const dl_u8* data, dl_u16 address, dl_u16 size);
void video_fill(dl_u16 address, dl_u8 value, dl_u16 size);

// the sprites: build a list each frame, then copy it to the video chip in the vertical blank
void sprites_begin(void);
void sprites_add(dl_u8 x, dl_u8 y, dl_u8 pattern, dl_u8 colour);
void sprites_end(void);
void sprites_copyToVideo(void);

// waits for the start of the next frame, then reads the controls
void frame_wait(void);

// the controls, read once a frame by frame_wait: the joystick (or the keyboard) of each player
#define CONTROL_UP_BIT      0
#define CONTROL_DOWN_BIT    1
#define CONTROL_LEFT_BIT    2
#define CONTROL_RIGHT_BIT   3
#define CONTROL_JUMP_BIT    4
#define CONTROL_UP          (1 << CONTROL_UP_BIT)
#define CONTROL_DOWN        (1 << CONTROL_DOWN_BIT)
#define CONTROL_LEFT        (1 << CONTROL_LEFT_BIT)
#define CONTROL_RIGHT       (1 << CONTROL_RIGHT_BIT)
#define CONTROL_JUMP        (1 << CONTROL_JUMP_BIT)
extern dl_u8 controls_playerOne;
extern dl_u8 controls_playerTwo;

// the frame interrupt's work (called from crt0_m5.s)
void m5_frameInterrupt(void);

// plays one frame of the sound effects; the game provides it and the frame interrupt calls it
// at the start of every frame
void m5_playSoundFrame(void);

#endif
