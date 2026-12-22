#ifndef SOUND_CHIP_INCLUDE_H
#define SOUND_CHIP_INCLUDE_H

// the ColecoVision's sound chip, for the shared SN76489 player

__sfr __at 0xFF SoundPort;

#define SOUND_CHIP_WRITE(value) SoundPort = (value)

// the frame interrupt (an NMI) plays the sound, so it's held off while the game changes what's
// playing. these are SGlib's VDP semaphore calls: a frame that comes in meanwhile is served on rst 0x08
#define SOUND_INTERRUPTS_OFF()  __asm__("rst 0x10")
#define SOUND_INTERRUPTS_ON()   __asm__("rst 0x08")

#endif
