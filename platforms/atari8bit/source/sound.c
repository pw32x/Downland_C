// the original's sounds as POKEY writes, made from DLSoundGenerator's .wav files
// by tools/make_pokey_sounds.py. one update a frame
//
// one effect at a time. a looping effect (running, climbing) waits while a one-shot
// plays, then carries on where it was
//
// channels 1+2 are a 16 bit timer that ends the pulses (sound_interrupt.s).
// channel 1's control register in volume only mode is a 4 bit DAC. channels 3+4 are
// a 16 bit tone
//
// only Sound_Update reads the effect data, so on the computers it can all sit in
// the draw bank. Sound_Play and Sound_Stop just say what plays next

#include "sound.h"

#include "atari_hardware.h"
#include "dl_sound.h"
#include "sound_effects.h"

#define NO_SOUND                        0xff

#define CHANNEL_CONTROL_1_OFFSET        1
#define CHANNEL_CONTROL_4_OFFSET        7

// the timer runs out after high * 256 + low + 7 cycles, so n steps of 256 is n - 1 in the high byte
#define PULSE_TIMER_CYCLES_ADDED        7
#define PULSE_TIMER_LOW_BYTE            (0x100 - PULSE_TIMER_CYCLES_ADDED)

#define AUDIO_CONTROL_SETUP             (AUDIO_CONTROL_CHANNEL_1_FAST | AUDIO_CONTROL_CHANNEL_3_FAST | \
                                         AUDIO_CONTROL_JOIN_1_AND_2 | AUDIO_CONTROL_JOIN_3_AND_4)

// next is NULL to start from the beginning
typedef struct
{
    const dl_u8* next;
    dl_u8 idleUpdates;
} EffectPosition;

static EffectPosition playingOnce;
static EffectPosition looping;
static dl_u8 playingOnceSound = NO_SOUND;
static dl_u8 loopingSound = NO_SOUND;

static void endPulse(void)
{
    // interrupt off first so it can't end it too
    POKEY_IRQ_ENABLE = 0;

    if (soundPulseRegister != SOUND_NO_PULSE)
    {
        POKEY_REGISTER(soundPulseRegister) = 0;
        soundPulseRegister = SOUND_NO_PULSE;
    }
}

static void startPulse(dl_u8 pokeyRegister, dl_u8 value, dl_u8 lengthInSteps)
{
    endPulse();

    POKEY_AUDIO_FREQUENCY_1 = PULSE_TIMER_LOW_BYTE;
    POKEY_AUDIO_FREQUENCY_2 = lengthInSteps - 1;
    POKEY_REGISTER(pokeyRegister) = value;
    soundPulseRegister = pokeyRegister;

    // restart the timers
    POKEY_START_TIMERS = 0;
    POKEY_IRQ_ENABLE = IRQ_TIMER_2;
}

static void silence(void)
{
    endPulse();
    POKEY_REGISTER(CHANNEL_CONTROL_1_OFFSET) = 0;
    POKEY_REGISTER(CHANNEL_CONTROL_4_OFFSET) = 0;
}

// returns FALSE after the effect's last update
static dl_u8 playUpdate(EffectPosition* effect, dl_u8 soundIndex)
{
    const dl_u8* position = effect->next;

    if (position == NULL)
    {
        position = soundEffects[soundIndex];
        effect->idleUpdates = 0;
    }

    if (effect->idleUpdates)
    {
        effect->idleUpdates--;
    }
    else
    {
        dl_u8 writeCount = *position++;

        if (writeCount & SOUND_IDLE_FLAG)
        {
            // this update counts as the first idle one
            effect->idleUpdates = (writeCount & SOUND_IDLE_COUNT_MASK) - 1;
            writeCount = 0;
        }

        while (writeCount--)
        {
            dl_u8 pokeyRegister = *position++;
            dl_u8 value = *position++;

            if (pokeyRegister & SOUND_PULSE_FLAG)
            {
                dl_u8 lengthInSteps = *position++;

                startPulse(pokeyRegister & ~SOUND_PULSE_FLAG, value, lengthInSteps);
            }
            else
            {
                POKEY_REGISTER(pokeyRegister) = value;
            }
        }
    }

    effect->next = position;

    return effect->idleUpdates || *position != SOUND_END_OF_EFFECT;
}

void Sound_Init(void)
{
    // IRQs are still off from startup
    soundPulseRegister = SOUND_NO_PULSE;
    POKEY_IRQ_ENABLE = 0;
    IMMEDIATE_IRQ_VECTOR = soundPulseInterrupt;
    POKEY_AUDIO_CONTROL = AUDIO_CONTROL_SETUP;
    silence();

    __asm__ volatile("cli");
}

void Sound_Update(void)
{
    if (playingOnceSound != NO_SOUND)
    {
        if (!playUpdate(&playingOnce, playingOnceSound))
        {
            playingOnceSound = NO_SOUND;
        }
    }
    else if (loopingSound != NO_SOUND)
    {
        if (!playUpdate(&looping, loopingSound))
        {
            // start over
            looping.next = NULL;
        }
    }
}

void Sound_StopAll(void)
{
    playingOnceSound = NO_SOUND;
    loopingSound = NO_SOUND;
    silence();
}

// called from dozens of places in the player code. inlined they'd cost about 1 KB

__attribute__((noinline)) void Sound_Play(dl_u8 soundIndex, dl_u8 loop)
{
    if (loop)
    {
        if (loopingSound != soundIndex)
        {
            loopingSound = soundIndex;
            looping.next = NULL;
        }

        return;
    }

    silence();
    playingOnceSound = soundIndex;
    playingOnce.next = NULL;
}

__attribute__((noinline)) void Sound_Stop(dl_u8 soundIndex)
{
    if (loopingSound == soundIndex)
    {
        loopingSound = NO_SOUND;
        silence();
    }
}
