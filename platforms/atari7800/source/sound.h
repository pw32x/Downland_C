#ifndef SOUND_PLAYER_INCLUDE_H
#define SOUND_PLAYER_INCLUDE_H

// also included by startup.s

// soundPulseStage, counted down by the display list interrupts
#define SOUND_PULSE_STAGE_NONE          0
#define SOUND_PULSE_STAGE_PLAYING       1
#define SOUND_PULSE_STAGE_WAITING       2

#ifndef __ASSEMBLER__

void Sound_Init(void);

// once a frame, right after the visible zones
void Sound_Update(void);

// for pausing
void Sound_StopAll(void);

#endif

#endif
