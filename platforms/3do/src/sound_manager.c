#include "sound_manager.h"

// game headers
#include "dl_sound.h"

// 3do headers
#include "audio.h"
#include "music.h"

// the audio rules below come from the 3do sdk docs in the devkit, under
// docs\3dosdk\ppgfldr\mgsfldr: the Music and Audio Programmer's Guide and Reference

#define SAMPLE_RATE_UNITY 0x8000

// a voice that is stopped in the middle of a sample leaves that sample's value on the dac for
// good, so every sound is faded to zero first. the last frame of the fade is silent, which gives
// the dsp a frame to put out before the voice is stopped.
// see "Playing Instruments" in the Guide: turn the amplitude down completely before stopping, or
// stopping a voice at full amplitude clicks. StopInstrument in the Reference says the same
#define FADE_OUT_FRAMES 4

dl_u8 m_isLooping[SOUND_NUM_SOUNDS];
dl_u8 m_isPlaying[SOUND_NUM_SOUNDS];
dl_u8 m_fadeOutFramesLeft[SOUND_NUM_SOUNDS];
dl_u8 m_pauseWhenQuiet;

Item soundEffects[SOUND_NUM_SOUNDS];
char* soundInstrumentNames[SOUND_NUM_SOUNDS];
Item soundInstruments[SOUND_NUM_SOUNDS];
Item outputInstruments[SOUND_NUM_SOUNDS];
Item soundAttachments[SOUND_NUM_SOUNDS];
Item amplitudeKnobs[SOUND_NUM_SOUNDS];

void SoundManager_LoadSound(dl_u8 soundIndex, char* path, dl_u8 loops);

void SoundManager_Init()
{
    dl_u8 loop;

    for (loop = 0; loop < SOUND_NUM_SOUNDS; loop++)
    {
        m_isLooping[loop] = false;
        m_isPlaying[loop] = false;
        m_fadeOutFramesLeft[loop] = 0;
    }

    m_pauseWhenQuiet = false;

    SoundManager_LoadSound(SOUND_JUMP, "jump.aiff", false);
    SoundManager_LoadSound(SOUND_LAND, "land.aiff", false);
    SoundManager_LoadSound(SOUND_SCREEN_TRANSITION, "transition.aiff", false);
    SoundManager_LoadSound(SOUND_SPLAT, "splat.aiff", false);
    SoundManager_LoadSound(SOUND_PICKUP, "pickup.aiff", false);
    SoundManager_LoadSound(SOUND_RUN, "run.aiff", true);
    SoundManager_LoadSound(SOUND_CLIMB_UP, "climb_up.aiff", true);
    SoundManager_LoadSound(SOUND_CLIMB_DOWN, "climb_down.aiff", true);
}

void SoundManager_Play(dl_u8 soundIndex, dl_u8 loop)
{
    if (m_isLooping[soundIndex] && m_isPlaying[soundIndex])
        return;

    // starting cancels a fade that was still running
    m_fadeOutFramesLeft[soundIndex] = 0;
    TweakKnob(amplitudeKnobs[soundIndex], MAXDSPAMPLITUDE);

    StartInstrumentVA(soundInstruments[soundIndex], AF_TAG_RATE, SAMPLE_RATE_UNITY, TAG_END);

    m_isPlaying[soundIndex] = true;
    m_isLooping[soundIndex] = loop;
}

void SoundManager_Stop(dl_u8 soundIndex)
{
    if (!m_isPlaying[soundIndex])
        return;

    // SoundManager_Update fades it out and stops it
    m_fadeOutFramesLeft[soundIndex] = FADE_OUT_FRAMES;

    m_isPlaying[soundIndex] = false;
    m_isLooping[soundIndex] = false;
}

void SoundManager_StopAll()
{
    dl_u8 loop;
    for (loop = 0; loop < SOUND_NUM_SOUNDS; loop++)
    {
        SoundManager_Stop(loop);
    }
}

