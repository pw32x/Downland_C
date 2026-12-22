#ifndef SOUND_CHIP_INCLUDE_H
#define SOUND_CHIP_INCLUDE_H

// the TI-99's sound chip, for the shared SN76489 player

#include "ti99_hardware.h"

#define SOUND_CHIP_WRITE(value) SOUND_CHIP_PORT = (value)

// the main loop plays the sound, not an interrupt
#define SOUND_INTERRUPTS_OFF()
#define SOUND_INTERRUPTS_ON()

#endif
