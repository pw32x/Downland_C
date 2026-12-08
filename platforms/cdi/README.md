# Downland_C: Philips CD-i

## INTRODUCTION

This is the Philips CD-i port of Downland_C.

## BUILDING THE GAME

You will need: 

- This repository
- A copy of the CD-i SDK (https://github.com/TwBurn/cdi-sdk)
- DOSBox (https://www.dosbox.com/), version 0.74-3
- A copy of the Downland V1.1 rom placed in the gamedata folder as downland.rom

Instructions:

- Set three environment variables

    CDI_SDK_PATH        the path to the CD-i SDK
    CDI_DOSBOX_PATH     the path to the DOSBox folder
    CDIEMU_PATH         the path to the CD-i Emulator executable (used by run.bat)

    examples: 

        CDI_SDK_PATH = C:\development\CDI\cdi-sdk-master
        CDI_DOSBOX_PATH = C:\development\CDI\DOSBox-0.74-3
        CDIEMU_PATH = "C:\development\CDI\cdiemu-0.5.3-beta10\wcdiemu-v053b10.exe"

- Run the build.bat in the build folder or use the provided Visual Studio solution.
- The disc image is mastered with vcdmastr.exe, a 16-bit DOS app, so the build runs it through DOSBox.
- The built DOWNLAND.CDI image will be in the out\disk folder.

Sound effects:

- gamedata\SFX.BIN and src\sfx_clips.h are built from the WAV files in the repository's sounds folder. Rebuild them only if those WAV files change.
- You will need Python and psxavenc (https://github.com/WonderfulToolchain/psxavenc)
- set the PSXAVENC_PATH environment variable to the psxavenc executable (ie C:\development\tools\psxavenc-windows\bin\psxavenc.exe)
- run build_sfx.bat in the tools\sfx folder, then build the game.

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
