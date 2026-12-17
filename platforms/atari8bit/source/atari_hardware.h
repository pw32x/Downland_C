#ifndef ATARI_HARDWARE_INCLUDE_H
#define ATARI_HARDWARE_INCLUDE_H

// hardware registers for the 5200 (-DATARI5200) and the 400/800/XL/XE.
// same chips, but GTIA and POKEY sit at different addresses
//
// also included by the assembly, so #defines only, and no brackets round the
// addresses. the assembler reads a bracketed address as indirect

#ifdef ATARI5200
#define GTIA_BASE                       0xC000
#define POKEY_BASE                      0xE800
#else
#define GTIA_BASE                       0xD000
#define POKEY_BASE                      0xD200
#endif

#define ANTIC_BASE                      0xD400

// ANTIC
#define ANTIC_DMA_CONTROL_ADDRESS       ANTIC_BASE + 0x00
#define ANTIC_DISPLAY_LIST_LOW_ADDRESS  ANTIC_BASE + 0x02
#define ANTIC_DISPLAY_LIST_HIGH_ADDRESS ANTIC_BASE + 0x03
#define ANTIC_WAIT_FOR_SYNC_ADDRESS     ANTIC_BASE + 0x0A
#define ANTIC_VERTICAL_COUNT_ADDRESS    ANTIC_BASE + 0x0B
#define ANTIC_NMI_ENABLE_ADDRESS        ANTIC_BASE + 0x0E
#define ANTIC_NMI_RESET_ADDRESS         ANTIC_BASE + 0x0F

#define DMA_NARROW_PLAYFIELD            0x01
#define DMA_DISPLAY_LIST                0x20

// display list instructions
#define DISPLAY_LIST_BLANK_8_LINES      0x70
#define DISPLAY_LIST_MODE_E             0x0E        // 128 pixels when narrow, 2 bits a pixel
#define DISPLAY_LIST_LOAD_MEMORY_SCAN   0x40        // the next two bytes are the screen address
#define DISPLAY_LIST_JUMP_AND_WAIT      0x41        // back to the start, wait for the blank

// GTIA
#define GTIA_TRIGGER_0_ADDRESS          GTIA_BASE + 0x10
#define GTIA_TRIGGER_1_ADDRESS          GTIA_BASE + 0x11
#define GTIA_PLAYFIELD_COLOR_0_ADDRESS  GTIA_BASE + 0x16
#define GTIA_PLAYFIELD_COLOR_1_ADDRESS  GTIA_BASE + 0x17
#define GTIA_PLAYFIELD_COLOR_2_ADDRESS  GTIA_BASE + 0x18
#define GTIA_PLAYFIELD_COLOR_3_ADDRESS  GTIA_BASE + 0x19
#define GTIA_BACKGROUND_COLOR_ADDRESS   GTIA_BASE + 0x1A
#define GTIA_PRIORITY_ADDRESS           GTIA_BASE + 0x1B
#define GTIA_GRAPHICS_CONTROL_ADDRESS   GTIA_BASE + 0x1D
#define GTIA_CONSOLE_ADDRESS            GTIA_BASE + 0x1F

// 0 while the button is down
#define TRIGGER_PRESSED_BIT             0x01

// 5200: lets the stick pots charge. bits 0-1 pick the controller POKEY scans
#define CONSOLE_POT_ENABLE              0x04

// computers: START is 0 while down. writing, bits 0-2 must be 0 to read the keys,
// and bit 3 is the speaker at rest
#define CONSOLE_START_KEY_BIT           0x01
#define CONSOLE_KEYS_READABLE           0x08

// computers only. joysticks 1 and 2 in the low and high nibbles, 0 while pressed
#define PIA_PORT_A_ADDRESS              0xD300
#define JOYSTICK_UP_BIT                 0x01
#define JOYSTICK_DOWN_BIT               0x02
#define JOYSTICK_LEFT_BIT               0x04
#define JOYSTICK_RIGHT_BIT              0x08
#define JOYSTICK_SECOND_PORT_SHIFT      4

// computers: writing here picks the MegaCart bank
#define CARTRIDGE_CONTROL_ADDRESS       0xD500

// POKEY. some addresses are one register read and another written
#define POKEY_POT_0_ADDRESS             POKEY_BASE + 0x00
#define POKEY_AUDIO_FREQUENCY_1_ADDRESS POKEY_BASE + 0x00
#define POKEY_AUDIO_FREQUENCY_2_ADDRESS POKEY_BASE + 0x02
#define POKEY_AUDIO_CONTROL_ADDRESS     POKEY_BASE + 0x08
#define POKEY_KEYBOARD_CODE_ADDRESS     POKEY_BASE + 0x09
#define POKEY_START_TIMERS_ADDRESS      POKEY_BASE + 0x09
#define POKEY_POT_GO_ADDRESS            POKEY_BASE + 0x0B
#define POKEY_IRQ_ENABLE_ADDRESS        POKEY_BASE + 0x0E
#define POKEY_SERIAL_STATUS_ADDRESS     POKEY_BASE + 0x0F
#define POKEY_SERIAL_CONTROL_ADDRESS    POKEY_BASE + 0x0F

// frequency and control for 4 channels
#define POKEY_CHANNEL_REGISTER_COUNT    8

