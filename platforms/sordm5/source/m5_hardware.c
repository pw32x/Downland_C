// The Sord M5's hardware: see m5_hardware.h. Based on the MSX port's msxlib.c (itself based on
// SGlib from devkitSMS, github.com/sverx/devkitSMS), with the M5's ports.

#include "m5_hardware.h"
#include "sound_player.h"

// the video chip
__sfr __at 0x10 VideoDataPort;
__sfr __at 0x11 VideoControlPort;

// The joysticks: player one's directions in bits 0 to 3 (right, up, left, down), player two's in
// bits 4 to 7, set while pressed. The joysticks' buttons aren't on this port.
__sfr __at 0x37 JoystickPort;
#define JOYSTICK_RIGHT          0x01
#define JOYSTICK_UP             0x02
#define JOYSTICK_LEFT           0x04
#define JOYSTICK_DOWN           0x08
#define PLAYER_TWO_SHIFT        4

// The keyboard: a port for each row of keys, a bit set while a key is pressed. Space, Z and X
// jump, for both players.
__sfr __at 0x30 KeyboardRowZeroPort;
__sfr __at 0x34 KeyboardRowFourPort;
#define KEY_SPACE               0x40    // row 0
#define KEY_Z                   0x01    // row 4
#define KEY_X                   0x02    // row 4

#define VIDEO_REGISTER_WRITE    0x80
#define VIDEO_ADDRESS_WRITE     0x40
#define VIDEO_REGISTER_COUNT    8
#define DISPLAY_REGISTER        1
#define DISPLAY_ON              0x40

#define SPRITE_COUNT            32
#define SPRITE_ATTRIBUTE_BYTES  4
#define SPRITE_LIST_END         0xD0
// a sprite at this y would be written as the list's end (the chip shows sprites a line lower
// than their y, so the list holds y - 1)
#define SPRITE_Y_LEFT_OUT       0xD1

static const dl_u8 videoRegisterValues[VIDEO_REGISTER_COUNT] =
{
    0x02, // Graphics II mode
    0xA2, // 16 KB, display off, frame interrupt on, 16 x 16 sprites, not magnified
    0x06, // name table at $1800
    0xFF, // colour table at $2000
    0x03, // pattern table at $0000
    0x36, // sprite attribute table at $1B00
    0x07, // sprite pattern table at $3800
    COLOUR_BLACK // backdrop
};

dl_u8 controls_playerOne;
dl_u8 controls_playerTwo;

static dl_u8 spriteList[SPRITE_COUNT * SPRITE_ATTRIBUTE_BYTES];
static dl_u8 spriteListCount;

// Set by the frame interrupt, cleared by frame_wait.
static volatile dl_u8 frameHasStarted;

// The video chip's control port takes two bytes in a row, and the frame interrupt reads the
// status register, which makes the chip start again at the first byte: interrupts are off
// between the two.
static void writeVideoRegister(dl_u8 videoRegister, dl_u8 value)
{
    __asm__("di");
    VideoControlPort = value;
    VideoControlPort = videoRegister | VIDEO_REGISTER_WRITE;
    __asm__("ei");
}

void video_setWriteAddress(dl_u16 address)
{
    __asm__("di");
    VideoControlPort = (dl_u8)address;
    VideoControlPort = (dl_u8)(address >> 8) | VIDEO_ADDRESS_WRITE;
    __asm__("ei");
}

void video_writeByte(dl_u8 value)
{
    VideoDataPort = value;
}

// Copies 'size' bytes (HL = data, DE = size) to the video chip, at the address already set.
// While the screen is being drawn the chip needs 29 cycles between writes in this mode: an
// outi, a nop and a jp nz take 30.
static void copyToVideo(const dl_u8* data, dl_u16 size) __naked
{
    (void)data;
    (void)size;

    __asm
    ld c, #0x10             ; the data port of the video chip
    ld b, e                 ; B counts the bytes of a block of up to 256...
    ld a, e
    or a, a
    jr z, copy_block
    inc d                   ; ...and D the blocks, the first one being the E bytes left over
copy_block:
    outi
    nop
    jp nz, copy_block
    dec d
    jp nz, copy_block
    ret
    __endasm;
}

// Copies 'size' bytes (HL = data, DE = size, 1 to 256) to the video chip as fast as it can go.
// Only for the vertical blank, or with the display off, when the chip takes writes this fast.
static void copyToVideoDuringBlank(const dl_u8* data, dl_u16 size) __naked
{
    (void)data;
    (void)size;

    __asm
    ld b, e                 ; 256 bytes is a B of 0, which otir also takes as 256
    ld c, #0x10             ; the data port of the video chip
    otir
    ret
    __endasm;
}

