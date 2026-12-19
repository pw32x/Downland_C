# Downland_C: MSX

## INTRODUCTION

This is the MSX1 port of Downland_C. (https://en.wikipedia.org/wiki/MSX) 

## BUILDING THE GAME

You will need:

- This repository
- SDCC 4.6 (https://sdcc.sourceforge.net/)
- MSYS2 (https://www.msys2.org), with make, on the PATH
- Python 3
- Visual Studio 2022 and the .NET 9 SDK for the tools
- A copy of the Downland V1.1 rom placed in the Downland_C root folder as downland.rom

Instructions:

- set the MSX_TOOLS environment variable to the folder holding the sdcc and openmsx folders (ie C:\development\msx)
- run build\build_gen.bat to generate the assets and build the game
- Downland_msx.rom will be in the out folder

## RUNNING THE GAME

The game is a plain 32KB cartridge. It has only been tested in emulator.

Emulation
- You'll need the openMSX emulator (https://openmsx.org/). Its free C-BIOS machines are enough.
- run build\run.bat to start the game in openMSX

Hardware
- You'll need 16KB of RAM minimum.
- load Downland_msx.rom

## CONTROLS

    The game supports two players.

    Keyboard    Cursor keys for Movement
                Space, Z or X for Jump

    Joystick    Joystick 1 or 2 for Movement
                Either trigger for Jump
