# Downland_C: ColecoVision

## INTRODUCTION

This is the ColecoVision port of Downland_C.

## BUILDING THE GAME

You will need: 

- This repository
- An install of devkitSMS https://github.com/sverx/devkitSMS
- The SDCC - Small Device C Compiler https://sdcc.sourceforge.net/
- MSYS2 (https://www.msys2.org), with make, on the PATH
- Visual Studio 2022 and the .NET 9 SDK
- A copy of the Downland V1.1 rom placed in the Downland_C root folder as downland.rom

Instructions:


Building

- download and install devkitSMS
- download and install SDCC 4.3.0
- Set two environment variables

    DEVKITSMS_PATH      the path to the devkitSMS folder
    SDCC_PATH           the path to the SDCC 4.3.0 install folder (the folder containing bin\sdcc.exe)

    examples:

        DEVKITSMS_PATH = C:\development\sms\devkitSMS-custom
        SDCC_PATH = C:\development\sms\sdcc-4.3.0

- if you want slightly higher performance, use SDCC 4.6.0, but it requires rebuilding the devkitSMS libraries
- run build\build_gen.bat to generate the assets and build the game
- the Downland.col file will be in the out folder 
   

## RUNNING THE GAME

Since I have no ColecoVision, I've only been able to test in emulator. 

Emultor
- an emulator (there are very many. I used gearcoleco https://github.com/drhelius/Gearcoleco)
- the built downland.col as a file 
- load the rom in the emulator and enjoy
- or set the COLECOVISION_EMULATOR_PATH environment variable to Gearcoleco.exe and run build\run.bat

## CONTROLS

    The game supports two players. 
    
    Gamepad     Joystick for Movement
                Action buttons for Jump
