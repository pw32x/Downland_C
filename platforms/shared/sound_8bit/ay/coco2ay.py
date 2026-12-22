#!/usr/bin/env python3
"""Makes the Downland sound effects for the AY-3-8910 ports from recordings of the original.

usage: coco2ay.py -z80|-vectrex sounds_folder output_folder [rattle|tone|tone60] [-generatedsource]

writes sound_data.c and sound_data.h. -z80 is for the MSX and the NABU, -vectrex for the Vectrex.
The last argument picks how the Z80 ports play the jump (rattle if left out). -generatedsource is for
DLSoundGenerator's .wav files instead of the recordings.

The original game on the Tandy Color Computer has no sampled sound. Its program writes values
straight to the computer's 6 bit DAC, and the sounds are the result: software square waves (the
pickup, the splat, the screen wipe) and single pulses a few milliseconds long (footsteps, landing,
climbing, and one a frame for the jump). The .wav files in the sounds folder are recordings of that
DAC, so they're made of flat levels and sharp edges.

The AY has no DAC, but with a channel's tone and noise both switched off in the mixer, the
channel's output stays on and its volume register (4 bits) works as one. The chip is changed 60
times a second, and each effect is worked out from its recording update by update.

On both:
- a long tone (the pickup, the screen wipe) plays on channel B at its own pitch. The screen wipe's
  fast stutter (about 41 times a second) becomes one update on, one update off.
- the landing's pulse becomes a tone on channel A for the update it falls in, with the pitch of a
  tone whose half period is as wide as the pulse, and the volume that gives the same energy.

The Z80 ports (MSX, NABU) have no timer to time pulses with, only the frame interrupt, so:
- the footsteps and the climbing are tones for a frame, as the landing is.
- the jump (a pulse a frame, fading) is the volume register as a DAC: on in one frame and off in the
  next, which makes steps 30 times a second ("rattle"). "tone" plays it as a tone like the other
  pulses, and "tone60" as a tone at the 60Hz the pulses come at.
- the splat is bursts of a 2.1kHz square wave, one a frame, and as a tone for a frame it is just a
  beep, so the CPU plays it as the original does (the volume register as a DAC, with waits), about
  4ms of each of its 10 frames.

The Vectrex changes the chip twice in each of the game's 50000 cycle frames, and has a timer, so:
- the jump, the footsteps and the climbing are pulses: channel A's volume as the DAC, set to the
  pulse's level, then set back to 0 after the pulse's length.
- the splat is the square wave's tone on channel A, its volume following the chip's envelope, which
  each burst's update starts again (the CPU is busy drawing, and can't wait).
"""

import math
import os
import sys
import wave

WAV_RATE = 44100.0

# The recordings' raw 8 bit units per step of the CoCo's 6 bit DAC. The splat's pulses are
# 63 steps (the DAC's full swing: 0xFF then 0x02 written to it) and 87 raw units high.
RAW_PER_STEP = 87.0 / 63.0

# The AY's volume setting n (1 to 15, 0 is off) is about 3dB down from setting n+1. A CoCo pulse of the
# DAC's full 63 steps would be LOUDNESS times the loudest setting; the footsteps are 16 steps.
LOUDNESS = 4.0
PULSE_LOUDNESS = 3.0       # the volume register as a DAC: so that the jump's fade isn't lost at the loudest setting
HW_LOUDNESS = 6.0          # the pulses played as tones
TONE_LOUDNESS = 8.0        # the long tones have no sharp edges to be heard by, so they get more
CPU_TO_AY_STEPS = 63.0
DB_PER_STEP = 3.0

MIN_PULSE_RAW = 5          # raw units above silence that count as a pulse

# -generatedsource: DLSoundGenerator's .wav files have no noise and sit at exactly 128 when silent. the
# screen wipe's staircase dips to 3 units above it, so it needs a lower pulse level to stay whole
GENERATED_SOURCE = False
GENERATED_SOURCE_SILENCE = 128
GENERATED_SOURCE_MIN_PULSE_RAW = 1
MIN_BURST_PULSES = 4       # equal pulses in a row that make a tone burst
MIN_SINGLE_PULSE = 22      # samples (0.5ms): shorter pulses on their own are recording noise
MIN_ANY_PULSE = 3          # samples: anything shorter is recording noise

