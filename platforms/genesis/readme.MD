# Downland_C: Sega Genesis/MegaDrive

## INTRODUCTION

This is the Sega Genesis/MegaDrive port of Downland_C.

## BUILDING THE GAME

You will need: 

- This repository
- An install of the SGDK (version 2.11 April 2025) https://github.com/Stephane-D/SGDK
- Visual Studio 2022
- A copy of the Downland V1.1 rom named downland.rom, placed in the root folder of the repository

Instructions:


Building

- download SGDK 2.11 (April 2025)
- set the GDK_WIN environment variable to the SGDK folder (ie C:\development\genesis\SGDK)
- optionally, set the GENESIS_EMULATOR_PATH environment variable to a Genesis emulator, used by build\run.bat (ie C:\development\emulators\ares-v148\ares.exe)
- run build\build_gen.bat to generate the assets and build the game
- the Downland.bin file will be in the out folder 
   

## RUNNING THE GAME

On hardware you'll need: 
- an NTSC Sega Genesis (PAL might work but will run slower, naturally)
- a flashcard with the Downland.bin file

Otherwise
- an emulator (there are very many)
- the built downland.bin as a file 
- load the rom in the emulator and enjoy, or set GENESIS_EMULATOR_PATH and run build\run.bat

## CONTROLS

    The game supports two players. 
    
    Gamepad     Dpad for Movement
                A or C for Jump
                Start to Pause
