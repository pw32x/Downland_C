// plays the sound effects (sounds.c, in PSGlib's format) for the SN76489 ports. The port's
// sound_chip.h says how to write to its sound chip.
//
// Sound_PlayFrame is called once a frame. One effect plays at a time; a one-shot effect (jump,
// land...) plays over a looping one (running, climbing) and the loop starts again afterwards.
// Starting a loop cuts off the one-shot.
//
// The format: each byte of $40 or more goes to the sound chip. $38 ends the frame, and $39 to $3F
// end it and skip 1 to 7 more frames. $08 to $37 plays (value - $08 + 4) bytes from the offset in
// the next two bytes (from the effect's start), then carries on after them. $01 marks where a
// looping effect starts again, and $00 ends the effect.

#include "base_types.h"
#include "dl_sound.h"
#include "sounds.h"
#include "sound_chip.h"
#include "sound_player.h"

#define COMMAND_END             0x00
#define COMMAND_LOOP_POINT      0x01
#define COMMAND_SUBSTRING       0x08
#define COMMAND_SUBSTRING_EXTRA 4
#define COMMAND_FRAME_END       0x38
#define FRAMES_TO_SKIP_MASK     0x07
#define FIRST_CHIP_BYTE         0x40

#define SILENCE_CHANNEL_0       0x9F
#define SILENCE_CHANNEL_1       0xBF
#define SILENCE_CHANNEL_2       0xDF
#define SILENCE_CHANNEL_3       0xFF

#define NO_SOUND                0xFF

static const dl_u8* const soundEffects[SOUND_NUM_SOUNDS] =
{
    jump_psg,           // SOUND_JUMP
    land_psg,           // SOUND_LAND
    transition_psg,     // SOUND_SCREEN_TRANSITION
    splat_psg,          // SOUND_SPLAT
    pickup_psg,         // SOUND_PICKUP
    run_psg,            // SOUND_RUN
    climb_up_psg,       // SOUND_CLIMB_UP
    climb_down_psg,     // SOUND_CLIMB_DOWN
};

static dl_u8 oneShotSound = NO_SOUND;
static dl_u8 loopSound = NO_SOUND;

// the effect playing now
static const dl_u8* streamStart;
static const dl_u8* streamPosition;
static const dl_u8* streamLoopPoint;
static const dl_u8* substringReturn;
static dl_u8 substringBytesLeft;
static dl_u8 framesToSkip;

static void silence(void)
{
    SOUND_CHIP_WRITE(SILENCE_CHANNEL_0);
    SOUND_CHIP_WRITE(SILENCE_CHANNEL_1);
    SOUND_CHIP_WRITE(SILENCE_CHANNEL_2);
    SOUND_CHIP_WRITE(SILENCE_CHANNEL_3);
}

static void startStream(const dl_u8* effect)
{
    streamStart = effect;
    streamPosition = effect;
    streamLoopPoint = effect;
    substringBytesLeft = 0;
    framesToSkip = 0;
}

// plays one frame of the stream. returns false when the stream has ended.
static dl_u8 playStreamFrame(dl_u8 looping)
{
    const dl_u8* position;
    dl_u8 value;
    dl_u16 substringOffset;

    if (framesToSkip)
    {
        framesToSkip--;
        return TRUE;
    }

    position = streamPosition;
    for (;;)
    {
        value = *position;
        position++;
        if (substringBytesLeft)
        {
            substringBytesLeft--;
            if (!substringBytesLeft)
            {
                position = substringReturn;
            }
        }

        if (value >= FIRST_CHIP_BYTE)
        {
            SOUND_CHIP_WRITE(value);
        }
        else if (value >= COMMAND_FRAME_END)
        {
            framesToSkip = value & FRAMES_TO_SKIP_MASK;
            streamPosition = position;
            return TRUE;
        }
        else if (value >= COMMAND_SUBSTRING)
        {
            substringBytesLeft = value - COMMAND_SUBSTRING + COMMAND_SUBSTRING_EXTRA;
            substringOffset = position[0] | ((dl_u16)position[1] << 8);
            substringReturn = position + 2;
            position = streamStart + substringOffset;
        }
        else if (value == COMMAND_LOOP_POINT)
        {
            streamLoopPoint = position;
        }
        else if (looping)
        {
            position = streamLoopPoint;
        }
        else
        {
            return FALSE;
        }
    }
}

void Sound_PlayFrame(void)
{
    if (oneShotSound != NO_SOUND)
    {
        if (!playStreamFrame(FALSE))
        {
            oneShotSound = NO_SOUND;
            silence();
            if (loopSound != NO_SOUND)
            {
                // the loop starts again, to set up the sound chip as it needs
                startStream(soundEffects[loopSound]);
            }
        }
    }
    else if (loopSound != NO_SOUND)
    {
        playStreamFrame(TRUE);
    }
}

void Sound_Play(dl_u8 soundIndex, dl_u8 loop)
{
    if (loop)
    {
        if (loopSound == soundIndex)
        {
            return; // already playing, the game asks every frame
        }

        SOUND_INTERRUPTS_OFF();
        oneShotSound = NO_SOUND;
        loopSound = soundIndex;
        startStream(soundEffects[soundIndex]);
        silence();
        SOUND_INTERRUPTS_ON();
    }
    else
    {
        SOUND_INTERRUPTS_OFF();
        silence();
        oneShotSound = soundIndex;
        startStream(soundEffects[soundIndex]);
        SOUND_INTERRUPTS_ON();
    }
}

void Sound_Stop(dl_u8 soundIndex)
{
    if (loopSound == soundIndex)
    {
        SOUND_INTERRUPTS_OFF();
        loopSound = NO_SOUND;
        if (oneShotSound == NO_SOUND)
        {
            silence();
        }
        SOUND_INTERRUPTS_ON();
    }
    // a one-shot effect always plays to the end. the game asks to stop the jump in several
    // places, and it would be cut off.
}

void Sound_StopAll(void)
{
    SOUND_INTERRUPTS_OFF();
    oneShotSound = NO_SOUND;
    loopSound = NO_SOUND;
    silence();
    SOUND_INTERRUPTS_ON();
}
