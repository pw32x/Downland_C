/* msxlib - see msxlib.h. Based on the structure and VRAM layout of SGlib
   (devkitSMS, github.com/sverx/devkitSMS), rewritten for MSX1 hardware. */

#include "msxlib.h"

/*  VRAM memory map (the standard MSX SCREEN 2 layout, same as the SG-1000)

    $0000 pattern generator table  ($1800 bytes)
    $1800 name table               ($0300 bytes)
    $1B00 sprite attribute table   ($0080 bytes)
    $2000 colour table             ($1800 bytes)
    $3800 sprite generator table   ($0800 bytes)
*/
#define PNTADDRESS      0x1800
#define SATADDRESS      0x1B00
#define PGTADDRESS      0x0000
#define CGTADDRESS      0x2000
#define SGTADDRESS      0x3800

/* TMS9918A VDP */
__sfr __at 0x99 VDPControlPort;
__sfr __at 0x99 VDPStatusPort;
__sfr __at 0x98 VDPDataPort;

/* PSG (joystick port access) and PPI (keyboard) */
__sfr __at 0xA0 PSGAddressPort;
__sfr __at 0xA1 PSGWritePort;
__sfr __at 0xA2 PSGReadPort;
__sfr __at 0xA9 PPIPortB;
__sfr __at 0xAA PPIPortC;

#define HI(x)       ((x)>>8)
#define LO(x)       ((x)&0xFF)

#define MAXSPRITES  32

static const unsigned char VDPReg_init[8] = {
	0x02, /* Mode2 */
	0xa0, /* 16KB, screen off, frame IRQ flag, sprite 8x8, no zoom */
	0x06, /* name table at $1800 */
	0xff, /* colour table at $2000 */
	0x03, /* pattern generator table at $0000 */
	0x36, /* sprite attribute table at $1B00 */
	0x07, /* sprite generator table at $3800 */
	0x01  /* backdrop black */
};

/* the VDP registers #0 and #1 'shadow' RAM */
static unsigned char VDPReg[2] = { 0x02, 0xa0 };

volatile unsigned int KeysStatus;
volatile unsigned int PreviousKeysStatus;

unsigned char msx_page2Bank;

static unsigned char SpriteTable[MAXSPRITES * 4];
static unsigned char SpriteNextFree;

// The video chip's control port takes two bytes in a row, and the frame interrupt reads
// the status register, which makes the chip start again at the first byte: interrupts are
// off between the two.
#define SG_write_to_VDPRegister(reg, value)  do { __asm__("di"); VDPControlPort = (value); VDPControlPort = (reg) | 0x80; __asm__("ei"); } while (0)
#define SG_set_address_VRAM(address)         do { __asm__("di"); VDPControlPort = LO(address); VDPControlPort = HI(address) | 0x40; __asm__("ei"); } while (0)

// Set by the frame interrupt (see crt0_msx.s), cleared by SG_waitForVBlank.
static volatile unsigned char frameHasStarted;

// Called by the frame interrupt, at the start of every frame.
void msx_frameInterrupt(void)
{
	frameHasStarted = 1;
	msx_playSoundFrame();
}

void msx_mapBank(unsigned char bank)
{
	msx_page2Bank = bank;
	*(volatile unsigned char*)0x7000 = bank; /* ASCII16: select the bank shown at $8000-$BFFF */
}

void SG_VDPturnOnFeature(unsigned int feature)
{
	VDPReg[HI(feature)] |= LO(feature);
	SG_write_to_VDPRegister(HI(feature), VDPReg[HI(feature)]);
}

void SG_VDPturnOffFeature(unsigned int feature)
{
	VDPReg[HI(feature)] &= ~LO(feature);
	SG_write_to_VDPRegister(HI(feature), VDPReg[HI(feature)]);
}

void SG_init(void)
{
	unsigned char i;
	for (i = 0; i < 8; i++)
		SG_write_to_VDPRegister(i, VDPReg_init[i]);

	SG_initSprites();
	SG_finalizeSprites();
	SG_copySpritestoSAT();
}

