# Downland_C: GameBoy Advance

## INTRODUCTION

This is the Nintendo GameBoy Advance port of Downland_C.

## BUILDING THE GAME

You will need: 

- This repository
- An install of the devkitPro (https://github.com/devkitPro/installer/releases), v3.0.3
- A copy of the Downland V1.1 rom placed in the root folder as downland.rom

Instructions:
    
- Install the devkitPro.
- Set two environment variables

    DEVKITPRO_GBA           the windows path to the devkitPro folder
    GBA_EMULATOR_PATH       the path to the mGBA emulator executable (used by run.bat)

    examples:

        DEVKITPRO_GBA = C:\devkitPro
        GBA_EMULATOR_PATH = C:\devkitPro\emulators\mGBA-0.10.5-win64\mGBA.exe

- Run build\build_gen.bat to make the sound effects and build the game (needs Visual Studio 2022,
  for DLSoundGenerator). After that, build.bat in the build folder or the provided Visual Studio
  solution builds the game.
- The built downland.gba rom will be in the out folder.

## RUNNING THE GAME

You will need: 
- a GameBoy Advance with flashcart, or
- or, an emulator like mGBA
- a copy of the generated downland.gba rom

## CONTROLS

    The game supports two players. 
    
    Gamepad     Dpad for Movement
                A for Jump
                B for debug movement mode (when enabled)
                Start to Pause
                
## THANKS

Thanks to John Bunday for testing on hardware!
