# Downland_C: Sega 32X

## INTRODUCTION

This is the Sega 32X port of Downland_C.

## BUILDING THE GAME

You will need: 

- This repository
- A copy of the Chilly Willy 32X sdk (https://github.com/viciious/32XDK/releases)
- A copy of the Downland V1.1 rom placed in the root folder as downland.rom

Instructions:


Building

- download Chilly Willy 32X Devdit
- Set the environment variables

    DEV32X                  the WSL path to the 32X toolchain folder
    WSLENV                  must include DEV32X so the build, which runs in WSL, receives it
    SEGA32X_EMULATOR_PATH   your 32X emulator (used by run.bat). 

    examples:

        DEV32X = /opt/toolchains/sega
        WSLENV = DEV32X
        SEGA32X_EMULATOR_PATH = C:\development\emulators\ares-v148\ares.exe

- run build\build_gen.bat to make the sound effects and build the game (needs Visual Studio 2022,
  for DLSoundGenerator). After that, build.bat in the build folder or the provided Visual Studio
  solution builds the game.
- the Downland.32x file will be in the out folder 
   

## RUNNING THE GAME

On hardware you'll need: 
- an NTSC Sega Genesis with 32X (PAL will work but will run slower, naturally)
- a flashcard with the Downland.32x file

Otherwise
- an emulator (there are very many. BlastEm and jgenesis run it fine. Ares has a weird constant static)
- the built downland.32x as a file 
- load the rom in the emulator and enjoy, or set SEGA32X_EMULATOR_PATH and run build\run.bat

## CONTROLS

    The game supports two players. 
    
    Gamepad     Dpad for Movement
                A or C for Jump
                Start to Pause