TONE_MIN_MS = 12.0         # bursts at least this long play on channel B

# the order of the SOUND_ defines in game_8bit/dl_sound.h
SOUNDS = ["jump", "land", "transition", "splat", "pickup", "run", "climb_up", "climb_down"]
LOOPED = {"run", "climb_up", "climb_down"}


class Target:
    def __init__(self, name, cpu_hz, ay_clock, update_cycles, wipe_end_update):
        self.name = name
        self.cpu_hz = cpu_hz
        self.ay_clock = ay_clock
        self.update_ms = update_cycles / cpu_hz * 1000.0
        self.wipe_end_update = wipe_end_update


# the MSX's AY is clocked at half the Z80's speed, and so is the NABU's. one NTSC frame is 262
# lines of 228 cycles. the screen wipe (main.c) is 32 columns, one every other frame, and its last
# step draws the whole room in one long frame, so the tone is off 3 frames before the end.
Z80 = Target("z80", 3579545.0, 3579545.0 / 2.0, 59736.0, 64 - 3)
# the Vectrex's AY-3-8912 runs at the 6809's 1.5MHz, and is changed twice in each 50000 cycle frame.
# the screen wipe (main.c) is the original's 24 steps, one every other update.
VECTREX = Target("vectrex", 1500000.0, 1500000.0, 25000.0, 48)

# The format (sound_data.h): each update is the number of operations, then the operations. An
# operation is (register, value), or (register | PULSE_FLAG, value, length) or
# (SQUARE_WAVE, level, wait low, wait high, periods). END_OF_EFFECT after the last update.
END_OF_EFFECT = 0xFF
PULSE_FLAG = 0x80
SQUARE_WAVE = 0x40

# Z80: the splat is played with the CPU waiting, as the original does: its bursts of a 2.1kHz square
# wave are what makes it rasp, and a tone for a frame is just a beep. It is short, 10 frames in a
# death animation, so the time it takes is not noticed. A turn of the wait loop is 30 cycles on both
# machines (the MSX adds a wait cycle to every instruction fetch, and the NABU's loop has a nop).
CPU_TIMED_BURSTS = {"splat"}
WAIT_ITERATION = 30.0                # cycles in one turn of the wait loop
SQUARE_HALF_OVERHEAD_CYCLES = 35.0   # cycles spent outside the wait loop in half a period
MAX_SQUARE_PERIODS = 7               # the game plays 8 a frame, but on the MSX the 8th runs into the sprite drawing

# Vectrex: short sounds made with the sound chip's envelope. Writing the envelope's shape register
# starts it again, so each update can start one sound of a set length, fading from loudest to
# silence (the envelope period sets how long), without the CPU timing it.
ENVELOPE_BURSTS = {"splat"}
ENVELOPE_LENGTH_FACTOR = 2.0   # an envelope fades for twice the burst's width: it is loudest only at
                               # its start, a burst all through
VOLUME_FROM_ENVELOPE = 0x10    # a channel's volume register: follow the envelope
ENVELOPE_FADE_OUT = 0x00       # the envelope shape: loudest to silence, then silent

# Vectrex: the jump, as the original makes it: each game tick of the jump's way up writes the DAC
# once (a level from the jump's counter, which counts down), and the level stays until the DAC is
# next written, about 4.6ms later: a step a tick, fading. Here channel A's volume register is the
# DAC: an update sets it to the pulse's level, and the player sets it back to 0 after the pulse's
# length, timed with the frame timer.
# The footsteps and the climbing are pulses too, made by the original as the jump's are. Only one
# pulse can start in an update: where there are more (the run's footsteps are strong pulses about
# 14ms apart with a weaker one about 4ms after each), the strongest is kept.
PULSE_EFFECTS = {"jump", "run", "climb_up", "climb_down"}
TIMER_STEP_CYCLES = 256.0  # a step of the frame timer's high byte

JUMP_MODE = "rattle"       # Z80: "rattle", "tone" or "tone60"


#
# Finding the pulses in a recording
#

