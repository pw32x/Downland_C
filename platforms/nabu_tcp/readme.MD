# Downland_C: NABU PC (TCP Version)

## INTRODUCTION

This is the NABU PC port of Downland_C. (https://en.wikipedia.org/wiki/NABU_Network)

This is a proof of concept version of the game that supports two simultaneous players. It's buggy, and players can't really interact but hey, networking!

## BUILDING THE GAME

You will need:

- This repository
- The z88dk compiler https://github.com/z88dk/z88dk (tested with version 2.3)
- A copy of the Downland V1.1 rom placed in the base folder


Instructions:

- set the NABU_COMPILER environment variable (ie C:\development\NABU\z88dk)
- set the NABU_EMULATORS envionrment variable (ie C:\development\NABU\emulators)
- set the NABU_ADAPTERS environment variable (C:\development\NABU\adapters)
- build and run the DLExporter solution to generate the game resources in the generated folder.
- run the convertToC.bat file to generate sprite resources in the generated folder
- run build\build.bat or use the provided Visual Studio solution
- Downland.nabu will be in the out folder

## RUNNING THE GAME

On hardware, you'll obviously need a NABU computer. 

Otherwise,
- an emulator like Marduk (https://github.com/buricco/marduk) or mame (https://github.com/mamedev/mame) 

## CONTROLS

    The game supports two players.

    Joystick    Joystick 1 or 2 for Movement
                Fire for Jump
