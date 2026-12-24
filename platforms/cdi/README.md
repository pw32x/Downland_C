# Downland_C: Philips CD-i

## INTRODUCTION

This is the Philips CD-i port of Downland_C.

## BUILDING THE GAME

You will need: 

- This repository
- A copy of the CD-i SDK (https://github.com/TwBurn/cdi-sdk)
- DOSBox (https://www.dosbox.com/), version 0.74-3
- A copy of the Downland V1.1 rom named downland.rom, placed in the root folder of the repository
- Python, and psxavenc (https://github.com/WonderfulToolchain/psxavenc) for the sound effects

Instructions:

- Set four environment variables

    CDI_SDK_PATH        the path to the CD-i SDK
    CDI_DOSBOX_PATH     the path to the DOSBox folder
    CDIEMU_PATH         the path to the CD-i Emulator executable (used by run.bat)
    PSXAVENC_PATH       the path to the psxavenc executable

    examples: 

        CDI_SDK_PATH = C:\development\CDI\cdi-sdk-master
        CDI_DOSBOX_PATH = C:\development\CDI\DOSBox-0.74-3
        CDIEMU_PATH = "C:\development\CDI\cdiemu-0.5.3-beta10\wcdiemu-v053b10.exe"
        PSXAVENC_PATH = C:\development\tools\psxavenc-windows\bin\psxavenc.exe

- Run build_gen.bat in the build folder. It makes the graphics, resources and sound effects from the rom (generate.bat), then builds.
- After that, build.bat or the provided Visual Studio solution is enough.
- The disc image is mastered with vcdmastr.exe, a 16-bit DOS app, so the build runs it through DOSBox.
- The built DOWNLAND.CDI image will be in the out\disk folder.

Sound effects:

- generate.bat makes the sound effects with DLSoundGenerator, then packs them into generated\SFX.BIN and generated\sfx_clips.h with tools\sfx\build_sfx.py.

## RUNNING THE GAME

You will need: 
- a Philips CD-i, or
- an emulator like CD-i Emulator or MAME
- a copy of the generated DOWNLAND.CDI

run.bat in the build folder launches the game in CD-i Emulator.

## CONTROLS

    The game supports two players. 
    
    Thumbpad    Dpad or mouse for Movement
                Any button for Jump