def read_wav(path):
    w = wave.open(path)
    if w.getsampwidth() != 1 or w.getnchannels() != 1:
        raise SystemExit("%s: expected 8 bit mono" % path)
    return list(w.readframes(w.getnframes())), w.getframerate()


def silence_level(samples):
    """The lowest level the sound sits at for a while (the DAC's resting value)."""
    if GENERATED_SOURCE:
        return GENERATED_SOURCE_SILENCE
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
# Turning them into AY operations
#

# The mixer (register 7): bits 0 to 2 switch the tone of channels A, B and C off, bits 3 to 5 the
# noise. Bits 6 and 7 set the direction of the chip's I/O ports, which the port's player adds.
MIXER_TONE_A = 0x3E        # tone on channel A only
MIXER_TONE_B = 0x3D        # tone on channel B only
MIXER_DC = 0x3F            # no tone, no noise: a channel's output stays on, and its volume is a DAC


def ay_level(raw_above_silence, loudness=None):
    """The AY volume setting (1 quietest, 15 loudest) for a pulse this high."""
    fraction = min(1.0, max(1e-3, raw_above_silence / RAW_PER_STEP / CPU_TO_AY_STEPS * (loudness or LOUDNESS)))
    return max(1, min(15, 15 - int(round(-20.0 * math.log10(fraction) / DB_PER_STEP))))


def period(target, frequency):
    return max(1, min(4095, int(round(target.ay_clock / (16.0 * frequency)))))


# Operations are (register, value) pairs, or the longer pulse and square wave operations
def voice_on_ops(target, level, frequency):
    # channel A as a tone
    n = period(target, frequency)
    return [(0, n & 0xFF), (1, n >> 8), (7, MIXER_TONE_A), (8, level)]


VOICE_OFF_OPS = [(8, 0)]


def tone_on_ops(target, level, frequency):
    # channel B as a tone
    n = period(target, frequency)
    return [(2, n & 0xFF), (3, n >> 8), (7, MIXER_TONE_B), (9, level)]


TONE_OFF_OPS = [(9, 0)]

DC_SETUP_OPS = [(7, MIXER_DC)]


def dc_on_ops(level):
    return [(8, level)]


DC_OFF_OPS = [(8, 0)]


def envelope_period(target, length_ms):
    # one fade of the envelope lasts 256 times its period, in the chip's clock cycles
    return max(1, min(0xFFFF, int(round(length_ms / 1000.0 * target.ay_clock / 256.0))))


def envelope_start_ops(envelope, previous_envelope):
    # the envelope's period (when it changes) and its shape, which starts it again
    ops = []
    if envelope != previous_envelope:
        ops += [(11, envelope & 0xFF), (12, envelope >> 8)]
    return ops + [(13, ENVELOPE_FADE_OUT)]


def ms(samples):
    return samples * 1000.0 / WAV_RATE


