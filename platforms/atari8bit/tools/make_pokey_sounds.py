#!/usr/bin/env python3
"""Makes sound_effects.c and .h for POKEY from Downland_C's recordings of the original.

usage: make_pokey_sounds.py sounds_folder output_folder

The coco has no sampled sound, the game just pokes its DAC: square waves (pickup, splat, wipe)
and short pulses (footsteps, landing, climbing, jump). Like platforms/shared/sound_8bit/ay/coco2ay.py, this finds
those in each recording and turns them into POKEY writes, one update a frame:

- a pulse: channel 1's volume. the strongest one wins if two land in an update
- a short square wave burst (splat): a tone on channel 4, ended like a pulse
- a long tone (pickup, wipe): a tone on channel 4. the wipe's stutter becomes one update on, one off
"""

import os
import sys
import wave

RECORDING_RATE = 44100.0
MILLISECONDS_PER_UPDATE = 1000.0 / 60.0

# NTSC. a joined pair runs out every N + 7 cycles
POKEY_CLOCK = 1789790.0
JOINED_CHANNEL_CYCLES_ADDED = 7

# offsets from POKEY's first register
FREQUENCY_3_REGISTER = 4
FREQUENCY_4_REGISTER = 6
CONTROL_1_REGISTER = 1
CONTROL_4_REGISTER = 7

# control register: distortion in bits 5-7, volume only in bit 4, then the volume
PURE_TONE = 0xA0
VOLUME_ONLY = 0x10
LOUDEST_VOLUME = 15

PULSE_STEP_CYCLES = 256.0
LONGEST_PULSE_STEPS = 255

# the stream format is described in HEADER_TEXT below
PULSE_FLAG = 0x80
END_OF_EFFECT = 0xFF
IDLE_FLAG = 0x80
LONGEST_IDLE_RUN = 0x7E

# the splat's pulses are the DAC's full 63 steps, and 87 high in the recording
RAW_UNITS_PER_STEP = 87.0 / 63.0
DAC_FULL_SWING_STEPS = 63.0

# 1 maps the coco's full swing to POKEY's loudest. POKEY is quieter, so we push it
PULSE_LOUDNESS = 2.0
TONE_LOUDNESS = 2.0

# finding the pulses
PULSE_THRESHOLD_RAW_UNITS = 5        # above silence
SHORTEST_PULSE_SAMPLES = 3           # shorter is noise
SHORTEST_SINGLE_PULSE_SAMPLES = 22   # 0.5 ms. shorter on its own is noise
FEWEST_BURST_PULSES = 4
SHORTEST_BURST_GAP_SAMPLES = 8
LONGEST_BURST_GAP_SAMPLES = 60
LONG_SPAN_SAMPLES = 600              # might be the wipe's staircase
SHORTEST_TONE_MILLISECONDS = 12.0

# 32 columns, one every other frame
WIPE_UPDATES = 64

# same order as dl_sound.h
SOUND_NAMES = ["jump", "land", "transition", "splat", "pickup", "run", "climb_up", "climb_down"]
LOOPED_SOUND_NAMES = {"run", "climb_up", "climb_down"}


# Finding the pulses and square waves

def read_recording(path):
    recording = wave.open(path)
    if recording.getsampwidth() != 1 or recording.getnchannels() != 1:
        raise SystemExit("%s: expected 8 bit mono" % path)
    if recording.getframerate() != RECORDING_RATE:
        raise SystemExit("%s: expected %d Hz" % (path, RECORDING_RATE))
    return list(recording.readframes(recording.getnframes()))


