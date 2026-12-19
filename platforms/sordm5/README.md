# Downland_C: Sord M5

## INTRODUCTION

This is the Sord M5 port of Downland_C. (https://en.wikipedia.org/wiki/Sord_M5)

## BUILDING THE GAME

You will need:

- This repository
- SDCC 4.6 (https://sdcc.sourceforge.net)
- MSYS2 (https://www.msys2.org), with make, on the PATH
- Python 3
- Visual Studio 2022 and the .NET 9 SDK for the tools
- A copy of the Downland V1.1 rom placed in the Downland_C root folder as downland.rom

Instructions:

- set the M5_SDCC_PATH environment variable to the SDCC 4.6 folder (ie C:\development\sdcc)
- run build\build_gen.bat to generate the assets and build the game
- downland_m5.rom will be in the out folder. 

## RUNNING THE GAME

Right now the game has only been tested in MAME.

Emulation
- You'll need MAME (https://www.mamedev.org). Set the MAME_EXE environment variable to mame.exe path.
- Put the M5's BIOS, sordint.ic21, in MAME's roms\m5p folder.
- MAME's m5p also wants sordfd5.rom, the FD-5 floppy drive's ROM. A cartridge never uses it, so
  any 16 KB file of that name in roms\m5p will do. MAME warns about its checksum, which is fine.
- run build\run.bat to start the game

Hardware
- A Sord M5, naturally
- A 16 KB cartridge flash cart.

## CONTROLS

    Joystick    
    Keyboard    Arrow Keys to move
                Space, Z or X to Jump
