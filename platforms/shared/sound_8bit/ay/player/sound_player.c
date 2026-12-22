// plays the sound effects (sound_data.c, made by ../coco2ay.py -z80) for the Z80 AY-3-8910 ports:
// the MSX, the NABU and NABU TCP. The port's sound_chip.h says how to write to its sound chip, and
// its playSquareWave plays the splat's square waves with the CPU.
//
// Sound_PlayFrame is called once a frame. One effect plays at a time; a one-shot effect (jump,
// land...) plays over a looping one (running, climbing) and the loop starts again afterwards.
// Starting a loop cuts off the one-shot.

#include "base_types.h"
#include "dl_sound.h"
#include "sound_data.h"
#include "sound_chip.h"
#include "sound_player.h"

#define FIRST_VOLUME_REGISTER   8
#define CHANNEL_COUNT           3
#define MIXER_NOTHING_ON        0x3F    // no tone, no noise

#define NO_SOUND                0xFF

// the square wave for playSquareWave
dl_u8 soundSquareWaveLevel;
dl_u16 soundSquareWaveWait;
dl_u8 soundSquareWavePeriods;

static dl_u8 oneShotSound = NO_SOUND;
static dl_u8 loopSound = NO_SOUND;

// the effect playing now
static const dl_u8* streamPosition;

static void writeRegister(dl_u8 soundRegister, dl_u8 value)
{
    if (soundRegister == SOUND_MIXER_REGISTER)
    {
        value = (value & SOUND_MIXER_SOUND_BITS) | SOUND_MIXER_PORT_BITS;
    }
    SOUND_CHIP_WRITE(soundRegister, value);
}

static void silence(void)
{
    dl_u8 loop;

    writeRegister(SOUND_MIXER_REGISTER, MIXER_NOTHING_ON);
    for (loop = 0; loop < CHANNEL_COUNT; loop++)
    {
        SOUND_CHIP_WRITE(FIRST_VOLUME_REGISTER + loop, 0);
    }
    SOUND_CHIP_DONE();
}

// plays one update of the stream. returns false when the stream has ended.
static dl_u8 playStreamFrame(void)
{
    const dl_u8* position = streamPosition;
    dl_u8 operationCount = *position;
    dl_u8 soundRegister;

    if (operationCount == SOUND_END_OF_EFFECT)
    {
        return FALSE;
    }

    position++;
    while (operationCount)
    {
        soundRegister = *position;
        position++;
        if (soundRegister == SOUND_SQUARE_WAVE)
        {
            soundSquareWaveLevel = position[0];
            soundSquareWaveWait = position[1] | ((dl_u16)position[2] << 8);
            soundSquareWavePeriods = position[3];
            position += 4;
            playSquareWave();
        }
        else
        {
            writeRegister(soundRegister, *position);
            position++;
        }
        operationCount--;
    }
    SOUND_CHIP_DONE();

    streamPosition = position;
    return TRUE;
}

void Sound_PlayFrame(void)
{
    if (oneShotSound != NO_SOUND)
    {
        if (!playStreamFrame())
        {
            oneShotSound = NO_SOUND;
            silence();
            if (loopSound != NO_SOUND)
            {
                // the loop starts again, to set up the sound chip as it needs
                streamPosition = soundEffects[loopSound];
            }
        }
    }
    else if (loopSound != NO_SOUND)
    {
        if (!playStreamFrame())
        {
            streamPosition = soundEffects[loopSound];
            playStreamFrame();
        }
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
        streamPosition = soundEffects[soundIndex];
        silence();
        SOUND_INTERRUPTS_ON();
    }
    else
    {
        SOUND_INTERRUPTS_OFF();
        silence();
        oneShotSound = soundIndex;
        streamPosition = soundEffects[soundIndex];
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
