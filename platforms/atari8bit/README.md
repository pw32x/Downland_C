# Downland_C: Atari 5200 and Atari 400/800/XL/XE

## INTRODUCTION

This is the Atari 5200 and Atari 8-bit computer port of Downland_C. (https://en.wikipedia.org/wiki/Atari_5200, https://en.wikipedia.org/wiki/Atari_8-bit_computers)

## BUILDING THE GAME

You will need:

- This repository
- llvm-mos sdk (https://github.com/llvm-mos/llvm-mos-sdk)
- MSYS2 (https://www.msys2.org), with make, on the PATH
- Python 3
- Visual Studio 2022 for the tools
- A copy of the Downland V1.1 rom placed in the base folder as downland.rom

Instructions:

- set the ATARI8BIT_TOOLS environment variable to the folder holding the llvm-mos and altirra folders (ie C:\development\atari8bit)
- run build\build_gen.bat to generate the assets and build both versions of the game
- the 5200 version is out\atari5200\dl_5200.car
- the computer version is out\atari800\dl_a400.car

## RUNNING THE GAME

Both versions are cartridges for NTSC machines. They have only been tested in emulator.

Emulation
- You'll need the Altirra emulator (https://www.virtualdub.org/altirra.html). Its built-in system roms are enough.
- run build\run_5200.bat to build the 5200 version and start it
- run build\run_8bit.bat to build the computer version and start it on an Atari 800. Use run_8bit.bat xl for an 800XL.

Hardware
- The 5200 version is a plain 32KB cartridge.
- The computer version is a 64KB MegaCart. You'll need 16KB of RAM minimum and a flash cartridge that supports MegaCart.

## CONTROLS

    The game supports two players.

    5200        Controller 1 or 2 for Movement
                Either fire button for Jump
                Pause button to Pause

    Computers   Joystick 1 or 2 for Movement
                Fire for Jump
                START to Pause

In Altirra, controller 1 is the arrow keys and Left Ctrl. Pause is F3 on the 5200 and START is F2 on the computers.
