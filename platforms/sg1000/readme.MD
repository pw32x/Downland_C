# Downland_C: SG-1000

## INTRODUCTION

This is the Sega SG-1000 port of Downland_C.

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
- the Downland.sg file will be in the out folder 
   

## RUNNING THE GAME

Since I have no SG-1000, I've only been able to test in emulator. The game is a plain 32KB cartridge. 

Emultor
- an emulator (there are very many. I use Emulicious https://emulicious.net/)
- the built Downland.sg as a file 
- load the rom in the emulator and enjoy
- or set the EMULICIOUS_PATH environment variable to Emulicious.exe and run build\run.bat

## CONTROLS

    The game supports two players. 
    
    Gamepad     Dpad for Movement
                1 or 2 for Jump
