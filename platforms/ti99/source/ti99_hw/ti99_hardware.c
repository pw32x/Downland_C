#include "ti99_hardware.h"

// Video chip register values (as SGlib sets them up on the SG-1000)
#define VDP_REGISTER_COUNT              8
#define VDP_REGISTER_WRITE_FLAG         0x80
#define VDP_ADDRESS_WRITE_FLAG          0x40
#define VDP_ADDRESS_HIGH_BITS_MASK      0x3F
#define VDP_MODE_REGISTER_1             1
#define VDP_BACKDROP_COLOR_REGISTER     7

// 16KB, interrupt on, 16x16 sprites: with and without the display
#define VDP_MODE_1_DISPLAY_OFF  0xA2
#define VDP_MODE_1_DISPLAY_ON   0xE2

static const dl_u8 vdpRegisterValues[VDP_REGISTER_COUNT] =
{
    0x02,                   // Graphics II mode
    VDP_MODE_1_DISPLAY_OFF,
    0x06,                   // name table at >1800
    0xFF,                   // colour table at >2000 (three tables, one per third of the screen)
    0x03,                   // pattern table at >0000 (three tables, one per third of the screen)
    0x36,                   // sprite attribute table at >1B00
    0x07,                   // sprite pattern table at >3800
    COLOR_BLACK             // backdrop
};

static void writeVdpRegister(dl_u8 registerNumber, dl_u8 value)
{
    VDP_WRITE_ADDRESS_PORT = value;
    VDP_WRITE_ADDRESS_PORT = VDP_REGISTER_WRITE_FLAG | registerNumber;
}

void Vdp_SetWriteAddress(dl_u16 vramAddress)
{
    VDP_WRITE_ADDRESS_PORT = (dl_u8)vramAddress;
    VDP_WRITE_ADDRESS_PORT = (dl_u8)((vramAddress >> 8) & VDP_ADDRESS_HIGH_BITS_MASK) | VDP_ADDRESS_WRITE_FLAG;
}

// The data port's address is kept in a register ("movb *source+, *port" fetches one word
// less than a write to @>8C00), and the loop writes eight bytes a turn.
#define VDP_WRITE_UNROLL 8

void Vdp_WriteBytes(const dl_u8* source, dl_u16 count)
{
    volatile dl_u8* dataPort = &VDP_WRITE_DATA_PORT;
    dl_u16 eightByteRuns = count / VDP_WRITE_UNROLL;
    dl_u16 remainingBytes = count % VDP_WRITE_UNROLL;

    if (eightByteRuns)
    {
        __asm__ volatile
        (
            "vdp_write_eight%=:\n\t"
            "movb *%0+, *%2\n\t"
            "movb *%0+, *%2\n\t"
            "movb *%0+, *%2\n\t"
            "movb *%0+, *%2\n\t"
            "movb *%0+, *%2\n\t"
            "movb *%0+, *%2\n\t"
            "movb *%0+, *%2\n\t"
            "movb *%0+, *%2\n\t"
            "dec %1\n\t"
            "jne vdp_write_eight%="
            : "+r" (source), "+r" (eightByteRuns)
            : "r" (dataPort)
            : "cc", "memory"
        );
    }

    while (remainingBytes--)
    {
        *dataPort = *source;
        source++;
    }
}

void Vdp_FillBytes(dl_u16 vramAddress, dl_u8 value, dl_u16 count)
{
    Vdp_SetWriteAddress(vramAddress);

    while (count--)
    {
        VDP_WRITE_DATA_PORT = value;
    }
}

void Vdp_Init(void)
{
    dl_u8 loop;

    for (loop = 0; loop < VDP_REGISTER_COUNT; loop++)
    {
        writeVdpRegister(loop, vdpRegisterValues[loop]);
    }

    Vdp_FillBytes(0, 0, VRAM_SIZE);

    Sprites_Begin();
    Sprites_End();
    Sprites_CopyToVdp();
}

void Vdp_DisplayOn(void)
{
    writeVdpRegister(VDP_MODE_REGISTER_1, VDP_MODE_1_DISPLAY_ON);
}

void Vdp_SetBackdropColor(dl_u8 color)
{
    writeVdpRegister(VDP_BACKDROP_COLOR_REGISTER, color);
}

// Waits for the start of the next vertical blank. Interrupts are off: the video chip's
// interrupt line is read through the CRU (input 2), as libTi99All does. Reading the
// status register clears it.
void Vdp_WaitForVerticalBlank(void)
{
    dl_u8 status;

    status = VDP_STATUS_PORT;

    __asm__ volatile
    (
        "clr r12\n"
        "wait_vertical_blank%=:\n\t"
        "tb 2\n\t"
        "jeq wait_vertical_blank%="
        :
        :
        : "r12", "cc"
    );

    status = VDP_STATUS_PORT;
    UNUSED(status);
}

void Vdp_LoadTilePatterns(const dl_u8* source, dl_u16 firstTile, dl_u16 size)
{
    Vdp_SetWriteAddress(VRAM_PATTERN_TABLE + (firstTile << 3));
    Vdp_WriteBytes(source, size);
}

void Vdp_LoadTileColors(const dl_u8* source, dl_u16 firstTile, dl_u16 size)
{
    Vdp_SetWriteAddress(VRAM_COLOR_TABLE + (firstTile << 3));
    Vdp_WriteBytes(source, size);
}