void SoundManager_PauseAll()
{
    dl_u8 loop;
    for (loop = 0; loop < SOUND_NUM_SOUNDS; loop++)
    {
        TweakKnob(amplitudeKnobs[loop], 0);
    }

    // pausing holds a voice's last value on the dac too, so the voices are paused next frame,
    // once they're quiet
    m_pauseWhenQuiet = true;
}

void SoundManager_ResumeAll()
{
    dl_u8 loop;
    for (loop = 0; loop < SOUND_NUM_SOUNDS; loop++)
    {
        ResumeInstrument(soundInstruments[loop]);

        if (m_isPlaying[loop])
        {
            TweakKnob(amplitudeKnobs[loop], MAXDSPAMPLITUDE);
        }
    }

    m_pauseWhenQuiet = false;
}

void SoundManager_Update()
{
    dl_u8 loop;

    if (m_pauseWhenQuiet)
    {
        m_pauseWhenQuiet = false;

        for (loop = 0; loop < SOUND_NUM_SOUNDS; loop++)
        {
            PauseInstrument(soundInstruments[loop]);
        }
    }

    for (loop = 0; loop < SOUND_NUM_SOUNDS; loop++)
    {
        if (m_fadeOutFramesLeft[loop] == 0)
            continue;

        m_fadeOutFramesLeft[loop]--;

        if (m_fadeOutFramesLeft[loop] == 0)
        {
            // the voice has been silent for a frame, so stopping it leaves the dac at zero
            StopInstrument(soundInstruments[loop], NULL);
        }
        else
        {
            TweakKnob(amplitudeKnobs[loop],
                      (MAXDSPAMPLITUDE * (m_fadeOutFramesLeft[loop] - 1)) / (FADE_OUT_FRAMES - 1));
        }
    }
}

// the looping sounds loop in the dsp instead of being stopped and started again every few
// frames, which is what used to click. the loop covers the whole sample.
// see "Loading and Attaching Samples" in the Guide: a start plays into the sustain loop, which
// repeats. AttachSample in the Reference: the file's values are overwritten with SetAudioItemInfo
static void setLoopPoints(dl_u8 soundIndex)
{
    TagArg tags[2];
    int32 frameCount;

    tags[0].ta_Tag = AF_TAG_FRAMES;
    tags[1].ta_Tag = TAG_END;

    if (GetAudioItemInfo(soundEffects[soundIndex], tags) < 0)
        return;

    frameCount = (int32)tags[0].ta_Arg;

    SetAudioItemInfoVA(soundEffects[soundIndex],
                       AF_TAG_SUSTAINBEGIN, 0,
                       AF_TAG_SUSTAINEND, frameCount,
                       TAG_END);
}

void SoundManager_LoadSound(dl_u8 soundIndex, char* path, dl_u8 loops)
{
    soundEffects[soundIndex] = LoadSample(path);

    soundInstrumentNames[soundIndex] = SelectSamplePlayer(soundEffects[soundIndex], FALSE);
    soundInstruments[soundIndex] = LoadInstrument(soundInstrumentNames[soundIndex], 0, 100);
    amplitudeKnobs[soundIndex] = GrabKnob(soundInstruments[soundIndex], "Amplitude");

    outputInstruments[soundIndex] = LoadInstrument("directout.dsp", 0, 100);
    StartInstrument(outputInstruments[soundIndex], NULL);

    ConnectInstruments(soundInstruments[soundIndex], "Output", outputInstruments[soundIndex], "InputLeft");
    ConnectInstruments(soundInstruments[soundIndex], "Output", outputInstruments[soundIndex], "InputRight");

    // the loop points go on the sample before it's attached
    if (loops)
    {
        setLoopPoints(soundIndex);
    }

    soundAttachments[soundIndex] = AttachSample(soundInstruments[soundIndex], soundEffects[soundIndex], 0);
}
