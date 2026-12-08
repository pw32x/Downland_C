// Plays the sound effects made by the SG-1000 port's tools/coco2psg.py (sound_data.c).
//
// The TI-99/4A's sound chip (SN94624) is the SG-1000's SN76489 with the same 3.58MHz
// clock, so the same writes give the same sound. As on the SG-1000 the chip is only
// changed once a frame: the main loop calls Sound_PlayFrame right after the vertical
// blank. An effect is a stream of frames:
//
//     n  b1 ... bn             n bytes written to the sound chip (n = >FF ends the effect)
//     then any number of       >02 volume low high count
//                              a square wave of 'count' periods on tone channel 0 (which
//                              the stream has set to a period of 1): 'volume', a wait of
//                              (high * 256 + low) SG-1000 wait loops, off, the same wait.
//     and >00 to end the frame
//
// Only the splat uses square waves; the CPU waits while it plays them.

#include "ti99_hardware.h"
#include "sound_data.h"

#define STREAM_END_OF_EFFECT        0xFF
#define STREAM_END_OF_FRAME         0x00
#define STREAM_SQUARE_WAVE          0x02

#define SOUND_CHIP_CHANNEL_0_VOLUME 0x90
#define SOUND_CHIP_CHANNEL_0_OFF    0x9F
#define SOUND_CHIP_CHANNEL_1_OFF    0xBF
#define SOUND_CHIP_CHANNEL_2_OFF    0xDF
#define SOUND_CHIP_NOISE_OFF        0xFF

#define NO_SOUND -1

static const dl_u8* oneShotPosition;    // the next frame of the effect that plays once
static dl_s8 oneShotSound = NO_SOUND;
static const dl_u8* loopPosition;       // the next frame of the looping effect
static dl_s8 loopSound = NO_SOUND;

void Sound_Silence(void)
{
    SOUND_CHIP_PORT = SOUND_CHIP_CHANNEL_0_OFF;
    SOUND_CHIP_PORT = SOUND_CHIP_CHANNEL_1_OFF;
    SOUND_CHIP_PORT = SOUND_CHIP_CHANNEL_2_OFF;
    SOUND_CHIP_PORT = SOUND_CHIP_NOISE_OFF;
}

// An SG-1000 wait loop is 26 Z80 cycles at 3.58MHz (7.26us); Cpu_Wait's loop is about
// 9.3us, so it needs 0.78 times as many.
static dl_u16 convertSgWaitToCpuWait(dl_u16 sgWaitLoops)
{
    return sgWaitLoops - (sgWaitLoops >> 2) + (sgWaitLoops >> 5);
}

static void playSquareWave(dl_u8 volume, dl_u16 waitLoops, dl_u8 periodCount)
{
    while (periodCount--)
    {
        SOUND_CHIP_PORT = SOUND_CHIP_CHANNEL_0_VOLUME | volume;
        Cpu_Wait(waitLoops);
        SOUND_CHIP_PORT = SOUND_CHIP_CHANNEL_0_OFF;
        Cpu_Wait(waitLoops);
    }
}

// Plays one frame of a stream. Returns the next frame, or NULL when the effect has ended.
static const dl_u8* playStreamFrame(const dl_u8* stream)
{
    dl_u8 writeCount = *stream;
    stream++;

    if (writeCount == STREAM_END_OF_EFFECT)
    {
        return NULL;
    }

    while (writeCount--)
    {
        SOUND_CHIP_PORT = *stream;
        stream++;
    }

    while (*stream == STREAM_SQUARE_WAVE)
    {
        dl_u8 volume = stream[1];
        dl_u16 sgWaitLoops = stream[2] | ((dl_u16)stream[3] << 8);
        dl_u8 periodCount = stream[4];

        playSquareWave(volume, convertSgWaitToCpuWait(sgWaitLoops), periodCount);
        stream += 5;
    }

    // the end of frame marker
    return stream + 1;
}

// One effect plays at a time; one that plays once (jump, land...) plays over a looping
// one (running, climbing) and the loop carries on afterwards.
void Sound_PlayFrame(void)
{
    if (oneShotPosition)
    {
        oneShotPosition = playStreamFrame(oneShotPosition);

        if (!oneShotPosition)
        {
            oneShotSound = NO_SOUND;
        }
    }
    else if (loopSound != NO_SOUND)
    {
        loopPosition = playStreamFrame(loopPosition);

        if (!loopPosition)
        {
            // start again
            loopPosition = sound_streams[(dl_u8)loopSound];
        }
    }
}

void Sound_Play(dl_u8 soundIndex, dl_u8 loop)
{
    if (loop)
    {
        if (loopSound == (dl_s8)soundIndex)
        {
            // already playing: the game asks every frame
            return;
        }

        loopSound = soundIndex;
        loopPosition = sound_streams[soundIndex];
    }
    else
    {
        Sound_Silence();
        oneShotSound = soundIndex;
        oneShotPosition = sound_streams[soundIndex];
    }
}

void Sound_Stop(dl_u8 soundIndex)
{
    if (loopSound == (dl_s8)soundIndex)
    {
        loopSound = NO_SOUND;
        loopPosition = NULL;
        Sound_Silence();
    }
    else if (oneShotSound == (dl_s8)soundIndex)
    {
        oneShotSound = NO_SOUND;
        oneShotPosition = NULL;
        Sound_Silence();
    }
}
