#!/usr/bin/env python3
"""Rebuilds the Downland sound effects for the Vectrex's AY-3-8912 sound chip from recordings of
the original.

usage: coco2ay.py sounds_folder output_folder     (writes sound_data.c and sound_data.h)

The original game on the Tandy Color Computer has no sampled sound. Its program writes values
straight to the computer's 6 bit DAC, and the sounds are the result: software square waves (the
pickup, the splat, the screen wipe) and single pulses a few milliseconds long (footsteps, landing,
climbing, and one a frame for the jump). The .wav files in the sounds folder are recordings of that
DAC, so they're made of flat levels and sharp edges.

The AY has no DAC, but with a channel's tone and noise both switched off in the mixer, the
channel's output stays on and its volume register (4 bits) works as one. The chip is changed 60
times a second, twice in each of the game's 50000 cycle frames (source/sound.c), and each effect
is worked out from its recording update by update:

- the jump, the footsteps and the climbing are pulses: channel A's volume as the DAC, set to the
  pulse's level, then set back to 0 after the pulse's length, timed by the frame timer.
- the landing's pulse becomes a tone on channel A for the update it falls in, with the pitch of a
  tone whose half period is as wide as the pulse, and the volume that gives the same energy.
- the splat is bursts of a 2.1kHz square wave: the tone on channel A, its volume following the
  chip's envelope, which each burst's update starts again.
- a long tone (the pickup, the screen wipe) plays on channel B at its own pitch. The screen wipe's
  fast stutter becomes one update on, one update off, for the wipe's 24 steps.

The mixer always leaves the chip's I/O port as an input, as the joystick buttons are read through
it.
"""

import math
import os
import sys
import wave

WAV_RATE = 44100.0
CPU_HZ = 1500000.0
AY_CLOCK = CPU_HZ                            # the Vectrex's AY-3-8912 runs at the 6809's 1.5MHz
SOUND_UPDATE_CYCLES = 25000.0                # two sound updates in each 50000 cycle frame
FRAME_MS = SOUND_UPDATE_CYCLES / CPU_HZ * 1000.0   # one sound update: 16.67ms ("frame" below)

# The recordings' raw 8 bit units per step of the CoCo's 6 bit DAC. The splat's pulses are
# 63 steps (the DAC's full swing: 0xFF then 0x02 written to it) and 87 raw units high.
RAW_PER_STEP = 87.0 / 63.0

# The AY's volume setting n (1 to 15, 0 is off) is about 3dB down from setting n+1. A CoCo pulse of the
# DAC's full 63 steps would be LOUDNESS times the loudest setting; the footsteps are 16 steps.
LOUDNESS = 4.0
PULSE_LOUDNESS = 3.0       # the jump's, footsteps' and climbing's pulses: so that the jump's fade isn't lost at the loudest setting
HW_LOUDNESS = 6.0          # the pulses played as tones
TONE_LOUDNESS = 8.0        # the long tones have no sharp edges to be heard by, so they get more
CPU_TO_AY_STEPS = 63.0
DB_PER_STEP = 3.0

MIN_PULSE_RAW = 5          # raw units above silence that count as a pulse
MIN_BURST_PULSES = 4       # equal pulses in a row that make a tone burst
MIN_SINGLE_PULSE = 22      # samples (0.5ms): shorter pulses on their own are recording noise
MIN_ANY_PULSE = 3          # samples: anything shorter is recording noise

TONE_MIN_MS = 12.0         # bursts at least this long play on channel B
WIPE_FRAMES = 48           # the screen wipe (source/main.c): the original's 24 steps, one every other update

# Short sounds made with the sound chip's envelope: writing the envelope's shape register starts it
# again, so each update can start one sound of a set length, fading from loudest to silence (the
# envelope period sets how long), without the CPU timing it.
#
# The splat's bursts of a 2.1kHz square wave (3.6ms, one a frame) are what makes it rasp, and a
# tone for a whole frame is just a beep. Timing them with the CPU, as the original does, would
# make the splat's frames longer. Here each burst is the square wave's tone on channel A, with its volume following the envelope,
# started again by the update the burst falls in.
#
ENVELOPE_BURSTS = {"splat"}
ENVELOPE_LENGTH_FACTOR = 2.0   # an envelope fades for twice the burst's or pulse's width: it is
                               # loudest only at its start, a burst or pulse all through