def build_effect(target, name, samples):
    base = silence_level(samples)
    items = find_bursts(find_pulses(samples, base), samples)
    update_ms = target.update_ms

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

    # a train of tone bursts close together (the screen wipe) becomes one update on, one update off
    grouped = []
    for tone in tones:
        if grouped and tone[0] - grouped[-1][-1][1] < 2 * update_ms:
            grouped[-1].append(tone)
        else:
            grouped.append([tone])

    updates = {}     # update number -> the operations made at its start

    def add_ops(update, ops):
        updates.setdefault(update, []).extend(ops)

    for group in grouped:
        if len(group) >= 3:
            first, last = group[0], group[-1]
            start_update = int(round(first[0] / update_ms))
            end_update = max(start_update + 2, int(round(last[1] / update_ms)))
            if name == "transition":
                # the ports' wipes run longer than the recording's; the stutter follows them to the end
                end_update = max(end_update, target.wipe_end_update)
            for update in range(start_update, end_update):
                if (update - start_update) % 2 == 0:
                    add_ops(update, tone_on_ops(target, first[2], first[3]))
                else:
                    add_ops(update, TONE_OFF_OPS)
            add_ops(end_update, TONE_OFF_OPS)
        else:
            for tone in group:
                on_update = int(round(tone[0] / update_ms))
                off_update = max(on_update + 1, int(round(tone[1] / update_ms)))
                add_ops(on_update, tone_on_ops(target, tone[2], tone[3]))
                add_ops(off_update, TONE_OFF_OPS)

    square_waves = {}    # Z80: update -> (level, wait turns in half a period, periods)
    if target is Z80 and name in CPU_TIMED_BURSTS:
        for action in actions:
            if action[0] != "square":
                continue
            update = int(action[1] / update_ms)
            while update in square_waves:
                update += 1
            half = action[3] / 2.0 * target.cpu_hz / 1000.0 - SQUARE_HALF_OVERHEAD_CYCLES
            periods = max(1, min(MAX_SQUARE_PERIODS, int(round(action[2] / action[3]))))
            square_waves[update] = (action[4], max(1, int(round(half / WAIT_ITERATION))), periods)
        add_ops(0, DC_SETUP_OPS)

    # the pulses: a tone on channel A for the update they fall in, with the pitch of the pulse (a
    # pulse as wide as half a period of a tone) and the volume that gives the same energy over the update
    voices = {}      # update -> [total energy, the strongest part's energy, its frequency]
    for action in ([] if target is Z80 and name in CPU_TIMED_BURSTS else actions):
        start, width = action[1], action[2]
        update = int(start / update_ms)
        if action[0] == "dac":
            raw, duty, freq = action[4], 1.0, 1000.0 / (2.0 * width)
        else:
            raw, duty, freq = action[5], 0.5, 1000.0 / action[3]
        energy = (raw / RAW_PER_STEP) ** 2 * width * duty
        voice = voices.setdefault(update, [0.0, 0.0, freq])
        voice[0] += energy
        if energy > voice[1]:
            voice[1], voice[2] = energy, freq

    if target is Z80 and name == "jump" and JUMP_MODE == "rattle":
        add_ops(0, DC_SETUP_OPS)
        for number, update in enumerate(sorted(voices)):
            raw = max(a[4] for a in actions if a[0] == "dac" and int(a[1] / update_ms) == update)
            add_ops(update, dc_on_ops(ay_level(raw, PULSE_LOUDNESS)) if number % 2 == 0 else DC_OFF_OPS)
        voices = {}

    if target is VECTREX and name in ENVELOPE_BURSTS:
        # the bursts: the tone on channel A, its volume following the envelope, which each burst's
        # update starts again
        bursts = [action for action in actions if action[0] == "square"]
        first_period = period(target, 1000.0 / bursts[0][3])
        add_ops(0, [(0, first_period & 0xFF), (1, first_period >> 8), (7, MIXER_TONE_A), (8, VOLUME_FROM_ENVELOPE)])
        previous_envelope = None
        last_update = 0
        for burst in bursts:
            update = int(burst[1] / update_ms)
            envelope = envelope_period(target, burst[2] * ENVELOPE_LENGTH_FACTOR)
            add_ops(update, envelope_start_ops(envelope, previous_envelope))
            previous_envelope = envelope
            last_update = max(last_update, update)
        add_ops(last_update + 1, VOICE_OFF_OPS)
        voices = {}

    if target is VECTREX and name in PULSE_EFFECTS:
        # a step of channel A's volume (as a DAC) each update a pulse falls in, at the pulse's level,
        # which the player ends after the pulse's length
        update_pulses = {}    # update -> [width ms, raw level]
        for action in actions:
            if action[0] != "dac":
                continue
            update = int(action[1] / update_ms)
            if update not in update_pulses or action[4] > update_pulses[update][1]:
                update_pulses[update] = [action[2], action[4]]
        if name not in LOOPED:
            add_ops(0, DC_SETUP_OPS)
        for update, (width, raw) in sorted(update_pulses.items()):
            steps = max(1, min(255, int(round(width / 1000.0 * target.cpu_hz / TIMER_STEP_CYCLES))))
            # a looping effect may come back after another effect changed the mixer
            ops = DC_SETUP_OPS if name in LOOPED else []
            add_ops(update, ops + [(8 | PULSE_FLAG, ay_level(raw, PULSE_LOUDNESS), steps)])
        voices = {}

    for update, (energy, _, freq) in voices.items():
        if target is Z80 and name == "jump" and JUMP_MODE == "tone60":
            freq = 60.0
        level = ay_level(math.sqrt(energy / update_ms) * RAW_PER_STEP, HW_LOUDNESS)
        add_ops(update, voice_on_ops(target, level, freq))
        if update + 1 not in voices:
            add_ops(update + 1, VOICE_OFF_OPS)

    total_updates = int(round(ms(len(samples)) / update_ms))
    last_update = max(list(updates) + list(square_waves)) if (updates or square_waves) else 0
    count = max(total_updates, last_update + 1) if name in LOOPED else last_update + 1

    stream = bytearray()
    for update in range(count):
        ops = list(updates.get(update, []))
        if update in square_waves:
            level, wait_turns, periods = square_waves[update]
            ops.append((SQUARE_WAVE, level, wait_turns & 0xFF, wait_turns >> 8, periods))
        stream.append(len(ops))
        for op in ops:
            stream += bytes(op)
    stream.append(END_OF_EFFECT)

    summary = "%-11s %5.0f ms  %3d updates, %4d bytes: %2d pulses, %2d square bursts, %2d tone bursts (%d groups)" % (
        name, ms(len(samples)), count, len(stream), sum(1 for a in actions if a[0] == "dac"),
        sum(1 for a in actions if a[0] == "square"), len(tones), len(grouped))
    return bytes(stream), summary


