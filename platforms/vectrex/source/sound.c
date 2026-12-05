// The sound effects: the original's sounds as the NABU and MSX ports play them (lists of sound
// chip register writes made from recordings of the Color Computer's DAC by tools/coco2ay.py,
// generated as sound_data.c), 60 updates a second, two in each frame (see sound.h).
//
// One effect plays at a time, with a looping effect (running, climbing) under it: while an effect
// plays once (a jump, a landing, the splat, a pickup), the looping one waits, and carries on where
// it was when the other ends. Starting an effect that plays once silences the chip first.
//
// Besides the frame's second update, the player has one other thing to do at a time of its own:
// end a pulse (a register write marked with SOUND_PULSE_FLAG: the jump's, the footsteps' and the
// climbing's steps of the volume, as the original's DAC steps) after its length. Both are timed
// with the frame timer, like the second update (sound.h).

#include "sound.h"

#include "dl_sound.h"
#include "sound_data.h"

#define NO_LOOP                 0xff
#define MIXER_REGISTER          7
#define MIXER_NOTHING_ON        0x3f    // no tone, no noise, and the I/O port an input (bit 6 clear)
#define MIXER_KEPT_BITS         0x3f    // the I/O port stays an input whatever an effect writes
#define FIRST_VOLUME_REGISTER   8       // channels A, B and C's volumes
#define CHANNEL_COUNT           3
#define UPDATE_INTERVAL_STEPS   98      // 25000 cycles, in steps of the frame timer's high byte
// the drawing checks for the player's timed work once a piece (a room's chain, an object), so a
// pulse ends on average about this much after it is due (measured in MAME: 1500 cycles): it is
// made due that much sooner, so that the pulses are about as long as the original's
#define PULSE_CHECK_LATENESS_STEPS  6
#define REGISTER_NUMBER_BITS    0x0f
#define DUE_AT_ONCE             0xff    // the timer's high byte is below this until the frame runs over
#define NOTHING_DUE             0       // the timer's high byte is never below this

dl_u8 soundNextEventDue;

// when the frame's second update and the end of the pulse playing are due (as soundNextEventDue)
static dl_u8 secondUpdateDue;
static dl_u8 pulseEndDue;
static dl_u8 pulseRegister;             // the register the pulse playing was written to

static const dl_u8* playingOnce;        // the next update of the effect playing once, or NULL
static const dl_u8* loopingNext;        // the next update of the looping effect
static dl_u8 loopingSound = NO_LOOP;

// A register write, as the BIOS's Sound_Byte makes it: the register number is latched from the
// bus, then the value is written. (Not inlined, like the functions below: the compiler's copies
// of them take far more of the cartridge than the calls take time.)
static __attribute__((noinline)) void writeRegister(dl_u8 soundRegister, dl_u8 value)
{
    VIA_PORT_A = soundRegister;
    VIA_PORT_B = SOUND_CHIP_LATCH;
    VIA_PORT_B = SOUND_CHIP_INACTIVE;
    VIA_PORT_A = value;
    VIA_PORT_B = SOUND_CHIP_WRITE;
    VIA_PORT_B = SOUND_CHIP_INACTIVE;
}

// soundNextEventDue: the soonest of the two (the timer counts down, so the larger value)
static void updateNextEventDue(void)
{
    soundNextEventDue = secondUpdateDue > pulseEndDue ? secondUpdateDue : pulseEndDue;
}

// The due value for a number of the frame timer's high byte steps from now (at once if the frame
// has run over, or has fewer steps left)
static dl_u8 dueAfter(dl_u8 steps)
{
    dl_u8 timerHigh = VIA_T2_COUNT_HIGH;

    if ((VIA_INTERRUPT_FLAG_BITS & VIA_TIMER_2_RAN_OUT) || timerHigh <= steps)
    {
        return DUE_AT_ONCE;
    }
    return (dl_u8)(timerHigh - steps + 1);
}