void SG_setBackdropColor(unsigned char entry)
{
	SG_write_to_VDPRegister(0x07, entry);
}

void SG_setSpriteMode(unsigned char mode)
{
	if (mode & SG_SPRITEMODE_LARGE)
		SG_VDPturnOnFeature(SG_VDPFEATURE_USELARGESPRITES);
	else
		SG_VDPturnOffFeature(SG_VDPFEATURE_USELARGESPRITES);

	if (mode & SG_SPRITEMODE_ZOOMED)
		SG_VDPturnOnFeature(SG_VDPFEATURE_ZOOMSPRITES);
	else
		SG_VDPturnOffFeature(SG_VDPFEATURE_ZOOMSPRITES);
}

// Copies 'size' bytes (HL = data, DE = size) to the video chip, at the address already set.
// While the screen is being drawn the chip needs 29 cycles between writes in this mode;
// an outi and a jp nz take exactly that on the MSX, waits included.
static void copyToVDP(const unsigned char* data, unsigned int size) __naked
{
	(void)data;
	(void)size;

	__asm
	ld c, #0x98             ; the data port of the video chip
	ld b, e                 ; B counts the bytes of a block of up to 256...
	ld a, e
	or a, a
	jr z, copy_block
	inc d                   ; ...and D the blocks, the first one being the E bytes left over
copy_block:
	outi
	jp nz, copy_block
	dec d
	jp nz, copy_block
	ret
	__endasm;
}

// Copies 'size' bytes (HL = data, DE = size, 1 to 256) to the video chip as fast as it
// can go. Only for the vertical blank, or with the display off, when the chip takes
// writes this fast.
static void copyToVDPDuringBlank(const unsigned char* data, unsigned int size) __naked
{
	(void)data;
	(void)size;

	__asm
	ld b, e                 ; 256 bytes is a B of 0, which otir also takes as 256
	ld c, #0x98             ; the data port of the video chip
	otir
	ret
	__endasm;
}

void SG_loadTilePatterns(const void* src, unsigned int tilefrom, unsigned int size)
{
	SG_set_address_VRAM(PGTADDRESS + (tilefrom << 3));
	copyToVDP(src, size);
}

void SG_loadTileColours(const void* src, unsigned int tilefrom, unsigned int size)
{
	SG_set_address_VRAM(CGTADDRESS + (tilefrom << 3));
	copyToVDP(src, size);
}

void SG_loadSpritePatterns(const void* src, unsigned int tilefrom, unsigned int size)
{
	SG_set_address_VRAM(SGTADDRESS + (tilefrom << 3));
	copyToVDP(src, size);
}

void SG_setNextTileatXY(unsigned char x, unsigned char y)
{
	SG_set_address_VRAM(PNTADDRESS + (y << 5) + x);
}

void SG_setTile(unsigned char tile)
{
	VDPDataPort = tile;
}

void SG_loadTileMap(unsigned char x, unsigned char y, const void* src, unsigned int size)
{
	SG_set_address_VRAM(PNTADDRESS + (y << 5) + x);
	copyToVDP(src, size);
}

void SG_VRAMmemsetW(unsigned int dst, unsigned int value, unsigned int size)
{
	SG_set_address_VRAM(dst);
	while (size > 0)
	{
		VDPDataPort = LO(value);
		VDPDataPort = HI(value);
		size -= 2;
	}
}

void SG_initSprites(void)
{
	SpriteNextFree = 0;
}