VOLUME_FROM_ENVELOPE = 0x10    # a channel's volume register: follow the envelope
ENVELOPE_FADE_OUT = 0x00       # the envelope shape: loudest to silence, then silent
END_OF_EFFECT = 0xFF       # after an effect's last update (an update has at most 16 writes)

# The jump, as the original makes it: each game tick of the jump's way up writes the DAC once
# (a level from the jump's counter, which counts down), and the level stays until the DAC is next
# written, about 4.6ms later: a step a tick, fading. Here channel A's volume register is the DAC:
# an update sets it to the pulse's level, and the player sets it back to 0 one pulse later
# (PULSE_FLAG, below), without the CPU waiting.
PULSE_FLAG = 0x80          # on a register number: write the value, then 0 to that register after the
                           # pulse's length (the byte after the value, in steps of the frame timer)
TIMER_STEP_CYCLES = 256.0  # a step of the frame timer's high byte

# The footsteps and the climbing are pulses too, made by the original as the jump's are (a DAC
# level held for a few milliseconds), so they are played as pulses the same way, each with its own
# length. Only one pulse can start in an update: where there are more (the run's footsteps are
# strong pulses about 14ms apart with a weaker one about 4ms after each), the strongest is kept.
PULSE_EFFECTS = {"jump", "run", "climb_up", "climb_down"}

# the order of the SOUND_ defines in game/dl_sound.h
SOUNDS = ["jump", "land", "transition", "splat", "pickup", "run", "climb_up", "climb_down"]
LOOPED = {"run", "climb_up", "climb_down"}


# Finding the pulses in a recording (the same as tools/coco2ym.py in the Atari ST port)
#

def read_wav(path):
    w = wave.open(path)
    if w.getsampwidth() != 1 or w.getnchannels() != 1:
        raise SystemExit("%s: expected 8 bit mono" % path)
    return list(w.readframes(w.getnframes())), w.getframerate()


