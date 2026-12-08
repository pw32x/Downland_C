# Downland_C: Sega Game Gear

## INTRODUCTION

This is the Sega Game Gear port of Downland_C.

With the smaller 160x144 screen the game will definitely be unfair :)

## BUILDING THE GAME

You will need: 

- This repository
- An install of devkitSMS https://github.com/sverx/devkitSMS
- The SDCC - Small Device C Compiler https://sdcc.sourceforge.net/
- A copy of the Downland V1.1 rom placed in the base folder

Instructions:


Building

- download and install devkitSMS
- download and install SDCC 4.3.0
- Set three environment variables

    DEVKITSMS_PATH      the path to the devkitSMS folder
    SDCC_PATH           the path to the SDCC 4.3.0 install folder, inside WSL (the folder containing bin/sdcc)
    WSLENV              must include DEVKITSMS_PATH/p and SDCC_PATH so the build, which runs in WSL, receives them

    examples:

        DEVKITSMS_PATH = C:\development\sms\devkitSMS-custom
        SDCC_PATH = /usr/local
        WSLENV = DEVKITSMS_PATH/p:SDCC_PATH

- if you want slightly higher performance, use SDCC 4.6.0, but it requires rebuilding the devkitSMS libraries
- build and run the DLExporter solution which will generate assets in the \generated folder
- run build.bat in the build folder or use the provided Visual Studio solution.
- the Downland.gg file will be in the out folder 
   

## RUNNING THE GAME

On hardware you'll need: 
- a Sega Game Gear
- a flashcard with the Downland.gg file

Otherwise
- an emulator (there are very many. I use Emulicious https://emulicious.net/)
- the built downland.gg as a file 
- load the rom in the emulator and enjoy

## CONTROLS

    The game supports two players. 
    
    Gamepad     Dpad for Movement
                1 or 2 for Jump