def silence_level(samples):
    """the DAC's resting level"""
    counts = {}
    for sample in samples:
        counts[sample] = counts.get(sample, 0) + 1
    long_levels = [level for level, count in counts.items() if count >= max(40, len(samples) // 40)]
    return min(long_levels) if long_levels else min(samples)


def find_pulses(samples, silence):
    """(start, length, median height) for each span above silence"""
    pulses = []
    position = 0
    while position < len(samples):
        if samples[position] - silence >= PULSE_THRESHOLD_RAW_UNITS:
            end = position
            while end < len(samples) and samples[end] - silence >= PULSE_THRESHOLD_RAW_UNITS:
                end += 1
            inside = sorted(samples[position:end])
            if end - position >= SHORTEST_PULSE_SAMPLES:
                pulses.append((position, end - position, inside[len(inside) // 2] - silence))
            position = end
        else:
            position += 1
    return pulses


def staircase_bursts(samples, start, length):
    """the wipe's long staircase, split into a burst per column"""
    drops = [position for position in range(start + 1, start + length) if samples[position - 1] - samples[position] >= 4]
    if len(drops) < 20:
        return []
    gaps = sorted(drops[index + 1] - drops[index] for index in range(len(drops) - 1))
    period = gaps[len(gaps) // 2]
    if sum(1 for gap in gaps if abs(gap - period) <= max(2, period * 0.15)) < 0.5 * len(gaps):
        return []

    runs = [[drops[0]]]
    for index in range(1, len(drops)):
        if drops[index] - drops[index - 1] > period * 3:
            runs.append([])
        runs[-1].append(drops[index])

    bursts = []
    for run in runs:
        if len(run) < 8:
            continue
        span = sorted(samples[run[0]:run[-1]])
        height = span[int(len(span) * 0.95)] - span[int(len(span) * 0.05)]
        bursts.append(("burst", run[0], run[-1], float(period), height))
    return bursts


def find_bursts(pulses, samples):
    """("burst", start, end, period, height) for trains of equal pulses,
    ("pulse", start, end, height) for the rest"""
    items = []
    first = 0
    while first < len(pulses):
        if pulses[first][1] > LONG_SPAN_SAMPLES:
            stairs = staircase_bursts(samples, pulses[first][0], pulses[first][1])
            if stairs:
                items.extend(stairs)
                first += 1
                continue
        after = first + 1
        period = None
        while after < len(pulses):
            gap = pulses[after][0] - pulses[after - 1][0]
            if not (SHORTEST_BURST_GAP_SAMPLES <= gap <= LONGEST_BURST_GAP_SAMPLES):
                break
            if period is not None and abs(gap - period) > max(2, period * 0.2):
                break
            period = gap if period is None else (period * (after - first - 1) + gap) / (after - first)
            after += 1
        if after - first >= FEWEST_BURST_PULSES and period is not None:
            height = sorted(pulse[2] for pulse in pulses[first:after])[(after - first) // 2]
            items.append(("burst", pulses[first][0], pulses[after - 1][0] + pulses[after - 1][1], period, height))
            first = after
        else:
            start, length, height = pulses[first]
            if length >= SHORTEST_SINGLE_PULSE_SAMPLES:
                items.append(("pulse", start, start + length, height))
            first += 1

    # bursts close together at the same pitch are one burst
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


# Turning them into POKEY writes

def milliseconds(samples):
    return samples * 1000.0 / RECORDING_RATE


def update_at(time_milliseconds):
    return int(time_milliseconds / MILLISECONDS_PER_UPDATE)


def volume(height_raw_units, loudness):
    """1 to 15"""
    fraction = height_raw_units / RAW_UNITS_PER_STEP / DAC_FULL_SWING_STEPS
    return max(1, min(LOUDEST_VOLUME, int(round(fraction * LOUDEST_VOLUME * loudness))))


def pulse_steps(width_milliseconds):
    steps = int(round(width_milliseconds / 1000.0 * POKEY_CLOCK / PULSE_STEP_CYCLES))
    return max(1, min(LONGEST_PULSE_STEPS, steps))


def tone_frequency_writes(frequency):
    value = int(round(POKEY_CLOCK / (2.0 * frequency))) - JOINED_CHANNEL_CYCLES_ADDED
    value = max(0, min(0xFFFF, value))
    return [(FREQUENCY_3_REGISTER, value & 0xFF), (FREQUENCY_4_REGISTER, value >> 8)]


def tone_on_writes(height, frequency):
    return tone_frequency_writes(frequency) + [(CONTROL_4_REGISTER, PURE_TONE | volume(height, TONE_LOUDNESS))]


TONE_OFF_WRITES = [(CONTROL_4_REGISTER, 0)]


def build_effect(name, samples):
    items = find_bursts(find_pulses(samples, silence_level(samples)), samples)

    # pulses: (start, width, height). bursts: (start, width, frequency, height).
    # tones: (start, end, frequency, height). all in ms
    pulses = []
    square_bursts = []
    tones = []
    for item in items:
        if item[0] == "pulse":
            pulses.append((milliseconds(item[1]), milliseconds(item[2] - item[1]), item[3]))
        else:
            start, end, period, height = milliseconds(item[1]), milliseconds(item[2]), item[3], item[4]
            frequency = RECORDING_RATE / period
            if end - start < SHORTEST_TONE_MILLISECONDS:
                square_bursts.append((start, end - start, frequency, height))
            else:
                tones.append((start, end, frequency, height))

    updates = {}     # update -> [(register, value)] or [(register | PULSE_FLAG, value, steps)]

    def add_writes(update, writes):
        updates.setdefault(update, []).extend(writes)

    # a train of tones close together (the wipe) is one update on, one off
    groups = []
    for tone in tones:
        if groups and tone[0] - groups[-1][-1][1] < 2 * MILLISECONDS_PER_UPDATE:
            groups[-1].append(tone)
        else:
            groups.append([tone])
    for group in groups:
        if len(group) >= 3:
            first, last = group[0], group[-1]
            start_update = int(round(first[0] / MILLISECONDS_PER_UPDATE))
            end_update = max(start_update + 2, int(round(last[1] / MILLISECONDS_PER_UPDATE)))
            if name == "transition":
                # start right away, so the sound is off when the wipe's last column sets up the room
                start_update = 0
                end_update = WIPE_UPDATES
            for update in range(start_update, end_update):
                if (update - start_update) % 2 == 0:
                    add_writes(update, tone_on_writes(first[3], first[2]))
                else:
                    add_writes(update, TONE_OFF_WRITES)
            add_writes(end_update, TONE_OFF_WRITES)
        else:
            for start, end, frequency, height in group:
                on_update = int(round(start / MILLISECONDS_PER_UPDATE))
                off_update = max(on_update + 1, int(round(end / MILLISECONDS_PER_UPDATE)))
                add_writes(on_update, tone_on_writes(height, frequency))
                add_writes(off_update, TONE_OFF_WRITES)

    # one pulse per update: the strongest, or a burst
    update_pulses = {}
    for start, width, height in pulses:
        update = update_at(start)
        if update not in update_pulses or height > update_pulses[update][2]:
            write = (CONTROL_1_REGISTER | PULSE_FLAG, VOLUME_ONLY | volume(height, PULSE_LOUDNESS), pulse_steps(width))
            update_pulses[update] = (write, None, height)
    for start, width, frequency, height in square_bursts:
        update = update_at(start)
        if update in update_pulses:
            raise SystemExit("%s: a square wave burst and another pulse in update %d" % (name, update))
        write = (CONTROL_4_REGISTER | PULSE_FLAG, PURE_TONE | volume(height, TONE_LOUDNESS), pulse_steps(width))
        update_pulses[update] = (write, tone_frequency_writes(frequency), height)
    for update, (write, frequency_writes, _) in update_pulses.items():
        add_writes(update, (frequency_writes or []) + [write])

    update_count = int(round(milliseconds(len(samples)) / MILLISECONDS_PER_UPDATE))
    last_update = max(updates) if updates else 0
    if name not in LOOPED_SOUND_NAMES:
        update_count = last_update + 1
    update_count = max(update_count, last_update + 1)

    # skip writes that don't change a register. pulses always go in.
    # looping effects keep everything, since a one-shot can change the registers while they wait
    register_values = {}
    for update in range(update_count if name not in LOOPED_SOUND_NAMES else 0):
        kept_writes = []
        for write in updates.get(update, []):
            if write[0] & PULSE_FLAG:
                register_values.pop(write[0] & ~PULSE_FLAG, None)
                kept_writes.append(write)
            elif register_values.get(write[0]) != write[1]:
                register_values[write[0]] = write[1]
                kept_writes.append(write)
        updates[update] = kept_writes

    # a run of empty updates is one byte
    stream = bytearray()
    idle_updates = 0
    for update in range(update_count + 1):
        writes = updates.get(update, []) if update < update_count else None
        if writes == [] and idle_updates < LONGEST_IDLE_RUN:
            idle_updates += 1
            continue
        if idle_updates:
            stream.append(IDLE_FLAG | idle_updates)
            idle_updates = 1 if writes == [] else 0
        if writes:
            if len(writes) >= IDLE_FLAG:
                raise SystemExit("%s: too many writes in update %d" % (name, update))
            stream.append(len(writes))
            for write in writes:
                stream += bytes(write)
    stream.append(END_OF_EFFECT)

    summary = "%-11s %5.0f ms %4d updates %4d bytes: %2d pulses, %2d square wave bursts, %2d tones" % (
        name, milliseconds(len(samples)), update_count, len(stream), len(pulses), len(square_bursts), len(tones))
    return bytes(stream), summary


HEADER_TEXT = """// Generated by tools/make_pokey_sounds.py from Downland_C's sound recordings. Do not edit.

#ifndef SOUND_EFFECTS_INCLUDE_H
#define SOUND_EFFECTS_INCLUDE_H

#include "base_types.h"
#include "dl_sound.h"

// After an effect's last update
#define SOUND_END_OF_EFFECT             0x%02x

// In place of an update's number of writes: this, with the number of updates in a row that have no
// writes in its other bits
#define SOUND_IDLE_FLAG                 0x%02x
#define SOUND_IDLE_COUNT_MASK           0x%02x

// On a register number: write the value, then 0 to that register after the pulse's length, the
// byte after the value, in steps of 256 cycles
#define SOUND_PULSE_FLAG                0x%02x

// The sound effects, in the order of dl_sound.h's SOUND_ numbers. Each is a list of updates of
// POKEY, one a frame: the number of register writes, then for each the register (an offset from
// POKEY's first) and the value, or a pulse: the register with SOUND_PULSE_FLAG, the value and the
// length. Updates with no writes are counted with SOUND_IDLE_FLAG.
extern const dl_u8* const soundEffects[SOUND_NUM_SOUNDS];

#endif
"""


def camel_case(name):
    """climb_up -> climbUp"""
    parts = name.split("_")
    return parts[0] + "".join(part.capitalize() for part in parts[1:])


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 1

    sounds_folder, output_folder = sys.argv[1], sys.argv[2]
    streams = []
    for name in SOUND_NAMES:
        stream, summary = build_effect(name, read_recording(os.path.join(sounds_folder, name + ".wav")))
        print(summary)
        streams.append((name, stream))

    with open(os.path.join(output_folder, "sound_effects.h"), "w", newline="\n") as header:
        header.write(HEADER_TEXT % (END_OF_EFFECT, IDLE_FLAG, IDLE_FLAG - 1, PULSE_FLAG))

    with open(os.path.join(output_folder, "sound_effects.c"), "w", newline="\n") as source:
        source.write("// Generated by tools/make_pokey_sounds.py from Downland_C's sound recordings. Do not edit.\n\n")
        source.write('#include "sound_effects.h"\n\n')
        for name, stream in streams:
            source.write("static const dl_u8 %sEffect[%d] =\n{\n" % (camel_case(name), len(stream)))
            for offset in range(0, len(stream), 16):
                source.write("    " + ", ".join("0x%02x" % value for value in stream[offset:offset + 16]) + ",\n")
            source.write("};\n\n")
        source.write("const dl_u8* const soundEffects[SOUND_NUM_SOUNDS] =\n{\n")
        for name, _ in streams:
            source.write("    %sEffect,\n" % camel_case(name))
        source.write("};\n")
    print("%d bytes in all" % sum(len(stream) for _, stream in streams))
    return 0


if __name__ == "__main__":
    sys.exit(main())
