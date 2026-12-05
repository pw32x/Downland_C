# Downland_C: Vectrex

## INTRODUCTION

This is the Vectrex port of Downland_C. (https://en.wikipedia.org/wiki/Vectrex)

## BUILDING THE GAME

You will need:

- This repository
- VIDE (https://vide.malban.de, tested with 2.6 RC3), for its gcc6809 compiler
- Python 3
- WSL with gcc, for the tools that convert the game data
- A copy of the Downland V1.1 rom placed in the gamedata folder

Instructions:

- set the VECTREX_VIDE_FOLDER environment variable to the VIDE folder (the folder containing Vide.jar)
- run build\build.bat
- downland.vec will be found in the out folder

## RUNNING THE GAME

On hardware, you'll need a Vectrex and a flash cartridge with the downland.vec file.

Otherwise,
- mame (https://github.com/mamedev/mame) 
    - install the Vectrex system rom (vectrex.zip) in its roms folder
    - set the MAME_EXE environment variable to mame.exe
    - run build\run_mame.bat
- VIDE's emulator (needs Java): run build\run_vide.bat

## CONTROLS

    The game supports two players.

    Controller  Joystick for Movement
                Any button for Jump

On the title screen, left and right choose one or two players and a button starts the game.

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

The scoring system also has a random-based component. The three treasures are randomly chosen at game start up. When they're picked up, the player gets the base points, plus the game adds a random amount from 0 to 127.

## CONTACT

Send questions, comments, & bugs about Downland_C to pw32x at jump@puffweet.com