// Adds a sprite to the sprite table. Returns false when the table is full. A sprite at
// y 0xD1 is left out (a y of 0xD0 in the table, its y - 1, would end the list).
//
// Arguments: A = x, L = y, then tile and attr on the stack, which this removes.
bool SG_addSprite(unsigned char x, unsigned char y, unsigned char tile, unsigned char attr) __naked
{
	(void)x;
	(void)y;
	(void)tile;
	(void)attr;

	__asm
	ld c, a                 ; C = x
	ld b, l                 ; B = y
	ld a, (_SpriteNextFree)
	cp a, #32               ; MAXSPRITES
	jr nc, add_sprite_table_full
	ld e, a
	ld a, b
	cp a, #0xD1
	jr z, add_sprite_left_out
	ld a, e
	inc a
	ld (_SpriteNextFree), a
	ld a, e                 ; HL = the 4 bytes of the sprite in the table
	add a, a
	add a, a
	ld e, a
	ld d, #0
	ld hl, #_SpriteTable
	add hl, de
	ld (hl), b              ; y
	inc hl
	ld (hl), c              ; x
	inc hl
	pop de                  ; the return address
	pop bc                  ; C = tile, B = attr
	ld (hl), c
	inc hl
	ld (hl), b
	ld a, #1                ; true
	ex de, hl
	jp (hl)
add_sprite_left_out:
	ld a, #1                ; true
	jr add_sprite_return
add_sprite_table_full:
	xor a, a                ; false
add_sprite_return:
	pop hl                  ; the return address
	pop bc                  ; tile and attr
	jp (hl)
	__endasm;
}

void SG_finalizeSprites(void)
{
	if (SpriteNextFree < MAXSPRITES)
		SpriteTable[SpriteNextFree << 2] = 0xd0; /* end of the sprite list */
}

// Only called in the vertical blank (right after SG_waitForVBlank) or with the display off.
void SG_copySpritestoSAT(void)
{
	SG_set_address_VRAM(SATADDRESS);
	copyToVDPDuringBlank(SpriteTable, MAXSPRITES * 4);
}

/* Reads one joystick port. Returns the PORT_A style bits (up, down, left,
   right, trigger A, trigger B) shifted into place by the caller. */
static unsigned char readJoystick(unsigned char port2)
{
	unsigned char value;

	// the frame interrupt plays the sound on the same chip: interrupts are off while a
	// register is selected here
	__asm__("di");
	PSGAddressPort = 15;
	PSGWritePort = port2 ? 0xCF : 0x8F; /* select the joystick port, pins 6 and 7 high */
	PSGAddressPort = 14;
	value = ~PSGReadPort;               /* active low */
	__asm__("ei");

	/* PSG register 14: bit0 up, bit1 down, bit2 left, bit3 right, bit4 trigger A, bit5 trigger B */
	return value & 0x3F;
}

/* Keyboard row 8 holds the space bar and the cursor keys (active low), and
   row 5 holds the Z key at bit 7 and row 5 bit 5 is X. */
static unsigned char readKeyboard(void)
{
	unsigned char value = 0;
	unsigned char row;
	unsigned char saved = PPIPortC & 0xF0;

	PPIPortC = saved | 8;
	row = ~PPIPortB;
	if (row & 0x20) value |= 0x01; /* up */
	if (row & 0x40) value |= 0x02; /* down */
	if (row & 0x10) value |= 0x04; /* left */
	if (row & 0x80) value |= 0x08; /* right */
	if (row & 0x01) value |= 0x10; /* space = jump */

	PPIPortC = saved | 5;
	row = ~PPIPortB;
	if (row & 0x80) value |= 0x10; /* Z = jump */
	if (row & 0x20) value |= 0x20; /* X = jump */

	return value;
}

static void readControls(void)
{
	unsigned char keyboard = readKeyboard();
	unsigned char joy1 = readJoystick(0) | keyboard;
	unsigned char joy2 = readJoystick(1) | keyboard;

	PreviousKeysStatus = KeysStatus;
	KeysStatus = (unsigned int)joy1 | ((unsigned int)joy2 << 6);
}

// Waits for the start of the next frame. The frame interrupt says when it starts: reading
// the status register in a loop instead misses a frame now and then, when a read comes as
// the chip sets the frame flag.
void SG_waitForVBlank(void)
{
	frameHasStarted = 0;

	while (!frameHasStarted)
	{
	}

	readControls();
}
