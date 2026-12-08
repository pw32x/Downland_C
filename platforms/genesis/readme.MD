# Downland_C: Sega Genesis/MegaDrive

## INTRODUCTION

This is the Sega Genesis/MegaDrive port of Downland_C.

## BUILDING THE GAME

You will need: 

- This repository
- An install of the SGDK (version 2.11 April 2025) https://github.com/Stephane-D/SGDK
- A copy of the Downland V1.1 rom placed in the res folder

Instructions:


Building

- download SGDK 2.11 (April 2025)
- set the GDK_WIN environment variable to the SGDK folder (ie C:\development\genesis\SGDK)
- build and run the DLExporter solution which will generate assets in the \res folder
- run build.bat in the build folder or use the provided Visual Studio solution.
- the Downland.bin file will be in the out folder 
   

## RUNNING THE GAME

On hardware you'll need: 
- an NTSC Sega Genesis (PAL might work but will run slower, naturally)
- a flashcard with the Downland.bin file

Otherwise
- an emulator (there are very many)
- the built downland.bin as a file 
- load the rom in the emulator and enjoy

## CONTROLS

    The game supports two players. 
    
    Gamepad     Dpad for Movement
                A or C for Jump
                Start to Pause
