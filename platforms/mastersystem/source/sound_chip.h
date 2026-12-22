#ifndef SOUND_CHIP_INCLUDE_H
#define SOUND_CHIP_INCLUDE_H

// the Master System's sound chip, for the shared SN76489 player

__sfr __at 0x7F SoundPort;

#define SOUND_CHIP_WRITE(value) SoundPort = (value)

// the frame interrupt plays the sound, so it's off while the game changes what's playing
#define SOUND_INTERRUPTS_OFF()  __asm__("di")
#define SOUND_INTERRUPTS_ON()   __asm__("ei")

#endif
