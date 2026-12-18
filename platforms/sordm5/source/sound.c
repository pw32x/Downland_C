// Sound
//
// The M5 has an SN76489 sound chip, the same as the SG-1000's, and the sound effects are the
// SG-1000 port's (sound_data.c), in the format of PSGlib (devkitSMS, github.com/sverx/devkitSMS).
// This is a small player for that format, written for the M5's sound port.
//
// The frame interrupt calls m5_playSoundFrame() at the start of every frame, which plays that
// frame's part of the current effect, so the sound keeps its speed when the game drops a frame.
// One effect plays at a time; a one-shot effect (jump, land...) plays over a looping one (running,
// climbing) and the loop starts again afterwards. The game's calls below change what the interrupt
// plays, and write to the sound chip, so they turn interrupts off while they do.
//
// The format: each byte of $40 or more goes to the sound chip. $38 ends the frame, and $39 to $3F
// end it and skip 1 to 7 more frames. $08 to $37 plays (value - $08 + 4) bytes from the offset in
// the next two bytes (from the effect's start), then carries on after them. $01 marks where a
// looping effect starts again, and $00 ends the effect.

#include "base_types.h"
#include "dl_sound.h"
#include "m5_hardware.h"
#include "sound_data.h"

__sfr __at 0x20 SoundPort;

#define COMMAND_END             0x00
#define COMMAND_LOOP_POINT      0x01
#define COMMAND_SUBSTRING       0x08
#define COMMAND_SUBSTRING_EXTRA 4
#define COMMAND_FRAME_END       0x38
#define FRAMES_TO_SKIP_MASK     0x07
#define FIRST_CHIP_BYTE         0x40

// the volume bytes that silence channels 2 and 3, the only ones the effects use
#define SILENCE_CHANNEL_2       0xDF
#define SILENCE_CHANNEL_3       0xFF

#define NO_SOUND                0xFF

typedef struct
{
    const dl_u8* start;
    const dl_u8* position;
    const dl_u8* loopPoint;
    const dl_u8* substringReturn;
    dl_u8 substringBytesLeft;
    dl_u8 framesToSkip;
} SoundStream;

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

static SoundStream oneShotStream;
static dl_u8 oneShotSound = NO_SOUND;
static SoundStream loopStream;
static dl_u8 loopSound = NO_SOUND;

static void silence(void)
{
    SoundPort = SILENCE_CHANNEL_2;
    SoundPort = SILENCE_CHANNEL_3;
}

static void startStream(SoundStream* stream, const dl_u8* effect)
{
    stream->start = effect;
    stream->position = effect;
    stream->loopPoint = effect;
    stream->substringBytesLeft = 0;
    stream->framesToSkip = 0;
}

// Plays one frame of a stream. Returns false when the stream has ended.
static dl_u8 playStreamFrame(SoundStream* stream, dl_u8 looping)
{
    const dl_u8* position;
    dl_u8 value;
    dl_u16 substringOffset;

    if (stream->framesToSkip)
    {
        stream->framesToSkip--;
        return TRUE;
    }

    position = stream->position;
    for (;;)
    {
        value = *position;
        position++;
        if (stream->substringBytesLeft)
        {
            stream->substringBytesLeft--;
            if (!stream->substringBytesLeft)
            {
                position = stream->substringReturn;
            }
        }

        if (value >= FIRST_CHIP_BYTE)
        {
            SoundPort = value;
        }
        else if (value >= COMMAND_FRAME_END)
        {
            stream->framesToSkip = value & FRAMES_TO_SKIP_MASK;
            stream->position = position;
            return TRUE;
        }
        else if (value >= COMMAND_SUBSTRING)
        {
            stream->substringBytesLeft = value - COMMAND_SUBSTRING + COMMAND_SUBSTRING_EXTRA;
            substringOffset = position[0] | ((dl_u16)position[1] << 8);
            stream->substringReturn = position + 2;
            position = stream->start + substringOffset;
        }
        else if (value == COMMAND_LOOP_POINT)
        {
            stream->loopPoint = position;
        }
        else if (looping)
        {
            position = stream->loopPoint;
        }
        else
        {
            return FALSE;
        }
    }
}

void m5_playSoundFrame(void)
{
    if (oneShotSound != NO_SOUND)
    {
        if (!playStreamFrame(&oneShotStream, FALSE))
        {
            oneShotSound = NO_SOUND;
            silence();
            if (loopSound != NO_SOUND)
            {
                // the loop starts again, to set up the sound chip as it needs
                startStream(&loopStream, soundEffects[loopSound]);
            }
        }
    }
    else if (loopSound != NO_SOUND)
    {
        playStreamFrame(&loopStream, TRUE);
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

        __asm__("di");
        loopSound = soundIndex;
        startStream(&loopStream, soundEffects[soundIndex]);
        if (oneShotSound == NO_SOUND)
        {
            silence();
        }
        __asm__("ei");
    }
    else
    {
        __asm__("di");
        silence();
        oneShotSound = soundIndex;
        startStream(&oneShotStream, soundEffects[soundIndex]);
        __asm__("ei");
    }
}

void Sound_Stop(dl_u8 soundIndex)
{
    if (loopSound == soundIndex)
    {
        __asm__("di");
        loopSound = NO_SOUND;
        if (oneShotSound == NO_SOUND)
        {
            silence();
        }
        __asm__("ei");
    }
    // A sound that plays once is not stopped: it always plays to the end, as on the NABU and the
    // MSX (the game asks to stop the jump in several places, and it would be cut off)
}

void Sound_StopAll(void)
{
    __asm__("di");
    oneShotSound = NO_SOUND;
    loopSound = NO_SOUND;
    silence();
    __asm__("ei");
}