void Vdp_LoadSpritePatterns(const dl_u8* source, dl_u16 firstPattern, dl_u16 size)
{
    Vdp_SetWriteAddress(VRAM_SPRITE_PATTERN_TABLE + (firstPattern << 3));
    Vdp_WriteBytes(source, size);
}

void Vdp_LoadTileMap(dl_u8 x, dl_u8 y, const dl_u8* source, dl_u16 size)
{
    Vdp_SetWriteAddress(VRAM_NAME_TABLE + ((dl_u16)y << 5) + x);
    Vdp_WriteBytes(source, size);
}

// The character goes into the high byte of a register (where byte instructions work), so
// the tile offset is added to the high byte; an >FF end marker is the only negative byte.
void Vdp_WriteText(const dl_u8* text, dl_u16 vramAddress, dl_u8 tileOffset)
{
    volatile dl_u8* dataPort = &VDP_WRITE_DATA_PORT;
    dl_u16 character;
    dl_u16 tileOffsetInHighByte = (dl_u16)tileOffset << 8;

    Vdp_SetWriteAddress(vramAddress);

    __asm__ volatile
    (
        "write_text%=:\n\t"
        "movb *%0+, %1\n\t"
        "jlt write_text_done%=\n\t"
        "a %3, %1\n\t"
        "movb %1, *%2\n\t"
        "jmp write_text%=\n\t"
        "write_text_done%=:"
        : "+r" (text), "=&r" (character)
        : "r" (dataPort), "r" (tileOffsetInHighByte)
        : "cc"
    );
}

void Vdp_SetTileAt(dl_u8 x, dl_u8 y, dl_u8 tile)
{
    Vdp_SetWriteAddress(VRAM_NAME_TABLE + ((dl_u16)y << 5) + x);
    VDP_WRITE_DATA_PORT = tile;
}

// Sprites

dl_u8 spriteTable[MAXIMUM_SPRITES * BYTES_PER_SPRITE] __attribute__((aligned(2)));
dl_u8* spriteWritePosition;

void Sprites_Begin(void)
{
    spriteWritePosition = spriteTable;
}

void Sprites_AddPrebuilt(const dl_u8* sprites, dl_u8 spriteCount)
{
    const dl_u16* sourceWords = (const dl_u16*)sprites;
    dl_u16* destinationWords = (dl_u16*)spriteWritePosition;
    dl_u16 freeSprites = (dl_u16)(&spriteTable[MAXIMUM_SPRITES * BYTES_PER_SPRITE] - spriteWritePosition) / BYTES_PER_SPRITE;

    if (spriteCount > freeSprites)
    {
        spriteCount = (dl_u8)freeSprites;
    }

    // a sprite is two words
    while (spriteCount--)
    {
        destinationWords[0] = sourceWords[0];
        destinationWords[1] = sourceWords[1];
        destinationWords += 2;
        sourceWords += 2;
    }

    spriteWritePosition = (dl_u8*)destinationWords;
}

void Sprites_End(void)
{
    if (spriteWritePosition != &spriteTable[MAXIMUM_SPRITES * BYTES_PER_SPRITE])
    {
        *spriteWritePosition = SPRITE_LIST_END_MARKER;
    }
}

void Sprites_CopyToVdp(void)
{
    dl_u16 byteCount = (dl_u16)(spriteWritePosition - spriteTable);

    // the end marker too, when there is room for it
    if (byteCount < MAXIMUM_SPRITES * BYTES_PER_SPRITE)
    {
        byteCount++;
    }

    Vdp_SetWriteAddress(VRAM_SPRITE_ATTRIBUTE_TABLE);
    Vdp_WriteBytes(spriteTable, byteCount);
}

// Cartridge banks

#define CARTRIDGE_BANK_SELECT_ADDRESS 0x6000

static dl_u8 currentBank;

void Cartridge_SelectBank(dl_u8 bankNumber)
{
    // any write to >6000 + 2 * n shows bank n
    *(volatile dl_u8*)(CARTRIDGE_BANK_SELECT_ADDRESS + ((dl_u16)bankNumber << 1)) = 0;
    currentBank = bankNumber;
}

dl_u8 Cartridge_CurrentBank(void)
{
    return currentBank;
}

// Joysticks

// The joysticks are read like the keyboard: select the column through CRU outputs
// 18 to 20 (R12 = >0024), then read the eight rows from CRU inputs 3 to 10 (R12 = >0006).
// They are active low. Joystick 1 is column 6, joystick 2 is column 7.
#define JOYSTICK_ONE_COLUMN     6
#define JOYSTICK_BITS_MASK      0x1F

dl_u8 Joystick_Read(dl_u8 joystickNumber)
{
    dl_u16 columnSelect = (dl_u16)(JOYSTICK_ONE_COLUMN + joystickNumber) << 8;
    dl_u16 rowBits;

    __asm__ volatile
    (
        "li r12, >0024\n\t"
        "ldcr %1, 3\n\t"
        "src r12, 7\n\t"
        "li r12, >0006\n\t"
        "clr %0\n\t"
        "stcr %0, 8"
        : "=&r" (rowBits)
        : "r" (columnSelect)
        : "r12"
    );

    // the rows land in the high byte: fire, left, right, down, up from the lowest bit
    return (dl_u8)(~(rowBits >> 8)) & JOYSTICK_BITS_MASK;
}

void Cpu_Wait(dl_u16 loopCount)
{
    if (!loopCount)
    {
        return;
    }

    __asm__ volatile
    (
        "cpu_wait%=:\n\t"
        "dec %0\n\t"
        "jne cpu_wait%="
        : "+r" (loopCount)
        :
        : "cc"
    );
}
