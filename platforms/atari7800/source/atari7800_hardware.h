#ifndef ATARI7800_HARDWARE_INCLUDE_H
#define ATARI7800_HARDWARE_INCLUDE_H

#include "base_types.h"

#define HARDWARE_REGISTER(address) (*(volatile dl_u8*)(address))

// TIA: sound and buttons
#define TIA_PLAYER_ONE_BUTTON           HARDWARE_REGISTER(0x0C)   // INPT4: bit 7 clear while pressed
#define TIA_PLAYER_TWO_BUTTON           HARDWARE_REGISTER(0x0D)   // INPT5
#define TIA_AUDIO_CONTROL_0             HARDWARE_REGISTER(0x15)   // AUDC0: the tone's waveform
#define TIA_AUDIO_CONTROL_1             HARDWARE_REGISTER(0x16)
#define TIA_AUDIO_FREQUENCY_0           HARDWARE_REGISTER(0x17)   // AUDF0: the tone's pitch divider
#define TIA_AUDIO_FREQUENCY_1           HARDWARE_REGISTER(0x18)
#define TIA_AUDIO_VOLUME_0              HARDWARE_REGISTER(0x19)   // AUDV0: 0 to 15
#define TIA_AUDIO_VOLUME_1              HARDWARE_REGISTER(0x1A)
#define TIA_BUTTON_PRESSED_BIT          0x80
#define TIA_AUDIO_REGISTER(offset)      (((volatile dl_u8*)0x15)[offset])   // from AUDC0
#define TIA_AUDIO_VOLUME_ONLY           0     // for AUDC
#define TIA_AUDIO_PURE_TONE             4

// MARIA: graphics
#define MARIA_BACKGROUND_COLOR          HARDWARE_REGISTER(0x20)   // BACKGRND
#define MARIA_PALETTE_0_COLOR_1         HARDWARE_REGISTER(0x21)   // P0C1, for pixel value 01
#define MARIA_PALETTE_0_COLOR_2         HARDWARE_REGISTER(0x22)   // P0C2, for pixel value 10
#define MARIA_PALETTE_0_COLOR_3         HARDWARE_REGISTER(0x23)   // P0C3, for pixel value 11
#define MARIA_PALETTE_1_COLOR_1         HARDWARE_REGISTER(0x25)   // P1C1
#define MARIA_PALETTE_1_COLOR_2         HARDWARE_REGISTER(0x26)   // P1C2
#define MARIA_PALETTE_1_COLOR_3         HARDWARE_REGISTER(0x27)   // P1C3
#define MARIA_PALETTE_2_COLOR_1         HARDWARE_REGISTER(0x29)   // P2C1
#define MARIA_PALETTE_2_COLOR_2         HARDWARE_REGISTER(0x2A)   // P2C2
#define MARIA_PALETTE_2_COLOR_3         HARDWARE_REGISTER(0x2B)   // P2C3
#define MARIA_STATUS                    HARDWARE_REGISTER(0x28)   // MSTAT: bit 7 set in vertical blank
#define MARIA_DISPLAY_LIST_LIST_HIGH    HARDWARE_REGISTER(0x2C)   // DPPH
#define MARIA_DISPLAY_LIST_LIST_LOW     HARDWARE_REGISTER(0x30)   // DPPL
#define MARIA_CHARACTER_BASE            HARDWARE_REGISTER(0x34)   // CHARBASE: high byte of the character set
#define MARIA_CONTROL                   HARDWARE_REGISTER(0x3C)   // CTRL
#define MARIA_STATUS_VERTICAL_BLANK     0x80

// CTRL: DMA on, one byte wide characters, background colour border, 320A/320C read mode
#define MARIA_CONTROL_DISPLAY_ON        0x43
// CTRL: DMA off (the screen shows the background colour)
#define MARIA_CONTROL_DISPLAY_OFF       0x7F

// RIOT: joysticks, console switches and the timer
#define RIOT_JOYSTICKS                  HARDWARE_REGISTER(0x280)  // SWCHA: a bit clear for each direction held
#define RIOT_CONSOLE_SWITCHES           HARDWARE_REGISTER(0x282)  // SWCHB: a bit clear for each switch pressed
#define RIOT_TIMER                      HARDWARE_REGISTER(0x284)  // INTIM: the timer's count
#define RIOT_TIMER_FLAGS                HARDWARE_REGISTER(0x285)  // TIMINT
#define RIOT_TIMER_START_64_CYCLES      HARDWARE_REGISTER(0x296)  // TIM64T: starts the timer, counting down every 64 cycles
#define RIOT_TIMER_PASSED_ZERO          0x80                      // TIMINT: set once the count has passed zero

#define JOYSTICK_ONE_RIGHT              0x80
#define JOYSTICK_ONE_LEFT               0x40
#define JOYSTICK_ONE_DOWN               0x20
#define JOYSTICK_ONE_UP                 0x10
#define JOYSTICK_TWO_RIGHT              0x08
#define JOYSTICK_TWO_LEFT               0x04
#define JOYSTICK_TWO_DOWN               0x02
#define JOYSTICK_TWO_UP                 0x01
#define CONSOLE_SWITCH_PAUSE            0x08

// the display list list, in RAM for the interrupts to change
extern volatile dl_u8 displayListList[];

// goes up once a frame, when MARIA is done with the visible zones
extern volatile dl_u8 atari7800_frameCounter;

#endif
