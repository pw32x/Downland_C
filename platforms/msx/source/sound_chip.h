#ifndef SOUND_CHIP_INCLUDE_H
#define SOUND_CHIP_INCLUDE_H

// the MSX's sound chip, for the shared AY player

__sfr __at 0xA0 SoundRegisterPort;
__sfr __at 0xA1 SoundWritePort;

#define SOUND_CHIP_WRITE(soundRegister, value) do { SoundRegisterPort = (soundRegister); SoundWritePort = (value); } while (0)
#define SOUND_CHIP_DONE()

// the joystick ports' directions in the mixer: port B an output, port A an input, as the BIOS leaves them
#define SOUND_MIXER_PORT_BITS 0x80

// the frame interrupt plays the sound, so it's off while the game changes what's playing
#define SOUND_INTERRUPTS_OFF()  __asm__("di")
#define SOUND_INTERRUPTS_ON()   __asm__("ei")

// msx_hw/psgdac.s
void playSquareWave(void);

#endif