void video_copy(const dl_u8* data, dl_u16 address, dl_u16 size)
{
    video_setWriteAddress(address);
    copyToVideo(data, size);
}

void video_fill(dl_u16 address, dl_u8 value, dl_u16 size)
{
    video_setWriteAddress(address);
    while (size)
    {
        VideoDataPort = value;
        size--;
    }
}

void video_initialise(void)
{
    for (dl_u8 loop = 0; loop < VIDEO_REGISTER_COUNT; loop++)
    {
        writeVideoRegister(loop, videoRegisterValues[loop]);
    }

    sprites_begin();
    sprites_end();
    sprites_copyToVideo();
}

void video_turnDisplayOn(void)
{
    writeVideoRegister(DISPLAY_REGISTER, videoRegisterValues[DISPLAY_REGISTER] | DISPLAY_ON);
}

void sprites_begin(void)
{
    spriteListCount = 0;
}

// Adds a sprite to the list; when the list is full, the sprite is left out. A sprite at y $D1
// is left out too (see SPRITE_Y_LEFT_OUT).
//
// Arguments: A = x, L = y, then pattern and colour on the stack, which this removes.
void sprites_add(dl_u8 x, dl_u8 y, dl_u8 pattern, dl_u8 colour) __naked
{
    (void)x;
    (void)y;
    (void)pattern;
    (void)colour;

    __asm
    ld c, a                 ; C = x
    ld b, l                 ; B = y
    ld a, (_spriteListCount)
    cp a, #32               ; SPRITE_COUNT
    jr nc, add_sprite_return
    ld e, a
    ld a, b
    cp a, #0xD1             ; SPRITE_Y_LEFT_OUT
    jr z, add_sprite_return
    ld a, e
    inc a
    ld (_spriteListCount), a
    ld a, e                 ; HL = the 4 bytes of the sprite in the list
    add a, a
    add a, a
    ld e, a
    ld d, #0
    ld hl, #_spriteList
    add hl, de
    ld (hl), b              ; y
    inc hl
    ld (hl), c              ; x
    inc hl
    pop de                  ; the return address
    pop bc                  ; C = pattern, B = colour
    ld (hl), c
    inc hl
    ld (hl), b
    ex de, hl
    jp (hl)
add_sprite_return:
    pop hl                  ; the return address
    pop bc                  ; pattern and colour
    jp (hl)
    __endasm;
}

void sprites_end(void)
{
    if (spriteListCount < SPRITE_COUNT)
    {
        spriteList[spriteListCount * SPRITE_ATTRIBUTE_BYTES] = SPRITE_LIST_END;
    }
}

// Only called in the vertical blank (right after frame_wait) or with the display off.
void sprites_copyToVideo(void)
{
    video_setWriteAddress(SPRITE_ATTRIBUTE_TABLE_ADDRESS);
    copyToVideoDuringBlank(spriteList, SPRITE_COUNT * SPRITE_ATTRIBUTE_BYTES);
}

// Called by the frame interrupt, at the start of every frame.
void m5_frameInterrupt(void)
{
    frameHasStarted = 1;
    Sound_PlayFrame();
}

static dl_u8 joystickControls(dl_u8 joystick)
{
    dl_u8 controls = 0;

    if (joystick & JOYSTICK_UP)
    {
        controls |= CONTROL_UP;
    }
    if (joystick & JOYSTICK_DOWN)
    {
        controls |= CONTROL_DOWN;
    }
    if (joystick & JOYSTICK_LEFT)
    {
        controls |= CONTROL_LEFT;
    }
    if (joystick & JOYSTICK_RIGHT)
    {
        controls |= CONTROL_RIGHT;
    }
    return controls;
}

static void readControls(void)
{
    dl_u8 joysticks = JoystickPort;
    dl_u8 keyboardJump = 0;

    if ((KeyboardRowZeroPort & KEY_SPACE) || (KeyboardRowFourPort & (KEY_Z | KEY_X)))
    {
        keyboardJump = CONTROL_JUMP;
    }

    controls_playerOne = joystickControls(joysticks) | keyboardJump;
    controls_playerTwo = joystickControls(joysticks >> PLAYER_TWO_SHIFT) | keyboardJump;
}

// Waits for the start of the next frame. The frame interrupt says when it starts.
void frame_wait(void)
{
    frameHasStarted = 0;

    while (!frameHasStarted)
    {
    }

    readControls();
}
