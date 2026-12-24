# Downland_C: NES third party files

The repository's LICENSE (MIT) covers the Downland_C source only. The files listed
here came from somewhere else and are not covered by it.

## FamiTone2 converters

    sound/ft2-nsf2data.exe
    sound/ft2-text2data.exe

The nsf2data and text2data converters for the FamiTone2 NES audio library, by Shiru
(shiru@mail.ru), 2017. Both report "famitone version 2d Mar 11 2022". These are the
FamiTone2 build of the tools, which emit assembly llvm-mos accepts; the stock nsf2data
does not (see `sound/nes_making_sound_effects.txt`).

They turn the FamiTracker exports into the `.s` files the port links:

    sound/convert_sound_effects.bat    SoundEffects.nsf  -> SoundEffects.s
    sound/convert_looping_effects.bat  LoopingEffects.txt -> LoopingEffects.s

Shiru released FamiTone2 as free software and allows commercial use, but no licence
file ships with these two binaries, and the exact terms have not been confirmed against
Shiru's original archive.

## FamiTone2 runtime

`build/makefile` links `-lfamitone2` along with `-lneslib` and `-lnesdoug`. All three
are the llvm-mos sdk's copies (https://github.com/llvm-mos/llvm-mos-sdk) and live in the
sdk, not in this repository. The sound engine playing our effects on the NES is Shiru's
FamiTone2.