static __attribute__((noinline)) void silence(void)
{
    dl_u8 channelLoop;

    // (a pulse playing ends with the rest)
    pulseEndDue = NOTHING_DUE;
    updateNextEventDue();

    writeRegister(MIXER_REGISTER, MIXER_NOTHING_ON);
    for (channelLoop = 0; channelLoop < CHANNEL_COUNT; channelLoop++)
    {
        writeRegister((dl_u8)(FIRST_VOLUME_REGISTER + channelLoop), 0);
    }
}

// Makes an effect's update; returns the next one, or NULL if that was the effect's last
static __attribute__((noinline)) const dl_u8* playUpdate(const dl_u8* position)
{
    dl_u8 writeCount = *position++;

    while (writeCount--)
    {
        dl_u8 soundRegister = *position++;
        dl_u8 value = *position++;

        if (soundRegister & SOUND_PULSE_FLAG)
        {
            // a pulse: the value now, 0 after its length
            dl_u8 lengthSteps = *position++;

            lengthSteps = lengthSteps > PULSE_CHECK_LATENESS_STEPS ? (dl_u8)(lengthSteps - PULSE_CHECK_LATENESS_STEPS) : 1;
            soundRegister &= REGISTER_NUMBER_BITS;
            pulseRegister = soundRegister;
            pulseEndDue = dueAfter(lengthSteps);
            updateNextEventDue();
        }
        if (soundRegister == MIXER_REGISTER)
        {
            value &= MIXER_KEPT_BITS;
        }
        writeRegister(soundRegister, value);
    }
    return *position == SOUND_END_OF_EFFECT ? NULL : position;
}

// The update of whichever effect is playing
static __attribute__((noinline)) void playEffects(void)
{
    if (playingOnce != NULL)
    {
        playingOnce = playUpdate(playingOnce);
    }
    else if (loopingSound != NO_LOOP)
    {
        loopingNext = playUpdate(loopingNext);
        if (loopingNext == NULL)
        {
            loopingNext = soundEffects[loopingSound];
        }
    }
}

void sound_init(void)
{
    silence();
}

void sound_firstUpdate(void)
{
    // the second update 25000 cycles from now
    secondUpdateDue = dueAfter(UPDATE_INTERVAL_STEPS);
    updateNextEventDue();
    playEffects();
}

void sound_handleEvents(void)
{
    dl_u8 timerHigh = VIA_T2_COUNT_HIGH;
    dl_u8 ranOut = VIA_INTERRUPT_FLAG_BITS & VIA_TIMER_2_RAN_OUT;

    // the pulse's end first: the second update may start the next pulse
    if (pulseEndDue != NOTHING_DUE && (timerHigh < pulseEndDue || ranOut))
    {
        pulseEndDue = NOTHING_DUE;
        writeRegister(pulseRegister, 0);
    }
    if (secondUpdateDue != NOTHING_DUE && (timerHigh < secondUpdateDue || ranOut))
    {
        secondUpdateDue = NOTHING_DUE;
        playEffects();
    }
    updateNextEventDue();
}

void sound_finishFrame(void)
{
    // what the drawing didn't get to: wait for each (the frame would only wait for its end
    // otherwise), or do it at once if the frame has run over its length (the timer's high byte is
    // then $FF and below, never below a due value)
    while (soundNextEventDue != NOTHING_DUE)
    {
        while (VIA_T2_COUNT_HIGH >= soundNextEventDue && !(VIA_INTERRUPT_FLAG_BITS & VIA_TIMER_2_RAN_OUT))
        {
        }
        sound_handleEvents();
    }
}

// What game_8bit needs: start an effect, once or looping; stop a looping one
void Sound_Play(dl_u8 soundIndex, dl_u8 loop)
{
    if (loop)
    {
        if (loopingSound != soundIndex)
        {
            loopingSound = soundIndex;
            loopingNext = soundEffects[soundIndex];
        }
        return;
    }
    silence();
    playingOnce = soundEffects[soundIndex];
    if (*playingOnce == SOUND_END_OF_EFFECT)
    {
        // an empty effect (one left out)
        playingOnce = NULL;
    }
}

void Sound_Stop(dl_u8 soundIndex)
{
    if (loopingSound == soundIndex)
    {
        loopingSound = NO_LOOP;
        silence();
    }
}
