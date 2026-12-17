# Downland_C: Atari 7800

## INTRODUCTION

This is the Atari 7800 port of Downland_C. (https://en.wikipedia.org/wiki/Atari_7800)

## BUILDING THE GAME

You will need:

- This repository
- llvm-mos sdk (https://github.com/llvm-mos/llvm-mos-sdk)
- MSYS2 (https://www.msys2.org), with make, on the PATH
- Python 3
- Visual Studio 2022 for the tools
- A copy of the Downland V1.1 rom placed in the base folder as downland.rom

Instructions:

- set the ATARI7800_TOOLS environment variable to the folder holding the llvm-mos and a7800 folders (ie C:\development\atari7800)
- run build\build_gen.bat to generate the assets and build the game
- downland.a78 will be in the out folder

## RUNNING THE GAME

The game is a 48KB cartridge for NTSC consoles. It has only been tested in emulator. It has no sound yet.

Emulation
- You'll need the A7800 emulator (https://github.com/7800-devtools/a7800).
- run build\run.bat to build the game and start it

Hardware
- You'll need a flash cartridge that supports 48KB games.

## CONTROLS

    The game supports two players.

    Joystick    Joystick 1 or 2 for Movement
                Either button for Jump

    Console     Pause button to Pause