def silence_level(samples):
    """The lowest level the sound sits at for a while (the DAC's resting value)."""
    counts = {}
    for v in samples:
        counts[v] = counts.get(v, 0) + 1
    long_levels = [v for v, c in counts.items() if c >= max(40, len(samples) // 40)]
    return min(long_levels) if long_levels else min(samples)


def find_pulses(samples, base):
    """Spans where the sound is above the silence level: (start, length, median level above silence)."""
    pulses = []
    i, n = 0, len(samples)
    while i < n:
        if samples[i] - base >= MIN_PULSE_RAW:
            j = i
            while j < n and samples[j] - base >= MIN_PULSE_RAW:
                j += 1
            inside = sorted(samples[i:j])
            if j - i >= MIN_ANY_PULSE:
                pulses.append((i, j - i, inside[len(inside) // 2] - base))
            i = j
        else:
            i += 1
    return pulses


def staircase_bursts(samples, start, length):
    """A long span that is really a repeating staircase (the screen wipe): one burst for each run of
    periods, since the wipe's loop stops for about 10ms between rows."""
    drops = [i for i in range(start + 1, start + length) if samples[i - 1] - samples[i] >= 4]
    if len(drops) < 20:
        return []
    gaps = sorted(drops[i + 1] - drops[i] for i in range(len(drops) - 1))
    period = gaps[len(gaps) // 2]
    if sum(1 for g in gaps if abs(g - period) <= max(2, period * 0.15)) < 0.5 * len(gaps):
        return []

    runs = [[drops[0]]]
    for i in range(1, len(drops)):
        if drops[i] - drops[i - 1] > period * 3:
            runs.append([])
        runs[-1].append(drops[i])

    bursts = []
    for run in runs:
        if len(run) < 8:
            continue
        span = sorted(samples[run[0]:run[-1]])
        level = span[int(len(span) * 0.95)] - span[int(len(span) * 0.05)]
        bursts.append(("burst", run[0], run[-1], float(period), level))
    return bursts


def find_bursts(pulses, samples):
    """Splits the pulses into tone bursts (trains of equal pulses) and single pulses.

    Returns ("burst", start, end, period_samples, level) and ("pulse", start, end, level) items."""
    items = []
    i = 0
    while i < len(pulses):
        if pulses[i][1] > 600:
            stairs = staircase_bursts(samples, pulses[i][0], pulses[i][1])
            if stairs:
                items.extend(stairs)
                i += 1
                continue
        j = i + 1
        period = None
        while j < len(pulses):
            gap = pulses[j][0] - pulses[j - 1][0]
            if not (8 <= gap <= 60):
                break
            if period is not None and abs(gap - period) > max(2, period * 0.2):
                break
            period = gap if period is None else (period * (j - i - 1) + gap) / (j - i)
            j += 1
        if j - i >= MIN_BURST_PULSES and period is not None:
            level = sorted(p[2] for p in pulses[i:j])[(j - i) // 2]
            items.append(("burst", pulses[i][0], pulses[j - 1][0] + pulses[j - 1][1], period, level))
            i = j
        else:
            start, length, level = pulses[i]
            if length >= MIN_SINGLE_PULSE:
                items.append(("pulse", start, start + length, level))
            i += 1

    merged = []
    for item in items:
        if (merged and item[0] == "burst" and merged[-1][0] == "burst"
                and item[1] - merged[-1][2] <= 40
                and abs(item[3] - merged[-1][3]) <= merged[-1][3] * 0.05):
            last = merged[-1]
            merged[-1] = ("burst", last[1], item[2], (last[3] + item[3]) / 2.0, max(last[4], item[4]))
        else:
            merged.append(item)
    return merged


#
# # Turning them into AY operations
#

# The mixer (register 7) also holds the direction of the chip's I/O ports: bit 6 clear keeps port A
# an input (the Vectrex reads the joystick buttons through it); the AY-3-8912 has no port B, so
# bit 7 is left clear too. Bits 0 to 2 switch the tone of channels A, B and C off, bits 3 to 5 the
# noise.
MIXER_TONE_A = 0x3E        # tone on channel A only
MIXER_TONE_B = 0x3D        # tone on channel B only
MIXER_DC = 0x3F            # no tone, no noise: a channel's output stays on, and its volume is a DAC


def ay_level(raw_above_silence, loudness=None):
    """The AY volume setting (1 quietest, 15 loudest) for a pulse this high."""
    fraction = min(1.0, max(1e-3, raw_above_silence / RAW_PER_STEP / CPU_TO_AY_STEPS * (loudness or LOUDNESS)))
    return max(1, min(15, 15 - int(round(-20.0 * math.log10(fraction) / DB_PER_STEP))))


def period(frequency):
    return max(1, min(4095, int(round(AY_CLOCK / (16.0 * frequency)))))


# Operations are (register, value) pairs
def voice_on_ops(level, frequency):
    # channel A as a tone
    n = period(frequency)
    return [(0, n & 0xFF), (1, n >> 8), (7, MIXER_TONE_A), (8, level)]


VOICE_OFF_OPS = [(8, 0)]


def tone_on_ops(level, frequency):
    # channel B as a tone
    n = period(frequency)
    return [(2, n & 0xFF), (3, n >> 8), (7, MIXER_TONE_B), (9, level)]


TONE_OFF_OPS = [(9, 0)]


def envelope_period(length_ms):
    # one fade of the envelope lasts 256 times its period, in the chip's clock cycles
    return max(1, min(0xFFFF, int(round(length_ms / 1000.0 * AY_CLOCK / 256.0))))


def envelope_start_ops(period, previous_period):
    # the envelope's period (when it changes) and its shape, which starts it again
    ops = []
    if period != previous_period:
        ops += [(11, period & 0xFF), (12, period >> 8)]
    return ops + [(13, ENVELOPE_FADE_OUT)]

DC_SETUP_OPS = [(7, MIXER_DC)]


def ms(samples):
    return samples * 1000.0 / WAV_RATE


def build_effect(name, samples):
    base = silence_level(samples)
    items = find_bursts(find_pulses(samples, base), samples)

    # the actions, in order: ("dac", start ms, width ms, level, raw), ("square", start, width, period ms, level, raw),
    # and the long tones: (start ms, end ms, level, frequency)
    actions = []
    tones = []
    for item in items:
        if item[0] == "pulse":
            _, start, end, raw = item
            actions.append(("dac", ms(start), ms(end - start), ay_level(raw), raw))
        else:
            _, start, end, wave_period, raw = item
            if ms(end - start) < TONE_MIN_MS:
                actions.append(("square", ms(start), ms(end - start), ms(wave_period), ay_level(raw), raw))
            else:
                tones.append((ms(start), ms(end), ay_level(raw, TONE_LOUDNESS), WAV_RATE / wave_period))

    # a train of tone bursts close together (the screen wipe) becomes one frame on, one frame off
    grouped = []
    for tone in tones:
        if grouped and tone[0] - grouped[-1][-1][1] < 2 * FRAME_MS:
            grouped[-1].append(tone)
        else:
            grouped.append([tone])

    immediate = {}   # frame number -> (register, value) pairs written to the sound chip as the frame starts

    def add_ops(frame, ops):
        immediate.setdefault(frame, []).extend(ops)

    for group in grouped:
        if len(group) >= 3:
            first, last = group[0], group[-1]
            start_frame = int(round(first[0] / FRAME_MS))
            end_frame = max(start_frame + 2, int(round(last[1] / FRAME_MS)))
            if name == "transition":
                # the stutter lasts the whole wipe: its 24 steps, one every other update
                end_frame = max(end_frame, WIPE_FRAMES)
            for frame in range(start_frame, end_frame):
                if (frame - start_frame) % 2 == 0:
                    add_ops(frame, tone_on_ops(first[2], first[3]))
                else:
                    add_ops(frame, TONE_OFF_OPS)
            add_ops(end_frame, TONE_OFF_OPS)
        else:
            for tone in group:
                on_frame = int(round(tone[0] / FRAME_MS))
                off_frame = max(on_frame + 1, int(round(tone[1] / FRAME_MS)))
                add_ops(on_frame, tone_on_ops(tone[2], tone[3]))
                add_ops(off_frame, TONE_OFF_OPS)

    # the pulses: a tone on channel A for the frame they fall in, with the pitch of the pulse (a pulse
    # as wide as half a period of a tone) and the volume that gives the same energy over the frame
    voices = {}      # frame -> [total energy, the strongest part's energy, its frequency]
    for action in actions:
        start, width = action[1], action[2]
        frame = int(start / FRAME_MS)
        if action[0] == "dac":
            raw, duty, freq = action[4], 1.0, 1000.0 / (2.0 * width)
        else:
            raw, duty, freq = action[5], 0.5, 1000.0 / action[3]
        energy = (raw / RAW_PER_STEP) ** 2 * width * duty
        voice = voices.setdefault(frame, [0.0, 0.0, freq])
        voice[0] += energy
        if energy > voice[1]:
            voice[1], voice[2] = energy, freq

    if name in ENVELOPE_BURSTS:
        # the bursts: the tone on channel A, its volume following the envelope, which each burst's
        # update starts again
        bursts = [action for action in actions if action[0] == "square"]
        add_ops(0, [(0, period(1000.0 / bursts[0][3]) & 0xFF), (1, period(1000.0 / bursts[0][3]) >> 8),
                    (7, MIXER_TONE_A), (8, VOLUME_FROM_ENVELOPE)])
        previous_period = None
        last_frame = 0
        for burst in bursts:
            frame = int(burst[1] / FRAME_MS)
            envelope = envelope_period(burst[2] * ENVELOPE_LENGTH_FACTOR)
            add_ops(frame, envelope_start_ops(envelope, previous_period))
            previous_period = envelope
            last_frame = max(last_frame, frame)
        add_ops(last_frame + 1, VOICE_OFF_OPS)
        voices = {}

    if name in PULSE_EFFECTS:
        # a step of channel A's volume (as a DAC) each update a pulse falls in, at the pulse's level,
        # which the player ends after the pulse's length
        frame_pulses = {}    # frame -> [width ms, raw level]
        for action in actions:
            if action[0] != "dac":
                continue
            frame = int(action[1] / FRAME_MS)
            if frame not in frame_pulses or action[4] > frame_pulses[frame][1]:
                frame_pulses[frame] = [action[2], action[4]]
        if name not in LOOPED:
            add_ops(0, DC_SETUP_OPS)
        for frame, (width, raw) in sorted(frame_pulses.items()):
            steps = max(1, min(255, int(round(width / 1000.0 * CPU_HZ / TIMER_STEP_CYCLES))))
            # a looping effect may come back after another effect changed the mixer
            ops = DC_SETUP_OPS if name in LOOPED else []
            add_ops(frame, ops + [(8 | PULSE_FLAG, ay_level(raw, PULSE_LOUDNESS), steps)])
        voices = {}

    for frame, (energy, _, freq) in voices.items():
        level = ay_level(math.sqrt(energy / FRAME_MS) * RAW_PER_STEP, HW_LOUDNESS)
        add_ops(frame, voice_on_ops(level, freq))
        if frame + 1 not in voices:
            add_ops(frame + 1, VOICE_OFF_OPS)

    total_frames = int(round(ms(len(samples)) / FRAME_MS))
    last_frame = max(immediate) if immediate else 0
    count = max(total_frames, last_frame + 1) if name in LOOPED else last_frame + 1

    # each update: the number of register writes, then (register, value) for each; END_OF_EFFECT
    # after the last update
    stream = bytearray()
    for frame in range(count):
        ops = immediate.get(frame, [])
        stream.append(len(ops))
        for op in ops:
            stream += bytes(op)     # (register, value), or a pulse: (register | PULSE_FLAG, value, length)
    stream.append(END_OF_EFFECT)

    summary = "%-11s %5.0f ms  %3d frames, %4d bytes: %2d pulses, %2d square bursts, %2d tone bursts (%d groups)" % (
        name, ms(len(samples)), count, len(stream), sum(1 for a in actions if a[0] == "dac"),
        sum(1 for a in actions if a[0] == "square"), len(tones), len(grouped))
    return bytes(stream), summary


# sound_data.h (with END_OF_EFFECT put in)
HEADER_TEXT = """// Generated by tools/coco2ay.py from the .wav files in the sounds folder. Do not edit.

#ifndef SOUND_DATA_INCLUDE_H
#define SOUND_DATA_INCLUDE_H

#include "base_types.h"
#include "dl_sound.h"

// After an effect's last update
#define SOUND_END_OF_EFFECT 0x%02x

// On a register number: write the value, then 0 to that register after the pulse's length, the
// byte after the value, in steps of the frame timer's high byte (256 cycles): the jump's, the
// footsteps' and the climbing's pulses, as the original's DAC steps
#define SOUND_PULSE_FLAG 0x%02x

// The sound effects (in the order of dl_sound.h's SOUND_ numbers), each a list of updates of the
// sound chip, 60 a second: the number of register writes, then (register, value) for each, or
// (register | SOUND_PULSE_FLAG, value, length) for a pulse
extern const dl_u8* const soundEffects[SOUND_NUM_SOUNDS];

#endif
"""


def camel(name):
    """climb_up -> climbUp"""
    parts = name.split("_")
    return parts[0] + "".join(part.capitalize() for part in parts[1:])


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 1

    folder, outdir = sys.argv[1], sys.argv[2]
    streams = []
    for name in SOUNDS:
        samples, rate = read_wav(os.path.join(folder, name + ".wav"))
        if rate != WAV_RATE:
            raise SystemExit("%s: expected %d Hz" % (name, WAV_RATE))
        stream, summary = build_effect(name, samples)
        print(summary)
        streams.append((name, stream))

    with open(os.path.join(outdir, "sound_data.h"), "w", newline="\n") as f:
        f.write(HEADER_TEXT % (END_OF_EFFECT, PULSE_FLAG))

    with open(os.path.join(outdir, "sound_data.c"), "w", newline="\n") as f:
        f.write("// Generated by tools/coco2ay.py from the .wav files in the sounds folder. Do not edit.\n\n")
        f.write('#include "sound_data.h"\n\n')
        for name, stream in streams:
            f.write("static const dl_u8 %sEffect[%d] =\n{\n" % (camel(name), len(stream)))
            for offset in range(0, len(stream), 16):
                f.write("    " + ", ".join("0x%02x" % value for value in stream[offset:offset + 16]) + ",\n")
            f.write("};\n\n")
        f.write("const dl_u8* const soundEffects[SOUND_NUM_SOUNDS] =\n{\n")
        for name, _ in streams:
            f.write("    %sEffect,\n" % camel(name))
        f.write("};\n")
    print("%d bytes in all" % sum(len(s) for _, s in streams))
    return 0


if __name__ == "__main__":
    sys.exit(main())
