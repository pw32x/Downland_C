// the original's sounds as TIA writes, made from DLSoundGenerator's .wav files
// by tools/make_tia_sounds.py. one update a frame
//
// one effect at a time. a looping effect (running, climbing) waits while a one-shot
// plays, then carries on where it was
//
// channel 0 in volume only mode is a 4 bit DAC, for the pulses. channel 1 is a pure tone.
// TIA has no timer to end a pulse, so it starts at the display list interrupt above the
// visible zones and ends at a visible zone's

#include "sound.h"

#include "atari7800_hardware.h"
#include "display_list_layout.h"
#include "dl_sound.h"
#include "sound_effects.h"

#define NO_SOUND                        0xff

#define VOLUME_0_OFFSET                 4
#define VOLUME_1_OFFSET                 5

// in startup.s, which starts and ends the pulse
extern volatile dl_u8 soundPulseStage;
extern volatile dl_u8 soundPulseRegister;
extern volatile dl_u8 soundPulseVolume;
extern volatile dl_u8 soundPulseEndEntry;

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

static void startPulse(dl_u8 tiaRegister, dl_u8 volume, dl_u8 lengthInZones)
{
	dl_u8 endEntry = (TOP_BLANK_ZONE_COUNT + lengthInZones - 1) * DLL_ENTRY_SIZE;

	soundPulseRegister = tiaRegister;
	soundPulseVolume = volume;
	soundPulseEndEntry = endEntry;
	soundPulseStage = SOUND_PULSE_STAGE_WAITING;

	// the interrupts turn themselves off again
	displayListList[PULSE_START_DLL_ENTRY] = PULSE_START_FLAGS_AND_HEIGHT | DLL_DISPLAY_LIST_INTERRUPT;
	displayListList[endEntry] = VISIBLE_ZONE_FLAGS_AND_HEIGHT | DLL_DISPLAY_LIST_INTERRUPT;
}

static void silence(void)
{
	// for a pulse that hasn't started yet
	soundPulseVolume = 0;

	TIA_AUDIO_REGISTER(VOLUME_0_OFFSET) = 0;
	TIA_AUDIO_REGISTER(VOLUME_1_OFFSET) = 0;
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
			dl_u8 tiaRegister = *position++;
			dl_u8 value = *position++;

			if (tiaRegister & SOUND_PULSE_FLAG)
			{
				dl_u8 lengthInZones = *position++;

				startPulse(tiaRegister & ~SOUND_PULSE_FLAG, value, lengthInZones);
			}
			else
			{
				TIA_AUDIO_REGISTER(tiaRegister) = value;
			}
		}
	}

	effect->next = position;

	return effect->idleUpdates || *position != SOUND_END_OF_EFFECT;
}

void Sound_Init(void)
{
	TIA_AUDIO_CONTROL_0 = TIA_AUDIO_VOLUME_ONLY;
	TIA_AUDIO_CONTROL_1 = TIA_AUDIO_PURE_TONE;
	silence();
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
