#ifndef SOUND_PLAYER_INCLUDE_H
#define SOUND_PLAYER_INCLUDE_H

#include "base_types.h"

void Sound_PlayFrame(void);
void Sound_StopAll(void);

// the square wave the port's playSquareWave plays: channel A's volume register switched between
// the level and 0, waiting soundSquareWaveWait turns of its wait loop (30 cycles) in between
extern dl_u8 soundSquareWaveLevel;
extern dl_u16 soundSquareWaveWait;
extern dl_u8 soundSquareWavePeriods;

#endif
