# Downland_C: Vectrex

## INTRODUCTION

This is the Vectrex port of Downland_C. (https://en.wikipedia.org/wiki/Vectrex)

## BUILDING THE GAME

You will need:

- This repository
- VIDE (https://vide.malban.de, tested with 2.6 RC3), for its gcc6809 compiler
- Python 3
- Visual Studio 2022, for DLExporter, which converts the game data
- A copy of the Downland V1.1 rom placed in the Downland_C root folder as downland.rom

Instructions:

- set the VECTREX_VIDE_FOLDER environment variable to the VIDE folder (the folder containing Vide.jar)
- run build\build_gen.bat (or build\generate.bat once, then build\build.bat)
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

## THANKS

Thanks to tursilion on the Vectrex Discord for testing it on hardware!