HEADER_TEXT = """// Generated by platforms/shared/sound_8bit/ay/coco2ay.py (%s) from the sound effect .wav
// files. Do not edit.

#ifndef SOUND_DATA_INCLUDE_H
#define SOUND_DATA_INCLUDE_H

#include "base_types.h"
#include "dl_sound.h"

// After an effect's last update
#define SOUND_END_OF_EFFECT 0x%02x

// On a register number (Vectrex): write the value, then 0 to that register after the pulse's
// length, the byte after the value, in steps of the frame timer's high byte (256 cycles)
#define SOUND_PULSE_FLAG 0x%02x

// In place of a register number (Z80): a square wave on channel A, played by the CPU. Then the
// level, the turns of the wait loop in half a period (low byte, high byte), and the periods.
#define SOUND_SQUARE_WAVE 0x%02x

// The mixer's sound bits: the port's player adds the I/O port bits (6 and 7)
#define SOUND_MIXER_REGISTER 7
#define SOUND_MIXER_SOUND_BITS 0x3f

// The sound effects (in the order of dl_sound.h's SOUND_ numbers), each a list of updates of the
// sound chip, 60 a second: the number of operations, then the operations
extern const dl_u8* const soundEffects[SOUND_NUM_SOUNDS];

#endif
"""


def camel(name):
    """climb_up -> climbUp"""
    parts = name.split("_")
    return parts[0] + "".join(part.capitalize() for part in parts[1:])


def main():
    global JUMP_MODE, GENERATED_SOURCE, MIN_PULSE_RAW
    targets = {"-z80": Z80, "-vectrex": VECTREX}
    arguments = [argument for argument in sys.argv if argument != "-generatedsource"]
    if len(arguments) != len(sys.argv):
        GENERATED_SOURCE = True
        MIN_PULSE_RAW = GENERATED_SOURCE_MIN_PULSE_RAW
    if len(arguments) not in (4, 5) or arguments[1] not in targets:
        print(__doc__)
        return 1

    target = targets[arguments[1]]
    folder, outdir = arguments[2], arguments[3]
    if len(arguments) == 5:
        JUMP_MODE = arguments[4]
    streams = []
    for name in SOUNDS:
        samples, rate = read_wav(os.path.join(folder, name + ".wav"))
        if rate != WAV_RATE:
            raise SystemExit("%s: expected %d Hz" % (name, WAV_RATE))
        stream, summary = build_effect(target, name, samples)
        print(summary)
        streams.append((name, stream))

    with open(os.path.join(outdir, "sound_data.h"), "w", newline="\n") as f:
        f.write(HEADER_TEXT % (arguments[1], END_OF_EFFECT, PULSE_FLAG, SQUARE_WAVE))

    with open(os.path.join(outdir, "sound_data.c"), "w", newline="\n") as f:
        f.write("// Generated by platforms/shared/sound_8bit/ay/coco2ay.py (%s) from the sound effect .wav\n" % arguments[1])
        f.write("// files. Do not edit.\n\n")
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
