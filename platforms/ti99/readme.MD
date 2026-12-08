# Downland_C: TI-99/4A

## INTRODUCTION

This is the TI-99/4A port of Downland_C. (https://en.wikipedia.org/wiki/TI-99/4A) It needs the 32KB memory expansion.

## BUILDING THE GAME

You will need:

- This repository
- tms9900-gcc 1.35 (https://github.com/mburkley/tms9900-gcc)
- Visual Studio 2022 and the .NET 9 SDK for the tools
- MSYS2 (https://www.msys2.org), with make, on the PATH
- Python 3
- A copy of the Downland V1.1 rom placed in the base folder

Instructions:

- set the TI99_TOOLS environment variable to the folder holding the tms9900-gcc and classic99 folders (ie C:\development\ti99)
- build and run the DLExporter solution in tools\DLExporter which will generate assets in the \generated folder
- build the png2c solution in tools\png2c
- run the convertToC.bat in the \res folder to generate the sprites in the \generated folder
- run build\build.bat
- downland8.bin will be in the out folder

## RUNNING THE GAME

Since I have no TI-99/4A, I've only been able to test in emulator. The game is a 64KB bank switched cartridge (non-inverted "378" banking). If a physical cart is made, it'll have to support banking.

Emulation
- You'll need the Classic99 emulator (https://harmlesslion.com/software/classic99). Run it with the 32KB memory expansion activated.
- run build\run.bat, which builds the game and starts it in Classic99

Hardware
- load downland8.bin as a cartridge 

## CONTROLS

    The game supports two players.

    Joystick    Joystick 1 or 2 for Movement
                Fire for Jump

In Classic99, joystick 1 is the arrow keys and Tab. Press an arrow key before Tab on the title screen.
