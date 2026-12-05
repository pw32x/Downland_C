#ifndef SOUND_INCLUDE_H_VECTREX
#define SOUND_INCLUDE_H_VECTREX

#include "base_types.h"
#include "vectrex_bios.h"

// The sound effects (source/sound.c): the sound chip is changed 60 times a second, twice a frame.
// The first update is made after the frame's first game tick (sound_firstUpdate), the second
// 25000 cycles later, and a pulse (the jump's) ends a set time after it starts: the drawing checks
// for these between the pieces it draws (sound_secondUpdateIfDue), and the frame loop does them
// before waiting for the next frame if the drawing ended sooner (sound_finishFrame).

// Silences the sound chip, leaving its I/O port an input (the joystick buttons)
void sound_init(void);

// The frame's first update; the second is due 25000 cycles after it
void sound_firstUpdate(void);

// Does whatever of the player's timed work is due: the frame's second update, the end of a pulse
void sound_handleEvents(void);

// Does the timed work the drawing didn't get to, waiting until it is due
void sound_finishFrame(void);

// When the player's next timed work is due: once the frame timer's high byte is below this (0,
// which it never is below, when there is none)
extern dl_u8 soundNextEventDue;

// Does the player's timed work if it is due: one compare, cheap enough to check between any two
// pieces of drawing, where the beam is off and the next piece starts by setting up the beam again
// (the sound chip is written through the DAC's port). If the frame runs over its length before a
// check finds it due (the timer's high byte is then $FF and below), sound_finishFrame does it.
static inline void sound_secondUpdateIfDue(void)
{
    if (VIA_T2_COUNT_HIGH < soundNextEventDue)
    {
        sound_handleEvents();
    }
}

#endif
