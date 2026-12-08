#!/usr/bin/env python3
"""Rebuilds the Downland sound effects for the MSX, the way the original makes them where it can.

usage: coco2ay.py sounds_folder output_folder [rattle|tone|tone60]     (writes sound_data.c and sound_data.h)

The original game on the Tandy Color Computer has no sampled sound. Its program writes values
straight to the computer's 6 bit DAC, and the sounds are the result: software square waves (the
pickup, the splat, the screen wipe) and single pulses a few milliseconds long (footsteps, landing,
climbing, and one a frame for the jump). The .wav files in the sounds folder are recordings of that
DAC, so they are made of flat levels and sharp edges.

The MSX's AY-3-8910 sound chip has no DAC, but with a channel's tone and noise both switched off
in the mixer, the channel's output stays on, and its volume register (4 bits) works as one. The
MSX1 has no timer or line interrupt to time pulses with (only the VDP's frame interrupt), and
waiting for them with the CPU takes too much of a frame, so the chip is only changed once a frame,
right after the frame starts, and each effect is worked out from the recordings frame by frame:

- a pulse becomes a tone on channel A for the frame it falls in, with the pitch of a tone whose half
  period is as wide as the pulse, and the volume that gives the same energy over the frame.
- the jump (a pulse a frame, fading) is the volume register as a DAC: on in one frame and off in the
  next, which makes steps 30 times a second ("rattle"). "tone" plays it as a tone like the other
  pulses, and "tone60" as a tone at the 60Hz the pulses come at.
- the splat is bursts of a 2.1kHz square wave, one a frame, and as a tone for a frame it is just a
  beep, so the CPU plays it as the original does (the volume register as a DAC, with waits),
  about 4ms of each of its 10 frames.
- a long tone (the pickup, the screen wipe) plays on channel B at its own pitch. The screen wipe's
  fast stutter (about 41 times a second) becomes one frame on, one frame off (30 times a second).

The effects are made for NTSC machines (60 frames a second). See source/msx_hw/psgdac.s for the format.
"""

import math
import os
import sys
import wave

WAV_RATE = 44100.0
CPU_HZ = 3579545.0
AY_CLOCK = CPU_HZ / 2.0                      # the AY-3-8910 of an MSX is clocked at half the Z80's speed
FRAME_MS = 59736.0 / CPU_HZ * 1000.0         # one NTSC frame (262 lines of 228 cycles): 16.69ms

# The recordings' raw 8 bit units per step of the CoCo's 6 bit DAC. The splat's pulses are
# 63 steps (the DAC's full swing: 0xFF then 0x02 written to it) and 87 raw units high.
RAW_PER_STEP = 87.0 / 63.0

# The AY's volume setting n (1 to 15, 0 is off) is about 3dB down from setting n+1. A CoCo pulse of the
# DAC's full 63 steps would be LOUDNESS times the loudest setting; the footsteps are 16 steps.
LOUDNESS = 4.0
JUMP_LOUDNESS = 3.0        # the rattle: so that the fade from 28 to 20 is not lost at the loudest setting
HW_LOUDNESS = 6.0          # the pulses played as tones
TONE_LOUDNESS = 8.0        # the long tones have no sharp edges to be heard by, so they get more
CPU_TO_AY_STEPS = 63.0
DB_PER_STEP = 3.0

MIN_PULSE_RAW = 5          # raw units above silence that count as a pulse
MIN_BURST_PULSES = 4       # equal pulses in a row that make a tone burst
MIN_SINGLE_PULSE = 22      # samples (0.5ms): shorter pulses on their own are recording noise
MIN_ANY_PULSE = 3          # samples: anything shorter is recording noise

TONE_MIN_MS = 12.0         # bursts at least this long play on channel B
WIPE_LAST_FRAMES = 3       # the wipe's last step draws the whole room in one long frame, so the tone is off before it
WIPE_FRAMES = 64           # the screen wipe in main.c: 32 columns, one every other frame

# The splat is played with the CPU waiting, as the original does: its bursts of a 2.1kHz square wave
# are what makes it rasp, and a tone for a frame is just a beep. It is short, 10 frames in a death
# animation, so the time it takes is not noticed.
TIMED_BURSTS = {"splat"}
# The MSX adds a wait cycle to every instruction fetch, so psgdac.s's loops take longer than
# their instructions' cycle counts: 26 + 4 for the wait loop (4 instructions), and about 5
# more for the rest of half a period. (On a NABU, with no added waits, these are 26 and 30.)
WAIT_ITERATION = 30.0      # cycles in one iteration of the wait loop in psgdac.s
SQUARE_HALF_OVERHEAD_CYCLES = 35.0   # cycles psgdac.s spends outside the wait loop in half a period

JUMP_MODE = "rattle"       # "rattle", "tone" or "tone60": chosen with a third argument to the script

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

# The mixer (register 7) also holds the direction of the joystick ports: bit 7 set (port B is an
# output) and bit 6 clear (port A is an input), the way the BIOS leaves it. Bits 0 to 2 switch the
# tone of channels A, B and C off, bits 3 to 5 the noise.
MIXER_TONE_A = 0xBE        # tone on channel A only
MIXER_TONE_B = 0xBD        # tone on channel B only
MIXER_DC = 0xBF            # no tone, no noise: a channel's output stays on, and its volume is a DAC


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

