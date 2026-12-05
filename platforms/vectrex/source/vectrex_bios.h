#ifndef VECTREX_BIOS_INCLUDE_H
#define VECTREX_BIOS_INCLUDE_H

// The Vectrex BIOS routines and RAM locations the port uses, called directly at their BIOS
// addresses. (VIDE's PeerC wrappers are written for -mint8, where int is 8 bits; this port
// keeps int at 16 bits, so it has its own, with 8-bit parameters.)
//
// The BIOS routines expect the direct page register to be $D0 (the VIA). Wait_Recal sets it
// at the start of every frame and the compiled code never changes it.

#include "base_types.h"

// BIOS RAM
#define VEC_JOY_1_X             (*(volatile dl_s8*)0xc81b)  // after Joy_Digital: <0 left, >0 right
#define VEC_JOY_1_Y             (*(volatile dl_s8*)0xc81c)  // <0 down, >0 up
#define VEC_JOY_MUX_1_X         (*(volatile dl_u8*)0xc81f)  // which joystick axes Joy_Digital reads
#define VEC_JOY_MUX_1_Y         (*(volatile dl_u8*)0xc820)
#define VEC_JOY_MUX_2_X         (*(volatile dl_u8*)0xc821)
#define VEC_JOY_MUX_2_Y         (*(volatile dl_u8*)0xc822)
#define VEC_LINE_PATTERN        (*(volatile dl_u8*)0xc829)  // Draw_VL_mode's lines: the beam's on
                                                            // and off bits, shifted out as it draws
#define VEC_REFRESH_LOW         (*(volatile dl_u8*)0xc83d)  // Wait_Recal's frame length in cycles,
#define VEC_REFRESH_HIGH        (*(volatile dl_u8*)0xc83e)  // low byte first

// the VIA
#define VIA_PORT_B              (*(volatile dl_u8*)0xd000)
#define VIA_PORT_A              (*(volatile dl_u8*)0xd001)  // the DAC, and the sound chip's bus
#define VIA_DDR_A               (*(volatile dl_u8*)0xd003)
#define VIA_T1_COUNT_LOW        (*(volatile dl_u8*)0xd004)  // the scale of lines and moves
#define VIA_T2_COUNT_HIGH       (*(volatile dl_u8*)0xd009)  // the frame timer's high byte (reading
                                                            // the low byte would stop Wait_Recal's wait)
#define VIA_INTERRUPT_FLAG_BITS (*(volatile dl_u8*)0xd00d)  // reading it changes nothing
#define VIA_TIMER_2_RAN_OUT     0x20                        // its flag: the frame timer has run out

// Waits for the frame timer to run out, restarts it and resets the beam to the center
static inline void bios_waitRecal(void)
{
    asm volatile("jsr 0xf192" ::: "d", "x", "y", "memory", "cc");
}

static inline void bios_setIntensity(dl_u8 intensity)
{
    asm volatile("lda %0\n\tjsr 0xf2ab" :: "m" (intensity) : "d", "x", "memory", "cc");
}

// Moves the beam back to the center of the screen
static inline void bios_reset0Ref(void)
{
    asm volatile("jsr 0xf354" ::: "d", "x", "memory", "cc");
}

static inline void bios_setScale(dl_u8 scale)
{
    VIA_T1_COUNT_LOW = scale;
}

// Moves the beam (y, x) from where it is, at the current scale, without drawing
static inline void bios_moveTo(dl_s8 y, dl_s8 x)
{
    asm volatile("lda %0\n\tldb %1\n\tjsr 0xf312" :: "m" (y), "m" (x) : "d", "x", "memory", "cc");
}

// Draws a run of lines: [line count - 1][scale] then (y, x) per line. It's the port's own
// version of the BIOS's Draw_VLcs (line_drawing.s): it does its bookkeeping while each line
// draws, and turns the beam off at every corner the way the BIOS does.
static inline void bios_drawVLcs(const dl_s8* run)
{
    asm volatile("ldx %0\n\tjsr _drawRunOverlapped" :: "m" (run) : "d", "x", "y", "memory", "cc");
}

// Draws a list of steps, each [mode][y][x]: mode $FF draws a line, 0 moves without drawing,
// 1 ends the list. At the current scale, from where the beam is.
static inline void bios_drawVLmode(const dl_s8* list)
{
    asm volatile("ldx %0\n\tjsr 0xf46e" :: "m" (list) : "d", "x", "memory", "cc");
}

// The buttons held (a bit set for each: joystick 1's four in bits 0 to 3, joystick 2's in 4 to 7),
// read from the sound chip's I/O port A the way Read_Btns reads them, without the BIOS's work on
// the bytes this port doesn't use (each button's own byte, and which were just pressed). Each step
// on the sound chip's bus takes at least as long as in the BIOS (compiled C reaches the VIA by
// full addresses, and the NOPs keep the BIOS's waits), never less.
#define SOUND_CHIP_IO_PORT_A    0x0e    // the sound chip's register with the buttons
#define SOUND_CHIP_LATCH        0x19    // port B: the sound chip latches the register number
#define SOUND_CHIP_READ         0x09    // port B: the sound chip puts the register on the bus
#define SOUND_CHIP_INACTIVE     0x01    // port B: the sound chip off the bus (the multiplexer off)
#define SOUND_CHIP_WRITE        0x11    // port B: the sound chip takes the bus's value into the register
#define VIA_PORT_A_INPUT        0x00
#define VIA_PORT_A_OUTPUT       0xff

static inline dl_u8 readButtonsHeld(void)
{
    dl_u8 buttons;

    VIA_PORT_A = SOUND_CHIP_IO_PORT_A;
    VIA_PORT_B = SOUND_CHIP_LATCH;
    asm volatile("nop");
    VIA_PORT_B = SOUND_CHIP_INACTIVE;
    VIA_DDR_A = VIA_PORT_A_INPUT;
    VIA_PORT_B = SOUND_CHIP_READ;
    asm volatile("nop");
    buttons = (dl_u8)~VIA_PORT_A;   // a button pulls its line low
    VIA_PORT_B = SOUND_CHIP_INACTIVE;
    VIA_DDR_A = VIA_PORT_A_OUTPUT;
    return buttons;
}

// Reads joystick 1 into VEC_JOY_1_X and VEC_JOY_1_Y (as set up by VEC_JOY_MUX_...)
static inline void bios_readJoystick(void)
{
    asm volatile("jsr 0xf1f8" ::: "d", "x", "y", "memory", "cc");
}

#endif
