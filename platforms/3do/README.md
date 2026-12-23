# Downland_C: 3DO

## INTRODUCTION

This is the 3DO port of Downland_C.

## BUILDING THE GAME

You will need: 

- This repository
- An install of the 3DO devkit (https://github.com/trapexit/3do-devkit)
- A copy of the Downland V1.1 rom named downland.rom, placed in the root folder of the repository

Instructions:
  
   
    
- Get the 3DO Devkit from GitHub.
- Set two environment variables

    TDO_DEVKIT_PATH         the path to the root of the 3DO devkit folder
    TDO_EMULATOR_PATH       the path to the 4DO emulator executable (used by run.bat)

    examples:

        TDO_DEVKIT_PATH = C:\3do-devkit
        TDO_EMULATOR_PATH = C:\development\3do\4DO_1.3.2.4\4DO.exe

- Run build_gen.bat in the build folder. It makes the sound effects from the rom (generate.bat), then builds.
  After that, build.bat or the provided Visual Studio solution is enough.
- The built downland.iso will be in the out/iso folder.

## RUNNING THE GAME

You will need: 
- a 3DO console
- or, an emulator like 4DO, Pheonix, or Opera
- the built downland.iso as a file or burned to a disk

## CONTROLS

    The game supports two players. 
    
    Gamepad     Dpad for Movement
                A for Jump
                B for debug movement mode (when enabled)
                Start to Pause
                
## THANKS

Thanks to Archive3DO and Retro Comparisons for testing on hardware!
