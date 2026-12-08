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
- A copy of the Downland V1.1 rom placed in the base folder

Instructions:

- set the MSX_TOOLS environment variable to the folder holding the sdcc and openmsx folders (ie C:\development\msx)
- build and run the DLExporter solution in tools\DLExporter which will generate assets in the \generated folder
- build the png2c solution in tools\png2c
- run the convertToC.bat in the \res folder to generate the sprites in the \generated folder
- run build\build.bat
- Downland_msx.rom will be in the out folder

## RUNNING THE GAME

The game is a 256KB cartridge using the ASCII16 mapper. It has only been tested in emulator.

Emulation
- You'll need the openMSX emulator (https://openmsx.org/). Its free C-BIOS machines are enough.
- run build\run.bat, which builds the game and starts it in openMSX

Hardware
- You'll need 16KB of RAM minimum.
- load Downland_msx.rom as an ASCII16 cartridge

## CONTROLS

    The game supports two players.

    Keyboard    Cursor keys for Movement
                Space, Z or X for Jump

    Joystick    Joystick 1 or 2 for Movement
                Either trigger for Jump

## GAMEPLAY NOTES

- The number of drops in a room is 6 for Chambers 0 to 5 and (Chamber Number + 1) for chambers 6 to 9.
- The maximum number of active drops in a room is 10.
- Drops constantly wiggle for 40 frames.
- Every room has a unique timer. The rooms you're on in will have their timers increase.

Completing the game once will:
- Enable all 10 drops for every room.
- Change the order in which doors are opened by keys.

Completing the game three times will:
- Tweak the drops' horizontal position such that those that fall to the right of the vine will touch the player while climbing.

## SCORING SYSTEM

There are exactly five pick ups per room.
The first two are keys and the last three are treasures randomly chosen at game start up.

The pickups are:
- Key:        200 points
- Money bag:  300 points
- Diamond:    400 points

The scoring system also has a random-based component. The three treasures are randomly chosen at game start. When they're picked up, the player gets the base points, plus the game adds a random amount from 0 to 127.

## CONTACT

Send questions, comments, & bugs about Downland_C to pw32x at jump@puffweet.com
