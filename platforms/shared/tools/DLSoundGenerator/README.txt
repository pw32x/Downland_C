DLSoundGenerator

INTRODUCTION

DLSoundGenerator is a tool that generates Downland's eight sound effects by running the downland.rom in a basic CoCo emulator.

It emulates the 6809 and as much of the CoCo as the sound generation needs: RAM, the two PIAs, the
joystick, the 60Hz interrupt and the 6 bit DAC.

It plays chamber 0 from a fixed input script, logs every change of the sound output, and cuts each effect
out of the frames where the game plays it.

The effects generated are jump, land, transition, splat, pickup, run, climb_up and climb_down.
Run, climb_up and climb_down are cut on whole frames so they loop without a seam.

BUILDING AND RUNNING

You will need:

- This repository
- Visual Studio 2022
- A copy of the Downland V1.1 rom placed in the Downland_C root folder as downland.rom

Instructions:

- run build_and_run.bat from a port's folder. It builds the tool, then runs it with the rom in the
  root folder and passes on any flags
- the sounds go in the port's generated folder, or the folder given with -out

FLAGS

    DLSoundGenerator -rom <downland.rom> [flags]

-rom <downland_rom_path>
    the Downland V1.1 rom

-out <folder_path>
    where the sounds go
    default: generated

-wav, -aiff, -raw
    the output file type. -raw generates just the samples, with no header
    default: -wav

-rate <hz>
    the sample rate, 1000 to 192000
    default: 44100

-bits <8 or 16>
    bits per sample. 8 bit is unsigned in a .wav, signed in .aiff and .raw
    default: 8

-stereo
    the same sound in both channels
    default: mono

-loop
    run, climb_up and climb_down's .wav files get a loop over the whole sound (a smpl chunk), for
    players that loop from it. .wav only
    default: no loop

-volume <sound_name> <gain>
    multiplies a sound's volume. sound_name can be "jump", "land", etc, or "all". multiple instances
    of -volume is supported (ie -volume all 1.2 -volume jump 1.5 to bump up all and the jump
    specifically)
    default: 1

-name <sound_name> <output_filename>
    the file name for a sound, without the extension
    default: the sound's name ("jump", "land", etc)

The sound names are jump, land, transition, splat, pickup, run, climb_up and climb_down.

EXAMPLES

    // the defaults: 44100Hz 8 bit mono .wav files in generated
    build_and_run.bat

    // 22050Hz 16 bit .wav files
    build_and_run.bat -rate 22050 -bits 16

    // big endian 16 bit .aiff files
    build_and_run.bat -aiff -bits 16

    // signed 8 bit samples with no header, at 16000Hz
    build_and_run.bat -raw -rate 16000

    // everything 1.5 times louder, the pickup at half of that
    build_and_run.bat -volume all 1.5 -volume pickup 0.5

    // 8.3 file names for a CD
    build_and_run.bat -name transition trnsitin -name climb_down climb_dn
