#ifndef SOUND_CHIP_INCLUDE_H
#define SOUND_CHIP_INCLUDE_H

// the NABU's sound chip, for the shared AY player

#include <arch/nabu.h>

#include "base_types.h"

#define INTERRUPT_MASK_REGISTER 14

#define SOUND_CHIP_WRITE(soundRegister, value) do { IO_AYLATCH = (soundRegister); IO_AYDATA = (value); } while (0)

// z88dk's interrupt code expects the interrupt mask register to be left selected
#define SOUND_CHIP_DONE()       IO_AYLATCH = INTERRUPT_MASK_REGISTER

// the I/O ports' directions in the mixer, as the system left them (the interrupt mask is on port A)
#define SOUND_MIXER_PORT_BITS   soundMixerPortBits

// the main loop plays the sound, not an interrupt
#define SOUND_INTERRUPTS_OFF()
#define SOUND_INTERRUPTS_ON()

// sound/psgdac.c
extern dl_u8 soundMixerPortBits;
void nabu_initSound(void);      // reads soundMixerPortBits and silences the chip
void playSquareWave(void);

#endif
