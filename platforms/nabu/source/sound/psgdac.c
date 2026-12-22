// psgdac.c - the NABU's part of the shared AY player: the mixer's I/O port bits, and the splat's
// square waves (the wave is in soundSquareWaveLevel, soundSquareWaveWait and
// soundSquareWavePeriods, see sound_player.h).
//
// Channel A's volume register is used as a DAC: switched between the level and 0, with the CPU
// waiting in between, as the original does. The MSX's copy of this routine has a wait cycle on
// each instruction fetch; the nops and the inc hl here make the NABU's take exactly as long, so both
// play the same data. A turn of the wait loop is 30 cycles.

#include "sound_chip.h"
#include "sound_player.h"

#define MIXER_REGISTER      7
#define MIXER_PORT_BITS     0xC0

dl_u8 soundMixerPortBits;

void nabu_initSound(void)
{
    IO_AYLATCH = MIXER_REGISTER;
    soundMixerPortBits = IO_AYDATA & MIXER_PORT_BITS;
    Sound_StopAll();
}

void playSquareWave(void) __naked
{
    __asm
    ld      a,8
    out     (0x41),a                ; volume of channel A: stays selected for the writes below
    ld      a,(_soundSquareWaveLevel)
    ld      d,a
    ld      bc,(_soundSquareWaveWait)
    ld      a,(_soundSquareWavePeriods)
    ld      e,a
psgdac_square_loop:
    ld      a,d
    out     (0x40),a
    ld      h,b
    ld      l,c
psgdac_square_on:
    dec     hl
    ld      a,h
    or      l
    nop
    jr      nz,psgdac_square_on
    nop
    xor     a
    out     (0x40),a
    ld      h,b
    ld      l,c
psgdac_square_off:
    dec     hl
    ld      a,h
    or      l
    nop
    jr      nz,psgdac_square_off
    inc     hl
    dec     e
    jr      nz,psgdac_square_loop
    ret
    __endasm;
}
