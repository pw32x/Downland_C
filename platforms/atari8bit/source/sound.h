#ifndef SOUND_PLAYER_INCLUDE_H
#define SOUND_PLAYER_INCLUDE_H

// also included by sound_interrupt.s

#define SOUND_NO_PULSE                  0xff

#ifndef __ASSEMBLER__

#include "base_types.h"

// offset from POKEY's first register. the interrupt zeroes it when the pulse ends
extern volatile dl_u8 soundPulseRegister;

// the IRQ handler, not called from C
void soundPulseInterrupt(void);

void Sound_Init(void);

// once a frame
void Sound_Update(void);

// for pausing
void Sound_StopAll(void);

#endif

#endif