DC_SETUP_OPS = [(7, MIXER_DC)]


def dc_on_ops(level):
    return [(8, level)]


DC_OFF_OPS = [(8, 0)]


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
                # the wipe draws one column per step instead of the CoCo's 32 lines in 24 steps,
                # so its wipe runs longer than the recording; the stutter follows it to the end
                end_frame = max(end_frame, WIPE_FRAMES - WIPE_LAST_FRAMES)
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

    bursts = {}      # frame -> (level, wait iterations in half a period, periods) for the timed bursts
    if name in TIMED_BURSTS:
        for action in actions:
            if action[0] != "square":
                continue
            frame = int(action[1] / FRAME_MS)
            while frame in bursts:
                frame += 1
            half = action[3] / 2.0 * CPU_HZ / 1000.0 - SQUARE_HALF_OVERHEAD_CYCLES
            bursts[frame] = (action[4], max(1, int(round(half / WAIT_ITERATION))), max(1, int(round(action[2] / action[3]))))
        add_ops(0, DC_SETUP_OPS)

    # the pulses: a tone on channel A for the frame they fall in, with the pitch of the pulse (a pulse
    # as wide as half a period of a tone) and the volume that gives the same energy over the frame
    voices = {}      # frame -> [total energy, the strongest part's energy, its frequency]
    for action in ([] if name in TIMED_BURSTS else actions):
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

    if name == "jump" and JUMP_MODE == "rattle":
        add_ops(0, DC_SETUP_OPS)
        for number, frame in enumerate(sorted(voices)):
            raw = max(a[4] for a in actions if a[0] == "dac" and int(a[1] / FRAME_MS) == frame)
            add_ops(frame, dc_on_ops(ay_level(raw, JUMP_LOUDNESS)) if number % 2 == 0 else DC_OFF_OPS)
        voices = {}

    for frame, (energy, _, freq) in voices.items():
        if name == "jump" and JUMP_MODE == "tone60":
            freq = 60.0
        level = ay_level(math.sqrt(energy / FRAME_MS) * RAW_PER_STEP, HW_LOUDNESS)
        add_ops(frame, voice_on_ops(level, freq))
        if frame + 1 not in voices:
            add_ops(frame + 1, VOICE_OFF_OPS)

    total_frames = int(round(ms(len(samples)) / FRAME_MS))
    last_frame = max(list(immediate) + list(bursts)) if (immediate or bursts) else 0
    count = max(total_frames, last_frame + 1) if name in LOOPED else last_frame + 1

    stream = bytearray()
    for frame in range(count):
        ops = immediate.get(frame, [])
        stream.append(len(ops))
        for register, value in ops:
            stream += bytes([register, value])
        if frame in bursts:
            level, iterations, periods = bursts[frame]
            stream += bytes([2, level, iterations & 0xFF, iterations >> 8, periods])
        stream.append(0)
    stream.append(0xFF)

    summary = "%-11s %5.0f ms  %3d frames, %4d bytes: %2d pulses, %2d square bursts, %2d tone bursts (%d groups)" % (
        name, ms(len(samples)), count, len(stream), sum(1 for a in actions if a[0] == "dac"),
        sum(1 for a in actions if a[0] == "square"), len(tones), len(grouped))
    return bytes(stream), summary


def main():
    if len(sys.argv) not in (3, 4):
        print(__doc__)
        return 1

    global JUMP_MODE
    folder, outdir = sys.argv[1], sys.argv[2]
    if len(sys.argv) == 4:
        JUMP_MODE = sys.argv[3]
    streams = []
    for name in SOUNDS:
        samples, rate = read_wav(os.path.join(folder, name + ".wav"))
        if rate != WAV_RATE:
            raise SystemExit("%s: expected %d Hz" % (name, WAV_RATE))
        stream, summary = build_effect(name, samples)
        print(summary)
        streams.append((name, stream))

    with open(os.path.join(outdir, "sound_data.h"), "w", newline="\n") as f:
        f.write("""#ifndef SOUND_DATA_INCLUDE_H
#define SOUND_DATA_INCLUDE_H

#include "dl_sound.h"

/* Generated by tools/coco2ay.py from the .wav files in the sounds folder. Do not edit. */

/* The sound effects, as streams for psg_run_frame (see psgdac.s). */
extern const unsigned char* const sound_streams[SOUND_NUM_SOUNDS];

#endif
""")

    with open(os.path.join(outdir, "sound_data.c"), "w", newline="\n") as f:
        f.write("/* Generated by tools/coco2ay.py from the .wav files in the sounds folder. Do not edit. */\n")
        f.write('#include "sound_data.h"\n\n')
        for name, stream in streams:
            f.write("static const unsigned char stream_%s[%d] = {\n" % (name, len(stream)))
            for i in range(0, len(stream), 16):
                f.write("    " + ", ".join("0x%02X" % b for b in stream[i:i + 16]) + ",\n")
            f.write("};\n\n")
        f.write("const unsigned char* const sound_streams[SOUND_NUM_SOUNDS] = {\n")
        for name, _ in streams:
            f.write("    stream_%s,\n" % name)
        f.write("};\n")

    print("%d bytes in all" % sum(len(s) for _, s in streams))
    return 0


if __name__ == "__main__":
    sys.exit(main())
