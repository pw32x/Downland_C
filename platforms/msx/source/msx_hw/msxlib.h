/* msxlib - the small subset of the SGlib (devkitSMS) API that Downland needs,
   implemented for the MSX1 (TMS9918A VDP, ASCII16 mapper cartridge).

   The VDP is the same chip as the SG-1000's, and the VRAM layout is the standard
   MSX SCREEN 2 layout, so the function names and behavior match SGlib and the
   game code can stay almost identical to the SG-1000 port.

   The video chip's frame interrupt marks the start of each frame and plays the
   sound (see crt0_msx.s). The BIOS is never used after startup. */

#ifndef MSXLIB_INCLUDE_H
#define MSXLIB_INCLUDE_H

#include <stdbool.h>

/* VDP */
void SG_init(void);
void SG_VDPturnOnFeature(unsigned int feature);
void SG_VDPturnOffFeature(unsigned int feature);

#define SG_VDPFEATURE_SHOWDISPLAY      0x0140
#define SG_VDPFEATURE_USELARGESPRITES  0x0102
#define SG_VDPFEATURE_ZOOMSPRITES      0x0101

#define SG_displayOn()   SG_VDPturnOnFeature(SG_VDPFEATURE_SHOWDISPLAY)
#define SG_displayOff()  SG_VDPturnOffFeature(SG_VDPFEATURE_SHOWDISPLAY)

void SG_setSpriteMode(unsigned char mode);
#define SG_SPRITEMODE_NORMAL           0x00
#define SG_SPRITEMODE_LARGE            0x01
#define SG_SPRITEMODE_ZOOMED           0x02
#define SG_SPRITEMODE_LARGE_ZOOMED     0x03

void SG_setBackdropColor(unsigned char entry);
#define SG_COLOR_TRANSPARENT           0x00
#define SG_COLOR_BLACK                 0x01
#define SG_COLOR_MEDIUM_GREEN          0x02
#define SG_COLOR_LIGHT_GREEN           0x03
#define SG_COLOR_DARK_BLUE             0x04
#define SG_COLOR_LIGHT_BLUE            0x05
#define SG_COLOR_DARK_RED              0x06
#define SG_COLOR_CYAN                  0x07
#define SG_COLOR_MEDIUM_RED            0x08
#define SG_COLOR_LIGHT_RED             0x09
#define SG_COLOR_DARK_YELLOW           0x0A
#define SG_COLOR_LIGHT_YELLOW          0x0B
#define SG_COLOR_DARK_GREEN            0x0C
#define SG_COLOR_MAGENTA               0x0D
#define SG_COLOR_GRAY                  0x0E
#define SG_COLOR_WHITE                 0x0F

/* waits for the next frame, and reads the controls */
void SG_waitForVBlank(void);

// the frame interrupt's work (called from crt0_msx.s)
void msx_frameInterrupt(void);

// plays one frame of the sound effects; the game provides it and the frame
// interrupt calls it at the start of every frame
void msx_playSoundFrame(void);

/* ROM bank switching. The cartridge uses the ASCII16 mapper: the page at
   0x4000 always holds bank 0 (the code), the page at 0x8000 is switchable.
   The mapper registers are write only, so the current bank is kept in RAM. */
extern unsigned char msx_page2Bank;
void msx_mapBank(unsigned char bank);

#define SG_mapROMBank(n)       msx_mapBank(n)
#define SG_getROMBank()        (msx_page2Bank)
#define SG_saveROMBank()       unsigned char _saved_slot2_ROM_bank = msx_page2Bank
#define SG_restoreROMBank()    msx_mapBank(_saved_slot2_ROM_bank)

/* VRAM */
void SG_loadTilePatterns(const void* src, unsigned int tilefrom, unsigned int size);
void SG_loadTileColours(const void* src, unsigned int tilefrom, unsigned int size);
void SG_loadSpritePatterns(const void* src, unsigned int tilefrom, unsigned int size);
void SG_loadTileMap(unsigned char x, unsigned char y, const void* src, unsigned int size);
void SG_setNextTileatXY(unsigned char x, unsigned char y);
void SG_setTile(unsigned char tile);
#define SG_setTileatXY(x,y,tile) do{SG_setNextTileatXY((x),(y));SG_setTile(tile);}while(0)
void SG_VRAMmemsetW(unsigned int dst, unsigned int value, unsigned int size);

/* sprites */
void SG_initSprites(void);
bool SG_addSprite(unsigned char x, unsigned char y, unsigned char tile, unsigned char attr);
void SG_finalizeSprites(void);
void SG_copySpritestoSAT(void);

/* controls, read once per frame by SG_waitForVBlank.
   Port A (player one) is the first joystick port or the keyboard (cursor keys,
   space, and the Z and X keys). Port B (player two) is the second joystick
   port or the same keyboard keys. */
extern volatile unsigned int KeysStatus;
extern volatile unsigned int PreviousKeysStatus;

#define PORT_A_KEY_UP     0x0001
#define PORT_A_KEY_DOWN   0x0002
#define PORT_A_KEY_LEFT   0x0004
#define PORT_A_KEY_RIGHT  0x0008
#define PORT_A_KEY_1      0x0010
#define PORT_A_KEY_2      0x0020

#define PORT_B_KEY_UP     0x0040
#define PORT_B_KEY_DOWN   0x0080
#define PORT_B_KEY_LEFT   0x0100
#define PORT_B_KEY_RIGHT  0x0200
#define PORT_B_KEY_1      0x0400
#define PORT_B_KEY_2      0x0800

#endif