#define AUDIO_CONTROL_CHANNEL_1_FAST    0x40        // 1.79 MHz
#define AUDIO_CONTROL_CHANNEL_3_FAST    0x20        // 1.79 MHz
#define AUDIO_CONTROL_JOIN_1_AND_2      0x10        // 16 bit
#define AUDIO_CONTROL_JOIN_3_AND_4      0x08        // 16 bit

// writing 0 also clears the interrupt
#define IRQ_TIMER_2                     0x02

// VIMIRQ. the BIOS/OS jumps through it with nothing pushed, so the handler saves
// its own registers and ends with RTI
#ifdef ATARI5200
#define IMMEDIATE_IRQ_VECTOR_ADDRESS    0x0200
#else
#define IMMEDIATE_IRQ_VECTOR_ADDRESS    0x0216
#endif

// keyboard, or the 5200's keypad
#define SERIAL_CONTROL_KEYBOARD_DEBOUNCE 0x01
#define SERIAL_CONTROL_KEYBOARD_SCAN    0x02

// 0 while down. on the 5200, shift is the bottom fire button
#define SERIAL_STATUS_KEY_DOWN_BIT      0x04
#define SERIAL_STATUS_SHIFT_DOWN_BIT    0x08

#ifndef __ASSEMBLER__

#define HARDWARE_REGISTER(address)      (*(volatile unsigned char*)(address))

#define ANTIC_DMA_CONTROL               HARDWARE_REGISTER(ANTIC_DMA_CONTROL_ADDRESS)
#define ANTIC_DISPLAY_LIST_LOW          HARDWARE_REGISTER(ANTIC_DISPLAY_LIST_LOW_ADDRESS)
#define ANTIC_DISPLAY_LIST_HIGH         HARDWARE_REGISTER(ANTIC_DISPLAY_LIST_HIGH_ADDRESS)
#define ANTIC_WAIT_FOR_SYNC             HARDWARE_REGISTER(ANTIC_WAIT_FOR_SYNC_ADDRESS)
#define ANTIC_VERTICAL_COUNT            HARDWARE_REGISTER(ANTIC_VERTICAL_COUNT_ADDRESS)

#define GTIA_TRIGGER_0                  HARDWARE_REGISTER(GTIA_TRIGGER_0_ADDRESS)
#define GTIA_TRIGGER_1                  HARDWARE_REGISTER(GTIA_TRIGGER_1_ADDRESS)
#define GTIA_PLAYFIELD_COLOR_0          HARDWARE_REGISTER(GTIA_PLAYFIELD_COLOR_0_ADDRESS)
#define GTIA_PLAYFIELD_COLOR_1          HARDWARE_REGISTER(GTIA_PLAYFIELD_COLOR_1_ADDRESS)
#define GTIA_PLAYFIELD_COLOR_2          HARDWARE_REGISTER(GTIA_PLAYFIELD_COLOR_2_ADDRESS)
#define GTIA_BACKGROUND_COLOR           HARDWARE_REGISTER(GTIA_BACKGROUND_COLOR_ADDRESS)
#define GTIA_PRIORITY                   HARDWARE_REGISTER(GTIA_PRIORITY_ADDRESS)
#define GTIA_GRAPHICS_CONTROL           HARDWARE_REGISTER(GTIA_GRAPHICS_CONTROL_ADDRESS)
#define GTIA_CONSOLE                    HARDWARE_REGISTER(GTIA_CONSOLE_ADDRESS)
#define GTIA_TRIGGER(number)            HARDWARE_REGISTER(GTIA_TRIGGER_0_ADDRESS + (number))

#define POKEY_POT(number)               HARDWARE_REGISTER(POKEY_POT_0_ADDRESS + (number))
#define POKEY_REGISTER(offset)          HARDWARE_REGISTER(POKEY_BASE + (offset))
#define POKEY_AUDIO_FREQUENCY_1         HARDWARE_REGISTER(POKEY_AUDIO_FREQUENCY_1_ADDRESS)
#define POKEY_AUDIO_FREQUENCY_2         HARDWARE_REGISTER(POKEY_AUDIO_FREQUENCY_2_ADDRESS)
#define POKEY_AUDIO_CONTROL             HARDWARE_REGISTER(POKEY_AUDIO_CONTROL_ADDRESS)
#define POKEY_START_TIMERS              HARDWARE_REGISTER(POKEY_START_TIMERS_ADDRESS)
#define POKEY_IRQ_ENABLE                HARDWARE_REGISTER(POKEY_IRQ_ENABLE_ADDRESS)
#define IMMEDIATE_IRQ_VECTOR            (*(void (**)(void))IMMEDIATE_IRQ_VECTOR_ADDRESS)
#define POKEY_KEYBOARD_CODE             HARDWARE_REGISTER(POKEY_KEYBOARD_CODE_ADDRESS)
#define POKEY_POT_GO                    HARDWARE_REGISTER(POKEY_POT_GO_ADDRESS)
#define POKEY_SERIAL_STATUS             HARDWARE_REGISTER(POKEY_SERIAL_STATUS_ADDRESS)
#define POKEY_SERIAL_CONTROL            HARDWARE_REGISTER(POKEY_SERIAL_CONTROL_ADDRESS)

#define PIA_PORT_A                      HARDWARE_REGISTER(PIA_PORT_A_ADDRESS)
#define CARTRIDGE_CONTROL               HARDWARE_REGISTER(CARTRIDGE_CONTROL_ADDRESS)

#endif

#endif
